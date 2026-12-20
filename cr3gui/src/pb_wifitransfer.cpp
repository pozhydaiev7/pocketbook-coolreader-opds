/*
 * Books sent to the reader over Wi-Fi. See pb_wifitransfer.h.
 */
#include "pb_wifitransfer.h"

#include <inkview.h>
#include <crengine.h>
#include <cri18n.h>
#include <crlog.h>

#include <dlfcn.h>
#include <errno.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/vfs.h>
#include <unistd.h>
#include <vector>

#include "mainwnd.h"
#include "cr3pocketbook.h"
#include "opdsmenu.h"
#include "pb_debug.h"

extern "C" {
#include "civetweb.h"
#include "qrcodegen.h"
}

extern V3DocViewWin * main_win;

using namespace opdsui;

/// the room always left free on the reader: its databases and settings are written there
#define PB_WT_RESERVE (200LL * 1024 * 1024)
/// FAT32: no file of 4 GB or more
#define PB_WT_FAT_LIMIT (4LL * 1024 * 1024 * 1024 - 1)
#define PB_WT_MSDOS_MAGIC 0x4d44

namespace {

long long nowMs()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

lString32 tr(const char * s)
{
    return lString32(_(s));
}

lString32 u32(const std::string & s)
{
    return Utf8ToUnicode(lString8(s.c_str()));
}

// The words the threads of the server put in their answers. They are translated in the thread of
// the screen when the server starts (PB_WT_CMD_START): the translations of the program are not
// read from the threads of the server.
std::string unitGb = "GB", unitMb = "MB", unitKb = "KB", freeFormat = "$1";

std::string sizeText(long long size)
{
    char buf[48];
    if (size >= 1024LL * 1024 * 1024)
        snprintf(buf, sizeof(buf), "%.1f %s", size / (1024.0 * 1024 * 1024), unitGb.c_str());
    else if (size >= 1024LL * 1024)
        snprintf(buf, sizeof(buf), "%.1f %s", size / (1024.0 * 1024), unitMb.c_str());
    else
        snprintf(buf, sizeof(buf), "%lld %s", (size + 1023) / 1024, unitKb.c_str());
    return buf;
}

// ------------------------------------------------------------ what the server and the screen share

/// a file taken, or one that was not
struct WtFile {
    std::string name;
    long long size;
    bool ok;
    std::string error;
    long long ms;
};

/// Written by the threads of the server, read by the timer of the screen, under the lock.
struct WtShared {
    pthread_mutex_t lock;
    std::string folder;
    long long reserved;         // the sizes of the files being written: their room is taken
    long long lastActivity;     // the last request, ms
    int transfers;              // files being written
    std::string current;        // the file being written last
    long long currentDone, currentTotal;
    std::vector<WtFile> files;  // the files taken or refused, the newest last
    int version;                // goes up with every change the screen shows
    int parts;                  // the files begun: the number in the name of a file being written
    WtShared() : reserved(0), lastActivity(0), transfers(0), currentDone(0), currentTotal(0), version(0), parts(0)
    {
        pthread_mutex_init(&lock, NULL);
    }
};

WtShared shared;

class WtLock
{
public:
    WtLock() { pthread_mutex_lock(&shared.lock); }
    ~WtLock() { pthread_mutex_unlock(&shared.lock); }
};

/// a name of a file that stays in the folder: no folders, no characters the FAT32 of the reader
/// refuses, not empty, not a hidden one
std::string safeName(const std::string & given)
{
    std::string name = given;
    const size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos)
        name = name.substr(slash + 1);
    std::string r;
    for (size_t i = 0; i < name.size(); i++) {
        const unsigned char c = (unsigned char)name[i];
        if (c < 32 || strchr("<>:\"|?*", c) != NULL)
            r += '_';
        else
            r += (char)c;
    }
    while (!r.empty() && (r[0] == '.' || r[0] == ' '))
        r = r.substr(1);
    while (!r.empty() && (r[r.size() - 1] == '.' || r[r.size() - 1] == ' '))
        r.resize(r.size() - 1);
    if (r.size() > 200) {
        const size_t dot = r.rfind('.');
        const std::string ext = dot != std::string::npos && r.size() - dot <= 10 ? r.substr(dot) : std::string();
        r = r.substr(0, 200 - ext.size()) + ext;
    }
    return r.empty() ? std::string("file") : r;
}

/// a name not taken in the folder: "name (2).ext", "name (3).ext"...
std::string freeName(const std::string & folder, const std::string & name)
{
    struct stat st;
    if (stat((folder + "/" + name).c_str(), &st) != 0)
        return name;
    const size_t dot = name.rfind('.');
    const std::string base = dot != std::string::npos && dot > 0 ? name.substr(0, dot) : name;
    const std::string ext = dot != std::string::npos && dot > 0 ? name.substr(dot) : std::string();
    for (int n = 2; n < 1000; n++) {
        char num[16];
        snprintf(num, sizeof(num), " (%d)", n);
        const std::string candidate = base + num + ext;
        if (stat((folder + "/" + candidate).c_str(), &st) != 0)
            return candidate;
    }
    return name;
}

