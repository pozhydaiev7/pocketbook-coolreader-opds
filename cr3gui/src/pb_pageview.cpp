/*
 * The picture mode: a PDF or DjVu file shown page by page as it is. See pb_pageview.h.
 *
 * Speed: a frame is drawn by the library into a gray buffer of the size of the window and copied
 * to the canvas; while it is read, the next frame in the direction of the last page turn is drawn
 * into a second buffer by a thread, so a page turn only swaps the two. The list screens are the touch lists
 * of the OPDS catalog (opds/opdsmenu.h).
 */
#include "pb_popup.h"
#include "pb_pageview.h"
#include <inkview.h>
#include <crengine.h>
#include <cri18n.h>
#include <algorithm>
#include <dirent.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include "cr3pocketbook.h"
#include "mainwnd.h"
#include "settings.h"
#include "pb_toc.h"
#include "pb_toclist.h"
#include "pb_statsview.h"
#include "opdsmenu.h"
#include "pb_panel.h"
#include "pb_pdfbook.h"
#include "pb_cores.h"
#include "pb_bookmaker.h"
#include "pb_kosync.h"
#include "pb_pagesearch.h"
#include "pb_searchlist.h"
#include "pb_marknames.h"
#include "pb_pagecommon.h"
#include "viewdlg.h"
#include "pb_fileutil.h"
#include "pb_uitext.h"
#include "pb_ribbon.h"
#include "pb_returnbar.h"

extern V3DocViewWin * main_win;
// mainwnd.cpp: a row of the table of "Book info"
void addPropLine( lString8 & buf, const char * description, const lString32 & value );
void addInfoSection( lString8 & buf, lString8 data, const char * caption );
using namespace opdsui;

PbPageWindow * PbPageWindow::instance = NULL;
static void workPassed();

