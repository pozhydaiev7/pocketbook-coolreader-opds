/*
 * The file manager of CoolReader on PocketBook. See pb_filemgr.h.
 */
#include "pb_popup.h"
#include "pb_busy.h"
#include "pb_filemgr.h"

#include <inkview.h>
#include <cri18n.h>
#include <lvstring.h>
#include <lvstreamutils.h>
#include <lvfntman.h>
#include <lvimg.h>
#include <crlog.h>

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <algorithm>
#include <map>

#include "mainwnd.h"
#include "settings.h"
#include "cr3pocketbook.h"
#include "opdsmenu.h"
#include "pb_filemeta.h"
#include "pb_fileutil.h"
#include "pb_uitext.h"
#include "pb_netsrc.h"
#include "pb_netside.h"
#include "pb_fmdraw.h"
#include "pb_fmsearch.h"
#include "pb_fwlibrary.h"
#include "pb_wifitransfer.h"
#include "pb_debug.h"
#ifdef CR3_PAGEDOC
#include "pb_pageview.h"
#include "pb_pdfbook.h"
#else
static void pbRecentRecords(CRFileHist * history, LVArray<int> & list, bool withOpen)
{
    for (int i = withOpen ? 0 : 1; i < history->getRecords().length(); i++)
        if (history->isRecent(i))
            list.add(i);
}
#endif

extern V3DocViewWin * main_win;
extern bool forceFullUpdates; // cr3pocketbook.cpp: every update refreshes the whole screen

using namespace opdsui;

#define PB_FM_STATE_FILE STATEPATH "/cr3/manager.state"
#define PB_FM_INTERNAL   "/mnt/ext1"
#define PB_FM_SD         "/mnt/ext2"
/// the most rows a folder shows (an index of a command has room for 3999)
#define PB_FM_MAX_ENTRIES 3999
/// the most rows a search shows, with two rows of its own before them, and how deep it goes
#define PB_FM_MAX_FOUND 1000
#define PB_FM_SEARCH_DEPTH 20
/// the room a download leaves free on the reader: its databases and settings are written there
#define PB_FM_RESERVE (200LL * 1024 * 1024)
/// the books of a folder read at once to sort it by the titles and the authors; a folder with more
/// is sorted by what is known, and its books are read screen by screen
#define PB_FM_SORT_READ_MAX 300
/// and no longer than this, milliseconds: the reader shows the hourglass meanwhile (the books not
/// read stay sorted by the names of their files until the folder is opened again)
#define PB_FM_SORT_READ_MS 6000

// the opening of a book from the manager, the book that is open (cr3pocketbook.cpp)
bool pbOpenBookOfManager(const lString32 & path);
lString32 pbCurrentBookFile();

namespace {

// (a clock nobody sets: the time of the reader may jump when Wi-Fi comes)
long long nowMs()
{
    return pbMonotonicMs();
}

lString32 num(long long n)
{
    char buf[32];
    snprintf(buf, sizeof(buf), "%lld", n);
    return lString32(buf);
}

/// "1.2 MB", "340 KB"
lString32 sizeText(long long size)
{
    char buf[48];
    if (size >= 1024LL * 1024 * 1024)
        snprintf(buf, sizeof(buf), "%.1f %s", size / (1024.0 * 1024 * 1024), _("GB"));
    else if (size >= 1024LL * 1024)
        snprintf(buf, sizeof(buf), "%.1f %s", size / (1024.0 * 1024), _("MB"));
    else
        snprintf(buf, sizeof(buf), "%lld %s", (size + 1023) / 1024, _("KB"));
    return Utf8ToUnicode(lString8(buf));
}

lString32 dateText(long long mtime)
{
    time_t t = (time_t)mtime;
    struct tm tmv;
    localtime_r(&t, &tmv);
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d.%02d.%04d", tmv.tm_mday, tmv.tm_mon + 1, tmv.tm_year + 1900);
    return lString32(buf);
}

std::string parentOf(const std::string & folder)
{
    size_t slash = folder.rfind('/');
    if (slash == std::string::npos || slash == 0)
        return "/";
    return folder.substr(0, slash);
}

std::string nameOf(const std::string & path)
{
    size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

/// the file of a book of the history: an archive for "archive.zip@/book.fb2"
std::string fileOf(const std::string & path)
{
    size_t at = path.find("@/");
    return at == std::string::npos ? path : path.substr(0, at);
}

bool isFolder(const std::string & path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

/// a storage is there: the folder is a mount point (another device than its parent)
bool mounted(const char * folder)
{
    struct stat st, parent;
    if (stat(folder, &st) != 0 || !S_ISDIR(st.st_mode))
        return false;
    return stat(parentOf(folder).c_str(), &parent) == 0 && parent.st_dev != st.st_dev;
}

lString32 freeText(const char * folder)
{
    struct statvfs vfs;
    if (statvfs(folder, &vfs) != 0)
        return lString32();
    long long total = (long long)vfs.f_blocks * vfs.f_frsize;
    long long avail = (long long)vfs.f_bavail * vfs.f_frsize;
    lString32 text = tr("free");
    text << " " << sizeText(avail) << " " << tr("of") << " " << sizeText(total);
    return text;
}

/// a book is somewhere under the folder (a limited walk: the folders of the system have many files)
bool hasBooks(const std::string & folder, int depth, int & budget, bool hidden)
{
    DIR * dir = opendir(folder.c_str());
    if (dir == NULL)
        return false;
    std::vector<std::string> subs;
    bool found = false;
    struct dirent * de;
    while (!found && (de = readdir(dir)) != NULL && --budget > 0) {
        const char * n = de->d_name;
        if (n[0] == '.' && (!hidden || n[1] == 0 || (n[1] == '.' && n[2] == 0)))
            continue;
        const std::string path = folder + "/" + n;
        struct stat st;
        if (stat(path.c_str(), &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode))
            subs.push_back(path);
        else if (!pbBookKindOfName(n).empty())
            found = true;
    }
    closedir(dir);
    for (size_t i = 0; !found && depth > 0 && i < subs.size() && budget > 0; i++)
        found = hasBooks(subs[i], depth - 1, budget, hidden);
    return found;
}

lString32 lowerText(const lString32 & s)
{
    lString32 r(s);
    r.lowercase();
    return r;
}

void fmScanTimer()
{
    PbFileManager::instance().scanStep();
}

void fmContextChosen(int index)
{
    PbFileManager::instance().contextChosen(index);
}

void fmResumeTimer()
{
    PbFileManager::instance().resumeScan();
}

void fmAskTimer()
{
    PbFileManager::instance().askNow();
}

void fmAnswered(int button)
{
    PbFileManager::instance().answered(button);
}

void fmKindsTimer()
{
    PbFileManager::instance().showKindMenu();
}

void fmKindChosen(int index)
{
    PbFileManager::instance().kindChosen(index);
}

// The text of the keyboard of the firmware, and its title (the keyboard opens a moment later and
// reads the title then). The answer goes as a command through the window that holds the place of
// the keyboard (cr3pocketbook.cpp): a command handed to a list on the screen is lost there.
char fmKeyBuffer[1024];
std::string fmKeyTitle;

void fmKeyboardTyped(char * text)
{
    executeCommand(PB_FM_CMD_TYPED, text != NULL && text[0] != 0 ? 1 : 0);
}

/// Wi-Fi on: the firmware connects to the network it knows, or shows its list of the networks
bool fmNetworkUp()
{
    return pbEnsureNetwork("file manager");
}

/// "Cancel" of the progress window of the firmware, or its Back key. The firmware looks at the touches
/// while the window is drawn again (UpdateProgressbar).
bool fmStopped = false;

void fmProgressAnswered(int)
{
    fmStopped = true;
}

/// the memory of the reader, with the room its databases need left out of what is free
class FmLocalSide : public PbLocalSide
{
public:
    virtual long long freeSpace(const std::string & folder)
    {
        const long long free = PbLocalSide::freeSpace(folder);
        // (the databases are in the internal storage)
        if (folder.compare(0, strlen(PB_FM_SD), PB_FM_SD) == 0)
            return free;
        return free < 0 ? free : (free > PB_FM_RESERVE ? free - PB_FM_RESERVE : 0);
    }
};

/// the progress of a job on the screen: "3 / 17: name", drawn again three times in two seconds
/// at the most (a drawing of the screen takes time)
class FmWatcher : public PbOpWatcher
{
    long long _shown;
public:
    FmWatcher() : _shown(0) {}
    virtual bool step(int file, int files, const std::string & name, double done, double total)
    {
        const long long now = nowMs();
        if (now - _shown < 700 || files <= 0)
            return !fmStopped;
        _shown = now;
        char number[48];
        snprintf(number, sizeof(number), "%d / %d: ", file, files);
        const double part = total > 0 ? done / total : 0;
        const int percent = (int)((file - 1 + part) * 100.0 / files);
        UpdateProgressbar((std::string(number) + pbUtf8Head(name, 80)).c_str(), percent > 100 ? 100 : percent);
        return !fmStopped;
    }
};

/// the progress bar of the firmware during a transfer: drawn again every 5 percent (a drawing of
/// the screen takes time)
struct FmProgress {
    int percent;
    std::string text;
};

bool fmProgress(double now, double total, void * data)
{
    FmProgress * p = (FmProgress *)data;
    if (total <= 0)
        return !fmStopped;
    int percent = (int)(now * 100.0 / total);
    if (percent > 100)
        percent = 100;
    if (percent >= p->percent + 5 || (percent == 100 && p->percent != 100)) {
        p->percent = percent;
        UpdateProgressbar(p->text.c_str(), percent);
    }
    return !fmStopped;
}

std::vector<PbNetServer> fmServers()
{
    if (main_win == NULL)
        return std::vector<PbNetServer>();
    return pbNetServers(main_win->getProps());
}

void fmServersSave(const std::vector<PbNetServer> & list)
{
    if (main_win == NULL)
        return;
    pbNetServersSave(main_win->getProps(), list);
    main_win->saveSettings(lString32());
}

/// the name of a server in the rows: its own, or the kind and the address
std::string fmServerName(const PbNetServer & s)
{
    if (!s.name.empty())
        return s.name;
    if (s.url.empty())
        return pbNetKindName(s.kind);
    return std::string(pbNetKindName(s.kind)) + " " + s.url;
}

/// what the row of a server shows under its name
std::string fmServerAddress(const PbNetServer & s)
{
    std::string a = s.url;
    if (s.kind == PB_NET_SMB && !s.share.empty())
        a += "/" + s.share;
    if (!s.folder.empty() && s.folder != "/")
        a += (s.folder[0] == '/' ? "" : "/") + s.folder;
    return a;
}

/// the kind of a file of a server: the kind of a book, or the extension of its name
std::string fmFileKind(const std::string & name)
{
    std::string kind = pbBookKindOfName(name);
    if (!kind.empty())
        return kind;
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot == 0 || name.size() - dot > 6)
        return std::string();
    for (size_t i = dot + 1; i < name.size(); i++)
        kind += (char)toupper((unsigned char)name[i]);
    return kind;
}

long long fmFreeSpace(const std::string & folder)
{
    struct statvfs vfs;
    if (statvfs(folder.c_str(), &vfs) != 0)
        return -1;
    return (long long)vfs.f_bavail * vfs.f_frsize;
}

lString32 fmPanelNumber(int panel)
{
    return num(panel + 1);
}

/// a secret shown in the card: its length in stars
std::string fmStars(const std::string & s)
{
    return std::string(s.size() < 12 ? s.size() : 12, '*');
}

} // namespace

// ------------------------------------------------------------ the list and its rows

class FmMenu;
static FmMenu * fmMenu = NULL;

/// the card of a network server: its fields, one a row; a tap types the field
class FmCard : public OpdsMenu
{
public:
    FmCard(CRGUIWindowManager * wm, const lString32 & caption, lvRect & rc) : OpdsMenu(wm, caption, rc, false)
    {
        fmCard = this;
    }
    virtual bool leavesToPage() { return true; }
    virtual ~FmCard()
    {
        if (fmCard == this)
            fmCard = NULL;
    }
    static FmCard * fmCard;
};
FmCard * FmCard::fmCard = NULL;

class FmItem;

/// a row of the manager: drawn from the row of the place it shows
class FmItem : public OpdsItem
{
public:
    int index;
    /// where a tap marks the row: its picture, the whole height of the row; empty: it is not marked
    lvRect markRect;
    FmItem(OpdsMenu * menu, int command, int index_, const lString32 & title)
        : OpdsItem(menu, command, title, lString32()), index(index_) {}
    virtual void Draw(LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected);
};

class FmMenu : public OpdsMenu
{
public:
    LVFontRef smallFont;
    // the pictures of the covers of the place, by the index of the row (owned by the manager)
    std::map<int, LVColorDrawBuf *> * thumbs;
    int coverHeight;    // the box of the cover or of the icon of a row; 0: the rows of one line
    int coverWidth;
    std::vector<FmItem *> rows;
    // The strip of the other panel at the right edge and the buttons of the marked rows at the
    // bottom are cut off the area of the rows (getClientRect); 0: not there.
    int stripWidth, barHeight;
    int panel;          // the number of the panel shown
    bool twoLines;      // a book has two lines, not four
    bool folderButton;  // the strip has the button of a new folder
    bool searchButton;  // and the one of the search
    int marked;

    FmMenu(CRGUIWindowManager * wm, const lString32 & caption, lvRect & rc)
        : OpdsMenu(wm, caption, rc, true), thumbs(NULL), coverHeight(0), coverWidth(0), stripWidth(0),
          barHeight(0), panel(0), twoLines(false), folderButton(false), searchButton(false), marked(0), _barDirty(false), _down(AREA_NONE), _downRow(0)
    {
        smallFont = fontMan->GetFont(pbScaledSize(19), 400, false, css_ff_sans_serif, lString8("Liberation Sans"));
        setPageCommands(PB_FM_CMD_PREV, PB_FM_CMD_NEXT);
        setCloseCommand(PB_FM_CMD_UP);
        fmMenu = this;
    }
    /// The title has the cross: back to the book from any folder (the owner). By keys, the long press of Back.
    virtual bool leavesToPage() { return true; }
    virtual ~FmMenu()
    {
        if (fmMenu == this)
            fmMenu = NULL;
    }
    virtual bool getClientRect(lvRect & rc)
    {
        const bool ok = OpdsMenu::getClientRect(rc);
        rc.right -= stripWidth;
        rc.bottom -= barHeight;
        return ok && !rc.isEmpty();
    }
    virtual void drawOver(bool whole)
    {
        LVDrawBuf & buf = *_wm->getScreen()->getCanvas();
        if (whole && stripWidth > 0)
            drawStrip(buf);
        if ((whole || _barDirty) && barHeight > 0)
            drawBar(buf);
        _barDirty = false;
    }
    /// A mark set or taken off: the row and the buttons are two small areas, each with an update of
    /// its own. One update would take all that lies between them, and count as a page.
    void redrawMark(FmItem * item, int marks)
    {
        item->setItemDirty();
        redrawRows();
        marked = marks;
        _barDirty = true;
        redrawRows();
    }
    virtual bool onTouchEvent(int x, int y, CRGUITouchEventType evType);
    /// the rows of the screen drawn again: those whose title or cover has been read
    void redrawRows()
    {
        _pageUpdate = false;
        setDirty();
        _wm->update(false);
        _pageUpdate = true;
    }
    void choose(int command, int param)
    {
        closeMenu(command, param);
    }
    int rowOfItem(int item) const
    {
        return item - _topItem;
    }
    lvRect clientRect()
    {
        lvRect client;
        getClientRect(client);
        return client;
    }
    int selectedIndex()
    {
        if (_selectedItem < 0 || _selectedItem >= _items.length())
            return -1;
        return _items[_selectedItem]->getId() - PB_FM_CMD_ENTRY;
    }
    int selectedRowTop()
    {
        lvRect client = clientRect();
        lvPoint size = getMaxItemSize();
        return client.top + size.y * (_selectedItem - _topItem);
    }
    virtual bool onCommand(int command, int params)
    {
        // a long tap on a row: its menu
        if (command == MCMD_SELECT_LONG) {
            int index = selectedIndex();
            if (index >= 0)
                PbFileManager::instance().showContextMenu(index);
            return true;
        }
        // the cross of the title, a long tap on its arrow: back to the book from any depth
        if (params == BTN_CLOSE && (command == DCMD_BUTTON_PRESSED_LONG || (command == DCMD_BUTTON_PRESSED && _wm->leaving()))) {
            closeMenu(PB_FM_CMD_CLOSE);
            return true;
        }
        return OpdsMenu::onCommand(command, params);
    }
private:
    enum Area { AREA_NONE, AREA_PANEL, AREA_FOLDER, AREA_SEARCH, AREA_BUTTON, AREA_MARK };
    enum { BUTTONS = 5 };
    bool _barDirty;
    Area _down;         // what the finger was put on
    int _downRow;       // the button or the row of it
    lvRect _buttons[BUTTONS];

