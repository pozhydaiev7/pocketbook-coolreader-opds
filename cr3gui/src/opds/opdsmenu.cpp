// Full-screen touch lists of the CoolReader PocketBook port. See opdsmenu.h.
#include "opdsmenu.h"
#include "pb_linepic.h"

#include <inkview.h>
#include <cri18n.h>
#include <lvstring.h>
#include <lvfntman.h>

#include "mainwnd.h"
#include "settings.h"
#include "cr3pocketbook.h"
#include "opdsbrowser.h"

// the window of the book: its settings hold the tap zones and the swipes (setBookTurns)
extern V3DocViewWin * main_win;

namespace opdsui {

const char * const MARK_UP   = "\xC2\xAB ";        // "« "
const char * const MARK_PREV = "\xE2\x80\xB9 ";    // "‹ "
const char * const MARK_NEXT = " \xE2\x80\xBA";    // " ›"
const char * const MARK_OPEN = "\xC2\xBB ";        // "» "
const char * const DOT       = "  \xC2\xB7  ";     // "  ·  "
const char * const DASH      = " \xE2\x80\x94 ";   // " — "
const lChar32 ELLIPSIS = 0x2026;

lString32 u16(const std::string & s)
{
    return Utf8ToUnicode(lString8(s.c_str()));
}

lString32 fitText(LVFontRef font, const lString32 & text, int maxWidth)
{
    if (maxWidth <= 0 || (int)font->getTextWidth(text.c_str(), text.length()) <= maxWidth)
        return text;
    lChar32 ell[2] = { ELLIPSIS, 0 };
    int ellWidth = font->getTextWidth(ell, 1);
    int lo = 0, hi = text.length();
    while (lo < hi) { // longest prefix that fits together with the ellipsis
        int mid = (lo + hi + 1) / 2;
        if ((int)font->getTextWidth(text.c_str(), mid) + ellWidth <= maxWidth)
            lo = mid;
        else
            hi = mid - 1;
    }
    while (lo > 0 && (text[lo - 1] == ' ' || text[lo - 1] == ',' || text[lo - 1] == '.'))
        lo--;
    lString32 res = text.substr(0, lo);
    res << ell;
    return res;
}

int textWidth(LVFontRef font, const lString32 & text)
{
    return font->getTextWidth(text.c_str(), text.length());
}

std::vector<lString32> wrapText(LVFontRef font, const lString32 & text, int firstWidth, int width)
{
    std::vector<lString32> lines;
    lString32 line, word;
    for (int i = 0; i <= text.length(); i++) {
        lChar32 ch = i < text.length() ? text[i] : U' ';
        if (ch != U' ' && ch != U'\t' && ch != U'\r' && ch != U'\n') {
            word << ch;
            continue;
        }
        if (word.empty())
            continue;
        lString32 candidate = line.empty() ? word : line + U" " + word;
        int limit = lines.empty() ? firstWidth : width;
        if (line.empty() || textWidth(font, candidate) <= limit) {
            line = candidate;
        } else {
            lines.push_back(line);
            line = word;
        }
        word.clear();
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

lString32 menuSkinName(CRGUIWindowManager * wm)
{
    static const lChar32 * const ids[] = { U"touch-toc", U"settings", U"main" };
    CRSkinRef skin = wm->getSkin();
    if (!skin.isNull()) {
        for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); i++)
            if (!skin->pathById(ids[i]).empty())
                return lString32(U"#") + ids[i];
    }
    return lString32(U"#main");
}

// ------------------------------------------------------------ OpdsMenu

OpdsMenu::OpdsMenu(CRGUIWindowManager * wm, const lString32 & caption, lvRect & rc, bool paged)
    : CRFullScreenMenu(wm, OPDS_CMD_CLOSE, caption, 8, rc), _rows(0), _rowHeight(0), _leastRows(4), _barKept(false), _paged(paged),
      _prevCommand(OPDS_CMD_PREV), _nextCommand(OPDS_CMD_NEXT), _closeCommand(OPDS_CMD_CLOSE),
      _screen(0), _screens(0), _bookTurns(false), _plain(false), _firstRow(-1), _chosenRow(-1), _leaving(false), _keepRow(false), _rowsSet(false)
{
    if (!fontAntiAliasingActivated())
        forcePartialBwUpdates = true;
    setSkinName(menuSkinName(wm));
    _fullscreen = true;
    setAccelerators(wm->getAccTables().get("menu"));
    titleFont = fontMan->GetFont(pbScaledSize(26), 600, false, css_ff_sans_serif, lString8("Liberation Sans"));
    subFont = fontMan->GetFont(pbScaledSize(22), 400, false, css_ff_sans_serif, lString8("Liberation Sans"));
    labelFont = fontMan->GetFont(pbScaledSize(22), 600, false, css_ff_sans_serif, lString8("Liberation Sans"));
    bodyFont = fontMan->GetFont(pbScaledSize(24), 400, false, css_ff_sans_serif, lString8("Liberation Sans"));
}

// The list closed last and the row its keys stood on.
static struct { lString32 caption; int close; int row; } listKept;

OpdsMenu::~OpdsMenu()
{
    forcePartialBwUpdates = false;
    // (not _caption: a menu has it from its first drawing on)
    listKept.caption = _leaving ? lString32::empty_str : _label;
    listKept.close = _closeCommand;
    listKept.row = _chosenRow >= 0 ? _chosenRow : _selectedItem;
}

int OpdsMenu::rowKept() const
{
    return hasCursor() && _keepRow && !_label.empty() && listKept.caption == _label && listKept.close == _closeCommand ? listKept.row : -1;
}

OpdsItem * OpdsMenu::rowItem(int index) const
{
    for (size_t k = 0; index >= 0 && index < _items.length() && k < _rowItems.size(); k++)
        if ((CRMenuItem *)_rowItems[k] == _items[index])
            return _rowItems[k];
    return NULL;
}

int OpdsMenu::rowBeside(int step)
{
    const int top = getTopItem(), count = getLastOnPage() - top;
    int at = _selectedItem - top;
    if (at < 0 || at >= count)
        at = step > 0 ? -1 : count;
    for (int k = 0; k < count; k++) {
        at += step;
        if (at >= count)
            at = 0;
        else if (at < 0)
            at = count - 1;
        const OpdsItem * item = rowItem(top + at);
        if (item == NULL || !item->isText())
            return top + at;
    }
    return -1;
}

int OpdsMenu::getDefaultSelectionIndex()
{
    if (_items.length() < 1)
        return -1;
    const int top = getTopItem(), last = getLastOnPage();
    if (!hasCursor())
        return top;
    int row = _firstRow >= 0 ? top + _firstRow : rowKept();
    if (row < top)
        row = top;
    if (row >= last)
        row = last - 1;
    const OpdsItem * item = rowItem(row);
    if (item != NULL && item->isText()) {
        _selectedItem = row;
        row = rowBeside(1);
    }
    return row < 0 ? top : row;
}

void OpdsMenu::setPageCommands(int prevCommand, int nextCommand)
{
    _paged = true;
    _prevCommand = prevCommand;
    _nextCommand = nextCommand;
}

void OpdsMenu::setScreens(int screen, int screens)
{
    _screens = screens < 1 ? 1 : screens;
    _screen = screen < 0 ? 0 : (screen >= _screens ? _screens - 1 : screen);
}

bool OpdsMenu::isScrollEnabled(bool down)
{
    if (!_paged || _screens <= 0)
        return CRFullScreenMenu::isScrollEnabled(down);
    return down ? (_nextCommand != 0 && _screen + 1 < _screens) : (_prevCommand != 0 && _screen > 0);
}

// A list that follows the night mode (setFollowNight) is drawn as by day and inverted whole, as
// the pages of a PDF or a DjVu and the dictionary window are. A menu whose page stays draws only
// the rows that have changed; an inverted window is drawn whole each time, or the part left alone
// would be inverted once more.
bool OpdsMenu::nightNow() const
{
    return const_cast<OpdsMenu *>(this)->darkAtNight() && _wm->nightMode();
}

void OpdsMenu::draw()
{
    const bool whole = _pageUpdate;
    CRFullScreenMenu::draw();
    drawOver(whole);
}

void OpdsMenu::drawTitleBar()
{
    // CRMenu::draw() has counted the pages of the rows on the screen: one page
    if (_paged && _screens > 0) {
        _page = _screen + 1;
        _pages = _screens;
    }
    CRFullScreenMenu::drawTitleBar();
}

void OpdsMenu::setPlainRows()
{
    // the touch TOC with page numbers has the same rows without separator lines
    _plain = true;
    CRSkinRef skin = _wm->getSkin();
    if (!skin.isNull() && !skin->pathById(U"touch-toc-dots").empty())
        setSkinName(lString32(U"#touch-toc-dots"));
}

int OpdsMenu::ownSeparator()
{
    if (_plain)
        return 0;
    CRMenuSkinRef skin = getSkin();
    if (skin.isNull())
        return 0;
    CRRectSkinRef separator = skin->getSeparatorSkin();
    if (!separator.isNull() && separator->getMinSize().y > 0)
        return 0;
    int t = subFont->getHeight() / 16;
    return t < 1 ? 1 : t;
}

void OpdsMenu::fitCaption()
{
    CRMenuSkinRef skin = getSkin();
    if (skin.isNull() || skin->getTitleSkin().isNull())
        return;
    LVFontRef font = skin->getTitleSkin()->getFont();
    if (font.isNull())
        return;
    int avail = _rect.width() * 60 / 100;
    if (!skin->getCloseButton().isNull())
        avail -= skin->getCloseButton()->getMinSize().x;
    _label = fitText(font, _label, avail);
}

int OpdsMenu::setupRows(bool twoLines)
{
    return setupRowsOfHeight(titleFont->getHeight() + titleFont->getHeight() / 3 * 2 + (twoLines ? subFont->getHeight() : 0), 4);
}

int OpdsMenu::setupRowsOfHeight(int rowHeight, int least)
{
    _leastRows = least;
    _rowHeight = rowHeight;
    _barKept = false;
    reconfigure(0);
    fitCaption();
    return countRows();
}

int OpdsMenu::countRows()
{
    // the rows share the height of the list: a row is never lower than asked
    lvRect client;
    getClientRect(client);
    _rows = _rowHeight > 0 ? client.height() / _rowHeight : 8;
    if (_rows < _leastRows)
        _rows = _leastRows;
    if (_rows > 30)
        _rows = 30;
    _pageItems = _rows;
    return _rows;
}

int OpdsMenu::rowsFor(int total, int others)
{
    if (!_barKept && total + others > _rows) {
        _barKept = true;
        countRows();
    }
    return _rows;
}

OpdsCut OpdsMenu::cut(int total, int screen, int beside, int ahead, int shown, bool more)
{
    OpdsCut c;
    c.rows = rowsFor(more ? _rows + 1 : total, beside + ahead);
    c.perScreen = c.rows - beside > 1 ? c.rows - beside : 1;
    const int head = c.rows - beside - ahead > 1 ? c.rows - beside - ahead : 1;
    c.screens = total <= head ? 1 : 1 + (total - head + c.perScreen - 1) / c.perScreen;
    if (screen < 0)
        screen = shown < head ? 0 : 1 + (shown - head) / c.perScreen;
    c.screen = screen < c.screens ? screen : c.screens - 1;
    c.first = c.screen == 0 ? 0 : head + (c.screen - 1) * c.perScreen;
    c.last = c.first + (c.screen == 0 ? head : c.perScreen);
    if (c.last > total)
        c.last = total;
    if (more)
        c.screens++;
    setScreens(c.screen, c.screens);
    return c;
}

int OpdsMenu::scrollPages()
{
    const int pages = _paged && _screens > 0 ? _screens : CRFullScreenMenu::scrollPages();
    // (the rows are counted beside the bar, the screens are not made yet)
    return _barKept && pages < 2 ? 2 : pages;
}

void OpdsMenu::reconfigure(int flags)
{
    // (the skin has its own number of rows for a menu)
    _rowsSet = false;
    CRFullScreenMenu::reconfigure(flags);
    _rowsSet = true;
    if (_rows > 0) {
        // Another size of the screen: the rows are counted anew, with the bar when they need it now. A list its owner has
        // cut into screens, or filled up for a panel, keeps the rows it was made by.
        bool made = _screens != 0;
        for (size_t k = 0; k < _rowItems.size(); k++)
            made = made || _rowItems[k]->panel != NULL;
        if (flags != 0 && _rowHeight > 0 && !made) {
            _barKept = false;
            countRows();
            rowsFor(_items.length());
            _topItem = _topItem / _rows * _rows;
        }
        _pageItems = _rows;
        if (isPanel()) {
            setRect(getMenuRect());
            fitPanel();
        }
    }
}

bool OpdsMenu::onCommand(int command, int params)
{
    if (command == MCMD_SELECT || command == MCMD_SELECT_LONG)
        _chosenRow = _selectedItem;
    // the arrow at the caption and the Back key: one level up
    if ((command == DCMD_BUTTON_PRESSED || command == DCMD_BUTTON_PRESSED_LONG) && params == BTN_CLOSE) {
        _leaving = true;
        closeMenu(_closeCommand);
        return true;
    }
    // the arrows of the title turn the screens of the list, as the page keys do
    if (_paged && (command == DCMD_BUTTON_PRESSED || command == DCMD_BUTTON_PRESSED_LONG) &&
        (params == BTN_SCROLL_DOWN || params == BTN_SCROLL_UP)) {
        if (!isScrollEnabled(params == BTN_SCROLL_DOWN))
            return true;
        command = params == BTN_SCROLL_DOWN ? MCMD_NEXT_PAGE : MCMD_PREV_PAGE;
        params = 1;
    }
    // (the key Back is MCMD_OK in the menus: the settings are applied by it)
    if (command == MCMD_CANCEL && keysOnly() && leavesToPage())
        return CRFullScreenMenu::onCommand(command, params);
    if (command == MCMD_CANCEL || command == MCMD_OK) {
        _leaving = true;
        if (_closeCommand != getId()) {
            closeMenu(_closeCommand);
            return true;
        }
    }
    if (command == MCMD_NEXT_ITEM || command == MCMD_PREV_ITEM) {
        // The keys go over the rows to choose. (Standing on a row of text they drew it anew over the panel that lies
        // there: the address and the code of the Wi-Fi transfer, the sample of a font.) A screen of text alone is turned.
        const bool down = command == MCMD_NEXT_ITEM;
        const int row = rowBeside(down ? 1 : -1);
        if (row >= 0) {
            setCurItem(row);
            return true;
        }
        if (!isScrollEnabled(down))
            return true;
        command = down ? MCMD_NEXT_PAGE : MCMD_PREV_PAGE;
        params = 1;
    }
    if (command == MCMD_SELECT_LONG) {
        // a branch of the contents: the mark before it has only a tap
        const OpdsItem * item = rowItem(_selectedItem);
        if (item != NULL && item->toggleCommand != 0 && item->branch > 0) {
            closeMenu(item->toggleCommand, item->toggleParam);
            return true;
        }
    }
    if (_paged) {
        // Page keys of the reader flip the screens of the list.
        if ((command == MCMD_SCROLL_FORWARD || command == MCMD_NEXT_PAGE) && _nextCommand != 0) {
            _leaving = true;
            closeMenu(_nextCommand);
            return true;
        }
        if ((command == MCMD_SCROLL_BACK || command == MCMD_PREV_PAGE) && _prevCommand != 0) {
            _leaving = true;
            closeMenu(_prevCommand);
            return true;
        }
    }
    if (command == MCMD_PREV_PAGE && getTopItem() == 0) {
        // the first screen: one level up too (CRMenu closed the list with the id of the menu: the Wi-Fi transfer went on
        // with its screen gone)
        _leaving = true;
        closeMenu(_closeCommand);
        return true;
    }
    const bool turned = command == MCMD_NEXT_PAGE || command == MCMD_PREV_PAGE || command == MCMD_SCROLL_FORWARD
                        || command == MCMD_SCROLL_BACK;
    const bool done = CRFullScreenMenu::onCommand(command, params);
    if (turned && hasCursor()) {
        // (the list is still here: none of these closes it now)
        const OpdsItem * item = rowItem(_selectedItem);
        const int row = item != NULL && item->isText() ? rowBeside(1) : -1;
        if (row >= 0)
            setCurItem(row);
    }
    return done;
}

bool OpdsMenu::onTouchEvent(int x, int y, CRGUITouchEventType evType)
{
    // a swipe first: it may end on a mark
    if (swipeTouch(x, y, evType))
        return true;
    // a tap on the mark of a branch opens or closes it; a tap on the rest of the row goes to it
    if (evType == CRTOUCH_UP) {
        lvPoint pt(x, y);
        const int top = getTopItem();
        for (int i = top; i < top + _pageItems && i < _items.length(); i++)
            for (size_t k = 0; k < _rowItems.size(); k++) {
                OpdsItem * item = _rowItems[k];
                if ((CRMenuItem *)item == _items[i] && item->toggleCommand != 0 && item->toggleRect.isPointInside(pt)) {
                    const lvRect & rc = item->toggleRect;
                    closeMenu(item->toggleCommand, item->toggleSteps > 0 ? (x - rc.left) * item->toggleSteps / rc.width() : item->toggleParam);
                    return true;
                }
            }
    }
    if (_bookTurns && _paged) {
        if (evType == CRTOUCH_DOWN)
            _touchStart = lvPoint(x, y);
        else if (evType == CRTOUCH_UP && bookTapTurns(x, y))
            return true;
    }
    return CRFullScreenMenu::onTouchEvent(x, y, evType);
}

bool OpdsMenu::bookTapTurns(int x, int y)
{
    if (main_win == NULL)
        return false;
    lvPoint pt(x, y);
    // the title has its arrows and the way back
    lvRect client;
    getClientRect(client);
    if (!client.isPointInside(pt))
        return false;
    // a row to choose (a button, a version) takes the tap
    const int top = getTopItem();
    for (int i = top; i < top + _pageItems && i < _items.length(); i++)
        for (size_t k = 0; k < _rowItems.size(); k++)
            if ((CRMenuItem *)_rowItems[k] == _items[i] && !_rowItems[k]->isText()
                    && _rowItems[k]->drawnRect.isPointInside(pt))
                return false;
    // the zone of the tap as a book counts it, the touch begun and ended in it
    CRPropRef props = main_win->getProps();
    const int zone = getTapZone(x, y, props);
    if (zone != getTapZone(_touchStart.x, _touchStart.y, props))
        return false;
    int command = 0, param = 0;
    getCommandForTapZone(zone, props, false, command, param);
    if (command != DCMD_PAGEDOWN && command != DCMD_PAGEUP)
        return false;
    // a page turn at the first or the last screen does nothing, as at the ends of a book
    const bool next = command == DCMD_PAGEDOWN;
    if (isScrollEnabled(next))
        _wm->postCommand(next ? MCMD_NEXT_PAGE : MCMD_PREV_PAGE, 1);
    return true;
}

int OpdsMenu::rowTextWidth()
{
    lvRect client;
    getClientRect(client);
    int width = client.width() - 2 * (titleFont->getHeight() / 3);
    CRMenuSkinRef skin = getSkin();
    if (!skin.isNull() && !skin->getItemSkin().isNull()) {
        lvRect borders = skin->getItemSkin()->getBorderWidths();
        width -= borders.left + borders.right;
    }
    return width;
}

void OpdsMenu::add(int command, const lString32 & title, const lString32 & subtitle)
{
    if (command == _closeCommand && (title.startsWith(lString32(MARK_PREV)) || title.startsWith(lString32(MARK_UP))))
        return;
    addItem(new OpdsItem(this, command, title, subtitle));
}

// ------------------------------------------------------------ OpdsItem

OpdsItem::OpdsItem(OpdsMenu * menu, int id, const lString32 & title, const lString32 & subtitle, Kind kind)
    : CRMenuItem(menu, id, title, LVImageSourceRef(), LVFontRef()),
      indent(0), mark(false), branch(-1), toggleCommand(0), toggleParam(0), toggleSteps(0), button(false), panel(NULL),
      panelRows(0), picture(NULL), _owner(menu), _title(title), _subtitle(subtitle), _kind(kind)
{
    menu->_rowItems.push_back(this);
}

// The chevrons of the lists stand in a square of a part of the height of the font; the pictures have a
// ground of one light colour: that of the row.
int drawBranchMark(LVDrawBuf & buf, int x, int top, int height, int size, lUInt32 color, int open)
{
    const int side = size * 5 / 12 < 6 ? 6 : size * 5 / 12, big = side * 2;
    const int cy = top + height / 2 + size / 16;
    if (open >= 0)
        picDraw(buf, lvRect(x - side / 2, cy - side, x - side / 2 + big, cy + side), open == 0 ? PIC_NEXT : PIC_DOWN, side * 3 / 2, color,
                buf.GetBackgroundColor());
    return side + size / 4;
}

int drawRowMark(LVDrawBuf & buf, int x, int top, int height, int size, lUInt32 color)
{
    // the row read now: a dot, which is not taken for the way into a branch
    const int width = size * 5 / 12 < 6 ? 6 : size * 5 / 12, d = width * 2 / 3;
    const int cy = top + height / 2 + size / 16;
    picFrame(buf, lvRect(x, cy - d / 2, x + d, cy - d / 2 + d), d / 2, d / 2 < 3 ? d : d / 2, color, buf.GetBackgroundColor());
    return width + size / 4;
}

void OpdsItem::Draw(LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected)
{
    (void)valueSkin;
    (void)selected;
    _itemDirty = false;
    drawnRect = rc;
    skin->draw(buf, rc);
    buf.SetTextColor(skin->getTextColor());
    buf.SetBackgroundColor(skin->getBackgroundColor());

    if (panel != NULL && panelRows > 0) {
        // the rows above are drawn already, with the lines between them: the panel goes over
        lvRect area(rc.left, rc.bottom - panelRows * rc.height(), rc.right, rc.bottom);
        // (from the top of its first row: the last row of a screen may be lower than the others)
        for (int k = panelRows - 1; panelRows > 1 && k < (int)_owner->_rowItems.size(); k++)
            if (_owner->_rowItems[k] == this) {
                const lvRect & top = _owner->_rowItems[k - panelRows + 1]->drawnRect;
                if (!top.isEmpty() && top.top < area.top && top.top > area.top - rc.height())
                    area.top = top.top;
            }
        lvRect oldClip;
        buf.GetClipRect(&oldClip);
        buf.SetClipRect(&area);
        buf.FillRect(area, skin->getBackgroundColor());
        panel->drawPanel(buf, area, skin->getTextColor());
        buf.SetClipRect(&oldClip);
        return;
    }

    LVFontRef tf = _kind == ROW && _subtitle.empty() && !button && !font.isNull() ? font : _owner->titleFont;
    LVFontRef sf = _owner->subFont;
    lvRect borders = skin->getBorderWidths();
    int pad = tf->getHeight() / 3;
    lvRect r = rc;
    r.left += borders.left + pad;
    r.right -= borders.right + pad;
    r.top += borders.top;
    r.bottom -= borders.bottom;
    if (r.width() <= 0 || r.height() <= 0)
        return;

    // the line under the row, where the skin draws none between the rows of this menu
    int line = _owner->ownSeparator();
    if (line > 0)
        buf.FillRect(r.left, rc.bottom - line, r.right, rc.bottom, skin->getTextColor());

    lvRect oldClip;
    buf.GetClipRect(&oldClip);
    buf.SetClipRect(&r);

    if (_kind == TEXT) {
        int gap = sf->getHeight() / 8;
        int h1 = first.font.isNull() ? 0 : first.font->getHeight();
        int h2 = second.font.isNull() ? 0 : second.font->getHeight();
        int total = h1 + (h2 > 0 ? gap + h2 : 0);
        int y = r.top + (r.height() - total) / 2;
        int y2 = y + h1 + gap;
        // Each line in the middle of its half of the row: the lines of a text that runs over
        // several rows stand at even steps. With both lines in the middle of the row the text
        // had a wider gap after every second line: reported as an empty line between the first
        // and the second date of "Reading days", whose first date shares a row with the heading.
        int half = r.height() / 2;
        if (h1 <= half && h2 <= half) {
            y = r.top + (half - h1) / 2;
            y2 = r.top + half + (half - h2) / 2;
        }
        if (first.rule) {
            // section line at the top of the row
            int t = sf->getHeight() / 16;
            if (t < 1)
                t = 1;
            buf.FillRect(r.left, rc.top + t, r.right, rc.top + 2 * t, skin->getTextColor());
        }
        drawLine(buf, first, r, y, first.font.isNull() ? 0 : first.font->getBaseline());
        drawLine(buf, second, r, y2, second.font.isNull() ? 0 : second.font->getBaseline());
    } else if (button) {
        // a frame with round corners, the title in its middle; drawn here and not by the skin, so
        // it is the same in every skin
        int margin = tf->getHeight() / 5;
        lvRect bar(r.left, r.top + margin, r.right, r.bottom - margin);
        picFrame(buf, bar, picRadius(bar.height()), std::max(2, tf->getHeight() / 18), 0x000000, 0xFFFFFF);
        lString32 t = fitText(tf, _title, bar.width() - 2 * pad);
        tf->DrawTextString(&buf, bar.left + (bar.width() - textWidth(tf, t)) / 2,
                           bar.top + (bar.height() - tf->getHeight()) / 2,
                           t.c_str(), t.length(), U'?', NULL, false, 0);
    } else if (_subtitle.empty()) {
        lvRect tr = r;
        tr.left += indent;
        if (!aside.empty()) {
            // page number at the right edge, on the baseline of the title
            int aw = textWidth(sf, aside);
            int base = r.top + (r.height() - tf->getHeight()) / 2 + tf->getBaseline();
            sf->DrawTextString(&buf, r.right - aw, base - sf->getBaseline(),
                               aside.c_str(), aside.length(), U'?', NULL, false, 0);
            tr.right -= aw + sf->getHeight();
        }
        if (branch >= 0) {
            const int x = tr.left;
            tr.left += drawBranchMark(buf, x, r.top, r.height(), tf->getHeight(), skin->getTextColor(),
                                      branch == 0 ? -1 : branch - 1);
            // the place for the finger: the indent before the mark and the mark, the whole height
            toggleRect = branch > 0 ? lvRect(rc.left, rc.top, tr.left, rc.bottom) : lvRect();
        }
        if (mark)
            tr.left += drawRowMark(buf, tr.left, r.top, r.height(), tf->getHeight(), skin->getTextColor());
        else if (picture != NULL)
            // (the pictures of the rows stand one under another, marked or not)
            tr.left += std::max(6, tf->getHeight() * 5 / 12) + tf->getHeight() / 4;     // (the width drawRowMark gives)
        if (picture != NULL) {
            const int high = r.height() * 9 / 10, wide = std::min(high * 3, tr.width() * 2 / 5), top = r.top + (r.height() - high) / 2;
            picture->drawPicture(buf, lvRect(tr.left, top, tr.left + wide, top + high), getId());
            tr.left += wide + pad;
        }
        lString32 t = fitText(tf, _title, tr.width());
        tf->DrawTextString(&buf, tr.left, r.top + (r.height() - tf->getHeight()) / 2,
                           t.c_str(), t.length(), U'?', NULL, false, 0);
    } else {
        int gap = sf->getHeight() / 8;
        int total = tf->getHeight() + gap + sf->getHeight();
        int y = r.top + (r.height() - total) / 2;
        // The page number at the right edge and the mark of the current row, as a row of one line
        // has them (they were left out here: the places found and the scales showed neither).
        lvRect tr = r;
        if (!aside.empty()) {
            int aw = textWidth(sf, aside);
            sf->DrawTextString(&buf, r.right - aw, y + tf->getBaseline() - sf->getBaseline(),
                               aside.c_str(), aside.length(), U'?', NULL, false, 0);
            tr.right -= aw + sf->getHeight();
        }
        int titleLeft = tr.left;
        if (mark)
            titleLeft += drawRowMark(buf, tr.left, y, tf->getHeight(), tf->getHeight(), skin->getTextColor());
        lString32 t = fitText(tf, _title, tr.right - titleLeft);
        lString32 s = fitText(sf, _subtitle, tr.width());
        tf->DrawTextString(&buf, titleLeft, y, t.c_str(), t.length(), U'?', NULL, false, 0);
        sf->DrawTextString(&buf, tr.left, y + tf->getHeight() + gap, s.c_str(), s.length(), U'?', NULL, false, 0);
    }
    buf.SetClipRect(&oldClip);
}

void OpdsItem::drawLine(LVDrawBuf & buf, const InfoLine & line, const lvRect & r, int y, int baseline)
{
    if (line.font.isNull() || (line.text.empty() && line.label.empty()))
        return;
    // the label and the text share the font and the baseline; the label is gray
    int top = y + baseline - line.font->getBaseline();
    int x = r.left + line.indent;
    if (line.center) {
        int width = textWidth(line.font, line.label) + textWidth(line.font, line.text);
        if (width < r.width())
            x = r.left + (r.width() - width) / 2;
    }
    if (!line.label.empty()) {
        lUInt32 color = buf.GetTextColor();
        buf.SetTextColor(OPDSUI_LABEL_COLOR);
        lString32 l = fitText(line.font, line.label, r.right - x);
        line.font->DrawTextString(&buf, x, top, l.c_str(), l.length(), U'?', NULL, false, 0);
        buf.SetTextColor(color);
        x += textWidth(line.font, l);
    }
    lString32 t = fitText(line.font, line.text, r.right - x);
    line.font->DrawTextString(&buf, x, top, t.c_str(), t.length(), U'?', NULL, false, 0);
}

void activate(CRGUIWindowManager * wm, OpdsMenu * menu, int row)
{
    const int rows = menu->rowsFor(menu->getItems().length());
    if (row >= 0 && rows > 0)
        menu->setFirstRow(row % rows);
    else
        row = menu->rowKept();
    menu->reconfigure(0);
    menu->setCurPage(row > 0 && rows > 0 ? row / rows : 0);
    wm->activateWindow(menu);
    wm->update(true);
    CRLog::info("Touch list shown, %d items, top window is the list: %d",
                menu->getItems().length(), wm->getTopVisibleWindow() == menu ? 1 : 0);
}

} // namespace opdsui