std::string jsonEscape(const std::string & s)
{
    std::string r;
    for (size_t i = 0; i < s.size(); i++) {
        const unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') {
            r += '\\';
            r += (char)c;
        } else if (c < 32) {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\u%04x", c);
            r += buf;
        } else {
            r += (char)c;
        }
    }
    return r;
}

void sendText(struct mg_connection * conn, int code, const char * status, const char * type, const std::string & body)
{
    mg_printf(conn,
              "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nCache-Control: no-store\r\n"
              "Connection: close\r\n\r\n",
              code, status, type, (int)body.size());
    mg_write(conn, body.data(), body.size());
}

void sendJson(struct mg_connection * conn, int code, const char * status, bool ok, const std::string & message)
{
    sendText(conn, code, status, "application/json; charset=utf-8",
             std::string("{\"ok\":") + (ok ? "true" : "false") + ",\"message\":\"" + jsonEscape(message) + "\"}");
}

long long freeSpace(const std::string & folder)
{
    struct statvfs vfs;
    if (statvfs(folder.c_str(), &vfs) != 0)
        return -1;
    return (long long)vfs.f_bavail * vfs.f_frsize;
}

bool onFat(const std::string & folder)
{
    struct statfs fs;
    return statfs(folder.c_str(), &fs) == 0 && fs.f_type == PB_WT_MSDOS_MAGIC;
}

void touch()
{
    WtLock lock;
    shared.lastActivity = nowMs();
}

// The page: the texts of the program in its language (put in by pageText), a file input that takes
// several files, and a script that sends them one after the other as the bodies of POST requests,
// with the progress of each. Plain JavaScript of old browsers.
const char * const pageTemplate =
    "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
    "<title>@TITLE@</title><style>"
    "body{font-family:sans-serif;margin:0 auto;max-width:640px;padding:16px;color:#111}"
    "h1{font-size:1.4em}button,label.pick{display:block;width:100%;box-sizing:border-box;font-size:1.2em;"
    "padding:14px;margin:12px 0;border:2px solid #111;background:#fff;border-radius:8px;text-align:center}"
    "button{background:#111;color:#fff}#drop{border:2px dashed #888;border-radius:8px;padding:24px;"
    "text-align:center;color:#555}li{margin:6px 0;word-break:break-all}.err{color:#b00}.ok{color:#070}"
    "</style></head><body><h1>@TITLE@</h1><p>@FOLDER@</p><p id=\"free\">@FREE@</p>"
    "<div id=\"drop\">@DROP@</div>"
    "<label class=\"pick\">@CHOOSE@<input id=\"files\" type=\"file\" multiple style=\"display:none\"></label>"
    "<ul id=\"list\"></ul>"
    "<script>"
    "var queue=[],busy=false,list=document.getElementById('list');"
    "function add(fs){for(var i=0;i<fs.length;i++){var li=document.createElement('li');"
    "li.textContent=fs[i].name+' \\u2014 @WAITING@';list.appendChild(li);queue.push({f:fs[i],li:li});}"
    "next();}"
    "function fail(it,m){it.li.textContent=it.f.name+' \\u2014 '+m;it.li.className='err';busy=false;next();}"
    // the reader is asked first whether it has the room: a refusal sent while the browser is still
    // sending the file is shown by browsers as a broken connection, without its reason
    "function next(){if(busy||!queue.length)return;busy=true;var it=queue.shift(),c=new XMLHttpRequest();"
    "c.open('GET','/check?size='+it.f.size);"
    "c.onload=function(){var r={ok:true};try{r=JSON.parse(c.responseText)}catch(e){}"
    "if(r.ok)send(it);else fail(it,r.message||'@FAILED@');};"
    "c.onerror=function(){fail(it,'@FAILED@');};c.send();}"
    "function send(it){var x=new XMLHttpRequest();"
    "x.open('POST','/upload?name='+encodeURIComponent(it.f.name));"
    "x.upload.onprogress=function(e){if(e.lengthComputable)it.li.textContent=it.f.name+' \\u2014 '+"
    "Math.round(e.loaded*100/e.total)+'%';};"
    "x.onload=function(){var r={};try{r=JSON.parse(x.responseText)}catch(e){}"
    "it.li.textContent=it.f.name+' \\u2014 '+(r.message||x.status);"
    "it.li.className=r.ok?'ok':'err';busy=false;info();next();};"
    "x.onerror=function(){fail(it,'@FAILED@');};x.send(it.f);}"
    "function info(){var x=new XMLHttpRequest();x.open('GET','/info');x.onload=function(){"
    "try{var r=JSON.parse(x.responseText);document.getElementById('free').textContent=r.free;}catch(e){}};"
    "x.send();}"
    "document.getElementById('files').onchange=function(){add(this.files);this.value='';};"
    "var d=document.getElementById('drop');"
    "d.ondragover=function(e){e.preventDefault();};"
    "d.ondrop=function(e){e.preventDefault();add(e.dataTransfer.files);};"
    "</script></body></html>";

