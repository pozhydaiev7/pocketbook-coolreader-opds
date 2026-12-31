// Contents of the book as a plain touch list. See pb_toclist.h.
#include "pb_toclist.h"

#include <cri18n.h>
#include <lvstring.h>

#include "pb_toc.h"
#include "cr3pocketbook.h"
#include "opds/opdsmenu.h"
#include "mainwnd.h"
#include <string.h>

using namespace opdsui;

PbTocList & PbTocList::instance()
{
    static PbTocList list;
    return list;
}

namespace {
// the text the keyboard of "Find a chapter" writes into
char findText[128];

void findTyped(char * s)
{
    const bool typed = s != NULL && *s;
    if (!typed)
        findText[0] = 0;
    executeCommand(PB_TOC_LIST_CMD_FIND_APPLY, typed ? 1 : 0);
}
}

void PbTocList::open(CRGUIWindowManager * wm, const tocentry * toc, int length, int currentPage)
{
    keep(toc, length, currentPage);
    show(wm);
}

/// The entries whose name has the text looked for, in the order of the contents, whatever branch
/// they are in.
void PbTocList::findRows()
{
    _rows.clear();
    for (size_t i = 0; i < _entries.size(); i++) {
        lString32 name = _entries[i].text;
        name.lowercase();
        if (name.pos(_filter) >= 0)
            _rows.push_back((int)i);
    }
}

void PbTocList::showTouch(bool found)
{
    std::vector<lString8> texts;
    std::vector<tocentry> toc;
    const size_t count = found ? _rows.size() : _entries.size();
    texts.reserve(count);
    for (size_t r = 0; r < count; r++)
        texts.push_back(UnicodeToUtf8(_entries[found ? _rows[r] : r].text));
    for (size_t r = 0; r < count; r++) {
        const Entry & e = _entries[found ? _rows[r] : r];
        tocentry t;
        memset(&t, 0, sizeof(t));
        // (the chapters found stand in one column, whatever branch each is in)
        t.level = found ? 1 : e.level;
        t.page = e.page;
        t.position = e.position;
        t.text = const_cast<char *>(texts[r].c_str());
        toc.push_back(t);
    }
    // (the window copies the entries; in the mode of the chapters found it does not keep them here)
    CRTocMenu::foundMode = found;
    main_win->showTocTouchMenu(toc.empty() ? NULL : &toc[0], (int)toc.size(), _currentPage);
    CRTocMenu::foundMode = false;
}

void PbTocList::keep(const tocentry * toc, int length, int currentPage, bool touch)
{
    _touch = touch;
    _currentPage = currentPage;
    // own copy: the reader frees its contents array when it jumps to a page
    _entries.clear();
    _current = 0;
    std::vector<int> levels;
    for (int i = 0; i < length; i++) {
        Entry e;
        e.level = toc[i].level;
        e.page = toc[i].page;
        e.position = toc[i].position;
        e.text = Utf8ToUnicode(lString8(toc[i].text != NULL ? toc[i].text : ""));
        _entries.push_back(e);
        levels.push_back(e.level);
        if (currentPage >= toc[i].position)
            _current = i;
    }
    _tree.init(levels, _current, pbTocCollapsed());
    _tree.rows(_rows);
    _screen = -1; // the screen of the current chapter
    _filter.clear();
}

