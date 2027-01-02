// The plate that leads back after a jump (pb_returnbar.h).
#include <crengine.h>
#include <crgui.h>
#include <cri18n.h>
#include "pb_returnbar.h"
#include "pb_linepic.h"
#include "settings.h"

PbReturnBar & pbReturnBarOfBook()
{
    static PbReturnBar bar;
    return bar;
}

PbReturnBar & pbReturnBarOfPages()
{
    static PbReturnBar bar;
    return bar;
}

void PbReturnBar::jumped(const lString32 & file, const Place & from, int to)
{
    if (file != _file)
        close();
    _file = file;
    // (a jump after a jump, neither of them read on from: the place that was read stays)
    if (from.link || _places.empty() || _places.back().link)
        _places.push_back(from);
    _turns = 0;
    _page = to;
    _drawn = false;
    if (_places.back().page == to && !_places.back().link)
        _places.pop_back();         // back at that place by another jump
}

bool PbReturnBar::pageShown(const lString32 & file, int page, int home, int pages)
{
    if (_places.empty())
        return false;
    if (file != _file) {
        close();
        return false;
    }
    // The book was laid out anew (the font, the margins, the screen turned): the page has another number, and nobody has turned one.
    const bool anew = pages != _pages || (home >= 0 && home != _places.back().page);
    _pages = pages;
    if (anew && home >= 0)
        _places.back().page = home;
    if (page != _page || anew) {
        _page = page;
        if (page == _places.back().page) {
            // the reader has turned the pages back to it
            _places.pop_back();
            _turns = 0;
            return !_places.empty();
        }
        if (!anew && !_places.back().link && ++_turns >= TURNS) {
            _places.pop_back();
            _turns = 0;
        }
    }
    return !_places.empty();
}

PbReturnBar::Place PbReturnBar::take()
{
    Place place;
    if (!_places.empty()) {
        place = _places.back();
        _places.pop_back();
    }
    _turns = 0;
    _page = place.page;
    return place;
}

void PbReturnBar::drop(int page)
{
    if (!_places.empty())
        _places.pop_back();
    _turns = 0;
    _page = page;
}

void PbReturnBar::close()
{
    _places.clear();
    _turns = 0;
    _down = NONE;
    _back = _cross = lvRect();
}

void PbReturnBar::draw(LVDrawBuf & buf, const lvRect & page, int dpi, const lString32 & number, lUInt32 color, lUInt32 back)
{
    const int height = (int)(dpi * 9 / 25.4f + 0.5f), line = dpi / 110 + 1, gap = (int)(dpi * 2 / 25.4f + 0.5f);
    LVFontRef font = fontMan->GetFont(height * 42 / 100, 400, false, css_ff_sans_serif, lString8("Liberation Sans"));
    lString32 text(_("To page $1"));
    text.replaceParam(1, number);
    const int words = font->getTextWidth(text.c_str(), text.length()), arrow = height * 62 / 100;
    int width = height / 3 + arrow + height / 6 + words + height / 2 + height;
    if (width > page.width() - gap * 2)
        width = page.width() - gap * 2;
    const int x = page.left + (page.width() - width) / 2, y = page.bottom - gap - height;
    const lvRect rc(x, y, x + width, y + height);
    _cross = lvRect(rc.right - height, rc.top, rc.right, rc.bottom);
    _back = lvRect(rc.left, rc.top, _cross.left, rc.bottom);
    // (the corners of the plate are round: the page shows in them, and around the plate a strip of the page keeps its letters
    // off the line)
    const int radius = picRadius(height);
    lvRect in = rc;
    in.shrink(line);
    buf.FillRect(lvRect(in.left + radius, in.top, in.right - radius, in.bottom), back);
    buf.FillRect(lvRect(in.left, in.top + radius, in.right, in.bottom - radius), back);
    for (int i = 0; i < radius; i++) {
        // the part of the row between the two corners
        int from = 0;
        const int dy = radius - i;
        while (from < radius && (radius - from) * (radius - from) + dy * dy > radius * radius)
            from++;
        buf.FillRect(lvRect(rc.left + from + 1, rc.top + i, rc.right - from - 1, rc.top + i + 1), back);
        buf.FillRect(lvRect(rc.left + from + 1, rc.bottom - 1 - i, rc.right - from - 1, rc.bottom - i), back);
    }
    picFrame(buf, rc, radius, line, color, back);
    buf.FillRect(_cross.left, rc.top + height / 5, _cross.left + 2, rc.bottom - height / 5, color);
    lvRect oldClip;
    buf.GetClipRect(&oldClip);
    lvRect clip = _back;
    clip.shrink(line);
    buf.SetClipRect(&clip);
    const lvRect arrowRc(rc.left + height / 3, rc.top, rc.left + height / 3 + arrow, rc.bottom);
    picDraw(buf, arrowRc, "M20 12 L4 12 M11 5 L4 12 L11 19", arrow, color, back, arrow / 11.0f);
    buf.SetTextColor(color);
    buf.SetBackgroundColor(back);
    font->DrawTextString(&buf, arrowRc.right + height / 6, rc.top + (height - font->getHeight()) / 2, text.c_str(), text.length(), U'?',
                         NULL, false, 0);
    buf.SetClipRect(&oldClip);
    _drawn = true;
    picDraw(buf, _cross, PIC_NONE, height * 74 / 100, color, back, height * 74 / 100 / 14.0f);
}