std::string replaceAll(std::string s, const std::string & what, const std::string & with)
{
    size_t at = 0;
    while ((at = s.find(what, at)) != std::string::npos) {
        s.replace(at, what.size(), with);
        at += with.size();
    }
    return s;
}

std::string htmlEscape(const std::string & s)
{
    std::string r;
    for (size_t i = 0; i < s.size(); i++) {
        switch (s[i]) {
        case '&': r += "&amp;"; break;
        case '<': r += "&lt;"; break;
        case '>': r += "&gt;"; break;
        case '"': r += "&quot;"; break;
        default: r += s[i]; break;
        }
    }
    return r;
}

std::string freeLine(const std::string & folder)
{
    const long long free = freeSpace(folder);
    return replaceAll(freeFormat, "$1", free >= 0 ? sizeText(free) : std::string("?"));
}

// The texts of the page are made in the thread of the screen when the server starts: the
// translations of the program are not read from the threads of the server.
std::string pageText;
std::string pageFolder;

int pageHandler(struct mg_connection * conn, void * data)
{
    (void)data;
    touch();
    std::string page = pageText;
    page = replaceAll(page, "@FREE@", htmlEscape(freeLine(pageFolder)));
    sendText(conn, 200, "OK", "text/html; charset=utf-8", page);
    return 200;
}

int infoHandler(struct mg_connection * conn, void * data)
{
    (void)data;
    touch();
    sendText(conn, 200, "OK", "application/json; charset=utf-8",
             "{\"free\":\"" + jsonEscape(freeLine(pageFolder)) + "\"}");
    return 200;
}

// the answers of the upload, translated in the thread of the screen at the start
std::string msgNoSize, msgNoRoom, msgTooBig, msgWriteError, msgBroken, msgTaken;

void recordFile(const std::string & name, long long size, bool ok, const std::string & error, long long ms)
{
    WtLock lock;
    WtFile f;
    f.name = name;
    f.size = size;
    f.ok = ok;
    f.error = error;
    f.ms = ms;
    shared.files.push_back(f);
    if (shared.files.size() > 200)
        shared.files.erase(shared.files.begin());
    shared.version++;
}

/// Why a file of this size is not taken now; empty: it is. Under the lock: the files being
/// written have their room counted.
std::string refusal(const std::string & folder, long long size)
{
    if (size > PB_WT_FAT_LIMIT && onFat(folder))
        return msgTooBig;
    const long long free = freeSpace(folder);
    if (free >= 0 && free - shared.reserved - size < PB_WT_RESERVE)
        return msgNoRoom;
    return std::string();
}

/// "/check?size=N": asked by the page before it sends a file
int checkHandler(struct mg_connection * conn, void * data)
{
    (void)data;
    touch();
    const struct mg_request_info * ri = mg_get_request_info(conn);
    char text[64] = { 0 };
    long long size = 0;
    if (ri != NULL && ri->query_string != NULL &&
        mg_get_var(ri->query_string, strlen(ri->query_string), "size", text, sizeof(text)) > 0)
        size = atoll(text);
    std::string why;
    {
        WtLock lock;
        why = refusal(pageFolder, size);
    }
    sendJson(conn, 200, "OK", why.empty(), why);
    return 200;
}

