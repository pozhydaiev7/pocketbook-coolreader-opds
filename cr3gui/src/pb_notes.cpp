/*
 * A footnote over the page. See pb_notes.h.
 */
#include "pb_notes.h"

#include <cri18n.h>
#include <fb2def.h>
#include <string>
#include <vector>

#include "cr3pocketbook.h"
#include "mainwnd.h"
#include "settings.h"

namespace {

enum { NOTE_LONGEST = 20000, NOTE_GUESSED_LONGEST = 3000, NOTE_FOLLOWING = 12 };

bool nameIn(const lString32 & name, const char * const * names)
{
    for (; *names != NULL; names++)
        if (name == *names)
            return true;
    return false;
}

bool isHeading(ldomNode * node)
{
    static const char * const names[] = { "h1", "h2", "h3", "h4", "h5", "h6", "title", "subtitle", NULL };
    return nameIn(node->getNodeName(), names);
}

bool isBlock(ldomNode * node)
{
    static const char * const names[] = { "p", "li", "div", "aside", "section", "article", "blockquote", "dd", "dt", "dl",
                                          "ol", "ul", "table", "tr", "td", "th", "footer", "figure", "pre", "cite", "poem",
                                          "stanza", "v", "epigraph", "text-author", "footnote", "note", "body", NULL };
    return isHeading(node) || nameIn(node->getNodeName(), names);
}

bool isBody(ldomNode * node)
{
    static const char * const names[] = { "body", "DocFragment", "FictionBook", "html", NULL };
    return node->isRoot() || nameIn(node->getNodeName(), names);
}

lString32 attribute(ldomNode * node, const char * name)
{
    return node->getAttributeValue(name);
}

/// One of the words of an attribute ("epub:type" and "role" may have several).
bool hasWord(const lString32 & value, const char * const * words)
{
    lString32Collection parts;
    parts.split(value, lString32(" "));
    for (int i = 0; i < parts.length(); i++)
        if (nameIn(parts[i], words))
            return true;
    return false;
}

/// The element says that it is a note.
bool saysNote(ldomNode * node)
{
    static const char * const types[] = { "footnote", "endnote", "rearnote", "note", NULL };
    static const char * const roles[] = { "doc-footnote", "doc-endnote", NULL };
    const lString32 name = node->getNodeName();
    return name == "footnote" || name == "note" || hasWord(attribute(node, "type"), types)
           || hasWord(attribute(node, "role"), roles);
}

/// The element says that it holds notes: a chapter of them, no note itself.
bool holdsNotes(ldomNode * node)
{
    static const char * const bodies[] = { "notes", "comments", "footnotes", "endnotes", "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x87\xD0\xB0\xD0\xBD\xD0\xB8\xD1\x8F",
                                           "\xD1\x81\xD0\xBD\xD0\xBE\xD1\x81\xD0\xBA\xD0\xB8", "\xD0\xBA\xD0\xBE\xD0\xBC\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x82\xD0\xB0\xD1\x80\xD0\xB8\xD0\xB8", NULL };   // (notes, footnotes, comments in Russian)
    static const char * const types[] = { "footnotes", "endnotes", "rearnotes", NULL };
    static const char * const roles[] = { "doc-footnotes", "doc-endnotes", NULL };
    if (node->getNodeName() == "body") {
        // (by its bytes: a Russian name is not one of the 8-bit texts the engine compares with)
        const lString8 name = UnicodeToUtf8(attribute(node, "name").lowercase());
        for (const char * const * n = bodies; *n != NULL; n++)
            if (name == *n)
                return true;
        return false;
    }
    return hasWord(attribute(node, "type"), types) || hasWord(attribute(node, "role"), roles);
}

/// The nearest element around the node, itself included, that is a note or holds notes; NULL: none.
ldomNode * notesAround(ldomNode * node)
{
    for (; node != NULL && !node->isNull() && !node->isRoot(); node = node->getParentNode())
        if (node->isElement() && (saysNote(node) || holdsNotes(node)))
            return node;
    return NULL;
}

bool isInside(ldomNode * node, ldomNode * block)
{
    for (; node != NULL && !node->isNull(); node = node->isRoot() ? NULL : node->getParentNode())
        if (node == block)
            return true;
    return false;
}

/// The note as the engine has found it when the book was parsed, for the bottom of the page: marked by booknotes.cpp
/// (NoteBody), or by fb2.css for <body name="notes">. It knows more ways to mark a note than what is asked here, and looks at
/// all the links of the book at once. NULL: it has found none around the place.
ldomNode * foundNote(ldomNode * dest)
{
    for (ldomNode * n = dest; n != NULL && !n->isNull() && !n->isRoot() && !isBody(n); n = n->getParentNode()) {
        if (!n->isElement())
            continue;
        if (n->hasAttribute(attr_NoteBody))
            return n;
        css_style_ref_t style = n->getStyle();
        if (!style.isNull() && STYLE_HAS_CR_HINT(style, FOOTNOTE_INPAGE))
            return n;
    }
    return NULL;
}

/// The mark without brackets and dots: "[1]" is "1", "2)" is "2", a raised sign for a digit is the digit.
lString32 bareMark(const lString32 & text)
{
    lString32 bare;
    for (int i = 0; i < text.length(); i++) {
        lChar32 c = text[i];
        if (c == 0xB9 || c == 0xB2 || c == 0xB3)
            c = c == 0xB9 ? '1' : c == 0xB2 ? '2' : '3';
        else if (c == 0x2070 || (c >= 0x2074 && c <= 0x2079))
            c = '0' + (c - 0x2070);
        if (c > ' ' && c != 0xA0 && c != '[' && c != ']' && c != '(' && c != ')' && c != '{' && c != '}' && c != '.' && c != ':')
            bare << c;
    }
    return bare;
}

/// A number, or the signs a note is marked with.
bool looksLikeMark(const lString32 & bare)
{
    if (bare.empty() || bare.length() > 4)
        return false;
    bool digits = true, signs = true;
    for (int i = 0; i < bare.length(); i++) {
        const lChar32 c = bare[i];
        digits = digits && c >= '0' && c <= '9';
        signs = signs && (c == '*' || c == '#' || c == 0x2020 || c == 0x2021 || c == 0xA7 || c == 0xB6 || c == 0x2217);
    }
    return digits || signs;
}

bool isRaised(ldomNode * a)
{
    for (ldomNode * n = a; n != NULL && !n->isNull() && !n->isRoot() && !isBlock(n); n = n->getParentNode())
        if (n->getNodeName() == "sup")
            return true;
    for (ldomNode * n = a; n != NULL && n->isElement() && n->getChildCount() > 0; n = n->getChildNode(0))
        if (n->getNodeName() == "sup")
            return true;
    css_style_ref_t style = a->getStyle();
    return !style.isNull() && style->vertical_align.type == css_val_unspecified
           && style->vertical_align.value == css_va_super;
}

/// The text of a note as paragraphs of FB2: what is bold, slanted, raised or lowered stays so.
class Writer
{
    lString8 _out, _line;
    lString32 _mark, _plain;    // the mark of the note; the paragraph without its tags
    bool _text;
    std::vector<const char *> _open;