    lvRect stripRect()
    {
        lvRect rc;
        OpdsMenu::getClientRect(rc);
        rc.left = rc.right - stripWidth;
        rc.bottom -= barHeight;
        return rc;
    }
    lvRect folderRect()
    {
        lvRect rc = stripRect();
        rc.top = folderButton ? rc.bottom - stripWidth * 3 / 2 : rc.bottom;
        return rc;
    }
    lvRect searchRect()
    {
        lvRect rc = folderRect();
        rc.bottom = rc.top;
        rc.top = searchButton ? rc.bottom - stripWidth * 3 / 2 : rc.bottom;
        return rc;
    }
    Area areaOf(int x, int y, int & row)
    {
        const lvPoint pt(x, y);
        row = 0;
        if (stripWidth > 0 && folderButton && folderRect().isPointInside(pt))
            return AREA_FOLDER;
        if (stripWidth > 0 && searchButton && searchRect().isPointInside(pt))
            return AREA_SEARCH;
        if (stripWidth > 0 && stripRect().isPointInside(pt))
            return AREA_PANEL;
        if (barHeight > 0)
            for (row = 0; row < BUTTONS; row++)
                if (_buttons[row].isPointInside(pt))
                    return AREA_BUTTON;
        for (row = 0; row < (int)rows.size(); row++)
            if (!rows[row]->markRect.isEmpty() && rows[row]->markRect.isPointInside(pt))
                return AREA_MARK;
        return AREA_NONE;
    }
    void drawStrip(LVDrawBuf & buf);
    void drawBar(LVDrawBuf & buf);
};

void FmMenu::drawStrip(LVDrawBuf & buf)
{
    LVDrawStateSaver saver(buf);
    fmDrawStrip(buf, stripRect(), folderButton ? folderRect().top : 0, titleFont, fmPanelNumber(1 - panel), panel == 0,
                searchButton ? searchRect().top : 0);
}

void FmMenu::drawBar(LVDrawBuf & buf)
{
    LVDrawStateSaver saver(buf);
    lvRect rc;
    OpdsMenu::getClientRect(rc);
    rc.top = rc.bottom - barHeight;
    static const char * const pictures[BUTTONS] = { PIC_COPY, PIC_FOLDER_MOVE, PIC_DELETE, PIC_ALL, PIC_NONE };
    lString32 labels[BUTTONS] = { tr("Copy"), tr("Move"), tr("Delete"), tr("All"), tr("Clear: $1") };
    labels[BUTTONS - 1].replaceParam(1, num(marked));
    fmDrawBar(buf, rc, smallFont, pictures, labels, BUTTONS, _buttons);
}

bool FmMenu::onTouchEvent(int x, int y, CRGUITouchEventType evType)
{
    int row = 0;
    if (swipeTouch(x, y, evType)) {
        // a swipe turns the list wherever it begins, on a cover or on the strip too
        _down = AREA_NONE;
        return true;
    }
    if (evType == CRTOUCH_DOWN) {
        _down = areaOf(x, y, row);
        _downRow = row;
        if (_down != AREA_NONE)
            return false;
    } else if (_down != AREA_NONE) {
        const Area area = _down;
        if (evType == CRTOUCH_DOWN_LONG && area == AREA_MARK) {
            // a long tap on the picture is a long tap on the row
            _down = AREA_NONE;
            return OpdsMenu::onTouchEvent(x, y, evType);
        }
        if (evType != CRTOUCH_UP)
            return false;
        _down = AREA_NONE;
        // the finger went elsewhere: nothing is done
        if (areaOf(x, y, row) != area || row != _downRow)
            return false;
        switch (area) {
        case AREA_PANEL:
            choose(PB_FM_CMD_PANEL, 0);
            return true;
        case AREA_FOLDER:
            choose(PB_FM_CMD_NEW_FOLDER, 0);
            return true;
        case AREA_SEARCH:
            choose(PB_FM_CMD_FIND, 0);
            return true;
        case AREA_BUTTON: {
            static const int commands[BUTTONS] = { PB_FM_CMD_COPY, PB_FM_CMD_MOVE, PB_FM_CMD_DELETE,
                                                   PB_FM_CMD_MARK_ALL, PB_FM_CMD_MARK_NONE };
            choose(commands[row], -1);
            return true;
        }
        case AREA_MARK:
            PbFileManager::instance().toggleMark(rows[row]->index);
            return true;
        default:
            return true;
        }
    }
    return OpdsMenu::onTouchEvent(x, y, evType);
}

void FmItem::Draw(LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected)
{
    (void)valueSkin;
    (void)selected;
    _itemDirty = false;
    drawnRect = rc;
    skin->draw(buf, rc);
    FmMenu * menu = static_cast<FmMenu *>(_owner);
    PbFileManager & fm = PbFileManager::instance();
    if (index < 0 || index >= (int)fm._entries.size())
        return;
    const PbFileManager::Entry & e = fm._entries[index];
    const lUInt32 color = skin->getTextColor(), back = skin->getBackgroundColor();
    buf.SetTextColor(color);
    buf.SetBackgroundColor(skin->getBackgroundColor());
    LVFontRef tf = menu->titleFont, sf = menu->subFont, xf = menu->smallFont;
    lvRect borders = skin->getBorderWidths();
    const int pad = sf->getHeight() / 3;
    lvRect r = rc;
    r.left += borders.left + pad;
    r.right -= borders.right + pad;
    r.top += borders.top;
    r.bottom -= borders.bottom;
    if (r.width() <= 0 || r.height() <= 0)
        return;
    int line = menu->ownSeparator();
    if (line > 0)
        buf.FillRect(r.left, rc.bottom - line, r.right, rc.bottom, color);
    lvRect oldClip;
    buf.GetClipRect(&oldClip);
    buf.SetClipRect(&r);

    const bool isBook = e.type == PbFileManager::E_BOOK;
    const bool markable = fm.isFile(index), marked = fm.isMarked(index);
    markRect = lvRect();
    // the title of the row: what the book names, else the name of its file
    lString32 title = isBook && !e.title.empty() ? e.title : u32(e.name);
    // the picture of a row that is not a book of the reader
    auto icon = [&](const lvRect & box) {
        const char * picture = PIC_FOLDER;
        switch (e.type) {
        case PbFileManager::E_RFILE:
        case PbFileManager::E_FILE:
            fmDrawPlate(buf, box, u32(e.kind), !pbBookKindOfName(e.name).empty(), xf, color, back);
            return;
        case PbFileManager::E_RECENT: picture = PIC_RECENT; break;
        case PbFileManager::E_HOME: picture = PIC_HOME; break;
        case PbFileManager::E_ADD_SERVER: picture = PIC_PLUS; break;
        case PbFileManager::E_SEARCH:
        case PbFileManager::E_SEARCH_ALL: picture = PIC_SEARCH; break;
        case PbFileManager::E_SERVER: picture = PIC_SERVER; break;
        case PbFileManager::E_STORAGE: picture = PIC_STORAGE; break;
        case PbFileManager::E_FAVORITE: picture = PIC_STAR; break;
        default: break;
        }
        picDraw(buf, box, picture, picSize(box), color, back);
    };

    if (menu->coverHeight == 0) {
        // one line a row: the title, and the kind and what was read at the right
        lString32 aside;
        if (isBook) {
            if (e.percent >= 0)
                aside << num(e.percent / 100) << "%";
            if (!e.kind.empty())
                aside << (aside.empty() ? "" : "  ") << u32(e.kind);
            if (e.size > 0)
                aside << (aside.empty() ? "" : "  ") << sizeText(e.size);
        } else if (e.type == PbFileManager::E_FOLDER && e.books > 0) {
            aside = num(e.books);
        } else if (e.type == PbFileManager::E_RFILE || e.type == PbFileManager::E_FILE) {
            aside = u32(e.kind);
            if (e.size > 0)
                aside << (aside.empty() ? "" : "  ") << sizeText(e.size);
        }
        lvRect tr = r;
        if (!aside.empty()) {
            const int aw = textWidth(xf, aside);
            const int base = r.top + (r.height() - tf->getHeight()) / 2 + tf->getBaseline();
            xf->DrawTextString(&buf, r.right - aw, base - xf->getBaseline(), aside.c_str(), aside.length(), U'?',
                               NULL, false, 0);
            tr.right -= aw + sf->getHeight();
        }
        if (markable) {
            const int size = tf->getHeight() * 3 / 4;
            const int top = r.top + (r.height() - size) / 2;
            fmDrawMark(buf, lvRect(tr.left, top, tr.left + size, top + size), marked, color, back);
            tr.left += size + pad * 2;
            // the place for the finger: at least as wide as the row is high
            markRect = lvRect(rc.left, rc.top, std::max(tr.left, rc.left + rc.height()), rc.bottom);
        }
        if (!isBook) {
            // a small picture before the name: a folder, the house, a plus
            const int size = tf->getHeight();
            lvRect box(tr.left, r.top + (r.height() - size) / 2, tr.left + size, r.top + (r.height() - size) / 2 + size);
            icon(box);
            tr.left += size + pad;
        }
        lString32 t = fitText(tf, title, tr.width());
        tf->DrawTextString(&buf, tr.left, r.top + (r.height() - tf->getHeight()) / 2, t.c_str(), t.length(), U'?',
                           NULL, false, 0);
        buf.SetClipRect(&oldClip);
        return;
    }

    // the picture at the left: the cover, the plate of the kind, or the folder
    const int boxH = menu->coverHeight < r.height() ? menu->coverHeight : r.height();
    const int boxW = menu->coverWidth;
    lvRect box(r.left, r.top + (r.height() - boxH) / 2, r.left + boxW, r.top + (r.height() - boxH) / 2 + boxH);
    if (isBook) {
        LVColorDrawBuf * thumb = NULL;
        if (menu->thumbs != NULL) {
            std::map<int, LVColorDrawBuf *>::iterator it = menu->thumbs->find(index);
            if (it != menu->thumbs->end())
                thumb = it->second;
        }
        if (thumb != NULL) {
            LVImageSourceRef img = LVCreateDrawBufImageSource(thumb, false);
            buf.Draw(img, box.left, box.top, thumb->GetWidth(), thumb->GetHeight(), false);
            // a cover stays as it is in the night mode
            if (menu->nightNow())
                buf.InvertRect(box.left, box.top, box.left + thumb->GetWidth(), box.top + thumb->GetHeight());
        } else {
            fmDrawPlate(buf, box, u32(e.kind), true, xf, color, back);
        }
    } else {
        icon(box);
    }
    if (markable) {
        markRect = lvRect(rc.left, rc.top, box.right + pad, rc.bottom);
        if (marked) {
            // on the corner of the picture
            const int size = std::min(boxW, boxH) / 2;
            fmDrawMarkOnCover(buf, lvRect(box.left, box.top, box.left + size, box.top + size));
        }
    }

    // the lines of text at the right of it
    lvRect tr = r;
    tr.left = box.right + pad * 2;
    // a line: its text, its font, gray (the series and the small line of the details)
    struct Line {
        lString32 text;
        LVFontRef font;
        bool gray;
        lString32 aside;    // at the right end of the line, whole: the text gives way to it
        Line(const lString32 & t, LVFontRef f, bool g) : text(t), font(f), gray(g) {}
    };
    std::vector<Line> lines;
    lines.push_back(Line(title, tf, false));
    if (isBook && menu->twoLines) {
        // the small covers: the authors and what was read of the book in one line
        lString32 info = e.authors;
        if (e.percent >= 0)
            info << (info.empty() ? lString32() : lString32(DOT)) << num(e.percent / 100) << "%";
        lines.push_back(Line(info, sf, true));
        // the kind and the size as in the rows of one line: a long list of authors does not push them out
        lString32 & aside = lines.back().aside;
        aside = u32(e.kind);
        if (e.size > 0)
            aside << (aside.empty() ? "" : "  ") << sizeText(e.size);
    } else if (isBook) {
        if (!e.authors.empty())
            lines.push_back(Line(e.authors, sf, false));
        if (!e.series.empty()) {
            lString32 s = e.series;
            if (e.seriesNumber > 0)
                s << " #" << num(e.seriesNumber);
            lines.push_back(Line(s, sf, true));
        }
        lString32 info;
        if (e.percent >= 0) {
            lString32 read(_("Read: $1%"));
            read.replaceParam(1, num(e.percent / 100));
            info << read;
        }
        if (!e.kind.empty()) {
            if (!info.empty())
                info << lString32(DOT);
            info << u32(e.kind);
        }
        if (e.size > 0)
            info << (info.empty() ? lString32() : lString32(DOT)) << sizeText(e.size);
        // a book found: where it lies says more than its date
        if (fm._place == PbFileManager::PLACE_SEARCH)
            info << lString32(DOT) << u32(nameOf(parentOf(e.path)));
        else if (e.mtime > 0)
            info << lString32(DOT) << dateText(e.mtime);
        lines.push_back(Line(info, xf, true));
    } else {
        lString32 info;
        if (e.type == PbFileManager::E_FOLDER || e.type == PbFileManager::E_FAVORITE) {
            if (e.books >= 0) {
                lString32 counts(_("Books: $1, folders: $2"));
                counts.replaceParam(1, num(e.books));
                counts.replaceParam(2, num(e.folders));
                info = counts;
            } else {
                info = lString32("...");
            }
            if (e.type == PbFileManager::E_FAVORITE)
                lines.push_back(Line(u32(e.path), sf, false));
        } else if (e.type == PbFileManager::E_STORAGE) {
            info = freeText(e.path.c_str());
        } else if (e.type == PbFileManager::E_RECENT) {
            lString32 counts(_("Books: $1"));
            counts.replaceParam(1, num(e.books < 0 ? 0 : e.books));
            info = counts;
        } else if (e.type == PbFileManager::E_HOME) {
            lines.push_back(Line(lString32(_("Favourite folders, storages, network folders")), sf, false));
        } else if (e.type == PbFileManager::E_SERVER) {
            lines.push_back(Line(u32(e.path), sf, false));
            info = u32(e.kind);
        } else if (e.type == PbFileManager::E_ADD_SERVER) {
            lines.push_back(Line(lString32("FTP, WebDAV, SMB"), sf, false));
        } else if (e.type == PbFileManager::E_SEARCH) {
            lines.push_back(Line(lString32(_("By the title, the author or the name of the file")), sf, false));
        } else if (e.type == PbFileManager::E_RFILE || e.type == PbFileManager::E_FILE) {
            info = u32(e.kind);
            if (e.size > 0)
                info << (info.empty() ? lString32() : lString32(DOT)) << sizeText(e.size);
            if (e.mtime > 0)
                info << (info.empty() ? lString32() : lString32(DOT)) << dateText(e.mtime);
        } else if (e.type == PbFileManager::E_RFOLDER) {
            if (e.mtime > 0)
                info = dateText(e.mtime);
        }
        if (!info.empty())
            lines.push_back(Line(info, xf, true));
    }
    const int gap = sf->getHeight() / 8;
    int total = 0;
    for (size_t i = 0; i < lines.size(); i++)
        total += lines[i].font->getHeight() + (i > 0 ? gap : 0);
    int y = r.top + (r.height() - total) / 2;
    for (size_t i = 0; i < lines.size(); i++) {
        LVFontRef f = lines[i].font;
        lUInt32 old = buf.GetTextColor();
        if (lines[i].gray)
            buf.SetTextColor(OPDSUI_LABEL_COLOR);
        int width = tr.width();
        if (!lines[i].aside.empty()) {
            const int aw = textWidth(f, lines[i].aside);
            if (aw < width * 2 / 3) {   // (a narrow screen: the text comes first)
                f->DrawTextString(&buf, tr.right - aw, y, lines[i].aside.c_str(), lines[i].aside.length(), U'?', NULL, false, 0);
                width -= aw + f->getHeight();
            }
        }
        lString32 t = fitText(f, lines[i].text, width);
        f->DrawTextString(&buf, tr.left, y, t.c_str(), t.length(), U'?', NULL, false, 0);
        buf.SetTextColor(old);
        y += f->getHeight() + gap;
    }
    buf.SetClipRect(&oldClip);
}

/// a job with its two sides; it waits here while a question about it is on the screen
struct FmJob {
    PbFileJob::Kind kind;
    FmLocalSide reader;
    PbNetSide * from, * to;     // the sides that are servers
    PbFileJob * job;
    std::vector<PbSideEntry> items;
    FmJob(PbFileJob::Kind k) : kind(k), from(NULL), to(NULL), job(NULL) {}
    ~FmJob()
    {
        delete job;
        delete from;
        delete to;
    }
};

// ------------------------------------------------------------ the manager

static std::map<int, LVColorDrawBuf *> fmThumbs;

static void clearThumbs()
{
    for (std::map<int, LVColorDrawBuf *>::iterator it = fmThumbs.begin(); it != fmThumbs.end(); ++it)
        delete it->second;
    fmThumbs.clear();
}

PbFileManager & PbFileManager::instance()
{
    static PbFileManager manager;
    return manager;
}

PbFileManager::PbFileManager()
    : _panel(0), _restored(false), _job(NULL), _wholeUpdate(false), _place(PLACE_ROOT), _notRead(0), _screen(0), _rows(0), _menuIndex(-1), _shown(false),
      _fromSettings(false), _hold(false), _wm(NULL), _server(-1), _remotePath("/"), _source(NULL),
      _sourceServer(-1), _cardServer(-1), _cardField(-1), _typing(TYPE_NONE), _ask(ASK_NONE), _askIndex(-1),
      _uploadIndex(-1)
{
}

void PbFileManager::setDefaults(CRPropRef props)
{
    props->setIntDef(PROP_FM_SIMPLE, 0);
    props->setIntDef(PROP_FM_COVERS, 1);
    props->setIntDef(PROP_FM_COVER_SIZE, 1);
    props->setIntDef(PROP_FM_SCAN, 1);
    props->setIntDef(PROP_FM_SORT, PB_FM_SORT_TITLE);
    props->setIntDef(PROP_FM_SORT_DESC, 0);
    props->setIntDef(PROP_FM_HIDE_EMPTY, 0);
    props->setIntDef(PROP_FM_HIDDEN, 0);
    props->setIntDef(PROP_FM_ALL_FILES, 0);
    props->setIntDef(PROP_FM_START, PB_FM_START_LEFT);
}

static int prop(const char * name, int def)
{
    return main_win != NULL ? main_win->getProps()->getIntDef(name, def) : def;
}

bool PbFileManager::hiddenShown()
{
    return prop(PROP_FM_HIDDEN, 0) != 0;
}

std::vector<std::string> PbFileManager::favorites()
{
    std::vector<std::string> list;
    if (main_win == NULL)
        return list;
    for (int i = 0; i < 50; i++) {
        char name[64];
        snprintf(name, sizeof(name), PROP_FM_FAVORITE "%d", i);
        lString32 value = main_win->getProps()->getStringDef(name, "");
        if (value.empty())
            break;
        list.push_back(UnicodeToUtf8(value).c_str());
    }
    return list;
}

void PbFileManager::setFavorites(const std::vector<std::string> & list)
{
    if (main_win == NULL)
        return;
    CRPropRef props = main_win->getProps();
    for (int i = 0; i < 51; i++) {
        char name[64];
        snprintf(name, sizeof(name), PROP_FM_FAVORITE "%d", i);
        if (i < (int)list.size())
            props->setString(name, u32(list[i]));
        else if (props->hasProperty(name))
            props->setString(name, lString32());
    }
    main_win->saveSettings(lString32());
}

/// what is kept of the manager in its file
struct FmState {
    bool open;          // the program was left in the manager
    int panel;          // the panel shown
    int place;          // of the panel shown
    std::string folder;
    int otherPlace;     // of the other one
    std::string otherFolder;
    FmState() : open(false), panel(0), place(0), otherPlace(0) {}
};

/// the state of the manager for a start from the item of the Applications screen: whether the
/// program was left in it, and where
void PbFileManager::writeState()
{
    restorePanels();
    // written when it has changed: a turn of the screens of a list writes nothing
    // a network folder is not opened again at a start: the first screen is (Wi-Fi is not turned on
    // by a start of the program)
    char head[48];
    // (what was found is not looked for again either: the folder of the search, or the first screen)
    const Place saved = _place == PLACE_REMOTE ? PLACE_ROOT : _place != PLACE_SEARCH ? _place
                                                              : _folder.empty() ? PLACE_ROOT : PLACE_FOLDER;
    const Place savedOther = _other.place == PLACE_REMOTE ? PLACE_ROOT : _other.place != PLACE_SEARCH ? _other.place
                                                              : _other.folder.empty() ? PLACE_ROOT : PLACE_FOLDER;
    snprintf(head, sizeof(head), "open=%d\nplace=%d\nfolder=", _shown ? 1 : 0, (int)saved);
    char other[48];
    snprintf(other, sizeof(other), "panel=%d\nplace2=%d\nfolder2=", _panel, (int)savedOther);
    const std::string text = std::string(head) + (_place == PLACE_REMOTE ? std::string() : _folder) + "\n" + other +
                             (_other.place == PLACE_REMOTE ? std::string() : _other.folder) + "\n";
    if (text == _stateWritten)
        return;
    mkdir(STATEPATH, 0777);
    mkdir(STATEPATH "/cr3", 0777);
    const std::string temp = std::string(PB_FM_STATE_FILE) + ".new";
    FILE * f = fopen(temp.c_str(), "wb");
    if (f == NULL)
        return;
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    if (pbCommitFile(f, ok, temp, PB_FM_STATE_FILE, false))
        _stateWritten = text;
}

static bool readState(FmState & state)
{
    state = FmState();
    FILE * f = fopen(PB_FM_STATE_FILE, "rb");
    if (f == NULL)
        return false;
    char line[2048];
    while (fgets(line, sizeof(line), f) != NULL) {
        std::string s(line);
        while (!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == '\r'))
            s.resize(s.size() - 1);
        const size_t eq = s.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = s.substr(0, eq), value = s.substr(eq + 1);
        if (key == "open")
            state.open = value == "1";
        else if (key == "place")
            state.place = atoi(value.c_str());
        else if (key == "folder")
            state.folder = value;
        else if (key == "panel")
            state.panel = value == "1" ? 1 : 0;
        else if (key == "place2")
            state.otherPlace = atoi(value.c_str());
        else if (key == "folder2")
            state.otherFolder = value;
    }
    fclose(f);
    // a place the manager does not know (a file of another version, a damaged one): the first screen
    if (state.place < 0 || state.place > 3) {
        state.place = 0;
        state.folder.clear();
    }
    if (state.otherPlace < 0 || state.otherPlace > 3) {
        state.otherPlace = 0;
        state.otherFolder.clear();
    }
    return true;
}

