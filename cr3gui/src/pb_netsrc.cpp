/*
 * The network servers of the file manager. See pb_netsrc.h.
 */
#include "pb_netsrc.h"

#include <crengine.h>
#include <cri18n.h>
#include <lvstreamutils.h>
#include <lvtinydom.h>
#include <crlog.h>

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <map>

#include "web.h"
#include "pb_fileops.h"

extern "C" {
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
}

namespace {

// ------------------------------------------------------------ small helpers

std::string trimmed(const std::string & s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
        a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
        b--;
    return s.substr(a, b - a);
}

std::string lowerAscii(const std::string & s)
{
    std::string r(s);
    for (size_t i = 0; i < r.size(); i++)
        if (r[i] >= 'A' && r[i] <= 'Z')
            r[i] = (char)(r[i] - 'A' + 'a');
    return r;
}

bool startsWith(const std::string & s, const char * head)
{
    return s.compare(0, strlen(head), head) == 0;
}

/// "/a//b/" -> "/a/b"; "" -> "/"
std::string cleanPath(const std::string & path)
{
    std::string r = "/";
    for (size_t i = 0; i < path.size(); i++) {
        const char c = path[i] == '\\' ? '/' : path[i];
        if (c == '/' && r[r.size() - 1] == '/')
            continue;
        r += c;
    }
    if (r.size() > 1 && r[r.size() - 1] == '/')
        r.resize(r.size() - 1);
    return r;
}

std::string nameOfPath(const std::string & path)
{
    std::string p = path;
    while (p.size() > 1 && p[p.size() - 1] == '/')
        p.resize(p.size() - 1);
    const size_t slash = p.rfind('/');
    return slash == std::string::npos ? p : p.substr(slash + 1);
}

std::string tr(const char * text)
{
    return _(text);
}

/// what went wrong with a request, in words for the person
std::string requestError(const WebRequest & rq)
{
    if (rq.curlCode == CURLE_OK) {
        switch (rq.httpCode) {
        case 401:
            return tr("The server did not accept the login and the password.");
        case 403:
            return tr("The server does not give access to this folder or file.");
        case 404:
        case 409:
            return tr("The folder or the file is not on the server.");
        case 405:
            return tr("The server does not allow this here.");
        case 412:
            return tr("There is already a file or a folder of that name.");
        case 507:
            return tr("The server has no room for the file.");
        default: {
            char code[64];
            snprintf(code, sizeof(code), " (HTTP %ld)", rq.httpCode);
            return tr("The server answered with an error.") + code;
        }
        }
    }
    switch (rq.curlCode) {
    case CURLE_COULDNT_RESOLVE_HOST:
        return tr("The server is not found. Check its address and Wi-Fi.");
    case CURLE_COULDNT_CONNECT:
    case CURLE_OPERATION_TIMEDOUT:
        return tr("The server does not answer. Check its address and that it is on.");
    case CURLE_LOGIN_DENIED:
        return tr("The server did not accept the login and the password.");
    case CURLE_REMOTE_ACCESS_DENIED:
        return tr("The server does not give access to this folder or file.");
    case CURLE_REMOTE_FILE_NOT_FOUND:
        return tr("The folder or the file is not on the server.");
    case CURLE_UPLOAD_FAILED:
        return tr("The server did not take the file.");
    case CURLE_WRITE_ERROR:
        return tr("The file cannot be written on the reader.");
    case CURLE_READ_ERROR:
        return tr("The file of the reader cannot be read.");
    case CURLE_ABORTED_BY_CALLBACK:
        return tr("The transfer is stopped.");
    default:
        break;
    }
    if (web::isCertificateError(rq.curlCode))
        return tr("The certificate of the server is not accepted.");
    return tr("Network error:") + " " + rq.error;
}

bool httpOk(const WebRequest & rq)
{
    return rq.curlCode == CURLE_OK && rq.httpCode >= 200 && rq.httpCode < 300;
}

struct ProgressRelay {
    PbNetProgress progress;
    void * data;
};

bool relayProgress(double now, double total, void * data)
{
    ProgressRelay * r = (ProgressRelay *)data;
    return r->progress == NULL || r->progress(now, total, r->data);
}

void setProgress(WebRequest & rq, ProgressRelay & relay, PbNetProgress progress, void * data)
{
    relay.progress = progress;
    relay.data = data;
    if (progress != NULL) {
        rq.progress = relayProgress;
        rq.progressData = &relay;
    }
}

const char * const monthNames[] = { "jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec" };

int monthOf(const std::string & name)
{
    const std::string m = lowerAscii(name.substr(0, 3));
    for (int i = 0; i < 12; i++)
        if (m == monthNames[i])
            return i;
    return -1;
}

long long utcTime(int year, int month, int day, int hour, int minute, int second)
{
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = year - 1900;
    t.tm_mon = month;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_sec = second;
    return (long long)timegm(&t);
}

/// "Sun, 06 Nov 1994 08:49:37 GMT" (WebDAV)
long long httpTime(const std::string & text)
{
    char mon[8] = { 0 };
    int day = 0, year = 0, h = 0, m = 0, s = 0;
    const size_t comma = text.find(',');
    const std::string rest = comma == std::string::npos ? text : text.substr(comma + 1);
    if (sscanf(rest.c_str(), "%d %3s %d %d:%d:%d", &day, mon, &year, &h, &m, &s) != 6 || monthOf(mon) < 0)
        return 0;
    return utcTime(year, monthOf(mon), day, h, m, s);
}

// ------------------------------------------------------------ FTP

class FtpSource : public PbNetSource
{
    std::string _base;  // "ftp://host:port"
    std::string _entry; // the folder the login opens, "" when the server does not tell
    bool _entryKnown;
    int _mlsd;          // -1 not known, 0 the server lists with LIST, 1 with MLSD
public:
    FtpSource(const PbNetServer & s) : PbNetSource(s), _entryKnown(false), _mlsd(-1)
    {
        std::string url = trimmed(s.url);
        if (url.find("://") == std::string::npos)
            url = "ftp://" + url;
        // a path written in the address goes before the start folder
        const size_t slash = url.find('/', url.find("://") + 3);
        if (slash != std::string::npos) {
            const std::string inAddress = url.substr(slash);
            url = url.substr(0, slash);
            if (cleanPath(inAddress) != "/")
                server.folder = cleanPath(inAddress) + cleanPath(server.folder == "/" ? "" : server.folder);
        }
        _base = url;
    }