namespace {

const float PI_F = 3.14159265358979f;
// where the state of the files and the documents taken out of archives are kept
const char * const PAGES_DIR = STATEPATH "/cr3/pages";

// The name of a bookmark being typed (PbPageWindow::markCommand): the page of the bookmark that is
// named, or the place of the list a new bookmark is being set in (markNameNew); the mode the list
// was in, for the list shown again; the text of the keyboard.
int markNamePage = -1;
int markNamePlace = -1;
bool markNameNew = false;
bool markNameGoMode = true;
char markNameText[PB_MARK_NAME_MAX + 8];

// The keyboard gives the text typed, or no text at all (NULL) when it was left. A new bookmark is
// set by a confirmed keyboard also when nothing was typed (the owner: the name may be left out);
// the name of a bookmark that is there is changed by a text only.
void markNameTyped(char * s)
{
    CRLog::info("bookmark name: the keyboard gave %s", s == NULL ? "no text (it was left)" : *s ? "a text" : "an empty text");
    bool confirmed = markNameNew ? s != NULL : (s != NULL && *s);
    if (s == NULL)
        markNameText[0] = 0;
    executeCommand(confirmed ? PB_PAGEVIEW_CMD_MARK_NAME_APPLY : PB_PAGEVIEW_CMD_MARK_NAME_CANCEL, 0);
}

double nowMs()
{
    // gettimeofday: clock_gettime is in librt in the C library of the SDK, which the program does not link
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

// A page is rendered in 8 bits of gray; the canvas of the screen holds 2, 3, 4 or 8 (main() in
// cr3pocketbook.cpp), and LVGrayDrawBuf::DrawTo() copies nothing between two different depths.
// 3 and 4 bits are a byte per pixel with the low bits clear, as the engine keeps them: the
// picture is brought to that here, four pixels at a step. 2 bits are packed when drawn.
void toCanvasDepth(lUInt8 * p, size_t n, int bpp)
{
    const lUInt32 keep = bpp == 4 ? 0xF0F0F0F0u : bpp == 3 ? 0xE0E0E0E0u : 0xFFFFFFFFu;
#if (GRAY_INVERSE == 1)
    const lUInt32 flip = 0xFFFFFFFFu;
#else
    const lUInt32 flip = 0;
    if (keep == 0xFFFFFFFFu)
        return;
#endif
    size_t i = 0;
    for (; i < n && ((size_t)(p + i) & 3) != 0; i++)
        p[i] = (lUInt8)((p[i] ^ flip) & keep);
    lUInt32 * w = (lUInt32 *)(p + i);
    for (size_t k = (n - i) >> 2; k != 0; k--, w++)
        *w = (*w ^ flip) & keep;
    for (i += (n - i) & ~(size_t)3; i < n; i++)
        p[i] = (lUInt8)((p[i] ^ flip) & keep);
}

unsigned hashOf(const lString8 & text)
{
    unsigned h = 2166136261u; // FNV-1a
    for (int i = 0; i < text.length(); i++)
        h = (h ^ (unsigned char)text[i]) * 16777619u;
    return h;
}

bool hasExtension(const lString32 & name, const char * ext)
{
    lString32 lower = name;
    lower.lowercase();
    return lower.endsWith(lString32(ext));
}

bool isDocumentName(const lString32 & name)
{
    return hasExtension(name, ".pdf") || hasExtension(name, ".djvu") || hasExtension(name, ".djv");
}

/// The document of an archive: its first PDF or DjVu entry, "" when there is none.
lString32 documentOfArchive(const lString32 & path, LVContainerRef & archive, lvsize_t & size)
{
    LVStreamRef stream = LVOpenFileStream(path.c_str(), LVOM_READ);
    if (stream.isNull())
        return lString32::empty_str;
    archive = LVOpenArchieve(stream);
    if (archive.isNull())
        return lString32::empty_str;
    for (int i = 0; i < archive->GetObjectCount(); i++) {
        const LVContainerItemInfo * item = archive->GetObjectInfo(i);
        if (item != NULL && !item->IsContainer() && isDocumentName(lString32(item->GetName()))) {
            size = item->GetSize();
            return lString32(item->GetName());
        }
    }
    return lString32::empty_str;
}

/// Takes the document out of the archive into a kept file and returns its path ("" on a failure).
/// The file is named by the archive, so the next opening finds it; the documents of other
/// archives are removed: one is kept.
lString8 extractFromArchive(const lString32 & path)
{
    LVContainerRef archive;
    lvsize_t size = 0;
    lString32 name = documentOfArchive(path, archive, size);
    if (name.empty())
        return lString8::empty_str;
    struct stat st;
    memset(&st, 0, sizeof(st));
    stat(UnicodeToUtf8(path).c_str(), &st);
    char key[64];
    snprintf(key, sizeof(key), "arc-%08x-%lx%s", hashOf(UnicodeToUtf8(path + name)), (long)st.st_mtime,
             hasExtension(name, ".pdf") ? ".pdf" : ".djvu");
    lString8 target = lString8(PAGES_DIR) + "/" + key;
    if (stat(target.c_str(), &st) == 0 && (lvsize_t)st.st_size == size)
        return target;
    DIR * dir = opendir(PAGES_DIR);
    if (dir != NULL) {
        struct dirent * entry;
        while ((entry = readdir(dir)) != NULL)
            if (strncmp(entry->d_name, "arc-", 4) == 0)
                unlink((lString8(PAGES_DIR) + "/" + entry->d_name).c_str());
        closedir(dir);
    }
    LVStreamRef in = archive->OpenStream(name.c_str(), LVOM_READ);
    FILE * out = in.isNull() ? NULL : fopen(target.c_str(), "wb");
    if (out == NULL)
        return lString8::empty_str;
    static char block[1 << 16];
    lvsize_t done = 0, got = 0;
    bool ok = true;
    while (done < size && in->Read(block, sizeof(block), &got) == LVERR_OK && got > 0) {
        if (fwrite(block, 1, got, out) != got) {
            ok = false;
            break;
        }
        done += got;
    }
    if (fclose(out) != 0)
        ok = false;
    if (!ok || done != size) {
        unlink(target.c_str());
        return lString8::empty_str;
    }
    return target;
}

void pausePassed()
{
    if (PbPageWindow::instance != NULL)
        PbPageWindow::instance->prepareAhead();
}

/// The citations work on the text of a book. A file with text is read as one ("View as a book");
/// the pages shown as they are, are pictures.
void notInOriginal(int command)
{
    (void)command;
    lString8 text = UnicodeToUtf8(lString32(_("Not in the view of the original. A file with text has it when viewed as a book.")));
    Message(ICON_INFORMATION, const_cast<char *>("CoolReader"), const_cast<char *>(text.c_str()), 3000);
}

const char * scaleName(int scale)
{
    switch (scale) {
    case PB_PAGE_SCALE_PAGE: return _("Whole page");
    case PB_PAGE_SCALE_WIDTH: return _("Page width");
    case PB_PAGE_SCALE_CONTENT: return _("Whole content");
    case PB_PAGE_SCALE_CONTENT_WIDTH: return _("Content width");
    case PB_PAGE_SCALE_AUTO: return _("Automatic, every page levelled");
    default: return _("Own frame");
    }
}

} // namespace

/// The state file of a file of the reader.
static lString8 stateFileOf(const lString32 & path)
{
    char name[48];
    snprintf(name, sizeof(name), "/%08x.state", hashOf(UnicodeToUtf8(path)));
    return lString8(PAGES_DIR) + name;
}

void PbPageWindow::statePlaced(const lString32 & from, const lString32 & to, bool copy)
{
    if (!hasExtension(to, ".pdf") && !hasExtension(to, ".djvu") && !hasExtension(to, ".djv") && !hasExtension(to, ".zip"))
        return;
    const lString8 old = stateFileOf(from), target = stateFileOf(to);
    if (old == target)
        return;
    // the lines of the state with the new path in its "file" line
    std::string text;
    FILE * f = fopen(old.c_str(), "r");
    if (f == NULL) {
        // never opened as pages: the state of a file that was replaced is not its own
        unlink(target.c_str());
        return;
    }
    char line[1024];
    while (fgets(line, sizeof(line), f) != NULL)
        if (strncmp(line, "file ", 5) != 0)
            text += line;
    fclose(f);
    text += std::string("file ") + UnicodeToUtf8(to).c_str() + "\n";
    const lString8 temp = target + ".tmp";
    f = fopen(temp.c_str(), "w");
    if (f == NULL)
        return;
    const bool written = fwrite(text.data(), 1, text.size(), f) == text.size();
    if (pbCommitFile(f, written, temp.c_str(), target.c_str(), true)) {
        if (!copy)
            unlink(old.c_str());
    } else {
        CRLog::error("pages: the state of %s is not written", UnicodeToUtf8(to).c_str());
    }
}

// ------------------------------------------------------------------------------------ opening
bool PbPageWindow::isPdf(const lString32 & path)
{
    if (hasExtension(path, ".pdf"))
        return true;
    if (!hasExtension(path, ".zip"))
        return false;
    LVContainerRef archive;
    lvsize_t size = 0;
    return hasExtension(documentOfArchive(path, archive, size), ".pdf");
}

lString8 PbPageWindow::documentFile(const lString32 & path)
{
    mkdir(PAGES_DIR, 0755);
    return isDocumentName(path) ? UnicodeToUtf8(path) : extractFromArchive(path);
}

int PbPageWindow::modeOf(const lString32 & path)
{
    FILE * f = fopen(stateFileOf(path).c_str(), "r");
    if (f == NULL)
        return PB_PAGE_MODE_AUTO;
    int mode = PB_PAGE_MODE_AUTO;
    char line[1024];
    while (fgets(line, sizeof(line), f) != NULL)
        if (strncmp(line, "mode ", 5) == 0)
            mode = atoi(line + 5);
    fclose(f);
    return mode == PB_PAGE_MODE_PAGES || mode == PB_PAGE_MODE_BOOK ? mode : PB_PAGE_MODE_AUTO;
}

void PbPageWindow::setMode(const lString32 & path, int mode)
{
    // the other lines of the state stay as they are
    const lString8 name = stateFileOf(path);
    std::vector<std::string> lines;
    FILE * f = fopen(name.c_str(), "r");
    if (f != NULL) {
        char line[1024];
        while (fgets(line, sizeof(line), f) != NULL)
            if (strncmp(line, "mode ", 5) != 0)
                lines.push_back(line);
        fclose(f);
    }
    mkdir(PAGES_DIR, 0755);
    const lString8 temp = name + ".tmp";
    f = fopen(temp.c_str(), "w");
    if (f == NULL)
        return;
    fprintf(f, "mode %d\n", mode);
    for (size_t i = 0; i < lines.size(); i++)
        fputs(lines[i].c_str(), f);
    if (lines.empty())
        fprintf(f, "file %s\n", UnicodeToUtf8(path).c_str());
    if (!pbCommitFile(f, true, temp.c_str(), name.c_str(), true))
        CRLog::error("pages: %s is not written, it is left as it was", name.c_str());
    if (instance != NULL && instance->_path == path)
        instance->_mode = mode;
}

void PbPageWindow::showPage(int page)
{
    goToPage(page);
    saveState();
}

bool PbPageWindow::isPageFile(const lString32 & path)
{
    if (isDocumentName(path))
        return true;
    if (!hasExtension(path, ".zip"))
        return false;
    LVContainerRef archive;
    lvsize_t size = 0;
    return !documentOfArchive(path, archive, size).empty();
}

bool PbPageWindow::open(CRGUIWindowManager * wm, const lString32 & path)
{
    double t0 = nowMs();
    mkdir(PAGES_DIR, 0755);
    lString8 file = UnicodeToUtf8(path);
    if (!isDocumentName(path)) {
        file = extractFromArchive(path);
        if (file.empty()) {
            CRLog::error("picture mode: no document taken out of %s", UnicodeToUtf8(path).c_str());
            return false;
        }
    }
    double t1 = nowMs();
    std::string error;
    PbPageDoc * doc = PbPageDoc::open(file.c_str(), &error);
    if (doc == NULL) {
        CRLog::error("picture mode: %s: %s", file.c_str(), error.c_str());
        return false;
    }
    // a colour screen: the pages with colour are drawn in colour (pb_color.h)
    doc->setColorMode(pbColorModeOn());
    PbPageWindow * window = new PbPageWindow(wm, doc, path, stateFileOf(path));
    instance = window;
    wm->activateWindow(window);
    // the orientation of the pages, when they have one of their own: the screen is turned now and
    // turned back to that of the books when the window goes (closing)
    window->followOrientation();
    window->placeInHistory();
    CRLog::info("perf: picture mode: %s, %d pages; archive %.1f ms, opened in %.1f ms; page %d, scale %d, leafing %d",
                doc->kind() == PB_PAGEDOC_PDF ? "PDF" : "DjVu", doc->pageCount(), t1 - t0, nowMs() - t1,
                window->_page + 1, window->_scale, window->_leafing);
    // the position sync: the places kept sent and the place asked for a moment later
    PbKosync::instance().pagesOpened(window->_page);
    return true;
}

PbPageWindow::PbPageWindow(CRGUIWindowManager * wm, PbPageDoc * doc, const lString32 & path, const lString8 & stateFile)
    : CRGUIWindowBase(wm), _doc(this, doc), _count(doc->pageCount()), _kind(doc->kind()), _working(false), _path(path), _stateFile(stateFile), _page(0), _frame(0),
      _scale(PB_PAGE_SCALE_PAGE), _leafing(PB_PAGE_LEAF_PAGE), _zoom(1.0f), _fit(-1), _pinching(false),
      _pinchStart(0), _pinchNow(0), _commonScale(PB_PAGE_SCALE_AUTO),
      _mode(PB_PAGE_MODE_AUTO),
      _direction(1), _stampNight(-1), _stamp(1),
      _adjust(false), _adjAngle(0), _adjSplit(false), _adjPage(0), _lineRow(0), _linePage(-1), _lineFrame(-1), _lineStamp(0),
      _touchStarted(false), _head(NULL), _tocRead(false),
      _wordsPage(-1), _wordsFrame(-1), _wordsStamp(0), _word(-1),
      _findStamp(0), _foundTurn(0), _findSawText(false), _findHidden(false), _findLooked(0), _findStarted(0), _findShown(0), _findPanel(0),
      _findPressed(false), _listMore(false)
{
    _angle[0] = _angle[1] = 0;
    _adjBothAngle[0] = _adjBothAngle[1] = 0;
    _fullscreen = true;
    setAccelerators(main_win->getAccelerators());
    readDefaults();
    // The page part of the window is laid out here: a window gets the rectangle of the screen in
    // its constructor, and nothing calls setRect for it when it is shown. Laid out only in setRect
    // and reactivated, the part was empty at the first draw, which then drew nothing: a file opened
    // straight into this view was white until a menu had been opened and closed (seen by the owner
    // on InkPad 4 with alpha10). Before the state is read: the layout starts the frames anew.
    setupHead();
    loadState();
}

PbPageWindow::~PbPageWindow()
{
    ClearTimer(pausePassed);
    // (the thread has the document: it is waited for)
    PbPageDoc * const doc = &*_doc;
    ClearTimer(workPassed);
    if (instance == this)
        instance = NULL;
    delete _head;
    delete doc;
}

// The angle of the books while the screen is turned for the pages, -1: it is not. It outlives the window: one file opened
// after another (a PDF from the file manager over a PDF) has a new window before the turn back, which is posted, is made.
// That window took the turned screen for the orientation of the books: the second file stood upright, and the book read after
// it lay on its side (a tester).
int PbPageWindow::_bookAngle = -1;

void PbPageWindow::turnForBooks()
{
    // (another window of pages is open by now: the screen stays turned for it)
    if (instance != NULL || _bookAngle < 0)
        return;
    const int angle = _bookAngle;
    _bookAngle = -1;
    main_win->onCommand(PB_CMD_ROTATE_FOR_PAGES, angle);
}

void PbPageWindow::followOrientation()
{
    const int angle = main_win->getProps()->getIntDef(PROP_POCKETBOOK_PAGES_ORIENTATION, -1);
    const int now = (int)_wm->getScreenOrientation();
    if (angle >= 0 && angle <= 3) {
        // the angle of the books is the one the screen had before the pages turned it
        if (_bookAngle < 0)
            _bookAngle = now;
        if (angle != now)
            _wm->postCommand(PB_CMD_ROTATE_FOR_PAGES, angle);
    } else if (_bookAngle >= 0) {
        // the pages have no orientation of their own any more: that of the books
        if (_bookAngle != now)
            _wm->postCommand(PB_CMD_ROTATE_FOR_PAGES, _bookAngle);
        _bookAngle = -1;
    }
}

void PbPageWindow::keep()
{
    saveState();
    placeInHistory();
    main_win->saveHistory(lString32::empty_str, false);
}

void PbPageWindow::placeInHistory()
{
    main_win->pagesRead(_path, _page, _count);
}

void PbPageWindow::closing()
{
    // "Close book" has written the file state already, before the home screen was shown
    if (pbQuitInProgress())
        return;
    keep();
    // the position sync: the page sent while Wi-Fi is on, otherwise kept
    PbKosync::instance().pagesClosing();
    // back to the orientation of the books (the angle the screen had when the pages were shown;
    // a turn chosen over the pages went to their own orientation)
    if (_bookAngle >= 0)
        _wm->postCommand(PB_CMD_ROTATE_FOR_PAGES, -1);
}

/// The settings of the group "PDF and DjVu": the scale and the leafing, one for every file
/// (pb_pagecommon.h), and whether the page number is shown.
void PbPageWindow::readDefaults()
{
    CRPropRef props = main_win->getProps();
    // the default is every page levelled by itself (the owner's word): a scan is crooked more often
    // than not; the own frame belongs to a file, it is no value of the settings
    _commonScale = pbPageCommonScale(props->getIntDef(PROP_POCKETBOOK_PAGES_SCALE, PB_PAGE_SCALE_AUTO));
    _scale = _commonScale;
    _leafing = pbPageCommonLeafing(props->getIntDef(PROP_POCKETBOOK_PAGES_LEAFING, PB_PAGE_LEAF_PAGE));
}

// The scale or the leafing chosen in the list of a file goes to the settings: the group "PDF and
// DjVu" shows it, and every other file is shown with it.
static void setCommon(const char * name, int value)
{
    CRPropRef props = main_win->getProps();
    if (props->getIntDef(name, -1) == value)
        return;
    props->setInt(name, value);
    main_win->saveSettings(lString32::empty_str);
}

/// Back from the settings menu: the scale and the leafing of the settings are those of this file.
void PbPageWindow::followSettings()
{
    CRPropRef props = main_win->getProps();
    const int common = props->getIntDef(PROP_POCKETBOOK_PAGES_SCALE, PB_PAGE_SCALE_AUTO);
    const int scale = pbPageScaleAfterSettings(_scale, _commonScale, common);
    const int leafing = pbPageCommonLeafing(props->getIntDef(PROP_POCKETBOOK_PAGES_LEAFING, PB_PAGE_LEAF_PAGE));
    _commonScale = pbPageCommonScale(common);
    if (scale == _scale && leafing == _leafing)
        return;
    _scale = scale;
    _leafing = leafing;
    dropZoom();
    _frame = 0;
    saveState();
    changed();
}

void PbPageWindow::loadState()
{
    FILE * f = fopen(_stateFile.c_str(), "r");
    if (f == NULL)
        return;
    // the scale and the leafing the state was written with
    int keptScale = -1, keptLeafing = -1;
    char key[32];
    while (fscanf(f, "%31s", key) == 1) {
        if (strcmp(key, "page") == 0) {
            if (fscanf(f, "%d %d", &_page, &_frame) != 2) break;
        } else if (strcmp(key, "scale") == 0) {
            if (fscanf(f, "%d %d", &keptScale, &keptLeafing) != 2) break;
        } else if (strcmp(key, "angle") == 0) {
            if (fscanf(f, "%f %f", &_angle[0], &_angle[1]) != 2) break;
        } else if (strcmp(key, "frame0") == 0 || strcmp(key, "frame1") == 0) {
            OwnFrame & own = _own[key[5] - '0'];
            int set = 0;
            if (fscanf(f, "%f %f %f %d", &own.cx, &own.cy, &own.zoom, &set) != 4) break;
            own.set = set != 0 && own.zoom > 0;
        } else if (strcmp(key, "mode") == 0) {
            if (fscanf(f, "%d", &_mode) != 1) break;
        } else if (strcmp(key, "mark") == 0) {
            int page = 0;
            if (fscanf(f, "%d", &page) != 1) break;
            if (page >= 0 && page < _count)
                _marks.push_back(page);
        } else if (strcmp(key, "markname") == 0) {
            // the name of the bookmark of a page: the rest of the line (pb_marknames.h)
            char rest[512];
            int page = 0;
            std::string name;
            if (fgets(rest, sizeof(rest), f) == NULL) break;
            if (pbMarkNameParse(rest, page, name))
                _markNames[page] = name;
        } else {
            // the rest of a line this version does not know
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') { }
        }
    }
    fclose(f);
    pbPageFramesRead(_own, _angle);
    if (_page < 0 || _page >= _count)
        _page = 0;
    // The scale and the leafing are those of the settings, one for every file (readDefaults); of
    // the file is its own frame alone, when the reader has chosen it. The place inside the page
    // was counted with the scale and the leafing of the state: with other ones the page starts
    // from its beginning.
    _scale = pbPageScaleOfFile(keptScale, _own[0].set || _own[1].set, _commonScale);
    if (_frame < 0 || !pbPageFrameKept(keptScale, keptLeafing, _scale, _leafing))
        _frame = 0;
}

void PbPageWindow::saveState()
{
    lString8 temp = _stateFile + ".tmp";
    FILE * f = fopen(temp.c_str(), "w");
    if (f == NULL)
        return;
    // The place is kept as the scale chosen has it: the zoom ends with the file, and the frame of an enlarged
    // page is another place then.
    int page = _page, frame = _frame;
    if (zoomed() && _pageRc.height() > 0)
        placeWith(1.0f, -1, page, frame);
    // the scale and the leafing: what the place inside the page was counted with, and whether the
    // own frame of the file is the one chosen (loadState)
    fprintf(f, "mode %d\npage %d %d\nscale %d %d\nangle %.2f %.2f\n", _mode, page, frame, _scale, _leafing,
            _angle[0], _angle[1]);
    for (int i = 0; i < 2; i++)
        fprintf(f, "frame%d %.2f %.2f %.5f %d\n", i, _own[i].cx, _own[i].cy, _own[i].zoom, _own[i].set ? 1 : 0);
    for (size_t i = 0; i < _marks.size(); i++)
        fprintf(f, "mark %d\n", _marks[i]);
    // the names go with their bookmarks: the name of a page that has no bookmark any more is dropped
    for (std::map<int, std::string>::iterator it = _markNames.begin(); it != _markNames.end(); ) {
        if (std::find(_marks.begin(), _marks.end(), it->first) == _marks.end()) {
            _markNames.erase(it++);
            continue;
        }
        fputs(pbMarkNameLine(it->first, it->second).c_str(), f);
        ++it;
    }
    fprintf(f, "file %s\n", UnicodeToUtf8(_path).c_str());
    // (on a full memory the page and the bookmarks written before stay)
    if (!pbCommitFile(f, true, temp.c_str(), _stateFile.c_str(), true))
        CRLog::error("pages: %s is not written, it is left as it was", _stateFile.c_str());
}

void PbPageWindow::changed()
{
    _stamp++;
    _shown.ready = false;
    _ahead.ready = false;
    setDirty();
}

void PbPageWindow::setRect(const lvRect & rc)
{
    CRGUIWindowBase::setRect(rc);
    // the page part is the window without the status line; a new size of it starts the frames anew
    setupHead();
}

void PbPageWindow::reactivated()
{
    // back from a list or from the settings menu: the scale and the leafing may be other ones
    followSettings();
    // and the status line may be another one
    setupHead();
    // and the orientation of the pages (the settings menu)
    followOrientation();
    setDirty();
}

// ------------------------------------------------------------------------------------ frames
PbPageWindow::Look PbPageWindow::look() const
{
    Look l;
    l.scale = scale();
    l.leafing = leafing();
    // "Next page at once" shows the first frame of a page alone. While a search lasts the page
    // has all its frames, so that a place found in a part of the page that frame leaves out can
    // be shown; a page turn goes to the first frame of the next page as before.
    l.framesLeafing = l.leafing == PB_PAGE_LEAF_PAGE && searching() ? (int)PB_PAGE_LEAF_FRAMES : l.leafing;
    if (_zoom > 1.001f && !(_leafing == PB_PAGE_LEAF_PAGE && fitsWidth()))
        // (framesOf gives all the frames, and counts the zoom from what this leafing shows of the page)
        l.framesLeafing = _leafing;
    l.zoom = _zoom;
    for (int i = 0; i < 2; i++) {
        l.angle[i] = _angle[i];
        l.own[i] = _own[i];
    }
    l.width = _pageRc.width();
    l.height = _pageRc.height();
    l.count = _count;
    l.bpp = _wm->getScreen()->getCanvas()->GetBitsPerPixel();
    l.night = pbNightMode();
    l.stamp = _stamp;
    return l;
}

void PbPageWindow::Look::framesOf(PbPageDoc & doc, int page, std::vector<PbPageView> & frames) const
{
    const int par = page & 1;
    doc.framesOf(page, scale, framesLeafing, angle[par], own[par], width, height, frames, zoom);
}

void PbPageWindow::framesOfPage(int page, std::vector<PbPageView> & frames)
{
    look().framesOf(*_doc, page, frames);
}

// ------------------------------------------------------------------------------------ the zoom
static void shiftFrame(PbPageOwnFrame & frame, float angle, float sx, float sy);

// A reader: "dedicated zoom buttons (+ / - / fit to width) right on the toolbar" (issue 4). The scale was in the list
// of the view, where a choice is for every file, and plus and minus in "Set the frame" alone. The buttons of the touch
// menu enlarge what is on the screen, or make it smaller (the owner: "why not 70, 80"), until the file is closed.
bool PbPageWindow::middleOfScreen(int & page, OwnFrame & point)
{
    std::vector<ScreenPart> parts;
    screenParts(parts);
    const int middle = (_pageRc.top + _pageRc.bottom) / 2;
    size_t at = 0;
    for (size_t i = 0; i < parts.size(); i++)
        if (parts[i].rc.top <= middle)
            at = i;
    if (parts.empty())
        return false;
    const PbPageView & view = parts[at].view;
    point.cx = view.cx;
    point.cy = view.cy;
    point.zoom = view.zoom;
    shiftFrame(point, view.angle, 0, middle - (parts[at].rc.top + parts[at].rc.bottom) * 0.5f);
    page = parts[at].page;
    return true;
}

int PbPageWindow::placeOf(int page, const OwnFrame & point)
{
    if (leafing() == PB_PAGE_LEAF_RIBBON) {
        PbPageStrip strip;
        stripOfPage(page, strip);
        const float a = strip.angle * PI_F / 180.0f;
        const int row = (int)((point.cx * sinf(a) + point.cy * cosf(a) - strip.qy0) * strip.zoom) - _pageRc.height() / 2;
        return row < 0 ? 0 : row < strip.height ? row : strip.height - 1;
    }
    std::vector<PbPageView> frames;
    framesOfPage(page, frames);
    return pbPageFrameNearest(frames, point.cx, point.cy);
}

void PbPageWindow::placeWith(float zoom, int fit, int & page, int & frame)
{
    page = _page;
    if (leafing() == PB_PAGE_LEAF_RIBBON && fit == _fit && zoom < 1.001f) {
        // The ribbon stays a ribbon: its top row stays. By the middle of the screen, which is another page in a narrow
        // ribbon, every step would go a page further.
        frame = (int)(_frame * zoom / _zoom + 0.5f);
        return;
    }
    frame = 0;
    OwnFrame point;
    if (!middleOfScreen(page, point))
        return;
    const float zoomNow = _zoom;
    const int fitNow = _fit;
    _zoom = zoom;
    _fit = fit;
    frame = placeOf(page, point);
    _zoom = zoomNow;
    _fit = fitNow;
}

void PbPageWindow::setZoom(float zoom, int fit)
{
    if (zoom > 0.98f && zoom < 1.02f)
        zoom = 1.0f;
    if (zoom < PB_PAGE_ZOOM_MIN)
        zoom = PB_PAGE_ZOOM_MIN;
    if (zoom > PB_PAGE_ZOOM_MAX)
        zoom = PB_PAGE_ZOOM_MAX;
    if (zoom == _zoom && fit == _fit)
        return;
    int page = _page, frame = _frame;
    placeWith(zoom, fit, page, frame);
    _zoom = zoom;
    _fit = fit;
    _page = page;
    _frame = frame;
    _lineRow = 0;
    CRLog::info("pages: zoom %.2f, scale %d in place of %d, leafing %d; page %d frame %d", _zoom, scale(), _scale,
                leafing(), _page + 1, _frame);
    changed();
}

void PbPageWindow::zoomStep(int step)
{
    if (!canZoom())
        return;
    switch (step) {
    case ZOOM_OUT: setZoom(pbPageZoomStep(_zoom, -1), _fit); break;
    case ZOOM_IN: setZoom(pbPageZoomStep(_zoom, 1), _fit); break;
    // the width of what the scale shows: the page, or its content when the scale cuts the margins off
    case ZOOM_WIDTH:
        setZoom(1.0f, _scale == PB_PAGE_SCALE_PAGE || _scale == PB_PAGE_SCALE_WIDTH ? PB_PAGE_SCALE_WIDTH
                      : _scale == PB_PAGE_SCALE_AUTO ? PB_PAGE_SCALE_AUTO : PB_PAGE_SCALE_CONTENT_WIDTH);
        break;
    case ZOOM_PAGE: setZoom(1.0f, PB_PAGE_SCALE_PAGE); break;
    default: setZoom(1.0f, -1); break;
    }
}

// ------------------------------------------------------------------------------------ the ribbon
// Asked by a tester: "a continuous mode of leafing; a small gap between the pages is enough". The
// pages stand one under another as wide as the screen. The screen of a reader does not scroll:
// a page turn moves the ribbon by a screen at once.
static const int RIBBON_OVERLAP = 20;   // a screen repeats this part of the one before, 1/N of its height
static const int RIBBON_GAP = 60;       // the gap between two pages, 1/N of the height of the page part

bool PbPageWindow::Look::stripOf(PbPageDoc & doc, int page, PbPageStrip & strip) const
{
    const int par = page & 1;
    return doc.stripOf(page, scale, angle[par], own[par], width, height, strip,
                       zoom < 1.0f ? zoom : 1.0f);    // (an enlarged page is no part of a ribbon: leafing())
}

int PbPageWindow::Look::gap() const
{
    const int gap = height / RIBBON_GAP;
    return gap > 6 ? gap : 6;
}

bool PbPageWindow::stripOfPage(int page, PbPageStrip & strip)
{
    // those of the pages on the screen are known since it was drawn: a menu opened does not wait for the page being prepared
    if (_shown.ready && _shown.stamp == _stamp && _shown.scale == scale() && _shown.zoom == _zoom)
        for (size_t i = 0; i < _shown.strips.size(); i++)
            if (_shown.strips[i].first == page) {
                strip = _shown.strips[i].second;
                return true;
            }
    return look().stripOf(*_doc, page, strip);
}

int PbPageWindow::ribbonGap() const
{
    return look().gap();
}

bool PbPageWindow::Look::move(PbPageDoc & doc, int & page, int & row, int delta) const
{
    const int gap = this->gap();
    const int page0 = page, row0 = row;
    PbPageStrip strip;
    if (delta > 0) {
        for (;;) {
            stripOf(doc, page, strip);
            const int rest = strip.height - row;
            if (delta < rest) {
                row += delta;
                break;
            }
            if (page + 1 >= count) {
                // the step is shorter than a screen: the end of the file is on the screen already
                page = page0;
                row = row0;
                return false;
            }
            // over the rest of the page and the gap: the next page from its top, or further
            delta -= rest + gap;
            page++;
            row = 0;
            if (delta <= 0)
                break;
        }
    } else {
        delta = -delta;
        for (;;) {
            if (delta <= row) {
                row -= delta;
                break;
            }
            if (page == 0) {
                row = 0;
                break;
            }
            delta -= row + gap;
            page--;
            stripOf(doc, page, strip);
            row = strip.height;
            if (delta <= 0) {
                // the step ends in the gap: the page under it from its top
                page++;
                row = 0;
                break;
            }
        }
    }
    return page != page0 || row != row0;
}

void PbPageWindow::Look::drawRibbon(PbPageDoc & doc, Shot & shot, int page, int row) const
{
    const int W = width, H = height, gap = this->gap();
    shot.comps = 1;
    shot.pixels.resize((size_t)W * H);
    memset(&shot.pixels[0], 0xFF, shot.pixels.size());
    shot.angle = 0;
    // a gray page beside one with colour (a colour screen): drawn in gray, then spread to three bytes
    std::vector<unsigned char> grayRows;
    std::vector<PbPixelRect> photos;
    shot.photos.clear();
    int y = 0, first = row;
    for (int p = page; y < H && p < count; p++) {
        PbPageStrip strip;
        stripOf(doc, p, strip);
        shot.strips.push_back(std::make_pair(p, strip));
        int from = p == page ? row : 0;
        if (from >= strip.height)
            // a row kept for another size of the page part
            from = strip.height - 1;
        if (from < 0)
            from = 0;
        if (p == page) {
            first = from;
            shot.angle = strip.angle;
        }
        int rows = strip.height - from;
        if (rows > H - y)
            rows = H - y;
        const bool colour = rows > 0 && doc.pageHasColor(p);
        if (colour && shot.comps == 1) {
            // the first page with colour on this screen: what is drawn so far goes to three bytes a pixel
            std::vector<unsigned char> wide((size_t)W * H * 3);
            for (size_t i = 0; i < (size_t)W * H; i++)
                wide[i * 3] = wide[i * 3 + 1] = wide[i * 3 + 2] = shot.pixels[i];
            shot.pixels.swap(wide);
            shot.comps = 3;
        }
        if (shot.comps == 3 && rows > 0) {
            unsigned char * to = &shot.pixels[(size_t)y * W * 3];
            if (colour) {
                doc.renderStripColor(p, strip, from, from + rows, to, W, W * 3);
            } else {
                grayRows.resize((size_t)W * rows);
                doc.renderStrip(p, strip, from, from + rows, &grayRows[0], W, W);
                for (size_t i = 0; i < grayRows.size(); i++)
                    to[i * 3] = to[i * 3 + 1] = to[i * 3 + 2] = grayRows[i];
            }
        } else {
            doc.renderStrip(p, strip, from, from + rows, &shot.pixels[(size_t)y * W], W, W);
        }
        if (rows > 0) {
            photosOf(doc, p, &shot.pixels[(size_t)y * W * shot.comps], W, rows, shot.comps, photos);
            for (size_t i = 0; i < photos.size(); i++)
                shot.photos.push_back(PbPixelRect(photos[i].x0, y + photos[i].y0, photos[i].x1, y + photos[i].y1));
        }
        y += rows;
        // the gap: white, with a thin gray line in its middle that tells two pages apart
        if (p + 1 < count && y + gap / 2 < H)
            memset(&shot.pixels[(size_t)(y + gap / 2) * W * shot.comps], 0x80, (size_t)W * shot.comps);
        y += gap;
    }
    if (shot.comps == 1)
        toCanvasDepth(&shot.pixels[0], shot.pixels.size(), bpp);
    shot.page = page;
    shot.frame = first;
    shot.stamp = stamp;
    shot.ready = true;
}

void PbPageWindow::Look::photosOf(PbPageDoc & doc, int page, const unsigned char * px, int width, int height, int comps, std::vector<PbPixelRect> & photos) const
{
    photos.clear();
    if (night)
        doc.photosOf(page, px, width, height, width * comps, comps, photos);
}

void PbPageWindow::Look::draw(PbPageDoc & doc, Shot & shot, int page, int frame) const
{
    const int W = width, H = height;
    std::vector<PbPageView> frames;
    // the parts of the time, for the log of the callers
    doc.readMs = 0;
    doc.boxMs = 0;
    doc.levelMs = 0;
    shot.ready = false;
    shot.text = -1;
    shot.strips.clear();
    shot.scale = scale;
    shot.zoom = zoom;
    if (leafing == PB_PAGE_LEAF_RIBBON) {
        drawRibbon(doc, shot, page, frame);
        shot.readMs = doc.readMs;
        shot.boxMs = doc.boxMs;
        shot.levelMs = doc.levelMs;
        return;
    }
    framesOf(doc, page, frames);
    if (frame >= (int)frames.size())
        frame = (int)frames.size() - 1;
    if (frame < 0)
        frame = 0;
    // A colour screen: a page with colour is drawn in colour. It is asked after the frames are
    // laid out: the page is read by then.
    shot.comps = doc.pageHasColor(page) ? 3 : 1;
    shot.pixels.resize((size_t)W * H * shot.comps);
    if (shot.comps == 3) {
        doc.renderColor(page, frames[frame], &shot.pixels[0], W, H, W * 3);
        photosOf(doc, page, &shot.pixels[0], W, H, 3, shot.photos);
    } else {
        doc.render(page, frames[frame], &shot.pixels[0], W, H, W);
        photosOf(doc, page, &shot.pixels[0], W, H, 1, shot.photos);
        toCanvasDepth(&shot.pixels[0], shot.pixels.size(), bpp);
    }
    shot.page = page;
    shot.frame = frame;
    shot.stamp = stamp;
    shot.angle = frames[frame].angle;
    shot.readMs = doc.readMs;
    shot.boxMs = doc.boxMs;
    shot.levelMs = doc.levelMs;
    shot.ready = true;
}

// ------------------------------------------------------------------------------------ frames
void PbPageWindow::Look::target(PbPageDoc & doc, int direction, int & page, int & frame) const
{
    const int page0 = page, frame0 = frame;
    if (leafing == PB_PAGE_LEAF_RIBBON) {
        // by a screen, less a twentieth of it: a line cut by the edge is whole on the next screen
        const int H = height;
        const int step = H - H / RIBBON_OVERLAP;
        if (!move(doc, page, frame, direction > 0 ? step : -step))
            page = -1;
        return;
    }
    if (leafing == PB_PAGE_LEAF_FRAMES) {
        std::vector<PbPageView> frames;
        framesOf(doc, page0, frames);
        if (direction > 0 && frame0 + 1 < (int)frames.size()) {
            frame = frame0 + 1;
            return;
        }
        if (direction < 0 && frame0 > 0) {
            frame = frame0 - 1;
            return;
        }
        page += direction;
        frame = 0;
        if (direction < 0 && page >= 0) {
            framesOf(doc, page, frames);
            frame = (int)frames.size() - 1;
        }
    } else {
        page += direction;
        frame = 0;
    }
    if (page < 0 || page >= count)
        page = -1;
}

void PbPageWindow::turn(int direction)
{
    int page = _page, frame = _frame;
    target(direction, page, frame);
    if (page < 0)
        return;
    const int page0 = _page, frame0 = _frame;
    _page = page;
    _frame = frame;
    _direction = direction;
    _lineRow = 0;
    if (direction > 0)
        lineAfterTurn(page0, frame0);
    setDirty();
    // the position sync: the time of the last page turned
    PbKosync::instance().pageShown(_page);
}

/// The screen has moved on from the place given: where that screen ended on this one.
void PbPageWindow::lineAfterTurn(int page, int frame)
{
    if (main_win->getProps()->getIntDef(PROP_POCKETBOOK_PAGES_LAST_LINE, 0) == 0)
        return;
    const int H = _pageRc.height();
    if (leafing() == PB_PAGE_LEAF_RIBBON) {
        // the way the ribbon went: a step that ends in the gap goes on to the top of the next page
        const int gap = ribbonGap();
        int moved = _frame - frame;
        for (int p = page; p < _page; p++) {
            PbPageStrip strip;
            stripOfPage(p, strip);
            moved += strip.height + gap;
        }
        _lineRow = moved > 0 && moved < H ? H - moved : 0;
    } else if (leafing() == PB_PAGE_LEAF_FRAMES && page == _page) {
        std::vector<PbPageView> frames;
        framesOfPage(_page, frames);
        _lineRow = pbPageRowSeen(frames, _frame, H);
    }
    _linePage = _page;
    _lineFrame = _frame;
    _lineStamp = _stamp;
}

void PbPageWindow::drawLine(LVDrawBuf * canvas)
{
    // (a place reached in another way, another layout: the line belongs to neither)
    if (_lineRow <= 0 || _linePage != _page || _lineFrame != _frame || _lineStamp != _stamp
            || main_win->getProps()->getIntDef(PROP_POCKETBOOK_PAGES_LAST_LINE, 0) == 0)
        return;
    const int t = _pageRc.width() > 1000 ? 2 : 1, y = _pageRc.top + _lineRow;
    for (int x = _pageRc.left; x < _pageRc.right; x += t * 6)
        canvas->FillRect(x, y, x + t * 2 < _pageRc.right ? x + t * 2 : _pageRc.right, y + t, 0x000000);
}

void PbPageWindow::goToPage(int page)
{
    if (page < 0 || page >= _count)
        return;
    _direction = page >= _page ? 1 : -1;
    _lineRow = 0;
    _page = page;
    _frame = 0;
    setDirty();
    PbKosync::instance().pageShown(_page);
}

// ------------------------------------------------------------------------------------ the next page, drawn by a thread
// The page that will be wanted next was drawn by the program itself, in the pause: 0.2 to 2.5 s in which no tap and no key was
// answered, after every page turned. A thread does it now. It owns the document while it works: the window gets at the document
// through Document alone, which waits for the thread first, so the two never touch it together, and the thread has a copy of
// everything else it needs (Work). What it has drawn is taken over by the program when it is done (takeWork).
//
// The reader sleeps between the events, and a thread sleeps with it: measured on InkPad 4, one stood still for 13 seconds until
// the next event. A hard timer of 200 ms kept it awake, at full speed, so one runs for as long as the thread works.

static const int WORK_TICK_MS = 200;

static void workPassed()
{
    if (PbPageWindow::instance != NULL)
        PbPageWindow::instance->workTick();
}

/// True when the next page is drawn by a thread: two cores at the least, and the setting does not forbid it.
static bool pbPagesByThread()
{
    static const int threads = pbWorkThreads(16);
    return threads > 1 && (main_win->getProps()->getIntDef(PROP_POCKETBOOK_CORES, PB_CORES_ALL) & PB_CORES_PAGES) != 0;
}

void PbPageWindow::Work::run()
{
    // (the list of the view and the main menu ask whether the page on the screen has text)
    if (askText)
        text = doc->hasText(from) ? 1 : 0;
    page = from;
    frame = fromFrame;
    look.target(*doc, direction, page, frame);
    if (page < 0 || (page == keptPage && frame == keptFrame))
        return;
    look.draw(*doc, shot, page, frame);
    shot.text = doc->hasText(page) ? 1 : 0;
    // the page after the prepared one is read beside, while this one is on the screen
    doc->hintNext(page + direction);
}

void * PbPageWindow::Work::thread(void * arg)
{
    Work * work = (Work *)arg;
    const double t0 = nowMs();
    work->run();
    work->ms = nowMs() - t0;
    __sync_synchronize();
    work->done = 1;
    return NULL;
}

bool PbPageWindow::startWork()
{
    // the signals of the program stay with its own thread; the library of PDF goes deep into itself
    sigset_t all, before;
    sigfillset(&all);
    pthread_sigmask(SIG_BLOCK, &all, &before);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 8 << 20);
    _working = pthread_create(&_worker, &attr, Work::thread, &_work) == 0;
    pthread_attr_destroy(&attr);
    pthread_sigmask(SIG_SETMASK, &before, NULL);
    if (_working)
        SetHardTimer("PbPageWork", workPassed, WORK_TICK_MS);
    return _working;
}

