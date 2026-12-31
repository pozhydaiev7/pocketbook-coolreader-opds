// The firmware library of the reader (libinkview) for a PC: the 109 functions the program uses, so that
// the very program of the package (an ARM binary) runs under qemu-arm. The screen is a buffer in memory; a script
// taps, answers the menus and the questions of the firmware and takes pictures of the screen; every
// update of the e-ink screen is written down. run.sh builds and starts it; the script language is
// described there. What the firmware draws itself (menus, questions) is a plain box here.
#include <signal.h>
#include <ucontext.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <inkview.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <algorithm>
#include <deque>
#include <map>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <vector>

static int W = 1404, H = 1872;
static icanvas canvas;
static FILE * script, * out;
static std::string shots;
static iv_handler handler;
static bool quit;

static long long now()
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}
static long long started;
static void say(const char * f, ...)
{
    va_list a;
    va_start(a, f);
    fprintf(out, "%6lld ", now() - started);
    vfprintf(out, f, a);
    fputc('\n', out);
    fflush(out);
    va_end(a);
}
static void setup()
{
    if (canvas.addr != NULL)
        return;
    started = now();
    const char * size = getenv("UI_SIZE");
    if (size != NULL)
        sscanf(size, "%dx%d", &W, &H);
    out = fopen(getenv("UI_LOG") ? getenv("UI_LOG") : "/tmp/ui.log", "w");
    script = fopen(getenv("UI_SCRIPT") ? getenv("UI_SCRIPT") : "/tmp/ui.script", "r");
    shots = getenv("UI_SHOTS") ? getenv("UI_SHOTS") : "/tmp";
    canvas.width = canvas.scanline = W;
    canvas.height = H;
    canvas.depth = 8;
    canvas.clipx2 = W - 1;
    canvas.clipy2 = H - 1;
    canvas.addr = (unsigned char *)malloc(W * H);
    memset(canvas.addr, 255, W * H);
}
static int gray(int c) { return (((c >> 16) & 255) * 77 + ((c >> 8) & 255) * 150 + (c & 255) * 29) >> 8; }
static void put(int x, int y, int v) { if (x >= 0 && y >= 0 && x < W && y < H) canvas.addr[y * W + x] = v; }

// ---- text
static FT_Library ft;
static std::map<std::string, FT_Face> faces;
static ifont * current;
static FT_Face faceOf(const ifont * f)
{
    if (ft == NULL)
        FT_Init_FreeType(&ft);
    const std::string dir = getenv("UI_FONTS") ? getenv("UI_FONTS") : "/fonts";
    const std::string file = dir + (f != NULL && f->isbold ? "/arialbd.ttf" : "/arial.ttf");
    FT_Face & face = faces[file];
    if (face == NULL && FT_New_Face(ft, file.c_str(), 0, &face) != 0) {
        say("NO FONT %s", file.c_str());
        exit(3);
    }
    FT_Set_Pixel_Sizes(face, 0, f != NULL ? f->size : 24);
    return face;
}
static int text(const ifont * f, int x, int y, const char * s, bool draw)
{
    FT_Face face = faceOf(f);
    const int base = y + face->size->metrics.ascender / 64, color = f != NULL ? gray(f->color) : 0, x0 = x;
    for (const unsigned char * p = (const unsigned char *)(s ? s : ""); *p;) {
        unsigned c = *p++;
        if (c >= 0xC0) {
            int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
            c &= 0x3F >> n;
            while (n-- > 0 && *p)
                c = c << 6 | (*p++ & 0x3F);
        }
        if (FT_Load_Char(face, c, FT_LOAD_RENDER) != 0)
            continue;
        const FT_GlyphSlot g = face->glyph;
        if (draw)
            for (unsigned r = 0; r < (unsigned)g->bitmap.rows; r++)
                for (unsigned k = 0; k < (unsigned)g->bitmap.width; k++) {
                    const int a = g->bitmap.buffer[r * g->bitmap.pitch + k], px = x + g->bitmap_left + k, py = base - g->bitmap_top + r;
                    if (a && px >= 0 && py >= 0 && px < W && py < H)
                        put(px, py, canvas.addr[py * W + px] + (color - canvas.addr[py * W + px]) * a / 255);
                }
        x += g->advance.x / 64;
    }
    return x - x0;
}