    static const char * styleOf(const lString32 & name)
    {
        if (name == "em" || name == "i" || name == "emphasis")
            return "emphasis";
        if (name == "strong" || name == "b")
            return "strong";
        if (name == "sup")
            return "sup";
        return name == "sub" ? "sub" : NULL;
    }
    void openTags()
    {
        for (size_t i = 0; i < _open.size(); i++)
            _line << "<" << _open[i] << ">";
    }
    int _longest;
public:
    int length;
    Writer(const lString32 & mark, int longest) : _mark(mark), _text(false), _longest(longest), length(0) { }
    bool tooLong() const { return length > _longest; }
    void endParagraph()
    {
        // (the number of the note in a paragraph of its own: the title of the window says it)
        const lString32 bare = _out.empty() ? bareMark(_plain) : lString32::empty_str;
        if (_text && (bare.empty() || (bare != _mark && !looksLikeMark(bare)))) {
            for (size_t i = _open.size(); i-- > 0; )
                _line << "</" << _open[i] << ">";
            _out << "<p>" << _line << "</p>";
        }
        _line.clear();
        _plain.clear();
        _text = false;
        openTags();
    }
    void text(const lString32 & s)
    {
        lString32 safe;
        for (int i = 0; i < s.length(); i++) {
            const lChar32 c = s[i];
            if (c == '<')
                safe << "&lt;";
            else if (c == '>')
                safe << "&gt;";
            else if (c == '&')
                safe << "&amp;";
            else if (c >= ' ')
                safe << c;
            else if (c == '\n' || c == '\t')
                safe << U' ';
            if (c > ' ' && c != 0xA0) {
                _text = true;
                length++;
            }
        }
        _line << UnicodeToUtf8(safe);
        _plain << s;
    }
    void node(ldomNode * n)
    {
        if (n == NULL || n->isNull() || tooLong())
            return;
        if (n->isText()) {
            text(n->getText());
            return;
        }
        const lString32 name = n->getNodeName();
        if (name == "br") {
            endParagraph();
            return;
        }
        if (name == "a") {
            // the way back from the note to the text: an arrow, which leads nowhere here
            const lString32 bare = bareMark(n->getText());
            if (bare.length() == 1 && ((bare[0] >= 0x2190 && bare[0] <= 0x21FF) || bare[0] == '^' || bare[0] == 0x23CE))
                return;
        }
        const char * style = styleOf(name);
        const bool block = isBlock(n);
        if (block)
            endParagraph();
        if (style != NULL) {
            _open.push_back(style);
            _line << "<" << style << ">";
        }
        for (int i = 0; i < (int)n->getChildCount() && !tooLong(); i++)
            node(n->getChildNode(i));
        if (style != NULL) {
            _line << "</" << style << ">";
            _open.pop_back();
        }
        if (block)
            endParagraph();
    }
    lString8 result()
    {
        endParagraph();
        return _out;
    }
};

bool hasId(ldomNode * node)
{
    if (node->isNull() || !node->isElement())
        return false;
    if (!attribute(node, "id").empty() || (node->getNodeName() == "a" && !attribute(node, "name").empty()))
        return true;
    return node->getChildCount() > 0 && hasId(node->getChildNode(0));
}

} // namespace