// ------------------------------------------------------------ two panels

/// the other panel of the last run, taken once
void PbFileManager::restorePanels()
{
    if (_restored)
        return;
    _restored = true;
    FmState state;
    if (!readState(state))
        return;
    _panel = state.panel;
    _other.place = state.otherPlace == PLACE_FAVORITES ? PLACE_ROOT : (Place)state.otherPlace;
    _other.folder = state.otherFolder;
}

void PbFileManager::swapPanels()
{
    std::swap(_place, _other.place);
    _folder.swap(_other.folder);
    _query.swap(_other.query);
    _foundFor.swap(_other.foundFor);
    _entries.swap(_other.entries);
    _marks.swap(_other.marks);
    std::swap(_screen, _other.screen);
    std::swap(_server, _other.server);
    _remotePath.swap(_other.remotePath);
    std::swap(_source, _other.source);
    std::swap(_sourceServer, _other.sourceServer);
    _emptyText.swap(_other.emptyText);
    _panel = 1 - _panel;
}

void PbFileManager::switchPanel()
{
    restorePanels();
    dropJob();
    swapPanels();
    CRLog::info("file manager: panel %d", _panel + 1);
    reread(true);
}

void PbFileManager::reread(bool whole)
{
    // the folder may be gone meanwhile: the nearest one above it that is there
    if (_place == PLACE_FOLDER)
        while (!isFolder(_folder) && _folder.size() > strlen("/mnt/ext1"))
            _folder = parentOf(_folder);
    _wholeUpdate = whole;
    if (_place == PLACE_FOLDER && !isFolder(_folder))
        goPlace(_wm, PLACE_ROOT, std::string());
    else
        goPlace(_wm, _place, _place == PLACE_REMOTE ? _remotePath : _folder, _screen);
}

bool PbFileManager::isFile(int index) const
{
    if (index < 0 || index >= (int)_entries.size())
        return false;
    switch (_entries[index].type) {
    case E_BOOK:
    case E_FOLDER:
    case E_FILE:
        return _place == PLACE_FOLDER;
    case E_RFILE:
    case E_RFOLDER:
        return true;
    default:
        return false;
    }
}

bool PbFileManager::isMarked(int index) const
{
    return isFile(index) && _marks.count(_entries[index].path) != 0;
}

void PbFileManager::toggleMark(int index)
{
    if (!isFile(index) || fmMenu == NULL)
        return;
    const std::string & path = _entries[index].path;
    const bool was = !_marks.empty();
    if (_marks.erase(path) == 0)
        _marks.insert(path);
    if (was != !_marks.empty()) {
        // the buttons come or go, the rows are laid out again: at the screen of this row
        _focus = path;
        fmMenu->choose(PB_FM_CMD_SHOW, 0);
        return;
    }
    for (size_t i = 0; i < fmMenu->rows.size(); i++)
        if (fmMenu->rows[i]->index == index)
            fmMenu->redrawMark(fmMenu->rows[i], (int)_marks.size());
}

std::string PbFileManager::rootOf(const std::string & folder)
{
    if (folder.compare(0, strlen(PB_FM_SD), PB_FM_SD) == 0)
        return PB_FM_SD;
    return PB_FM_INTERNAL;
}

lString32 PbFileManager::caption()
{
    return twoPanels() ? fmPanelNumber(_panel) + ": " + placeName() : placeName();
}

lString32 PbFileManager::placeName()
{
    switch (_place) {
    case PLACE_RECENT:
        return tr("Recent books");
    case PLACE_FAVORITES:
        return tr("Favourite folders");
    case PLACE_SEARCH: {
        lString32 text = tr("Search: $1");
        text.replaceParam(1, u32(_query));
        return text;
    }
    case PLACE_FOLDER:
        if (_folder == PB_FM_INTERNAL)
            return tr("Internal storage");
        if (_folder == PB_FM_SD)
            return tr("SD card");
        return u32(nameOf(_folder));
    case PLACE_REMOTE: {
        if (_remotePath != "/" && !_remotePath.empty())
            return u32(nameOf(_remotePath));
        std::vector<PbNetServer> servers = fmServers();
        if (_server >= 0 && _server < (int)servers.size())
            return u32(fmServerName(servers[_server]));
        return tr("Network folder");
    }
    default:
        return tr("Files");
    }
}

void PbFileManager::open(CRGUIWindowManager * wm)
{
    _fromSettings = false;
    restorePanels();
    // a book found was opened, and another one is wanted: what was found, as it was left
    if (_place == PLACE_SEARCH && !_query.empty()) {
        goPlace(wm, PLACE_SEARCH, _folder, _screen);
        return;
    }
    FmState state;
    if (readState(state) && (state.place != PLACE_FOLDER || isFolder(state.folder)) && state.place != PLACE_FAVORITES) {
        goPlace(wm, (Place)state.place, state.folder);
        return;
    }
    // the first time: the folder of the book that is open
    std::string book = main_win != NULL ? std::string(UnicodeToUtf8(pbCurrentBookFile()).c_str()) : std::string();
    book = fileOf(book);
    if (!book.empty() && book.compare(0, 5, "/mnt/") == 0 && isFolder(parentOf(book)))
        goPlace(wm, PLACE_FOLDER, parentOf(book));
    else
        goPlace(wm, PLACE_ROOT, std::string());
}

bool PbFileManager::openAtStart(CRGUIWindowManager * wm)
{
    _fromSettings = false;
    const int start = prop(PROP_FM_START, PB_FM_START_LEFT);
    restorePanels();
    FmState state;
    const bool known = readState(state);
    CRLog::info("file manager: a start without a book, start setting %d, the manager was %s", start,
                known && state.open ? "on the screen" : "not on the screen");
    switch (start) {
    case PB_FM_START_ROOT:
        goPlace(wm, PLACE_ROOT, std::string());
        return true;
    case PB_FM_START_RECENT:
        goPlace(wm, PLACE_RECENT, std::string());
        return true;
    case PB_FM_START_BOOK_FOLDER: {
        std::string book = fileOf(UnicodeToUtf8(pbCurrentBookFile()).c_str());
        if (book.compare(0, 5, "/mnt/") == 0 && isFolder(parentOf(book)))
            goPlace(wm, PLACE_FOLDER, parentOf(book));
        else
            goPlace(wm, PLACE_ROOT, std::string());
        return true;
    }
    case PB_FM_START_LEFT:
        if (known && state.open && state.place != PLACE_FAVORITES) {
            if (state.place == PLACE_FOLDER && !isFolder(state.folder))
                goPlace(wm, PLACE_ROOT, std::string());
            else
                goPlace(wm, (Place)state.place, state.folder);
            return true;
        }
        return false;
    default:
        return false;
    }
}

bool PbFileManager::isShown(CRGUIWindowManager * wm)
{
    return fmMenu != NULL && wm != NULL && wm->getTopVisibleWindow() == fmMenu;
}

void PbFileManager::closeForBook(CRGUIWindowManager * wm)
{
    if (fmMenu != NULL && wm != NULL) {
        CRLog::info("file manager: another start gave a book, the manager is closed");
        wm->closeWindow(fmMenu);
    }
    if (_shown) {
        _shown = false;
        writeState();
    }
    pbBookMetaSave();
}

void PbFileManager::bookShown()
{
    restorePanels();
    FmState state;
    if (readState(state) && state.open) {
        _place = (Place)state.place;
        _folder = state.folder;
        _shown = false;
        writeState();
    }
}

void PbFileManager::goPlace(CRGUIWindowManager * wm, Place place, const std::string & folder, int screen)
{
    const long long t = nowMs();
    _wm = wm;
    // What was found stays: the panel comes back, a book found was read or deleted. The whole storage is not looked
    // through again for that (words typed anew clear _foundFor).
    const bool kept = place == PLACE_SEARCH && _place == PLACE_SEARCH && folder == _folder && !_foundFor.empty()
                      && _foundFor == _query && !_entries.empty();
    // the marks are those of one folder, and so is a job that waits for its answer
    if (place != _place || folder != (_place == PLACE_REMOTE ? _remotePath : _folder)) {
        _marks.clear();
        dropJob();
    }
    _place = place;
    _folder = folder;
    _screen = screen;
    if (!kept)
        _entries.clear();
    _emptyText.clear();
    clearThumbs();
    switch (place) {
    case PLACE_ROOT:
        readRoot();
        break;
    case PLACE_RECENT:
        readRecent();
        break;
    case PLACE_FAVORITES:
        readFavorites();
        break;
    case PLACE_SEARCH:
        if (kept)
            refreshFound();
        else
            readSearch();
        break;
    case PLACE_FOLDER:
        readFolder();
        break;
    case PLACE_REMOTE:
        _remotePath = folder.empty() ? std::string("/") : folder;
        readRemote();
        break;
    }
    // the way to the first screen from any depth (the owner); not in the favourites of the
    // settings, which are a list to take folders out of
    if (place != PLACE_ROOT && !kept && !(place == PLACE_FAVORITES && _fromSettings))
        insertHome();
    if (!_marks.empty()) {
        // of the rows that are there still
        std::set<std::string> there;
        for (int i = 0; i < (int)_entries.size(); i++)
            if (isMarked(i))
                there.insert(_entries[i].path);
        _marks.swap(there);
    }
    CRLog::info("file manager: place %d %s read, %d rows, %lld ms", (int)place, folder.c_str(), (int)_entries.size(),
                nowMs() - t);
    showList(wm, _wholeUpdate);
    _wholeUpdate = false;
    pbLogStep("file manager: a place shown");
    // the error of a server: in the list, and said once
    if (!_emptyText.empty())
        notify(ICON_WARNING, u32(_emptyText), 5000);
    if (place == PLACE_SEARCH && !kept && _notRead > 0) {
        lString32 text = tr("Books known by the names of their files only: $1. The next search will know more of them.");
        text.replaceParam(1, num(_notRead));
        notify(ICON_INFORMATION, text, 5000);
    }
}

void PbFileManager::insertHome()
{
    Entry home;
    home.type = E_HOME;
    home.name = UnicodeToUtf8(tr("First screen")).c_str();
    home.metaRead = true;
    _entries.insert(_entries.begin(), home);
}

void PbFileManager::readRoot()
{
    Entry recent;
    recent.type = E_RECENT;
    recent.name = UnicodeToUtf8(tr("Recent books")).c_str();
    recent.books = 0;
    if (main_win != NULL) {
        LVPtrVector<CRFileHistRecord> & files = main_win->getDocView()->getHistory()->getRecords();
        CRFileHist * history = main_win->getDocView()->getHistory();
        LVArray<int> list;
        pbRecentRecords(history, list, true);
        for (int k = 0, i; k < list.length(); k++)
            if (i = list[k], LVFileExists(u32(fileOf(UnicodeToUtf8(files[i]->getFilePathName()).c_str()))))
                recent.books++;
    }
    _entries.push_back(recent);
    Entry internal;
    internal.type = E_STORAGE;
    internal.path = PB_FM_INTERNAL;
    internal.name = UnicodeToUtf8(tr("Internal storage")).c_str();
    _entries.push_back(internal);
    if (mounted(PB_FM_SD)) {
        Entry sd;
        sd.type = E_STORAGE;
        sd.path = PB_FM_SD;
        sd.name = UnicodeToUtf8(tr("SD card")).c_str();
        _entries.push_back(sd);
    }
    Entry find;
    find.type = E_SEARCH;
    find.name = UnicodeToUtf8(tr("Find a book")).c_str();
    find.metaRead = true;
    _entries.push_back(find);
    std::vector<std::string> favs = favorites();
    for (size_t i = 0; i < favs.size(); i++) {
        Entry fav;
        fav.type = E_FAVORITE;
        fav.path = favs[i];
        fav.name = nameOf(favs[i]);
        _entries.push_back(fav);
    }
    // the network folders, and the row that adds one
    std::vector<PbNetServer> servers = fmServers();
    for (size_t i = 0; i < servers.size(); i++) {
        Entry s;
        s.type = E_SERVER;
        s.server = (int)i;
        s.name = fmServerName(servers[i]);
        s.path = fmServerAddress(servers[i]);
        s.kind = pbNetKindName(servers[i].kind);
        s.metaRead = true;
        _entries.push_back(s);
    }
    Entry add;
    add.type = E_ADD_SERVER;
    add.name = UnicodeToUtf8(tr("Add a network folder")).c_str();
    add.metaRead = true;
    _entries.push_back(add);
}

// ------------------------------------------------------------ the network folders

void PbFileManager::dropSource()
{
    // a job that waits for its answer works with the connections of the panels
    dropJob();
    delete _source;
    _source = NULL;
    _sourceServer = -1;
}

/// the list of the servers or a card has changed: neither panel keeps its connection
void PbFileManager::dropSources()
{
    dropSource();
    swapPanels();
    dropSource();
    swapPanels();
}