// ---- windows of the firmware: one at a time
enum Kind { NONE, MENU, QUESTION, PROGRESS, MESSAGE, KEYS };
static Kind open_ = NONE;
static std::vector<unsigned char> under;
static iv_menuhandler menuProc;
static iv_dialoghandler answerProc;
static iv_keyboardhandler keysProc;
static char * keysBuffer;
static int keysMax;
static long long messageEnd;
struct Item { int index, type; std::string text; };
static std::vector<Item> items;
struct Event { iv_handler h; int type, a, b; };
static std::deque<Event> events;
static void post(int type, int a = 0, int b = 0) { Event e = { handler, type, a, b }; events.push_back(e); }

static void closeWindow()
{
    if (open_ != NONE && !under.empty())
        memcpy(canvas.addr, &under[0], under.size());
    open_ = NONE;
}
static void window(Kind kind, const std::vector<std::string> & all, int top)
{
    if (open_ != NONE) {
        if (open_ != MESSAGE && kind != open_)
            say("WARNING: a window of the firmware (%d) opened over another (%d)", kind, open_);
        closeWindow();
    }
    under.assign(canvas.addr, canvas.addr + W * H);
    open_ = kind;
    ifont f;
    memset(&f, 0, sizeof(f));
    f.size = W / 44;
    const int line = f.size * 3 / 2, x = W / 8, w = W * 3 / 4;
    std::vector<std::string> lines;     // broken between the words, as the firmware does
    for (size_t i = 0; i < all.size(); i++) {
        std::string row, rest = all[i];
        while (!rest.empty()) {
            const size_t space = rest.find(' ', 1);
            const std::string word = rest.substr(0, space);
            if (!row.empty() && text(&f, 0, 0, (row + word).c_str(), false) > w - 2 * line) {
                lines.push_back(row);
                row = word.substr(word[0] == ' ' ? 1 : 0);
            } else
                row += word;
            rest = space == std::string::npos ? "" : rest.substr(space);
        }
        lines.push_back(row);
    }
    const int h = line * ((int)lines.size() + 1);
    if (top < 0 || top + h > H)
        top = top < 0 ? (H - h) / 2 : H - h;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            put(x + i, top + j, i < 3 || j < 3 || i >= w - 3 || j >= h - 3 ? 0 : 255);
    for (size_t i = 0; i < lines.size(); i++)
        text(&f, x + line, top + line / 2 + (int)i * line, lines[i].c_str(), true);
}
static std::vector<std::string> split(const std::string & s)
{
    std::vector<std::string> r;
    size_t a = 0;
    for (;;) {
        const size_t b = s.find('\n', a);
        r.push_back(s.substr(a, b == std::string::npos ? b : b - a));
        if (b == std::string::npos)
            return r;
        a = b + 1;
    }
}
static std::string flat(std::string s) { std::replace(s.begin(), s.end(), '\n', '|'); return s; }

// ---- timers
struct Timer { std::string name; iv_timerproc proc; long long at; };
static std::vector<Timer> timers;
static std::map<std::string, int> fired;    // how often a timer has come since the last command: one that comes again and again is no work
static void setTimer(const char * name, iv_timerproc proc, int ms)
{
    for (size_t i = 0; i < timers.size(); i++)
        if (timers[i].name == name) {
            timers.erase(timers.begin() + i);
            break;
        }
    if (ms > 0) {
        Timer t = { name, proc, now() + ms };
        timers.push_back(t);
    }
}

static void picture(const std::string & name)
{
    FILE * f = fopen((shots + "/" + name + ".pgm").c_str(), "wb");
    if (f == NULL) {
        say("NO PICTURE %s", name.c_str());
        return;
    }
    fprintf(f, "P5 %d %d 255\n", W, H);
    fwrite(canvas.addr, 1, W * H, f);
    fclose(f);
    say("shot %s", name.c_str());
}