    std::string full(const std::string & path)
    {
        return cleanPath(cleanPath(server.folder) + "/" + path);
    }

    std::string urlOf(const std::string & path, bool dir)
    {
        std::string p = full(path);
        if (dir && p[p.size() - 1] != '/')
            p += "/";
        return _base + web::escapePath(p);
    }

    void prepare(WebRequest & rq)
    {
        const bool anonymous = server.anonymous || server.user.empty();
        rq.user = anonymous ? "anonymous" : server.user;
        rq.password = anonymous ? "cr3@pocketbook" : server.password;
        rq.activeFtp = server.active;
        rq.connectTimeout = 20;
        rq.timeout = 0;
    }

    static bool fatal(int code)
    {
        return code == CURLE_COULDNT_RESOLVE_HOST || code == CURLE_COULDNT_CONNECT || code == CURLE_LOGIN_DENIED ||
               code == CURLE_OPERATION_TIMEDOUT || code == CURLE_REMOTE_ACCESS_DENIED;
    }

    virtual bool list(const std::string & path, std::vector<PbNetEntry> & entries)
    {
        entries.clear();
        std::string body;
        WebRequest rq;
        prepare(rq);
        bool ok = false;
        if (_mlsd != 0) {
            // MLSD: a list with the kind, the size and the time in one form (RFC 3659)
            rq.method = "MLSD";
            ok = web::request(urlOf(path, true), rq, &body, NULL);
            if (ok) {
                _mlsd = 1;
                parseMlsd(path, body, entries);
                return true;
            }
            if (fatal(rq.curlCode)) {
                error = requestError(rq);
                return false;
            }
            _mlsd = 0;
            CRLog::info("FTP: the server does not list with MLSD (%s), LIST is used", rq.error.c_str());
        }
        WebRequest list;
        prepare(list);
        ok = web::request(urlOf(path, true), list, &body, NULL);
        if (!ok) {
            error = requestError(list);
            return false;
        }
        parseList(path, body, entries);
        return true;
    }

    void parseMlsd(const std::string & path, const std::string & body, std::vector<PbNetEntry> & entries)
    {
        size_t start = 0;
        while (start < body.size()) {
            size_t end = body.find('\n', start);
            if (end == std::string::npos)
                end = body.size();
            std::string line = body.substr(start, end - start);
            start = end + 1;
            if (!line.empty() && line[line.size() - 1] == '\r')
                line.resize(line.size() - 1);
            // "type=file;size=123;modify=20240101120000; name"
            const size_t space = line.find("; ");
            if (space == std::string::npos)
                continue;
            const std::string facts = lowerAscii(line.substr(0, space + 1));
            PbNetEntry e;
            e.name = line.substr(space + 2);
            if (e.name.empty() || e.name == "." || e.name == "..")
                continue;
            std::string type;
            size_t f = 0;
            while (f < facts.size()) {
                size_t semi = facts.find(';', f);
                if (semi == std::string::npos)
                    semi = facts.size();
                const std::string fact = facts.substr(f, semi - f);
                f = semi + 1;
                const size_t eq = fact.find('=');
                if (eq == std::string::npos)
                    continue;
                const std::string key = fact.substr(0, eq), value = fact.substr(eq + 1);
                if (key == "type")
                    type = value;
                else if (key == "size")
                    e.size = atoll(value.c_str());
                else if (key == "modify" && value.size() >= 14) {
                    e.mtime = utcTime(atoi(value.substr(0, 4).c_str()), atoi(value.substr(4, 2).c_str()) - 1,
                                      atoi(value.substr(6, 2).c_str()), atoi(value.substr(8, 2).c_str()),
                                      atoi(value.substr(10, 2).c_str()), atoi(value.substr(12, 2).c_str()));
                }
            }
            if (type == "cdir" || type == "pdir")
                continue;
            e.dir = type == "dir";
            // a link ("OS.unix=slink:/where"): its own size
            if (type.find("link") != std::string::npos)
                e.size = 0;
            e.path = pbNetJoin(path, e.name);
            entries.push_back(e);
        }
    }