int uploadHandler(struct mg_connection * conn, void * data)
{
    (void)data;
    const struct mg_request_info * ri = mg_get_request_info(conn);
    const long long start = nowMs();
    touch();
    if (ri == NULL || ri->request_method == NULL || strcmp(ri->request_method, "POST") != 0) {
        sendJson(conn, 405, "Method Not Allowed", false, "POST");
        return 405;
    }
    char given[1024] = { 0 };
    if (ri->query_string == NULL || mg_get_var(ri->query_string, strlen(ri->query_string), "name", given, sizeof(given)) <= 0)
        strcpy(given, "file");
    const std::string folder = pageFolder;
    const std::string name = safeName(given);
    const long long size = ri->content_length;
    if (size < 0) {
        recordFile(name, 0, false, msgNoSize, 0);
        sendJson(conn, 411, "Length Required", false, msgNoSize);
        return 411;
    }
    // the room: the file, the files being written, and the room of the firmware
    int number = 0;
    {
        std::string why;
        {
            WtLock lock;
            why = refusal(folder, size);
        }
        if (!why.empty()) {
            recordFile(name, size, false, why, 0);
            sendJson(conn, 507, "Insufficient Storage", false, why);
            return 507;
        }
        WtLock lock;
        number = ++shared.parts;
        shared.reserved += size;
        shared.transfers++;
        shared.current = name;
        shared.currentDone = 0;
        shared.currentTotal = size;
        shared.version++;
    }
    // two files of one name sent at once (two browsers) do not write into one file
    char partEnd[32];
    snprintf(partEnd, sizeof(partEnd), ".%d.part", number);
    const std::string part = folder + "/" + name + partEnd;
    FILE * out = fopen(part.c_str(), "wb");
    long long done = 0;
    std::string error;
    if (out == NULL)
        error = msgWriteError;
    std::vector<char> buf(64 * 1024);
    while (error.empty() && done < size) {
        const long long want = size - done < (long long)buf.size() ? size - done : (long long)buf.size();
        const int n = mg_read(conn, &buf[0], (size_t)want);
        if (n <= 0) {
            error = msgBroken;
            break;
        }
        if (fwrite(&buf[0], 1, n, out) != (size_t)n) {
            error = msgWriteError;
            break;
        }
        done += n;
        // every megabyte: what the screen shows, and the room checked again (the firmware may
        // write too)
        if ((done & (1024 * 1024 - 1)) < (long long)n) {
            WtLock lock;
            shared.currentDone = done;
            shared.lastActivity = nowMs();
            const long long free = freeSpace(folder);
            if (free >= 0 && free < PB_WT_RESERVE / 2)
                error = msgNoRoom;
        }
    }
    if (out != NULL && fclose(out) != 0 && error.empty())
        error = msgWriteError;
    std::string finalName = name;
    if (error.empty()) {
        WtLock lock;
        finalName = freeName(folder, name);
        if (rename(part.c_str(), (folder + "/" + finalName).c_str()) != 0)
            error = msgWriteError;
    }
    if (!error.empty())
        unlink(part.c_str());
    {
        WtLock lock;
        shared.reserved -= size;
        shared.transfers--;
        shared.lastActivity = nowMs();
        shared.version++;
    }
    recordFile(finalName, done, error.empty(), error, nowMs() - start);
    if (error.empty()) {
        sendJson(conn, 200, "OK", true, msgTaken);
        return 200;
    }
    sendJson(conn, 500, "Internal Server Error", false, error);
    return 500;
}

// ------------------------------------------------------------ the firmware: sleep and Wi-Fi

// Looked up at run time: an older firmware without one of them still starts the program.
typedef void (*BanSleepFn)(int);
typedef int (*IntFn)(void);

void keepAwake()
{
    static bool looked = false;
    static BanSleepFn banSleep = NULL;
    static IntFn postpone = NULL, ping = NULL;
    if (!looked) {
        looked = true;
        void * self = dlopen(NULL, RTLD_NOW);
        if (self != NULL) {
            banSleep = (BanSleepFn)dlsym(self, "BanSleep");
            postpone = (IntFn)dlsym(self, "PostponeTimedPoweroff");
            ping = (IntFn)dlsym(self, "NetMgrPing");
        }
        CRLog::info("transfer: BanSleep %s, PostponeTimedPoweroff %s, NetMgrPing %s", banSleep ? "found" : "not found",
                    postpone ? "found" : "not found", ping ? "found" : "not found");
    }
    if (banSleep != NULL)
        banSleep(90);
    if (postpone != NULL)
        postpone();
    if (ping != NULL)
        ping();
}

/// the address of the reader in the Wi-Fi network; empty when it has none
std::string localAddress()
{
    struct ifaddrs * list = NULL;
    if (getifaddrs(&list) != 0)
        return std::string();
    std::string found;
    for (struct ifaddrs * a = list; a != NULL; a = a->ifa_next) {
        if (a->ifa_addr == NULL || a->ifa_addr->sa_family != AF_INET || !(a->ifa_flags & IFF_UP) ||
            (a->ifa_flags & IFF_LOOPBACK))
            continue;
        char text[INET_ADDRSTRLEN] = { 0 };
        inet_ntop(AF_INET, &((struct sockaddr_in *)a->ifa_addr)->sin_addr, text, sizeof(text));
        found = text;
        // the Wi-Fi first, when there are more
        if (a->ifa_name != NULL && (strncmp(a->ifa_name, "wlan", 4) == 0 || strncmp(a->ifa_name, "eth", 3) == 0))
            break;
    }
    freeifaddrs(list);
    return found;
}

// ------------------------------------------------------------ the screens

/// a QR code of the text, black modules on white, as large as fits in the box, in its middle
void drawQr(LVDrawBuf & buf, const lvRect & box, const std::string & text)
{
    static uint8_t qr[qrcodegen_BUFFER_LEN_MAX], temp[qrcodegen_BUFFER_LEN_MAX];
    if (!qrcodegen_encodeText(text.c_str(), temp, qr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN,
                              qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true))
        return;
    const int n = qrcodegen_getSize(qr);
    // a quiet zone of 4 modules around it
    const int side = box.width() < box.height() ? box.width() : box.height();
    const int module = side / (n + 8);
    if (module < 1)
        return;
    const int size = module * (n + 8);
    const int x0 = box.left + (box.width() - size) / 2, y0 = box.top + (box.height() - size) / 2;
    buf.FillRect(x0, y0, x0 + size, y0 + size, 0xFFFFFF);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
            if (qrcodegen_getModule(qr, x, y))
                buf.FillRect(x0 + (x + 4) * module, y0 + (y + 4) * module, x0 + (x + 5) * module,
                             y0 + (y + 5) * module, 0x000000);
}

