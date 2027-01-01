// Full-screen touch lists of the CoolReader PocketBook port, in the touch-TOC style:
// rows with a bold title and a second line and two-line text rows. A long list is shown screen by
// screen: the screens are turned with the arrows of the title, the screen number is between them,
// as in every menu of CoolReader.
// Used by the OPDS catalog browser, the reading statistics and the contents list.
#ifndef OPDSMENU_H
#define OPDSMENU_H

#include <crgui.h>
#include <string>
#include <vector>
#include "fsmenu.h"

namespace opdsui {

// UTF-8 (lString32(const char*) decodes UTF-8).
extern const char * const MARK_UP;   // "« "  one level up
extern const char * const MARK_PREV; // "‹ "  previous screen
extern const char * const MARK_NEXT; // " ›"  next screen
extern const char * const MARK_OPEN; // "» "  sub-catalog
extern const char * const DOT;       // "  ·  "
extern const char * const DASH;      // " — "
extern const lChar32 ELLIPSIS;

// Mark of the current row (the chapter of the open page in the contents): a filled triangle
// pointing right, drawn in the middle of the row at x. size is the height of the font of the row.
// Returns the width taken together with the gap before the text.
int drawRowMark(LVDrawBuf & buf, int x, int top, int height, int size, lUInt32 color);

// Mark of a branch of a tree (the contents): a hollow triangle pointing right when the branch is
// closed and down when it is open, drawn in the middle of the row at x. size is the height of the
// font of the row. Returns the width taken together with the gap before the text, the same for a
// row with no branch (open < 0: nothing drawn), so the titles of a level stand in one line.
int drawBranchMark(LVDrawBuf & buf, int x, int top, int height, int size, lUInt32 color, int open);

lString32 u16(const std::string & s);

// Cuts text to fit maxWidth, ending with an ellipsis.
lString32 fitText(LVFontRef font, const lString32 & text, int maxWidth);

int textWidth(LVFontRef font, const lString32 & text);

// Splits a paragraph into lines: the first one fits firstWidth, the others fit width.
// A word longer than the line stays whole and is cut with an ellipsis when drawn.
std::vector<lString32> wrapText(LVFontRef font, const lString32 & text, int firstWidth, int width);

// One line of a text screen: an optional label (gray), then the text (black), in one font
// and on one baseline. A line without text is a gap between blocks.
struct InfoLine {
    lString32 label;
    lString32 text;
    LVFontRef font;
    int indent;
    // a thin line above it: the line starts a section of the screen
    bool rule;
    // in the middle of the row, not at its left edge
    bool center;
    InfoLine() : indent(0), rule(false), center(false) {}
};

// color of the labels of text lines
#define OPDSUI_LABEL_COLOR 0x555555

// Menu skin for the list screens. The touch-TOC skin exists only in the FW5 touch skins;
// with any other skin a missing menu skin has no item or title parts, and drawing it crashes.
lString32 menuSkinName(CRGUIWindowManager * wm);

class OpdsMenu;

// A part of a list screen drawn by its owner, not as rows: see OpdsItem::panel.
class OpdsPanel
{
public:
    virtual ~OpdsPanel() {}
    // rc: the rectangle of the panel, filled with the background of the rows already
    virtual void drawPanel(LVDrawBuf & buf, const lvRect & rc, lUInt32 textColor) = 0;
    // rc: a strip before the title of the row with this id (OpdsItem::picture)
    virtual void drawPicture(LVDrawBuf & buf, const lvRect & rc, int id) { (void)buf; (void)rc; (void)id; }
};

// One row of a list: title (bold) and an optional second line, or two lines of plain text.
// A tap closes the list and posts the id of the row.
class OpdsItem : public CRMenuItem
{
public:
    enum Kind { ROW, TEXT };

    OpdsItem(OpdsMenu * menu, int id, const lString32 & title, const lString32 & subtitle, Kind kind = ROW);
    virtual void Draw(LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected);