/// the timers that are due; the firmware runs them inside UpdateProgressbar too
static bool runTimers()
{
    const long long t = now();
    for (size_t i = 0; i < timers.size(); i++)
        if (timers[i].at <= t) {
            iv_timerproc p = timers[i].proc;
            fired[timers[i].name]++;
            timers.erase(timers.begin() + i);
            if (p) p();
            return true;
        }
    return false;
}

static iv_mtinfo touch[5];
static long long resume;
static long long waitFrom;              // a "wait" goes on since then; 0: no
static long long lastUpdate;
static std::deque<std::string> later;   // the parts of a touch

static void command(const std::string & line)
{
    char word[32] = "", rest[1024] = "";
    int a = 0, b = 0, c = 0, d = 0;
    if (sscanf(line.c_str(), "%31s %1023[^\n]", word, rest) < 1 || word[0] == '#')
        return;
    const std::string w = word;
    sscanf(rest, "%d %d %d %d", &a, &b, &c, &d);
    if (w[0] != '.') {
        say("> %s", line.c_str());
        fired.clear();      // (a timer used once by many commands is not one that comes again and again)
    }
    resume = now() + 350;
    if (w == "wait") { waitFrom = now(); resume = waitFrom + a; return; }
    if (w == "pause") { resume = now() + a; return; }     // a "wait" that UI_FAST does not cut
    if (w == "shot") { picture(rest); resume = now(); return; }
    if (w == "quit") { post(EVT_EXIT); quit = true; return; }
    if (w == "key") { post(EVT_KEYDOWN, a, 0); post(EVT_KEYUP, a, 0); return; }
    if (w == "tap" || w == "long" || w == "swipe") {
        if (open_ == MESSAGE) { closeWindow(); post(EVT_SHOW); }
        else if (open_ != NONE) { say("FAIL: a touch while a window of the firmware (%d) is open", open_); return; }
        char s[96];
        snprintf(s, sizeof(s), ".down %d %d", a, b); later.push_back(s);
        if (w == "long") { later.push_back(".pause 650"); snprintf(s, sizeof(s), ".long %d %d", a, b); later.push_back(s); }
        if (w == "swipe") for (int i = 1; i <= 4; i++) { snprintf(s, sizeof(s), ".move %d %d", a + (c - a) * i / 4, b + (d - b) * i / 4); later.push_back(s); a += 0; }
        if (w == "swipe") snprintf(s, sizeof(s), ".up %d %d", c, d); else snprintf(s, sizeof(s), ".up %d %d", a, b);
        later.push_back(s);
        resume = now();
        return;
    }
    if (w == ".pause") { resume = now() + a; return; }
    if (w == ".down") { post(EVT_POINTERDOWN, a, b); resume = now() + 60; return; }
    if (w == ".move") { post(EVT_POINTERMOVE, a, b); resume = now() + 30; return; }
    if (w == ".long") { post(EVT_POINTERLONG, a, b); resume = now() + 150; return; }
    if (w == ".up") { post(EVT_POINTERUP, a, b); return; }
    if (w == "menu") {      // a row of the menu by its text; "-": closed without a choice
        if (open_ != MENU) { say("FAIL: no menu is open"); return; }
        int index = -1;
        const std::string want = rest;
        for (size_t i = 0; i < items.size(); i++)
            if (want != "-" && items[i].text.find(want) != std::string::npos && index < 0) {
                if ((items[i].type & ITEM_TYPEMASK) == ITEM_INACTIVE) say("FAIL: the row \"%s\" is off", want.c_str());
                index = items[i].index;
            }
        if (index < 0 && want != "-") say("FAIL: no row \"%s\"", want.c_str());
        iv_menuhandler p = menuProc;
        closeWindow();
        if (p) p(index);
        post(EVT_SHOW);
        return;
    }
    if (w == "answer") {
        if (open_ != QUESTION && open_ != PROGRESS) { say("FAIL: no question is open"); return; }
        iv_dialoghandler p = answerProc;
        closeWindow();
        if (p) p(a);
        return;
    }
    if (w == "type") {
        if (open_ != KEYS) { say("FAIL: no keyboard is open"); return; }
        strncpy(keysBuffer, rest, keysMax);
        keysBuffer[keysMax] = 0;
        closeWindow();
        if (keysProc) keysProc(keysBuffer);
        return;
    }
    if (w == "expect") {    // a window of the firmware must be open, with this text
        std::string all;
        for (size_t i = 0; i < items.size(); i++) all += items[i].text + "|";
        if (open_ == NONE || all.find(rest) == std::string::npos) say("FAIL: expected \"%s\", there is \"%s\"", rest, open_ == NONE ? "nothing" : flat(all).c_str());
        else say("ok: \"%s\"", rest);
        resume = now();
        return;
    }
    say("FAIL: unknown command %s", word);
}

