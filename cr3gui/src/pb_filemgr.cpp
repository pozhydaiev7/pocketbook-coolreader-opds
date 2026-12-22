/*
 * The file manager of CoolReader on PocketBook. See pb_filemgr.h.
 */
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
#include "pb_wifitransfer.h"
#include "pb_debug.h"

extern V3DocViewWin * main_win;

using namespace opdsui;

#define PB_FM_STATE_FILE STATEPATH "/cr3/manager.state"
#define PB_FM_INTERNAL   "/mnt/ext1"
#define PB_FM_SD         "/mnt/ext2"
/// the most rows a folder shows (an index of a command has room for 3999)
#define PB_FM_MAX_ENTRIES 3999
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
    pbFirmwareMenuClosed(index);
    PbFileManager::instance().contextChosen(index);
}

void fmDeleteAnswered(int button)
{
    PbFileManager::instance().deleteAnswered(button);
}

void fmAskDeleteTimer()
{
    PbFileManager::instance().askDeleteNow();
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
    pbFirmwareMenuClosed(index);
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
        return true;
    int percent = (int)(now * 100.0 / total);
    if (percent > 100)
        percent = 100;
    if (percent >= p->percent + 5 || (percent == 100 && p->percent != 100)) {
        p->percent = percent;
        UpdateProgressbar(p->text.c_str(), percent);
    }
    return true;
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
    virtual ~FmCard()
    {
        if (fmCard == this)
            fmCard = NULL;
    }
    static FmCard * fmCard;
};
FmCard * FmCard::fmCard = NULL;

/// a row of the manager: drawn from the row of the place it shows
class FmItem : public OpdsItem
{
public:
    int index;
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

    FmMenu(CRGUIWindowManager * wm, const lString32 & caption, lvRect & rc)
        : OpdsMenu(wm, caption, rc, true), thumbs(NULL), coverHeight(0), coverWidth(0)
    {
        smallFont = fontMan->GetFont(pbScaledSize(19), 400, false, css_ff_sans_serif, lString8("Liberation Sans"));
        setPageCommands(PB_FM_CMD_PREV, PB_FM_CMD_NEXT);
        setCloseCommand(PB_FM_CMD_UP);
        fmMenu = this;
    }
    virtual ~FmMenu()
    {
        if (fmMenu == this)
            fmMenu = NULL;
    }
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
        // a long tap on the arrow of the title: back to the book from any depth
        if (command == DCMD_BUTTON_PRESSED_LONG && params == BTN_CLOSE) {
            closeMenu(PB_FM_CMD_CLOSE);
            return true;
        }
        return OpdsMenu::onCommand(command, params);
    }
};

/// a folder: the back, a tab at the left of its top, the front, in lines of the colour
static void drawFolderIcon(LVDrawBuf & buf, const lvRect & box, lUInt32 color)
{
    int w = box.width() * 9 / 10;
    int h = w * 3 / 4;
    if (h > box.height() * 9 / 10) {
        h = box.height() * 9 / 10;
        w = h * 4 / 3;
    }
    const int x = box.left + (box.width() - w) / 2;
    const int y = box.top + (box.height() - h) / 2;
    int t = w / 18;
    if (t < 1)
        t = 1;
    const int tabH = h / 6, tabW = w * 2 / 5;
    // the inside of the front a light gray, so that the folder reads as one at a glance
    buf.FillRect(x + t, y + tabH + t, x + w - t, y + h - t, 0xE0E0E0);
    // the tab
    buf.FillRect(x, y, x + tabW, y + t, color);
    buf.FillRect(x, y, x + t, y + tabH, color);
    buf.FillRect(x + tabW - t, y, x + tabW, y + tabH, color);
    // the body
    buf.FillRect(x, y + tabH, x + w, y + tabH + t, color);
    buf.FillRect(x, y + tabH, x + t, y + h, color);
    buf.FillRect(x + w - t, y + tabH, x + w, y + h, color);
    buf.FillRect(x, y + h - t, x + w, y + h, color);
    // the line of the open front
    buf.FillRect(x, y + tabH + h / 5, x + w, y + tabH + h / 5 + t, color);
}