PbReturnBar::Part PbReturnBar::at(const lvPoint & pt) const
{
    return !isShown() ? NONE : _cross.isPointInside(pt) ? CROSS : _back.isPointInside(pt) ? BACK : NONE;
}

bool PbReturnBar::touch(const lvPoint & pt, bool down, bool up, Part & part)
{
    part = NONE;
    if (down) {
        _down = at(pt);
        return false;   // (the page learns where the finger went down, as of every touch)
    }
    if (_down == NONE)
        return false;
    // the finger that went down on the plate: a swipe begun there is one of the page
    if (!up)
        return at(pt) != NONE;
    const Part was = _down;
    _down = NONE;
    if (at(pt) != was)
        return at(pt) != NONE;
    part = was;
    return true;
}

bool PbReturnBar::placeOf(const lString32 & name, lvRect & rc, lString32 & names) const
{
    if (!isShown() || !_drawn)
        return false;
    names << "@return | @noreturn | ";
    if (name != "@return" && name != "@noreturn")
        return false;
    rc = name == "@return" ? _back : _cross;
    return true;
}

// ------------------------------------------------------------------------------------ the book
// one command may carry out another one (the contents: the page), and both are watched: the one inside tells of the jump
static int jumpsTold = 0;

PbJumpWatch::PbJumpWatch(LVDocView * view, bool watch, bool link) : _view(NULL), _told(jumpsTold)
{
    if (!watch || view == NULL || !view->isDocumentOpened() || !view->IsRendered())
        return;
    ldomXPointer at = view->getBookmark();
    if (at.isNull())
        return;
    _view = view;
    _from.path = at.toString();
    _from.page = view->getCurPage();
    _from.link = link;
}

void PbJumpWatch::done()
{
    LVDocView * view = _view;
    _view = NULL;
    if (view == NULL || _told != jumpsTold || !view->isDocumentOpened() || !view->IsRendered())
        return;
    const int page = view->getCurPage();
    if (page != _from.page)
    {
        jumpsTold++;
        pbReturnBarOfBook().jumped(view->getNavigationPath(), _from, page);
    }
}

int pbReturnPage(LVDocView * view)
{
    const PbReturnBar & bar = pbReturnBarOfBook();
    if (!bar.isShown() || view->getDocument() == NULL)
        return -1;
    const ldomXPointer at = view->getDocument()->createXPointer(bar.place().path);
    return at.isNull() ? -1 : view->getBookmarkPage(at);
}

bool pbReturnBack(LVDocView * view)
{
    PbReturnBar & bar = pbReturnBarOfBook();
    if (!bar.isShown() || view->getDocument() == NULL)
        return false;
    const ldomXPointer at = view->getDocument()->createXPointer(bar.take().path);
    if (at.isNull())
        return false;
    view->goToBookmark(at);
    return true;
}
