/*
 * The picture mode: a PDF or DjVu file shown page by page as it is (pb_pagedoc.h draws the pages).
 *
 * The window stands over the book window, which holds no book then; the events come to it through
 * the window manager as to any top window.
 *
 * It is used as a book is (a tester: "what is relevant for PDF and DjVu should look and work as with
 * the classic formats"): the tap zones do what they do in a book, the middle one opens the touch
 * menu of the reader with its icons and its page bar, the status line of the settings is drawn
 * over or under the page. What belongs to the view of a page alone (scale, leafing, the frame) is
 * one list, opened by an icon of that menu.
 *
 * What is on the screen is a frame of a page. Two settings choose it:
 *   scale     the whole page, the page width, the whole content (margins cut off), the content
 *             width, or the own frame of the reader (a point of the page, a zoom);
 *   leafing   "next page at once" (a page turn shows the same frame of the next page),
 *             "by frames" (the frames of a page one after another, then the next page), or
 *             "as a ribbon" (the pages one under another as wide as the screen, a small gap
 *             between them; a page turn moves on by a screen, so the end of a page and the
 *             beginning of the next one are read from one screen).
 * A turn of the picture (a crooked scan, a page lying on its side) belongs to the frame. The own
 * frame and the angle are kept apart for odd and even pages: a photographed book has its margins
 * mirrored. The frames, the angles, the page and the bookmarks are remembered for the file. The
 * scale and the leafing are one for every file, shown and changed both in the list of a file and
 * in the settings group "PDF and DjVu" (pb_pagecommon.h).
 */
#ifndef PB_PAGEVIEW_H_INCLUDED
#define PB_PAGEVIEW_H_INCLUDED

#include <crgui.h>
#include <pthread.h>
#include <map>
#include <string>
#include <vector>
#include "pb_pagedoc.h"
#include "pb_pagecommon.h"
#include "pb_panelcursor.h"

// Command ids of the picture mode: after the lists of the font (67000..67999).
enum PbPageWindowCommands {
    PB_PAGEVIEW_CMD_FIRST = 68000,
    PB_PAGEVIEW_CMD_CLOSE = PB_PAGEVIEW_CMD_FIRST, // a list is left: the page again
    PB_PAGEVIEW_CMD_MENU,
    PB_PAGEVIEW_CMD_CONTENTS,
    PB_PAGEVIEW_CMD_GOTO,
    PB_PAGEVIEW_CMD_SCALE_LIST,
    PB_PAGEVIEW_CMD_LEAFING,
    PB_PAGEVIEW_CMD_ADJUST,
    PB_PAGEVIEW_CMD_MARK,
    PB_PAGEVIEW_CMD_MARKS,
    PB_PAGEVIEW_CMD_SETTINGS,
    PB_PAGEVIEW_CMD_EXIT,
    PB_PAGEVIEW_CMD_AS_BOOK,      // a PDF with text: read as a book (pb_pdfbook.h)
    PB_PAGEVIEW_CMD_INFO,         // what the file tells of itself
    // the list of the bookmarks (pb_pageview.cpp, PbPageMarksMenu): param is the place in the list
    PB_PAGEVIEW_CMD_MARK_GO,      // to the page of the bookmark
    PB_PAGEVIEW_CMD_MARK_SAVE,    // the page shown into the place (an empty place: a new bookmark)
    PB_PAGEVIEW_CMD_MARK_DELETE,
    PB_PAGEVIEW_CMD_MARK_NAME,    // the keyboard for the name of the bookmark
    PB_PAGEVIEW_CMD_MARK_NEW,     // the keyboard for the name of a bookmark that is set when it is confirmed
    // from the keyboard: confirmed, or left (nothing set or changed, the list again)
    PB_PAGEVIEW_CMD_MARK_NAME_APPLY,
    PB_PAGEVIEW_CMD_MARK_NAME_CANCEL,
    PB_PAGEVIEW_CMD_SCALE = 68100,  // + PbPageScale
    PB_PAGEVIEW_CMD_PAGE = 68200,   // + index in the list of bookmarks, up to 68999
    PB_PAGEVIEW_CMD_LAST = 68999
};