static void crashed(int number, siginfo_t * info, void * context)
{
    const mcontext_t & m = ((ucontext_t *)context)->uc_mcontext;
    fprintf(stderr, "CRASH at the end: signal %d, address %p, pc %08lx, lr %08lx, stack:", number, info->si_addr, m.arm_pc, m.arm_lr);
    const unsigned long * sp = (const unsigned long *)m.arm_sp;
    for (int i = 0, n = 0; i < 400 && n < 24; i++)
        if (sp[i] > 0x10000 && sp[i] < 0x900000) { fprintf(stderr, " %08lx", sp[i]); n++; }
    fprintf(stderr, "\n");
}

static void step()
{
    const long long t = now();
    if (runTimers())
        return;
    if (open_ == MESSAGE && t > messageEnd) {
        closeWindow();
        post(EVT_SHOW);
    }
    if (!events.empty()) {
        const Event e = events.front();
        events.pop_front();
        if (e.type >= EVT_POINTERUP && e.type <= EVT_POINTERMOVE) { touch[0].active = e.type != EVT_POINTERUP; touch[0].x = e.a; touch[0].y = e.b; }
        if (e.h) e.h(e.type, e.a, e.b);
        return;
    }
    // UI_FAST=1: a "wait" ends when the program has nothing to do: no event, no timer of its own that comes before the
    // end of the wait, no message, and the screen as it was for a while. (Work in a thread is not seen: the scripts
    // of the network are run without it.)
    static const bool fast = getenv("UI_FAST") != NULL;
    if (fast && waitFrom != 0 && t < resume && open_ != MESSAGE && t - waitFrom > 150 && t - lastUpdate > 120) {
        bool idle = true;
        for (size_t i = 0; i < timers.size(); i++)
            idle = idle && (timers[i].at > resume || (fired[timers[i].name] > 3 && timers[i].name != "CR3FmScan"));
        if (idle)
            resume = t;
    }
    if (t >= resume && !quit) {
        waitFrom = 0;
        if (!later.empty()) {
            const std::string l = later.front();
            later.pop_front();
            command(l);
            return;
        }
        char line[1200];
        if (script == NULL || fgets(line, sizeof(line), script) == NULL) {
            say("the script is over");
            post(EVT_EXIT);
            quit = true;
            return;
        }
        line[strcspn(line, "\r\n")] = 0;
        command(line);
        return;
    }
    usleep(3000);
}

// the program draws while a window of the firmware is open: on the reader it stays open, unseen, and takes
// every touch. (The rows of the clock are beside the window; a message goes by itself.)
static void update(const char * what, int x, int y, int w, int h)
{
    say("update %s %d,%d %dx%d", what, x, y, w, h);
    lastUpdate = now();
    // UI_FRAMES: every small update (the frames of the sign of a long work) is a picture too
    static int frames = 0;
    if (getenv("UI_FRAMES") && w < W / 2 && h < H / 2 && frames < 40) {
        char name[32];
        snprintf(name, sizeof(name), "frame%02d", ++frames);
        picture(name);
    }
    if (open_ == MESSAGE && h > H / 4)
        open_ = NONE;
    else if (open_ != NONE && open_ != MESSAGE && h > 40)
        say("FAIL: the screen is updated under a window of the firmware (%d)", open_);
}

struct iconfig_s_fake { std::string path; std::map<std::string, std::string> v; };