bool PbFileManager::ensureSource(int server)
{
    std::vector<PbNetServer> servers = fmServers();
    if (server < 0 || server >= (int)servers.size()) {
        _emptyText = UnicodeToUtf8(tr("The network folder is not in the list.")).c_str();
        return false;
    }
    if (!pbNetKindAvailable(servers[server].kind)) {
        lString32 text(_("The firmware of this reader cannot connect to $1."));
        text.replaceParam(1, u32(pbNetKindName(servers[server].kind)));
        _emptyText = UnicodeToUtf8(text).c_str();
        return false;
    }
    if (!fmNetworkUp()) {
        _emptyText = _("No network connection. Turn on Wi-Fi and try again.");
        return false;
    }
    if (_source == NULL || _sourceServer != server) {
        dropSource();
        _source = PbNetSource::create(servers[server]);
        _sourceServer = server;
    }
    if (_source == NULL) {
        _emptyText = UnicodeToUtf8(tr("The network folder is not in the list.")).c_str();
        return false;
    }
    _source->error.clear();
    return true;
}

std::string PbFileManager::downloadDir()
{
    std::string dir = PB_FM_DEFAULT_DOWNLOAD_DIR;
    if (main_win != NULL)
        dir = UnicodeToUtf8(main_win->getProps()->getStringDef(PROP_FM_DOWNLOAD_DIR, PB_FM_DEFAULT_DOWNLOAD_DIR)).c_str();
    while (dir.size() > 1 && dir[dir.size() - 1] == '/')
        dir.resize(dir.size() - 1);
    return dir.empty() ? std::string(PB_FM_DEFAULT_DOWNLOAD_DIR) : dir;
}

void PbFileManager::readRemote()
{
    if (!ensureSource(_server))
        return;
    pbBusyShow();
    const long long t = nowMs();
    std::vector<PbNetEntry> list;
    const bool ok = _source->list(_remotePath, list);
    CRLog::info("file manager: %s %s %s: %d entries, %lld ms%s%s", pbNetKindName(_source->server.kind),
                _remotePath.c_str(), ok ? "listed" : "not listed", (int)list.size(), nowMs() - t,
                ok ? "" : ": ", ok ? "" : _source->error.c_str());
    if (!ok) {
        _emptyText = _source->error;
        return;
    }
    // the folder a book of the reader is sent to
    if ((int)_serverFolders.size() <= _server)
        _serverFolders.resize(_server + 1);
    _serverFolders[_server] = _remotePath;
    const bool hidden = hiddenShown();
    for (size_t i = 0; i < list.size() && (int)_entries.size() < PB_FM_MAX_ENTRIES; i++) {
        const PbNetEntry & n = list[i];
        if (!hidden && !n.name.empty() && n.name[0] == '.')
            continue;
        Entry e;
        e.type = n.dir ? E_RFOLDER : E_RFILE;
        e.name = n.name;
        e.path = n.path;
        e.size = n.size;
        e.mtime = n.mtime;
        e.kind = n.dir ? std::string() : fmFileKind(n.name);
        e.metaRead = true;
        _entries.push_back(e);
    }
    // the folders first, by their names; the files by their names, dates or sizes
    const int sort = prop(PROP_FM_SORT, PB_FM_SORT_TITLE);
    const bool desc = prop(PROP_FM_SORT_DESC, 0) != 0;
    std::vector<lString32> names(_entries.size());
    std::vector<int> order(_entries.size());
    for (size_t i = 0; i < _entries.size(); i++) {
        names[i] = lowerText(u32(_entries[i].name));
        order[i] = (int)i;
    }
    std::stable_sort(order.begin(), order.end(), [&](int x, int y) -> bool {
        const Entry & a = _entries[x];
        const Entry & b = _entries[y];
        if ((a.type == E_RFOLDER) != (b.type == E_RFOLDER))
            return a.type == E_RFOLDER;
        int c = 0;
        if (a.type == E_RFILE && sort == PB_FM_SORT_DATE)
            c = a.mtime < b.mtime ? -1 : (a.mtime > b.mtime ? 1 : 0);
        else if (a.type == E_RFILE && sort == PB_FM_SORT_SIZE)
            c = a.size < b.size ? -1 : (a.size > b.size ? 1 : 0);
        if (c == 0)
            c = names[x].compare(names[y]);
        return a.type == E_RFILE && desc ? c > 0 : c < 0;
    });
    takeOrder(order);
}

void PbFileManager::downloadEntry(int index, bool replace)
{
    if (index < 0 || index >= (int)_entries.size() || _entries[index].type != E_RFILE) {
        showList(_wm);
        return;
    }
    const Entry e = _entries[index];
    const std::string dir = downloadDir();
    LVCreateDirectory(u32(dir));
    // a server may name a file as the memory of the reader cannot: "Book: part 1?.epub"
    const std::string localName = pbSafeFileName(e.name);
    const std::string target = dir + "/" + localName;
    struct stat st;
    if (!replace && stat(target.c_str(), &st) == 0) {
        _askName = localName;
        askLater(ASK_REPLACE, index);
        return;
    }
    // the room the file takes, and the room the firmware needs for its databases
    const long long free = fmFreeSpace(dir);
    if (free >= 0 && e.size > 0 && free < e.size + PB_FM_RESERVE) {
        lString32 text(_("Not enough room on the reader: the file is $1, free $2."));
        text.replaceParam(1, sizeText(e.size));
        text.replaceParam(2, sizeText(free));
        notify(ICON_WARNING, text, 5000);
        return;
    }
    if (!ensureSource(_server)) {
        notify(ICON_WARNING, u32(_emptyText), 5000);
        _emptyText.clear();
        return;
    }
    FmProgress progress;
    progress.percent = 0;
    progress.text = e.name;
    fmStopped = false;
    OpenProgressbar(ICON_INFORMATION, _("Downloading"), progress.text.c_str(), 0, fmProgressAnswered);
    const std::string part = target + PB_OP_PART;
    const long long t = nowMs();
    bool ok = _source->download(e.path, part, fmProgress, &progress);
    CloseProgressbar();
    if (ok && rename(part.c_str(), target.c_str()) != 0) {
        ok = false;
        _source->error = _("The file cannot be written on the reader.");
    }
    CRLog::info("file manager: %s %s downloaded to %s: %s, %lld bytes, %lld ms%s%s", pbNetKindName(_source->server.kind),
                e.path.c_str(), target.c_str(), ok ? "done" : "failed", e.size, nowMs() - t, ok ? "" : ": ",
                ok ? "" : _source->error.c_str());
    showList(_wm);
    if (!ok) {
        unlink(part.c_str());
        lString32 text(_("Download failed."));
        text << "\n" << u32(_source->error);
        notify(ICON_WARNING, text, 6000);
        return;
    }
    pbRequestLibraryScan();
    _downloaded = target;
    if (!pbBookKindOfName(e.name).empty()) {
        _askName = target;
        askLater(ASK_OPEN, index);
        return;
    }
    lString32 text(_("The file is downloaded to $1."));
    text.replaceParam(1, u32(dir));
    notify(ICON_INFORMATION, text, 4000);
}

void PbFileManager::uploadBook(int index, int server)
{
    if (index < 0 || index >= (int)_entries.size() || _entries[index].type != E_BOOK) {
        showList(_wm);
        return;
    }
    const std::string file = fileOf(_entries[index].path);
    const std::vector<PbNetServer> servers = fmServers();
    if (!ensureSource(server)) {
        notify(ICON_WARNING, u32(_emptyText), 5000);
        _emptyText.clear();
        return;
    }
    const std::string folder = server < (int)_serverFolders.size() && !_serverFolders[server].empty()
                                   ? _serverFolders[server] : std::string("/");
    FmProgress progress;
    progress.percent = 0;
    progress.text = nameOf(file);
    fmStopped = false;
    OpenProgressbar(ICON_INFORMATION, _("Sending"), progress.text.c_str(), 0, fmProgressAnswered);
    const long long t = nowMs();
    const bool ok = _source->upload(file, folder, nameOf(file), true, fmProgress, &progress);
    CloseProgressbar();
    CRLog::info("file manager: %s sent to %s %s: %s, %lld ms%s%s", file.c_str(), pbNetKindName(_source->server.kind),
                folder.c_str(), ok ? "done" : "failed", nowMs() - t, ok ? "" : ": ", ok ? "" : _source->error.c_str());
    showList(_wm);
    if (!ok) {
        lString32 text(_("The book is not sent."));
        text << "\n" << u32(_source->error);
        notify(ICON_WARNING, text, 6000);
        return;
    }
    lString32 text(_("The book is sent to \"$1\", to the folder $2."));
    text.replaceParam(1, u32(server < (int)servers.size() ? fmServerName(servers[server]) : std::string()));
    text.replaceParam(2, u32(folder));
    notify(ICON_INFORMATION, text, 4000);
}

void PbFileManager::notify(int icon, const lString32 & text, int ms)
{
    // the rows are not drawn again under the message, as under the information of a book
    _hold = true;
    pbMessageLater(icon, "CoolReader", UnicodeToUtf8(text).c_str(), ms);
    SetWeakTimer("CR3FmResume", fmResumeTimer, ms + 500);
}

void PbFileManager::askLater(Ask ask, int index)
{
    // (the end of a message shown before would let the rows be drawn over the question)
    ClearTimer(fmResumeTimer);
    _ask = ask;
    _askIndex = index;
    // asked after the list is drawn: a question of the firmware is closed when the screen is drawn
    _hold = true;
    SetWeakTimer("CR3FmAsk", fmAskTimer, 300);
}

void PbFileManager::askNow()
{
    lString32 text;
    switch (_ask) {
    case ASK_JOB_DELETE:
        if (_job == NULL) {
            _hold = false;
            return;
        }
        text = jobDeleteQuestion();
        break;
    case ASK_JOB_REPLACE: {
        if (_job == NULL) {
            _hold = false;
            return;
        }
        text = tr("Already in the folder of the other panel: $1 of $2. Replace them?");
        text.replaceParam(1, num(_job->job->conflicts()));
        text.replaceParam(2, num(_job->job->files()));
        lString32 two = text;
        two << "\n" << tr("\"Leave out\" leaves them as they are and goes on with the others.");
        pbQuestion3(ICON_QUESTION, "CoolReader", UnicodeToUtf8(text).c_str(), _("Replace"), _("Leave out"), _("Cancel"),
                    UnicodeToUtf8(two).c_str(), fmAnswered);
        return;
    }
    case ASK_REPLACE:
        text = tr("The file \"$1\" is already on the reader. Download it again in its place?");
        break;
    case ASK_OPEN:
        text = tr("The book is downloaded: $1. Open it?");
        break;
    case ASK_SERVER_DELETE:
        text = tr("Take the network folder \"$1\" out of the list? Nothing on the server is deleted.");
        break;
    default:
        _hold = false;
        return;
    }
    text.replaceParam(1, u32(_askName));
    pbQuestion(ICON_QUESTION, "CoolReader", UnicodeToUtf8(text).c_str(), _("Yes"), _("No"), fmAnswered);
}

void PbFileManager::answered(int button)
{
    _hold = false;
    const Ask ask = _ask;
    _ask = ASK_NONE;
    CRLog::info("file manager: the question %d answered %s", (int)ask, button == 1 ? "yes" : "no");
    if (_wm == NULL)
        return;
    if ((ask == ASK_JOB_REPLACE || ask == ASK_JOB_DELETE) && _job == NULL)
        button = 0;
    if (ask == ASK_JOB_REPLACE && button == 2) {
        runJob(false);
        return;
    }
    if (button != 1) {
        dropJob();
        SetWeakTimer("CR3FmScan", fmScanTimer, 300);
        return;
    }
    switch (ask) {
    case ASK_JOB_DELETE:
    case ASK_JOB_REPLACE:
        runJob(true);
        return;
    case ASK_REPLACE:
        downloadEntry(_askIndex, true);
        return;
    case ASK_OPEN:
        // the list is closed first, as a tap on a book closes it: the book opened under it was not
        // seen (the owner: "after the download nothing happened")
        if (fmMenu != NULL)
            _wm->closeWindow(fmMenu);
        openBook(_wm, _downloaded);
        return;
    case ASK_SERVER_DELETE: {
        std::vector<PbNetServer> servers = fmServers();
        if (_askIndex >= 0 && _askIndex < (int)servers.size()) {
            CRLog::info("file manager: the network folder %d is taken out of the list", _askIndex);
            servers.erase(servers.begin() + _askIndex);
            fmServersSave(servers);
            if (_askIndex < (int)_serverFolders.size())
                _serverFolders.erase(_serverFolders.begin() + _askIndex);
        }
        dropSources();
        _server = -1;
        // the other panel: its server may be the one that is gone, or have another number now
        if (_other.server == _askIndex) {
            _other.server = -1;
            if (_other.place == PLACE_REMOTE) {
                _other.place = PLACE_ROOT;
                _other.folder.clear();
                _other.marks.clear();
            }
        } else if (_other.server > _askIndex) {
            _other.server--;
        }
        goPlace(_wm, PLACE_ROOT, std::string());
        return;
    }
    default:
        return;
    }
}

void PbFileManager::showKindMenu()
{
    static imenu kinds[PB_NET_KINDS + 2];
    static std::string labels[PB_NET_KINDS];
    memset(kinds, 0, sizeof(kinds));
    int n = 0;
    for (int k = 0; k < PB_NET_KINDS; k++) {
        const bool available = pbNetKindAvailable(k);
        labels[k] = pbNetKindName(k);
        if (!available)
            labels[k] += std::string(" - ") + _("not in this firmware");
        kinds[n].type = available ? ITEM_ACTIVE : ITEM_INACTIVE;
        kinds[n].index = 1 + k;
        kinds[n].text = (char *)labels[k].c_str();
        n++;
    }
    kinds[n].type = 0;
    _hold = true;
    pbPopup(_wm, kinds, 1, tr("Add a network folder"), fmKindChosen);
}

void PbFileManager::kindChosen(int index)
{
    _hold = false;
    if (index < 1 || index > PB_NET_KINDS || fmMenu == NULL) {
        SetWeakTimer("CR3FmScan", fmScanTimer, 300);
        if (fmMenu == NULL && _wm != NULL)
            _wm->resetTillUp();
        return;
    }
    CRGUIWindowManager * wm = fmMenu->getWindowManager();
    fmMenu->choose(PB_FM_CMD_SERVER_ADD, index - 1);
    wm->processPostedEvents();
    wm->resetTillUp();
}

namespace {
// the fields of the card of a server
enum CardField {
    CF_NAME, CF_URL, CF_USER, CF_PASSWORD, CF_FOLDER, CF_SHARE, CF_DOMAIN, CF_ANONYMOUS
};
}

void PbFileManager::showCard(CRGUIWindowManager * wm)
{
    _wm = wm;
    std::vector<PbNetServer> servers = fmServers();
    if (_cardServer < 0 || _cardServer >= (int)servers.size()) {
        goPlace(wm, PLACE_ROOT, std::string());
        return;
    }
    const PbNetServer & s = servers[_cardServer];
    if (fmMenu != NULL)
        wm->closeWindow(fmMenu);
    if (FmCard::fmCard != NULL)
        wm->closeWindow(FmCard::fmCard);
    lvRect rc = wm->getScreen()->getRect();
    FmCard * card = new FmCard(wm, u32(fmServerName(s)), rc);
    card->setupRows(true);
    card->setCloseCommand(PB_FM_CMD_ROOT);
    const lString32 empty = tr("(not set)");
    // a row of a field: its name, and its value under it (a secret in stars)
    auto row = [&](int field, const char * label, const std::string & value, const lString32 & none) {
        card->add(PB_FM_CMD_CARD_FIELD_FIRST + field, tr(label), value.empty() ? none : u32(value));
    };
    // the switch of the anonymous connection; the login and the password only without it
    auto login = [&]() {
        card->add(PB_FM_CMD_CARD_FIELD_FIRST + CF_ANONYMOUS, tr("Anonymous connection"),
                  s.anonymous ? tr("On: without a login and a password") : tr("Off: with the login and the password below"));
        if (s.anonymous)
            return;
        row(CF_USER, "Login", s.user, empty);
        row(CF_PASSWORD, "Password", fmStars(s.password), empty);
    };
    row(CF_NAME, "Name", s.name, u32(fmServerName(s)));
    switch (s.kind) {
    case PB_NET_FTP:
        row(CF_URL, "Address", s.url, tr("For example: ftp://192.168.1.10:21"));
        login();
        row(CF_FOLDER, "Folder on the server", s.folder, lString32("/"));
        card->add(PB_FM_CMD_CARD_ACTIVE, tr("Connection mode"),
                  s.active ? tr("Active (PORT)") : tr("Passive (usual)"));
        break;
    case PB_NET_WEBDAV:
        row(CF_URL, "Address", s.url, tr("For example: 192.168.1.10:8080 or https://cloud.example.com/remote.php/dav/files/name"));
        login();
        row(CF_FOLDER, "Folder on the server", s.folder, lString32("/"));
        break;
    case PB_NET_SMB:
        row(CF_URL, "Computer", s.url, tr("Its address or name, for example: 192.168.1.10"));
        row(CF_SHARE, "Shared folder", s.share, empty);
        login();
        if (!s.anonymous)
            row(CF_DOMAIN, "Domain or workgroup", s.domain, empty);
        row(CF_FOLDER, "Folder in the shared folder", s.folder, lString32("/"));
        break;
    }
    card->add(PB_FM_CMD_CARD_CHECK, tr("Check the connection"));
    card->add(PB_FM_CMD_CARD_OPEN, tr("Open"));
    card->add(PB_FM_CMD_SERVER_DELETE, tr("Take out of the list"));
    activate(wm, card);
    _shown = true;
}