bool pbNoteOf(LVDocView * view, ldomXRange * link, PbNote & note)
{
    if (view == NULL || link == NULL || view->getDocument() == NULL)
        return false;
    note.link = link->getHRef();
    if (note.link.length() < 2 || note.link[0] != '#')
        return false;
    ldomDocument * doc = view->getDocument();
    ldomNode * dest = doc->getNodeById(doc->getAttrValueIndex(note.link.substr(1).c_str()));
    if (dest == NULL || dest->isNull() || !dest->isElement() || isBody(dest)) {
        CRLog::info("footnote: the link %s leads to no place inside the text", UnicodeToUtf8(note.link).c_str());
        return false;
    }
    ldomNode * a = link->getStart().getNode();
    while (a != NULL && !a->isNull() && !(a->isElement() && a->getNodeName() == "a"))
        a = a->isRoot() ? NULL : a->getParentNode();
    if (a == NULL || a->isNull())
        return false;
    note.mark = a->getText();
    note.mark.trim();
    const lString32 mark = bareMark(note.mark);
    // Why a link is taken for none is told in the log: a book of a reader with notes of another kind is not at hand.
    struct Told {
        const PbNote & note;
        const char * why;
        ~Told()
        {
            if (why != NULL)
                CRLog::info("footnote: the link %s (\"%s\") is taken for no note: %s", UnicodeToUtf8(note.link).c_str(),
                            UnicodeToUtf8(note.mark.substr(0, 20)).c_str(), why);
        }
    } told = { note, NULL };

    ldomNode * found = foundNote(dest);
    if (found != NULL && !isInside(a, found)) {
        Writer writer(mark, NOTE_LONGEST);
        writer.node(found);
        note.body = writer.result();
        if (!writer.tooLong() && !note.body.empty())
            return true;
    }

    // what holds the note: the place the link leads to may be an anchor inside it
    ldomNode * block = dest;
    while (!isBlock(block)) {
        block = block->getParentNode();
        if (block == NULL || block->isNull() || isBody(block)) {
            told.why = "no paragraph around its place";
            return false;
        }
    }
    // (the number of a note in its title, <title><p id="n1">1</p></title>: the title is what the note follows)
    while (!isHeading(block) && block->getParentNode() != NULL && !block->getParentNode()->isNull() && isHeading(block->getParentNode()))
        block = block->getParentNode();
    const bool heading = isHeading(block);

    // The book says so: the link is marked as one to a note, or it leads to a note, or into what holds notes, from outside of
    // it. (From inside the same notes it is the way back, or a note that names another one; the chapter of the notes and its
    // heading are places to go to.)
    static const char * const linkTypes[] = { "note", "noteref", NULL };
    static const char * const linkRoles[] = { "doc-noteref", NULL };
    bool said = hasWord(attribute(a, "type"), linkTypes) || hasWord(attribute(a, "role"), linkRoles);
    if (holdsNotes(dest) && !saysNote(dest)) {
        told.why = "it leads to the chapter of the notes";
        return false;
    }
    if (!said && !heading) {
        ldomNode * notes = notesAround(dest);
        said = notes != NULL && notesAround(a) != notes;
    }
    // Most EPUB files say nothing. A note then: a short mark that leads forward to a short text which is no heading (the rest
    // is asked when the text is known). What can be told without the text comes first: this is asked at every tap on a link.
    if (!said && (heading || !looksLikeMark(mark) || ldomXPointerEx(a, 0).compare(ldomXPointerEx(dest, 0)) >= 0)) {
        told.why = heading ? "it leads to a heading" : !looksLikeMark(mark) ? "its text is no number and no sign" : "it leads back";
        return false;
    }
    Writer writer(mark, said ? NOTE_LONGEST : NOTE_GUESSED_LONGEST);
    writer.node(block);
    // A note whose number stands in a paragraph or a heading of its own: what follows, up to the next place that is led to.
    if (writer.length <= mark.length() + 3 || heading) {
        ldomNode * parent = block->getParentNode();
        const int count = parent != NULL && !parent->isNull() ? (int)parent->getChildCount() : 0;
        for (int i = block->getNodeIndex() + 1, n = 0; i < count && n < NOTE_FOLLOWING && !writer.tooLong(); i++, n++) {
            ldomNode * next = parent->getChildNode(i);
            if (next->isElement() && (isHeading(next) || hasId(next)))
                break;
            writer.node(next);
        }
    }
    told.why = writer.tooLong() ? "the text is too long" : "there is no text";
    if (writer.tooLong())
        return false;
    note.body = writer.result();
    if (note.body.empty())
        return false;
    told.why = NULL;
    if (said)
        return true;
    // The mark is raised, or in brackets, or the text begins with it. (The numbers of the pages in a list of them and the
    // chapters of a contents are none of these.)
    if (isRaised(a) || (note.mark.length() > 2 && (note.mark[0] == '[' || note.mark[0] == '(')))
        return true;
    lString32 begins = bareMark(block->getText().substr(0, 12));
    if (begins.startsWith(mark) && (begins.length() == mark.length() || begins[mark.length()] < '0' || begins[mark.length()] > '9'))
        return true;
    told.why = "the number is not raised and the text does not begin with it";
    return false;
}