/// a book without a cover: a plate with its kind ("FB2", "PDF"), or a few lines (the books read last)
static void drawPlate(LVDrawBuf & buf, const lvRect & box, const lString32 & kind, LVFontRef font, lUInt32 color)
{
    int t = box.width() / 30;
    if (t < 1)
        t = 1;
    buf.FillRect(box.left, box.top, box.right, box.top + t, color);
    buf.FillRect(box.left, box.bottom - t, box.right, box.bottom, color);
    buf.FillRect(box.left, box.top, box.left + t, box.bottom, color);
    buf.FillRect(box.right - t, box.top, box.right, box.bottom, color);
    // the spine of the book
    buf.FillRect(box.left + box.width() / 8, box.top, box.left + box.width() / 8 + t, box.bottom, color);
    if (kind.empty()) {
        const int x0 = box.left + box.width() / 4, x1 = box.right - box.width() / 8;
        for (int i = 1; i <= 3; i++) {
            const int y = box.top + box.height() * i / 5;
            buf.FillRect(x0, y, x1, y + t, color);
        }
        return;
    }
    lString32 k = fitText(font, kind, box.width() * 3 / 4);
    const int x = box.left + box.width() / 8 + (box.width() * 7 / 8 - textWidth(font, k)) / 2;
    font->DrawTextString(&buf, x, box.top + (box.height() - font->getHeight()) / 2, k.c_str(), k.length(), U'?',
                         NULL, false, 0);
}

/// the first screen: a house
static void drawHomeIcon(LVDrawBuf & buf, const lvRect & box, lUInt32 color)
{
    int w = box.width() * 8 / 10;
    if (w > box.height() * 8 / 10)
        w = box.height() * 8 / 10;
    const int x = box.left + (box.width() - w) / 2;
    const int y = box.top + (box.height() - w) / 2;
    int t = w / 16;
    if (t < 1)
        t = 1;
    // the roof: two slopes from the top to the corners of the walls
    const int roof = w * 2 / 5;
    for (int i = 0; i <= roof; i++) {
        const int dx = i * (w / 2) / (roof > 0 ? roof : 1);
        buf.FillRect(x + w / 2 - dx - t, y + i, x + w / 2 - dx + t, y + i + 1, color);
        buf.FillRect(x + w / 2 + dx - t, y + i, x + w / 2 + dx + t, y + i + 1, color);
    }
    // the walls and the floor
    const int left = x + w / 8, right = x + w - w / 8, top = y + roof, bottom = y + w;
    buf.FillRect(left, top, left + t, bottom, color);
    buf.FillRect(right - t, top, right, bottom, color);
    buf.FillRect(left, bottom - t, right, bottom, color);
    // the door
    const int dl = x + w / 2 - w / 8, dr = x + w / 2 + w / 8, dt = bottom - w * 3 / 10;
    buf.FillRect(dl, dt, dl + t, bottom, color);
    buf.FillRect(dr - t, dt, dr, bottom, color);
    buf.FillRect(dl, dt, dr, dt + t, color);
}

/// "Add a network folder": a plus
static void drawPlusIcon(LVDrawBuf & buf, const lvRect & box, lUInt32 color)
{
    int w = box.width() < box.height() ? box.width() : box.height();
    w = w * 6 / 10;
    const int x = box.left + (box.width() - w) / 2, y = box.top + (box.height() - w) / 2;
    int t = w / 8;
    if (t < 2)
        t = 2;
    buf.FillRect(x + (w - t) / 2, y, x + (w + t) / 2, y + w, color);
    buf.FillRect(x, y + (w - t) / 2, x + w, y + (w + t) / 2, color);
}