void PbFileManager::cardField(int field)
{
    std::vector<PbNetServer> servers = fmServers();
    if (_cardServer < 0 || _cardServer >= (int)servers.size()) {
        goPlace(_wm, PLACE_ROOT, std::string());
        return;
    }
    const PbNetServer & s = servers[_cardServer];
    _cardField = field;
    switch (field) {
    case CF_NAME:
        typeText(TYPE_FIELD, _("Name"), s.name);
        return;
    case CF_URL:
        typeText(TYPE_FIELD, s.kind == PB_NET_SMB ? _("Computer") : _("Address"), s.url);
        return;
    case CF_USER:
        typeText(TYPE_FIELD, _("Login"), s.user);
        return;
    case CF_PASSWORD:
        typeText(TYPE_FIELD, _("Password"), s.password);
        return;
    case CF_FOLDER:
        typeText(TYPE_FIELD, _("Folder on the server"), s.folder);
        return;
    case CF_SHARE:
        typeText(TYPE_FIELD, _("Shared folder"), s.share);
        return;
    case CF_DOMAIN:
        typeText(TYPE_FIELD, _("Domain or workgroup"), s.domain);
        return;
    case CF_ANONYMOUS: {
        // switched in place, as the switches of the settings are
        servers[_cardServer].anonymous = !s.anonymous;
        fmServersSave(servers);
        dropSource();
        CRLog::info("file manager: the server %d is %s", _cardServer,
                    servers[_cardServer].anonymous ? "anonymous" : "with a login");
        showCard(_wm);
        return;
    }
    default:
        showCard(_wm);
        return;
    }
}

void PbFileManager::typeText(Typing typing, const char * title, const std::string & value)
{
    _typing = typing;
    fmKeyTitle = title;
    strncpy(fmKeyBuffer, value.c_str(), sizeof(fmKeyBuffer) - 1);
    fmKeyBuffer[sizeof(fmKeyBuffer) - 1] = 0;
    pbOpenKeyboard(fmKeyTitle.c_str(), fmKeyBuffer, sizeof(fmKeyBuffer) - 1, fmKeyboardTyped);
}

/// the text of the keyboard: trimmed; spaces only mean an empty field (a keyboard left without a
/// text cannot be told from an empty one, and leaving it changes nothing)
static std::string fmTyped(bool & clear)
{
    std::string s = fmKeyBuffer;
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a]))
        a++;
    while (b > a && isspace((unsigned char)s[b - 1]))
        b--;
    clear = !s.empty() && a == b;
    return s.substr(a, b - a);
}

void PbFileManager::keyboardDone(bool typed)
{
    const Typing typing = _typing;
    _typing = TYPE_NONE;
    if (_wm == NULL)
        return;
    bool clear = false;
    const std::string value = typed ? fmTyped(clear) : std::string();
    const bool given = typed && (!value.empty() || clear);
    switch (typing) {
    case TYPE_FIELD: {
        std::vector<PbNetServer> servers = fmServers();
        if (given && _cardServer >= 0 && _cardServer < (int)servers.size()) {
            PbNetServer & s = servers[_cardServer];
            switch (_cardField) {
            case CF_NAME: s.name = value; break;
            case CF_URL: s.url = value; break;
            case CF_USER: s.user = value; break;
            case CF_PASSWORD: s.password = value; break;
            case CF_FOLDER: s.folder = value; break;
            case CF_SHARE: s.share = value; break;
            case CF_DOMAIN: s.domain = value; break;
            default: break;
            }
            fmServersSave(servers);
            dropSources();
            CRLog::info("file manager: the field %d of the server %d is %s", _cardField, _cardServer,
                        value.empty() ? "cleared" : "typed");
        }
        showCard(_wm);
        return;
    }
    case TYPE_NEW_FOLDER: {
        if (!given || value.empty()) {
            showList(_wm);
            return;
        }
        newFolder(value);
        return;
    }
    case TYPE_RENAME:
        if (!given || value.empty())
            showList(_wm);
        else
            renameTo(value);
        return;
    case TYPE_SEARCH:
        if (!given || value.empty()) {
            showList(_wm);
            return;
        }
        _query = _findWords = value;
        _foundFor.clear();
        goPlace(_wm, PLACE_SEARCH, _findIn);
        return;
    case TYPE_DOWNLOAD_DIR:
        if (given && main_win != NULL) {
            main_win->getProps()->setString(PROP_FM_DOWNLOAD_DIR, value.empty() ? lString32(PB_FM_DEFAULT_DOWNLOAD_DIR)
                                                                                 : u32(value));
            main_win->saveSettings(lString32());
            CRLog::info("file manager: the folder of the downloads is %s", downloadDir().c_str());
        }
        _wm->postCommand(MCMD_SETTINGS, PB_FM_CMD_DOWNLOAD_DIR);
        return;
    default:
        showList(_wm);
        return;
    }
}

void PbFileManager::readFavorites()
{
    std::vector<std::string> favs = favorites();
    for (size_t i = 0; i < favs.size(); i++) {
        Entry fav;
        fav.type = E_FAVORITE;
        fav.path = favs[i];
        fav.name = nameOf(favs[i]);
        _entries.push_back(fav);
    }
}

/// what was read of the books, by the file (the history of the program)
static void readPercents(std::map<std::string, int> & percents)
{
    if (main_win == NULL)
        return;
    LVPtrVector<CRFileHistRecord> & files = main_win->getDocView()->getHistory()->getRecords();
    for (int i = 0; i < files.length(); i++) {
        CRBookmark * pos = files[i]->getLastPos();
        if (pos == NULL || files[i]->isHidden())
            continue;
        const std::string name = UnicodeToUtf8(files[i]->getFilePathName()).c_str();
        percents[name] = pos->getPercent();
        // a book of an archive ("archive.zip@/book.fb2"): the row of a folder is the archive
        const std::string file = fileOf(name);
        if (file != name && percents.find(file) == percents.end())
            percents[file] = pos->getPercent();
    }
}

void PbFileManager::readRecent()
{
    if (main_win == NULL)
        return;
    LVPtrVector<CRFileHistRecord> & files = main_win->getDocView()->getHistory()->getRecords();
    // (a book kept for its citations alone is no recent one)
    LVArray<int> list;
    pbRecentRecords(main_win->getDocView()->getHistory(), list, true);
    for (int k = 0; k < list.length() && (int)_entries.size() < PB_FM_MAX_ENTRIES; k++) {
        CRFileHistRecord * rec = files[list[k]];
        const std::string path = UnicodeToUtf8(rec->getFilePathName()).c_str();
        struct stat st;
        if (stat(fileOf(path).c_str(), &st) != 0)
            continue;
        Entry e;
        e.type = E_BOOK;
        e.path = path;
        e.name = nameOf(path);
        e.size = st.st_size;
        e.mtime = st.st_mtime;
        e.title = rec->getTitle();
        e.authors = rec->getAuthor();
        e.series = rec->getSeries();
        e.kind = pbBookKindOfName(e.name);
        e.percent = rec->getLastPos() != NULL ? rec->getLastPos()->getPercent() : -1;
        // the title of the history first; the cover and the series are read with the others
        PbBookMeta meta;
        if (pbBookMeta(fileOf(path), e.size, e.mtime, meta, false)) {
            if (e.title.empty())
                e.title = meta.title;
            if (e.authors.empty())
                e.authors = meta.authors;
            e.series = meta.series;
            e.seriesNumber = meta.seriesNumber;
            e.cover = meta.cover;
            if (!meta.kind.empty())
                e.kind = meta.kind;
            e.metaRead = true;
        }
        _entries.push_back(e);
    }
}

/// The books and the folders the words are found in: in the folder of the search with everything below it, or in
/// the whole storage. The names of the files are always known; the titles and the authors come from the cache of the
/// manager, then from the library of the firmware, and a book neither knows is opened for them, as long as there is
/// time (it is in the cache the next time).
void PbFileManager::readSearch()
{
    const long long t = nowMs();
    const PbSearchWords words(u32(_query));
    _notRead = 0;
    pbBusyShow();
    std::map<std::string, PbFwTitle> library;
    std::string what;
    if (!pbFwLibraryTitles(PB_FWLIBRARY_DB, library, what))
        CRLog::info("file manager: the search does without the library of the firmware: %s", what.c_str());
    const long long tLibrary = nowMs();
    std::map<std::string, int> percents;
    readPercents(percents);
    const bool hidden = hiddenShown(), scan = prop(PROP_FM_SCAN, 1) != 0;
    // the folders to look through, with their depth
    std::vector<std::pair<std::string, int> > folders;
    if (!_folder.empty()) {
        folders.push_back(std::make_pair(_folder, 0));
    } else {
        folders.push_back(std::make_pair(std::string(PB_FM_INTERNAL), 0));
        if (mounted(PB_FM_SD))
            folders.push_back(std::make_pair(std::string(PB_FM_SD), 0));
    }
    std::vector<Entry> unknown;     // books to be opened for their titles
    int files = 0;
    for (size_t k = 0; k < folders.size() && (int)_entries.size() < PB_FM_MAX_FOUND; k++) {
        const std::string folder = folders[k].first;
        const int depth = folders[k].second;
        DIR * dir = opendir(folder.c_str());
        if (dir == NULL)
            continue;
        struct dirent * de;
        while ((de = readdir(dir)) != NULL && (int)_entries.size() < PB_FM_MAX_FOUND) {
            const char * n = de->d_name;
            if (n[0] == '.' && (!hidden || n[1] == 0 || (n[1] == '.' && n[2] == 0)))
                continue;
            pbBusyStep();
            const std::string path = folder + "/" + n;
            Entry e;
            e.path = path;
            e.name = n;
            if (de->d_type == DT_DIR || (de->d_type == DT_UNKNOWN && isFolder(path))) {
                // the folder of the firmware and of the programs: its manuals and samples are no library
                if (strcasecmp(n, "system") == 0 && (folder == PB_FM_INTERNAL || folder == PB_FM_SD))
                    continue;
                if (depth < PB_FM_SEARCH_DEPTH)
                    folders.push_back(std::make_pair(path, depth + 1));
                if (words.match(u32(e.name))) {
                    e.type = E_FOLDER;
                    _entries.push_back(e);
                }
                continue;
            }
            e.kind = pbBookKindOfName(n);
            struct stat st;
            if (e.kind.empty() || stat(path.c_str(), &st) != 0)
                continue;
            files++;
            e.type = E_BOOK;
            e.size = st.st_size;
            e.mtime = st.st_mtime;
            std::map<std::string, int>::const_iterator p = percents.find(path);
            if (p != percents.end())
                e.percent = p->second;
            lString32 title, authors, series;
            PbBookMeta meta;
            bool known = pbBookMeta(path, e.size, e.mtime, meta, false);
            if (known) {
                title = meta.title;
                authors = meta.authors;
                series = meta.series;
                e.seriesNumber = scan ? meta.seriesNumber : 0;
                e.cover = meta.cover;
                if (!meta.kind.empty())
                    e.kind = meta.kind;
                e.metaRead = true;
            }
            // (the cache has an empty record for a kind the manager does not read, a PDF or a MOBI: the library of the
            // firmware knows its title)
            if (title.empty() && authors.empty()) {
                std::map<std::string, PbFwTitle>::const_iterator f = library.find(path);
                if (f != library.end()) {
                    known = true;
                    title = u32(f->second.title);
                    authors = u32(f->second.author);
                }
            }
            if (scan) {
                e.title = title;
                e.authors = authors;
                e.series = series;
            }
            if (words.match(u32(e.name) + "\n" + title + "\n" + authors + "\n" + series))
                _entries.push_back(e);
            else if (!known && scan)
                unknown.push_back(e);
        }
        closedir(dir);
    }
    const long long tNames = nowMs();
    size_t i = 0;
    for (; i < unknown.size() && nowMs() - tNames < PB_FM_SORT_READ_MS && (int)_entries.size() < PB_FM_MAX_FOUND; i++) {
        Entry & e = unknown[i];
        pbBusyStep();
        PbBookMeta meta;
        pbBookMeta(e.path, e.size, e.mtime, meta, true);
        e.title = meta.title;
        e.authors = meta.authors;
        e.series = meta.series;
        e.seriesNumber = meta.seriesNumber;
        e.cover = meta.cover;
        if (!meta.kind.empty())
            e.kind = meta.kind;
        e.metaRead = true;
        if (words.match(e.title + "\n" + e.authors + "\n" + e.series + "\n" + u32(e.name)))
            _entries.push_back(e);
    }
    _notRead = (int)(unknown.size() - i);
    _foundFor = _query;
    if (i > 0)
        pbBookMetaSave();
    pbBusyHide();
    // (the words themselves are not written: the log goes to other people)
    CRLog::info("file manager: a search in %s: %d found, %d books, %d folders, %d of %d books opened for their titles; "
                "library %d books %lld ms, names %lld ms, titles %lld ms",
                _folder.empty() ? "the whole storage" : _folder.c_str(), (int)_entries.size(), files, (int)folders.size(),
                (int)i, (int)unknown.size(), (int)library.size(), tLibrary - t, tNames - tLibrary, nowMs() - tNames);
    sortEntries();
    if (!_folder.empty()) {
        Entry all;
        all.type = E_SEARCH_ALL;
        all.name = UnicodeToUtf8(tr("Search the whole storage")).c_str();
        all.metaRead = true;
        _entries.insert(_entries.begin(), all);
    }
}

void PbFileManager::refreshFound()
{
    std::map<std::string, int> percents;
    readPercents(percents);
    std::vector<Entry> left, head;
    left.reserve(_entries.size());
    for (size_t i = 0; i < _entries.size(); i++) {
        Entry & e = _entries[i];
        if (e.type == E_HOME || e.type == E_SEARCH_ALL) {
            head.push_back(e);
            continue;
        }
        if ((e.type == E_BOOK || e.type == E_FOLDER) && access(e.path.c_str(), F_OK) != 0)
            continue;
        std::map<std::string, int>::const_iterator p = percents.find(e.path);
        if (p != percents.end())
            e.percent = p->second;
        left.push_back(e);
    }
    _entries.swap(left);
    // (the order may have been changed in the settings since)
    sortEntries();
    _entries.insert(_entries.begin(), head.begin(), head.end());
}

void PbFileManager::readFolder()
{
    DIR * dir = opendir(_folder.c_str());
    if (dir == NULL) {
        CRLog::error("file manager: cannot read the folder %s", _folder.c_str());
        return;
    }
    const bool hidden = hiddenShown();
    const bool all = prop(PROP_FM_ALL_FILES, 0) != 0;
    // (with all the files shown a folder without books is not an empty one)
    const bool hideEmpty = prop(PROP_FM_HIDE_EMPTY, 0) != 0 && !all;
    const bool scan = prop(PROP_FM_SCAN, 1) != 0;
    std::map<std::string, int> percents;
    readPercents(percents);
    struct dirent * de;
    while ((de = readdir(dir)) != NULL && (int)_entries.size() < PB_FM_MAX_ENTRIES) {
        const char * n = de->d_name;
        if (n[0] == '.' && (!hidden || n[1] == 0 || (n[1] == '.' && n[2] == 0)))
            continue;
        const std::string path = _folder + "/" + n;
        struct stat st;
        if (stat(path.c_str(), &st) != 0)
            continue;
        Entry e;
        e.path = path;
        e.name = n;
        e.mtime = st.st_mtime;
        if (S_ISDIR(st.st_mode)) {
            if (hideEmpty) {
                int budget = 3000;
                if (!hasBooks(path, 6, budget, hidden))
                    continue;
            }
            e.type = E_FOLDER;
        } else {
            e.kind = pbBookKindOfName(n);
            if (e.kind.empty()) {
                if (!all)
                    continue;
                e.type = E_FILE;
                e.kind = fmFileKind(n);
                e.size = st.st_size;
                e.metaRead = true;
                _entries.push_back(e);
                continue;
            }
            e.type = E_BOOK;
            e.size = st.st_size;
            std::map<std::string, int>::const_iterator p = percents.find(path);
            if (p != percents.end())
                e.percent = p->second;
            PbBookMeta meta;
            if (pbBookMeta(path, e.size, e.mtime, meta, false)) {
                e.title = scan ? meta.title : lString32();
                e.authors = scan ? meta.authors : lString32();
                e.series = scan ? meta.series : lString32();
                e.seriesNumber = scan ? meta.seriesNumber : 0;
                e.cover = meta.cover;
                if (!meta.kind.empty())
                    e.kind = meta.kind;
                e.metaRead = true;
            }
        }
        _entries.push_back(e);
    }
    closedir(dir);
    // sorted by the titles or the authors: the books are read before the list is shown, up to a
    // number (the next time they are in the cache)
    const int sort = prop(PROP_FM_SORT, PB_FM_SORT_TITLE);
    if (scan && (sort == PB_FM_SORT_AUTHOR || sort == PB_FM_SORT_TITLE)) {
        int unread = 0;
        for (size_t i = 0; i < _entries.size(); i++)
            if (_entries[i].type == E_BOOK && !_entries[i].metaRead)
                unread++;
        if (unread > 0 && unread <= PB_FM_SORT_READ_MAX) {
            const long long t = nowMs();
            if (unread > 8)
                pbBusyShow();
            int done = 0;
            for (size_t i = 0; i < _entries.size(); i++) {
                Entry & e = _entries[i];
                if (e.type != E_BOOK || e.metaRead)
                    continue;
                if (nowMs() - t > PB_FM_SORT_READ_MS)
                    break;
                done++;
                pbBusyStep();
                PbBookMeta meta;
                pbBookMeta(e.path, e.size, e.mtime, meta, true);
                e.title = meta.title;
                e.authors = meta.authors;
                e.series = meta.series;
                e.seriesNumber = meta.seriesNumber;
                e.cover = meta.cover;
                if (!meta.kind.empty())
                    e.kind = meta.kind;
                e.metaRead = true;
            }
            pbBookMetaSave();
            CRLog::info("file manager: %d of %d books of %s read to sort them, %lld ms", done, unread,
                        _folder.c_str(), nowMs() - t);
        }
    }
    sortEntries();
}