    // LIST: the lines of "ls -l" (UNIX servers) or of DOS ("12-31-23  10:15AM  <DIR>  name")
    void parseList(const std::string & path, const std::string & body, std::vector<PbNetEntry> & entries)
    {
        time_t now = time(NULL);
        struct tm nowTm;
        gmtime_r(&now, &nowTm);
        size_t start = 0;
        while (start < body.size()) {
            size_t end = body.find('\n', start);
            if (end == std::string::npos)
                end = body.size();
            std::string line = body.substr(start, end - start);
            start = end + 1;
            if (!line.empty() && line[line.size() - 1] == '\r')
                line.resize(line.size() - 1);
            if (line.empty() || startsWith(line, "total "))
                continue;
            // the words of the line and where each one begins
            std::vector<std::string> words;
            std::vector<size_t> at;
            size_t i = 0;
            while (i < line.size() && words.size() < 9) {
                while (i < line.size() && line[i] == ' ')
                    i++;
                if (i >= line.size())
                    break;
                size_t j = i;
                while (j < line.size() && line[j] != ' ')
                    j++;
                at.push_back(i);
                words.push_back(line.substr(i, j - i));
                i = j;
            }
            PbNetEntry e;
            const char kind = line[0];
            if ((kind == 'd' || kind == '-' || kind == 'l') && words.size() >= 9) {
                e.dir = kind == 'd';
                e.size = atoll(words[4].c_str());
                const int month = monthOf(words[5]);
                const int day = atoi(words[6].c_str());
                if (month >= 0) {
                    if (words[7].find(':') != std::string::npos) {
                        int h = 0, m = 0;
                        sscanf(words[7].c_str(), "%d:%d", &h, &m);
                        int year = nowTm.tm_year + 1900;
                        // a date with a time is within the last half a year: a month ahead is last year
                        if (month > nowTm.tm_mon + 1)
                            year--;
                        e.mtime = utcTime(year, month, day, h, m, 0);
                    } else {
                        e.mtime = utcTime(atoi(words[7].c_str()), month, day, 0, 0, 0);
                    }
                }
                e.name = line.substr(at[8]);
                if (kind == 'l') {
                    // a link: "name -> target"; taken for a file, as it is mostly one
                    const size_t arrow = e.name.find(" -> ");
                    if (arrow != std::string::npos)
                        e.name = e.name.substr(0, arrow);
                    // the size is that of the link, the one of the file is not told
                    e.size = 0;
                }
            } else if (words.size() >= 4 && words[0].size() >= 8 && words[0][2] == '-') {
                int mo = 0, d = 0, y = 0, h = 0, mi = 0;
                char ap[3] = { 0 };
                sscanf(words[0].c_str(), "%d-%d-%d", &mo, &d, &y);
                sscanf(words[1].c_str(), "%d:%d%2s", &h, &mi, ap);
                if (y < 100)
                    y += y < 70 ? 2000 : 1900;
                if ((ap[0] == 'P' || ap[0] == 'p') && h < 12)
                    h += 12;
                if ((ap[0] == 'A' || ap[0] == 'a') && h == 12)
                    h = 0;
                e.mtime = utcTime(y, mo - 1, d, h, mi, 0);
                e.dir = words[2] == "<DIR>";
                if (!e.dir)
                    e.size = atoll(words[2].c_str());
                e.name = line.substr(at[3]);
            } else {
                // a line of another form: not shown
                continue;
            }
            if (e.name.empty() || e.name == "." || e.name == "..")
                continue;
            e.path = pbNetJoin(path, e.name);
            entries.push_back(e);
        }
    }

    virtual bool download(const std::string & path, const std::string & localFile, PbNetProgress progress, void * data)
    {
        WebRequest rq;
        prepare(rq);
        ProgressRelay relay;
        setProgress(rq, relay, progress, data);
        if (!web::request(urlOf(path, false), rq, NULL, localFile.c_str())) {
            error = requestError(rq);
            return false;
        }
        return true;
    }

    virtual bool put(const std::string & localFile, const std::string & folder, const std::string & name,
                     PbNetProgress progress, void * data)
    {
        WebRequest rq;
        prepare(rq);
        rq.uploadFile = localFile.c_str();
        ProgressRelay relay;
        setProgress(rq, relay, progress, data);
        if (!web::request(urlOf(pbNetJoin(folder, name), false), rq, NULL, NULL)) {
            error = requestError(rq);
            return false;
        }
        return true;
    }

    /// The path for a command, from the top of the server. libcurl reads the path of an FTP address
    /// from the folder the login opens, so the lists and the files are there, and the path of a command
    /// begins with that folder. A path without it ("DELE a.fb2") is read from the folder the last
    /// transfer left the connection in: the connection is kept, and a file was looked for there.
    std::string absolute(const std::string & path)
    {
        const std::string p = full(path);
        // (a server that does not tell its folder: the path from where the connection stands)
        if (_entry.empty())
            return p.size() > 1 ? p.substr(1) : std::string(".");
        return cleanPath(_entry + "/" + p);
    }

    /// the folder the login opens is asked for once; without an answer no command goes: it would go to
    /// another folder
    bool entry()
    {
        if (_entryKnown)
            return true;
        WebRequest rq;
        prepare(rq);
        rq.noBody = true;
        rq.freshConnection = true;
        if (!web::request(_base + "/", rq, NULL, NULL)) {
            error = requestError(rq);
            return false;
        }
        _entryKnown = true;
        _entry = rq.ftpEntryPath;
        CRLog::info("FTP: the login opens the folder \"%s\"", _entry.c_str());
        return true;
    }

    bool command(const std::string & cmd, const std::string & second = std::string())
    {
        WebRequest rq;
        prepare(rq);
        rq.quote.push_back(cmd);
        if (!second.empty())
            rq.quote.push_back(second);
        rq.noBody = true;
        if (!web::request(_base + "/", rq, NULL, NULL)) {
            error = rq.curlCode == CURLE_QUOTE_ERROR ? tr("The server refused it.") + " (" + rq.error + ")"
                                                     : requestError(rq);
            return false;
        }
        return true;
    }