bool pbNoteAt(LVDocView * view, const lvPoint & pt, int reach, PbNote & note)
{
    ldomXRangeList list;
    view->getCurrentPageLinks(list);
    int best = -1, bestFar = reach + 1;
    for (int i = 0; i < list.length(); i++) {
        LVArray<lvRect> rects;
        list[i]->getSegmentRects(rects);
        for (int j = 0; j < rects.length(); j++) {
            lvPoint a = rects[j].topLeft(), b = rects[j].bottomRight();
            if (!view->docToWindowPoint(a) || !view->docToWindowPoint(b, true))
                continue;
            const int dx = pt.x < a.x ? a.x - pt.x : pt.x > b.x ? pt.x - b.x : 0;
            const int dy = pt.y < a.y ? a.y - pt.y : pt.y > b.y ? pt.y - b.y : 0;
            const int far = dx > dy ? dx : dy;
            if (far < bestFar) {
                bestFar = far;
                best = i;
            }
        }
    }
    return best >= 0 && pbNoteOf(view, list[best], note);
}

// ------------------------------------------------------------------------------------ the window
void PbNoteWindow::open(CRGUIWindowManager * wm, LVDocView * book, const PbNote & note)
{
    wm->activateWindow(new PbNoteWindow(wm, book, note));
}

PbNoteWindow::PbNoteWindow(CRGUIWindowManager * wm, LVDocView * book, const PbNote & note)
    : CRViewDialog(wm, lString32::empty_str, lString8::empty_str, lvRect(), false, true), _note(note), _head(0), _bar(0),
      _frame(3), _started(false)
{
    _caption = lString32(_("Footnote"));
    if (!_note.mark.empty() && _note.mark.length() <= 8)
        _caption << " " << bareMark(_note.mark);
    // the letters of the book, a little smaller
    LVDocView * view = getDocView();
    const int size = book->getFontSize() * 9 / 10;
    view->setDefaultFontFace(book->getDefaultFontFace());
    view->setFontSize(size > 16 ? size : 16);
    view->setBackgroundColor(0xFFFFFF);
    view->setTextColor(0x000000);
    view->setPageMargins(lvRect(size, size / 2, size, size / 2));
    view->setVisiblePageCount(1);   // (a window this low is wide enough for two pages)
    _stream = LVCreateStringStream(makeFb2Xml(_note.body));
    view->LoadDocument(_stream, U"note.fb2");
    layout();
}