void PbFileManager::takeOrder(const std::vector<int> & order)
{
    std::vector<Entry> sorted;
    sorted.reserve(order.size());
    for (size_t i = 0; i < order.size(); i++)
        sorted.push_back(_entries[order[i]]);
    _entries.swap(sorted);
}

void PbFileManager::sortEntries()
{
    const int sort = prop(PROP_FM_SORT, PB_FM_SORT_TITLE);
    const bool desc = prop(PROP_FM_SORT_DESC, 0) != 0;
    // The texts are compared in lower case: made once for each row, not in every comparison (a
    // folder of a thousand books takes ten thousand of them).
    struct Key { lString32 name, title, authors; };
    std::vector<Key> keys(_entries.size());
    std::vector<int> order(_entries.size());
    for (size_t i = 0; i < _entries.size(); i++) {
        const Entry & e = _entries[i];
        keys[i].name = lowerText(u32(e.name));
        keys[i].title = e.title.empty() ? keys[i].name : lowerText(e.title);
        keys[i].authors = lowerText(e.authors);
        order[i] = (int)i;
    }
    std::stable_sort(order.begin(), order.end(), [&](int x, int y) -> bool {
        const Entry & a = _entries[x];
        const Entry & b = _entries[y];
        const Key & ka = keys[x];
        const Key & kb = keys[y];
        // the folders first, by their names, whatever the order of the books
        if ((a.type == E_FOLDER) != (b.type == E_FOLDER))
            return a.type == E_FOLDER;
        if (a.type == E_FOLDER)
            return ka.name.compare(kb.name) < 0;
        int c = 0;
        switch (sort) {
        case PB_FM_SORT_AUTHOR:
            c = ka.authors.compare(kb.authors);
            if (c == 0)
                c = ka.title.compare(kb.title);
            break;
        case PB_FM_SORT_TITLE:
            c = ka.title.compare(kb.title);
            if (c == 0)
                c = ka.authors.compare(kb.authors);
            break;
        case PB_FM_SORT_DATE:
            c = a.mtime < b.mtime ? -1 : (a.mtime > b.mtime ? 1 : 0);
            break;
        case PB_FM_SORT_SIZE:
            c = a.size < b.size ? -1 : (a.size > b.size ? 1 : 0);
            break;
        default:
            break;
        }
        if (c == 0)
            c = ka.name.compare(kb.name);
        return desc ? c > 0 : c < 0;
    });
    takeOrder(order);
}

void PbFileManager::showList(CRGUIWindowManager * wm, bool whole)
{
    restorePanels();
    _wm = wm;
    _hold = false;
    // One list at a time. A list that is still open (the answer to a question, a list shown twice
    // by one command) is closed first: left under the new one, it came back to the screen when
    // the manager was closed, in place of the book.
    if (fmMenu != NULL)
        wm->closeWindow(fmMenu);
    if (FmCard::fmCard != NULL)
        wm->closeWindow(FmCard::fmCard);
    lvRect rc = wm->getScreen()->getRect();
    FmMenu * menu = new FmMenu(wm, caption(), rc);
    menu->thumbs = &fmThumbs;
    // the closing arrow and the Back key: one level up; from the first screen back to the book;
    // from the favourites opened in the settings back to the settings
    const bool simple = prop(PROP_FM_SIMPLE, 0) != 0;
    if (prop(PROP_FM_SIMPLE, 0) == 2 && _place != PLACE_ROOT && _place != PLACE_FAVORITES) {
        // the dense rows: smaller letters and less room around them, still high enough for a finger
        menu->titleFont = fontMan->GetFont(pbScaledSize(21), 600, false, css_ff_sans_serif, lString8("Liberation Sans"));
        menu->subFont = fontMan->GetFont(pbScaledSize(17), 400, false, css_ff_sans_serif, lString8("Liberation Sans"));
        menu->smallFont = menu->subFont;
    }
    if (twoPanels()) {
        menu->panel = _panel;
        menu->stripWidth = QueryTouchpanel() != 0 ? pbScaledSize(48) : 0;
        menu->folderButton = _place == PLACE_FOLDER || (_place == PLACE_REMOTE && _emptyText.empty());
        menu->searchButton = _place == PLACE_FOLDER || gathered();
        menu->marked = (int)_marks.size();
        if (!_marks.empty())
            menu->barHeight = pbScaledSize(68);
    }
    const bool covers = prop(PROP_FM_COVERS, 1) != 0;
    const int coverSize = prop(PROP_FM_COVER_SIZE, 1);
    const int pad = menu->subFont->getHeight() / 3;
    const int gap = menu->subFont->getHeight() / 8;
    int rowHeight;
    if (simple && _place != PLACE_ROOT) {
        rowHeight = menu->titleFont->getHeight() + 2 * pad + menu->subFont->getHeight() / 2;
        if (prop(PROP_FM_SIMPLE, 0) == 2)
            rowHeight = menu->titleFont->getHeight() * 9 / 5;
    } else if (_place == PLACE_ROOT || _place == PLACE_FAVORITES || _place == PLACE_REMOTE) {
        const int text = menu->titleFont->getHeight() + gap + menu->subFont->getHeight() + gap +
                         menu->smallFont->getHeight();
        menu->coverHeight = text;
        menu->coverWidth = text * 4 / 5;
        rowHeight = text + 2 * pad;
    } else if (covers && coverSize == 0) {
        menu->twoLines = true;
        menu->coverHeight = menu->titleFont->getHeight() + gap + menu->subFont->getHeight() + pad;
        menu->coverWidth = menu->coverHeight * 2 / 3;
        rowHeight = menu->coverHeight + pad;
    } else {
        const int text = menu->titleFont->getHeight() + 2 * (gap + menu->subFont->getHeight()) + gap +
                         menu->smallFont->getHeight();
        int cover = text;
        if (covers)
            cover = coverSize == 2 ? text * 5 / 3 : text * 4 / 3;
        menu->coverHeight = cover;
        menu->coverWidth = cover * 2 / 3;
        rowHeight = cover + 2 * pad;
    }
    menu->setupRowsOfHeight(rowHeight);
    const int total = (int)_entries.size();
    // the screen of the row asked for (one level up: the folder come from)
    int focus = -1;
    for (int i = 0; !_focus.empty() && focus < 0 && i < total; i++)
        if (_entries[i].path == _focus)
            focus = i;
    _focus.clear();
    const OpdsCut cut = menu->cut(total, focus < 0 ? std::max(_screen, 0) : -1, 0, 0, focus);
    _screen = cut.screen;
    _rows = cut.perScreen;
    if (focus >= 0)
        menu->setFirstRow(focus - cut.first);
    if (_place == PLACE_FAVORITES && _fromSettings)
        menu->setCloseCommand(PB_FM_CMD_CLOSE);
    // the pictures of the covers of the other screens are let go: a picture is up to 300 KB, and
    // a folder of a thousand books turned through kept them all
    for (std::map<int, LVColorDrawBuf *>::iterator it = fmThumbs.begin(); it != fmThumbs.end();) {
        if (it->first < cut.first || it->first >= cut.last) {
            delete it->second;
            fmThumbs.erase(it++);
        } else {
            ++it;
        }
    }
    for (int i = cut.first; i < cut.last; i++)
    {
        FmItem * item = new FmItem(menu, PB_FM_CMD_ENTRY + i, i, u32(_entries[i].name));
        menu->rows.push_back(item);
        menu->addItem(item);
    }
    // the rows of the place without the row of the first screen
    int real = total;
    for (int i = 0; i < total && i < 2; i++)
        if (_entries[i].type == E_HOME || _entries[i].type == E_SEARCH_ALL)
            real--;
    if (real == 0) {
        // (a tap on it shows the list again; without a command it closed the manager)
        OpdsItem * empty = new OpdsItem(menu, PB_FM_CMD_SHOW, lString32(), lString32(), OpdsItem::TEXT);
        if (!_emptyText.empty())
            empty->first.text = u32(_emptyText);
        else if (_place == PLACE_FAVORITES)
            empty->first.text = tr(CRMenu::keysOnly() ? "No favourite folders. A long press of OK on a folder adds it."
                                                      : "No favourite folders. A long tap on a folder adds it.");
        else if (_place == PLACE_REMOTE)
            empty->first.text = tr("The folder is empty.");
        else if (_place == PLACE_SEARCH)
            empty->first.text = tr("Nothing is found.");
        else
            empty->first.text = tr("No books here.");
        empty->first.font = menu->subFont;
        menu->addItem(empty);
    }
    const bool force = forceFullUpdates;
    if (whole)
        forceFullUpdates = true;
    menu->keepRow();
    activate(wm, menu);
    forceFullUpdates = force;
    _shown = true;
    writeState();
    // the titles, the counts and the covers of the rows of this screen are read after it is shown
    SetWeakTimer("CR3FmScan", fmScanTimer, 50);
}

void PbFileManager::resumeScan()
{
    _hold = false;
    scanStep();
}

void PbFileManager::scanStep()
{
    if (_hold || fmMenu == NULL || _wm == NULL || _wm->getTopVisibleWindow() != fmMenu)
        return;
    const long long start = nowMs();
    const bool scan = prop(PROP_FM_SCAN, 1) != 0;
    const bool covers = prop(PROP_FM_COVERS, 1) != 0 && fmMenu->coverHeight > 0 && _place != PLACE_ROOT &&
                        _place != PLACE_FAVORITES;
    const bool gray = _wm->getScreen()->getCanvas()->GetBitsPerPixel() != 32;
    const int first = _screen * _rows;
    const int last = std::min(first + _rows, (int)_entries.size());
    bool changed = false, more = false;
    for (int i = first; i < last; i++) {
        if (nowMs() - start > 350) {
            more = true;
            break;
        }
        Entry & e = _entries[i];
        if ((e.type == E_FOLDER || e.type == E_FAVORITE) && e.books < 0) {
            e.books = 0;
            e.folders = 0;
            DIR * dir = opendir(e.path.c_str());
            if (dir != NULL) {
                const bool hidden = hiddenShown();
                struct dirent * de;
                while ((de = readdir(dir)) != NULL) {
                    const char * n = de->d_name;
                    if (n[0] == '.' && (!hidden || n[1] == 0 || (n[1] == '.' && n[2] == 0)))
                        continue;
                    if (de->d_type == DT_DIR) {
                        e.folders++;
                    } else if (de->d_type == DT_UNKNOWN) {
                        if (isFolder(e.path + "/" + n))
                            e.folders++;
                        else if (!pbBookKindOfName(n).empty())
                            e.books++;
                    } else if (!pbBookKindOfName(n).empty()) {
                        e.books++;
                    }
                }
                closedir(dir);
            }
            changed = true;
        }
        if (e.type == E_BOOK && !e.metaRead) {
            PbBookMeta meta;
            pbBookMeta(fileOf(e.path), e.size, e.mtime, meta, true);
            if (scan) {
                if (e.title.empty())
                    e.title = meta.title;
                if (e.authors.empty())
                    e.authors = meta.authors;
                e.series = meta.series;
                e.seriesNumber = meta.seriesNumber;
            }
            e.cover = meta.cover;
            if (!meta.kind.empty())
                e.kind = meta.kind;
            e.metaRead = true;
            changed = true;
        }
        if (covers && e.type == E_BOOK && e.cover && fmThumbs.find(i) == fmThumbs.end()) {
            LVColorDrawBuf * thumb = pbBookThumb(fileOf(e.path), e.size, e.mtime, fmMenu->coverWidth,
                                                 fmMenu->coverHeight, gray);
            fmThumbs[i] = thumb;
            if (thumb == NULL)
                e.cover = false;
            changed = true;
        }
    }
    if (changed) {
        for (int k = 0; k < fmMenu->getItems().length(); k++)
            fmMenu->getItems()[k]->setItemDirty();
        fmMenu->redrawRows();
    }
    if (more)
        SetWeakTimer("CR3FmScan", fmScanTimer, 30);
    else
        pbBookMetaSave();
    if (changed)
        CRLog::debug("file manager: rows of screen %d read in %lld ms%s", _screen, nowMs() - start,
                     more ? ", more to read" : "");
}

void PbFileManager::openBook(CRGUIWindowManager * wm, const std::string & path)
{
    (void)wm;
    _shown = false;
    writeState();
    pbBookMetaSave();
    CRLog::info("file manager: the book %s is opened", path.c_str());
    pbOpenBookOfManager(u32(path));
}

void PbFileManager::openEntry(CRGUIWindowManager * wm, int index)
{
    if (index < 0 || index >= (int)_entries.size()) {
        showList(wm);
        return;
    }
    const Entry e = _entries[index];
    switch (e.type) {
    case E_RECENT:
        goPlace(wm, PLACE_RECENT, std::string());
        return;
    case E_STORAGE:
    case E_FOLDER:
    case E_FAVORITE:
        if (!isFolder(e.path)) {
            pbMessageLater(ICON_WARNING, "CoolReader", _("The folder is not there."), 3000);
            showList(wm);
            return;
        }
        goPlace(wm, PLACE_FOLDER, e.path);
        return;
    case E_BOOK:
        openBook(wm, e.path);
        return;
    case E_FILE:
        // no book: what is known of it
        showList(wm);
        showInfo(index);
        return;
    case E_HOME:
        goPlace(wm, PLACE_ROOT, std::string());
        return;
    case E_SEARCH:
        onCommand(wm, PB_FM_CMD_FIND, 0);
        return;
    case E_SEARCH_ALL:
        goPlace(wm, PLACE_SEARCH, std::string());
        return;
    case E_SERVER:
        if (_server != e.server)
            dropSource();
        _server = e.server;
        goPlace(wm, PLACE_REMOTE, "/");
        return;
    case E_ADD_SERVER:
        // the menu of the kinds over the list, when the list is drawn
        showList(wm);
        _hold = true;
        SetWeakTimer("CR3FmKinds", fmKindsTimer, 300);
        return;
    case E_RFOLDER:
        goPlace(wm, PLACE_REMOTE, e.path);
        return;
    case E_RFILE:
        showList(wm);
        downloadEntry(index, false);
        return;
    }
}

void PbFileManager::showContextMenu(int index)
{
    if (index < 0 || index >= (int)_entries.size() || fmMenu == NULL)
        return;
    const Entry & e = _entries[index];
    _menuIndex = index;
    // the items: 1 open, 2 information, 3 delete, 4 and 5 the favourites, 7 send to a
    // network folder (its submenu: 100 + the server), 8 the card of a server, 9 a server out of
    // the list, 10 download, 12 a new folder, 13 mark, 14 mark all, 15 copy, 16 move, 17 rename,
    // 18 the other panel, 19 the marks off, 20 the folder of the book, 21 the search
    static imenu context[24];
    static imenu servers[PB_NET_MAX_SERVERS + 1];
    static std::string serverNames[PB_NET_MAX_SERVERS];
    static std::string labels[4];
    memset(context, 0, sizeof(context));
    memset(servers, 0, sizeof(servers));
    int n = 0;
    struct Adder {
        imenu * menu;
        int & n;
        void add(int index, const char * text, bool active = true)
        {
            menu[n].type = active ? ITEM_ACTIVE : ITEM_INACTIVE;
            menu[n].index = index;
            menu[n].text = (char *)text;
            n++;
        }
    } menu = { context, n };
    std::vector<std::string> favs = favorites();
    const bool favorite = std::find(favs.begin(), favs.end(), e.path) != favs.end();
    if (e.type == E_RFILE)
        menu.add(10, _("Download"));
    else if (e.type != E_FILE)
        menu.add(1, _("Open"));
    if (e.type == E_BOOK || e.type == E_FILE)
        menu.add(2, e.type == E_BOOK ? _("Book information") : _("File information"));
    if (isFile(index)) {
        // a marked row stands for all the marked ones
        const bool many = isMarked(index) && _marks.size() > 1;
        const bool busy = !many && holdsOpenBook(e.path);
        const lString32 other = fmPanelNumber(1 - _panel), count = num((long long)_marks.size());
        lString32 copy = many ? tr("Copy the marked ($2) to panel $1") : tr("Copy to panel $1");
        lString32 move = many ? tr("Move the marked ($2) to panel $1") : tr("Move to panel $1");
        lString32 remove = many ? tr("Delete the marked ($2)") : e.type == E_BOOK ? tr("Delete the book") : tr("Delete");
        copy.replaceParam(1, other);
        copy.replaceParam(2, count);
        move.replaceParam(1, other);
        move.replaceParam(2, count);
        remove.replaceParam(2, count);
        labels[0] = UnicodeToUtf8(copy).c_str();
        labels[1] = UnicodeToUtf8(move).c_str();
        labels[2] = UnicodeToUtf8(remove).c_str();
        menu.add(13, isMarked(index) ? _("Take the mark off") : _("Mark"));
        menu.add(14, _("Mark all"));
        if (!_marks.empty())
            menu.add(19, _("Take all marks off"));
        menu.add(15, labels[0].c_str());
        menu.add(16, labels[1].c_str(), !busy);
        menu.add(17, _("Rename"), !busy);
        menu.add(3, labels[2].c_str(), !busy);
    }
    if (e.type == E_BOOK) {
        if (!isFile(index)) {
            // a row of the recent books
            const bool open = main_win != NULL && u32(e.path) == pbCurrentBookFile();
#ifdef CR3_PAGEDOC
            // (a tester was afraid of the row under it, which deletes the file; the open book would be back at once)
            if (_place == PLACE_RECENT)
                menu.add(22, _("Remove from recent books"), !open);
#endif
            menu.add(3, _("Delete the book"), !open && e.path.find("@/") == std::string::npos);
        }
        // the book sent to a network folder: to the folder of it shown last
        std::vector<PbNetServer> list = fmServers();
        int k = 0;
        for (size_t i = 0; i < list.size() && k < PB_NET_MAX_SERVERS; i++) {
            serverNames[k] = fmServerName(list[i]);
            servers[k].type = ITEM_ACTIVE;
            servers[k].index = 100 + (int)i;
            servers[k].text = (char *)serverNames[k].c_str();
            k++;
        }
        servers[k].type = 0;
        if (k > 0) {
            context[n].type = ITEM_SUBMENU;
            context[n].index = 7;
            context[n].text = (char *)_("Send to a network folder");
            context[n].submenu = servers;
            n++;
        }
    } else if (e.type == E_FOLDER || e.type == E_FAVORITE) {
        menu.add(favorite ? 5 : 4, favorite ? _("Remove from favourites") : _("Add to favourites"));
    } else if (e.type == E_SERVER) {
        menu.add(8, _("Settings of the folder"));
        menu.add(9, _("Take out of the list"));
    }
    if (gathered() && e.type == E_BOOK)
        menu.add(20, _("Show in its folder"));
    if (_place == PLACE_FOLDER || gathered())
        menu.add(21, _("Find a book"));
    if (_place == PLACE_FOLDER || _place == PLACE_REMOTE)
        menu.add(12, _("New folder here"));
    if (twoPanels()) {
        lString32 other = tr("Panel $1");
        other.replaceParam(1, fmPanelNumber(1 - _panel));
        labels[3] = UnicodeToUtf8(other).c_str();
        menu.add(18, labels[3].c_str());
    }
    context[n].type = 0;
    // the rows are not drawn again under the menu
    _hold = true;
    pbPopup(_wm, context, 1, e.title.empty() ? u32(e.name) : e.title, fmContextChosen);
}