/// lines of text in the box from its top, wrapped; returns the y under them
int drawLines(LVDrawBuf & buf, const lvRect & box, int y, LVFontRef font, const lString32 & text, lUInt32 color,
              bool center)
{
    std::vector<lString32> lines = wrapText(font, text, box.width(), box.width());
    lUInt32 old = buf.GetTextColor();
    buf.SetTextColor(color);
    for (size_t i = 0; i < lines.size() && y + font->getHeight() <= box.bottom; i++) {
        lString32 t = fitText(font, lines[i], box.width());
        const int x = center ? box.left + (box.width() - textWidth(font, t)) / 2 : box.left;
        font->DrawTextString(&buf, x, y, t.c_str(), t.length(), U'?', NULL, false, 0);
        y += font->getHeight();
    }
    buf.SetTextColor(old);
    return y;
}

/// what the screen of the transfer shows, taken from the shared state at a tick
struct WtView {
    std::string address;    // "http://192.168.1.20:8080"; empty: no network
    std::string folder;
    std::vector<WtFile> files;
    std::string current;
    long long currentDone, currentTotal;
    int transfers;
    int idleMinutes;
    WtView() : currentDone(0), currentTotal(0), transfers(0), idleMinutes(10) {}
};

WtView view;

class WtPanel : public OpdsPanel
{
public:
    OpdsMenu * menu;
    WtPanel() : menu(NULL) {}
    virtual void drawPanel(LVDrawBuf & buf, const lvRect & rc, lUInt32 textColor)
    {
        if (menu == NULL)
            return;
        LVFontRef tf = menu->titleFont, sf = menu->subFont;
        const int pad = sf->getHeight() / 2;
        lvRect r(rc.left + pad, rc.top + pad, rc.right - pad, rc.bottom - pad);
        int y = r.top;
        if (view.address.empty()) {
            y = drawLines(buf, r, y, tf, tr("Wi-Fi is off. The transfer waits for it."), textColor, true);
            y += pad;
            y = drawLines(buf, r, y, sf, tr("Tap \"Connect Wi-Fi\" below."), OPDSUI_LABEL_COLOR, true);
            return;
        }
        y = drawLines(buf, r, y, sf, tr("Open this address in a browser of a phone or a computer in the same Wi-Fi network:"),
                      OPDSUI_LABEL_COLOR, true);
        y = drawLines(buf, r, y, tf, u32(view.address), textColor, true);
        // the QR code: up to the half of the panel
        int qrSide = r.height() / 2;
        if (qrSide > r.width() * 2 / 3)
            qrSide = r.width() * 2 / 3;
        lvRect qrBox(r.left, y + pad / 2, r.right, y + pad / 2 + qrSide);
        drawQr(buf, qrBox, view.address);
        y = qrBox.bottom + pad / 2;
        lString32 folder(_("The files go to the folder $1."));
        folder.replaceParam(1, u32(view.folder));
        y = drawLines(buf, r, y, sf, folder, textColor, true);
        // the files: the one being taken, then the last ones taken
        lString32 state;
        if (view.transfers > 0 && view.currentTotal > 0) {
            state = tr("Taking $1: $2%");
            state.replaceParam(1, u32(view.current));
            char p[16];
            snprintf(p, sizeof(p), "%d", (int)(view.currentDone * 100 / view.currentTotal));
            state.replaceParam(2, lString32(p));
        } else {
            int ok = 0;
            for (size_t i = 0; i < view.files.size(); i++)
                if (view.files[i].ok)
                    ok++;
            state = tr("Files taken: $1");
            char n[16];
            snprintf(n, sizeof(n), "%d", ok);
            state.replaceParam(1, lString32(n));
        }
        y = drawLines(buf, r, y + pad / 2, tf, state, textColor, true);
        for (int i = (int)view.files.size() - 1, shown = 0; i >= 0 && shown < 4; i--, shown++) {
            const WtFile & f = view.files[i];
            lString32 line = u32(f.name);
            line << lString32(DOT) << (f.ok ? u32(sizeText(f.size)) : u32(f.error));
            y = drawLines(buf, r, y, sf, line, f.ok ? textColor : OPDSUI_LABEL_COLOR, true);
        }
        // the battery
        lString32 note(_("Wi-Fi uses the battery: the reader does not sleep while the transfer is on. It stops with the "
                         "button, when this screen is left, and after $1 minutes without files."));
        char m[16];
        snprintf(m, sizeof(m), "%d", view.idleMinutes);
        note.replaceParam(1, lString32(m));
        if (view.idleMinutes <= 0)
            note = tr("Wi-Fi uses the battery: the reader does not sleep while the transfer is on. It stops with the "
                      "button and when this screen is left.");
        lvRect bottom(r.left, y, r.right, r.bottom);
        const int noteHeight = (int)wrapText(sf, note, r.width(), r.width()).size() * sf->getHeight();
        drawLines(buf, bottom, r.bottom - noteHeight, sf, note, OPDSUI_LABEL_COLOR, true);
    }
};