void PbPageWindow::workTick()
{
    if (!_working)
        return;
    if (_work.done)
        takeWork();
    else
        SetHardTimer("PbPageWork", workPassed, WORK_TICK_MS);
}

void PbPageWindow::takeWork()
{
    if (_working) {
        const double t0 = nowMs();
        pthread_join(_worker, NULL);
        _working = false;
        ClearTimer(workPassed);
        if (nowMs() - t0 > 20)
            CRLog::info("perf: picture mode: the page being prepared was waited for %.1f ms", nowMs() - t0);
    }
    if (_work.askText && _shown.page == _work.from)
        _shown.text = _work.text;
    if (!_work.shot.ready)
        return;
    // (the settings, the size or the night have changed since: the frame is of no use)
    if (_work.look.stamp == _stamp && _work.look.night == pbNightMode()) {
        std::swap(_ahead, _work.shot);
        if (CRLog::isInfoEnabled())
            CRLog::info("perf: picture mode: page %d frame %d prepared ahead in %.1f ms%s: page read %.1f, content box %.1f, "
                        "levelling %.1f (turn %+.2f)", _ahead.page + 1, _ahead.frame, _work.ms, _work.byThread ? " by a thread" : "",
                        _ahead.readMs, _ahead.boxMs, _ahead.levelMs, _ahead.angle);
    }
    _work.shot.ready = false;
}

void PbPageWindow::armPause()
{
    // (a thread is in nobody's way: it begins as soon as the page is on the screen)
    if (main_win->getProps()->getIntDef(PROP_POCKETBOOK_PAGE_PREPARE, 1) != 0)
        SetWeakTimer("PbPagePrepare", pausePassed, pbPagesByThread() ? 150 : 400);
}

void PbPageWindow::prepareAhead()
{
    if (_working || _adjust || !_shown.ready || _wm->getTopVisibleWindow() != this)
        return;
    const bool kept = _ahead.ready && _ahead.stamp == _stamp;
    _work.doc = &*_doc;
    _work.look = look();
    _work.from = _page;
    _work.fromFrame = _frame;
    _work.direction = _direction;
    _work.keptPage = kept ? _ahead.page : -1;
    _work.keptFrame = kept ? _ahead.frame : -1;
    _work.askText = _shown.page == _page && _shown.text < 0;
    _work.shot.ready = false;
    _work.done = 0;
    _work.byThread = pbPagesByThread();
    if (_work.byThread && startWork())
        return;
    _work.byThread = false;
    Work::thread(&_work);
    takeWork();
}

bool PbPageWindow::pageHasText()
{
    if (_shown.page == _page && _shown.text >= 0)
        return _shown.text != 0;
    const bool text = _doc->hasText(_page);
    if (_shown.page == _page)
        _shown.text = text ? 1 : 0;
    return text;
}

PbPageDoc & PbPageWindow::Document::operator*() const
{
    if (owner->_working)
        owner->takeWork();
    return *doc;
}

// ------------------------------------------------------------------------------------ drawing
void PbPageWindow::draw()
{
    const int W = _pageRc.width(), H = _pageRc.height();
    if (W < 1 || H < 1)
        return;
    double t0 = nowMs();
    // the photographs are looked for at night only: a frame drawn by day does not know of its own
    if (_stampNight != (pbNightMode() ? 1 : 0)) {
        _stampNight = pbNightMode() ? 1 : 0;
        _stamp++;
    }
    const char * how = "kept";
    bool drawnNow = false;
    if (_adjust) {
        // the frame being set: drawn anew at every step
        PbPageView view;
        view.cx = _adjFrame.cx;
        view.cy = _adjFrame.cy;
        view.zoom = _adjFrame.zoom;
        view.angle = _adjAngle;
        // (in gray on a colour screen too: a step of setting a frame has to be fast)
        _shown.comps = 1;
        _shown.pixels.resize((size_t)W * H);
        _doc->render(_adjPage, view, &_shown.pixels[0], W, H, W);
        look().photosOf(*_doc, _adjPage, &_shown.pixels[0], W, H, 1, _shown.photos);
        toCanvasDepth(&_shown.pixels[0], _shown.pixels.size(), _wm->getScreen()->getCanvas()->GetBitsPerPixel());
        _shown.ready = false;
        how = "frame being set";
    } else if (!(_shown.ready && _shown.page == _page && _shown.frame == _frame && _shown.stamp == _stamp)) {
        // (the page wanted may be the one in work: it is waited for, as it is by the document itself)
        if (_working && !(_ahead.ready && _ahead.page == _page && _ahead.frame == _frame && _ahead.stamp == _stamp))
            takeWork();
        if (_ahead.ready && _ahead.page == _page && _ahead.frame == _frame && _ahead.stamp == _stamp) {
            // prepared while the frame before was read: the two change places
            std::swap(_shown, _ahead);
            _ahead.ready = false;
            how = "prepared";
        } else {
            look().draw(*_doc, _shown, _page, _frame);
            _frame = _shown.frame;
            drawnNow = true;
            // the next page is read beside while the screen shows this one
            _doc->hintNext(_page + _direction);
        }
    }
    double t1 = nowMs();
    LVDrawBuf * canvas = _wm->getScreen()->getCanvas().get();
    const int bpp = canvas->GetBitsPerPixel();
    if (_shown.comps == 3) {
        // A frame in colour: the canvas is 32 bits, a pixel is 0x00RRGGBB. In the night mode the
        // page goes out in gray: the window is inverted whole below, and a coloured page would be
        // the negative of its colours (red shown as light blue). The frame kept stays in colour.
        const bool night = pbNightMode();
        lvRect clip;
        canvas->GetClipRect(&clip);
        int x0 = clip.left - _pageRc.left, x1 = clip.right - _pageRc.left;
        if (x0 < 0)
            x0 = 0;
        if (x1 > W)
            x1 = W;
        if (x1 > canvas->GetWidth() - _pageRc.left)
            x1 = canvas->GetWidth() - _pageRc.left;
        // (a frame in colour is made on a canvas of 32 bits only; nothing to draw outside the clip)
        for (int y = 0; bpp == 32 && x0 < x1 && y < H; y++) {
            const int cy = _pageRc.top + y;
            if (cy < clip.top || cy >= clip.bottom || cy < 0 || cy >= canvas->GetHeight())
                continue;
            const lUInt8 * from = &_shown.pixels[((size_t)y * W + x0) * 3];
            lUInt32 * to = (lUInt32 *)canvas->GetScanLine(cy) + _pageRc.left;
            if (night) {
                for (int x = x0; x < x1; x++, from += 3) {
                    const lUInt32 level = (from[0] * 77u + from[1] * 150u + from[2] * 29u) >> 8;
                    to[x] = level * 0x010101;
                }
                // (a photograph is not shown as a negative: it keeps its colours)
                for (size_t i = 0; i < _shown.photos.size(); i++) {
                    const PbPixelRect & rc = _shown.photos[i];
                    if (y < rc.y0 || y >= rc.y1)
                        continue;
                    const int end = std::min(rc.x1, x1), begin = std::max(rc.x0, x0);
                    const lUInt8 * px = &_shown.pixels[((size_t)y * W + begin) * 3];
                    for (int x = begin; x < end; x++, px += 3)
                        to[x] = ((lUInt32)px[0] << 16) | ((lUInt32)px[1] << 8) | px[2];
                }
            } else {
                for (int x = x0; x < x1; x++, from += 3)
                    to[x] = ((lUInt32)from[0] << 16) | ((lUInt32)from[1] << 8) | from[2];
            }
        }
    } else if (bpp == 2) {
        // four pixels to a byte, the first one in the high bits
        const int row = (W + 3) >> 2;
        std::vector<lUInt8> packed((size_t)row * H, 0);
        const lUInt8 * src = &_shown.pixels[0];
        for (int y = 0; y < H; y++) {
            lUInt8 * dst = &packed[(size_t)y * row];
            for (int x = 0; x < W; x++)
                dst[x >> 2] |= (lUInt8)((*src++ >> 6) << (6 - ((x & 3) << 1)));
        }
        LVGrayDrawBuf image(W, H, 2, &packed[0]);
        image.DrawTo(canvas, _pageRc.left, _pageRc.top, 0, NULL);
    } else {
        // the pixels are in the depth of the canvas already (toCanvasDepth); a canvas of 32 bits
        // (a colour screen, pb_color.h) takes the 8 bits of gray the page is rendered in
        LVGrayDrawBuf image(W, H, bpp == 32 ? 8 : bpp, &_shown.pixels[0]);
        image.DrawTo(canvas, _pageRc.left, _pageRc.top, 0, NULL);
    }
    // Night mode: the window is inverted whole below. A photograph is inverted here first, and comes out of it as it is;
    // what is drawn over it from now on is not.
    if (pbNightMode())
        for (size_t i = 0; i < _shown.photos.size(); i++) {
            const PbPixelRect & rc = _shown.photos[i];
            canvas->InvertRect(_pageRc.left + rc.x0, _pageRc.top + rc.y0, _pageRc.left + rc.x1, _pageRc.top + rc.y1);
        }
    // the places the search has found on this screen; the frame kept holds the page alone
    if (!_adjust)
        drawLine(canvas);
    if (searching() && !_adjust)
        drawFound(canvas);
    // the status line: drawn when the page is shown, so its clock is the one of this moment;
    // the frame prepared ahead holds the page alone
    drawHead(canvas);
    if (!_adjust && !searching() && !_marks.empty() && isMarked())
        pbDrawRibbon(*canvas, pbRibbonRect(_pageRc, get_screen_dpi()), 0x000000, 0xFFFFFF);
    if (!_adjust && !searching() && pbReturnBarOfPages().isShown()
            && pbReturnBarOfPages().pageShown(_path, _page, pbReturnBarOfPages().place().page, _count))
        pbReturnBarOfPages().draw(*canvas, _pageRc, get_screen_dpi(), lString32::itoa(pbReturnBarOfPages().place().page + 1),
                                  0x000000, 0xFFFFFF);
    if (_adjust)
        drawAdjustPanel(canvas);
    else if (searching())
        drawSearchPanel(canvas);
    // Night mode (the inverse of the display, or a dark page with light text set for the books):
    // the window is drawn as by day and inverted whole, the page with its status line and its
    // panels, as the dictionary window is (CRPbDictionaryView::draw). The frames kept and the
    // one prepared ahead hold the page as the file has it, so the mode changes without reading
    // a page anew. (A tester: over the pages the night mode turned the dictionary window alone.)
    if (pbNightMode())
        canvas->InvertRect(_rect.left, _rect.top, _rect.right, _rect.bottom);
    if (CRLog::isInfoEnabled()) {
        if (drawnNow)
            CRLog::info("perf: picture mode: page %d frame %d drawn now in %.1f ms: page read %.1f, content box %.1f, "
                        "levelling %.1f (turn %+.2f); to the canvas %.1f ms", _page + 1, _frame, t1 - t0, _shown.readMs,
                        _shown.boxMs, _shown.levelMs, _shown.angle, nowMs() - t1);
        else
            CRLog::info("perf: picture mode: page %d frame %d %s in %.1f ms, to the canvas %.1f ms", _page + 1, _frame,
                        how, t1 - t0, nowMs() - t1);
    }
    if (!_adjust) {
        // the reading statistics time the page as they time a page of a book
        PbStatsView::pageOfFileShown(_path, _page, _count);
        armPause();
    }
}