/// a network server: a folder with its kind written on the front
static void drawServerIcon(LVDrawBuf & buf, const lvRect & box, const lString32 & kind, LVFontRef font, lUInt32 color)
{
    drawFolderIcon(buf, box, color);
    lString32 k = fitText(font, kind, box.width() * 8 / 10);
    const int x = box.left + (box.width() - textWidth(font, k)) / 2;
    const int y = box.top + box.height() / 2 + (box.height() / 3 - font->getHeight()) / 2;
    font->DrawTextString(&buf, x, y, k.c_str(), k.length(), U'?', NULL, false, 0);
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
    const lUInt32 color = skin->getTextColor();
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
    // the title of the row: what the book names, else the name of its file
    lString32 title = isBook && !e.title.empty() ? e.title : u32(e.name);
    // the picture of a row that is not a book of the reader
    auto icon = [&](const lvRect & box) {
        switch (e.type) {
        case PbFileManager::E_RECENT:
            drawPlate(buf, box, lString32(), xf, color);
            break;
        case PbFileManager::E_HOME:
            drawHomeIcon(buf, box, color);
            break;
        case PbFileManager::E_ADD_SERVER:
            drawPlusIcon(buf, box, color);
            break;
        case PbFileManager::E_SERVER:
            drawServerIcon(buf, box, u32(e.kind), xf, color);
            break;
        case PbFileManager::E_RFILE:
            drawPlate(buf, box, u32(e.kind), xf, color);
            break;
        default:
            drawFolderIcon(buf, box, color);
            break;
        }
    };

    if (menu->coverHeight == 0) {
        // one line a row: the title, and the kind and what was read at the right
        lString32 aside;
        if (isBook) {
            aside = u32(e.kind);
            if (e.percent >= 0) {
                if (!aside.empty())
                    aside << "  ";
                aside << num(e.percent / 100) << "%";
            }
        } else if (e.type == PbFileManager::E_FOLDER && e.books > 0) {
            aside = num(e.books);
        } else if (e.type == PbFileManager::E_RFILE) {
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
        } else {
            drawPlate(buf, box, u32(e.kind), xf, color);
        }
    } else {
        icon(box);
    }

    // the lines of text at the right of it
    lvRect tr = r;
    tr.left = box.right + pad * 2;
    // a line: its text, its font, gray (the series and the small line of the details)
    struct Line {
        lString32 text;
        LVFontRef font;
        bool gray;
        Line(const lString32 & t, LVFontRef f, bool g) : text(t), font(f), gray(g) {}
    };
    std::vector<Line> lines;
    lines.push_back(Line(title, tf, false));
    if (isBook) {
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
        if (e.mtime > 0)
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
        } else if (e.type == PbFileManager::E_RFILE) {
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
        lString32 t = fitText(f, lines[i].text, tr.width());
        f->DrawTextString(&buf, tr.left, y, t.c_str(), t.length(), U'?', NULL, false, 0);
        buf.SetTextColor(old);
        y += f->getHeight() + gap;
    }
    buf.SetClipRect(&oldClip);
}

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
    : _place(PLACE_ROOT), _screen(0), _rows(0), _menuIndex(-1), _deleteIndex(-1), _shown(false),
      _fromSettings(false), _hold(false), _wm(NULL), _server(-1), _remotePath("/"), _source(NULL),
      _sourceServer(-1), _cardServer(-1), _cardField(-1), _typing(TYPE_NONE), _ask(ASK_NONE), _askIndex(-1),
      _askDir(false), _uploadIndex(-1)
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

/// the state of the manager for a start from the item of the Applications screen: whether the
/// program was left in it, and where
void PbFileManager::writeState()
{
    // written when it has changed: a turn of the screens of a list writes nothing
    // a network folder is not opened again at a start: the first screen is (Wi-Fi is not turned on
    // by a start of the program)
    char head[48];
    snprintf(head, sizeof(head), "open=%d\nplace=%d\nfolder=", _shown ? 1 : 0,
             (int)(_place == PLACE_REMOTE ? PLACE_ROOT : _place));
    const std::string text = std::string(head) + (_place == PLACE_REMOTE ? std::string() : _folder) + "\n";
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

static bool readState(bool & open, int & place, std::string & folder)
{
    FILE * f = fopen(PB_FM_STATE_FILE, "rb");
    if (f == NULL)
        return false;
    char line[2048];
    open = false;
    place = 0;
    folder.clear();
    while (fgets(line, sizeof(line), f) != NULL) {
        std::string s(line);
        while (!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == '\r'))
            s.resize(s.size() - 1);
        if (s.compare(0, 5, "open=") == 0)
            open = s.substr(5) == "1";
        else if (s.compare(0, 6, "place=") == 0)
            place = atoi(s.c_str() + 6);
        else if (s.compare(0, 7, "folder=") == 0)
            folder = s.substr(7);
    }
    fclose(f);
    // a place the manager does not know (a file of another version, a damaged one): the first screen
    if (place < 0 || place > 3) {
        place = 0;
        folder.clear();
    }
    return true;
}

