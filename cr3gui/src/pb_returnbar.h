/*
 * The way back after a jump: a plate at the bottom of the page, "To page 123" and a cross. It stands on the page as the ribbon
 * of a bookmark does (pb_ribbon.h), it is no window: the pages are turned under it, the tap zones, the menu and the keys work
 * as ever. Over a book and over the pages of a PDF or a DjVu.
 *
 * It was a window with small arrows after a link (linksdlg.h), and no page could be turned while it was open: a long note was
 * read only after the way back from it had been closed. After the slider and the contents there was no way back to be seen.
 *
 * After a link the plate stays until it is used or closed, and a chain of links goes back step by step. After any other jump
 * (the slider, the contents, a page typed, a bookmark, a citation, the beginning and the end) it goes by itself when the pages
 * have been turned three times; several such jumps in a row lead back to the place that was read, not to the jump before.
 */
#ifndef PB_RETURNBAR_H_INCLUDED
#define PB_RETURNBAR_H_INCLUDED

#include <vector>
#include <lvtypes.h>
#include <lvstring.h>
#include <lvdrawbuf.h>

class PbReturnBar
{
public:
    enum { TURNS = 3 };
    enum Part { NONE, BACK, CROSS };
    struct Place {
        lString32 path;     ///< the place in the text of a book; empty over the pages of a file
        int page;           ///< from 0: of the file, or where the place of the text stood then
        bool link;          ///< the jump was made by a link
        Place() : page(-1), link(false) { }
    };

    PbReturnBar() : _turns(0), _page(-1), _pages(-1), _drawn(false) { }

    /// The reader has gone from `from` to the page `to` of the document `file`.
    void jumped(const lString32 & file, const Place & from, int to);
    /// The page is being drawn: counts the turns. False: there is nothing to go back to.
    /// home: the page of the place the plate leads to, pages: how many there are, both in the layout of now.
    bool pageShown(const lString32 & file, int page, int home, int pages);
    bool isShown() const { return !_places.empty(); }
    /// The place the plate leads to (isShown).
    const Place & place() const { return _places.back(); }
    /// The plate is used: gives the place and takes it off; the place of the link before it, if any, is next.
    Place take();
    /// The page is the one the plate leads to: the place goes, the one before it is next.
    void drop(int page);
    /// The cross: all of it goes.
    void close();

    /// Draws the plate over `page`, the part of the screen under (or above) the status line.
    void draw(LVDrawBuf & buf, const lvRect & page, int dpi, const lString32 & number, lUInt32 color, lUInt32 back);
    /// The part of the plate under the finger, as it was drawn last.
    Part at(const lvPoint & pt) const;
    /// The touch of a page. Taken: the finger went down and up on the plate; part: what it pressed.
    bool touch(const lvPoint & pt, bool down, bool up, Part & part);
    /// For the scripts of the tests.
    bool placeOf(const lString32 & name, lvRect & rc, lString32 & names) const;

private:
    std::vector<Place> _places;
    lString32 _file;
    int _turns, _page, _pages;
    bool _drawn;        // the plate is on the page
    lvRect _back, _cross;
    Part _down;
};

/// The plate of the book and the one of the pages of a PDF or a DjVu.
PbReturnBar & pbReturnBarOfBook();
PbReturnBar & pbReturnBarOfPages();

class LVDocView;
/// While a command that may jump is carried out in the book: when the page is another one at its end, the plate leads back.
class PbJumpWatch
{
    LVDocView * _view;
    PbReturnBar::Place _from;
    int _told;          // the jumps told of when it began
public:
    PbJumpWatch(LVDocView * view, bool watch, bool link = false);
    ~PbJumpWatch() { done(); }
    /// The jump is made: called before the page is drawn when the command draws it itself.
    void done();
};
/// The page (from 0) the plate of the book leads to, in the layout of now; -1: the place is not in the book any more.
int pbReturnPage(LVDocView * view);
/// The plate of the book is used: the book goes to its place.
bool pbReturnBack(LVDocView * view);

#endif // PB_RETURNBAR_H_INCLUDED