/// The dictionary of the reader over the pages (cr3pocketbook.cpp): the word at the point of the
/// screen (atPoint), or the first word of the screen; on a page without text the word is typed.
void pbShowDictOverPages(bool atPoint, int x, int y);
/// What was typed on the keyboard of the search (cr3pocketbook.cpp): MCMD_SEARCH opens it, as over
/// a book, and MCMD_SEARCH_FINDFIRST comes when it is closed.
lString32 pbSearchTyped();

/// What the reader chose for a file that can be read both ways (a PDF with text).
enum PbPageMode {
    PB_PAGE_MODE_AUTO = 0,  ///< nothing chosen: the setting and the kind of the file decide
    PB_PAGE_MODE_PAGES,     ///< the pages as they are
    PB_PAGE_MODE_BOOK       ///< the text as a book
};

class PbPageWindow : public CRGUIWindowBase
{
public:
    /// The window of the open file, NULL in the book mode.
    static PbPageWindow * instance;
    /// True when the file is a PDF or DjVu by its name, or an archive with one inside.
    static bool isPageFile(const lString32 & path);
    /// True when the file is a PDF by its name, or an archive whose document is one.
    static bool isPdf(const lString32 & path);
    /// The document itself: the file, or the document of the archive taken out into a kept file.
    /// "" when there is none.
    static lString8 documentFile(const lString32 & path);
    /// PbPageMode of the file, kept in its state file.
    static int modeOf(const lString32 & path);
    static void setMode(const lString32 & path, int mode);
    /// A file of the reader was moved, renamed or copied: the page, the bookmarks and the frame
    /// kept for it go along. Any file may be given; one that is no PDF or DjVu is passed by.
    static void statePlaced(const lString32 & from, const lString32 & to, bool copy);
    // The zoom of the pages: the buttons of the touch menu, the actions of a key or a zone, two fingers.
    enum ZoomStep { ZOOM_OUT, ZOOM_IN, ZOOM_WIDTH, ZOOM_PAGE, ZOOM_CHOSEN };
    void zoomStep(int step);
    int zoomPercent() const { return (int)(_zoom * 100 + 0.5f); }
    /// whether there is a step further
    bool zoomGoes(int step) const
    {
        return step == ZOOM_OUT ? _zoom > PB_PAGE_ZOOM_MIN * 1.01f : _zoom < PB_PAGE_ZOOM_MAX * 0.99f;
    }
    bool zoomIs(int step) const
    {
        return step == ZOOM_PAGE ? _fit == PB_PAGE_SCALE_PAGE && !rescaled()
               : step == ZOOM_WIDTH && fitsWidth() && !rescaled();
    }
    /// (while the search or the setting of a frame is on, the page is theirs)
    bool canZoom() const { return !searching() && !_adjust; }
    /// Shows the page (from 0) and remembers it.
    void showPage(int page);
    /// Opens the file and shows its window over the book window; false when it cannot be opened.
    static bool open(CRGUIWindowManager * wm, const lString32 & path);
    /// The next frame is drawn into memory while the one on the screen is read (the timer of the pause).
    void prepareAhead();
    /// The timer of the thread that draws it: what it has made is taken when it is done.
    void workTick();
    /// The page shown, from 0, and the number of pages: for the book state of the firmware.
    int page() const { return _page; }
    int pageCount() const { return _count; }
    /// The file of the reader (the archive, when the document lies in one): the file the position
    /// sync knows it by.
    const lString32 & path() const { return _path; }
    /// The plate that leads back after a jump, used or closed (pb_returnbar.h).
    void returnBar(bool back);
    virtual bool placeOf(const lString32 & name, lvRect & rc, lString32 & names);
    /// Writes the page, the frames and the bookmarks of the file (the program goes to the background or ends).
    void keep();
    /// The file among the recent books, with what was read of it.
    void placeInHistory();
    /// The screen goes back to the orientation of the books (posted by the window of the pages when it goes).
    static void turnForBooks();
    /// True when the window has a status line with a clock in it: it is drawn again when the
    /// minute changes (pbClockTimer, cr3pocketbook.cpp).
    bool showsInHead(int shows) const
    {
        return _head != NULL && _pageRc.height() + _findPanel < _rect.height() && _head->getPageheaderPosition() != 0
               && (_head->getPageHeaderInfo() & shows) != 0;
    }
    // What the touch menu of the reader and the status line show of the file, as of a book:
    /// The page a bookmark is set on and looked for: the page shown; in the ribbon, where two
    /// pages share the screen, the one with the larger part of it (the upper one of two equal).
    int markPage();
    /// True when the page of a bookmark (markPage) has one.
    bool isMarked();
    /// The heading of the contents the page lies under; "" when the file has no contents.
    lString32 chapterName(int page);
    /// Where the chapters start, in 1/10000 of the file, as LVDocView::getSectionBounds gives them.
    void sectionBounds(LVArray<int> & bounds);
    /// "12 / 161", or "12 / 3 / 161" with the pages left to the end of the chapter (as
    /// LVDocView::getPageHeaderPages writes it for a book).
    lString32 progressText(int page, bool tillChapterEnd);
    // For the main menu of the reader, which is the same over the pages as over a book:
    /// True when the page shown has text: the file can be read as a book from it.
    bool canBeBook() { return pageHasText(); }
    /// True for a command this window leaves out: it belongs to a book and its text, and has
    /// nothing to act on here (the main menu does not offer it over the pages).
    static bool leavesOut(int command);