static LVFontRef pageWindowFont(int size)
{
    lString8 face = UnicodeToUtf8(main_win->getProps()->getStringDef(PROP_FONT_FACE, "Liberation Sans"));
    return fontMan->GetFont(size, 400, false, css_ff_sans_serif, face);
}

// ------------------------------------------------------------------------------------ the frame being set
// The buttons of the panel, row by row. The first row shifts the frame: reported from InkPad 4,
// "there is no way to move the frame"; a drag moved it, and nothing on the screen told of that.
enum {
    ADJ_LEFT = 0, ADJ_UP, ADJ_DOWN, ADJ_RIGHT,
    ADJ_ZOOM_OUT, ADJ_ZOOM_IN, ADJ_TURN_BACK, ADJ_TURN,
    ADJ_QUARTER, ADJ_RESET, ADJ_CANCEL, ADJ_DONE,
    ADJ_COUNT
};

// The row above them. The two frames could be set only by opening "Set the frame" on an odd and then on an
// even page, and nothing said so: a reader asked for what was there (issue 3 of the repository).
enum {
    HEAD_ALL = 0, HEAD_SPLIT, HEAD_ALL_COUNT,               // one frame: the words, the button
    HEAD_ODD = 0, HEAD_EVEN, HEAD_JOIN, HEAD_SPLIT_COUNT    // a frame for each parity
};

// The buttons of the panel of the search, from the left.
enum { FIND_CLOSE = 0, FIND_LABEL, FIND_LIST, FIND_PREV, FIND_NEXT, FIND_COUNT };

static const char * const ADJUST_LABELS[ADJ_COUNT] = {
    NULL, NULL, NULL, NULL,          // arrows, drawn
    "\xE2\x88\x92", "+", "\xE2\x88\x92" "0.5\xC2\xB0", "+0.5\xC2\xB0",
    "90\xC2\xB0", NULL, NULL, NULL   // the last three are words: Reset, Cancel, Done
};

/// The frame goes over the page by (sx, sy) pixels of the screen; the picture is turned by angle.
static void shiftFrame(PbPageOwnFrame & frame, float angle, float sx, float sy)
{
    const float a = angle * PI_F / 180.0f;
    const float c = cosf(a), s = sinf(a);
    frame.cx += (sx * c + sy * s) / frame.zoom;
    frame.cy += (-sx * s + sy * c) / frame.zoom;
}

void PbPageWindow::adjustButtons(std::vector<lvRect> & rects)
{
    // three rows of four buttons at the bottom of the window
    rects.clear();
    const int W = _rect.width();
    const int bh = _rect.height() / 14;
    const int top = _rect.bottom - bh * (ADJ_COUNT / 4);
    for (int i = 0; i < ADJ_COUNT; i++) {
        lvRect rc;
        rc.left = _rect.left + W * (i % 4) / 4;
        rc.right = _rect.left + W * (i % 4 + 1) / 4;
        rc.top = top + bh * (i / 4);
        rc.bottom = rc.top + bh;
        rects.push_back(rc);
    }
}

void PbPageWindow::adjustHead(std::vector<lvRect> & rects)
{
    std::vector<lvRect> buttons;
    adjustButtons(buttons);
    const int count = _adjSplit ? (int)HEAD_SPLIT_COUNT : (int)HEAD_ALL_COUNT, W = _rect.width();
    rects.clear();
    for (int i = 0; i < count; i++) {
        lvRect rc = buttons[0];
        rc.bottom = rc.top;
        rc.top -= buttons[0].height();
        rc.left = _rect.left + (_adjSplit ? W * i / 3 : i == HEAD_ALL ? 0 : W * 2 / 3);
        rc.right = _rect.left + (_adjSplit ? W * (i + 1) / 3 : i == HEAD_ALL ? W * 2 / 3 : W);
        rects.push_back(rc);
    }
}

bool PbPageWindow::adjustHeadTouch(int x, int y)
{
    std::vector<lvRect> rects;
    adjustHead(rects);
    const int button = pbButtonAt(rects, x, y);
    if (button >= 0)
        adjustHeadPress(button);
    return button >= 0;
}

void PbPageWindow::adjustHeadPress(int i)
{
    if (!_adjSplit) {
        if (i == HEAD_SPLIT && _count > 1) {
            // both begin with the frame on the screen
            const int par = _adjPage & 1;
            _adjBoth[par ^ 1] = _adjFrame;
            _adjBothAngle[par ^ 1] = _adjAngle;
            _adjSplit = true;
        }
    } else if (i == HEAD_JOIN) {
        // the frame on the screen is that of all pages
        _adjSplit = false;
    } else {
        adjustParity(i == HEAD_EVEN ? 1 : 0);
    }
}

/// The keys over the panel of the frame: Left and Right go through its buttons, Up and Down through its rows, OK presses.
bool PbPageWindow::adjustKey(int command)
{
    const int head = _adjSplit ? (int)HEAD_SPLIT_COUNT : (int)HEAD_ALL_COUNT, count = head + ADJ_COUNT, at = _adjCursor.at();
    switch (command) {
    case PB_CMD_RIGHT:
    case DCMD_PAGEDOWN:
        _adjCursor.move(PB_CMD_RIGHT, count);
        break;
    case PB_CMD_LEFT:
    case DCMD_PAGEUP:
        _adjCursor.move(PB_CMD_LEFT, count);
        break;
    case MCMD_SCROLL_FORWARD:
        _adjCursor.set(at < head ? head + at * 4 / head : at + 4 < count ? at + 4 : (at - head) % 4 * head / 4);
        break;
    case MCMD_SCROLL_BACK:
        _adjCursor.set(at < head ? count - 4 + at * 4 / head : at - head >= 4 ? at - 4 : (at - head) * head / 4);
        break;
    case MCMD_OK:
        if (at < head) {
            const bool split = _adjSplit;
            adjustHeadPress(at);
            if (split != _adjSplit)
                _adjCursor.set(_adjSplit ? ((_adjPage & 1) != 0 ? (int)HEAD_EVEN : (int)HEAD_ODD) : (int)HEAD_SPLIT);
        } else
            adjustPress(at - head);
        break;
    default:
        return false;
    }
    setDirty();
    return true;
}

void PbPageWindow::adjustParity(int parity)
{
    const int page = pbPageOfParity(_page, parity, _count);
    if (page < 0 || (_adjPage & 1) == parity)
        return;
    _adjBoth[parity ^ 1] = _adjFrame;
    _adjBothAngle[parity ^ 1] = _adjAngle;
    _adjFrame = _adjBoth[parity];
    _adjAngle = _adjBothAngle[parity];
    _adjPage = page;
}

void PbPageWindow::drawAdjustPanel(LVDrawBuf * canvas)
{
    std::vector<lvRect> head;
    adjustHead(head);
    for (int i = 0; i < (int)head.size(); i++) {
        const lvRect & rc = head[i];
        pbPanelFrame(canvas, rc);
        const lString32 text = _adjSplit ? tr(i == HEAD_ODD ? "Odd pages" : i == HEAD_EVEN ? "Even pages" : "One for all")
                                         : tr(i == HEAD_ALL ? "One frame for all pages" : "Separate");
        const bool chosen = _adjSplit && i != HEAD_JOIN && (i == HEAD_EVEN) == ((_adjPage & 1) != 0);
        int size = rc.height() * 2 / 5;
        LVFontRef words = pageWindowFont(size);
        while (!words.isNull() && size > 12 && words->getTextWidth(text.c_str(), text.length()) > rc.width() - rc.height() / 2)
            words = pageWindowFont(--size);
        if (chosen) {
            const int pad = rc.height() / 9;
            picFrame(*canvas, lvRect(rc.left + pad, rc.top + pad, rc.right - pad, rc.bottom - pad), picRadius(rc.height() - pad * 2),
                     rc.height() > 90 ? 3 : 2, 0x000000, 0xFFFFFF);
        }
        if (words.isNull())
            continue;
        // (a file of one page has nothing to separate)
        canvas->SetTextColor(!_adjSplit && i == HEAD_SPLIT && _count < 2 ? 0xAAAAAA : 0x000000);
        words->DrawTextString(canvas, rc.left + (rc.width() - words->getTextWidth(text.c_str(), text.length())) / 2,
                              rc.top + (rc.height() - words->getHeight()) / 2, text.c_str(), text.length(), '?', NULL, false);
    }
    std::vector<lvRect> rects;
    adjustButtons(rects);
    LVFontRef font = pageWindowFont(rects[0].height() * 2 / 5);
    if (font.isNull())
        return;
    canvas->SetTextColor(0x000000);
    for (int i = 0; i < ADJ_COUNT; i++) {
        const lvRect & rc = rects[i];
        pbPanelFrame(canvas, rc);
        if (i <= ADJ_RIGHT) {
            pbPanelPicture(canvas, rc, i == ADJ_LEFT ? PIC_PREV : i == ADJ_RIGHT ? PIC_NEXT : i == ADJ_UP ? PIC_UP : PIC_DOWN);
            continue;
        }
        lString32 text = ADJUST_LABELS[i] != NULL ? Utf8ToUnicode(lString8(ADJUST_LABELS[i]))
                       : i == ADJ_RESET ? tr("Reset") : i == ADJ_CANCEL ? tr("Cancel") : tr("Done");
        const int tw = font->getTextWidth(text.c_str(), text.length());
        font->DrawTextString(canvas, rc.left + (rc.width() - tw) / 2, rc.top + (rc.height() - font->getHeight()) / 2,
                             text.c_str(), text.length(), '?', NULL, false);
    }
    head.insert(head.end(), rects.begin(), rects.end());
    _adjCursor.draw(canvas, head);
}

void PbPageWindow::adjustBegin()
{
    const int par = _page & 1;
    _adjPage = _page;
    if (_scale == PB_PAGE_SCALE_OWN && _own[par].set && !zoomed()) {
        // The frame that is set, not the part of the page on the screen: "by frames" shows the lower
        // parts of a page with it, and one of them became the frame of the next pages.
        for (int i = 0; i < 2; i++) {
            _adjBoth[i] = _own[i];
            _adjBothAngle[i] = _angle[i];
        }
        _adjSplit = !pbPageFramesAlike(_own, _angle);
    } else {
        // starts from what is on the screen
        std::vector<PbPageView> frames;
        framesOfPage(_page, frames);
        const PbPageView & view = frames[_frame < (int)frames.size() ? _frame : 0];
        _adjBoth[par].cx = view.cx;
        _adjBoth[par].cy = view.cy;
        _adjBoth[par].zoom = view.zoom;
        _adjBoth[par].set = true;
        _adjBothAngle[par] = view.angle;
        // The odd and the even pages had a frame each before a common scale was chosen: the frame of the
        // other pages is not lost to the one being set.
        _adjSplit = _own[0].set && _own[1].set && !pbPageFramesAlike(_own, _angle);
        _adjBoth[par ^ 1] = _adjSplit ? _own[par ^ 1] : _adjBoth[par];
        _adjBothAngle[par ^ 1] = _adjSplit ? _angle[par ^ 1] : _adjBothAngle[par];
    }
    _adjFrame = _adjBoth[par];
    _adjAngle = _adjBothAngle[par];
    _adjust = true;
    // (the row above has two buttons, or three)
    _adjCursor.set((_adjSplit ? (int)HEAD_SPLIT_COUNT : (int)HEAD_ALL_COUNT) + ADJ_ZOOM_IN);
    panelKeys();
    ClearTimer(pausePassed);
    setDirty();
}

void PbPageWindow::adjustEnd(bool keep)
{
    _adjust = false;
    panelKeys();
    if (keep) {
        const int par = _adjPage & 1;
        _own[par] = _adjFrame;
        _angle[par] = _adjAngle;
        // One frame for all pages goes to both. (The other parity was marked as not set, and its
        // pages went on with the whole content, though the manual promised them this frame.)
        _own[par ^ 1] = _adjSplit ? _adjBoth[par ^ 1] : _adjFrame;
        _angle[par ^ 1] = _adjSplit ? _adjBothAngle[par ^ 1] : _adjAngle;
        _own[0].set = _own[1].set = true;
        _scale = PB_PAGE_SCALE_OWN;
        dropZoom();
        _frame = 0;
        saveState();
    }
    changed();
}

bool PbPageWindow::adjustTouch(int x, int y, CRGUITouchEventType evType)
{
    if (evType == CRTOUCH_DOWN) {
        _touchStart = lvPoint(x, y);
        _touchStarted = true;
        return true;
    }
    if (evType != CRTOUCH_UP || !_touchStarted)
        return true;
    _touchStarted = false;
    std::vector<lvRect> rects;
    adjustButtons(rects);
    const int dx = x - _touchStart.x, dy = y - _touchStart.y;
    const int moved = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    if (moved < _rect.width() / 40) {
        if (adjustHeadTouch(x, y))
            return redrawAfterTouch();
        for (int i = 0; i < ADJ_COUNT; i++)
            if (rects[i].isPointInside(lvPoint(x, y)))
                return adjustPress(i);
        return true;
    }
    // a drag moves the page under the finger: the frame goes the other way
    shiftFrame(_adjFrame, _adjAngle, (float)-dx, (float)-dy);
    return redrawAfterTouch();
}

bool PbPageWindow::adjustPress(int i)
{
            // The frame goes over the page to the side the arrow shows, so what lies there comes
            // into view: a twentieth of the width of the window a step.
            const float step = _rect.width() / 20.0f;
            switch (i) {
            case ADJ_LEFT: shiftFrame(_adjFrame, _adjAngle, -step, 0); break;
            case ADJ_RIGHT: shiftFrame(_adjFrame, _adjAngle, step, 0); break;
            case ADJ_UP: shiftFrame(_adjFrame, _adjAngle, 0, -step); break;
            case ADJ_DOWN: shiftFrame(_adjFrame, _adjAngle, 0, step); break;
            // (a twentieth a step: a tenth was too coarse to fit a column to the screen)
            case ADJ_ZOOM_OUT: _adjFrame.zoom /= 1.05f; break;
            case ADJ_ZOOM_IN: _adjFrame.zoom *= 1.05f; break;
            case ADJ_TURN_BACK: _adjAngle -= 0.5f; break;
            case ADJ_TURN: _adjAngle += 0.5f; break;
            case ADJ_QUARTER: _adjAngle += 90.0f; break;
            case ADJ_RESET: {
                // the whole content, upright
                PbPageSize size;
                PbPageBox box;
                if (_doc->pageSize(_adjPage, size)) {
                    box = PbPageBox(0, 0, size.width, size.height);
                    _doc->contentBox(_adjPage, box);
                    PbPageView view = PbPageDoc::viewOfBox(box, 0, _pageRc.width(), _pageRc.height());
                    _adjFrame.cx = view.cx;
                    _adjFrame.cy = view.cy;
                    _adjFrame.zoom = view.zoom;
                    _adjAngle = 0;
                }
                break;
            }
            case ADJ_CANCEL: adjustEnd(false); return redrawAfterTouch();
            default: adjustEnd(true); return redrawAfterTouch();
            }
            if (_adjAngle > 180.0f)
                _adjAngle -= 360.0f;
            if (_adjAngle <= -180.0f)
                _adjAngle += 360.0f;
            return redrawAfterTouch();
}

bool PbPageWindow::redrawAfterTouch()
{
    // A touch posts no event by itself, and the window manager draws only after an event it has
    // handled (a command, a key): without this one the frame changed and the screen did not.
    setDirty();
    _wm->postEvent(new CRGUIUpdateEvent(false));
    return true;
}

// ------------------------------------------------------------------------------------ input
void PbPageWindow::returnBar(bool back)
{
    if (back)
        goToPage(pbReturnBarOfPages().take().page);
    else
        pbReturnBarOfPages().close();
    setDirty();
    _wm->postEvent(new CRGUIUpdateEvent(false));
}

bool PbPageWindow::placeOf(const lString32 & name, lvRect & rc, lString32 & names)
{
    return (!_adjust && !searching() && pbReturnBarOfPages().placeOf(name, rc, names)) || CRGUIWindowBase::placeOf(name, rc, names);
}

/// A jump made by the reader (the slider, the contents, a page typed, a bookmark, the beginning and the end): the plate leads back.
struct PagesJump {
    PbPageWindow * window;
    int from;
    PagesJump(PbPageWindow * w, bool watch) : window(watch ? w : NULL), from(w->page()) { }
    ~PagesJump()
    {
        // (none of these commands closes the window)
        if (window == NULL || PbPageWindow::instance != window || window->page() == from)
            return;
        PbReturnBar::Place place;
        place.page = from;
        pbReturnBarOfPages().jumped(window->path(), place, window->page());
    }
};

bool PbPageWindow::onTouch(int x, int y, CRGUITouchEventType evType)
{
    if (_adjust)
        return adjustTouch(x, y, evType);
    // the panel of the search takes the taps on it; the page is leafed and tapped as always
    if (searching() && searchTouch(x, y, evType))
        return true;
    PbReturnBar::Part pressed;
    if (!searching() && pbReturnBarOfPages().touch(lvPoint(x, y), evType == CRTOUCH_DOWN, evType == CRTOUCH_UP, pressed)) {
        if (pressed != PbReturnBar::NONE) {
            _touchStarted = false;
            returnBar(pressed == PbReturnBar::BACK);
        }
        return true;
    }
    if (evType == CRTOUCH_DOWN) {
        _touchStart = lvPoint(x, y);
        _touchStarted = true;
        _pinching = false;
        _pinchStart = 0;
        // a lift left untaken by a touch before is not the one of this touch
        pbTouchReleaseTaken();
        return true;
    }
    // The gestures of the control settings, as over a book (a tester: over the pages the swipes
    // at the left and at the right did not set the brightness and the color of the front light
    // as they do over a text; this window took the touch and the lift of a finger only).
    if (evType == CRTOUCH_MOVE) {
        if (_touchStarted && !pbPinching())
            pbFrontLightSwipe(_touchStart.x, _touchStart.y, x, y);
        return true;
    }
    if (evType == CRTOUCH_MULTI_TOUCH) {
        // Two fingers: the page is enlarged or reduced by as much as they moved apart, when they are lifted
        // (PbImageWindow::onTouch does it so with a picture). The setting is the one of the pinch of a book,
        // which changes the size of its font. The lift of the fingers is no tap and no page turn.
        int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        if (pbPinching() && pbTwoFingersAt(x1, y1, x2, y2)) {
            const float d = sqrtf((float)(x2 - x1) * (x2 - x1) + (float)(y2 - y1) * (y2 - y1));
            if (d < 5)
                return true;
            if (_pinchStart <= 0)
                _pinchStart = d;
            // (a palm beside the finger does not move: the tap stays a tap)
            if (_touchStarted && fabsf(d - _pinchStart) >= pbPinchMoves()) {
                _touchStarted = false;
                _pinching = true;
            }
            _pinchNow = d;
        }
        return true;
    }
    if (evType == CRTOUCH_UP && _pinching) {
        _pinching = false;
        const float factor = _pinchStart > 0 ? _pinchNow / _pinchStart : 1.0f;
        if ((factor > 1.08f || factor < 0.92f) && canZoom()) {
            setZoom(_zoom * factor, _fit);
            return redrawAfterTouch();
        }
        return true;
    }
    bool longTap = evType == CRTOUCH_DOWN_LONG;
    if ((evType != CRTOUCH_UP && !longTap) || !_touchStarted)
        return true;
    _touchStarted = false;
    // the finger has set the front light on its way
    if (!longTap && pbTouchReleaseTaken())
        return true;
    CRPropRef props = main_win->getProps();
    const int dx = x - _touchStart.x;
    if (!longTap && (dx < 0 ? -dx : dx) >= _rect.width() * MIN_PAGE_TURN_SWIPE_WIDTH) {
        if (props->getIntDef(PROP_CTRL_PAGE_TURN_SWIPES, 1) == 1)
            _wm->postCommand(dx < 0 ? DCMD_PAGEDOWN : DCMD_PAGEUP, 1);
        return true;
    }
    int zone = getTapZone(x, y, props);
    if (zone != getTapZone(_touchStart.x, _touchStart.y, props))
        return true;
    int command = 0, param = 0;
    getCommandForTapZone(zone, props, longTap, command, param);
    // the zone of the dictionary looks up the word under the finger, as in a book
    if (command == MCMD_DICT) {
        pbShowDictOverPages(true, x, y);
        return true;
    }
    // The zones do what they do in a book (a tester: "the tap zones could work as in the usual
    // mode"; every zone but the page turns opened the list of this window). The command comes
    // back to onCommand, which does it, hands it to the book window or leaves it out.
    if (command != 0)
        _wm->postCommand(command, param);
    return true;
}