    virtual bool remove(const std::string & path, bool dir)
    {
        return entry() && command((dir ? "RMD " : "DELE ") + absolute(path));
    }

    virtual bool makeFolder(const std::string & folder, const std::string & name)
    {
        return entry() && command("MKD " + absolute(pbNetJoin(folder, name)));
    }

    virtual bool rename(const std::string & path, bool, const std::string & folder, const std::string & name)
    {
        return entry() && command("RNFR " + absolute(path), "RNTO " + absolute(pbNetJoin(folder, name)));
    }

    virtual std::string where(const std::string & path)
    {
        return lowerAscii(_base) + "|" + (server.anonymous ? std::string() : server.user) + "|" + full(path);
    }
};

// ------------------------------------------------------------ WebDAV

/// the local name of an element: "D:href" -> "href"
std::string localName(ldomNode * node)
{
    std::string n = lowerAscii(UnicodeToUtf8(node->getNodeName()).c_str());
    const size_t colon = n.find(':');
    return colon == std::string::npos ? n : n.substr(colon + 1);
}

ldomNode * childNamed(ldomNode * node, const char * name)
{
    for (int i = 0; i < node->getChildCount(); i++) {
        ldomNode * c = node->getChildNode(i);
        if (c->isElement() && localName(c) == name)
            return c;
    }
    return NULL;
}

void findAll(ldomNode * node, const char * name, std::vector<ldomNode *> & found)
{
    for (int i = 0; i < node->getChildCount(); i++) {
        ldomNode * c = node->getChildNode(i);
        if (!c->isElement())
            continue;
        if (localName(c) == name)
            found.push_back(c);
        else
            findAll(c, name, found);
    }
}

ldomNode * findFirst(ldomNode * node, const char * name)
{
    std::vector<ldomNode *> found;
    findAll(node, name, found);
    return found.empty() ? NULL : found[0];
}

/// The answer of PROPFIND with depth 1: every <response> but the folder itself (self, the path of
/// the folder on the server, unescaped) is an entry of the folder path. False: not XML.
bool parseDavList(const std::string & body, const std::string & self, const std::string & path,
                  std::vector<PbNetEntry> & entries)
{
    LVStreamRef mem = LVCreateMemoryStream((void *)body.data(), (int)body.size(), true);
    ldomDocument * doc = LVParseXMLStream(mem);
    if (doc == NULL)
        return false;
    std::vector<ldomNode *> responses;
    findAll(doc->getRootNode(), "response", responses);
    for (size_t i = 0; i < responses.size(); i++) {
        ldomNode * href = childNamed(responses[i], "href");
        if (href == NULL)
            continue;
        std::string where = web::unescape(trimmed(UnicodeToUtf8(href->getText()).c_str()));
        // an address with its host, or a path
        if (where.find("://") != std::string::npos) {
            const size_t slash = where.find('/', where.find("://") + 3);
            where = slash == std::string::npos ? "/" : where.substr(slash);
        }
        if (cleanPath(where) == self)
            continue;
        PbNetEntry e;
        e.name = nameOfPath(cleanPath(where));
        if (e.name.empty())
            continue;
        e.path = pbNetJoin(path, e.name);
        ldomNode * type = findFirst(responses[i], "resourcetype");
        e.dir = type != NULL && findFirst(type, "collection") != NULL;
        ldomNode * length = findFirst(responses[i], "getcontentlength");
        if (length != NULL)
            e.size = atoll(UnicodeToUtf8(length->getText()).c_str());
        ldomNode * modified = findFirst(responses[i], "getlastmodified");
        if (modified != NULL)
            e.mtime = httpTime(trimmed(UnicodeToUtf8(modified->getText()).c_str()));
        entries.push_back(e);
    }
    delete doc;
    return true;
}

class WebDavSource : public PbNetSource
{
    std::string _origin;    // "https://host:port"
    std::string _basePath;  // "/remote.php/dav/files/me", unescaped
public:
    WebDavSource(const PbNetServer & s) : PbNetSource(s)
    {
        std::string url = trimmed(s.url);
        // without the scheme: http, as the servers at home and the WebDAV of the programs for a
        // phone or a computer answer (https to such a server fails with curl 35); a cloud is given
        // with its https address
        if (url.find("://") == std::string::npos)
            url = "http://" + url;
        const size_t slash = url.find('/', url.find("://") + 3);
        _origin = slash == std::string::npos ? url : url.substr(0, slash);
        _basePath = slash == std::string::npos ? "/" : cleanPath(web::unescape(url.substr(slash)));
    }

    std::string full(const std::string & path)
    {
        return cleanPath(_basePath + "/" + cleanPath(server.folder) + "/" + path);
    }

    std::string urlOf(const std::string & path, bool dir)
    {
        std::string p = full(path);
        if (dir && p[p.size() - 1] != '/')
            p += "/";
        return _origin + web::escapePath(p);
    }

    void prepare(WebRequest & rq)
    {
        if (!server.anonymous) {
            rq.user = server.user;
            rq.password = server.password;
        }
        rq.anyAuth = !rq.user.empty();
        rq.connectTimeout = 20;
        rq.timeout = 0;
        rq.userAgent = "CoolReader-PocketBook";
    }