    // The dictionary over the pages (cr3pocketbook.cpp, CRPbDictionaryDialog): the words of the
    // text of the pages on the screen (a PDF with text, a DjVu with a text layer), each with the
    // rectangle it takes on the screen. A word is picked by its place: there is no recognition.
    /// Chooses the word under the point of the screen (nearest: the word nearest to it); false when
    /// the screen has no words, or (nearest false) none is under the point.
    bool dictWordAt(int x, int y, bool nearest = true);
    /// Chooses the first word of the screen, or the last one; false when it has none.
    bool dictWordEdge(bool last);
    /// Moves the choice: dx -1 / 1 the word before / after, dy -1 / 1 the line above / below.
    bool dictWordMove(int dx, int dy);
    /// The word chosen: its text and its rectangle on the screen.
    bool dictWord(lString32 & text, lvRect & rc);
    /// The screen of the pages, the word chosen shown inverted, into the canvas (clipped by the caller).
    void dictDrawPage(LVDrawBuf * canvas);
    /// A page turn under the dictionary: the next or the previous screen.
    void dictTurn(int direction) { turn(direction); }

    virtual ~PbPageWindow();
    virtual bool onCommand(int command, int params = 0);
    virtual bool onTouch(int x, int y, CRGUITouchEventType evType);
    virtual void setRect(const lvRect & rc);
    virtual void reactivated();
    virtual void closing();

protected:
    virtual void draw();

private:
    /// A frame drawn: what is, or will be, on the screen.
    struct Shot {
        int page, frame;
        unsigned stamp;     // of the settings it was drawn with
        bool ready;
        float angle;        // the turn it was drawn with, for the log
        // Bytes a pixel: 1, gray in the depth of the canvas; 3, R, G, B: a page with colour on a
        // colour screen (pb_color.h), where the canvas is 32 bits.
        int comps;
        std::vector<unsigned char> pixels;
        std::vector<PbPixelRect> photos;    // the parts the night mode leaves as they are (pb_photos.h)
        int text;           // whether its page has text: 1, 0, -1 not asked yet
        // the ribbon: the strips of the pages on it, for the scale and the zoom they were laid out with
        std::vector<std::pair<int, PbPageStrip> > strips;
        int scale;
        float zoom;
        double readMs, boxMs, levelMs;      // the parts of its time, for the log
        Shot() : page(-1), frame(-1), stamp(0), ready(false), angle(0), comps(1), text(-1), scale(0), zoom(1),
                 readMs(0), boxMs(0), levelMs(0) { }
    };
    /// How the pages are laid out and drawn now, copied out of the window: a thread draws by a copy of its own.
    struct Look {
        int scale, leafing;
        int framesLeafing;  // the leafing the frames of a page are made for (look())
        float zoom;
        float angle[2];
        PbPageOwnFrame own[2];
        int width, height;  // of the part of the window the page is drawn in
        int count;          // the pages of the file
        int bpp;            // of the canvas
        bool night;
        unsigned stamp;
        /// The frames of a page in the order they are read; at least one.
        void framesOf(PbPageDoc & doc, int page, std::vector<PbPageView> & frames) const;
        // The ribbon: the place is the page at the top of the screen and the row of its strip there
        // (kept in _frame, as the index of a frame is in the other leafings).
        bool stripOf(PbPageDoc & doc, int page, PbPageStrip & strip) const;
        int gap() const;
        /// Moves the place along the ribbon by delta rows; false when it does not move (the end of
        /// the file is on the screen already, or the place is the beginning).
        bool move(PbPageDoc & doc, int & page, int & row, int delta) const;
        /// From the place given to the one a page turn shows; page -1: there is none.
        void target(PbPageDoc & doc, int direction, int & page, int & frame) const;
        void draw(PbPageDoc & doc, Shot & shot, int page, int frame) const;
        void drawRibbon(PbPageDoc & doc, Shot & shot, int page, int row) const;
        /// What the night mode leaves as it is in the frame just drawn; nothing by day.
        void photosOf(PbPageDoc & doc, int page, const unsigned char * px, int width, int height, int comps,
                      std::vector<PbPixelRect> & photos) const;
    };
    Look look() const;
    /// The document. Whoever uses it waits for the thread that has it first.
    struct Document {
        PbPageWindow * owner;
        PbPageDoc * doc;
        Document(PbPageWindow * w, PbPageDoc * d) : owner(w), doc(d) { }
        PbPageDoc & operator*() const;
        PbPageDoc * operator->() const { return &**this; }
    };
    /// The next frame being drawn: all that the thread reads and writes. The window leaves it alone until takeWork().
    struct Work {
        PbPageDoc * doc;
        Look look;
        int from, fromFrame, direction;     // the place it is the next one of
        int keptPage, keptFrame;            // the frame prepared already, -1: none
        bool askText;                       // whether the page `from` has text is not known yet
        bool byThread;
        // brought back
        int text;
        int page, frame;
        Shot shot;
        double ms;
        volatile int done;
        Work() : doc(NULL), from(0), fromFrame(0), direction(1), keptPage(-1), keptFrame(-1), askText(false), byThread(false),
                 text(-1), page(-1), frame(-1), ms(0), done(0) { }
        void run();
        static void * thread(void * arg);
    };
    /// The own frame of the reader for the odd or for the even pages.
    typedef PbPageOwnFrame OwnFrame;