bool PbPageWindow::onCommand(int command, int params)
{
    CRLog::info("pages: command %d, %d; page %d frame %d", command, params, _page + 1, _frame);
    PagesJump jump(this, command == MCMD_GO_PAGE_APPLY || command == DCMD_BEGIN || command == DCMD_END
                             || (command >= PB_PAGEVIEW_CMD_PAGE && command <= PB_PAGEVIEW_CMD_LAST)
                             || (command >= PB_TOC_SAFE_CMD_RANGE && command < PB_TOC_SAFE_CMD_RANGE + _count + 1));
    if (_adjust) {
        if (CRMenu::hasCursor() && adjustKey(command))
            return true;
        // the keys of the page turn and Back leave the frame as it was
        if (command == MCMD_CANCEL || command == MCMD_QUIT || command == PB_CMD_MAIN_MENU || command == PB_QUICK_MENU)
            adjustEnd(false);
        return true;
    }
    if (searching() && (command == MCMD_CANCEL || command == MCMD_QUIT)) {
        // Back ends the search first: the file stays open
        searchEnd();
        return true;
    }
    if (searching() && (_findCursor.move(command, FIND_COUNT) || PbPanelCursor::presses(command))) {
        // (the table "panel" of the keys)
        if (PbPanelCursor::presses(command))
            searchPress(_findCursor.at());
        setDirty();
        return true;
    }
    if (searching()) {
        // The keys Up and Down go to the place found before and after, whichever of these
        // commands the key map of the device gives them (none of them does anything else over
        // the pages). The arrows of the panel were the only way, and a reader without a touch
        // screen has nothing to tap them with.
        switch (command) {
        case DCMD_ZOOM_OUT:
        case DCMD_LINEDOWN:
        case MCMD_SCROLL_FORWARD:
        case MCMD_NEXT_ITEM:
            searchMove(1);
            setDirty();
            return true;
        case DCMD_ZOOM_IN:
        case DCMD_LINEUP:
        case MCMD_SCROLL_BACK:
        case MCMD_PREV_ITEM:
            searchMove(-1);
            setDirty();
            return true;
        default:
            break;
        }
    }
    if (command >= PB_TOC_SAFE_CMD_RANGE && command < PB_TOC_SAFE_CMD_RANGE + _count + 1) {
        goToPage(command - PB_TOC_SAFE_CMD_RANGE - 1);
        return true;
    }
    if (command == PB_SEARCHLIST_CMD_CLOSE) {
        // the list of the places was left: the page as it was
        setDirty();
        return true;
    }
    if (command >= PB_SEARCHLIST_CMD_ITEM && command <= PB_SEARCHLIST_CMD_LAST) {
        foundListChosen(command - PB_SEARCHLIST_CMD_ITEM);
        setDirty();
        return true;
    }
    if (PbTocList::isTocListCommand(command)) {
        PbTocList::instance().onCommand(_wm, command, params);
        return true;
    }
    if (command >= PB_PAGEVIEW_CMD_SCALE && command < PB_PAGEVIEW_CMD_SCALE + PB_PAGE_SCALE_COUNT) {
        _scale = command - PB_PAGEVIEW_CMD_SCALE;
        // a scale of the list is the scale of every file; the own frame is of this file alone
        if (_scale != PB_PAGE_SCALE_OWN) {
            _commonScale = _scale;
            setCommon(PROP_POCKETBOOK_PAGES_SCALE, _scale);
        }
        dropZoom();
        _frame = 0;
        saveState();
        changed();
        return true;
    }
    if (command >= PB_PAGEVIEW_CMD_PAGE && command <= PB_PAGEVIEW_CMD_LAST) {
        size_t index = (size_t)(command - PB_PAGEVIEW_CMD_PAGE);
        if (index < _marks.size())
            goToPage(_marks[index]);
        return true;
    }
    switch (command) {
    case DCMD_PAGEDOWN:
        // "Next 10 pages" of a tap zone or a key goes by pages, as in a book (it turned one
        // page or one frame, as "Next page" does)
        if (params > 1)
            goToPage(_page + params < _count ? _page + params : _count - 1);
        else
            turn(1);
        return true;
    case DCMD_PAGEUP:
        if (params > 1)
            goToPage(_page > params ? _page - params : 0);
        else
            turn(-1);
        return true;
    case DCMD_MOVE_BY_CHAPTER: {
        // "Next chapter" and "Previous chapter" of a tap zone or a key: the chapters are those
        // of the marks of the status line (the contents of the file)
        LVArray<int> bounds;
        sectionBounds(bounds);
        const int count = _count;
        int target = -1;
        for (int i = 0; i < bounds.length(); i++) {
            const int page = (int)((lInt64)bounds[i] * count / 10000);
            if (params > 0 && page > _page) {
                target = page;
                break;
            }
            if (params < 0 && page < _page)
                target = page;
        }
        // before the first chapter there is the beginning of the file
        if (params < 0 && target < 0 && _page > 0)
            target = 0;
        if (target >= 0)
            goToPage(target);
        return true;
    }
    case PB_CMD_STATUS_LINE:
        // The status line turned on and off by a tap zone or a key, as over a book: the pages
        // have had the line since 0.0.8.2, and this action was still left out with those that
        // act on the text of a book. The setting is the one of the books (off, at the top or at the bottom).
        main_win->applySetting(PROP_STATUS_LINE, lString32::itoa(pbStatusLineToggled()));
        setupHead();
        setDirty();
        return true;
    case PB_CMD_INVERT_DISPLAY:
        // the inverse of the display is a setting of the books; the pages are drawn by it too
        main_win->onCommand(command, params);
        setDirty();
        return true;
    case DCMD_ZOOM_IN:
    case DCMD_ZOOM_OUT:
        // in a book these actions change the size of the font
        zoomStep(command == DCMD_ZOOM_IN ? ZOOM_IN : ZOOM_OUT);
        return true;
    case DCMD_BEGIN:
        goToPage(0);
        return true;
    case DCMD_END:
        goToPage(_count - 1);
        return true;
    case PB_QUICK_MENU:
        // the menu of a book: the touch menu with the icons and the page bar where the skin has
        // it, the menu of nine cells elsewhere. It asks this window for the pages, the chapters
        // and the bookmark (cr3pocketbook.cpp, tmPages); what is chosen in it comes here as the
        // command of the action.
        return main_win->onCommand(command, params);
    case PB_PAGEVIEW_CMD_MENU:
        showMenu();
        return true;
    case MCMD_MAIN_MENU:
        // the main menu of the reader, as over a book, its first item "View as a book" (a
        // tester: the list of the view of a page came in its place, the same as the icon of the
        // touch menu opens, and the keys did one thing in a book and another here)
        main_win->showMainMenu();
        return true;
    case PB_CMD_MAIN_MENU:
        // the menu of the firmware, as in a book
        return main_win->onCommand(command, params);
    case PB_PAGEVIEW_CMD_CLOSE:
        setDirty();
        return true;
    case PB_PAGEVIEW_CMD_CONTENTS:
    case PB_CMD_CONTENTS:
        showContents();
        return true;
    case PB_PAGEVIEW_CMD_GOTO:
    case MCMD_GO_PAGE:
        // the page typed comes back as MCMD_GO_PAGE_APPLY
        pbAskPage(_page + 1, false);
        return true;
    case PB_PAGEVIEW_CMD_SCALE_LIST:
        showScaleList();
        return true;
    case PB_PAGEVIEW_CMD_LEAFING:
        // next page at once, by frames, as a ribbon, and round again; the leafing of every file
        _leafing = _leafing == PB_PAGE_LEAF_PAGE ? PB_PAGE_LEAF_FRAMES
                   : _leafing == PB_PAGE_LEAF_FRAMES ? PB_PAGE_LEAF_RIBBON : PB_PAGE_LEAF_PAGE;
        setCommon(PROP_POCKETBOOK_PAGES_LEAFING, _leafing);
        dropZoom();
        _frame = 0;
        saveState();
        changed();
        showMenu();
        return true;
    case PB_PAGEVIEW_CMD_ADJUST:
        adjustBegin();
        return true;
    case PB_PAGEVIEW_CMD_MARK:
        toggleMark();
        setDirty();
        _wm->postEvent(new CRGUIUpdateEvent(false));
        return true;
    case PB_CMD_SET_BOOKMARK: {
        const std::map<int, std::string>::const_iterator named = _markNames.find(markPage());
        if (isMarked() && named != _markNames.end() && !named->second.empty()) {
            pbAskUnmark(Utf8ToUnicode(named->second.c_str()));
            return true;
        }
    }
    // fallthrough
    case PB_CMD_UNSET_BOOKMARK:
        if (command == PB_CMD_UNSET_BOOKMARK && !isMarked())
            return true;    // ("Delete bookmark" on a page without one set it)
        // a long tap on the bookmark icon of the touch menu, or the action of a key
        toggleMark();
        setDirty();
        _wm->postEvent(new CRGUIUpdateEvent(false));
        return true;
    case PB_PAGEVIEW_CMD_MARKS:
    case MCMD_BOOKMARK_LIST_GO_MODE:
        showMarks(true);
        return true;
    case MCMD_BOOKMARK_LIST:
        // as in a book: the list to set a bookmark
        showMarks(false);
        return true;
    case PB_PAGEVIEW_CMD_MARK_GO:
    case PB_PAGEVIEW_CMD_MARK_SAVE:
    case PB_PAGEVIEW_CMD_MARK_DELETE:
    case PB_PAGEVIEW_CMD_MARK_NAME:
    case PB_PAGEVIEW_CMD_MARK_NEW:
        markCommand(command, params);
        return true;
    case PB_PAGEVIEW_CMD_MARK_NAME_APPLY: {
        lString32 name = Utf8ToUnicode(lString8(markNameText));
        if (markNameNew) {
            // the page shown into the place, as "Set bookmark" did it, and its name when one was
            // typed; the page again. A page that has its bookmark already keeps the name it has
            // when nothing was typed.
            const bool marked = isMarked();
            markCommand(PB_PAGEVIEW_CMD_MARK_SAVE, markNamePlace);
            if (!marked || !pbMarkNameClean(markNameText).empty())
                setMarkName(markPage(), name);
            setDirty();
            return true;
        }
        setMarkName(markNamePage, name);
        showMarks(markNameGoMode);
        return true;
    }
    case PB_PAGEVIEW_CMD_MARK_NAME_CANCEL:
        // the keyboard was left: nothing is set or changed, the list again, as it was
        showMarks(markNameGoMode);
        return true;
    case PB_PAGEVIEW_CMD_INFO:
    case MCMD_ABOUT:
        showInfo();
        return true;
    case MCMD_GO_PAGE_APPLY:
        // the page bar of the touch menu and its number box: a page from 1
        goToPage(params < 1 ? 0 : params > _count ? _count - 1 : params - 1);
        return true;
    case MCMD_DICT:
        // the icon of the touch menu, a key: the first word of the screen (a page without text:
        // the word is typed)
        pbShowDictOverPages(false, 0, 0);
        return true;
    case MCMD_SEARCH:
        // The search in the text of the pages (a tester hoped for it in a PDF and a DjVu with a
        // text layer). The keyboard is the one of the search of a book, opened by the book window;
        // what was typed comes here as MCMD_SEARCH_FINDFIRST, this window being the top one.
        return main_win->onCommand(command, params);
    case MCMD_SEARCH_FINDFIRST:
        if (params)
            searchStart(pbSearchTyped());
        setDirty();
        return true;
    case MCMD_CITE:
        notInOriginal(command);
        return true;
    case MCMD_CITES_LIST:
        // the pages have no citations of their own: those of all books at once
        return main_win->onCommand(PB_CMD_ALL_QUOTES, 0);
    case PB_CMD_PDF_PAGES:
        // "View as a book" of the main menu, and the action "Book or original" of a tap zone
        // or a key (in a book it shows the original): on a page without text nothing to do
        if (!canBeBook()) {
            lString8 text = UnicodeToUtf8(lString32(_("The page has no text: the file is read as its pages only.")));
            Message(ICON_INFORMATION, const_cast<char *>("CoolReader"), const_cast<char *>(text.c_str()), 3000);
            return true;
        }
        // fall through
    case PB_PAGEVIEW_CMD_AS_BOOK: {
        saveState();
        if (!pbPdfBookKept(_path)) {
            // made by a process of its own; the pages stay as they are until it is there
            const bool begun = pbPdfBookBegin(_path);
            const PbBookJobState state = begun ? pbBookJobWait(PB_BOOK_SOON_MS) : PB_JOB_FAILED;
            if (state == PB_JOB_WORKS) {
                pbBookWaitShow(_wm, _path, PB_WAIT_PAGES);
                _wm->postEvent(new CRGUIUpdateEvent(false));
                return true;
            }
            pbBookJobStop("it is over");
            if (state != PB_JOB_MADE) {
                pbBookWaitDone(_path, PB_WAIT_PAGES, false);
                return true;
            }
        }
        // the window goes; the book window takes the book made of the file
        CRGUIWindowManager * wm = _wm;
        const lString32 path = _path;
        const int page = _page;
        // the same file in another view: no place sent or asked for the change
        PbKosync::instance().hold(true);
        wm->closeWindow(this);
        if (!pbPdfBookFromPages(wm, path, page)) {
            // no book could be made: the pages again
            setMode(path, PB_PAGE_MODE_PAGES);
            if (open(wm, path))
                wm->update(true);
        }
        PbKosync::instance().hold(false);
        return true;
    }
    case PB_PAGEVIEW_CMD_SETTINGS:
        return main_win->onCommand(MCMD_SETTINGS, 0);
    case MCMD_SETTINGS_APPLY: {
        // The settings menu was left: the book window applies the settings, and the pages take
        // what is theirs (the orientation of the pages, the page number, the status line). The
        // menu closes before this command comes, so reactivated() had seen the settings as they
        // were: the owner chose "Orientation of the pages" and nothing happened until another
        // menu was opened and closed.
        const bool done = main_win->onCommand(command, params);
        reactivated();
        return done;
    }
    case PB_PAGEVIEW_CMD_EXIT:
    case MCMD_CANCEL:
    case MCMD_QUIT:
        saveState();
        // the home screen first, the file is saved behind it
        if (pbQuitViaBackground())
            return true;
        _wm->closeAllWindows();
        return true;
    default:
        break;
    }
    // What belongs to a book and its text has nothing to act on here. The rest (the settings
    // menu and what it posts, the front light, the rotation of the screen, the full update, the
    // standby...) is the business of the book window, as in the book mode.
    switch (command) {
    case MCMD_LONG_FORWARD:
        goToPage(_page + 10 < _count ? _page + 10 : _count - 1);
        return true;
    case MCMD_LONG_BACK:
        goToPage(_page > 10 ? _page - 10 : 0);
        return true;
    default:
        break;
    }
    if (leavesOut(command))
        return true;
    return main_win->onCommand(command, params);
}

bool PbPageWindow::leavesOut(int command)
{
    // the commands of the book view (lvdocview.h) end where those of the main menu start
    if (command >= 100 && command < MAIN_MENU_COMMANDS_START)
        return true;
    // Not here: the list of the recent books with the book opened from it, the manual and the
    // table of the keys. They do not act on the text of a book, and over the pages they do what
    // they do over a book (a tester; they were left out with the rest). The book window does
    // them; a book of the list closes the window of the pages first (CRPocketBookDocView::onCommand).
    switch (command) {
    case MCMD_GO_LINK:
    case MCMD_GO_LINK_APPLY:
    case MCMD_DICT_VKEYBOARD:
    case MCMD_DICT_FIND:
    case MCMD_NEXT_MODE:
    case MCMD_PREV_MODE:
    case MCMD_KBD_NEXTLAYOUT:
    case MCMD_KBD_PREVLAYOUT:
    case PB_CMD_SELECT_DICT:
    case PB_CMD_TRANSLATE:
    case PB_CMD_BOOKMARK_REMOVE:
    case PB_CMD_CLEAR_CACHE:
    // a citation is taken from the text of a book (the list of them is another thing: MCMD_CITES_LIST)
    case MCMD_CITE:
    case PB_CMD_PAGE_PICTURE:
        return true;
    default:
        return false;
    }
}

// ------------------------------------------------------------------------------------ as a book
const std::vector<PbPageTocEntry> & PbPageWindow::toc()
{
    if (!_tocRead) {
        _doc->contents(_toc);
        _tocRead = true;
    }
    return _toc;
}

int PbPageWindow::markPage()
{
    if (leafing() != PB_PAGE_LEAF_RIBBON)
        return _page;
    // A tester: in the ribbon the bookmark went to the page whose part is at the top of the
    // screen, though most of the screen was the next page. The rows of each page on the screen,
    // as drawRibbon lays the strips out (see screenEnd).
    const int H = _pageRc.height(), count = _count, gap = ribbonGap();
    int best = _page, bestRows = -1, y = 0;
    for (int p = _page; p < count && y < H; p++) {
        PbPageStrip strip;
        stripOfPage(p, strip);
        int from = p == _page ? _frame : 0;
        if (from >= strip.height)
            from = strip.height - 1;
        if (from < 0)
            from = 0;
        const int rest = strip.height - from;
        const int rows = rest < H - y ? rest : H - y;
        if (rows > bestRows) {
            best = p;
            bestRows = rows;
        }
        y += rest + gap;
    }
    return best;
}