std::string PbFileManager::rootOf(const std::string & folder)
{
    if (folder.compare(0, strlen(PB_FM_SD), PB_FM_SD) == 0)
        return PB_FM_SD;
    return PB_FM_INTERNAL;
}

lString32 PbFileManager::caption()
{
    switch (_place) {
    case PLACE_RECENT:
        return tr("Recent books");
    case PLACE_FAVORITES:
        return tr("Favourite folders");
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
    bool open = false;
    int place = 0;
    std::string folder;
    if (readState(open, place, folder) && (place != PLACE_FOLDER || isFolder(folder)) && place != PLACE_FAVORITES) {
        goPlace(wm, (Place)place, folder);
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
    bool open = false;
    int place = 0;
    std::string folder;
    const bool known = readState(open, place, folder);
    CRLog::info("file manager: a start without a book, start setting %d, the manager was %s", start,
                known && open ? "on the screen" : "not on the screen");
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
        if (known && open && place != PLACE_FAVORITES) {
            if (place == PLACE_FOLDER && !isFolder(folder))
                goPlace(wm, PLACE_ROOT, std::string());
            else
                goPlace(wm, (Place)place, folder);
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
    bool open = false;
    int place = 0;
    std::string folder;
    if (readState(open, place, folder) && open) {
        _place = (Place)place;
        _folder = folder;
        _shown = false;
        writeState();
    }
}

void PbFileManager::goPlace(CRGUIWindowManager * wm, Place place, const std::string & folder, int screen)
{
    const long long t = nowMs();
    _wm = wm;
    _place = place;
    _folder = folder;
    _screen = screen;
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
    if (place != PLACE_ROOT && !(place == PLACE_FAVORITES && _fromSettings))
        insertHome();
    CRLog::info("file manager: place %d %s read, %d rows, %lld ms", (int)place, folder.c_str(), (int)_entries.size(),
                nowMs() - t);
    showList(wm);
    pbLogStep("file manager: a place shown");
    // the error of a server: in the list, and said once
    if (!_emptyText.empty())
        notify(ICON_WARNING, u32(_emptyText), 5000);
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
        for (int i = 0; i < files.length(); i++)
            if (LVFileExists(u32(fileOf(UnicodeToUtf8(files[i]->getFilePathName()).c_str()))))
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
    delete _source;
    _source = NULL;
    _sourceServer = -1;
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
    ShowHourglassForce();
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
    OpenProgressbar(ICON_INFORMATION, _("Downloading"), progress.text.c_str(), 0, NULL);
    const std::string part = target + ".part";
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
    OpenProgressbar(ICON_INFORMATION, _("Sending"), progress.text.c_str(), 0, NULL);
    const long long t = nowMs();
    const bool ok = _source->upload(file, folder, nameOf(file), fmProgress, &progress);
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
    case ASK_REMOTE_DELETE:
        text = _askDir ? tr("Delete the folder \"$1\" on the server? Some servers delete only an empty folder.")
                       : tr("Delete the file \"$1\" on the server?");
        break;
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
    if (button != 1) {
        SetWeakTimer("CR3FmScan", fmScanTimer, 300);
        return;
    }
    switch (ask) {
    case ASK_REMOTE_DELETE: {
        if (!ensureSource(_server)) {
            notify(ICON_WARNING, u32(_emptyText), 5000);
            _emptyText.clear();
            return;
        }
        ShowHourglassForce();
        const bool ok = _source->remove(_askPath, _askDir);
        CRLog::info("file manager: %s on the server %s", _askPath.c_str(), ok ? "deleted" : "not deleted");
        const std::string error = ok ? std::string() : _source->error;
        goPlace(_wm, PLACE_REMOTE, _remotePath, _screen);
        if (!ok)
            notify(ICON_WARNING, u32(error), 5000);
        return;
    }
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
        dropSource();
        _server = -1;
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
    kinds[n].type = ITEM_HEADER;
    kinds[n].text = (char *)_("Add a network folder");
    n++;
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
    OpenMenu(kinds, 1, ScreenWidth() / 4, ScreenHeight() / 3, fmKindChosen);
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
            dropSource();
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
        if (!ensureSource(_server)) {
            showList(_wm);
            notify(ICON_WARNING, u32(_emptyText), 5000);
            _emptyText.clear();
            return;
        }
        ShowHourglassForce();
        const bool ok = _source->makeFolder(_remotePath, value);
        CRLog::info("file manager: a folder made on the server in %s: %s", _remotePath.c_str(), ok ? "yes" : "no");
        const std::string error = ok ? std::string() : _source->error;
        goPlace(_wm, PLACE_REMOTE, _remotePath, _screen);
        if (!ok)
            notify(ICON_WARNING, u32(error), 5000);
        return;
    }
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
        if (pos == NULL)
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
    for (int i = 0; i < files.length() && (int)_entries.size() < PB_FM_MAX_ENTRIES; i++) {
        CRFileHistRecord * rec = files[i];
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

void PbFileManager::readFolder()
{
    DIR * dir = opendir(_folder.c_str());
    if (dir == NULL) {
        CRLog::error("file manager: cannot read the folder %s", _folder.c_str());
        return;
    }
    const bool hidden = hiddenShown();
    const bool hideEmpty = prop(PROP_FM_HIDE_EMPTY, 0) != 0;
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
            if (e.kind.empty())
                continue;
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
                ShowHourglassForce();
            int done = 0;
            for (size_t i = 0; i < _entries.size(); i++) {
                Entry & e = _entries[i];
                if (e.type != E_BOOK || e.metaRead)
                    continue;
                if (nowMs() - t > PB_FM_SORT_READ_MS)
                    break;
                done++;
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

void PbFileManager::showList(CRGUIWindowManager * wm)
{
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
    const bool covers = prop(PROP_FM_COVERS, 1) != 0;
    const int coverSize = prop(PROP_FM_COVER_SIZE, 1);
    const int pad = menu->subFont->getHeight() / 3;
    const int gap = menu->subFont->getHeight() / 8;
    int rowHeight;
    if (simple && _place != PLACE_ROOT) {
        rowHeight = menu->titleFont->getHeight() + 2 * pad + menu->subFont->getHeight() / 2;
    } else if (_place == PLACE_ROOT || _place == PLACE_FAVORITES || _place == PLACE_REMOTE) {
        const int text = menu->titleFont->getHeight() + gap + menu->subFont->getHeight() + gap +
                         menu->smallFont->getHeight();
        menu->coverHeight = text;
        menu->coverWidth = text * 4 / 5;
        rowHeight = text + 2 * pad;
    } else {
        const int text = menu->titleFont->getHeight() + 2 * (gap + menu->subFont->getHeight()) + gap +
                         menu->smallFont->getHeight();
        int cover = text;
        if (covers)
            cover = coverSize == 0 ? text : (coverSize == 2 ? text * 5 / 3 : text * 4 / 3);
        menu->coverHeight = cover;
        menu->coverWidth = cover * 2 / 3;
        rowHeight = cover + 2 * pad;
    }
    _rows = menu->setupRowsOfHeight(rowHeight);
    const int total = (int)_entries.size();
    // the screen of the row asked for (one level up: the folder come from)
    if (!_focus.empty()) {
        for (int i = 0; i < total; i++)
            if (_entries[i].path == _focus) {
                _screen = i / _rows;
                break;
            }
        _focus.clear();
    }
    int screens = total > 0 ? (total + _rows - 1) / _rows : 1;
    if (_screen >= screens)
        _screen = screens - 1;
    if (_screen < 0)
        _screen = 0;
    menu->setScreens(_screen, screens);
    if (_place == PLACE_FAVORITES && _fromSettings)
        menu->setCloseCommand(PB_FM_CMD_CLOSE);
    const int first = _screen * _rows;
    // the pictures of the covers of the other screens are let go: a picture is up to 300 KB, and
    // a folder of a thousand books turned through kept them all
    for (std::map<int, LVColorDrawBuf *>::iterator it = fmThumbs.begin(); it != fmThumbs.end();) {
        if (it->first < first || it->first >= first + _rows) {
            delete it->second;
            fmThumbs.erase(it++);
        } else {
            ++it;
        }
    }
    for (int i = first; i < first + _rows && i < total; i++)
        menu->addItem(new FmItem(menu, PB_FM_CMD_ENTRY + i, i, u32(_entries[i].name)));
    // the rows of the place without the row of the first screen
    const int real = total > 0 && _entries[0].type == E_HOME ? total - 1 : total;
    if (real == 0) {
        OpdsItem * empty = new OpdsItem(menu, 0, lString32(), lString32(), OpdsItem::TEXT);
        if (!_emptyText.empty())
            empty->first.text = u32(_emptyText);
        else if (_place == PLACE_FAVORITES)
            empty->first.text = tr("No favourite folders. A long tap on a folder adds it.");
        else if (_place == PLACE_REMOTE)
            empty->first.text = tr("The folder is empty.");
        else
            empty->first.text = tr("No books here.");
        empty->first.font = menu->subFont;
        menu->addItem(empty);
    }
    activate(wm, menu);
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
    case E_HOME:
        goPlace(wm, PLACE_ROOT, std::string());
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
    // the items: 1 open, 2 information, 3 delete, 4 and 5 the favourites, 6 cancel, 7 send to a
    // network folder (its submenu: 100 + the server), 8 the card of a server, 9 a server out of
    // the list, 10 download, 11 delete on the server, 12 a new folder on the server
    static imenu context[10];
    static imenu servers[PB_NET_MAX_SERVERS + 1];
    static std::string serverNames[PB_NET_MAX_SERVERS];
    memset(context, 0, sizeof(context));
    memset(servers, 0, sizeof(servers));
    int n = 0;
    std::vector<std::string> favs = favorites();
    const bool favorite = std::find(favs.begin(), favs.end(), e.path) != favs.end();
    if (e.type == E_RFILE) {
        context[n].type = ITEM_ACTIVE; context[n].index = 10; context[n].text = (char *)_("Download"); n++;
    } else {
        context[n].type = ITEM_ACTIVE; context[n].index = 1; context[n].text = (char *)_("Open"); n++;
    }
    if (e.type == E_BOOK) {
        context[n].type = ITEM_ACTIVE; context[n].index = 2; context[n].text = (char *)_("Book information"); n++;
        const bool open = main_win != NULL && u32(e.path) == pbCurrentBookFile();
        context[n].type = open || e.path.find("@/") != std::string::npos ? ITEM_INACTIVE : ITEM_ACTIVE;
        context[n].index = 3; context[n].text = (char *)_("Delete the book"); n++;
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
        context[n].type = ITEM_ACTIVE;
        context[n].index = favorite ? 5 : 4;
        context[n].text = (char *)(favorite ? _("Remove from favourites") : _("Add to favourites"));
        n++;
    } else if (e.type == E_SERVER) {
        context[n].type = ITEM_ACTIVE; context[n].index = 8; context[n].text = (char *)_("Settings of the folder"); n++;
        context[n].type = ITEM_ACTIVE; context[n].index = 9; context[n].text = (char *)_("Take out of the list"); n++;
    } else if (e.type == E_RFILE || e.type == E_RFOLDER) {
        context[n].type = ITEM_ACTIVE; context[n].index = 11; context[n].text = (char *)_("Delete on the server"); n++;
        context[n].type = ITEM_ACTIVE; context[n].index = 12; context[n].text = (char *)_("New folder here"); n++;
    }
    // the menu left without a choice (the owner: a tap beside the menu is not seen as a way out)
    context[n].type = ITEM_ACTIVE; context[n].index = 6; context[n].text = (char *)_("Cancel"); n++;
    context[n].type = 0;
    // the rows are not drawn again under the menu
    _hold = true;
    OpenMenu(context, 1, ScreenWidth() / 4, fmMenu->selectedRowTop(), fmContextChosen);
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
    case 11: command = PB_FM_CMD_REMOTE_DELETE; break;
    case 12: command = PB_FM_CMD_NEW_FOLDER; break;
    default:
        if (index >= 100 && index < 100 + PB_NET_MAX_SERVERS) {
            command = PB_FM_CMD_UPLOAD_TO;
            param = index - 100;
            _uploadIndex = _menuIndex;
        }
        break;
    }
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
    pbMessageLater(ICON_INFORMATION, _("Book information"), UnicodeToUtf8(text).c_str(), 15000);
    SetWeakTimer("CR3FmResume", fmResumeTimer, 15500);
}

void PbFileManager::askDeleteNow()
{
    const int index = _deleteIndex;
    if (index < 0 || index >= (int)_entries.size() || _entries[index].type != E_BOOK)
        return;
    const Entry & e = _entries[index];
    lString32 text(_("Delete the book \"$1\"? Its file is removed from the reader."));
    text.replaceParam(1, e.title.empty() ? u32(e.name) : e.title);
    lString8 text8 = UnicodeToUtf8(text);
    pbQuestion(ICON_QUESTION, "CoolReader", text8.c_str(), _("Yes"), _("No"), fmDeleteAnswered);
}

void PbFileManager::deleteAnswered(int button)
{
    _hold = false;
    if (_wm == NULL)
        return;
    CRLog::info("file manager: the question of the deletion answered %s", button == 1 ? "yes" : "no");
    if (button != 1) {
        // "No": the list is on the screen as it was, the reading of its rows goes on
        SetWeakTimer("CR3FmScan", fmScanTimer, 300);
        return;
    }
    // Done here, not posted: a command posted while the list is open goes to the list, which does
    // not know it ("CRMenu::onCommand() - unsupported command 60009" in the log of the owner's
    // reader: "Yes" deleted nothing). The new list closes the one that is open (showList).
    onCommand(_wm, PB_FM_CMD_DELETE_APPLY, _deleteIndex);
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
        // the list first, then the question over it (a question is closed when the screen is drawn)
        showList(wm);
        _deleteIndex = params;
        // the rows are not drawn again until the question is answered
        _hold = true;
        SetWeakTimer("CR3FmDelete", fmAskDeleteTimer, 300);
        return true;
    case PB_FM_CMD_DELETE_APPLY:
        if (params >= 0 && params < (int)_entries.size() && _entries[params].type == E_BOOK) {
            const std::string path = _entries[params].path;
            if (unlink(path.c_str()) == 0) {
                CRLog::info("file manager: the book %s is deleted", path.c_str());
                pbBookMetaForget(path, _entries[params].size, _entries[params].mtime);
                pbRequestLibraryScan();
            } else {
                CRLog::error("file manager: the book %s is not deleted", path.c_str());
                pbMessageLater(ICON_WARNING, "CoolReader", _("The book could not be deleted."), 3000);
            }
            // the same screen of the list (the last one, when that screen is gone)
            goPlace(wm, _place, _folder, _screen);
            return true;
        }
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
    case PB_FM_CMD_REMOTE_DELETE:
        showList(wm);
        if (params >= 0 && params < (int)_entries.size() &&
            (_entries[params].type == E_RFILE || _entries[params].type == E_RFOLDER)) {
            _askName = _entries[params].name;
            _askPath = _entries[params].path;
            _askDir = _entries[params].type == E_RFOLDER;
            askLater(ASK_REMOTE_DELETE, params);
        }
        return true;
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
            dropSource();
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
        ShowHourglassForce();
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