extern "C" {
// what the reader has: no motion sensor, the keys and the screen of an InkPad 4
static int deviceNone() { return 0; }
static int deviceYes() { return 1; }
int (*_device_gyroscope)() = deviceNone;
int (*_device_display)() = deviceYes;
int (*_device_keyboard)() = deviceYes;
ifont * header_font;    // the font of the titles of the firmware
ifont * OpenFont(const char *, int, int);
void OpenScreen() { setup(); if (header_font == NULL) header_font = OpenFont("LiberationSans-Bold", 30, 1); }
icanvas * GetCanvas() { setup(); return &canvas; }
int ScreenWidth() { setup(); return W; }
int ScreenHeight() { setup(); return H; }
int PanelHeight() { return W / 14; }
// UI_DEPTH: the bits a pixel of the screen, 8 by itself
int GetHardwareDepth() { return getenv("UI_DEPTH") ? atoi(getenv("UI_DEPTH")) : 8; }
void ClearScreen() { memset(canvas.addr, 255, W * H); }
void FullUpdate() { update("FULL", 0, 0, W, H); }
void SoftUpdate() { update("soft", 0, 0, W, H); }
void PartialUpdate(int x, int y, int w, int h) { update("partial", x, y, w, h); }
void PartialUpdateBW(int x, int y, int w, int h) { update("bw", x, y, w, h); }
void FillArea(int x, int y, int w, int h, int c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) put(x + i, y + j, gray(c)); }
void InvertArea(int x, int y, int w, int h) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (x + i >= 0 && y + j >= 0 && x + i < W && y + j < H) canvas.addr[(y + j) * W + x + i] ^= 0xFF; }
void DimArea(int x, int y, int w, int h, int color) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if ((i + j) & 1) put(x + i, y + j, color & 0xFF); }
void DrawCircle(int x0, int y0, int r, int c)
{
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r) put(x0 + x, y0 + y, gray(c));
}
ibitmap * NewBitmap(int w, int h)
{
    ibitmap * b = (ibitmap *)calloc(1, sizeof(ibitmap) + w * h + 4);
    b->width = w; b->height = h; b->depth = 8; b->scanline = w;
    memset(b->data, 255, w * h);
    return b;
}
ibitmap * BitmapFromScreen(int x, int y, int w, int h)
{
    ibitmap * b = NewBitmap(w, h);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (x + i >= 0 && x + i < W && y + j >= 0 && y + j < H) b->data[j * w + i] = canvas.addr[(y + j) * W + x + i];
    return b;
}
static int pixel(const unsigned char * d, int depth, int scan, int x, int y)
{
    depth &= 0x3F;
    if (depth == 8) return d[y * scan + x];
    if (depth == 4) return ((d[y * scan + x / 2] >> (x & 1 ? 0 : 4)) & 15) * 17;
    if (depth == 2) return ((d[y * scan + x / 4] >> (6 - (x & 3) * 2)) & 3) * 85;
    if (depth == 1) return ((d[y * scan + x / 8] >> (7 - (x & 7))) & 1) * 255;
    if (depth == 24) { const unsigned char * p = d + y * scan + x * 3; return (p[0] + p[1] + p[2]) / 3; }
    return 128;
}
void StretchBitmap(int x, int y, int w, int h, const ibitmap * s, int)
{
    if (s == NULL) return;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) put(x + i, y + j, pixel(s->data, s->depth, s->scanline, i * s->width / w, j * s->height / h));
}
void DrawBitmap(int x, int y, const ibitmap * s) { if (s) StretchBitmap(x, y, s->width, s->height, s, 0); }
void Stretch(const unsigned char * s, int f, int sw, int sh, int scan, int dx, int dy, int dw, int dh, int)
{
    for (int j = 0; j < dh; j++) for (int i = 0; i < dw; i++) put(dx + i, dy + j, pixel(s, f, scan, i * sw / dw, j * sh / dh));
}
ibitmap * LoadBitmap(const char *) { return NULL; }
int SaveBitmap(const char *, const ibitmap *) { return 1; }
ibitmap * GetResource(const char *, const ibitmap * d) { return (ibitmap *)d; }
ibitmap * GetBookCover(const char *, int, int) { return NULL; }
const char * GetThemeString(const char *, const char * d) { return d; }
// UI_TEXTS: a file of lines "@Name=text", the texts of the firmware in a language (the pictures of the manuals)
const char * GetLangText(const char * s)
{
    static std::map<std::string, std::string> texts;
    static bool read = false;
    if (!read) {
        read = true;
        FILE * f = getenv("UI_TEXTS") ? fopen(getenv("UI_TEXTS"), "rb") : NULL;
        char line[512];
        while (f != NULL && fgets(line, sizeof(line), f)) {
            char * eq = strchr(line, '=');
            if (eq == NULL) continue;
            line[strcspn(line, "\r\n")] = 0; *eq = 0; texts[line] = eq + 1;
        }
        if (f != NULL) fclose(f);
    }
    const std::map<std::string, std::string>::const_iterator t = texts.find(s ? s : "");
    return t != texts.end() ? t->second.c_str() : s;
}
char * iv_get_default_font(FONT_TYPE) { return (char *)"LiberationSans"; }
ifont * OpenFont(const char * name, int size, int aa)
{
    setup();
    ifont * f = (ifont *)calloc(1, sizeof(ifont));
    f->name = strdup(name ? name : ""); f->family = strdup(f->name); f->size = size; f->aa = aa;
    f->isbold = strstr(f->name, "Bold") != NULL || strstr(f->name, ",B") != NULL;
    const FT_Face face = faceOf(f);
    f->height = f->linespacing = face->size->metrics.height / 64; f->baseline = face->size->metrics.ascender / 64;
    return f;
}
void CloseFont(ifont * f) { if (f == current) current = NULL; free(f); }
void SetFont(const ifont * f, int c) { current = (ifont *)f; if (current) current->color = c; }
int StringWidth(const char * s) { return text(current, 0, 0, s, false); }
void DrawString(int x, int y, const char * s) { text(current, x, y, s, true); }
int DrawPanel(const ibitmap *, const char *, const char *, int) { return 0; }