    virtual bool list(const std::string & path, std::vector<PbNetEntry> & entries)
    {
        entries.clear();
        WebRequest rq;
        prepare(rq);
        rq.timeout = 60;
        rq.method = "PROPFIND";
        rq.headers.push_back("Depth: 1");
        rq.contentType = "application/xml; charset=utf-8";
        rq.body = "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
                  "<D:propfind xmlns:D=\"DAV:\"><D:prop><D:resourcetype/><D:getcontentlength/>"
                  "<D:getlastmodified/></D:prop></D:propfind>";
        std::string body;
        if (!web::requestChecked(urlOf(path, true), rq, &body, NULL) || rq.httpCode != 207) {
            error = requestError(rq);
            if (rq.curlCode == CURLE_OK && rq.httpCode >= 200 && rq.httpCode < 300)
                error = tr("The address is not a WebDAV folder.");
            // https to a server that answers without encryption
            if (rq.curlCode == CURLE_SSL_CONNECT_ERROR && startsWith(lowerAscii(_origin), "https://"))
                error = tr("The server does not answer over HTTPS. Write its address with http://.");
            return false;
        }
        if (!parseDavList(body, full(path), path, entries)) {
            error = tr("The answer of the server cannot be read.");
            return false;
        }
        return true;
    }

    virtual bool download(const std::string & path, const std::string & localFile, PbNetProgress progress, void * data)
    {
        WebRequest rq;
        prepare(rq);
        ProgressRelay relay;
        setProgress(rq, relay, progress, data);
        if (!web::requestChecked(urlOf(path, false), rq, NULL, localFile.c_str()) || !httpOk(rq)) {
            error = requestError(rq);
            return false;
        }
        return true;
    }

    virtual bool put(const std::string & localFile, const std::string & folder, const std::string & name,
                     PbNetProgress progress, void * data)
    {
        WebRequest rq;
        prepare(rq);
        rq.uploadFile = localFile.c_str();
        ProgressRelay relay;
        setProgress(rq, relay, progress, data);
        std::string answer;
        if (!web::requestChecked(urlOf(pbNetJoin(folder, name), false), rq, &answer, NULL) || !httpOk(rq)) {
            error = requestError(rq);
            return false;
        }
        return true;
    }

    bool simple(const char * method, const std::string & url, const std::string & header1 = std::string(),
                const std::string & header2 = std::string())
    {
        WebRequest rq;
        prepare(rq);
        if (!header1.empty())
            rq.headers.push_back(header1);
        if (!header2.empty())
            rq.headers.push_back(header2);
        rq.timeout = 60;
        rq.method = method;
        std::string answer;
        if (!web::requestChecked(url, rq, &answer, NULL) || !httpOk(rq)) {
            error = requestError(rq);
            return false;
        }
        return true;
    }

    virtual bool remove(const std::string & path, bool dir)
    {
        return simple("DELETE", urlOf(path, dir));
    }

    virtual bool makeFolder(const std::string & folder, const std::string & name)
    {
        return simple("MKCOL", urlOf(pbNetJoin(folder, name), true));
    }

    virtual bool rename(const std::string & path, bool dir, const std::string & folder, const std::string & name)
    {
        // over nothing: a server left to its own way deletes what is there first (RFC 4918)
        return simple("MOVE", urlOf(path, dir), "Destination: " + urlOf(pbNetJoin(folder, name), dir), "Overwrite: F");
    }

    virtual std::string where(const std::string & path)
    {
        const size_t scheme = _origin.find("://");
        return "dav" + lowerAscii(scheme == std::string::npos ? _origin : _origin.substr(scheme)) + full(path);
    }
};

// ------------------------------------------------------------ SMB

class SmbSource : public PbNetSource
{
    struct smb2_context * _smb;
    bool _connected;
    bool _broken;   // an error that is not an answer about a file: the connection is not trusted
    std::string _host, _share, _prefix;
public:
    SmbSource(const PbNetServer & s) : PbNetSource(s), _smb(NULL), _connected(false), _broken(false)
    {
        // "smb://host/share/folder", "\\host\share\folder" or "host"
        std::string url = trimmed(s.url);
        for (size_t i = 0; i < url.size(); i++)
            if (url[i] == '\\')
                url[i] = '/';
        if (startsWith(lowerAscii(url), "smb:"))
            url = url.substr(4);
        while (!url.empty() && url[0] == '/')
            url = url.substr(1);
        std::vector<std::string> parts;
        size_t start = 0;
        while (start <= url.size()) {
            size_t slash = url.find('/', start);
            if (slash == std::string::npos)
                slash = url.size();
            if (slash > start)
                parts.push_back(url.substr(start, slash - start));
            start = slash + 1;
        }
        _host = parts.empty() ? std::string() : parts[0];
        _share = trimmed(s.share);
        size_t next = 1;
        if (_share.empty() && parts.size() > 1)
            _share = parts[next++];
        else if (parts.size() > 1 && parts[1] == _share)
            next = 2;
        for (size_t i = next; i < parts.size(); i++)
            _prefix += "/" + parts[i];
    }

    virtual ~SmbSource()
    {
        if (_smb != NULL) {
            if (_connected && !_broken)
                smb2_disconnect_share(_smb);
            smb2_destroy_context(_smb);
        }
    }