bool PbPageWindow::isMarked()
{
    const int page = markPage();
    for (size_t i = 0; i < _marks.size(); i++)
        if (_marks[i] == page)
            return true;
    return false;
}

void PbPageWindow::toggleMark()
{
    const int page = markPage();
    bool found = false;
    for (size_t i = 0; i < _marks.size(); i++)
        if (_marks[i] == page) {
            _marks.erase(_marks.begin() + i);
            found = true;
            break;
        }
    if (!found) {
        size_t at = 0;
        while (at < _marks.size() && _marks[at] < page)
            at++;
        _marks.insert(_marks.begin() + at, page);
    }
    saveState();
}

lString32 PbPageWindow::chapterName(int page)
{
    // the last entry of the contents that starts at this page or before it
    const std::vector<PbPageTocEntry> & t = toc();
    const PbPageTocEntry * found = NULL;
    for (size_t i = 0; i < t.size(); i++)
        if (t[i].page >= 0 && t[i].page <= page && (found == NULL || t[i].page >= found->page))
            found = &t[i];
    return found ? Utf8ToUnicode(found->title.c_str()) : lString32::empty_str;
}

void PbPageWindow::sectionBounds(LVArray<int> & bounds)
{
    bounds.clear();
    const std::vector<PbPageTocEntry> & t = toc();
    const int count = _count;
    if (count < 1)
        return;
    // The chapters are the entries of the top level; a file that hangs everything under one top
    // entry (the title of the book) gives the level under it.
    int level = 0, tops = 0;
    for (size_t i = 0; i < t.size(); i++)
        if (t[i].level == 0)
            tops++;
    if (tops < 2)
        level = 1;
    std::vector<int> pages;
    for (size_t i = 0; i < t.size(); i++)
        if (t[i].level <= level && t[i].page > 0 && t[i].page < count)
            pages.push_back(t[i].page);
    std::sort(pages.begin(), pages.end());
    int last = -1;
    for (size_t i = 0; i < pages.size(); i++) {
        // rounded up, so that the bound taken back to a page is the page of the entry
        const int b = (int)(((lInt64)pages[i] * 10000 + count - 1) / count);
        if (b > last)
            bounds.add(b);
        last = b;
    }
}

lString32 PbPageWindow::progressText(int page, bool tillChapterEnd)
{
    const int count = _count;
    lString32 text = lString32::itoa(page + 1) + U" / ";
    if (tillChapterEnd) {
        LVArray<int> bounds;
        sectionBounds(bounds);
        int left = 0;
        for (int i = 0; i < bounds.length(); i++) {
            const int start = (int)(((lInt64)bounds[i] * count) / 10000);
            if (start >= page) {
                left = start - page;
                if (i != bounds.length() - 1)
                    left++;
                break;
            }
        }
        if (left + page + 1 != count)
            text << lString32::itoa(left) << U" / ";
    }
    return text + lString32::itoa(count);
}

// The status line: the settings of the one of a book are given to a view of the engine made for
// it, which draws the line as it draws it over a book.
void PbPageWindow::setupHead()
{
    if (_head == NULL) {
        _head = new LVDocView(_wm->getScreen()->getCanvas()->GetBitsPerPixel());
        _head->setVisiblePageCount(1);
        // (those of the line of a book; the window manager has the larger ones, for the titles of the windows)
        _head->setBatteryIcons(main_win->getDocView()->getBatteryIcons());
        // the title the file names, or the name of the file
        std::string title, author;
        _doc->info(title, author);
        lString32 name = Utf8ToUnicode(title.c_str());
        name.trim();
        if (name.empty())
            name = LVExtractFilenameWithoutExtension(_path);
        _head->getDocProps()->setString(DOC_PROP_TITLE, name);
        _head->getDocProps()->setString(DOC_PROP_AUTHORS, Utf8ToUnicode(author.c_str()));
        // the marks of the chapters come from the contents of the file
        sectionBounds(_head->getSectionBounds(10000, 32, true));
    }
    static const char * const names[] = {
        PROP_STATUS_LINE, PROP_STATUS_FONT_COLOR, PROP_STATUS_FONT_FACE, PROP_STATUS_FONT_SIZE,
        PROP_STATUS_FONT_EMBOLDEN, PROP_SHOW_TIME, PROP_SHOW_TIME_12HOURS, PROP_TIME_FORMAT, PROP_SHOW_TITLE,
        PROP_STATUS_CHAPTER_MARKS, PROP_SHOW_BATTERY, PROP_SHOW_BATTERY_PERCENT, PROP_SHOW_PAGE_COUNT,
        PROP_SHOW_PAGE_NUMBER, PROP_SHOW_CHAPTER_PAGES_REMAIN, PROP_SHOW_POS_PERCENT,
        PROP_ROUNDED_CORNERS_MARGIN, NULL
    };
    CRPropRef all = main_win->getProps();
    CRPropRef part = LVCreatePropsContainer();
    for (int i = 0; names[i]; i++) {
        lString32 value;
        if (all->getString(names[i], value))
            part->setString(names[i], value);
    }
    _head->propsApply(part);
    _head->Resize(_rect.width(), _rect.height());
    // The font of the line (size, face, bold) is made anew by the view when it lays out the book it
    // holds, and propsApply only asks for that. The view holds no book that is ever laid out, so
    // it is asked here: the percent of the view did it before alpha3, when the line still asked
    // the view for its place.
    _head->checkRender();
    layout();
}

void PbPageWindow::layout()
{
    lvRect rc = _rect;
    if (_head != NULL) {
        const int h = _head->getPageHeaderHeight();
        // 1: at the top, 2: at the bottom (PAGE_HEADER_POS_* of lvdocview.cpp)
        const int pos = _head->getPageheaderPosition();
        if (h > 0 && h < rc.height() / 4) {
            if (pos == 1)
                rc.top += h;
            else if (pos == 2)
                rc.bottom -= h;
        }
    }
    // The panel of the search stands under the page, not over it: a place found in the last
    // lines of a page is not hidden by it.
    _findPanel = searching() ? searchPanelHeight() : 0;
    rc.bottom -= _findPanel;
    const bool resized = rc.width() != _pageRc.width() || rc.height() != _pageRc.height();
    if (!resized) {
        _pageRc = rc;
        return;
    }
    // The place inside the page stays where it was, counted for the new size: the frame at the
    // same share of the frames of the page, the row of the ribbon at the same share of the page.
    // It went back to the top of the page. A file with an orientation of its own is laid out in
    // that of the books first, its place read, and the screen turned after: a tester saw the
    // file open one screen back, the first frame of the page where the second had been read.
    const int oldWidth = _pageRc.width();
    int oldFrames = 0;
    PbPageOwnFrame middle;
    int middlePage = _page;
    const bool byMiddle = enlarged() && oldWidth > 0 && _pageRc.height() > 0 && middleOfScreen(middlePage, middle);
    if (_frame > 0 && leafing() != PB_PAGE_LEAF_RIBBON && oldWidth > 0 && _pageRc.height() > 0) {
        std::vector<PbPageView> frames;
        framesOfPage(_page, frames);
        oldFrames = (int)frames.size();
    }
    _pageRc = rc;
    if (byMiddle)
        // (the frames of an enlarged page lie in rows and columns: a share of their number is another place)
        _frame = placeOf(middlePage, middle);
    else if (_frame > 0 && leafing() == PB_PAGE_LEAF_RIBBON && oldWidth > 0)
        _frame = (int)((lInt64)_frame * rc.width() / oldWidth);
    else if (oldFrames > 1) {
        std::vector<PbPageView> frames;
        framesOfPage(_page, frames);
        _frame = pbPageFrameAfterResize(_frame, oldFrames, (int)frames.size());
    } else
        _frame = 0;
    changed();
}

void PbPageWindow::drawHead(LVDrawBuf * canvas)
{
    if (_head == NULL || _pageRc.height() + _findPanel >= _rect.height())
        return;
    lvRect band = _rect;
    if (_pageRc.top > _rect.top)
        band.bottom = _pageRc.top;
    else
        band.top = _pageRc.bottom + _findPanel;
    canvas->FillRect(band.left, band.top, band.right, band.bottom, 0xFFFFFF);
    int charge = 0;
    bool charging = false;
    if (_wm->getBatteryStatus(charge, charging))
        _head->setBatteryState(charging ? CR_BATTERY_STATE_CHARGING : CR_BATTERY_STATE_DISCHARGING,
                               charging ? CR_BATTERY_CHARGER_USB : CR_BATTERY_CHARGER_NO, charge);
    lvRect rc;
    _head->getPageHeaderRectangle(1, rc);
    rc.left += _rect.left;
    rc.right += _rect.left;
    rc.top += _rect.top;
    rc.bottom += _rect.top;
    // The place in the file is given to the view, counted as that of a book is (the page from 0
    // by the number of pages): its own place is that of the empty book it holds, with which the
    // bar of the line was never filled and the percent had to be left out.
    const int count = _count;
    const int shown = _adjust ? _adjPage : _page;
    _head->drawPageHeader(canvas, rc, shown, _head->getPageHeaderInfo(), count,
                          count > 0 ? (int)((lInt64)shown * 10000 / count) : 0);
}

/// What the file tells of itself, as "Book info" of a book does.
void PbPageWindow::showInfo()
{
    // The sections of "Book info" of a book, in its order (V3DocViewWin::showAboutDialog): the
    // status, the file, the book, the program and the debug information. The window had one
    // list without the last two (a tester: no information on the program and none for
    // debugging, which a text book shows).
    lString8 rows;
    addPropLine(rows, _("Current page"), lString32::itoa(_page + 1));
    addPropLine(rows, _("Total pages"), lString32::itoa(_count));
    int charge = 0;
    bool charging = false;
    if (_wm->getBatteryStatus(charge, charging))
        addPropLine(rows, _("Battery state"), charging ? lString32(_("charging...")) : lString32::itoa(charge) + "%");
    addPropLine(rows, _("Current Time"), main_win->getDocView()->getTimeString());
    addPropLine(rows, _("Current chapter"), chapterName(_page));
    lString8 txt;
    txt << "<table><col width=\"34%\"/><col width=\"66%\"/>\n";
    addInfoSection(txt, rows, _("Status"));
    rows.clear();
    addPropLine(rows, _("File name"), LVExtractFilename(_path));
    addPropLine(rows, _("File path"), LVExtractPath(_path));
    struct stat st;
    if (stat(UnicodeToUtf8(_path).c_str(), &st) == 0)
        addPropLine(rows, _("File size"), lString32::itoa((unsigned int)st.st_size));
    addPropLine(rows, _("File format"), lString32(_kind == PB_PAGEDOC_PDF ? "PDF" : "DjVu"));
    PbPageSize size;
    if (_doc->pageSize(_page, size) && size.dpi > 0) {
        // in millimetres, as paper is named
        lString32 mm;
        mm << lString32::itoa((int)(size.width * 25.4f / size.dpi + 0.5f)) << U" x "
           << lString32::itoa((int)(size.height * 25.4f / size.dpi + 0.5f)) << U" mm";
        addPropLine(rows, _("Page size"), mm);
    }
    addInfoSection(txt, rows, _("File info"));
    rows.clear();
    std::string title, author;
    _doc->info(title, author);
    addPropLine(rows, C_("Book", "Title"), Utf8ToUnicode(title.c_str()));
    addPropLine(rows, _("Author(s)"), Utf8ToUnicode(author.c_str()));
    addInfoSection(txt, rows, _("Book info"));
    main_win->addProgramInfo(txt);
    txt << "</table>\n";
    txt = CRViewDialog::makeFb2Xml(txt);
    CRViewDialog * dlg = new CRViewDialog(_wm, tr("Book info"), txt, lvRect(), true, true);
    dlg->getDocView()->setVisiblePageCount(1);
    dlg->getDocView()->setFontSize(main_win->getProps()->getIntDef(PROP_FILE_PROPS_FONT_SIZE, 22));
    _wm->activateWindow(dlg);
}

// ------------------------------------------------------------------------------------ lists
void PbPageWindow::showMenu()
{
    // What belongs to the view of a page. The contents, the bookmarks, the settings, the rotation
    // and the way home are where a book has them, in the menu of the reader; they were rows here.
    lvRect rc = _wm->getScreen()->getRect();
    lString32 caption = tr(_kind == PB_PAGEDOC_PDF ? "PDF" : "DjVu");
    OpdsMenu * menu = new OpdsMenu(_wm, caption, rc, false);
    menu->setPanel(true);   // over the page on a large screen, as the settings
    menu->setupRows(true);
    menu->setCloseCommand(PB_PAGEVIEW_CMD_CLOSE);
    // The search of the text of the pages. The touch menu has this list where a book has the
    // icon of the search (cr3pocketbook.cpp, tmIcon), so the search is the first row of it.
    menu->add(MCMD_SEARCH, tr("Search"), tr("In the text of the file: a PDF with text, a DjVu with a text layer"));
    // (scaleName gives the name translated already: translated once more, a Russian name was
    // looked for past the end of the translations and the program fell)
    menu->add(PB_PAGEVIEW_CMD_SCALE_LIST, tr("Scale") + U": " + Utf8ToUnicode(lString8(scaleName(_scale))));
    menu->add(PB_PAGEVIEW_CMD_LEAFING,
              tr("Leafing") + U": " + tr(_leafing == PB_PAGE_LEAF_FRAMES ? "By frames"
                                         : _leafing == PB_PAGE_LEAF_RIBBON ? "As a ribbon" : "Next page at once"),
              _leafing == PB_PAGE_LEAF_FRAMES ? tr("The frames of a page one after another, then the next page")
              : _leafing == PB_PAGE_LEAF_RIBBON ? tr("The pages one under another; a page turn moves on by a screen")
              : tr("A page turn shows the same frame of the next page"));
    menu->add(PB_PAGEVIEW_CMD_ADJUST, tr("Set the frame"),
              _scale != PB_PAGE_SCALE_OWN ? tr("Zoom, position and turn of the page; kept for the next pages")
              : pbPageFramesAlike(_own, _angle) ? tr("One for all pages")
              : tr("One for the odd and one for the even pages"));
    // a file whose page has text (a PDF with text, a DjVu with a text layer) can be read as a
    // book: the text in the fonts of the reader, with the dictionary, the search and the citations
    CRLog::info("pages: list of the view: asking page %d for its text", _page + 1);
    const bool hasText = pageHasText();
    CRLog::info("pages: list of the view: text %d", hasText ? 1 : 0);
    if (hasText)
        menu->add(PB_PAGEVIEW_CMD_AS_BOOK, tr("View as a book"),
                  tr("The text of the file in the fonts of the reader, from this page"));
    menu->add(PB_PAGEVIEW_CMD_GOTO, tr("Go to page"),
              tr("Page") + U" " + lString32::itoa(_page + 1) + U" / " + lString32::itoa(_count));
    menu->add(PB_PAGEVIEW_CMD_INFO, tr("Book info"));
    menu->add(PB_PAGEVIEW_CMD_EXIT, tr("Close the book"));
    activate(_wm, menu);
    CRLog::info("pages: list of the view: shown");
}

void PbPageWindow::showScaleList()
{
    lvRect rc = _wm->getScreen()->getRect();
    OpdsMenu * menu = new OpdsMenu(_wm, tr("Scale"), rc, false);
    menu->setPanel(true);
    menu->setupRows(true);
    menu->setCloseCommand(PB_PAGEVIEW_CMD_CLOSE);
    static const char * const notes[PB_PAGE_SCALE_COUNT] = {
        _("The page with its margins, whole in the screen"),
        _("The page as wide as the screen"),
        _("The margins cut off, the content whole in the screen"),
        _("The margins cut off, the content as wide as the screen"),
        _("The frame you have set: zoom, position and turn"),
        _("A crooked scan: each page turned level by itself, its margins cut off")
    };
    // in the order of the list: the automatic scale stands with the other ready ones, the own frame last
    static const int order[PB_PAGE_SCALE_COUNT] = {
        PB_PAGE_SCALE_PAGE, PB_PAGE_SCALE_WIDTH, PB_PAGE_SCALE_CONTENT, PB_PAGE_SCALE_CONTENT_WIDTH,
        PB_PAGE_SCALE_AUTO, PB_PAGE_SCALE_OWN
    };
    const int par = _page & 1;
    for (int n = 0; n < PB_PAGE_SCALE_COUNT; n++) {
        const int i = order[n];
        // the own frame is offered once it is set
        if (i == PB_PAGE_SCALE_OWN && !_own[par].set && !_own[par ^ 1].set)
            continue;
        // (the names and the notes are translated already)
        OpdsItem * item = new OpdsItem(menu, PB_PAGEVIEW_CMD_SCALE + i, Utf8ToUnicode(lString8(scaleName(i))),
                                       Utf8ToUnicode(lString8(notes[i])));
        item->mark = i == _scale;
        menu->addItem(item);
    }
    activate(_wm, menu);
}

// ------------------------------------------------------------------------------------ dictionary
// The words of the screen: the parts of pages on it (one frame; in the ribbon the end of a page and
// the beginning of the next), each drawn as a frame is (PbPageDoc::render), so a word of the text
// of a page goes to the screen by the frame of its part (PbPageDoc::toBuffer). A tester: "the
// dictionaries with the text layer in the view of the original"; the layer of a PDF or a DjVu has
// the place of every word on the page.
void PbPageWindow::screenParts(std::vector<ScreenPart> & parts)
{
    typedef ScreenPart Part;
    parts.clear();
    const int H = _pageRc.height();
    if (leafing() == PB_PAGE_LEAF_RIBBON) {
        // as drawRibbon lays the strips out
        const int count = _count, gap = ribbonGap();
        int y = 0;
        for (int p = _page; y < H && p < count; p++) {
            PbPageStrip strip;
            stripOfPage(p, strip);
            int from = p == _page ? _frame : 0;
            if (from >= strip.height)
                from = strip.height - 1;
            if (from < 0)
                from = 0;
            int rows = strip.height - from;
            if (rows > H - y)
                rows = H - y;
            if (rows > 0) {
                // as renderStrip makes the frame of the rows
                const float a = strip.angle * 3.14159265f / 180.0f;
                const float c = cosf(a), s = sinf(a);
                const float qy = strip.qy0 + (from + from + rows) * 0.5f / strip.zoom;
                Part part;
                part.page = p;
                part.rc = lvRect(_pageRc.left, _pageRc.top + y, _pageRc.right, _pageRc.top + y + rows);
                part.view.cx = strip.qcx * c + qy * s;
                part.view.cy = -strip.qcx * s + qy * c;
                part.view.zoom = strip.zoom;
                part.view.angle = strip.angle;
                parts.push_back(part);
            }
            y += rows + gap;
        }
    } else {
        std::vector<PbPageView> frames;
        framesOfPage(_page, frames);
        Part part;
        part.page = _page;
        part.rc = _pageRc;
        part.view = frames[_frame >= 0 && _frame < (int)frames.size() ? _frame : 0];
        parts.push_back(part);
    }
}