    // Text row lines.
    InfoLine first, second;
    // Regular row: left indent of the title in pixels and a short text at the right edge
    // (a page number), in the font of the second line.
    int indent;
    lString32 aside;
    // Regular row: the triangle mark of the current row before the title
    bool mark;
    // Regular row of a tree: -1 none, 0 a row with no branch under it (room kept), 1 a closed
    // branch, 2 an open one. A tap on the mark and on the indent before it closes the list and
    // posts toggleCommand with toggleParam instead of the id of the row.
    int branch;
    int toggleCommand;
    int toggleParam;
    // the place of the mark is a scale of so many equal parts, and the part tapped is the parameter; 0: no scale
    int toggleSteps;
    // where the mark was drawn, in the coordinates of the screen (set by Draw)
    lvRect toggleRect;
    // where the row was drawn last, in the coordinates of the screen (set by Draw)
    lvRect drawnRect;
    // a row of text, not one to choose (Kind TEXT)
    bool isText() const { return _kind == TEXT; }
    // Regular row drawn as a button: a dark bar with the title in the middle, light on dark.
    // The main action of a screen, so that it does not look like a line of its text.
    bool button;
    // Regular row without a second line: the font of its title, when it is not the one of the
    // list (a font face shown in its own letters)
    LVFontRef font;
    // The row is the last of panelRows rows the panel takes: the rows above it are empty text
    // rows, and the panel is drawn over all of them when this row is drawn.
    OpdsPanel * panel;
    int panelRows;
    // Regular row without a second line: a small picture of its owner before the title.
    OpdsPanel * picture;

protected:
    // the list of the row: its fonts (a row of a list of its own draws itself, pb_filemgr.cpp)
    OpdsMenu * _owner;
private:
    void drawLine(LVDrawBuf & buf, const InfoLine & line, const lvRect & r, int y, int baseline);

    lString32 _title;
    lString32 _subtitle;
    Kind _kind;
};

// A list of rows cut into screens, see OpdsMenu::cut.
struct OpdsCut
{
    int rows;       // the rows of a screen, those beside the list too
    int screens;    // how many screens there are
    int screen;     // the one shown, from 0
    int perScreen;  // the rows of the list on a screen; the first one may have fewer
    int first;      // the rows of the list on the screen shown: from this one ...
    int last;       // ... to the one before this
};

// Full-screen touch list in the touch-TOC style, with its own fonts and row count.
class OpdsMenu : public CRFullScreenMenu
{
    int _rows;
    int _rowHeight;     // the least height of a row, and how few of them a screen has (countRows)
    int _leastRows;
    bool _barKept;      // the rows are counted beside the bar that turns the screens (rowsFor)
    bool _paged;
    int _prevCommand;
    int _nextCommand;
    int _closeCommand;
    int _screen;   // screen of the list shown, from 0
    int _screens;  // screens of the list; 0: the menu counts its own pages
    bool _bookTurns; // the screens are turned as the pages of a book, see setBookTurns()
    bool _plain;   // rows without lines between them, see setPlainRows()
    lvPoint _touchStart;
    // the rows of this class among the items (a tap on the mark of a branch is looked for in them)
    std::vector<OpdsItem *> _rowItems;
    friend class OpdsItem;
    // the tap of setBookTurns(): true when it turned a screen or was a page turn at the end
    bool bookTapTurns(int x, int y);
    int _firstRow;
    int _chosenRow; // the row a key chose: the menu forgets it when it closes
    bool _leaving;  // closed by its way back, or for another screen of it
    bool _keepRow;
    OpdsItem * rowItem(int index) const;
    // the next row to choose on the screen, on the side of step (1, -1), round the ends; -1: only text here
    int rowBeside(int step);
    int countRows();
    // The rows of a screen for a list of total rows, others of them on every screen beside the list: as setupRows gave
    // them when all of it fits, else fewer, with the bar that turns the screens under them.
    int rowsFor(int total, int others = 0);
    friend void activate(CRGUIWindowManager * wm, OpdsMenu * menu, int row);
protected:
    virtual int scrollPages();
    // (the rows of these lists are counted by countRows: with fewer of them the last ones, the sample of a font, went
    // to a second screen)
    virtual void fitRows() { }
    virtual void fitPanel() { if (_rowsSet) CRFullScreenMenu::fitPanel(); }
    bool _rowsSet;      // reconfigure() has put _rows in the place of the rows of the skin
    // the page counter of the title shows the screens of the list
    virtual void drawTitleBar();
    // (CRGUIWindowBase::flush inverts the window in the night mode)
    virtual void draw();
    // what a list of its own draws beside the rows, before the list is inverted; whole: everything
    // is drawn again, or else only the rows that have changed
    virtual void drawOver(bool whole) { (void)whole; }
public:
    LVFontRef titleFont;
    LVFontRef subFont;
    LVFontRef labelFont; // bold, the size of subFont
    LVFontRef bodyFont;  // description text