/// The window is as high as the note, up to some half of the screen; a longer one is turned by the bar.
void PbNoteWindow::layout()
{
    const lvRect screen = _wm->getScreen()->getRect();
    LVDocView * view = getDocView();
    const int place = view->getPageCount() > 1 ? view->getCurPage() : 0, pages = view->getPageCount();
    _head = pbScaledSize(96);
    const int width = screen.width() - _frame * 2, most = screen.height() * 55 / 100 - _head;
    view->Resize(width, most);
    const lvRect margins = view->getPageMargins();
    int height = view->GetFullHeight() + margins.top + margins.bottom + 2;
    _bar = 0;
    if (view->getPageCount() > 1 || height > most) {
        _bar = _wm->pagingBarHeight();
        height = most - _bar;
    }
    view->Resize(width, height);
    if (_bar == 0 && view->getPageCount() > 1) {
        // (a line kept whole by the pages asks for more than the height of the text)
        _bar = _wm->pagingBarHeight();
        height = most - _bar;
        view->Resize(width, height);
    }
    if (pages > 1 && place > 0)
        view->goToPage(place * view->getPageCount() / pages);
    _rect = lvRect(0, screen.bottom - _head - height - _bar - _frame * 2, screen.right, screen.bottom);
    // (without a touch screen there is no cross: Back closes the window)
    _crossRc = lvRect(CRMenu::keysOnly() ? _rect.right : _rect.right - _head, _rect.top, _rect.right, _rect.top + _head);
    setDirty();
}

void PbNoteWindow::setRect(const lvRect & rc)
{
    // (the constructor of the text window asks for a place before there is a text)
    CR_UNUSED(rc);
}

void PbNoteWindow::reconfigure(int flags)
{
    CR_UNUSED(flags);
    _skin.Clear();
    layout();
}

void PbNoteWindow::draw()
{
    LVDrawBuf & buf = *_wm->getScreen()->getCanvas();
    const lUInt32 black = 0x000000, white = 0xFFFFFF, gray = 0xAAAAAA;
    buf.FillRect(_rect, black);
    lvRect in = _rect;
    in.shrink(_frame);
    buf.FillRect(in, white);
    // the title, "Go to" and the cross
    LVFontRef bold = fontMan->GetFont(pbScaledSize(38), 700, false, css_ff_sans_serif, lString8("Liberation Sans"));
    LVFontRef plain = fontMan->GetFont(pbScaledSize(34), 400, false, css_ff_sans_serif, lString8("Liberation Sans"));
    buf.SetTextColor(black);
    buf.SetBackgroundColor(white);
    const int pad = _head / 3, middle = in.top + _head / 2;
    bold->DrawTextString(&buf, in.left + pad, middle - bold->getHeight() / 2, _caption.c_str(), _caption.length(), U'?',
                         NULL, false, 0);
    lString32 goText = CRMenu::keysOnly() ? lString32("OK: ") : lString32::empty_str;
    goText << lString32(_("Go to the note"));
    const int goWidth = plain->getTextWidth(goText.c_str(), goText.length());
    _goRc = lvRect(_crossRc.left - goWidth - pad * 2, _rect.top, _crossRc.left, _rect.top + _head);
    plain->DrawTextString(&buf, _goRc.left + pad, middle - plain->getHeight() / 2, goText.c_str(), goText.length(), U'?',
                          NULL, false, 0);
    if (!_crossRc.isEmpty()) {
        buf.FillRect(_crossRc.left, in.top + _head / 5, _crossRc.left + 2, in.top + _head * 4 / 5, gray);
        _wm->drawLeaveSign(buf, _crossRc, black, white);
    }
    buf.FillRect(in.left, in.top + _head - 2, in.right, in.top + _head, black);
    // the text
    LVDocView * view = getDocView();
    LVDocImageRef page = view->getPageImage(0);
    _wm->getScreen()->draw(page->getDrawBuf(), in.left, in.top + _head);
    if (_bar > 0) {
        const lvRect bar(in.left, in.bottom - _bar, in.right, in.bottom);
        buf.FillRect(bar, white);
        buf.FillRect(bar.left, bar.top, bar.right, bar.top + 2, black);
        const int third = bar.width() / 3, now = view->getCurPage(), count = view->getPageCount();
        _wm->drawPagingArrow(buf, lvRect(bar.left, bar.top, bar.left + third, bar.bottom), false, now > 0 ? black : gray, white);
        _wm->drawPagingArrow(buf, lvRect(bar.right - third, bar.top, bar.right, bar.bottom), true,
                             now + 1 < count ? black : gray, white);
        lString32 label = lString32::itoa(now + 1);
        label << " / " << lString32::itoa(count);
        const int w = bold->getTextWidth(label.c_str(), label.length());
        buf.SetTextColor(black);
        buf.SetBackgroundColor(white);
        bold->DrawTextString(&buf, (bar.left + bar.right - w) / 2, (bar.top + bar.bottom - bold->getHeight()) / 2,
                             label.c_str(), label.length(), U'?', NULL, false, 0);
    }
}