    Document _doc;
    int _count;             // the pages of the file, and what it is: asked without waiting for the document
    PbPageDocKind _kind;
    Work _work;
    bool _working;          // the thread has the document and _work
    pthread_t _worker;
    bool startWork();
    /// The thread is waited for, and what it has drawn is taken.
    void takeWork();
    bool pageHasText();     // of the page on the screen
    lString32 _path;        // the file of the reader (the archive, when the document lies in one)
    lString8 _stateFile;
    int _page, _frame;
    int _scale, _leafing;
    // The zoom while the file is open (zoomStep): how many times the scale, and the scale in place of the one
    // chosen (PbPageScale; -1: the chosen one). Not kept with the file: "Set the frame" is for that.
    float _zoom;
    int _fit;
    bool _pinching;
    float _pinchStart, _pinchNow;
    /// True when a page is read by frames whatever the leafing is: the rest of an enlarged page would not be seen.
    bool enlarged() const { return _zoom > 1.001f || (_leafing == PB_PAGE_LEAF_PAGE && fitsWidth()); }
    /// (the automatic scale read by frames is as wide as the screen, and keeps its levelling)
    bool fitsWidth() const { return _fit == PB_PAGE_SCALE_WIDTH || _fit == PB_PAGE_SCALE_CONTENT_WIDTH || _fit == PB_PAGE_SCALE_AUTO; }
    int scale() const { return _fit >= 0 ? _fit : _scale; }
    int leafing() const { return enlarged() ? (int)PB_PAGE_LEAF_FRAMES : _leafing; }
    /// True when the page is larger or smaller than the scale shows it.
    bool rescaled() const { return _zoom > 1.001f || _zoom < 0.999f; }
    bool zoomed() const { return rescaled() || _fit >= 0; }
    /// The place (_page, _frame) of the middle of the screen, with this zoom; sets both.
    void placeWith(float zoom, int fit, int & page, int & frame);
    /// The point of a page in the middle of the screen; the place (_frame) the layout of now has for it.
    bool middleOfScreen(int & page, OwnFrame & point);
    int placeOf(int page, const OwnFrame & point);
    void setZoom(float zoom, int fit);
    void dropZoom() { _zoom = 1.0f; _fit = -1; }
    int _commonScale;       // the scale of the settings as the window saw it last (followSettings)
    float _angle[2];        // by the parity of the page index: [0] the first, the third... page
    OwnFrame _own[2];
    std::vector<int> _marks;
    // the names of the bookmarks that have one, by the page (UTF-8); see pb_marknames.h
    std::map<int, std::string> _markNames;
    int _mode;              // PbPageMode: kept with the state, read by modeOf
    int _direction;         // of the last page turn: 1 forward, -1 back
    int _stampNight;        // whether the night mode was on for the frames of this _stamp; -1: none is drawn yet
    unsigned _stamp;        // changes with scale, leafing, frame, angle and the size of the window
    Shot _shown, _ahead;
    // the frame being set (PB_PAGEVIEW_CMD_ADJUST)
    bool _adjust;
    OwnFrame _adjFrame;     // the one being set now, with its turn
    float _adjAngle;
    // The frames of the odd [0] and of the even [1] pages while they are set. _adjSplit: each has its
    // own, _adjPage is of the parity being set; else one frame is set for all pages.
    OwnFrame _adjBoth[2];
    float _adjBothAngle[2];
    bool _adjSplit;
    int _adjPage;           // the page shown meanwhile; the page read stays _page
    /// The other parity: its frame and a page of it on the screen.
    void adjustParity(int parity);
    /// The row above the buttons: what the frame is set for.
    void adjustHead(std::vector<lvRect> & rects);
    bool adjustHeadTouch(int x, int y);
    // The line where the screen before ended (PROP_POCKETBOOK_PAGES_LAST_LINE): the row of it on the
    // screen of this place, set by a turn forward; drawn over the page, the frame kept is without it.
    int _lineRow, _linePage, _lineFrame;
    unsigned _lineStamp;
    void lineAfterTurn(int page, int frame);
    void drawLine(LVDrawBuf * canvas);
    lvPoint _touchStart;
    bool _touchStarted;
    // The status line is drawn by a view of the engine that holds no book: the same code, fonts
    // and settings as over a book, with the title, the chapters and the page of this file.
    LVDocView * _head;
    lvRect _pageRc;         // the part of the window the page is drawn in: without the status line
    std::vector<PbPageTocEntry> _toc;   // the contents of the file, read once
    bool _tocRead;
    static int _bookAngle;  // the orientation to turn back to when the pages go; -1: none
    // the words of the screen for the dictionary, made for the place and the stamp below
    struct ScreenWord {
        lString32 text;
        lvRect rc;
    };
    std::vector<ScreenWord> _words;
    int _wordsPage, _wordsFrame;
    unsigned _wordsStamp;
    int _word;              // the word chosen, -1 for none
    /// The words of the screen as it is now (made again when the place has changed).
    void collectWords();
    /// A part of a page on the screen: one frame, or in the ribbon the rows of a strip.
    struct ScreenPart {
        int page;
        lvRect rc;          // on the screen
        PbPageView view;    // the frame the part is drawn by, in a buffer of the size of rc
    };
    void screenParts(std::vector<ScreenPart> & parts);
    /// Where a rectangle of the page of the part lies on the screen; false when it is not seen there.
    static bool boxOnPart(const ScreenPart & part, const PbPageBox & box, lvRect & rc);