void SetWeakTimer(const char * n, iv_timerproc p, int ms) { setTimer(n, p, ms); }
void SetHardTimer(const char * n, iv_timerproc p, int ms) { setTimer(n, p, ms); }
void ClearTimer(iv_timerproc p) { for (size_t i = timers.size(); i-- > 0;) if (timers[i].proc == p) timers.erase(timers.begin() + i); }
void SendEvent(iv_handler h, int t, int a, int b) { Event e = { h, t, a, b }; events.push_back(e); }
int SendEventTo(int, int, int, int) { return 0; }
void FlushEvents() {}
void InkViewMain(iv_handler h)
{
    setup();
    handler = h;
    post(EVT_INIT); post(EVT_SHOW);
    resume = now() + 1500;
    while (!(quit && events.empty()))
        step();
    say("the program has left its loop");
    // a crash after this is not in the log of the program, which is closed by then: the addresses for addr2line
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = crashed;
    sa.sa_flags = SA_SIGINFO | SA_RESETHAND;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);
}
void CloseApp() { say("CloseApp"); if (!quit) { quit = true; post(EVT_EXIT); } }

void OpenMenu(imenu * m, int, int, int y, iv_menuhandler p)
{
    items.clear();
    std::vector<std::string> lines;
    for (; m->type; m++) {
        Item i = { m->index, m->type, m->text ? m->text : "" };
        items.push_back(i);
        const int t = m->type & ITEM_TYPEMASK;
        lines.push_back((t == ITEM_INACTIVE ? "( " : t == ITEM_HEADER ? "# " : "") + i.text + (t == ITEM_INACTIVE ? " )" : t == ITEM_SUBMENU ? "  >" : ""));
        if (t == ITEM_SUBMENU && m->submenu)
            for (imenu * s = m->submenu; s->type; s++) { Item k = { s->index, s->type, s->text ? s->text : "" }; items.push_back(k); }
    }
    window(MENU, lines, y);
    menuProc = p;
    std::string all;
    for (size_t i = 0; i < lines.size(); i++) all += lines[i] + "|";
    say("menu of the firmware: %s", flat(all).c_str());
}
void OpenMenu3x3(const ibitmap * b, const char * t[9], iv_menuhandler p)
{
    items.clear();
    std::vector<std::string> none(9);
    window(MENU, none, -1);
    if (b) DrawBitmap((W - b->width) / 2, (H - b->height) / 2, b);
    for (int i = 0; i < 9; i++) { Item k = { i, ITEM_ACTIVE, t[i] ? t[i] : "" }; items.push_back(k); }
    menuProc = p;
    say("quick menu");
}
static void ask(const char * title, const char * t, const std::string & buttons, iv_dialoghandler p, Kind kind)
{
    items.clear();
    Item i = { 0, ITEM_ACTIVE, t ? t : "" };
    items.push_back(i);
    std::vector<std::string> lines = split(t ? t : "");
    lines.insert(lines.begin(), title ? title : "");
    lines.push_back(buttons);
    window(kind, lines, -1);
    answerProc = p;
    say("%s: %s %s", kind == QUESTION ? "question" : kind == PROGRESS ? "progress" : "message", flat(t ? t : "").c_str(), buttons.c_str());
}
void Dialog(int, const char * title, const char * t, const char * a, const char * b, iv_dialoghandler p)
{ ask(title, t, std::string("[") + (a ? a : "") + "] [" + (b ? b : "") + "]", p, QUESTION); }
void Dialog3(int, const char * title, const char * t, const char * a, const char * b, const char * c, iv_dialoghandler p)
{ ask(title, t, std::string("[") + (a ? a : "") + "] [" + (b ? b : "") + "] [" + (c ? c : "") + "]", p, QUESTION); }
void CloseDialog() { if (open_ == QUESTION || open_ == PROGRESS) closeWindow(); }
void Message(int, const char * title, const char * t, int ms) { ask(title, t, "", NULL, MESSAGE); messageEnd = now() + ms; }
void OpenProgressbar(int, const char * title, const char * t, int, iv_dialoghandler p) { ask(title, t, "[Cancel]", p, PROGRESS); }
int UpdateProgressbar(const char * t, int percent)
{
    say("progress %d%% %s", percent, t ? t : "");
    while (runTimers()) {}
    // UI_STOP_AT: the person closes the window at this percent
    const char * stop = getenv("UI_STOP_AT");
    if (stop && open_ == PROGRESS && percent >= atoi(stop)) { iv_dialoghandler p = answerProc; closeWindow(); if (p) p(1); return 1; }
    return 0;
}
void CloseProgressbar() { if (open_ == PROGRESS) closeWindow(); }
void OpenKeyboard(const char * title, char * b, int n, int, iv_keyboardhandler p)
{
    items.clear();
    Item i = { 0, ITEM_ACTIVE, title ? title : "" };
    items.push_back(i);
    std::vector<std::string> lines;
    lines.push_back(title ? title : ""); lines.push_back(b ? b : ""); lines.push_back("[ keyboard ]");
    window(KEYS, lines, H * 2 / 3);
    keysBuffer = b; keysMax = n; keysProc = p;
    say("keyboard: %s [%s]", title ? title : "", b ? b : "");
}
void OpenCustomKeyboard(const char *, const char * t, char * b, int n, int f, iv_keyboardhandler p) { OpenKeyboard(t, b, n, f, p); }
void ShowHourglassForce() { say("hourglass"); }
void ShowPureHourglassForce() { say("hourglass"); }
void HideHourglass() {}