bool PbNoteWindow::placeOf(const lString32 & name, lvRect & rc, lString32 & names)
{
    names << "@close | @go | @next | @prev | " << _caption << " | ";
    const int third = _rect.width() / 3;
    const lvRect bar(_rect.left, _rect.bottom - _bar, _rect.right, _rect.bottom);
    if (name == "@close")
        rc = _crossRc;
    else if (name == "@go")
        rc = _goRc;
    else if (name == "@next" && _bar > 0)
        rc = lvRect(bar.right - third, bar.top, bar.right, bar.bottom);
    else if (name == "@prev" && _bar > 0)
        rc = lvRect(bar.left, bar.top, bar.left + third, bar.bottom);
    else if (_caption.startsWith(name))
        rc = lvRect(_rect.left, _rect.top, _goRc.left, _rect.top + _head);
    else
        return false;
    return true;
}

bool PbNoteWindow::turn(int delta)
{
    LVDocView * view = getDocView();
    const int page = view->getCurPage() + delta;
    if (page < 0 || page >= view->getPageCount())
        return true;
    view->goToPage(page);
    setDirty();
    _wm->postEvent(new CRGUIUpdateEvent(false));
    return true;
}

void PbNoteWindow::close()
{
    CRGUIWindowManager * wm = _wm;
    wm->closeWindow(this);      // (deleted)
    wm->postEvent(new CRGUIUpdateEvent(false));
}

void PbNoteWindow::go()
{
    const lString32 link = _note.link;
    CRGUIWindowManager * wm = _wm;
    wm->closeWindow(this);      // (deleted)
    pbFollowLink(link);
    wm->postEvent(new CRGUIUpdateEvent(false));
}

bool PbNoteWindow::onCommand(int command, int params)
{
    switch (command) {
    case MCMD_CANCEL:
        close();
        return true;
    case DCMD_BUTTON_PRESSED:
        if (params == BTN_CLOSE)
            close();
        return true;
    case MCMD_OK:
        go();
        return true;
    case DCMD_PAGEDOWN:
    case DCMD_LINEDOWN:
    case MCMD_SCROLL_FORWARD:
    case PB_CMD_DOWN:
    case PB_CMD_RIGHT:
        return turn(1);
    case DCMD_PAGEUP:
    case DCMD_LINEUP:
    case MCMD_SCROLL_BACK:
    case PB_CMD_UP:
    case PB_CMD_LEFT:
        return turn(-1);
    default:
        return true;
    }
}

bool PbNoteWindow::onTouch(int x, int y, CRGUITouchEventType evType)
{
    const lvPoint pt(x, y);
    if (evType == CRTOUCH_DOWN) {
        _down = pt;
        _started = true;
        return true;
    }
    // (the finger that opened the window by a long tap is lifted over it: no tap of its own)
    if (evType != CRTOUCH_UP || !_started)
        return true;
    _started = false;
    const int dx = x - _down.x, dy = y - _down.y;
    const bool from = _rect.isPointInside(_down), to = _rect.isPointInside(pt);
    if (from && _bar > 0) {
        const int swipe = _wm->listSwipe(dx, dy);
        if (swipe != 0)
            return turn(swipe);
    }
    if (from != to)
        return true;
    if (!to) {
        // a tap beside the window closes it
        close();
        return true;
    }
    if (_crossRc.isPointInside(pt) && _crossRc.isPointInside(_down)) {
        close();
        return true;
    }
    if (_goRc.isPointInside(pt) && _goRc.isPointInside(_down)) {
        go();
        return true;
    }
    if (_bar > 0 && y >= _rect.top + _head) {
        const int third = _rect.width() / 3;
        if (x < _rect.left + third)
            return turn(-1);
        if (x >= _rect.right - third)
            return turn(1);
    }
    return true;
}
