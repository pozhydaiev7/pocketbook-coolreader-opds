// OPDS catalog browser for the CoolReader PocketBook port. See opdsbrowser.h.
#include "../pb_busy.h"
#include "opdsbrowser.h"
#include "opdserror.h"

#include <inkview.h>
#include <cri18n.h>
#include <lvstring.h>
#include <lvstream.h>
#include <lvfntman.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/wait.h>

#include "mainwnd.h"
#include "fsmenu.h"
#include "settings.h"
#include "cr3pocketbook.h"
#include "web.h"
#include "opdsmenu.h"
#include "pb_debug.h"

extern V3DocViewWin * main_win;

using namespace opdsui;

namespace {

const size_t OPDS_MAX_ENTRIES = OPDS_CMD_FORMAT - OPDS_CMD_ENTRY;

// "Year: 2026" style lines that Flibusta appends to the description.
bool isFieldLine(const lString32 & paragraph, int & colon)
{
    colon = paragraph.pos(U": ");
    if (colon < 2 || colon > 30 || paragraph.length() > 120)
        return false;
    for (int i = 0; i < colon; i++) {
        lChar32 ch = paragraph[i];
        if (ch == U'.' || ch == U'!' || ch == U'?' || ch == U',')
            return false;
    }
    return true;
}

void urlKeyboardHandler(char * s)
{
    executeCommand((s && *s) ? OPDS_CMD_SET_URL_APPLY : OPDS_CMD_SHOW_LIST, 0);
}

void searchKeyboardHandler(char * s)
{
    executeCommand((s && *s) ? OPDS_CMD_SEARCH_APPLY : OPDS_CMD_SHOW_LIST, 0);
}

void cardNameKeyboardHandler(char * s)
{
    executeCommand((s && *s) ? OPDS_CMD_CATALOG_NAME_APPLY : OPDS_CMD_CATALOG_CARD, 0);
}

void cardUrlKeyboardHandler(char * s)
{
    executeCommand((s && *s) ? OPDS_CMD_CATALOG_URL_APPLY : OPDS_CMD_CATALOG_CARD, 0);
}

// (an empty login or password leaves the one there: "Forget login and password" clears both)
void cardUserKeyboardHandler(char * s)
{
    executeCommand((s && *s) ? OPDS_CMD_CATALOG_USER_APPLY : OPDS_CMD_CATALOG_CARD, 0);
}

void cardPasswordKeyboardHandler(char * s)
{
    executeCommand((s && *s) ? OPDS_CMD_CATALOG_PASSWORD_APPLY : OPDS_CMD_CATALOG_CARD, 0);
}

// "flibusta.is/opds" -> "https://flibusta.is/opds"
lString32 normalizeUrl(const lString32 & value)
{
    lString32 url = value;
    url.trim();
    if (!url.empty() && url.pos("://") < 0)
        url = lString32("https://") + url;
    return url;
}

// host of the address without "www.", the name of a catalog added without one
lString32 hostName(const lString32 & url)
{
    lString32 host = url;
    int scheme = host.pos("://");
    if (scheme >= 0)
        host = host.substr(scheme + 3);
    int slash = host.pos("/");
    if (slash >= 0)
        host = host.substr(0, slash);
    if (host.startsWith(lString32("www.")))
        host = host.substr(4);
    return host;
}

// The way back of a screen: "< Back: <the screen it returns to>". As a row with the close command
// of its list it is not shown (OpdsMenu::add): the arrow at the caption goes there.
lString32 backTo(const lString32 & where)
{
    return lString32(MARK_PREV) + lString32(_("Back")) + U": " + where;
}

// Connects Wi-Fi through the firmware when it is not connected (system dialog / last network).
bool ensureNetwork()
{
    return pbEnsureNetwork("OPDS");
}

bool endsWith(const std::string & s, const char * suffix)
{
    size_t n = strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

// ------------------------------------------------------------ firmware library scan
// The firmware library lists files from its database, which the system scanner fills in on
// USB disconnect or reboot. BookPreparing/BookReady did not add a downloaded file on
// InkPad 4 (6.11.1683), so after a download the scanner is started the way inkshelf does it
// (github.com/N-Combinator/inkshelf, library_scan.c): from a detached supervisor process that
// outlives CoolReader, stops the scanner once it reports "Scan finished" (it may stay alive
// afterwards) and kills it after two minutes. The supervisor is a fork of a multithreaded
// process, so it only makes async-signal-safe calls.

const char * const SCAN_LOG = "/tmp/cr3-library-scan.log";
const int SCAN_TIMEOUT_MS = 120000;

void sleepMs(int ms)
{
    struct timespec delay;
    delay.tv_sec = ms / 1000;
    delay.tv_nsec = (ms % 1000) * 1000000L;
    while (nanosleep(&delay, &delay) != 0 && errno == EINTR) {}
}

// True when the scanner output contains its completion line.
bool scanFinished()
{
    int fd = open(SCAN_LOG, O_RDONLY);
    if (fd < 0)
        return false;
    static const char marker[] = "Scan finished";
    const size_t keep = sizeof(marker) - 1;
    char buf[1024];
    size_t have = 0;
    bool found = false;
    for (;;) {
        ssize_t n = read(fd, buf + have, sizeof(buf) - have);
        if (n <= 0)
            break;
        have += (size_t)n;
        for (size_t i = 0; i + keep <= have && !found; i++)
            if (memcmp(buf + i, marker, keep) == 0)
                found = true;
        if (found)
            break;
        if (have > keep) { // keep a tail so a marker split between reads is still found
            memmove(buf, buf + have - keep, keep);
            have = keep;
        }
    }
    close(fd);
    return found;
}

// Supervisor body: runs the scanner and waits for it. Never returns.
void superviseScanner(const char * scanner)
{
    setsid();
    signal(SIGCHLD, SIG_DFL);
    signal(SIGTERM, SIG_DFL);
    signal(SIGHUP, SIG_IGN);
    sigset_t none;
    sigemptyset(&none);
    sigprocmask(SIG_SETMASK, &none, NULL);
    for (int fd = 3; fd < 1024; fd++) // sockets, files and pipes of the reader
        close(fd);
    int nullfd = open("/dev/null", O_RDWR);
    if (nullfd >= 0) {
        dup2(nullfd, 0);
        dup2(nullfd, 1);
        dup2(nullfd, 2);
        if (nullfd > 2) close(nullfd);
    }
    pid_t pid = fork();
    if (pid < 0)
        _exit(1);
    if (pid == 0) {
        int out = open(SCAN_LOG, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (out >= 0) {
            dup2(out, 1);
            dup2(out, 2);
            if (out > 2) close(out);
        }
        execl(scanner, scanner, (char *)NULL);
        _exit(127);
    }
    int status;
    for (int waited = 0; ; waited += 200) {
        pid_t rc = waitpid(pid, &status, WNOHANG);
        if (rc == pid || (rc < 0 && errno != EINTR))
            _exit(0);
        if (scanFinished() || waited >= SCAN_TIMEOUT_MS) {
            kill(pid, SIGTERM);
            for (int i = 0; i < 20 && waitpid(pid, &status, WNOHANG) == 0; i++)
                sleepMs(100);
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            _exit(0);
        }
        sleepMs(200);
    }
}

// Starts a library scan in the background; does nothing when the firmware has no scanner.
void requestLibraryScan()
{
    const char * scanner = NULL;
    if (access("/ebrmain/bin/scanner.app", X_OK) == 0)
        scanner = "/ebrmain/bin/scanner.app";
    else if (access("/ebrmain/cramfs/bin/scanner.app", X_OK) == 0)
        scanner = "/ebrmain/cramfs/bin/scanner.app";
    if (!scanner) {
        CRLog::info("OPDS: no firmware scanner, the library lists the book after the next scan");
        return;
    }
    pid_t pid = fork();
    if (pid < 0) {
        CRLog::error("OPDS: cannot start the library scan: fork failed");
        return;
    }
    if (pid == 0) {
        // Intermediate child: the supervisor is its child, so it is not left as a zombie
        // of the reader and survives the reader exit.
        pid_t supervisor = fork();
        if (supervisor == 0)
            superviseScanner(scanner);
        _exit(supervisor < 0 ? 1 : 0);
    }
    int status;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    CRLog::info("OPDS: library scan started with %s", scanner);
}

// What is said of a request that failed: the cause, and the code of the answer when there is one.
lString8 failureMessage(opds::Failure failure)
{
    lString8 text(_(opds::failureText(failure)));
    if (web::lastHttpCode >= 400) {
        char code[32];
        snprintf(code, sizeof(code), " (HTTP %ld)", web::lastHttpCode);
        text << code;
    }
    return text;
}

// The first kilobytes of a file: enough to tell an error page (opds::whyFailed).
std::string headOfFile(const std::string & path)
{
    std::string head;
    FILE * f = fopen(path.c_str(), "rb");
    if (!f)
        return head;
    char block[4096];
    size_t n;
    while (head.size() < 16384 && (n = fread(block, 1, sizeof(block), f)) > 0)
        head.append(block, n);
    fclose(f);
    return head;
}

// Rejects error pages the server may return instead of a book.
bool looksLikeBook(const std::string & path, const std::string & extension, std::string & reason)
{
    FILE * f = fopen(path.c_str(), "rb");
    if (!f) { reason = _("The book file was not written."); return false; }
    char head[16] = {0};
    size_t n = fread(head, 1, sizeof(head) - 1, f);
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fclose(f);
    if (n == 0 || size <= 0) { reason = _("The downloaded file is empty."); return false; }
    if (endsWith(extension, "zip") || extension == "epub") {
        if (!(head[0] == 'P' && head[1] == 'K')) { reason = _("The server returned a web page instead of the book."); return false; }
        return true;
    }
    std::string start(head);
    for (size_t i = 0; i < start.size(); i++)
        if (start[i] >= 'A' && start[i] <= 'Z') start[i] = (char)(start[i] - 'A' + 'a');
    if (start.compare(0, 14, "<!doctype html") == 0 || start.compare(0, 5, "<html") == 0) {
        reason = _("The server returned a web page instead of the book.");
        return false;
    }
    return true;
}

} // namespace

void pbRequestLibraryScan()
{
    requestLibraryScan();
}

OpdsBrowser & OpdsBrowser::instance()
{
    static OpdsBrowser browser;
    return browser;
}

std::string OpdsBrowser::rootUrl()
{
    lString32 url;
    if (_catalog >= 0 && _catalog < (int)_catalogs.size())
        url = _catalogs[_catalog].url;
    url.trim();
    if (url.empty())
        url = lString32(OPDS_DEFAULT_URL);
    return std::string(UnicodeToUtf8(url).c_str());
}

void OpdsBrowser::useCredentials()
{
    if (_catalog < 0 || _catalog >= (int)_catalogs.size()) {
        web::setCredentials("", "", "");
        return;
    }
    const OpdsCatalog & c = _catalogs[_catalog];
    web::setCredentials(rootUrl(), UnicodeToUtf8(c.user).c_str(), UnicodeToUtf8(c.password).c_str());
}

bool OpdsBrowser::loginRefused()
{
    if (web::lastHttpCode != 401 && web::lastHttpCode != 403)
        return false;
    // A tester: Librusec gives its files to known users only, and a library of Calibre may be
    // closed by a password; the answer 401 was told as "Cannot load the catalog. Check Wi-Fi".
    const bool hasLogin = _catalog >= 0 && _catalog < (int)_catalogs.size() && !_catalogs[_catalog].user.empty();
    // 401 asks for a login. 403 is also what a provider or a guard against robots answers: with
    // no login set the catalog is not said to ask for one, and its card is not opened for it.
    const bool asks = web::lastHttpCode == 401 || hasLogin;
    _refused = asks;
    pbMessageLater(ICON_WARNING, "OPDS",
            hasLogin ? _("The catalog did not accept the login and the password. Check them in its card: Login..., "
                         "Password...")
            : asks ? _("The catalog asks for a login and a password. Set them in its card: Login..., Password...")
                   : _("The catalog refused the request. If it asks for a login, set it in its card: Login..., "
                       "Password..."),
            6000);
    return true;
}

void OpdsBrowser::loadCatalogs()
{
    CRPropRef props = main_win->getProps();
    _catalogs.clear();
    char key[96];
    OpdsCatalog flibusta;
    flibusta.name = lString32(OPDS_DEFAULT_NAME);
    snprintf(key, sizeof(key), "%s0.url", PROP_OPDS_CATALOG);
    flibusta.url = normalizeUrl(props->getStringDef(key, ""));
    if (flibusta.url.empty())
        flibusta.url = lString32(OPDS_DEFAULT_URL);
    snprintf(key, sizeof(key), "%s0.user", PROP_OPDS_CATALOG);
    flibusta.user = props->getStringDef(key, "");
    snprintf(key, sizeof(key), "%s0.password", PROP_OPDS_CATALOG);
    flibusta.password = props->getStringDef(key, "");
    _catalogs.push_back(flibusta);
    for (int n = 1; n <= OPDS_MAX_CATALOGS; n++) {
        snprintf(key, sizeof(key), "%s%d.url", PROP_OPDS_CATALOG, n);
        OpdsCatalog c;
        c.url = props->getStringDef(key, "");
        c.url.trim();
        if (c.url.empty())
            break;
        snprintf(key, sizeof(key), "%s%d.name", PROP_OPDS_CATALOG, n);
        c.name = props->getStringDef(key, "");
        c.name.trim();
        if (c.name.empty())
            c.name = hostName(c.url);
        snprintf(key, sizeof(key), "%s%d.user", PROP_OPDS_CATALOG, n);
        c.user = props->getStringDef(key, "");
        snprintf(key, sizeof(key), "%s%d.password", PROP_OPDS_CATALOG, n);
        c.password = props->getStringDef(key, "");
        _catalogs.push_back(c);
    }
    if (!props->hasProperty(PROP_OPDS_DEFAULT)) {
        // first start of this version: the address of the single catalog of the earlier versions
        // is the address of Flibusta when it is a Flibusta mirror, otherwise a catalog of the
        // list and the default one
        int def = 1;
        lString32 old = normalizeUrl(props->getStringDef(PROP_OPDS_URL, ""));
        if (!old.empty() && hostName(old).pos("flibusta") >= 0) {
            _catalogs[0].url = old;
        } else if (!old.empty() && _catalogs.size() == 1) {
            OpdsCatalog c;
            c.url = old;
            c.name = hostName(old);
            _catalogs.push_back(c);
            def = 2;
        }
        props->setInt(PROP_OPDS_DEFAULT, def);
        saveCatalogs();
    }
}

void OpdsBrowser::dropCatalogsWithoutAddress()
{
    // A catalog added and left with no address (index 0 is Flibusta, always with one). Its card
    // may be left by "Back", or closed with the program gone to the background: every list of
    // the catalogs is shown without such a catalog (a tap on it opened Flibusta, the address
    // taken when there is none).
    bool dropped = false;
    for (int n = (int)_catalogs.size() - 1; n > 0; n--) {
        if (!_catalogs[n].url.empty())
            continue;
        const int def = defaultCatalog();
        _catalogs.erase(_catalogs.begin() + n);
        if (def == n)
            setDefaultCatalog(-1);
        else if (def > n)
            setDefaultCatalog(def - 1);
        if (_catalog == n)
            _catalog = -1;
        else if (_catalog > n)
            _catalog--;
        dropped = true;
    }
    if (dropped) {
        _editCatalog = -1;
        saveCatalogs();
    }
}

void OpdsBrowser::saveCatalogs()
{
    CRPropRef props = main_win->getProps();
    char key[96];
    if (!_catalogs.empty()) {
        snprintf(key, sizeof(key), "%s0.url", PROP_OPDS_CATALOG);
        props->setString(key, _catalogs[0].url);
        snprintf(key, sizeof(key), "%s0.user", PROP_OPDS_CATALOG);
        if (!_catalogs[0].user.empty() || props->hasProperty(key)) {
            props->setString(key, _catalogs[0].user);
            snprintf(key, sizeof(key), "%s0.password", PROP_OPDS_CATALOG);
            props->setString(key, _catalogs[0].password);
        }
    }
    for (int n = 1; n <= OPDS_MAX_CATALOGS; n++) {
        bool used = n < (int)_catalogs.size();
        snprintf(key, sizeof(key), "%s%d.url", PROP_OPDS_CATALOG, n);
        if (!used && !props->hasProperty(key))
            break;
        props->setString(key, used ? _catalogs[n].url : lString32::empty_str);
        snprintf(key, sizeof(key), "%s%d.name", PROP_OPDS_CATALOG, n);
        props->setString(key, used ? _catalogs[n].name : lString32::empty_str);
        // the login is written only where there is one, or was: the catalogs of the user that
        // never had one keep their lines in cr3.ini as they were
        snprintf(key, sizeof(key), "%s%d.user", PROP_OPDS_CATALOG, n);
        const bool login = used && !_catalogs[n].user.empty();
        if (login || props->hasProperty(key)) {
            props->setString(key, login ? _catalogs[n].user : lString32::empty_str);
            snprintf(key, sizeof(key), "%s%d.password", PROP_OPDS_CATALOG, n);
            props->setString(key, login ? _catalogs[n].password : lString32::empty_str);
        }
    }
    main_win->saveSettings(lString32::empty_str);
}

int OpdsBrowser::defaultCatalog()
{
    int n = main_win->getProps()->getIntDef(PROP_OPDS_DEFAULT, 1);
    return n >= 1 && n <= (int)_catalogs.size() ? n - 1 : -1;
}

void OpdsBrowser::setDefaultCatalog(int index)
{
    main_win->getProps()->setInt(PROP_OPDS_DEFAULT, index + 1);
    main_win->saveSettings(lString32::empty_str);
}

int OpdsBrowser::maxCatalogs()
{
    // rows of the list: the catalogs, "Add catalog...", "Edit catalogs..."
    int n = _catalogRows - 2;
    if (n > OPDS_MAX_CATALOGS + 1)
        n = OPDS_MAX_CATALOGS + 1;
    return n < 1 ? 1 : n;
}

void OpdsBrowser::open(CRGUIWindowManager * wm)
{
    _fromSettings = false;
    loadCatalogs();
    int def = defaultCatalog();
    if (def < 0) {
        showCatalogs(wm, false);
        return;
    }
    openCatalog(wm, def, false);
}

void OpdsBrowser::openCatalogs(CRGUIWindowManager * wm)
{
    loadCatalogs();
    showCatalogs(wm, false);
}

void OpdsBrowser::openCatalogs(CRGUIWindowManager * wm, bool fromSettings)
{
    _fromSettings = fromSettings;
    openCatalogs(wm);
}

void OpdsBrowser::openCatalog(CRGUIWindowManager * wm, int index, bool fromList)
{
    if (index < 0 || index >= (int)_catalogs.size()) {
        showCatalogs(wm, false);
        return;
    }
    _catalog = index;
    useCredentials();
    if (_history.empty() || _history[0].baseUrl != rootUrl()) {
        _history.clear();
        _screens.clear();
        _refused = false;
        if (!load(rootUrl(), true)) {
            if (_refused) {
                // a catalog that wants a login: its card, where the login and the password are set
                // (the owner: the message was gone at once and nothing showed what to do)
                _editCatalog = index;
                _catalogsEdit = true;
                showCard(wm);
            } else if (fromList) {
                showCatalogs(wm, _catalogsEdit);
            }
            return;
        }
    }
    _bookIndex = -1;
    // inside a catalog "Back to the book" leaves to the book, wherever the list was opened from
    _fromSettings = false;
    showList(wm);
}

void OpdsBrowser::showCatalogs(CRGUIWindowManager * wm, bool edit)
{
    dropCatalogsWithoutAddress();
    _catalogsEdit = edit;
    lvRect rc = wm->getScreen()->getRect();
    OpdsMenu * menu = new OpdsMenu(wm, lString32(edit ? _("Edit catalogs") : _("OPDS catalogs")), rc, false);
    _catalogRows = menu->setupRows(true);
    if (edit) {
        menu->setCloseCommand(OPDS_CMD_CATALOGS);
        menu->add(OPDS_CMD_CATALOGS, backTo(lString32(_("OPDS catalogs"))));
    } else {
        menu->add(OPDS_CMD_CLOSE, lString32(MARK_PREV) +
                  lString32(_fromSettings ? _("Back to settings") : _("Back to the book")));
    }
    int def = defaultCatalog();
    for (int i = 0; i < (int)_catalogs.size(); i++) {
        lString32 sub = _catalogs[i].url;
        if (i == def)
            sub = lString32(_("Default catalog")) + lString32(DOT) + sub;
        if (edit)
            menu->add(OPDS_CMD_CATALOG_EDIT + i, _catalogs[i].name, sub);
        else
            menu->add(OPDS_CMD_CATALOG_OPEN + i, lString32(MARK_OPEN) + _catalogs[i].name, sub);
    }
    menu->add(OPDS_CMD_CATALOG_ADD, lString32(_("Add catalog...")));
    if (!edit)
        menu->add(OPDS_CMD_CATALOGS_EDIT, lString32(_("Edit catalogs...")),
                  lString32(_("Name, address, default catalog")));
    activate(wm, menu);
}

void OpdsBrowser::showCard(CRGUIWindowManager * wm)
{
    if (_editCatalog < 0 || _editCatalog >= (int)_catalogs.size()) {
        showCatalogs(wm, true);
        return;
    }
    const OpdsCatalog & c = _catalogs[_editCatalog];
    bool builtIn = _editCatalog == 0; // Flibusta
    lvRect rc = wm->getScreen()->getRect();
    OpdsMenu * menu = new OpdsMenu(wm, c.name, rc, false);
    menu->setupRows(true);
    menu->setCloseCommand(OPDS_CMD_CATALOGS_EDIT);
    menu->add(OPDS_CMD_CATALOGS_EDIT, backTo(lString32(_("Edit catalogs"))));
    if (!c.url.empty())
        menu->add(OPDS_CMD_CATALOG_OPEN + _editCatalog, lString32(MARK_OPEN) + lString32(_("Open catalog")));
    if (builtIn)
        menu->add(OPDS_CMD_CATALOG_CARD, c.name, lString32(_("Built-in catalog: it cannot be renamed or deleted")));
    else
        menu->add(OPDS_CMD_CATALOG_NAME, lString32(_("Name...")), c.name);
    menu->add(OPDS_CMD_CATALOG_URL, lString32(_("Address...")), c.url.empty() ? lString32(_("Not set")) : c.url);
    // a catalog closed by a password (a library of Calibre, the known users of Librusec)
    menu->add(OPDS_CMD_CATALOG_USER, lString32(_("Login...")),
              c.user.empty() ? lString32(_("None: the catalog is open to all")) : c.user);
    lString32 stars;
    for (int i = 0; i < (int)c.password.length(); i++)
        stars << U"*";
    menu->add(OPDS_CMD_CATALOG_PASSWORD, lString32(_("Password...")),
              c.password.empty() ? lString32(_("None")) : stars);
    if (!c.user.empty() || !c.password.empty())
        menu->add(OPDS_CMD_CATALOG_FORGET, lString32(_("Forget login and password")));
    bool isDefault = defaultCatalog() == _editCatalog;
    menu->add(OPDS_CMD_CATALOG_DEFAULT,
              lString32(isDefault ? "[x]  " : "[  ]  ") + lString32(_("Default catalog")),
              lString32(CRMenu::keysOnly() ? _("Opened first") : _("The catalog icon of the touch menu opens it")));
    if (!builtIn)
        menu->add(OPDS_CMD_CATALOG_DELETE, lString32(_("Delete catalog")));
    activate(wm, menu);
}

void OpdsBrowser::showDeleteQuestion(CRGUIWindowManager * wm)
{
    if (_editCatalog <= 0 || _editCatalog >= (int)_catalogs.size()) {
        showCatalogs(wm, true);
        return;
    }
    const OpdsCatalog & c = _catalogs[_editCatalog];
    lvRect rc = wm->getScreen()->getRect();
    OpdsMenu * menu = new OpdsMenu(wm, lString32(_("Delete catalog")), rc, false);
    menu->setupRows(true);
    menu->setCloseCommand(OPDS_CMD_CATALOG_CARD);
    menu->add(OPDS_CMD_CATALOG_CARD, backTo(c.name));
    menu->add(OPDS_CMD_CATALOG_DELETE_APPLY, lString32(_("Delete catalog")) + U" \"" + c.name + U"\"", c.url);
    activate(wm, menu);
}

void OpdsBrowser::editText(const char * title, const lString32 & value, void (*handler)(char *))
{
    lString8 text = UnicodeToUtf8(value);
    strncpy(keyBuffer, text.c_str(), sizeof(keyBuffer) - 1);
    keyBuffer[sizeof(keyBuffer) - 1] = 0;
    pbOpenKeyboard(title, keyBuffer, sizeof(keyBuffer) - 1, handler);
}

bool OpdsBrowser::fetch(const std::string & url, opds::Feed & feed)
{
    CRLog::info("OPDS: load %s", url.c_str());
    if (!ensureNetwork()) {
        pbMessageLater(ICON_WARNING, "OPDS", _("No network connection. Turn on Wi-Fi and try again."), 4000);
        return false;
    }
    // No pbBusyHide(): the next drawing of the windows takes the sign off.
    pbBusyShow();
    std::string body = web::get(url);
    CRLog::info("OPDS: got %d bytes, HTTP %ld", (int)body.size(), web::lastHttpCode);
    pbLogStep("OPDS: a list loaded");

    // The answer is looked at before it is read as a catalog: the page of an error 503 went to the
    // parser, and the reader saw "did not return an OPDS catalog" with a piece of HTML.
    const opds::Failure failure = opds::whyFailed(web::lastCurlCode, web::lastHttpCode, body);
    if (failure == opds::FAIL_LOGIN && loginRefused())
        return false;
    if (failure != opds::FAIL_NONE) {
        CRLog::error("OPDS: %s: curl %d, HTTP %ld, cause %d; the answer begins: %s", url.c_str(), web::lastCurlCode,
                     web::lastHttpCode, (int)failure, body.substr(0, 200).c_str());
        pbMessageLater(ICON_WARNING, "OPDS", failureMessage(failure).c_str(), 6000);
        return false;
    }
    std::string error;
    struct timeval parseStart, parseEnd;
    gettimeofday(&parseStart, NULL);
    bool parsed = feed.parse(body, url, error);
    gettimeofday(&parseEnd, NULL);
    CRLog::info("perf: OPDS feed of %d bytes parsed in %.1f ms", (int)body.size(),
                (parseEnd.tv_sec - parseStart.tv_sec) * 1000.0 + (parseEnd.tv_usec - parseStart.tv_usec) / 1000.0);
    if (!parsed) {
        // (what the parser says is for the log)
        CRLog::error("OPDS: parse error for %s: %s; the answer begins: %s", url.c_str(), error.c_str(),
                     body.substr(0, 200).c_str());
        const bool cut = body.find("<feed") != std::string::npos;
        pbMessageLater(ICON_WARNING, "OPDS",
                       cut ? _("The catalog came damaged or cut short. Try again.")
                           : _("The server did not return an OPDS catalog. Check the catalog address."), 5000);
        return false;
    }
    if (feed.entries.size() > OPDS_MAX_ENTRIES)
        feed.entries.resize(OPDS_MAX_ENTRIES);
    return true;
}

bool OpdsBrowser::load(const std::string & url, bool push)
{
    opds::Feed feed;
    if (!fetch(url, feed))
        return false;
    if (push || _history.empty()) {
        _history.push_back(feed);
        _screens.push_back(0);
    } else {
        _history.back() = feed;
        _screens.back() = 0;
    }
    return true;
}

// Appends the next catalog page (rel="next") to the current list.
bool OpdsBrowser::loadMore()
{
    if (_history.empty() || _history.back().nextHref.empty())
        return false;
    opds::Feed more;
    if (!fetch(_history.back().nextHref, more))
        return false;
    opds::Feed & feed = _history.back();
    size_t before = feed.entries.size();
    for (size_t i = 0; i < more.entries.size() && feed.entries.size() < OPDS_MAX_ENTRIES; i++)
        feed.entries.push_back(more.entries[i]);
    feed.nextHref = more.nextHref;
    CRLog::info("OPDS: appended %d entries, next page: %s", (int)(feed.entries.size() - before),
                feed.nextHref.empty() ? "none" : "yes");
    return feed.entries.size() > before;
}

bool OpdsBrowser::hasSearchRow() const
{
    return _history.size() == 1 && !_history.back().searchTemplate.empty();
}

// Every screen starts with the catalog menu row; screen 0 also holds the optional search row.
int OpdsBrowser::entriesOnScreen(int screen) const
{
    int n = _rows - 1 - ((screen == 0 && hasSearchRow()) ? 1 : 0);
    return n < 1 ? 1 : n;
}

int OpdsBrowser::firstEntryOfScreen(int screen) const
{
    if (screen <= 0)
        return 0;
    return entriesOnScreen(0) + (screen - 1) * entriesOnScreen(1);
}

void OpdsBrowser::showList(CRGUIWindowManager * wm)
{
    if (_history.empty())
        return;
    _bookIndex = -1;
    const opds::Feed & feed = _history.back();
    int & screen = _screens.back();
    lvRect rc = wm->getScreen()->getRect();
    lString32 caption = u16(feed.title.empty() ? std::string("OPDS") : feed.title);
    OpdsMenu * menu = new OpdsMenu(wm, caption, rc, true);
    _rows = menu->setupRows(true);

    int total = (int)feed.entries.size();
    if (total > entriesOnScreen(0) || !feed.nextHref.empty())
        _rows = menu->rowsFor(_rows + 1);
    while (screen > 0 && firstEntryOfScreen(screen) >= total)
        screen--;
    int first = firstEntryOfScreen(screen);
    int count = entriesOnScreen(screen);
    int last = first + count; // exclusive
    if (last > total)
        last = total;

    // the arrow at the caption and the first row: one catalog level up, from the start page
    // back to the book
    if (_history.size() > 1) {
        const opds::Feed & up = _history[_history.size() - 2];
        menu->setCloseCommand(OPDS_CMD_BACK);
        menu->add(OPDS_CMD_BACK, backTo(u16(up.title.empty() ? std::string("OPDS") : up.title)));
    } else {
        menu->setCloseCommand(OPDS_CMD_CLOSE);
        menu->add(OPDS_CMD_CLOSE, lString32(MARK_PREV) + lString32(_("Back to the book")));
    }
    menu->add(OPDS_CMD_SERVICE, lString32(_("Catalog menu")));
    if (screen == 0 && hasSearchRow())
        menu->add(OPDS_CMD_SEARCH, lString32(_("Search...")));

    // The screens are turned with the arrows of the title. The catalog gives its list in parts:
    // while it has one more part, one more screen is counted.
    int screens = 1;
    while (firstEntryOfScreen(screens) < total)
        screens++;
    if (!feed.nextHref.empty())
        screens++;
    menu->setScreens(screen, screens);

    for (int i = first; i < last; i++) {
        const opds::Entry & e = feed.entries[i];
        if (e.isBook()) {
            lString32 sub = u16(e.authorsText());
            if (!e.canDownload() && !e.unsupportedTypes.empty()) {
                if (!sub.empty()) sub << U"  ";
                sub << U"[" << u16(e.unsupportedTypes[0]) << U"]";
            }
            menu->add(OPDS_CMD_ENTRY + i, u16(e.title), sub);
        } else {
            menu->add(OPDS_CMD_ENTRY + i, lString32(MARK_OPEN) + u16(e.title), u16(e.summary));
        }
    }
    activate(wm, menu);
}

// Service menu: actions that do not fit into the list screens.
void OpdsBrowser::showService(CRGUIWindowManager * wm)
{
    lvRect rc = wm->getScreen()->getRect();
    OpdsMenu * menu = new OpdsMenu(wm, lString32(_("Catalog menu")), rc, false);
    menu->setupRows(true);
    menu->setCloseCommand(OPDS_CMD_SHOW_LIST);
    menu->add(OPDS_CMD_SHOW_LIST, lString32(MARK_PREV) + lString32(_("Back to the list")));
    if (_history.size() > 1)
        menu->add(OPDS_CMD_BACK, lString32(MARK_UP) + lString32(_("Back")));
    if (!_history.empty() && !_history.back().searchTemplate.empty())
        menu->add(OPDS_CMD_SEARCH, lString32(_("Search...")));
    if (_history.size() > 1)
        menu->add(OPDS_CMD_HOME, lString32(_("Catalog start page")));
    menu->add(OPDS_CMD_CATALOGS, lString32(_("Other catalog...")));
    if (_catalog >= 0)
        menu->add(OPDS_CMD_SET_URL, lString32(_("Catalog address...")), u16(rootUrl()));
    menu->add(OPDS_CMD_CLOSE, lString32(MARK_PREV) + lString32(_("Back to the book")));
    activate(wm, menu);
}

const opds::Entry * OpdsBrowser::currentBook()
{
    if (_history.empty() || _bookIndex < 0 || _bookIndex >= (int)_history.back().entries.size())
        return NULL;
    return &_history.back().entries[_bookIndex];
}

void OpdsBrowser::showBook(CRGUIWindowManager * wm, int index)
{
    _bookIndex = index;
    const opds::Entry * e = currentBook();
    if (!e) { showList(wm); return; }

    lvRect rc = wm->getScreen()->getRect();
    OpdsMenu * menu = new OpdsMenu(wm, u16(e->title), rc, false);
    int rows = menu->setupRows(true);
    menu->setCloseCommand(OPDS_CMD_SHOW_LIST);

    menu->add(OPDS_CMD_SHOW_LIST, lString32(MARK_PREV) + lString32(_("Back to the list")));
    // Full title and author; a tap shows the description.
    menu->add(e->summary.empty() ? OPDS_CMD_SHOW_BOOK : OPDS_CMD_INFO, u16(e->title), u16(e->authorsText()));
    for (size_t k = 0; k < e->formats.size(); k++)
        menu->add(OPDS_CMD_FORMAT + (int)k,
                  lString32(_("Download and open")) + U" " + u16(e->formats[k].label));
    if (!e->canDownload())
        menu->add(OPDS_CMD_SHOW_LIST, lString32(_("CoolReader cannot open this format")));
    for (size_t k = 0; k < e->related.size() && menu->getItems().length() < rows; k++) {
        std::string t = e->related[k].title.empty() ? std::string("...") : e->related[k].title;
        menu->add(OPDS_CMD_RELATED + (int)k, lString32(MARK_OPEN) + u16(t));
    }
    activate(wm, menu);
}

namespace {

// Wraps a paragraph into lines; the first line carries the label and the indent.
void addParagraph(std::vector<InfoLine> & lines, LVFontRef font, LVFontRef labelFont,
                  const lString32 & label, const lString32 & text, int width, int indent)
{
    int firstWidth = width - indent - (label.empty() ? 0 : textWidth(labelFont, label));
    std::vector<lString32> parts = wrapText(font, text, firstWidth, width);
    if (parts.empty() && !label.empty())
        parts.push_back(lString32::empty_str);
    for (size_t i = 0; i < parts.size(); i++) {
        InfoLine line;
        line.font = font;
        line.text = parts[i];
        if (i == 0) {
            line.label = label;
            line.indent = indent;
        }
        lines.push_back(line);
    }
}

void addGap(std::vector<InfoLine> & lines, LVFontRef font)
{
    if (lines.empty() || lines.back().text.empty())
        return;
    InfoLine gap;
    gap.font = font;
    lines.push_back(gap);
}

} // namespace

// Book description as a catalog screen, two lines per row: title and author in bold, then the
// book data ("Genre: ...", and the "Year: ..." lines Flibusta appends to the description) with
// bold labels, then the description paragraphs. A tap anywhere returns to the book screen.
// A firmware dialog is not used here: the reader page repaints over it as soon as the catalog
// menu closes.
void OpdsBrowser::showInfo(CRGUIWindowManager * wm)
{
    const opds::Entry * e = currentBook();
    if (!e) { showList(wm); return; }

    lvRect rc = wm->getScreen()->getRect();
    OpdsMenu * menu = new OpdsMenu(wm, u16(e->title), rc, false);
    // a row holds two lines of the text: separator lines of the skin would cut it every two lines
    menu->setPlainRows();
    int rows = menu->setupRows(true);
    menu->setCloseCommand(OPDS_CMD_SHOW_BOOK);
    menu->add(OPDS_CMD_SHOW_BOOK, backTo(u16(e->title)));

    int width = menu->rowTextWidth();
    std::vector<InfoLine> lines;
    addParagraph(lines, menu->titleFont, menu->labelFont, lString32::empty_str, u16(e->title), width, 0);
    addParagraph(lines, menu->labelFont, menu->labelFont, lString32::empty_str, u16(e->authorsText()), width, 0);
    addGap(lines, menu->subFont);

    if (!e->categories.empty()) {
        lString32 genres;
        for (size_t i = 0; i < e->categories.size(); i++) {
            if (i > 0) genres << U", ";
            genres << u16(e->categories[i]);
        }
        addParagraph(lines, menu->subFont, menu->labelFont, lString32(_("Genre")) + U": ", genres, width, 0);
    }
    lString32 summary = u16(e->summary);
    std::vector<lString32> paragraphs;
    for (int start = 0; start <= summary.length(); ) {
        int end = start;
        while (end < summary.length() && summary[end] != U'\n')
            end++;
        lString32 p = summary.substr(start, end - start);
        p.trim();
        if (!p.empty())
            paragraphs.push_back(p);
        start = end + 1;
    }
    for (size_t i = 0; i < paragraphs.size(); i++) {
        int colon;
        if (isFieldLine(paragraphs[i], colon))
            addParagraph(lines, menu->subFont, menu->labelFont, paragraphs[i].substr(0, colon + 2),
                         paragraphs[i].substr(colon + 2), width, 0);
    }
    addGap(lines, menu->subFont);
    for (size_t i = 0; i < paragraphs.size(); i++) {
        int colon;
        if (!isFieldLine(paragraphs[i], colon))
            addParagraph(lines, menu->bodyFont, menu->labelFont, lString32::empty_str, paragraphs[i],
                         width, menu->bodyFont->getHeight());
    }
    while (!lines.empty() && lines.back().text.empty() && lines.back().label.empty())
        lines.pop_back();

    size_t maxLines = (size_t)rows * 2;
    if (lines.size() > maxLines) {
        lines.resize(maxLines);
        InfoLine & last = lines.back();
        last.text << ELLIPSIS;
        last.text = fitText(last.font, last.text, width - last.indent);
    }
    for (size_t i = 0; i < lines.size(); i += 2) {
        OpdsItem * item = new OpdsItem(menu, OPDS_CMD_SHOW_BOOK, lString32::empty_str, lString32::empty_str,
                                       OpdsItem::TEXT);
        item->first = lines[i];
        if (i + 1 < lines.size())
            item->second = lines[i + 1];
        menu->addItem(item);
    }
    activate(wm, menu);
}

void OpdsBrowser::download(CRGUIWindowManager * wm, int formatIndex)
{
    const opds::Entry * e = currentBook();
    if (!e || formatIndex < 0 || formatIndex >= (int)e->formats.size()) {
        showList(wm);
        return;
    }
    const opds::Acquisition & a = e->formats[formatIndex];

    lString32 dir16 = main_win->getProps()->getStringDef(PROP_OPDS_DOWNLOAD_DIR, OPDS_DEFAULT_DIR);
    LVCreateDirectory(dir16);
    std::string dir = UnicodeToUtf8(dir16).c_str();
    if (!dir.empty() && dir[dir.size() - 1] != '/')
        dir += '/';
    std::string path = dir + opds::makeBookFileName(*e, a);

    if (!LVFileExists(u16(path))) {
        std::string part = path + ".part";
        CRLog::info("OPDS: download %s -> %s", a.href.c_str(), path.c_str());
        if (!ensureNetwork()) {
            pbMessageLater(ICON_WARNING, "OPDS", _("No network connection. Turn on Wi-Fi and try again."), 4000);
            showBook(wm, _bookIndex);
            return;
        }
        pbBusyShow();
        bool ok = web::getBinary(a.href, part);
        std::string reason;
        if (ok && (web::lastHttpCode == 401 || web::lastHttpCode == 403)) {
            // the catalog gives its files to the users it knows (Librusec)
            remove(part.c_str());
            loginRefused();
            showBook(wm, _bookIndex);
            return;
        }
        if (!ok && web::lastCurlCode == CURLE_WRITE_ERROR) {
            reason = _("Cannot save the book file.");
        } else if (!ok || web::lastHttpCode >= 400) {
            // the text of an error is no book, whatever it looks like (a short text would pass for a TXT)
            const opds::Failure failure = opds::whyFailed(web::lastCurlCode, web::lastHttpCode, headOfFile(part));
            reason = failureMessage(failure).c_str();
            ok = false;
        } else if (!looksLikeBook(part, a.extension, reason)) {
            // an error page sent as if it were the book: its cause, when the page tells one
            const opds::Failure failure = opds::whyFailed(0, web::lastHttpCode, headOfFile(part));
            if (failure == opds::FAIL_OVERLOADED || failure == opds::FAIL_SERVER || failure == opds::FAIL_ROBOT_CHECK)
                reason = failureMessage(failure).c_str();
            ok = false;
        }
        if (!ok) {
            remove(part.c_str());
            lString8 text(_("Download failed."));
            if (!reason.empty()) text << "\n" << reason.c_str();
            pbMessageLater(ICON_WARNING, "OPDS", text.c_str(), 6000);
            showBook(wm, _bookIndex);
            return;
        }
        if (rename(part.c_str(), path.c_str()) != 0) {
            remove(part.c_str());
            pbMessageLater(ICON_WARNING, "OPDS", _("Cannot save the book file."), 4000);
            showBook(wm, _bookIndex);
            return;
        }
        requestLibraryScan();
    } else {
        CRLog::info("OPDS: already downloaded %s", path.c_str());
    }
    pbOpenDownloadedBook(u16(path));
}

void OpdsBrowser::editUrl(CRGUIWindowManager * wm)
{
    (void)wm;
    editText(_("OPDS catalog address"), u16(rootUrl()), urlKeyboardHandler);
}

bool OpdsBrowser::onCommand(CRGUIWindowManager * wm, int command, int params)
{
    (void)params;
    CRLog::trace("OpdsBrowser::onCommand(%d)", command);
    switch (command) {
    case OPDS_CMD_CLOSE:
        // the list of catalogs opened from the settings menu: back to that menu, at its item
        if (_fromSettings) {
            _fromSettings = false;
            wm->postCommand(MCMD_SETTINGS, PB_CMD_OPDS_CATALOGS);
        }
        return true;
    case OPDS_CMD_SHOW_LIST:
        showList(wm);
        return true;
    case OPDS_CMD_SHOW_BOOK:
        showBook(wm, _bookIndex);
        return true;
    case OPDS_CMD_SERVICE:
        showService(wm);
        return true;
    case OPDS_CMD_BACK:
        if (_history.size() > 1) {
            _history.pop_back();
            _screens.pop_back();
        }
        showList(wm);
        return true;
    case OPDS_CMD_HOME:
        if (_history.size() > 1) {
            _history.resize(1);
            _screens.resize(1);
        }
        showList(wm);
        return true;
    case OPDS_CMD_PREV:
        if (!_screens.empty() && _screens.back() > 0) {
            _screens.back()--;
        } else if (_history.size() > 1) {
            _history.pop_back();
            _screens.pop_back();
        }
        showList(wm);
        return true;
    case OPDS_CMD_NEXT:
        if (!_history.empty()) {
            int screen = _screens.back();
            int total = (int)_history.back().entries.size();
            int nextFirst = firstEntryOfScreen(screen + 1);
            if (nextFirst < total || loadMore())
                _screens.back() = screen + 1;
        }
        showList(wm);
        return true;
    case OPDS_CMD_SEARCH:
        keyBuffer[0] = 0;
        pbOpenKeyboard(_("Search: author or title"), keyBuffer, sizeof(keyBuffer) - 1, searchKeyboardHandler);
        return true;
    case OPDS_CMD_SEARCH_APPLY:
        if (!_history.empty() && !_history.back().searchTemplate.empty() && keyBuffer[0]) {
            std::string url = opds::makeSearchUrl(_history.back().searchTemplate, keyBuffer);
            load(url, true);
        }
        showList(wm);
        return true;
    case OPDS_CMD_SET_URL:
        editUrl(wm);
        return true;
    case OPDS_CMD_SET_URL_APPLY:
        {
            lString32 url = normalizeUrl(Utf8ToUnicode(lString8(keyBuffer)));
            if (!url.empty() && _catalog >= 0 && _catalog < (int)_catalogs.size()) {
                _catalogs[_catalog].url = url;
                saveCatalogs();
                _history.clear();
                _screens.clear();
                if (load(rootUrl(), true))
                    showList(wm);
            } else {
                showList(wm);
            }
        }
        return true;
    case OPDS_CMD_CATALOGS:
        openCatalogs(wm);
        return true;
    case OPDS_CMD_CATALOGS_EDIT:
        showCatalogs(wm, true);
        return true;
    case OPDS_CMD_CATALOGS_SHOW:
        showCatalogs(wm, _catalogsEdit);
        return true;
    case OPDS_CMD_CATALOG_ADD:
        if ((int)_catalogs.size() >= maxCatalogs()) {
            pbMessageLater(ICON_INFORMATION, "OPDS", _("The list is full. Delete a catalog first."), 3000);
            showCatalogs(wm, _catalogsEdit);
            return true;
        }
        {
            // The card of the new catalog at once: its name, address, login and password in one
            // place (the owner: two keyboards, address and name, and the login only after the
            // card was found by Edit catalogs). A catalog left with no address is dropped.
            OpdsCatalog c;
            c.name = lString32(_("New catalog"));
            _catalogs.push_back(c);
            _editCatalog = (int)_catalogs.size() - 1;
            _catalogsEdit = true;
            showCard(wm);
        }
        return true;
    case OPDS_CMD_CATALOG_CARD:
        showCard(wm);
        return true;
    case OPDS_CMD_CATALOG_NAME:
        if (_editCatalog > 0 && _editCatalog < (int)_catalogs.size())
            editText(_("Catalog name"), _catalogs[_editCatalog].name, cardNameKeyboardHandler);
        return true;
    case OPDS_CMD_CATALOG_NAME_APPLY:
        if (_editCatalog > 0 && _editCatalog < (int)_catalogs.size()) {
            lString32 name = Utf8ToUnicode(lString8(keyBuffer));
            name.trim();
            if (!name.empty()) {
                _catalogs[_editCatalog].name = name;
                saveCatalogs();
            }
        }
        showCard(wm);
        return true;
    case OPDS_CMD_CATALOG_URL:
        if (_editCatalog >= 0 && _editCatalog < (int)_catalogs.size())
            editText(_("OPDS catalog address"), _catalogs[_editCatalog].url.empty() ? lString32("https://")
                     : _catalogs[_editCatalog].url, cardUrlKeyboardHandler);
        return true;
    case OPDS_CMD_CATALOG_URL_APPLY:
        if (_editCatalog >= 0 && _editCatalog < (int)_catalogs.size()) {
            lString32 url = normalizeUrl(Utf8ToUnicode(lString8(keyBuffer)));
            if (!url.empty() && url != lString32("https://")) {
                if (_catalogs[_editCatalog].url.empty() && _catalogs[_editCatalog].name == lString32(_("New catalog")))
                    _catalogs[_editCatalog].name = hostName(url);
                _catalogs[_editCatalog].url = url;
                saveCatalogs();
                if (_editCatalog == _catalog) {
                    _history.clear();
                    _screens.clear();
                }
            }
        }
        showCard(wm);
        return true;
    case OPDS_CMD_CATALOG_USER:
        if (_editCatalog >= 0 && _editCatalog < (int)_catalogs.size())
            editText(_("Login of the catalog"), _catalogs[_editCatalog].user, cardUserKeyboardHandler);
        return true;
    case OPDS_CMD_CATALOG_PASSWORD:
        // (typed anew: the password is not shown in the field)
        if (_editCatalog >= 0 && _editCatalog < (int)_catalogs.size())
            editText(_("Password of the catalog"), lString32::empty_str, cardPasswordKeyboardHandler);
        return true;
    case OPDS_CMD_CATALOG_USER_APPLY:
    case OPDS_CMD_CATALOG_PASSWORD_APPLY:
    case OPDS_CMD_CATALOG_FORGET:
        if (_editCatalog >= 0 && _editCatalog < (int)_catalogs.size()) {
            OpdsCatalog & c = _catalogs[_editCatalog];
            lString32 value = Utf8ToUnicode(lString8(keyBuffer));
            if (command == OPDS_CMD_CATALOG_USER_APPLY) {
                value.trim();
                c.user = value;
            } else if (command == OPDS_CMD_CATALOG_PASSWORD_APPLY) {
                c.password = value;
            } else {
                c.user.clear();
                c.password.clear();
            }
            saveCatalogs();
            if (_editCatalog == _catalog) {
                // the pages of the catalog are loaded again with the new login
                useCredentials();
                _history.clear();
                _screens.clear();
            }
        }
        showCard(wm);
        return true;
    case OPDS_CMD_CATALOG_DEFAULT:
        if (_editCatalog >= 0 && _editCatalog < (int)_catalogs.size())
            setDefaultCatalog(defaultCatalog() == _editCatalog ? -1 : _editCatalog);
        showCard(wm);
        return true;
    case OPDS_CMD_CATALOG_DELETE:
        showDeleteQuestion(wm);
        return true;
    case OPDS_CMD_CATALOG_DELETE_APPLY:
        if (_editCatalog > 0 && _editCatalog < (int)_catalogs.size()) {
            int def = defaultCatalog();
            _catalogs.erase(_catalogs.begin() + _editCatalog);
            saveCatalogs();
            if (def == _editCatalog)
                setDefaultCatalog(-1);
            else if (def > _editCatalog)
                setDefaultCatalog(def - 1);
            if (_catalog == _editCatalog) {
                _catalog = -1;
                _history.clear();
                _screens.clear();
            } else if (_catalog > _editCatalog) {
                _catalog--;
            }
            _editCatalog = -1;
        }
        showCatalogs(wm, true);
        return true;
    case OPDS_CMD_INFO:
        showInfo(wm);
        return true;
    case OPDS_CMD_FIRST + 9999: // empty filler row
        showList(wm);
        return true;
    default:
        break;
    }

    if (command >= OPDS_CMD_ENTRY && command < OPDS_CMD_FORMAT) {
        int index = command - OPDS_CMD_ENTRY;
        if (_history.empty() || index >= (int)_history.back().entries.size())
            return true;
        const opds::Entry & e = _history.back().entries[index];
        if (e.isBook()) {
            showBook(wm, index);
        } else if (!e.navigationHref.empty()) {
            std::string href = e.navigationHref;
            load(href, true);
            showList(wm);
        }
        return true;
    }
    if (command >= OPDS_CMD_FORMAT && command < OPDS_CMD_RELATED) {
        download(wm, command - OPDS_CMD_FORMAT);
        return true;
    }
    if (command >= OPDS_CMD_CATALOG_OPEN && command < OPDS_CMD_CATALOG_EDIT) {
        openCatalog(wm, command - OPDS_CMD_CATALOG_OPEN, true);
        return true;
    }
    if (command >= OPDS_CMD_CATALOG_EDIT && command <= OPDS_CMD_LAST) {
        _editCatalog = command - OPDS_CMD_CATALOG_EDIT;
        showCard(wm);
        return true;
    }
    if (command >= OPDS_CMD_RELATED && command < OPDS_CMD_CATALOG_OPEN) {
        const opds::Entry * e = currentBook();
        int k = command - OPDS_CMD_RELATED;
        if (e && k < (int)e->related.size()) {
            std::string href = e->related[k].href;
            if (load(href, true)) {
                showList(wm);
                return true;
            }
        }
        showBook(wm, _bookIndex);
        return true;
    }
    return false;
}