WtPanel wtPanel;

class WtMenu : public OpdsMenu
{
public:
    WtMenu(CRGUIWindowManager * wm, const lString32 & caption, lvRect & rc) : OpdsMenu(wm, caption, rc, false)
    {
        current = this;
    }
    virtual ~WtMenu()
    {
        if (current == this)
            current = NULL;
        if (wtPanel.menu == this)
            wtPanel.menu = NULL;
    }
    void redrawRows()
    {
        _pageUpdate = false;
        for (int k = 0; k < _items.length(); k++)
            _items[k]->setItemDirty();
        setDirty();
        _wm->update(false);
        _pageUpdate = true;
    }
    static WtMenu * current;
};
WtMenu * WtMenu::current = NULL;

void wtTick()
{
    PbWifiTransfer::instance().tick();
}

char wtKeyBuffer[1024];

void wtKeyboardTyped(char * text)
{
    executeCommand(PB_WT_CMD_TYPED, text != NULL && text[0] != 0 ? 1 : 0);
}

// ------------------------------------------------------------ the transfer

struct mg_context * server = NULL;
int serverPort = 0;
int viewVersion = -1;
long long startedAt = 0;
long long lastAwake = 0;
int lastPercent = -1;
size_t filesLogged = 0;
bool fromSettings = false;

std::string folderSetting()
{
    std::string folder = PB_WT_DEFAULT_FOLDER;
    if (main_win != NULL)
        folder = UnicodeToUtf8(main_win->getProps()->getStringDef(PROP_WT_FOLDER, PB_WT_DEFAULT_FOLDER)).c_str();
    while (folder.size() > 1 && folder[folder.size() - 1] == '/')
        folder.resize(folder.size() - 1);
    return folder.empty() ? std::string(PB_WT_DEFAULT_FOLDER) : folder;
}

int intSetting(const char * name, int def)
{
    return main_win != NULL ? main_win->getProps()->getIntDef(name, def) : def;
}

void showScreen(CRGUIWindowManager * wm)
{
    if (WtMenu::current != NULL)
        wm->closeWindow(WtMenu::current);
    lvRect rc = wm->getScreen()->getRect();
    WtMenu * menu = new WtMenu(wm, tr("Wi-Fi transfer"), rc);
    const int rows = menu->setupRows(true);
    menu->setCloseCommand(PB_WT_CMD_STOP);
    wtPanel.menu = menu;
    // the panel over the rows but the last two: a button to connect Wi-Fi (when it is off), the Stop
    const int panelRows = rows > 3 ? rows - 2 : 1;
    for (int n = 0; n < panelRows; n++) {
        OpdsItem * item = new OpdsItem(menu, 0, lString32::empty_str, lString32::empty_str, OpdsItem::TEXT);
        if (n == panelRows - 1) {
            item->panel = &wtPanel;
            item->panelRows = panelRows;
        }
        menu->addItem(item);
    }
    if (view.address.empty()) {
        OpdsItem * connect = new OpdsItem(menu, PB_WT_CMD_RECONNECT, tr("Connect Wi-Fi"), lString32::empty_str);
        menu->addItem(connect);
    } else {
        menu->addItem(new OpdsItem(menu, 0, lString32::empty_str, lString32::empty_str, OpdsItem::TEXT));
    }
    OpdsItem * stop = new OpdsItem(menu, PB_WT_CMD_STOP, tr("Stop the transfer"), lString32::empty_str);
    stop->button = true;
    menu->addItem(stop);
    activate(wm, menu);
}

/// the state of the server taken for the screen; true when the screen should be drawn again
bool takeView()
{
    // the address of the reader now: it may change when Wi-Fi is connected again
    const std::string ip = serverPort > 0 && (QueryNetwork() & NET_CONNECTED) ? localAddress() : std::string();
    std::string address;
    if (!ip.empty()) {
        char port[16];
        snprintf(port, sizeof(port), ":%d", serverPort);
        address = "http://" + ip + (serverPort == 80 ? std::string() : std::string(port));
    }
    WtLock lock;
    int percent = shared.transfers > 0 && shared.currentTotal > 0 ? (int)(shared.currentDone * 100 / shared.currentTotal) : -1;
    // a percent shown every 10: the e-ink screen is drawn again at most that often for a file
    percent = percent < 0 ? -1 : percent / 10;
    const bool changed = shared.version != viewVersion || address != view.address || percent != lastPercent;
    viewVersion = shared.version;
    lastPercent = percent;
    view.address = address;
    view.folder = shared.folder;
    view.files = shared.files;
    view.current = shared.current;
    view.currentDone = shared.currentDone;
    view.currentTotal = shared.currentTotal;
    view.transfers = shared.transfers;
    view.idleMinutes = intSetting(PROP_WT_IDLE, 10);
    return changed;
}

} // namespace