void PbFileManager::contextChosen(int index)
{
    _hold = false;
    int command = 0, param = _menuIndex;
    switch (index) {
    case 1: command = PB_FM_CMD_OPEN; break;
    case 2: command = PB_FM_CMD_INFO; break;
    case 3: command = PB_FM_CMD_DELETE; break;
    case 4: command = PB_FM_CMD_FAVORITE_ADD; break;
    case 5: command = PB_FM_CMD_FAVORITE_REMOVE; break;
    case 8: command = PB_FM_CMD_SERVER_EDIT; break;
    case 9:
        command = PB_FM_CMD_SERVER_DELETE;
        if (_menuIndex >= 0 && _menuIndex < (int)_entries.size())
            _cardServer = _entries[_menuIndex].server;
        break;
    case 10: command = PB_FM_CMD_DOWNLOAD; break;
    case 12: command = PB_FM_CMD_NEW_FOLDER; break;
    case 13: command = PB_FM_CMD_MARK; break;
    case 14: command = PB_FM_CMD_MARK_ALL; break;
    case 15: command = PB_FM_CMD_COPY; break;
    case 16: command = PB_FM_CMD_MOVE; break;
    case 17: command = PB_FM_CMD_RENAME; break;
    case 18: command = PB_FM_CMD_PANEL; break;
    case 19: command = PB_FM_CMD_MARK_NONE; break;
    case 20: command = PB_FM_CMD_TO_FOLDER; break;
    case 21: command = PB_FM_CMD_FIND; break;
    case 22: command = PB_FM_CMD_UNLIST; break;
    default:
        if (index >= 100 && index < 100 + PB_NET_MAX_SERVERS) {
            command = PB_FM_CMD_UPLOAD_TO;
            param = index - 100;
            _uploadIndex = _menuIndex;
        }
        break;
    }
    if ((command == PB_FM_CMD_COPY || command == PB_FM_CMD_MOVE || command == PB_FM_CMD_DELETE) && isMarked(param))
        param = -1;
    // nothing chosen, or "Cancel": the list stays, the reading of its rows goes on
    if (command == 0)
        SetWeakTimer("CR3FmScan", fmScanTimer, 300);
    if (fmMenu == NULL) {
        if (_wm != NULL)
            _wm->resetTillUp();
        return;
    }
    CRGUIWindowManager * wm = fmMenu->getWindowManager();
    if (command != 0) {
        fmMenu->choose(command, param);
        wm->processPostedEvents();
    }
    wm->resetTillUp();
}

void PbFileManager::showInfo(int index)
{
    if (index < 0 || index >= (int)_entries.size())
        return;
    const Entry & e = _entries[index];
    lString32 text;
    if (!e.title.empty())
        text << e.title << "\n";
    if (!e.authors.empty())
        text << e.authors << "\n";
    if (!e.series.empty()) {
        text << e.series;
        if (e.seriesNumber > 0)
            text << " #" << num(e.seriesNumber);
        text << "\n";
    }
    text << "\n" << u32(e.path) << "\n";
    // DOT is UTF-8: "<<" of an engine string takes 8-bit text byte by byte ("Â·" on the screen),
    // its constructor reads UTF-8
    text << u32(e.kind) << lString32(DOT) << sizeText(e.size) << lString32(DOT) << dateText(e.mtime);
    if (e.percent >= 0) {
        lString32 read(_("Read: $1%"));
        read.replaceParam(1, num(e.percent / 100));
        text << "\n" << read;
    }
    // the rows are not drawn again under the message; it has no answer to wait for, so the
    // reading goes on when its time is over, or with the next list
    _hold = true;
    pbMessageLater(ICON_INFORMATION, e.type == E_FILE ? _("File information") : _("Book information"), UnicodeToUtf8(text).c_str(), 15000);
    SetWeakTimer("CR3FmResume", fmResumeTimer, 15500);
}

// ------------------------------------------------------------ the files copied, moved, deleted

void PbFileManager::dropJob()
{
    // its question, too: an answer that comes later finds nothing to do
    if (_ask == ASK_JOB_DELETE || _ask == ASK_JOB_REPLACE)
        _ask = ASK_NONE;
    delete _job;
    _job = NULL;
}

/// what a job did not do, in words
static lString32 jobFailure(const PbFileJob & job)
{
    lString32 why;
    switch (job.failure) {
    case PB_OP_CANCELLED: why = tr("Stopped."); break;
    case PB_OP_SAME_FOLDER: why = tr("Both panels show the same folder. Open another one in the second panel."); break;
    case PB_OP_INTO_ITSELF: why = tr("A folder cannot be copied or moved into itself."); break;
    case PB_OP_TOO_MANY: why = tr("There are too many files or folders in it."); break;
    case PB_OP_LIST: why = tr("The folder cannot be read."); break;
    case PB_OP_NO_ROOM: why = tr("Not enough room on the reader."); break;
    case PB_OP_TOO_LARGE: why = tr("The file is larger than 4 GB: the memory of the reader cannot keep it."); break;
    case PB_OP_READ: why = tr("The file cannot be read."); break;
    case PB_OP_WRITE: why = tr("The file cannot be written."); break;
    case PB_OP_MAKE_FOLDER: why = tr("The folder cannot be made."); break;
    case PB_OP_NAME_TAKEN: why = tr("There is already a file or a folder of that name."); break;
    case PB_OP_REMOVE: why = tr("It cannot be deleted."); break;
    default: break;
    }
    if (job.failure != PB_OP_CANCELLED && !job.error.empty())
        why = u32(job.error);
    if (job.failure == PB_OP_CANCELLED || job.failedName.empty())
        return why;
    return u32(job.failedName) + ": " + why;
}

lString32 PbFileManager::jobDeleteQuestion()
{
    const PbFileJob & job = *_job->job;
    const bool server = _job->from != NULL;
    lString32 text;
    if (_job->items.size() == 1 && !_job->items[0].dir) {
        text = server ? tr("Delete the file \"$1\" on the server?")
                      : pbBookKindOfName(_job->items[0].name).empty()
                            ? tr("Delete the file \"$1\" from the reader?")
                            : tr("Delete the book \"$1\"? Its file is removed from the reader.");
        text.replaceParam(1, u32(_askName));
        return text;
    }
    // everything in the folders is counted, also what the list does not show
    if (_job->items.size() == 1) {
        text = tr("Delete the folder \"$1\" with everything in it?");
        text.replaceParam(1, u32(_askName));
    } else {
        text = tr("Delete the marked: $1?");
        text.replaceParam(1, num((long long)_job->items.size()));
    }
    lString32 counts = tr("Files: $1, folders: $2.");
    counts.replaceParam(1, num(job.files()));
    counts.replaceParam(2, num(job.folders()));
    text << "\n" << counts;
    if (server)
        text << "\n" << tr("They are deleted on the server.");
    return text;
}

/// the file of the book open now (the archive it lies in)
static std::string openBookFile()
{
    return main_win != NULL ? fileOf(UnicodeToUtf8(pbCurrentBookFile()).c_str()) : std::string();
}

/// the book open now is this file or lies in this folder
bool PbFileManager::holdsOpenBook(const std::string & path)
{
    if (main_win == NULL || _place == PLACE_REMOTE)
        return false;
    const std::string open = openBookFile();
    return open == path || open.compare(0, path.size() + 1, path + "/") == 0;
}

/// The copying or the moving to the folder of the other panel, or the deletion, of the row (-1: of the
/// marked ones): looked through, and asked about when something is to be deleted or replaced.
void PbFileManager::startJob(int kind, int index)
{
    dropJob();
    // the list is on the screen under the questions and the progress
    showList(_wm);
    const PbFileJob::Kind what = (PbFileJob::Kind)kind;
    std::vector<PbSideEntry> chosen;
    for (int i = 0; i < (int)_entries.size(); i++) {
        const Entry & e = _entries[i];
        // (a book of the recent ones is deleted from there too)
        const bool recent = e.type == E_BOOK && gathered() && what == PbFileJob::REMOVE
                            && e.path.find("@/") == std::string::npos;
        if (!(index < 0 ? isMarked(i) : i == index && (isFile(i) || recent)))
            continue;
        PbSideEntry item;
        item.name = e.name;
        item.path = e.path;
        item.dir = e.type == E_FOLDER || e.type == E_RFOLDER;
        item.size = e.size;
        item.mtime = e.mtime;
        chosen.push_back(item);
        _askName = e.title.empty() ? e.name : std::string(UnicodeToUtf8(e.title).c_str());
        if (what != PbFileJob::COPY && holdsOpenBook(e.path)) {
            notify(ICON_WARNING, tr("The book that is open now is among them. Open another book first."), 5000);
            return;
        }
    }
    if (chosen.empty())
        return;
    const bool remote = _place == PLACE_REMOTE, toRemote = _other.place == PLACE_REMOTE;
    if (what != PbFileJob::REMOVE && _other.place != PLACE_FOLDER && !toRemote) {
        lString32 text = tr(CRMenu::keysOnly() ? "Open the folder to copy or move to in panel $1: the menu of a long press of OK opens it."
                                                  : "Open the folder to copy or move to in panel $1: the strip at the right edge.");
        text.replaceParam(1, fmPanelNumber(1 - _panel));
        notify(ICON_INFORMATION, text, 5000);
        return;
    }
    // the connections: each panel has its own
    bool ok = !remote || ensureSource(_server);
    std::string why = _emptyText;
    if (ok && what != PbFileJob::REMOVE && toRemote) {
        swapPanels();
        ok = ensureSource(_server);
        why = _emptyText;
        _emptyText.clear();
        swapPanels();
    }
    _emptyText.clear();
    if (!ok) {
        notify(ICON_WARNING, u32(why), 5000);
        return;
    }
    FmJob * job = new FmJob(what);
    job->items.swap(chosen);
    _job = job;
    const std::string fromFolder = remote ? _remotePath : _folder;
    const std::string toFolder = toRemote ? _other.remotePath : _other.folder;
    if (remote)
        job->from = new PbNetSide(*_source);
    PbFileSide & from = remote ? (PbFileSide &)*job->from : (PbFileSide &)job->reader;
    PbFileSide * to = NULL;
    bool sameServer = false;
    if (what != PbFileJob::REMOVE) {
        if (toRemote)
            job->to = new PbNetSide(*_other.source);
        to = toRemote ? (PbFileSide *)job->to : (PbFileSide *)&job->reader;
        sameServer = remote && toRemote && _server == _other.server;
        if (remote && toRemote && !sameServer) {
            // two cards of one server: a file written over itself and then deleted would be lost
            const std::string here = _source->where(fromFolder), there = _other.source->where(toFolder);
            bool same = here == there;
            for (size_t i = 0; i < job->items.size(); i++) {
                const std::string item = _source->where(job->items[i].path);
                same = same || there == item || there.compare(0, item.size() + 1, item + "/") == 0;
            }
            if (same) {
                dropJob();
                notify(ICON_WARNING, tr("Both panels show the same folder. Open another one in the second panel."), 5000);
                return;
            }
        }
    }
    mkdir(STATEPATH, 0777);
    mkdir(STATEPATH "/cr3", 0777);
    job->job = new PbFileJob(what, from, to, sameServer, STATEPATH "/cr3");
    for (size_t i = 0; i < job->items.size(); i++)
        job->job->add(job->items[i]);
    pbBusyShow();
    const long long t = nowMs();
    const bool planned = job->job->plan(fromFolder, toFolder, NULL);
    pbBusyHide();
    CRLog::info("file manager: job %d from %s to %s: %d files, %d folders, %lld bytes, %d names taken, planned in %lld ms%s",
                kind, fromFolder.c_str(), toFolder.c_str(), job->job->files(), job->job->folders(), job->job->bytes(),
                job->job->conflicts(), nowMs() - t, planned ? "" : ", refused");
    if (!planned) {
        if (!job->job->leftover.empty())
            CRLog::error("file manager: the folder %s made for a check is left on the server", job->job->leftover.c_str());
        const lString32 text = jobFailure(*job->job);
        dropJob();
        notify(ICON_WARNING, text, 6000);
        return;
    }
    if (to != NULL && to->local() && job->job->replaces(openBookFile())) {
        dropJob();
        notify(ICON_WARNING, tr("The book that is open now would be replaced. Open another book first."), 5000);
        return;
    }
    if (what == PbFileJob::REMOVE)
        askLater(ASK_JOB_DELETE, index);
    else if (job->job->conflicts() > 0)
        askLater(ASK_JOB_REPLACE, index);
    else
        runJob(false);
}

void PbFileManager::runJob(bool replace)
{
    if (_job == NULL)
        return;
    // the rows are not read and drawn over the window of the progress
    ClearTimer(fmResumeTimer);
    ClearTimer(fmScanTimer);
    _hold = true;
    FmJob & job = *_job;
    PbFileJob & work = *job.job;
    const char * title = job.kind == PbFileJob::COPY ? _("Copying") : job.kind == PbFileJob::MOVE ? _("Moving") : _("Deleting");
    fmStopped = false;
    OpenProgressbar(ICON_INFORMATION, title, job.items[0].name.c_str(), 0, fmProgressAnswered);
    FmWatcher watcher;
    const long long t = nowMs();
    work.run(replace, &watcher);
    CloseProgressbar();
    CRLog::info("file manager: job %d: %d files done, %d left out, %d failed%s, %lld ms%s%s", (int)job.kind, work.done,
                work.skipped, work.failed, work.cancelled ? ", stopped" : "", nowMs() - t,
                work.failure != PB_OP_OK ? ": " : "", work.failure != PB_OP_OK ? UnicodeToUtf8(jobFailure(work)).c_str() : "");
    if (!work.leftover.empty())
        CRLog::error("file manager: the folder %s made for a check is left on the server", work.leftover.c_str());
    // what is kept of the files on the reader
    std::vector<PbBookFile> gone;
    for (size_t i = 0; i < work.gone.size(); i++) {
        PbBookFile f;
        f.path = work.gone[i].path;
        f.size = work.gone[i].size;
        f.mtime = work.gone[i].mtime;
        gone.push_back(f);
    }
    pbBookMetaForget(gone);
    filesPlaced(work.placed, work.placedFolders, job.kind == PbFileJob::COPY);
    if (job.kind == PbFileJob::REMOVE && job.from == NULL) {
        // the favourite folders that are deleted
        std::vector<std::string> favs = favorites(), left;
        for (size_t i = 0; i < favs.size(); i++) {
            bool in = false;
            for (size_t k = 0; k < job.items.size(); k++)
                in = in || favs[i] == job.items[k].path || favs[i].compare(0, job.items[k].path.size() + 1, job.items[k].path + "/") == 0;
            if (!in || isFolder(favs[i]))
                left.push_back(favs[i]);
        }
        if (left.size() != favs.size())
            setFavorites(left);
    }
    if (job.from == NULL || (job.kind != PbFileJob::REMOVE && job.to == NULL))
        pbRequestLibraryScan();
    lString32 text = job.kind == PbFileJob::COPY ? tr("Files copied: $1.") : job.kind == PbFileJob::MOVE ? tr("Files moved: $1.")
                                                                                       : tr("Files deleted: $1.");
    text.replaceParam(1, num(work.done));
    if (work.skipped > 0) {
        lString32 left = tr("Left out: $1.");
        left.replaceParam(1, num(work.skipped));
        text << " " << left;
    }
    const bool clean = work.failure == PB_OP_OK;
    if (!clean)
        text << "\n" << jobFailure(work);
    // what was not done stays marked
    if (clean && work.skipped == 0)
        _marks.clear();
    dropJob();
    reread(true);
    notify(clean ? ICON_INFORMATION : ICON_WARNING, text, clean ? 2500 : 7000);
}