    bool connect()
    {
        if (_broken && _smb != NULL) {
            // no goodbye to a server that may not answer: the context is dropped with its socket
            smb2_destroy_context(_smb);
            _smb = NULL;
            _connected = false;
        }
        _broken = false;
        if (_connected)
            return true;
        if (_host.empty() || _share.empty()) {
            error = tr("The card of the server needs the computer and the shared folder.");
            return false;
        }
        // Without a login: as a guest ("Guest" with no password: a Samba server of a network disk
        // with "map to guest", Windows with the sharing without a password), then anonymously
        // (a null session). libsmb2 left alone logs in as the user of the reader ("root").
        std::string why;
        const bool anonymous = server.anonymous || server.user.empty();
        if (!anonymous) {
            if (tryConnect(server.user.c_str(), server.password.c_str(), why))
                return true;
        } else if (tryConnect("Guest", "", why) || tryConnect(NULL, NULL, why)) {
            return true;
        }
        const std::string low = lowerAscii(why);
        if (low.find("logon") != std::string::npos || low.find("access_denied") != std::string::npos ||
            low.find("password") != std::string::npos)
            error = anonymous ? tr("The computer does not let in without a login. Turn off the anonymous connection and fill in the login and the password of Windows or of the network disk.")
                                        : tr("The server did not accept the login and the password.");
        else if (low.find("bad_network_name") != std::string::npos)
            error = tr("The computer has no shared folder of this name.");
        else
            error = tr("Cannot connect to the computer:") + " " + why;
        return false;
    }

    /// one login; user NULL: anonymous (no user, no password)
    bool tryConnect(const char * user, const char * password, std::string & why)
    {
        if (_smb != NULL)
            smb2_destroy_context(_smb);
        _smb = smb2_init_context();
        if (_smb == NULL) {
            why = "out of memory";
            return false;
        }
        smb2_set_security_mode(_smb, SMB2_NEGOTIATE_SIGNING_ENABLED);
        smb2_set_timeout(_smb, 30);
        if (!server.domain.empty())
            smb2_set_domain(_smb, server.domain.c_str());
        smb2_set_user(_smb, user != NULL ? user : "");
        if (password != NULL)
            smb2_set_password(_smb, password);
        if (smb2_connect_share(_smb, _host.c_str(), _share.c_str(), user) < 0) {
            why = smb2_get_error(_smb);
            CRLog::info("SMB: cannot connect to %s/%s as %s: %s", _host.c_str(), _share.c_str(),
                        user == NULL ? "anonymous" : (user == server.user ? "the login of the card" : "a guest"),
                        why.c_str());
            smb2_destroy_context(_smb);
            _smb = NULL;
            return false;
        }
        _connected = true;
        CRLog::info("SMB: connected to %s/%s as %s", _host.c_str(), _share.c_str(),
                    user == NULL ? "anonymous" : (user == server.user ? "the login of the card" : "a guest"));
        return true;
    }

    /// the path in the share, without "/" in front ("" for its top)
    std::string full(const std::string & path)
    {
        const std::string p = cleanPath(_prefix + "/" + cleanPath(server.folder) + "/" + path);
        return p == "/" ? std::string() : p.substr(1);
    }

    std::string failed(const char * what)
    {
        const std::string why = _smb != NULL ? smb2_get_error(_smb) : std::string();
        CRLog::info("SMB: %s failed: %s", what, why.c_str());
        const std::string low = lowerAscii(why);
        if (low.find("not_found") != std::string::npos || low.find("no such") != std::string::npos)
            return tr("The folder or the file is not on the server.");
        if (low.find("access_denied") != std::string::npos)
            return tr("The server does not give access to this folder or file.");
        if (low.find("collision") != std::string::npos || low.find("exists") != std::string::npos)
            return tr("There is already a file or a folder of that name.");
        if (low.find("disk_full") != std::string::npos)
            return tr("The server has no room for the file.");
        // a connection that is gone is made anew by the next action (connect): not here, where
        // the caller may still hold a file of this one
        _broken = true;
        return tr("The server refused it.") + " (" + why + ")";
    }

    virtual bool list(const std::string & path, std::vector<PbNetEntry> & entries)
    {
        entries.clear();
        if (!connect())
            return false;
        struct smb2dir * dir = smb2_opendir(_smb, full(path).c_str());
        if (dir == NULL) {
            error = failed("opendir");
            return false;
        }
        struct smb2dirent * ent;
        while ((ent = smb2_readdir(_smb, dir)) != NULL) {
            PbNetEntry e;
            e.name = ent->name ? ent->name : "";
            if (e.name.empty() || e.name == "." || e.name == "..")
                continue;
            e.dir = ent->st.smb2_type == SMB2_TYPE_DIRECTORY;
            e.size = (long long)ent->st.smb2_size;
            e.mtime = (long long)ent->st.smb2_mtime;
            e.path = pbNetJoin(path, e.name);
            entries.push_back(e);
        }
        smb2_closedir(_smb, dir);
        return true;
    }