// ------------------------------------------------------------ PbWifiTransfer

PbWifiTransfer & PbWifiTransfer::instance()
{
    static PbWifiTransfer transfer;
    return transfer;
}

void PbWifiTransfer::setDefaults(CRPropRef props)
{
    props->setStringDef(PROP_WT_FOLDER, PB_WT_DEFAULT_FOLDER);
    props->setIntDef(PROP_WT_PORT, 8080);
    props->setIntDef(PROP_WT_IDLE, 10);
}

bool PbWifiTransfer::running()
{
    return server != NULL;
}

void PbWifiTransfer::stopNow(const char * why)
{
    if (server == NULL)
        return;
    const long long t = nowMs();
    mg_stop(server);
    server = NULL;
    int ok = 0;
    {
        WtLock lock;
        for (size_t i = 0; i < shared.files.size(); i++)
            if (shared.files[i].ok)
                ok++;
    }
    CRLog::info("transfer: stopped (%s) after %lld s, %d files taken; the server ended in %lld ms", why,
                (nowMs() - startedAt) / 1000, ok, nowMs() - t);
    pbLogStep("transfer stopped");
    // the screen names an address nobody answers at any more: it goes with the server (a stop from
    // the event of the firmware, when the program leaves the screen, had left it open)
    if (WtMenu::current != NULL)
        WtMenu::current->getWindowManager()->closeWindow(WtMenu::current);
    if (ok > 0)
        pbRequestLibraryScan();
}

void PbWifiTransfer::tick()
{
    if (server == NULL)
        return;
    // the files taken since the last tick to the log, from the thread of the screen
    {
        WtLock lock;
        for (; filesLogged < shared.files.size(); filesLogged++) {
            const WtFile & f = shared.files[filesLogged];
            CRLog::info("transfer: %s %s, %lld bytes, %lld ms%s%s", f.ok ? "taken" : "refused", f.name.c_str(), f.size,
                        f.ms, f.ok ? "" : ": ", f.ok ? "" : f.error.c_str());
        }
    }
    const long long now = nowMs();
    if (now - lastAwake > 50000) {
        lastAwake = now;
        keepAwake();
    }
    // the stop after the minutes without files
    const int idle = intSetting(PROP_WT_IDLE, 10);
    long long last;
    int transfers;
    {
        WtLock lock;
        last = shared.lastActivity;
        transfers = shared.transfers;
    }
    CRGUIWindowManager * wm = WtMenu::current != NULL ? WtMenu::current->getWindowManager() : NULL;
    if (idle > 0 && transfers == 0 && now - last > idle * 60000LL) {
        const bool onScreen = wm != NULL;
        stopNow("no files for the minutes of the settings");
        if (onScreen) {
            // as the button does: back to the settings it was started from, the screen drawn again
            executeCommand(PB_WT_CMD_STOP, 0);
            lString32 text(_("The Wi-Fi transfer is stopped: no files for $1 minutes."));
            char m[16];
            snprintf(m, sizeof(m), "%d", idle);
            text.replaceParam(1, lString32(m));
            pbMessageLater(ICON_INFORMATION, "CoolReader", UnicodeToUtf8(text).c_str(), 4000);
        }
        return;
    }
    if (WtMenu::current != NULL && wm != NULL && wm->getTopVisibleWindow() == WtMenu::current) {
        const bool wasOn = !view.address.empty();
        if (takeView()) {
            // the row of the Wi-Fi button changes with the network: the screen made again
            if (wasOn != !view.address.empty())
                showScreen(wm);
            else
                WtMenu::current->redrawRows();
        }
    }
    SetWeakTimer("CR3WtTick", wtTick, 1000);
}