iconfig * OpenConfig(const char * path, iconfigedit *)
{
    iconfig_s_fake * c = new iconfig_s_fake;
    c->path = path;
    FILE * f = fopen(path, "r");
    char line[4096];
    while (f && fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        char * eq = strchr(line, '=');
        if (eq) { *eq = 0; c->v[line] = eq + 1; }
    }
    if (f) fclose(f);
    return (iconfig *)c;
}
int SaveConfig(iconfig * cc)
{
    iconfig_s_fake * c = (iconfig_s_fake *)cc;
    FILE * f = fopen(c->path.c_str(), "w");
    if (f == NULL) return 0;
    for (std::map<std::string, std::string>::iterator i = c->v.begin(); i != c->v.end(); ++i) fprintf(f, "%s=%s\n", i->first.c_str(), i->second.c_str());
    fclose(f);
    return 1;
}
void CloseConfigNoSave(iconfig * c) { delete (iconfig_s_fake *)c; }
void CloseConfig(iconfig * c) { SaveConfig(c); CloseConfigNoSave(c); }
const char * ReadString(iconfig * c, const char * n, const char * d) { iconfig_s_fake * f = (iconfig_s_fake *)c; return f && f->v.count(n) ? f->v[n].c_str() : d; }
int ReadInt(iconfig * c, const char * n, int d) { iconfig_s_fake * f = (iconfig_s_fake *)c; return f && f->v.count(n) ? atoi(f->v[n].c_str()) : d; }
void WriteString(iconfig * c, const char * n, const char * v) { ((iconfig_s_fake *)c)->v[n] = v ? v : ""; }
void NotifyConfigChanged() {}
int iv_unlink(const char * n) { return unlink(n); }