bool PbPageWindow::boxOnPart(const ScreenPart & part, const PbPageBox & b, lvRect & rc)
{
    const int w = part.rc.width(), h = part.rc.height();
    // the box of the four corners of the rectangle on the screen
    float xs[4], ys[4];
    PbPageDoc::toBuffer(part.view, w, h, b.x0, b.y0, xs[0], ys[0]);
    PbPageDoc::toBuffer(part.view, w, h, b.x1, b.y0, xs[1], ys[1]);
    PbPageDoc::toBuffer(part.view, w, h, b.x0, b.y1, xs[2], ys[2]);
    PbPageDoc::toBuffer(part.view, w, h, b.x1, b.y1, xs[3], ys[3]);
    float x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
    for (int n = 1; n < 4; n++) {
        x0 = xs[n] < x0 ? xs[n] : x0;
        x1 = xs[n] > x1 ? xs[n] : x1;
        y0 = ys[n] < y0 ? ys[n] : y0;
        y1 = ys[n] > y1 ? ys[n] : y1;
    }
    rc = lvRect((int)x0 + part.rc.left, (int)y0 + part.rc.top, (int)x1 + 1 + part.rc.left, (int)y1 + 1 + part.rc.top);
    // what is out of the part (the rest of the page off the screen) is not on the screen
    return rc.intersect(part.rc) && rc.width() >= 2 && rc.height() >= 2;
}

void PbPageWindow::collectWords()
{
    if (_wordsPage == _page && _wordsFrame == _frame && _wordsStamp == _stamp)
        return;
    _words.clear();
    _word = -1;
    _wordsPage = _page;
    _wordsFrame = _frame;
    _wordsStamp = _stamp;
    std::vector<ScreenPart> parts;
    screenParts(parts);
    for (size_t k = 0; k < parts.size(); k++) {
        const ScreenPart & part = parts[k];
        std::vector<PbPageWord> words;
        _doc->words(part.page, words);
        for (size_t i = 0; i < words.size(); i++) {
            lvRect rc;
            if (!boxOnPart(part, words[i].box, rc))
                continue;
            ScreenWord word;
            word.text = Utf8ToUnicode(words[i].text.c_str());
            // the marks around a word are not looked up: "(word)," is "word"
            while (!word.text.empty() && lStr_isWordSeparator(word.text[0]))
                word.text.erase(0, 1);
            while (!word.text.empty() && lStr_isWordSeparator(word.text[word.text.length() - 1]))
                word.text.erase(word.text.length() - 1, 1);
            if (word.text.empty())
                continue;
            word.rc = rc;
            _words.push_back(word);
        }
    }
}

bool PbPageWindow::dictWordAt(int x, int y, bool nearest)
{
    collectWords();
    int best = -1;
    long bestDistance = 0;
    for (size_t i = 0; i < _words.size(); i++) {
        const lvRect & rc = _words[i].rc;
        const int dx = x < rc.left ? rc.left - x : x >= rc.right ? x - rc.right + 1 : 0;
        const int dy = y < rc.top ? rc.top - y : y >= rc.bottom ? y - rc.bottom + 1 : 0;
        // a line away weighs more than a word away on the line
        const long distance = (long)dx * dx + 4L * dy * dy;
        if (best < 0 || distance < bestDistance) {
            best = (int)i;
            bestDistance = distance;
        }
    }
    if (best < 0 || (!nearest && bestDistance > 0))
        return false;
    _word = best;
    return true;
}

bool PbPageWindow::dictWordEdge(bool last)
{
    collectWords();
    if (_words.empty())
        return false;
    _word = last ? (int)_words.size() - 1 : 0;
    return true;
}

bool PbPageWindow::dictWordMove(int dx, int dy)
{
    collectWords();
    if (_word < 0 || _word >= (int)_words.size())
        return dictWordEdge(false);
    if (dx != 0) {
        const int next = _word + (dx > 0 ? 1 : -1);
        if (next < 0 || next >= (int)_words.size())
            return false;
        _word = next;
        return true;
    }
    // the line above or under: the nearest word whose middle lies past half the height of this one
    const lvRect cur = _words[_word].rc;
    const int cx = (cur.left + cur.right) / 2, cy = (cur.top + cur.bottom) / 2;
    int best = -1;
    long bestDistance = 0;
    for (size_t i = 0; i < _words.size(); i++) {
        const lvRect & rc = _words[i].rc;
        const int my = (rc.top + rc.bottom) / 2, mx = (rc.left + rc.right) / 2;
        const int ahead = dy > 0 ? my - cy : cy - my;
        if (ahead <= cur.height() / 2)
            continue;
        const long distance = 16L * ahead * ahead + (long)(mx - cx) * (mx - cx);
        if (best < 0 || distance < bestDistance) {
            best = (int)i;
            bestDistance = distance;
        }
    }
    if (best < 0)
        return false;
    _word = best;
    return true;
}

bool PbPageWindow::dictWord(lString32 & text, lvRect & rc)
{
    collectWords();
    if (_word < 0 || _word >= (int)_words.size())
        return false;
    text = _words[_word].text;
    rc = _words[_word].rc;
    return true;
}

void PbPageWindow::dictDrawPage(LVDrawBuf * canvas)
{
    draw();
    collectWords();
    if (_word >= 0 && _word < (int)_words.size()) {
        // (not under the dictionary window: the clip of the caller is the part beside it)
        lvRect rc = _words[_word].rc, clip;
        canvas->GetClipRect(&clip);
        if (rc.intersect(clip))
            canvas->InvertRect(rc.left, rc.top, rc.right, rc.bottom);
    }
}

// ------------------------------------------------------------------------------------ search
// The search in the text of the pages: a PDF with text, a DjVu with a text layer (a tester hoped
// for it; the window used to answer "not in the view of the original", the search being that of a
// book made of the file). The text of a page is the words the dictionary picks from; what is
// typed is looked for in them (pb_pagesearch.h), page by page from the screen shown on and round
// the end of the file. While the search lasts every screen shows its places inverted, and a panel
// under the page goes to the next and to the previous screen that has one. A page is read when
// the search comes to it: a file of a thousand pages is not read whole to find the next place.


struct PbPageWindow::StopsOf : public PbPageStops {
    PbPageWindow * window;
    StopsOf(PbPageWindow * w) : window(w) { }
    virtual void stopsOf(int page, std::vector<int> & stops) { window->searchStops(page, stops); }
};

int PbPageWindow::searchPanelHeight() const
{
    const int h = _rect.height() / 16;
    return h > 40 ? h : 40;
}

const std::vector<PbPageBox> & PbPageWindow::foundOn(int page)
{
    static const std::vector<PbPageBox> none;
    if (!searching() || page < 0 || page >= (int)_findKnown.size() || _findKnown[page] == 1)
        return none;
    // places this layout does not show: nothing to stop at and nothing to draw
    if (_findKnown[page] == 3 && _findStamp == _stamp)
        return none;
    _foundTurn++;
    FoundPage * slot = &_found[0];
    for (int i = 0; i < 4; i++) {
        if (_found[i].page == page) {
            _found[i].used = _foundTurn;
            return _found[i].boxes;
        }
        if (_found[i].used < slot->used)
            slot = &_found[i];
    }
    std::vector<PbPageWord> words;
    _doc->words(page, words);
    if (!words.empty())
        _findSawText = true;
    std::vector<PbPageBox> boxes;
    PbPageSearch::find(words, _find, boxes);
    if (_findKnown[page] == 0)
        _findLooked++;
    _findKnown[page] = boxes.empty() ? 1 : 2;
    // a page with nothing on it takes no place among the kept ones
    if (boxes.empty())
        return none;
    slot->page = page;
    slot->used = _foundTurn;
    slot->boxes.swap(boxes);
    return slot->boxes;
}

void PbPageWindow::searchStops(int page, std::vector<int> & stops)
{
    stops.clear();
    // A page whose places this layout does not show (a running title the scale of the content
    // leaves out) is remembered as such: it was read and compared again at every step of the
    // walk, the four pages kept having long given way (on a file with the title of the book on
    // 70 pages of 106, every "next" read them all). Another layout may show them: asked anew.
    if (_findStamp != _stamp) {
        _findStamp = _stamp;
        for (size_t i = 0; i < _findKnown.size(); i++)
            if (_findKnown[i] == 3)
                _findKnown[i] = 2;
    }
    if (page >= 0 && page < (int)_findKnown.size() && _findKnown[page] == 3) {
        _findHidden = true;
        return;
    }
    if (page >= 0 && page < (int)_findKnown.size() && _findKnown[page] == 0) {
        // a page to read: a bar on the screen once the pass through the file has taken a second,
        // then every second and a half (an update of the screen takes a third of a second itself)
        const double now = nowMs();
        if (now - _findStarted >= 1000 && now - _findShown >= 1500) {
            _findShown = now;
            main_win->showProgress(lString32("cr3_wait_icon.png"), _findLooked * 100 / (int)_findKnown.size());
        }
    }
    // (a copy: the places kept may give way to those of another page)
    const std::vector<PbPageBox> boxes = foundOn(page);
    if (boxes.empty())
        return;
    const int W = _pageRc.width(), H = _pageRc.height();
    // A place the scale does not show is no stop: the scales of the content leave the margins
    // out, and with them a running title (found on the PC bench: the title of the book at the
    // top of every page was a stop with nothing to see on 70 screens of 106).
    if (leafing() == PB_PAGE_LEAF_RIBBON) {
        // the row of the strip the middle of a place lies at: the strip is the page turned by its
        // angle, q = R(angle) * p (renderStrip)
        PbPageStrip strip;
        stripOfPage(page, strip);
        const float a = strip.angle * PI_F / 180.0f;
        const float c = cosf(a), s = sinf(a);
        for (size_t i = 0; i < boxes.size(); i++) {
            const float mx = (boxes[i].x0 + boxes[i].x1) * 0.5f, my = (boxes[i].y0 + boxes[i].y1) * 0.5f;
            const float across = (mx * c - my * s - strip.qcx) * strip.zoom;
            const int row = (int)((mx * s + my * c - strip.qy0) * strip.zoom);
            if (row < 0 || row >= strip.height || across < -W * 0.5f || across >= W * 0.5f) {
                _findHidden = true;
                continue;
            }
            stops.push_back(row);
        }
    } else {
        // a place belongs to the first frame its middle is seen in
        std::vector<PbPageView> frames;
        framesOfPage(page, frames);
        for (size_t i = 0; i < boxes.size(); i++) {
            const float mx = (boxes[i].x0 + boxes[i].x1) * 0.5f, my = (boxes[i].y0 + boxes[i].y1) * 0.5f;
            int owner = -1;
            for (size_t f = 0; f < frames.size() && owner < 0; f++) {
                float bx = 0, by = 0;
                PbPageDoc::toBuffer(frames[f], W, H, mx, my, bx, by);
                if (bx >= 0 && bx < W && by >= 0 && by < H)
                    owner = (int)f;
            }
            if (owner < 0) {
                _findHidden = true;
                continue;
            }
            stops.push_back(owner);
        }
    }
    std::sort(stops.begin(), stops.end());
    stops.erase(std::unique(stops.begin(), stops.end()), stops.end());
    // the page has places (boxes is not empty), none of them shown
    if (stops.empty())
        _findKnown[page] = 3;
}

void PbPageWindow::screenEnd(int & page, int & row)
{
    if (leafing() != PB_PAGE_LEAF_RIBBON) {
        page = _page;
        row = _frame + 1;
        return;
    }
    // as drawRibbon lays the strips out
    const int H = _pageRc.height(), count = _count, gap = ribbonGap();
    int y = 0;
    for (int p = _page; p < count; p++) {
        PbPageStrip strip;
        stripOfPage(p, strip);
        int from = p == _page ? _frame : 0;
        if (from >= strip.height)
            from = strip.height - 1;
        if (from < 0)
            from = 0;
        const int rest = strip.height - from;
        if (y + rest > H) {
            page = p;
            row = from + (H - y);
            return;
        }
        y += rest + gap;
        if (y >= H) {
            page = p + 1;
            row = 0;
            return;
        }
    }
    page = count;
    row = 0;
}

void PbPageWindow::searchGo(int page, int pos, int direction)
{
    _lineRow = 0;
    _page = page;
    if (leafing() == PB_PAGE_LEAF_RIBBON) {
        // the place a quarter of the screen under its top
        const int above = _pageRc.height() / 4;
        _frame = pos > above ? pos - above : 0;
    } else
        _frame = pos;
    _direction = direction;
    setDirty();
    PbKosync::instance().pageShown(_page);
}

void PbPageWindow::searchStart(const lString32 & typed)
{
    lString32 shown = typed;
    shown.trim();
    const lString32 pattern = PbPageSearch::fold(shown);
    // nothing typed: a search that is on stays as it is
    if (pattern.empty())
        return;
    const bool was = searching();
    const int count = _count;
    _find = pattern;
    _findTyped = shown;
    _findKnown.assign(count, 0);
    for (int i = 0; i < 4; i++) {
        _found[i].page = -1;
        _found[i].used = 0;
        _found[i].boxes.clear();
    }
    _findSawText = false;
    _findHidden = false;
    _findLooked = 0;
    _findStarted = nowMs();
    _findShown = 0;
    if (!was) {
        // the page part gives room to the panel; the place stays
        const int frame = _frame;
        layout();
        _frame = frame;
    }
    // from the screen shown on, itself first; then from the beginning of the file up to it
    int page = 0, pos = 0, endPage = 0, endPos = 0;
    bool here = false;
    screenEnd(endPage, endPos);
    StopsOf stops(this);
    if (!PbPageSearchWalk::first(stops, count, _page, _frame, endPage, endPos, page, pos, here)) {
        const bool sawText = _findSawText, hidden = _findHidden;
        searchEnd();
        lString8 text = UnicodeToUtf8(tr(hidden ? "Found only in the margins, which this scale leaves out. The scale \"Whole page\" shows them."
                                         : sawText ? "Not found in the text of the file."
                                         : "The file has no text to search in: its pages are pictures."));
        Message(ICON_INFORMATION, const_cast<char *>("@Search"), const_cast<char *>(text.c_str()), 3000);
        return;
    }
    if (CRLog::isInfoEnabled())
        CRLog::info("search over the pages: the first place on the page %d of %d, %d pages read in %.0f ms", page + 1,
                    count, _findLooked, nowMs() - _findStarted);
    if (!was)
        _findCursor.set(FIND_NEXT);
    panelKeys();
    // a place on the screen shown: the screen stays
    if (!here)
        searchGo(page, pos, 1);
    setDirty();
}

/// The pages that have a place, as a list: the page, a piece of its text around the first place,
/// the chapter. The whole file is read for it once (a bar shows how far it is); the pages are
/// looked at in the order of the file, whatever the scale shows of them.
void PbPageWindow::showFoundList()
{
    if (!searching())
        return;
    if (_listFor != _find) {
        _listPages.clear();
        _listTexts.clear();
        _listMore = false;
        const int count = _count;
        const double started = nowMs();
        double shown = 0;
        std::vector<PbPageWord> words;
        std::vector<PbPageBox> boxes;
        for (int page = 0; page < count; page++) {
            const double now = nowMs();
            if (now - started >= 1000 && now - shown >= 1500) {
                shown = now;
                main_win->showProgress(lString32("cr3_wait_icon.png"), page * 100 / count);
            }
            _doc->words(page, words);
            if (PbPageSearch::find(words, _find, boxes) < 1 || boxes.empty())
                continue;
            if ((int)_listPages.size() >= PB_SEARCHLIST_MAX) {
                _listMore = true;
                break;
            }
            // the words around the first place: the word its middle lies in, three before, a dozen after
            const float mx = (boxes[0].x0 + boxes[0].x1) * 0.5f, my = (boxes[0].y0 + boxes[0].y1) * 0.5f;
            size_t at = 0;
            for (size_t i = 0; i < words.size(); i++)
                if (mx >= words[i].box.x0 && mx <= words[i].box.x1 && my >= words[i].box.y0 && my <= words[i].box.y1) {
                    at = i;
                    break;
                }
            const size_t from = at > 3 ? at - 3 : 0, to = at + 13 < words.size() ? at + 13 : words.size();
            std::string piece;
            for (size_t i = from; i < to; i++) {
                if (!piece.empty())
                    piece += ' ';
                piece += words[i].text;
            }
            lString32 text = Utf8ToUnicode(lString8(piece.c_str()));
            if (from > 0)
                text = lString32(U"\x2026") + text;
            if (to < words.size())
                text << U"\x2026";
            _listPages.push_back(page);
            _listTexts.push_back(text);
        }
        _listFor = _find;
        if (CRLog::isInfoEnabled())
            CRLog::info("search over the pages: the list, %d pages of %d with a place, read in %.0f ms",
                        (int)_listPages.size(), count, nowMs() - started);
    }
    lvRect rc = _wm->getScreen()->getRect();
    lString32 caption = tr("Found") + U": " + lString32::itoa((int)_listPages.size());
    if (_listMore)
        caption << U"+";
    OpdsMenu * menu = new OpdsMenu(_wm, caption, rc, false);
    menu->setupRows(true);
    menu->setCloseCommand(PB_SEARCHLIST_CMD_CLOSE);
    int first = -1;
    for (size_t i = 0; i < _listPages.size(); i++) {
        OpdsItem * item = new OpdsItem(menu, PB_SEARCHLIST_CMD_ITEM + (int)i, _listTexts[i], chapterName(_listPages[i]));
        item->aside = lString32::itoa(_listPages[i] + 1);
        item->mark = _listPages[i] == _page;
        if (first < 0 && _listPages[i] >= _page)
            first = (int)i;
        menu->addItem(item);
    }
    if (_listMore)
        menu->addItem(new OpdsItem(menu, PB_SEARCHLIST_CMD_CLOSE, tr("The first 500 places are shown"),
                                   lString32::empty_str));
    activate(_wm, menu, first);
}

void PbPageWindow::foundListChosen(int index)
{
    if (!searching() || index < 0 || index >= (int)_listPages.size())
        return;
    const int page = _listPages[index];
    // the first screen of the page that shows a place; a page whose places the scale leaves out
    // is shown from its top
    std::vector<int> stops;
    searchStops(page, stops);
    searchGo(page, stops.empty() ? 0 : stops[0], page >= _page ? 1 : -1);
}

void PbPageWindow::searchEnd()
{
    if (!searching())
        return;
    _find.clear();
    _findTyped.clear();
    _findKnown.clear();
    for (int i = 0; i < 4; i++) {
        _found[i].page = -1;
        _found[i].boxes.clear();
    }
    _findPressed = false;
    panelKeys();
    // the page part takes the room of the panel back; "next page at once" has one frame again
    const int frame = leafing() == PB_PAGE_LEAF_PAGE ? 0 : _frame;
    layout();
    _frame = frame;
    changed();
}

void PbPageWindow::searchMove(int direction)
{
    _findStarted = nowMs();
    _findShown = 0;
    int page = 0, pos = 0, endPage = 0, endPos = 0;
    screenEnd(endPage, endPos);
    StopsOf stops(this);
    const bool found = PbPageSearchWalk::move(stops, _count, direction, _page, _frame, endPage, endPos, page,
                                              pos);
    // (a progress bar may have stood over the page)
    setDirty();
    if (!found) {
        // the places on this screen are the only ones
        Message(ICON_INFORMATION, const_cast<char *>("@Search"), const_cast<char *>("@No_more_matches"), 2000);
        return;
    }
    searchGo(page, pos, direction);
}