/// Files of the reader are somewhere else on the reader, or have a copy there: what the program keeps of
/// them goes along. (The statistics and the position sync know a book by what it holds.)
void PbFileManager::filesPlaced(const std::vector<std::pair<std::string, std::string> > & files,
                                const std::vector<std::pair<std::string, std::string> > & folders, bool copy)
{
    std::vector<std::pair<std::string, std::string> > history(files);
#ifdef CR3_PAGEDOC
    for (size_t i = 0; i < files.size(); i++) {
        PbPageWindow::statePlaced(u32(files[i].first), u32(files[i].second), copy);
        std::string oldBook, newBook;
        if (pbPdfBookPlaced(files[i].first, files[i].second, copy, oldBook, newBook))
            history.push_back(std::make_pair(oldBook, newBook));
    }
#endif
    if (main_win != NULL)
        main_win->historyPlaced(history, copy);
    if (copy || folders.empty())
        return;
    // the favourite folders, and those inside the folders moved
    std::vector<std::string> favs = favorites();
    bool changed = false;
    for (size_t i = 0; i < favs.size(); i++)
        for (size_t k = 0; k < folders.size(); k++) {
            const std::string & from = folders[k].first;
            if (favs[i] == from || favs[i].compare(0, from.size() + 1, from + "/") == 0) {
                favs[i] = folders[k].second + favs[i].substr(from.size());
                changed = true;
                break;
            }
        }
    if (changed)
        setFavorites(favs);
}

/// every file in the folder and below it
static void collectFiles(PbFileSide & side, const std::string & folder, int depth, std::vector<PbSideEntry> & files)
{
    std::vector<PbSideEntry> inside;
    if (depth > PB_OP_MAX_DEPTH || !side.list(folder, inside))
        return;
    for (size_t i = 0; i < inside.size(); i++) {
        if (inside[i].dir)
            collectFiles(side, inside[i].path, depth + 1, files);
        else
            files.push_back(inside[i]);
    }
}

/// a name a server can take: no path
static bool serverName(const std::string & name)
{
    return name.find('/') == std::string::npos && name.find('\\') == std::string::npos && name != "." && name != "..";
}

void PbFileManager::renameTo(const std::string & given)
{
    int index = -1;
    for (int i = 0; i < (int)_entries.size(); i++)
        if (isFile(i) && _entries[i].path == _renamePath)
            index = i;
    if (index < 0) {
        showList(_wm);
        return;
    }
    const Entry e = _entries[index];
    const bool dir = e.type == E_FOLDER || e.type == E_RFOLDER;
    std::string name = given;
    if (!dir) {
        // A name typed without the extension: the file keeps it, or the book would be no book any more.
        const std::string kind = fmFileKind(e.name);
        size_t dot = e.name.rfind('.');
        // "book.fb2.zip" has two of them
        if (dot != std::string::npos && dot > 0 && lowerText(u32(e.name.substr(dot))) == lString32(".zip")) {
            const size_t before = e.name.rfind('.', dot - 1);
            if (before != std::string::npos && before > 0 && !pbBookKindOfName(e.name.substr(0, dot)).empty())
                dot = before;
        }
        if (!kind.empty() && dot != std::string::npos && pbBookKindOfName(name).empty() && fmFileKind(name) != kind)
            name += e.name.substr(dot);
    }
    PbLocalSide reader;
    std::string error;
    bool ok;
    if (_place == PLACE_REMOTE) {
        if (!serverName(name)) {
            showList(_wm);
            notify(ICON_WARNING, tr("A name cannot have \"/\" in it."), 5000);
            return;
        }
        ok = ensureSource(_server);
        if (!ok) {
            error = _emptyText;
            _emptyText.clear();
        } else {
            pbBusyShow();
            // a server may take the place of another file without a word
            PbNetSide side(*_source);
            std::vector<PbSideEntry> there;
            ok = side.list(_remotePath, there);
            for (size_t i = 0; ok && i < there.size(); i++)
                if (there[i].name != e.name && pbFoldName(there[i].name) == pbFoldName(name)) {
                    ok = false;
                    side.error = _("There is already a file or a folder of that name.");
                }
            ok = ok && (name == e.name || side.rename(e.path, dir, _remotePath, name));
            error = side.error;
        }
    } else {
        name = reader.safeName(name);
        PbOpFailure why = PB_OP_OK;
        ok = !holdsOpenBook(e.path) && pbRenameLocal(e.path, name, why);
        if (!ok)
            error = why == PB_OP_NAME_TAKEN ? _("There is already a file or a folder of that name.")
                                            : _("It cannot be renamed.");
    }
    CRLog::info("file manager: %s renamed to %s: %s", e.path.c_str(), name.c_str(), ok ? "yes" : error.c_str());
    if (ok && _place == PLACE_FOLDER && name != e.name) {
        const std::string target = parentOf(e.path) + "/" + name;
        std::vector<std::pair<std::string, std::string> > files, folders;
        std::vector<PbBookFile> gone;
        std::vector<PbSideEntry> inside;
        if (dir) {
            folders.push_back(std::make_pair(e.path, target));
            collectFiles(reader, target, 0, inside);
        } else {
            PbSideEntry one;
            one.path = target;
            one.size = e.size;
            one.mtime = e.mtime;
            inside.push_back(one);
            // the bookmarks of the book as a text
            if (main_win != NULL) {
                const std::string notes = UnicodeToUtf8(main_win->getBookmarkDir()).c_str();
                rename((notes + e.name + ".bmk.txt").c_str(), (notes + name + ".bmk.txt").c_str());
            }
        }
        for (size_t i = 0; i < inside.size(); i++) {
            const std::string old = e.path + inside[i].path.substr(target.size());
            files.push_back(std::make_pair(old, inside[i].path));
            PbBookFile f;
            f.path = old;
            f.size = inside[i].size;
            f.mtime = inside[i].mtime;
            gone.push_back(f);
        }
        pbBookMetaForget(gone);
        filesPlaced(files, folders, false);
        pbRequestLibraryScan();
        _focus = target;
    }
    if (ok)
        _marks.erase(e.path);
    reread();
    if (!ok)
        notify(ICON_WARNING, u32(error), 5000);
}

void PbFileManager::newFolder(const std::string & given)
{
    std::string error, name = given;
    bool ok = false;
    if (_place == PLACE_REMOTE) {
        ok = serverName(name) && ensureSource(_server);
        if (!ok) {
            error = serverName(name) ? _emptyText : _("A name cannot have \"/\" in it.");
            _emptyText.clear();
        } else {
            pbBusyShow();
            ok = _source->makeFolder(_remotePath, name);
            error = _source->error;
        }
        _focus = pbNetJoin(_remotePath, name);
    } else if (_place == PLACE_FOLDER) {
        PbLocalSide reader;
        name = reader.safeName(name);
        ok = reader.makeFolder(_folder, name);
        if (!ok)
            error = access((_folder + "/" + name).c_str(), F_OK) == 0 ? _("There is already a file or a folder of that name.")
                                                                     : _("The folder cannot be made.");
        _focus = _folder + "/" + name;
    }
    CRLog::info("file manager: the folder %s made in %s: %s", name.c_str(),
                _place == PLACE_REMOTE ? _remotePath.c_str() : _folder.c_str(), ok ? "yes" : error.c_str());
    reread();
    if (!ok)
        notify(ICON_WARNING, u32(error), 5000);
}

bool PbFileManager::onCommand(CRGUIWindowManager * wm, int command, int params)
{
    _wm = wm;
    CRLog::trace("PbFileManager::onCommand(%d, %d)", command, params);
    if (command >= PB_FM_CMD_CARD_FIELD_FIRST && command <= PB_FM_CMD_CARD_FIELD_LAST) {
        cardField(command - PB_FM_CMD_CARD_FIELD_FIRST);
        return true;
    }
    if (command >= PB_FM_CMD_ENTRY && command <= PB_FM_CMD_LAST) {
        const int index = command - PB_FM_CMD_ENTRY;
        if (_place == PLACE_FAVORITES && _fromSettings) {
            // the favourites of the settings: a tap takes the folder out of them
            std::vector<std::string> favs = favorites();
            if (index >= 0 && index < (int)_entries.size()) {
                favs.erase(std::remove(favs.begin(), favs.end(), _entries[index].path), favs.end());
                setFavorites(favs);
            }
            goPlace(wm, PLACE_FAVORITES, std::string());
            return true;
        }
        openEntry(wm, index);
        return true;
    }
    switch (command) {
    case PB_FM_CMD_CLOSE:
        _shown = false;
        // (marks set before are not remembered by the person the next time)
        _marks.clear();
        _other.marks.clear();
        writeState();
        pbBookMetaSave();
        clearThumbs();
        if (_fromSettings) {
            _fromSettings = false;
            wm->postCommand(MCMD_SETTINGS, PB_FM_CMD_FAVORITES_EDIT);
        }
        return true;
    case PB_FM_CMD_UP:
        if (_place == PLACE_FOLDER) {
            if (_folder == PB_FM_INTERNAL || _folder == PB_FM_SD || _folder.compare(0, 5, "/mnt/") != 0) {
                goPlace(wm, PLACE_ROOT, std::string());
            } else {
                // the screen of the folder come from
                const std::string from = _folder;
                _focus = from;
                goPlace(wm, PLACE_FOLDER, parentOf(from));
            }
        } else if (_place == PLACE_REMOTE && _remotePath != "/" && !_remotePath.empty()) {
            // the folder of the server one level up, at the screen of the folder come from
            const std::string from = _remotePath;
            _focus = from;
            goPlace(wm, PLACE_REMOTE, pbNetParent(from));
        } else if (_place == PLACE_SEARCH && !_folder.empty()) {
            goPlace(wm, PLACE_FOLDER, _folder);
        } else if (_place == PLACE_ROOT) {
            return onCommand(wm, PB_FM_CMD_CLOSE, 0);
        } else {
            goPlace(wm, PLACE_ROOT, std::string());
        }
        return true;
    case PB_FM_CMD_PREV:
        if (_screen > 0)
            _screen--;
        showList(wm);
        return true;
    case PB_FM_CMD_NEXT:
        if (_rows > 0 && (_screen + 1) * _rows < (int)_entries.size())
            _screen++;
        showList(wm);
        return true;
    case PB_FM_CMD_SHOW:
        showList(wm);
        return true;
    case PB_FM_CMD_ROOT:
        goPlace(wm, PLACE_ROOT, std::string());
        return true;
    case PB_FM_CMD_OPEN:
        openEntry(wm, params);
        return true;
    case PB_FM_CMD_INFO:
        showList(wm);
        showInfo(params);
        return true;
    case PB_FM_CMD_DELETE:
        startJob(PbFileJob::REMOVE, params);
        return true;
    case PB_FM_CMD_COPY:
        startJob(PbFileJob::COPY, params);
        return true;
    case PB_FM_CMD_MOVE:
        startJob(PbFileJob::MOVE, params);
        return true;
    case PB_FM_CMD_RENAME:
        if (!isFile(params)) {
            showList(wm);
            return true;
        }
        _renamePath = _entries[params].path;
        typeText(TYPE_RENAME, _("New name"), _entries[params].name);
        return true;
    case PB_FM_CMD_PANEL:
        switchPanel();
        return true;
    case PB_FM_CMD_MARK:
        if (isFile(params)) {
            const std::string path = _entries[params].path;
            if (_marks.erase(path) == 0)
                _marks.insert(path);
            _focus = path;
        }
        showList(wm);
        return true;
    case PB_FM_CMD_MARK_ALL:
        for (int i = 0; i < (int)_entries.size(); i++)
            if (isFile(i))
                _marks.insert(_entries[i].path);
        showList(wm);
        return true;
    case PB_FM_CMD_MARK_NONE:
        _marks.clear();
        showList(wm);
        return true;
    case PB_FM_CMD_FAVORITE_ADD:
    case PB_FM_CMD_FAVORITE_REMOVE:
        if (params >= 0 && params < (int)_entries.size()) {
            std::vector<std::string> favs = favorites();
            const std::string path = _entries[params].path;
            favs.erase(std::remove(favs.begin(), favs.end(), path), favs.end());
            if (command == PB_FM_CMD_FAVORITE_ADD)
                favs.push_back(path);
            setFavorites(favs);
            CRLog::info("file manager: %s %s the favourite folders", path.c_str(),
                        command == PB_FM_CMD_FAVORITE_ADD ? "added to" : "removed from");
            if (_place == PLACE_ROOT) {
                goPlace(wm, PLACE_ROOT, std::string());
                return true;
            }
        }
        showList(wm);
        return true;
    case PB_FM_CMD_FAVORITES_EDIT:
        _fromSettings = true;
        goPlace(wm, PLACE_FAVORITES, std::string());
        return true;
    case PB_FM_CMD_HOME:
        goPlace(wm, PLACE_ROOT, std::string());
        return true;
    case PB_FM_CMD_DOWNLOAD:
        // the list under the progress of the download
        showList(wm);
        downloadEntry(params, false);
        return true;
    case PB_FM_CMD_UPLOAD_TO:
        showList(wm);
        uploadBook(_uploadIndex, params);
        return true;
    case PB_FM_CMD_FIND:
        _findIn = _place == PLACE_FOLDER || _place == PLACE_SEARCH ? _folder : std::string();
        typeText(TYPE_SEARCH, _("Find a book"), _findWords);
        return true;
    case PB_FM_CMD_TO_FOLDER:
        if (params >= 0 && params < (int)_entries.size()) {
            const std::string path = fileOf(_entries[params].path);
            if (isFolder(parentOf(path))) {
                _focus = path;
                goPlace(wm, PLACE_FOLDER, parentOf(path));
                return true;
            }
        }
        showList(wm);
        return true;
#ifdef CR3_PAGEDOC
    case PB_FM_CMD_UNLIST:
        if (params >= 0 && params < (int)_entries.size()) {
            if (pbRecentTakeOut(u32(_entries[params].path)))
                _entries.erase(_entries.begin() + params);
            else
                pbMessageLater(ICON_WARNING, "CoolReader", _("The file cannot be written."), 4000);
            clearThumbs();
        }
        showList(wm);
        return true;
#endif
    case PB_FM_CMD_NEW_FOLDER:
        typeText(TYPE_NEW_FOLDER, _("Name of the new folder"), std::string());
        return true;
    case PB_FM_CMD_SERVER_ADD: {
        std::vector<PbNetServer> servers = fmServers();
        if ((int)servers.size() >= PB_NET_MAX_SERVERS || params < 0 || params >= PB_NET_KINDS) {
            goPlace(wm, PLACE_ROOT, std::string());
            notify(ICON_INFORMATION, tr("The list is full. Take a network folder out of it first."), 4000);
            return true;
        }
        PbNetServer s;
        s.kind = params;
        servers.push_back(s);
        fmServersSave(servers);
        _cardServer = (int)servers.size() - 1;
        CRLog::info("file manager: a network folder of the kind %s added", pbNetKindName(params));
        showCard(wm);
        return true;
    }
    case PB_FM_CMD_SERVER_EDIT:
        if (params >= 0 && params < (int)_entries.size() && _entries[params].type == E_SERVER)
            _cardServer = _entries[params].server;
        showCard(wm);
        return true;
    case PB_FM_CMD_SERVER_DELETE: {
        std::vector<PbNetServer> servers = fmServers();
        goPlace(wm, PLACE_ROOT, std::string());
        if (_cardServer >= 0 && _cardServer < (int)servers.size()) {
            _askName = fmServerName(servers[_cardServer]);
            askLater(ASK_SERVER_DELETE, _cardServer);
        }
        return true;
    }
    case PB_FM_CMD_CARD:
        showCard(wm);
        return true;
    case PB_FM_CMD_CARD_ACTIVE: {
        std::vector<PbNetServer> servers = fmServers();
        if (_cardServer >= 0 && _cardServer < (int)servers.size()) {
            servers[_cardServer].active = !servers[_cardServer].active;
            fmServersSave(servers);
            dropSources();
        }
        showCard(wm);
        return true;
    }
    case PB_FM_CMD_CARD_CHECK: {
        showCard(wm);
        if (!ensureSource(_cardServer)) {
            notify(ICON_WARNING, u32(_emptyText), 5000);
            _emptyText.clear();
            return true;
        }
        pbBusyShow();
        std::vector<PbNetEntry> list;
        const long long t = nowMs();
        const bool ok = _source->list("/", list);
        CRLog::info("file manager: the connection to the server %d checked: %s, %lld ms", _cardServer,
                    ok ? "works" : "fails", nowMs() - t);
        const std::string error = ok ? std::string() : _source->error;
        showCard(wm);
        if (ok) {
            lString32 text(_("The connection works. In the folder: $1."));
            text.replaceParam(1, num((long long)list.size()));
            notify(ICON_INFORMATION, text, 4000);
        } else {
            notify(ICON_WARNING, u32(error), 6000);
        }
        return true;
    }
    case PB_FM_CMD_CARD_OPEN:
        if (_server != _cardServer)
            dropSource();
        _server = _cardServer;
        goPlace(wm, PLACE_REMOTE, "/");
        return true;
    case PB_FM_CMD_DOWNLOAD_DIR:
        typeText(TYPE_DOWNLOAD_DIR, _("Folder for the downloaded books"), downloadDir());
        return true;
    case PB_FM_CMD_TYPED:
        keyboardDone(params != 0);
        return true;
    }
    return false;
}