    // The search in the text of the pages (pb_pagesearch.h): a PDF with text, a DjVu with a text
    // layer. The places found are shown inverted on every screen while the search lasts, and a
    // panel under the page goes to the next and to the previous screen that has one.
    lString32 _find;        // what is looked for, as it is compared; empty: no search
    lString32 _findTyped;   // as it was typed, for the panel
    // by page: 0 not looked at, 1 nothing there, 2 has places, 3 has places and the layout
    // _findStamp shows none of them (a 3 is a 2 again when the layout changes)
    std::vector<signed char> _findKnown;
    unsigned _findStamp;    // the layout (_stamp) the marks 3 of _findKnown were made for
    struct FoundPage {
        int page;
        unsigned used;
        std::vector<PbPageBox> boxes;
        FoundPage() : page(-1), used(0) { }
    };
    FoundPage _found[4];    // the pages looked at last, with their places
    unsigned _foundTurn;
    bool _findSawText;      // a page looked at had text
    bool _findHidden;       // a place was found in a part of a page the scale does not show
    int _findLooked;        // pages looked at
    double _findStarted, _findShown;    // of the pass through the file: for its progress bar
    int _findPanel;         // the height of the panel under the page part, 0 without a search
    bool _findPressed;      // the finger went down on the panel
    bool searching() const { return !_find.empty(); }
    // The buttons of the two panels the keys stand on, and the key table a panel has while it is on the screen.
    PbPanelCursor _findCursor, _adjCursor;
    void panelKeys();
    void searchPress(int button);
    bool adjustPress(int button);
    void adjustHeadPress(int button);
    bool adjustKey(int command);
    int searchPanelHeight() const;
    /// MCMD_SEARCH_FINDFIRST: looks for what was typed, from the screen shown on.
    void searchStart(const lString32 & typed);
    void searchEnd();
    /// To the next (1) or the previous (-1) screen that has a place; round the end of the file.
    void searchMove(int direction);
    /// The places of a page (page units); kept for the pages looked at last.
    const std::vector<PbPageBox> & foundOn(int page);
    /// Where the search stands on a page: its frames that have a place, or in the ribbon the rows
    /// of its strip the places lie at; in their order.
    void searchStops(int page, std::vector<int> & stops);
    /// The stops as the walk of the search asks for them (PbPageSearchWalk).
    struct StopsOf;
    friend struct StopsOf;
    /// The place right after the screen shown: the next frame, or in the ribbon the page and the
    /// row of its strip right under the screen.
    void screenEnd(int & page, int & pos);
    void searchGo(int page, int pos, int direction);
    void searchButtons(std::vector<lvRect> & rects);
    // The list of the pages that have a place (the button "List" of the panel; pb_searchlist.h):
    // the pages, a piece of the text of each, and what was looked for when it was made.
    std::vector<int> _listPages;
    std::vector<lString32> _listTexts;
    lString32 _listFor;
    bool _listMore;
    void showFoundList();
    void foundListChosen(int index);
    void drawFound(LVDrawBuf * canvas);
    void drawSearchPanel(LVDrawBuf * canvas);
    bool searchTouch(int x, int y, CRGUITouchEventType evType);