void PbPageWindow::drawFound(LVDrawBuf * canvas)
{
    std::vector<ScreenPart> parts;
    screenParts(parts);
    std::vector<lvRect> rects;
    for (size_t k = 0; k < parts.size(); k++) {
        const std::vector<PbPageBox> boxes = foundOn(parts[k].page);
        for (size_t i = 0; i < boxes.size(); i++) {
            lvRect rc;
            if (!boxOnPart(parts[k], boxes[i], rc))
                continue;
            // a little more than the letters take
            rc.left -= 2;
            rc.right += 2;
            rc.top -= 1;
            rc.bottom += 1;
            if (!rc.intersect(parts[k].rc))
                continue;
            // Rectangles that meet become one: a part inverted twice would look as it did before.
            for (size_t n = 0; n < rects.size();) {
                if (rects[n].intersects(rc)) {
                    rc.extend(rects[n]);
                    rects.erase(rects.begin() + n);
                    n = 0;
                } else
                    n++;
            }
            rects.push_back(rc);
        }
    }
    lvRect clip;
    canvas->GetClipRect(&clip);
    for (size_t i = 0; i < rects.size(); i++) {
        lvRect rc = rects[i];
        if (rc.intersect(clip))
            canvas->InvertRect(rc.left, rc.top, rc.right, rc.bottom);
    }
}

void PbPageWindow::searchButtons(std::vector<lvRect> & rects)
{
    // one row under the page: the cross that ends the search, what is looked for (a tap types
    // another text), to the previous place, to the next one
    rects.assign(FIND_COUNT, lvRect());
    const int top = _pageRc.bottom, bottom = top + _findPanel;
    const int bw = _rect.width() / 7;
    rects[FIND_CLOSE] = lvRect(_rect.left, top, _rect.left + bw, bottom);
    // (the list of all places: a button and a half wide, for its word)
    const int lw = bw * 3 / 2;
    rects[FIND_LABEL] = lvRect(_rect.left + bw, top, _rect.right - bw * 2 - lw, bottom);
    rects[FIND_LIST] = lvRect(_rect.right - bw * 2 - lw, top, _rect.right - bw * 2, bottom);
    rects[FIND_PREV] = lvRect(_rect.right - bw * 2, top, _rect.right - bw, bottom);
    rects[FIND_NEXT] = lvRect(_rect.right - bw, top, _rect.right, bottom);
}

void PbPageWindow::drawSearchPanel(LVDrawBuf * canvas)
{
    if (_findPanel < 1)
        return;
    std::vector<lvRect> rects;
    searchButtons(rects);
    for (int i = 0; i < FIND_COUNT; i++)
        pbPanelFrame(canvas, rects[i]);
    pbPanelPicture(canvas, rects[FIND_PREV], PIC_PREV);
    pbPanelPicture(canvas, rects[FIND_NEXT], PIC_NEXT);
    pbPanelPicture(canvas, rects[FIND_CLOSE], PIC_NONE);
    LVFontRef font = pageWindowFont(_findPanel * 2 / 5);
    pbPanelList(canvas, rects[FIND_LIST], font, tr("List"));
    pbPanelField(canvas, rects[FIND_LABEL], font, _findTyped);
    _findCursor.draw(canvas, rects);
}

bool PbPageWindow::searchTouch(int x, int y, CRGUITouchEventType evType)
{
    const lvRect panel(_rect.left, _pageRc.bottom, _rect.right, _pageRc.bottom + _findPanel);
    const lvPoint pt(x, y);
    if (evType == CRTOUCH_DOWN) {
        _findPressed = panel.isPointInside(pt);
        if (_findPressed)
            // not a tap of the page
            _touchStarted = false;
        return _findPressed;
    }
    if (!_findPressed)
        return false;
    if (evType != CRTOUCH_UP)
        return true;
    _findPressed = false;
    std::vector<lvRect> rects;
    searchButtons(rects);
    const int button = pbButtonAt(rects, x, y);
    if (button >= 0)
        searchPress(button);
    return redrawAfterTouch();
}

void PbPageWindow::searchPress(int button)
{
    switch (button) {
    case FIND_CLOSE: searchEnd(); break;
    case FIND_LABEL: _wm->postCommand(MCMD_SEARCH, 0); break;
    case FIND_LIST: showFoundList(); break;
    case FIND_PREV: searchMove(-1); break;
    case FIND_NEXT: searchMove(1); break;
    }
}

void PbPageWindow::panelKeys()
{
    if (CRMenu::hasCursor())
        setAccelerators(_adjust || searching() ? PbPanelCursor::keysOf(_wm, main_win->getAccelerators()) : main_win->getAccelerators());
}

// ------------------------------------------------------------------------------------ bookmarks
// The list of the bookmarks of the pages has the look and the ways of that of a book (bmkdlg.cpp,
// CRBookmarkMenu): the skin "#bookmarks", a place for each bookmark with "Page 12 (7.45%)" and the
// chapter, an empty place after them, a tap that sets or goes as the mode of the list tells, a long
// press with the menu "Set, Go to, Delete". A tester: the list of the original "looks strange and
// stands out of the interface"; it was a touch list of the OPDS kind. The bookmarks of a file are
// kept as before: the pages, in their order.

class PbPageMarkItem : public CRMenuItem
{
    int _page;          // from 0; -1 for an empty place
    lString32 _text;    // "Page 12 (7.45%)  Name · Chapter"
public:
    PbPageMarkItem(CRMenu * menu, int id, int page, const lString32 & text)
        : CRMenuItem(menu, id, lString32(_("Empty slot")), LVImageSourceRef(), LVFontRef()), _page(page), _text(text)
    {
    }
    bool empty() const { return _page < 0; }
    virtual void Draw(LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected)
    {
        if (_page < 0) {
            CRMenuItem::Draw(buf, rc, skin, valueSkin, selected);
            return;
        }
        _itemDirty = false;
        lvRect borders = skin->getBorderWidths();
        skin->draw(buf, rc);
        buf.SetTextColor(0x000000);
        buf.SetBackgroundColor(0xFFFFFF);
        lvRect textRect = rc;
        textRect.left += DrawIcon(buf, rc, borders);
        skin->drawText(buf, textRect, _text);
    }
};

class PbPageMarksMenu;
static PbPageMarksMenu * marksMenu = NULL;
static void marksContextChosen(int index);

class PbPageMarksMenu : public CRFullScreenMenu
{
    bool _goMode;
    int _initial;   // the row marked when the list opens on a device without a touch screen
public:
    PbPageMarksMenu(CRGUIWindowManager * wm, lvRect & rc, bool goMode)
        : CRFullScreenMenu(wm, MCMD_BOOKMARK_LIST, lString32(_("Bookmarks")), 8, rc), _goMode(goMode), _initial(-1)
    {
        CRGUIAcceleratorTableRef acc = _wm->getAccTables().get("bookmarks");
        if (acc.isNull())
            acc = _wm->getAccTables().get("menu");
        setAccelerators(acc);
        setSkinName(lString32("#bookmarks"));
        int least = getSkin()->getMinItemCount();
        if (_pageItems < least)
            _pageItems = least;
        marksMenu = this;
    }
    virtual ~PbPageMarksMenu()
    {
        if (marksMenu == this)
            marksMenu = NULL;
    }
    int pageItems() const { return _pageItems; }
    /// The row marked when the list opens: the bookmark of the page shown, or the empty place.
    /// It was set with setCurItem and then lost: CRMenu::activated marked the first row.
    void setInitial(int at) { _initial = at; }
    virtual int getDefaultSelectionIndex() { return _initial >= 0 && _initial < _items.length() ? _initial : hasCursor() && _items.length() > 0 ? 0 : -1; }
    virtual void activated()
    {
        CRFullScreenMenu::activated();
        // A tester: on a touch screen the marked row (the triangle) of a list just opened says
        // nothing and misleads; it is for the keys of the readers without one. A tap marks the
        // row it chooses, as before.
        if (QueryTouchpanel() != 0)
            _selectedItem = -1;
    }
    /// the texts of the mode, as the list of a book has them
    void setMode()
    {
        lString32 key = getCommandKeyName(MCMD_SELECT);
        _caption = lString32(_goMode ? _("Go to bookmark") : _("Set bookmark"));
        _label = _caption;
        _statusText = lString32(_goMode ? _("Short press $1 - go to bookmark,\nlong press - set bookmark")
                                        : _("Short press $1 - set bookmark,\nlong press - go to bookmark"));
        _statusText.replaceParam(1, key);
        setDirty();
    }
    void choose(int command)
    {
        if (_selectedItem < 0 || _selectedItem >= _items.length())
            return;
        PbPageMarkItem * item = static_cast<PbPageMarkItem *>(_items[_selectedItem]);
        // A bookmark that is being set is asked for its name first (PB_PAGEVIEW_CMD_MARK_NEW):
        // "Set bookmark", and a tap on an empty place in the mode that goes too, as in the list
        // of a book (there "go" of an empty place sets a bookmark; here it did nothing).
        if (command == PB_PAGEVIEW_CMD_MARK_SAVE || (item->empty() && command == PB_PAGEVIEW_CMD_MARK_GO))
            command = PB_PAGEVIEW_CMD_MARK_NEW;
        else if (item->empty())
            return;
        markNameGoMode = _goMode;
        closeMenu(command, _selectedItem);
    }
    void showContextMenu()
    {
        if (_selectedItem < 0 || _selectedItem >= _items.length())
            return;
        // (the index of an item is a short: 1 to 4, the command is found by marksContextChosen)
        static imenu context[] = {
            { ITEM_ACTIVE, 1, NULL, NULL },
            { ITEM_ACTIVE, 2, NULL, NULL },
            { ITEM_ACTIVE, 4, NULL, NULL },
            { ITEM_ACTIVE, 3, NULL, NULL },
            { 0, 0, NULL, NULL }
        };
        context[0].text = (char *)_("Set bookmark");
        context[1].text = (char *)_("Go to bookmark");
        context[2].text = (char *)_("Bookmark name");
        context[3].text = (char *)_("Delete bookmark");
        const bool empty = static_cast<PbPageMarkItem *>(_items[_selectedItem])->empty();
        context[1].type = empty ? ITEM_INACTIVE : ITEM_ACTIVE;
        context[2].type = empty ? ITEM_INACTIVE : ITEM_ACTIVE;
        context[3].type = empty ? ITEM_INACTIVE : ITEM_ACTIVE;
        pbPopup(_wm, context, _goMode ? 2 : 1, _items[_selectedItem]->getLabel(), marksContextChosen);
    }
    virtual bool onCommand(int command, int params)
    {
        switch (command) {
        case MCMD_SELECT:
            choose(_goMode ? PB_PAGEVIEW_CMD_MARK_GO : PB_PAGEVIEW_CMD_MARK_SAVE);
            return true;
        case MCMD_SELECT_LONG:
            showContextMenu();
            return true;
        case MCMD_NEXT_MODE:
        case MCMD_PREV_MODE:
            _goMode = !_goMode;
            setMode();
            return true;
        case PB_PAGEVIEW_CMD_MARK_GO:
        case PB_PAGEVIEW_CMD_MARK_SAVE:
        case PB_PAGEVIEW_CMD_MARK_DELETE:
        case PB_PAGEVIEW_CMD_MARK_NAME:
            // from the menu of the long press
            choose(command);
            return true;
        default:
            break;
        }
        // the number keys choose a place of the screen, as in the list of a book
        if (command >= MCMD_SELECT_1 && command <= MCMD_SELECT_9) {
            const int at = _topItem + command - MCMD_SELECT_1;
            if (at < _items.length()) {
                _selectedItem = at;
                choose(_goMode ? PB_PAGEVIEW_CMD_MARK_GO : PB_PAGEVIEW_CMD_MARK_SAVE);
            }
            return true;
        }
        if ((command == DCMD_BUTTON_PRESSED || command == DCMD_BUTTON_PRESSED_LONG) && params == BTN_CLOSE) {
            closeMenu(PB_PAGEVIEW_CMD_CLOSE);
            return true;
        }
        // (Left on the first screen leaves the list too: the menu closed with its own command, which opens it again)
        if (command == MCMD_CANCEL || command == MCMD_OK || (command == MCMD_PREV_PAGE && _topItem == 0)) {
            closeMenu(PB_PAGEVIEW_CMD_CLOSE);
            return true;
        }
        return CRFullScreenMenu::onCommand(command, params);
    }
};

// the command chosen in the menu of the long press goes to the list, as the list of a book does it
static void marksContextChosen(int index)
{
    static const int commands[5] = { 0, PB_PAGEVIEW_CMD_MARK_SAVE, PB_PAGEVIEW_CMD_MARK_GO, PB_PAGEVIEW_CMD_MARK_DELETE,
                                     PB_PAGEVIEW_CMD_MARK_NAME };
    if (marksMenu == NULL)
        return;
    CRGUIWindowManager * wm = marksMenu->getWindowManager();
    // index < 1: the menu was closed without a choice. The long press that opened the menu is over
    // then too: the list waited for its lift (resetTillUp), which the menu had taken, and did
    // not take the next tap.
    if (index >= 1 && index <= 4) {
        wm->postCommand(commands[index], 0);
        wm->processPostedEvents();
    }
    wm->resetTillUp();
}

void PbPageWindow::showMarks(bool goMode)
{
    lvRect rc = _wm->getScreen()->getRect();
    PbPageMarksMenu * menu = new PbPageMarksMenu(_wm, rc, goMode);
    // the rows of a screen are known once the skin is laid out
    menu->reconfigure(0);
    const int count = _count;
    const int shown = markPage();
    int current = -1;
    for (size_t i = 0; i < _marks.size(); i++) {
        const int page = _marks[i];
        lString32 text(_("Page $1 ($2%)"));
        text.replaceIntParam(1, page + 1);
        const int percent = count > 1 ? (int)((long long)page * 10000 / (count - 1)) : 0;
        text.replaceParam(2, lString32::itoa(percent / 100) << "." << lString32::itoa(percent % 100 / 10)
                                 << lString32::itoa(percent % 10));
        // the name given to the bookmark, then the chapter, as the list of a book has them
        lString32 chapter = chapterName(page);
        std::map<int, std::string>::const_iterator named = _markNames.find(page);
        if (named != _markNames.end()) {
            text << "  " << Utf8ToUnicode(lString8(named->second.c_str()));
            if (!chapter.empty())
                text << Utf8ToUnicode(lString8(" \xC2\xB7 ")) << chapter;
        } else if (!chapter.empty())
            text << "  " << chapter;
        menu->addItem(new PbPageMarkItem(menu, (int)i + 1, page, text));
        if (page == shown)
            current = (int)i;
    }
    // One empty place after the bookmarks, to set the next one. A tester: there were pages of
    // empty places (32 at least), which did nothing more than the one; the bookmarks of a file
    // stand in the order of their pages whatever place a new one is set in (pbMarkSet).
    menu->addItem(new PbPageMarkItem(menu, (int)_marks.size() + 1, -1, lString32::empty_str));
    menu->setMode();
    menu->reconfigure(0);
    // the page of the bookmark of the page shown, or of the empty place
    const int per = menu->pageItems() > 0 ? menu->pageItems() : 8;
    const int at = current >= 0 ? current : (int)_marks.size();
    menu->setCurPage(at / per);
    menu->setInitial(at);
    _wm->activateWindow(menu);
}

void PbPageWindow::setMarkName(int page, const lString32 & name)
{
    if (std::find(_marks.begin(), _marks.end(), page) == _marks.end())
        return;
    std::string clean = pbMarkNameClean(UnicodeToUtf8(name).c_str());
    if (clean.empty())
        _markNames.erase(page);
    else
        _markNames[page] = clean;
    saveState();
}

void PbPageWindow::markCommand(int command, int index)
{
    if (command == PB_PAGEVIEW_CMD_MARK_GO) {
        if (index >= 0 && index < (int)_marks.size())
            goToPage(_marks[index]);
        return;
    }
    if (command == PB_PAGEVIEW_CMD_MARK_NAME || command == PB_PAGEVIEW_CMD_MARK_NEW) {
        // The keyboard for the name of a bookmark; what is typed comes back as
        // PB_PAGEVIEW_CMD_MARK_NAME_APPLY (markNameTyped). _NAME: the name the bookmark of the
        // place has. _NEW: a bookmark is being set in the place; it is set when the keyboard is
        // confirmed, with or without a name.
        markNameNew = command == PB_PAGEVIEW_CMD_MARK_NEW;
        markNamePlace = index;
        markNameText[0] = 0;
        // a page that has its bookmark gets no second one (pbMarkSet): the keyboard has the name
        // of the one it has, to be changed
        if (!markNameNew || isMarked()) {
            if (!markNameNew && (index < 0 || index >= (int)_marks.size()))
                return;
            markNamePage = markNameNew ? markPage() : _marks[index];
            std::map<int, std::string>::const_iterator named = _markNames.find(markNamePage);
            strncpy(markNameText, named != _markNames.end() ? named->second.c_str() : "", sizeof(markNameText) - 1);
            markNameText[sizeof(markNameText) - 1] = 0;
        }
        pbOpenKeyboard(_("Bookmark name"), markNameText, sizeof(markNameText) - 1, markNameTyped);
        return;
    }
    if (command == PB_PAGEVIEW_CMD_MARK_DELETE) {
        if (index >= 0 && index < (int)_marks.size())
            _marks.erase(_marks.begin() + index);
    } else {
        // the page shown into the place: in place of the bookmark there, or a new one; a page that
        // has its bookmark keeps it, and the place is left as it is
        pbMarkSet(_marks, index, markPage());
    }
    saveState();
    setDirty();
}

void PbPageWindow::showContents()
{
    const std::vector<PbPageTocEntry> & toc = this->toc();
    if (toc.empty()) {
        // as a book without contents tells it
        Message(ICON_INFORMATION, const_cast<char *>("CoolReader"), const_cast<char *>("@No_contents"), 2000);
        return;
    }
    // the list of the book contents takes the entries of the firmware type; pages from 1. The last
    // entry is "End" with the number of the last page, as in the contents of a book (the list
    // shows the pages).
    std::vector<tocentry> entries(toc.size() + 1);
    std::vector<lString8> titles(toc.size() + 1);
    for (size_t i = 0; i <= toc.size(); i++) {
        const bool end = i == toc.size();
        titles[i] = end ? UnicodeToUtf8(lString32(_("End"))) : lString8(toc[i].title.c_str());
        memset(&entries[i], 0, sizeof(tocentry));
        entries[i].level = end ? 1 : toc[i].level + 1;
        entries[i].page = end ? _count : toc[i].page + 1;
        entries[i].position = entries[i].page;
        entries[i].text = const_cast<char *>(titles[i].c_str());
    }
    PbTocList::instance().open(_wm, &entries[0], (int)entries.size(), _page + 1);
}