char * GetDeviceModel() { return (char *)"PB743G"; }
char * GetHardwareType() { return (char *)"MX6SLL"; }
char * GetSoftwareVersion() { return (char *)"V743G.6.8.4143"; }
char * GetCurrentProfile() { return NULL; }
// UI_BATTERY: percents, with "+" while it is charged
int GetBatteryPower() { return getenv("UI_BATTERY") ? atoi(getenv("UI_BATTERY")) : 87; }
int IsCharging() { return getenv("UI_BATTERY") && strchr(getenv("UI_BATTERY"), '+') ? 1 : 0; }
int GetOrientation() { return 0; }
void SetOrientation(int) {}
int GetGlobalOrientation() { return 0; }
void SetGlobalOrientation(int) {}
int GetPanelType() { return 0; }
void SetPanelType(int) {}
int QueryTouchpanel() { return getenv("UI_NO_TOUCH") ? 0 : 1; }
int QueryGSensor() { return 0; }
int ReadGSensor(int *, int *, int *) { return 0; }
// the program asks for a file of the firmware to know whether the reader has Wi-Fi: it has
int access(const char * path, int mode) { return strstr(path, "/ebrmain/bin/net") ? 0 : syscall(SYS_access, path, mode); }
int QueryNetwork() { return 0xFFFF; }
int NetConnect(const char *) { return 0; }
iv_mtinfo * GetTouchInfo() { return touch; }
int GetFrontlightState() { return 50; }
void SetFrontlightState(int) {}
void SwitchFrontlightState() {}
int GetVolume() { return 0; }
void SetVolume(int) {}
void SetAutoPowerOff(int) {}
void LockDevice() {}
void GetKeyMapping(const char * a[], const char * b[]) { for (int i = 0; i < 32; i++) a[i] = b[i] = NULL; }
int MultitaskingSupported() { return 1; }
int GetCurrentTask() { return 1; }
int GetTaskList(int *, int) { return 0; }
taskinfo * GetTaskInfo(int) { return NULL; }
int SetActiveTask(int, int) { return 0; }
void OpenTaskList() { say("OpenTaskList"); }
// (asked for by libbookstate of the firmware)
int SendRequest(int, void *, int, int, int) { return -1; }
void OpenControlPanel(control_panel *) { say("OpenControlPanel"); }
void OpenMainMenu() { say("OpenMainMenu"); }
void OpenPlayer() {}
void TogglePlaying() {}
void OpenPageSelector(iv_pageselecthandler) { say("OpenPageSelector"); }
void OpenRotateBox(iv_rotatehandler) { say("OpenRotateBox"); }
int PageSnapshot() { return 0; }
void BookReady(const char *) {}
int OpenBook(const char * p, const char *, int) { say("OpenBook %s", p); return 1; }
char * GetAssociatedFile(const char * n, int) { static char b[1024]; const char * s = strrchr(n, '/'); snprintf(b, sizeof(b), "/mnt/ext1/system/state/%s.dat", s ? s + 1 : n); return b; }
char ** EnumDictionaries() { static char * none[1] = { NULL }; return none; }
int OpenDictionary(const char *) { return 0; }
void CloseDictionary() {}
int LookupWord(const char *, char **, char **) { return 0; }
int LookupNext(char **, char **) { return 0; }
int LookupPrevious(char **, char **) { return 0; }
}