    PbPageWindow(CRGUIWindowManager * wm, PbPageDoc * doc, const lString32 & path, const lString8 & stateFile);
    void loadState();
    void saveState();
    void readDefaults();
    void followSettings();
    void changed();         // the frames drawn are no longer good
    /// The frames of a page in the order they are read; at least one.
    void framesOfPage(int page, std::vector<PbPageView> & frames);
    bool stripOfPage(int page, PbPageStrip & strip);
    int ribbonGap() const;
    void target(int direction, int & page, int & frame) { look().target(*_doc, direction, page, frame); }
    void turn(int direction);
    void goToPage(int page);
    void armPause();
    void showMenu();
    void showScaleList();
    /// the list of the bookmarks, as that of a book (goMode: a tap goes to the page, else sets)
    void showMarks(bool goMode);
    /// PB_PAGEVIEW_CMD_MARK_GO, _SAVE, _DELETE, _NAME with the place in the list
    void markCommand(int command, int index);
    /// the name typed for the bookmark of a page; empty: the bookmark has no name
    void setMarkName(int page, const lString32 & name);
    void showContents();
    void showInfo();
    void toggleMark();
    const std::vector<PbPageTocEntry> & toc();
    /// The screen is turned to the orientation of the pages (PROP_POCKETBOOK_PAGES_ORIENTATION),
    /// or back to that of the books when the pages have none of their own.
    void followOrientation();
    void setupHead();       // the settings of the status line are read; the page part is laid out
    void layout();
    void drawHead(LVDrawBuf * canvas);
    void adjustBegin();
    void adjustEnd(bool keep);
    bool adjustTouch(int x, int y, CRGUITouchEventType evType);
    bool redrawAfterTouch();
    void adjustButtons(std::vector<lvRect> & rects);
    void drawAdjustPanel(LVDrawBuf * canvas);
};

#endif // PB_PAGEVIEW_H_INCLUDED