bool PbWifiTransfer::onCommand(CRGUIWindowManager * wm, int command, int params)
{
    switch (command) {
    case PB_WT_CMD_START: {
        fromSettings = params == 1;
        if (server != NULL) {
            takeView();
            showScreen(wm);
            return true;
        }
        if (!(QueryNetwork() & NET_CONNECTED)) {
            const int rc = pbNetConnect();
            CRLog::info("transfer: NetConnect(NULL) = %d, QueryNetwork() = 0x%x", rc, QueryNetwork());
            if (rc != NET_OK) {
                pbMessageLater(ICON_WARNING, "CoolReader", _("No network connection. Turn on Wi-Fi and try again."), 4000);
                return true;
            }
        }
        const std::string folder = folderSetting();
        LVCreateDirectory(u32(folder));
        // the texts of the page and of the answers, in the language of the program
        std::string page = pageTemplate;
        page = replaceAll(page, "@TITLE@", htmlEscape(_("CoolReader: books to the reader")));
        lString32 folderText(_("The files go to the folder $1."));
        folderText.replaceParam(1, u32(folder));
        page = replaceAll(page, "@FOLDER@", htmlEscape(UnicodeToUtf8(folderText).c_str()));
        page = replaceAll(page, "@DROP@", htmlEscape(_("Drop files here")));
        page = replaceAll(page, "@CHOOSE@", htmlEscape(_("Choose files")));
        page = replaceAll(page, "@WAITING@", jsonEscape(_("waiting")));
        page = replaceAll(page, "@FAILED@", jsonEscape(_("not sent")));
        pageText = page;
        pageFolder = folder;
        msgNoSize = _("The browser did not tell the size of the file.");
        msgNoRoom = _("Not enough room on the reader.");
        msgTooBig = _("The memory of the reader takes no file of 4 GB or more.");
        msgWriteError = _("The file cannot be written on the reader.");
        msgBroken = _("The transfer broke off.");
        msgTaken = _("Taken");
        unitGb = _("GB");
        unitMb = _("MB");
        unitKb = _("KB");
        freeFormat = _("Free on the reader: $1");
        {
            WtLock lock;
            shared.folder = folder;
            shared.files.clear();
            shared.reserved = 0;
            shared.transfers = 0;
            shared.parts = 0;
            shared.lastActivity = nowMs();
            shared.version++;
        }
        filesLogged = 0;
        mg_init_library(0);
        const int port = intSetting(PROP_WT_PORT, 8080);
        for (int p = port; p < port + 10 && server == NULL; p++) {
            char ports[16];
            snprintf(ports, sizeof(ports), "%d", p);
            const char * options[] = { "listening_ports", ports, "num_threads", "3", "request_timeout_ms", "120000",
                                       "enable_directory_listing", "no", NULL };
            struct mg_callbacks callbacks;
            memset(&callbacks, 0, sizeof(callbacks));
            server = mg_start(&callbacks, NULL, options);
            if (server != NULL)
                serverPort = p;
            else
                CRLog::info("transfer: the port %d is taken", p);
        }
        if (server == NULL) {
            pbMessageLater(ICON_WARNING, "CoolReader", _("The transfer could not start: the ports are taken."), 4000);
            return true;
        }
        mg_set_request_handler(server, "/$", pageHandler, NULL);
        mg_set_request_handler(server, "/upload$", uploadHandler, NULL);
        mg_set_request_handler(server, "/check$", checkHandler, NULL);
        mg_set_request_handler(server, "/info$", infoHandler, NULL);
        startedAt = nowMs();
        lastAwake = 0;
        viewVersion = -1;
        lastPercent = -1;
        takeView();
        CRLog::info("transfer: started at %s, port %d, folder %s", view.address.c_str(), serverPort, folder.c_str());
        pbLogStep("transfer started");
        showScreen(wm);
        SetWeakTimer("CR3WtTick", wtTick, 1000);
        return true;
    }
    case PB_WT_CMD_STOP:
        stopNow("Stop");
        // the screen without a server (the transfer could not start again): closed here
        if (WtMenu::current != NULL)
            wm->closeWindow(WtMenu::current);
        if (fromSettings) {
            fromSettings = false;
            wm->postCommand(MCMD_SETTINGS, PB_WT_CMD_START);
        }
        return true;
    case PB_WT_CMD_RECONNECT: {
        const int rc = pbNetConnect();
        CRLog::info("transfer: Wi-Fi again: NetConnect(NULL) = %d, QueryNetwork() = 0x%x", rc, QueryNetwork());
        takeView();
        showScreen(wm);
        return true;
    }
    case PB_WT_CMD_FOLDER: {
        const std::string folder = folderSetting();
        strncpy(wtKeyBuffer, folder.c_str(), sizeof(wtKeyBuffer) - 1);
        wtKeyBuffer[sizeof(wtKeyBuffer) - 1] = 0;
        pbOpenKeyboard(_("Folder for the books sent over Wi-Fi"), wtKeyBuffer, sizeof(wtKeyBuffer) - 1, wtKeyboardTyped);
        return true;
    }
    case PB_WT_CMD_TYPED: {
        std::string value = wtKeyBuffer;
        while (!value.empty() && (value[value.size() - 1] == ' ' || value[value.size() - 1] == '/'))
            value.resize(value.size() - 1);
        while (!value.empty() && value[0] == ' ')
            value = value.substr(1);
        if (params != 0 && !value.empty() && main_win != NULL) {
            if (value[0] != '/')
                value = std::string(PB_WT_DEFAULT_FOLDER) + "/" + value;
            main_win->getProps()->setString(PROP_WT_FOLDER, u32(value));
            main_win->saveSettings(lString32());
            CRLog::info("transfer: the folder is %s", value.c_str());
        }
        wm->postCommand(MCMD_SETTINGS, PB_WT_CMD_FOLDER);
        return true;
    }
    }
    return false;
}