    // paged: page keys of the reader and the arrows of the title post OPDS_CMD_NEXT / OPDS_CMD_PREV
    // instead of paging the menu
    OpdsMenu(CRGUIWindowManager * wm, const lString32 & caption, lvRect & rc, bool paged);
    virtual ~OpdsMenu();
    // Page keys and the arrows of the title post these commands; 0 leaves that side to the menu.
    void setPageCommands(int prevCommand, int nextCommand);
    // The list is one of several screens: the title shows "screen / screens" between its arrows,
    // an arrow is active when there is a screen on its side.
    void setScreens(int screen, int screens);
    virtual bool isScrollEnabled(bool down);
    // The row the keys start from is the first one of the screen shown: a list opened on a later
    // screen (activate with a page) had its first row of all chosen, which is not on the screen.
    // By keys: the row asked for (setFirstRow), or the one chosen last in the same list, when it is only shown again
    // (a file marked, a font tried); a row of text is stepped over.
    virtual int getDefaultSelectionIndex();
    // the row of the screen shown the keys start from
    void setFirstRow(int row) { _firstRow = row; }
    // The list is shown again after something done with a row of it (a file marked, a font tried): the keys stay on that
    // row. Not for a list that is opened anew: its owner knows the difference, so it is asked for.
    void keepRow() { _keepRow = true; }
    // the row chosen last in the list of this caption, when it is kept; -1: none
    int rowKept() const;
    // The arrow at the caption and the Back key post this command (one level up);
    // by default they post the menu id (OPDS_CMD_CLOSE: back to the book).
    void setCloseCommand(int command) { _closeCommand = command; }
    // the list is drawn to be inverted: a picture that must not be is inverted by its owner first
    bool nightNow() const;
    // Rows without separator lines between them (text screens), when the skin has such a menu.
    void setPlainRows();
    // The rows of a list are told apart by a line, as the items of the settings menu are. The
    // menu of the touch contents has no separator in some skins (pb618fw5, pb631fw5, pb700fw5):
    // there the rows draw the line themselves. Its height in pixels, 0 when the skin draws it
    // or the rows are plain.
    int ownSeparator();
    // true when the skin draws the lines between the rows, those of a panel too
    bool rowsParted() { return ownSeparator() == 0; }
    // The screens of the list (setPageCommands) are turned as the pages of a book are: a tap in a
    // zone of the screen whose action in a book turns a page forward or back, on a row of text or
    // on the empty part of the list (a horizontal swipe turns the screens of every list). A row to choose and the title keep their taps. The screens of the notes
    // of a version (a tester: leaf them by taps on the sides and by swipes; the owner: the controls
    // of the book).
    void setBookTurns(bool on) { _bookTurns = on; }
    virtual bool onTouchEvent(int x, int y, CRGUITouchEventType evType);

    // Shortens the caption so it does not run under the close button and the page counter.
    void fitCaption();
    // Number of rows that fit on the screen with two text lines per row.
    int setupRows(bool twoLines);
    // Number of rows of the given height that fit on the screen (rows drawn by a list of its own:
    // the covers of the file manager), not fewer than least.
    int setupRowsOfHeight(int rowHeight, int least = 2);
    // Cuts a list of total rows into screens, for a list whose owner adds the rows of one screen only: after setupRows,
    // before the rows are added. Counts the rows beside the bar that turns the screens, when there is more than one,
    // and tells the menu the number of the screen (setScreens). The only way to these numbers: a list that divided by
    // the rows of setupRows had its last ones pressed together by the bar. (A list given to the menu whole needs none
    // of this: activate() counts for it.)
    // screen: the one to show, put within the list; -1: the one with the row `shown` of the list.
    // beside: rows of every screen that are not of the list; ahead: more of them on the first screen.
    // more: the list goes on after what is known of it (a catalog gives it in parts): one more screen is counted.
    OpdsCut cut(int total, int screen, int beside = 0, int ahead = 0, int shown = 0, bool more = false);
    virtual void reconfigure(int flags);
    virtual bool onCommand(int command, int params = 0);

    // Width available for the text of a row (see OpdsItem::Draw).
    int rowTextWidth();
    // A row. A row with the close command of the list (setCloseCommand, set before the rows
    // are added) and the mark of a way back is not added: the arrow at the caption and the
    // Back key do the same, and the row under that arrow was reported as a duplicate.
    void add(int command, const lString32 & title, const lString32 & subtitle = lString32::empty_str);
};

// Shows the menu as the top window.
/// row: the list opens on the screen of this row, the keys stand on it; -1: on the row kept (OpdsMenu::keepRow), or on
/// the first one.
void activate(CRGUIWindowManager * wm, OpdsMenu * menu, int row = -1);

} // namespace opdsui

#endif // OPDSMENU_H