    virtual bool download(const std::string & path, const std::string & localFile, PbNetProgress progress, void * data)
    {
        if (!connect())
            return false;
        struct smb2fh * fh = smb2_open(_smb, full(path).c_str(), O_RDONLY);
        if (fh == NULL) {
            error = failed("open");
            return false;
        }
        struct smb2_stat_64 st;
        memset(&st, 0, sizeof(st));
        smb2_fstat(_smb, fh, &st);
        FILE * out = fopen(localFile.c_str(), "wb");
        if (out == NULL) {
            smb2_close(_smb, fh);
            error = tr("The file cannot be written on the reader.");
            return false;
        }
        uint32_t step = smb2_get_max_read_size(_smb);
        if (step == 0 || step > 1024 * 1024)
            step = 1024 * 1024;
        std::vector<uint8_t> buf(step);
        long long done = 0;
        bool ok = true;
        for (;;) {
            const int n = smb2_read(_smb, fh, &buf[0], step);
            if (n < 0) {
                error = failed("read");
                ok = false;
                break;
            }
            if (n == 0)
                break;
            if (fwrite(&buf[0], 1, n, out) != (size_t)n) {
                error = tr("The file cannot be written on the reader.");
                ok = false;
                break;
            }
            done += n;
            if (progress != NULL && !progress((double)done, (double)st.smb2_size, data)) {
                error = tr("The transfer is stopped.");
                ok = false;
                break;
            }
        }
        smb2_close(_smb, fh);
        // on the disk before it gets its name
        const bool kept = !ok || (fflush(out) == 0 && fsync(fileno(out)) == 0);
        if ((fclose(out) != 0 || !kept) && ok) {
            error = tr("The file cannot be written on the reader.");
            ok = false;
        }
        return ok;
    }