void PbTocList::show(CRGUIWindowManager * wm)
{
    lvRect rc = wm->getScreen()->getRect();
    OpdsMenu * menu = new OpdsMenu(wm, lString32(_("Contents")), rc, false);
    menu->setPlainRows();
    // the contents stand in the place of the page read: dark in the night mode, as the page is
    const bool found = !_filter.empty();
    // (the chapters found have a second line: the part of the book they are in)
    menu->setupRows(found);
    // a row of the list itself: the search, or the way back from it (the row "Back to the
    // book" is not one: the arrow of the title does it, OpdsMenu::add leaves it out)
    const bool findRow = found || (int)_entries.size() > PB_TOC_FIND_FROM;
    int rows = menu->rowsFor((int)_rows.size(), findRow ? 1 : 0);
    if (findRow && rows > 1)
        rows--;
    menu->setCloseCommand(PB_TOC_LIST_CMD_CLOSE);
    menu->setPageCommands(PB_TOC_LIST_CMD_PREV, PB_TOC_LIST_CMD_NEXT);

    // a long list is turned with the arrows of the title
    int total = (int)_rows.size();
    _perScreen = rows;
    if (_perScreen < 1)
        _perScreen = 1;
    int screens = total > 0 ? (total + _perScreen - 1) / _perScreen : 1;
    if (_screen < 0)
        _screen = PbTocTree::rowOf(_rows, _current) / _perScreen;
    if (_screen >= screens)
        _screen = screens - 1;
    menu->setScreens(_screen, screens);

    menu->add(PB_TOC_LIST_CMD_CLOSE, lString32(MARK_PREV) + lString32(_("Back to the book")));
    if (found)
        menu->add(PB_TOC_LIST_CMD_FIND_ALL, lString32(MARK_UP) + lString32(_("Show the whole contents")),
                  lString32(_("Found")) + U": " + lString32::itoa(total));
    else if (findRow)
        menu->add(PB_TOC_LIST_CMD_FIND, lString32(_("Find a chapter")) + U"\x2026");
    int levelIndent = menu->subFont->getHeight();
    const bool branched = !found && _tree.branched();
    int first = _screen * _perScreen;
    for (int r = first; r < total && r < first + _perScreen; r++) {
        const int i = _rows[r];
        const Entry & e = _entries[i];
        // a chapter found: under its name the part of the book it stands in (the entry of the
        // first level above it), which tells two chapters of one name apart
        lString32 part;
        if (found && e.level > 1)
            for (int k = i - 1; k >= 0; k--)
                if (_entries[k].level <= 1) {
                    part = _entries[k].text;
                    break;
                }
        OpdsItem * item = new OpdsItem(menu, PB_TOC_SAFE_CMD_RANGE + e.page, e.text, part);
        item->mark = i == _current; // chapter of the current page
        item->indent = found ? 0 : (e.level > 1 ? e.level - 1 : 0) * levelIndent;
        item->aside = lString32::itoa(e.page);
        if (branched) {
            item->branch = !_tree.hasChildren(i) ? 0 : _tree.isOpen(i) ? 2 : 1;
            item->toggleCommand = PB_TOC_LIST_CMD_TOGGLE;
            item->toggleParam = i;
        }
        menu->addItem(item);
    }
    if (_toggled)
        menu->keepRow();
    _toggled = false;
    activate(wm, menu);
}

bool PbTocList::onCommand(CRGUIWindowManager * wm, int command, int params)
{
    switch (command) {
    case PB_TOC_LIST_CMD_CLOSE:
        return true;
    case PB_TOC_LIST_CMD_PREV:
        if (_screen > 0)
            _screen--;
        show(wm);
        return true;
    case PB_TOC_LIST_CMD_NEXT:
        if ((_screen + 1) * _perScreen < (int)_rows.size())
            _screen++;
        show(wm);
        return true;
    case PB_TOC_LIST_CMD_FILLER:
        show(wm);
        return true;
    case PB_TOC_LIST_CMD_FIND:
        findText[0] = 0;
        pbOpenKeyboard(_("Find a chapter"), findText, sizeof(findText) - 1, findTyped);
        return true;
    case PB_TOC_LIST_CMD_FIND_APPLY:
        // nothing typed, or the keyboard was left: the list as it was
        if (params) {
            _filter = Utf8ToUnicode(lString8(findText));
            _filter.trim();
            _filter.lowercase();
            if (!_filter.empty()) {
                findRows();
                _screen = 0;
            }
        }
        if (_touch)
            showTouch(!_filter.empty());
        else
            show(wm);
        return true;
    case PB_TOC_LIST_CMD_FIND_ALL:
        _filter.clear();
        _tree.rows(_rows);
        _screen = -1;
        if (_touch)
            showTouch(false);
        else
            show(wm);
        return true;
    case PB_TOC_LIST_CMD_TOGGLE:
        // the screen stays where it is: the rows under the entry open or close below it
        _tree.toggle(params);
        _tree.rows(_rows);
        _toggled = true;
        show(wm);
        return true;
    default:
        return true;
    }
}