    virtual bool put(const std::string & localFile, const std::string & folder, const std::string & name,
                     PbNetProgress progress, void * data)
    {
        if (!connect())
            return false;
        FILE * in = fopen(localFile.c_str(), "rb");
        if (in == NULL) {
            error = tr("The file of the reader cannot be read.");
            return false;
        }
        struct stat st;
        if (fstat(fileno(in), &st) != 0) {
            fclose(in);
            error = tr("The file of the reader cannot be read.");
            return false;
        }
        const std::string target = full(pbNetJoin(folder, name));
        struct smb2fh * fh = smb2_open(_smb, target.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
        if (fh == NULL) {
            fclose(in);
            error = failed("create");
            return false;
        }
        uint32_t step = smb2_get_max_write_size(_smb);
        if (step == 0 || step > 1024 * 1024)
            step = 1024 * 1024;
        std::vector<uint8_t> buf(step);
        long long done = 0;
        bool ok = true;
        for (;;) {
            const size_t n = fread(&buf[0], 1, step, in);
            if (n == 0)
                break;
            size_t sent = 0;
            while (sent < n) {
                const int w = smb2_write(_smb, fh, &buf[sent], (uint32_t)(n - sent));
                if (w <= 0) {
                    error = failed("write");
                    ok = false;
                    break;
                }
                sent += w;
            }
            if (!ok)
                break;
            done += n;
            if (progress != NULL && !progress((double)done, (double)st.st_size, data)) {
                error = tr("The transfer is stopped.");
                ok = false;
                break;
            }
        }
        if (ok && (ferror(in) != 0 || done != (long long)st.st_size)) {
            error = tr("The file of the reader cannot be read.");
            ok = false;
        }
        fclose(in);
        if (smb2_close(_smb, fh) < 0 && ok) {
            error = failed("close");
            ok = false;
        }
        return ok;
    }

    virtual bool remove(const std::string & path, bool dir)
    {
        if (!connect())
            return false;
        const int rc = dir ? smb2_rmdir(_smb, full(path).c_str()) : smb2_unlink(_smb, full(path).c_str());
        if (rc < 0) {
            error = failed(dir ? "rmdir" : "unlink");
            return false;
        }
        return true;
    }

    virtual bool makeFolder(const std::string & folder, const std::string & name)
    {
        if (!connect())
            return false;
        if (smb2_mkdir(_smb, full(pbNetJoin(folder, name)).c_str()) < 0) {
            error = failed("mkdir");
            return false;
        }
        return true;
    }

    virtual bool rename(const std::string & path, bool, const std::string & folder, const std::string & name)
    {
        if (!connect())
            return false;
        if (smb2_rename(_smb, full(path).c_str(), full(pbNetJoin(folder, name)).c_str()) < 0) {
            error = failed("rename");
            return false;
        }
        return true;
    }

    virtual std::string where(const std::string & path)
    {
        // (the names of SMB do not tell the case of the letters)
        return lowerAscii("smb://" + _host + "/" + _share + "/" + full(path));
    }
};

} // namespace

#ifdef PB_NETSRC_PC_TEST
// the lists of an FTP server read as the program reads them (the PC check of the parsers)
std::vector<PbNetEntry> pbNetParseFtpList(const std::string & body, bool mlsd)
{
    PbNetServer s;
    FtpSource f(s);
    std::vector<PbNetEntry> entries;
    if (mlsd)
        f.parseMlsd("/", body, entries);
    else
        f.parseList("/", body, entries);
    return entries;
}

// the answer of a WebDAV server read as the program reads it
bool pbNetParseDavList(const std::string & body, const std::string & self, std::vector<PbNetEntry> & entries)
{
    return parseDavList(body, self, "/", entries);
}
#endif

// ------------------------------------------------------------ the list of the servers

const char * pbNetKindName(int kind)
{
    switch (kind) {
    case PB_NET_FTP:
        return "FTP";
    case PB_NET_WEBDAV:
        return "WebDAV";
    case PB_NET_SMB:
        return "SMB";
    default:
        return "?";
    }
}

bool pbNetKindAvailable(int kind)
{
    if (kind == PB_NET_SMB)
        return true;
    curl_version_info_data * info = curl_version_info(CURLVERSION_NOW);
    if (info == NULL || info->protocols == NULL)
        return false;
    bool ftp = false, http = false, https = false;
    for (int i = 0; info->protocols[i] != NULL; i++) {
        const std::string p = info->protocols[i];
        ftp = ftp || p == "ftp";
        http = http || p == "http";
        https = https || p == "https";
    }
    switch (kind) {
    case PB_NET_FTP:
        return ftp;
    case PB_NET_WEBDAV:
        return http || https;
    default:
        return false;
    }
}

namespace {
std::string serverProp(int n, const char * field)
{
    char key[96];
    snprintf(key, sizeof(key), PROP_NET_SERVER "%d.%s", n, field);
    return key;
}

std::string getText(CRPropRef props, int n, const char * field)
{
    return UnicodeToUtf8(props->getStringDef(serverProp(n, field).c_str(), "")).c_str();
}

void setText(CRPropRef props, int n, const char * field, const std::string & value)
{
    props->setString(serverProp(n, field).c_str(), Utf8ToUnicode(lString8(value.c_str())));
}
}

std::vector<PbNetServer> pbNetServers(CRPropRef props)
{
    std::vector<PbNetServer> list;
    for (int n = 0; n < PB_NET_MAX_SERVERS; n++) {
        const std::string kind = getText(props, n, "kind");
        if (kind.empty())
            break;
        PbNetServer s;
        s.kind = atoi(kind.c_str());
        s.name = getText(props, n, "name");
        s.url = getText(props, n, "url");
        s.user = getText(props, n, "user");
        s.password = getText(props, n, "password");
        s.folder = getText(props, n, "folder");
        s.share = getText(props, n, "share");
        s.domain = getText(props, n, "domain");
        s.active = getText(props, n, "active") == "1";
        // a server kept before the switch: anonymous when it had no login
        const std::string anonymous = getText(props, n, "anonymous");
        s.anonymous = anonymous.empty() ? s.user.empty() && s.password.empty() : anonymous == "1";
        list.push_back(s);
    }
    return list;
}

void pbNetServersSave(CRPropRef props, const std::vector<PbNetServer> & list)
{
    for (int n = 0; n <= PB_NET_MAX_SERVERS; n++) {
        if (n < (int)list.size()) {
            const PbNetServer & s = list[n];
            char kind[16];
            snprintf(kind, sizeof(kind), "%d", s.kind);
            setText(props, n, "kind", kind);
            setText(props, n, "name", s.name);
            setText(props, n, "url", s.url);
            setText(props, n, "user", s.user);
            setText(props, n, "password", s.password);
            setText(props, n, "folder", s.folder);
            setText(props, n, "share", s.share);
            setText(props, n, "domain", s.domain);
            setText(props, n, "active", s.active ? "1" : "0");
            setText(props, n, "anonymous", s.anonymous ? "1" : "0");
        } else if (props->hasProperty(serverProp(n, "kind").c_str())) {
            static const char * const fields[] = { "kind", "name", "url", "user", "password", "folder", "share",
                                                   "domain", "active", "anonymous", NULL };
            for (int f = 0; fields[f] != NULL; f++)
                props->setString(serverProp(n, fields[f]).c_str(), lString32());
        }
    }
}

std::string pbNetJoin(const std::string & folder, const std::string & name)
{
    if (folder.empty() || folder == "/")
        return "/" + name;
    if (folder[folder.size() - 1] == '/')
        return folder + name;
    return folder + "/" + name;
}

std::string pbNetParent(const std::string & path)
{
    const std::string p = cleanPath(path);
    const size_t slash = p.rfind('/');
    if (slash == std::string::npos || slash == 0)
        return "/";
    return p.substr(0, slash);
}

bool PbNetSource::upload(const std::string & localFile, const std::string & folder, const std::string & name, bool replace,
                         PbNetProgress progress, void * data)
{
    nameTaken = false;
    const std::string partName = name + PB_OP_PART, part = pbNetJoin(folder, partName);
    if (!put(localFile, folder, partName, progress, data)) {
        const std::string why = error;
        remove(part, false);
        error = why;
        return false;
    }
    if (rename(part, false, folder, name))
        return true;
    // Is the name taken (SMB, WebDAV and many FTP servers rename onto none)? Only a file seen there goes, and
    // only when it may.
    std::string why = error, there;
    std::vector<PbNetEntry> entries;
    if (!list(folder, entries)) {
        // the server is gone: the whole file stays there under the temporary name
        error = why;
        return false;
    }
    bool dir = false;
    // (a server that tells the case of the letters may have both: the very name goes first)
    for (size_t i = 0; i < entries.size(); i++)
        if (entries[i].name == name || (there.empty() && pbFoldName(entries[i].name) == pbFoldName(name))) {
            there = entries[i].path;
            dir = entries[i].dir;
        }
    if (!there.empty() && (!replace || dir)) {
        nameTaken = true;
        error = tr("There is already a file or a folder of that name.");
        remove(part, false);
        error = tr("There is already a file or a folder of that name.");
        return false;
    }
    if (there.empty()) {
        // a server that takes files and renames none
        remove(part, false);
        return put(localFile, folder, name, progress, data);
    }
    if (!remove(there, false)) {
        why = error;
        remove(part, false);
        error = why;
        return false;
    }
    // (when this fails the new file stays under the temporary name: the old one is gone)
    return rename(part, false, folder, name);
}

PbNetSource * PbNetSource::create(const PbNetServer & server)
{
    switch (server.kind) {
    case PB_NET_FTP:
        return new FtpSource(server);
    case PB_NET_WEBDAV:
        return new WebDavSource(server);
    case PB_NET_SMB:
        return new SmbSource(server);
    default:
        return NULL;
    }
}
