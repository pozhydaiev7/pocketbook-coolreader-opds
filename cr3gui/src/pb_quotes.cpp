// The citations of all books. See pb_quotes.h.
#include "pb_quotes.h"

#include <cri18n.h>
#include <inkview.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "cr3pocketbook.h"
#include "mainwnd.h"
#include "opds/opdsmenu.h"
#include "pb_marknames.h"
#include "pb_returnbar.h"
#ifdef CR3_PAGEDOC
#include "pb_pageview.h"
#include "pb_pdfbook.h"
#include "pb_bookmaker.h"
#endif
#ifdef POCKETBOOK_PRO
#include "pb_kosync.h"
#endif

using namespace opdsui;

bool pbOpenBookOfManager(const lString32 & path);   // cr3pocketbook.cpp
lString32 pbCurrentBookFile();

namespace {

lString32 tr(const char * text)
{
    return lString32(_(text));
}

/// the list on the screen, NULL when it is closed
class QuotesMenu : public OpdsMenu
{
public:
    static QuotesMenu * shown;
    QuotesMenu(CRGUIWindowManager * wm, const lString32 & caption, lvRect & rc) : OpdsMenu(wm, caption, rc, true)
    {
        shown = this;
    }
    virtual ~QuotesMenu()
    {
        if (shown == this)
            shown = NULL;
    }
    void choose(int command, int param) { closeMenu(command, param); }
};
QuotesMenu * QuotesMenu::shown = NULL;

void askTimer()
{
    PbQuotes::instance().askNow();
}

void answered(int button)
{
    // "no", or the list was left meanwhile: nothing to do. The list on the screen takes no command but
    // its own: it is closed with this one, as with a row chosen.
    if (button != 1 || QuotesMenu::shown == NULL)
        return;
    CRGUIWindowManager * wm = QuotesMenu::shown->getWindowManager();
    QuotesMenu::shown->choose(PB_QUOTES_CMD_ANSWERED, 1);
    wm->processPostedEvents();
    wm->resetTillUp();
}

/// a paragraph without the signs that part its lines
lString32 oneLineWhole(const lString32 & text)
{
    lString32 line = text;
    for (int i = 0; i < line.length(); i++)
        if (line[i] == '\n' || line[i] == '\r' || line[i] == '\t' || line[i] == 0xA0)
            line[i] = ' ';
    line.trim();
    return line;
}

/// the beginning of a citation, for a row of a list
lString32 oneLine(const lString32 & text)
{
    return oneLineWhole(text.substr(0, 300));
}

/// The history changed for a citation deleted: the record here and the one of the file.
struct Deletion : public PbHistoryEdit {
    const PbQuoteBook & book;
    const PbQuote * quote;
    Deletion(const PbQuoteBook & b, const PbQuote * q) : book(b), quote(q) { }
    virtual int apply(CRFileHist & history) { return pbQuotesDelete(history, book, quote); }
};

/// The same for a comment typed.
struct Comment : public PbHistoryEdit {
    const PbQuoteBook & book;
    const PbQuote & quote;
    const lString32 & text;
    Comment(const PbQuoteBook & b, const PbQuote & q, const lString32 & t) : book(b), quote(q), text(t) { }
    virtual int apply(CRFileHist & history)
    {
        CRBookmark * bmk = pbQuoteFind(pbQuoteRecord(history, book), quote);
        if (bmk == NULL)
            return 0;
        bmk->setCommentText(text);
        return 1;
    }
};

char commentText[PB_QUOTE_COMMENT_MAX + 8];

void commentTyped(char * s)
{
    executeCommand(PB_QUOTES_CMD_TYPED, s != NULL ? 1 : 0);
}

/// The open book is this one, in the window of the books.
bool isOpenBook(const PbQuoteBook & book)
{
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        return false;
#endif
    CRFileHistRecord * rec = main_win->getDocView()->getOpenFileHistRecord();
    return rec != NULL && rec->getFileSize() == book.size && rec->getFilePathName() == book.file;
}

} // namespace

PbQuotes & PbQuotes::instance()
{
    static PbQuotes quotes;
    return quotes;
}

int PbQuotes::count(CRFileHist & history)
{
    int n = 0;
    for (int i = 0; i < history.getRecords().length(); i++)
        n += history.getRecords()[i]->quoteCount();
    return n;
}

void PbQuotes::read()
{
    // the other books as the history file has them now, as for the list of the recent books
    main_win->savePlace();
    main_win->refreshHistory();
    pbQuotesCollect(*main_win->getDocView()->getHistory(), _books);
    for (size_t i = 0; i < _books.size(); i++) {
        PbQuoteBook & book = _books[i];
        book.open = book.file;
#ifdef CR3_PAGEDOC
        // a book made of a PDF or a DjVu is made again when it is not kept: the file tells
        if (pbPdfBookIsMade(book.file)) {
            book.here = pbPdfBookSource(book.file, book.open) && LVFileExists(pbQuoteFileOf(book.open));
            continue;
        }
#endif
        book.here = pbQuoteBookHere(book.file, book.size);
    }
}

void PbQuotes::open(CRGUIWindowManager * wm, bool fromBook)
{
    _fromBook = fromBook;
    _level = BOOKS;
    _book = _quote = 0;
    _screen[0] = _screen[1] = _screen[2] = 0;
    read();
    show(wm);
}

void PbQuotes::show(CRGUIWindowManager * wm)
{
    if (_level != BOOKS && _book >= (int)_books.size())
        _level = BOOKS;
    if (_level == TEXT && _quote >= (int)_books[_book].quotes.size())
        _level = QUOTES;
    lvRect rc = wm->getScreen()->getRect();
    QuotesMenu * menu = new QuotesMenu(wm, _level == BOOKS ? tr("Citations of all books") : _books[_book].title, rc);
    menu->setCloseCommand(PB_QUOTES_CMD_BACK);
    menu->setPageCommands(PB_QUOTES_CMD_PREV, PB_QUOTES_CMD_NEXT);
    if (_level == TEXT)
        menu->setPlainRows();
    menu->setupRows(true);
    // The rows of every screen of a level: what can be done. The rest is the list, screen by screen.
    int actions = 0, total = 0;
    std::vector<lString32> lines;
    const lString32 gone = tr("The book is not on the reader");
    if (_level == BOOKS) {
        total = (int)_books.size();
        if (total > 0) {
            menu->add(PB_QUOTES_CMD_EXPORT, tr("Save all to a file"), tr("One text file in the folder cr3_notes"));
            actions = 1;
        }
    } else if (_level == QUOTES) {
        // the last row of the last screen deletes them all: not under the finger that opens the first one
        total = (int)_books[_book].quotes.size() + 1;
    } else {
        const PbQuoteBook & book = _books[_book];
        const PbQuote & quote = book.quotes[_quote];
        char percent[16];
        snprintf(percent, sizeof(percent), "%d.%02d%%", quote.percent / 100, quote.percent % 100);
        const lString32 place = lString32(percent) + (quote.chapter.empty() ? lString32() : lString32(DOT) + quote.chapter);
        OpdsItem * where = new OpdsItem(menu, PB_QUOTES_CMD_SAME, lString32::empty_str, lString32::empty_str, OpdsItem::TEXT);
        where->first.font = where->second.font = menu->subFont;
        where->first.text = place;
        // (no way to a book that is gone)
        where->second.text = book.here ? book.authors : gone;
        menu->addItem(where);
        actions = 2;
        if (book.here) {
            OpdsItem * way = new OpdsItem(menu, PB_QUOTES_CMD_GO, tr("Go to citation"), lString32::empty_str);
            way->button = true;
            menu->addItem(way);
            actions++;
        }
        OpdsItem * note = new OpdsItem(menu, PB_QUOTES_CMD_COMMENT, quote.comment.empty() ? tr("Add a comment") : tr("Change the comment"),
                                       lString32::empty_str);
        note->button = true;
        menu->addItem(note);
        actions++;
        OpdsItem * away = new OpdsItem(menu, PB_QUOTES_CMD_DELETE, tr("Delete citation"), lString32::empty_str);
        away->button = true;
        menu->addItem(away);
        const int width = menu->rowTextWidth();
        const lString32 texts[2] = { quote.text, quote.comment.empty() ? quote.comment : tr("Comment") + U": " + quote.comment };
        for (int t = 0; t < 2; t++) {
            lString32 part;
            if (t > 0 && !texts[t].empty())
                lines.push_back(lString32());
            for (int i = 0; i <= texts[t].length(); i++) {
                if (i < texts[t].length() && texts[t][i] != '\n') {
                    part << texts[t][i];
                    continue;
                }
                part = oneLineWhole(part);
                if (!part.empty()) {
                    const std::vector<lString32> wrapped = wrapText(menu->bodyFont, part, width, width);
                    lines.insert(lines.end(), wrapped.begin(), wrapped.end());
                }
                part.clear();
            }
        }
        total = ((int)lines.size() + 1) / 2;
    }
    const OpdsCut cut = menu->cut(total, _screen[_level], actions);
    _screen[_level] = cut.screen;
    _perScreen = cut.perScreen;
    for (int i = cut.first; i < cut.last; i++) {
        const int command = PB_QUOTES_CMD_ROW + (i - cut.first);
        if (_level == BOOKS) {
            const PbQuoteBook & book = _books[i];
            lString32 under = book.authors;
            if (!book.here)
                under = book.authors.empty() ? gone : gone + lString32(DOT) + book.authors;
            OpdsItem * item = new OpdsItem(menu, command, book.title, under);
            item->aside = lString32::itoa((int)book.quotes.size());
            menu->addItem(item);
        } else if (_level == QUOTES && i == (int)_books[_book].quotes.size()) {
            menu->add(PB_QUOTES_CMD_DELETE_ALL, tr("Delete all citations of the book"));
        } else if (_level == QUOTES) {
            const PbQuote & quote = _books[_book].quotes[i];
            lString32 under = quote.comment;
            if (!quote.chapter.empty())
                under << (under.empty() ? lString32() : lString32(DOT)) << quote.chapter;
            OpdsItem * item = new OpdsItem(menu, command, oneLine(quote.text), under);
            item->aside = lString32::itoa(quote.percent / 100) + U"%";
            menu->addItem(item);
        } else {
            OpdsItem * item = new OpdsItem(menu, PB_QUOTES_CMD_SAME, lString32::empty_str, lString32::empty_str, OpdsItem::TEXT);
            item->first.font = item->second.font = menu->bodyFont;
            item->first.text = lines[i * 2];
            if (i * 2 + 1 < (int)lines.size())
                item->second.text = lines[i * 2 + 1];
            menu->addItem(item);
        }
    }
    if (_level == BOOKS && total == 0) {
        OpdsItem * item = new OpdsItem(menu, PB_QUOTES_CMD_SAME, lString32::empty_str, lString32::empty_str, OpdsItem::TEXT);
        item->first.font = menu->bodyFont;
        item->first.text = tr("There are no citations yet.");
        menu->addItem(item);
    }
    activate(wm, menu);
}

bool PbQuotes::onCommand(CRGUIWindowManager * wm, int command, int params)
{
    switch (command) {
    case PB_QUOTES_CMD_BACK:
        if (_level == BOOKS) {
            if (_fromBook)
                wm->postCommand(MCMD_CITES_LIST, 0);
            return true;
        }
        _level = _level == TEXT ? QUOTES : BOOKS;
        break;
    case PB_QUOTES_CMD_PREV:
        _screen[_level]--;
        break;
    case PB_QUOTES_CMD_NEXT:
        _screen[_level]++;
        break;
    case PB_QUOTES_CMD_EXPORT:
        show(wm);
        exportAll();
        return true;
    case PB_QUOTES_CMD_GO:
        go(wm);
        return true;
    case PB_QUOTES_CMD_DELETE:
        if (_level == TEXT) {
            const PbQuote quote = _books[_book].quotes[_quote];
            remove(&quote);
        }
        break;
    case PB_QUOTES_CMD_COMMENT:
        if (_level != TEXT)
            break;
        snprintf(commentText, sizeof(commentText), "%s",
                 pbMarkNameClean(UnicodeToUtf8(_books[_book].quotes[_quote].comment).c_str(), PB_QUOTE_COMMENT_MAX).c_str());
        pbOpenKeyboard(_("Comment"), commentText, PB_QUOTE_COMMENT_MAX, commentTyped);
        return true;
    case PB_QUOTES_CMD_TYPED:
        if (params && _level == TEXT && _book < (int)_books.size() && _quote < (int)_books[_book].quotes.size())
            comment(Utf8ToUnicode(lString8(pbMarkNameClean(commentText, PB_QUOTE_COMMENT_MAX).c_str())));
        break;
    case PB_QUOTES_CMD_DELETE_ALL:
        // asked after the list is drawn: a question of the firmware is closed when the screen is drawn
        show(wm);
        _asking = true;
        SetWeakTimer("CR3QuotesAsk", askTimer, 300);
        return true;
    case PB_QUOTES_CMD_ANSWERED: {
        const bool asked = _asking;
        _asking = false;
        if (asked && params && _level == QUOTES && _book < (int)_books.size())
            remove(NULL);
        break;
    }
    case PB_QUOTES_CMD_SAME:
        break;
    default: {
        const int row = command - PB_QUOTES_CMD_ROW + _screen[_level] * _perScreen;
        if (command < PB_QUOTES_CMD_ROW)
            break;
        if (_level == BOOKS && row < (int)_books.size()) {
            _book = row;
            _level = QUOTES;
            _screen[QUOTES] = 0;
        } else if (_level == QUOTES && row < (int)_books[_book].quotes.size()) {
            _quote = row;
            _level = TEXT;
            _screen[TEXT] = 0;
        }
        break;
    }
    }
    show(wm);
    return true;
}

void PbQuotes::askNow()
{
    if (!_asking || _level != QUOTES || _book >= (int)_books.size() || QuotesMenu::shown == NULL)
        return;
    lString32 text = tr("Delete all citations of the book \"$1\" ($2)?");
    text.replaceParam(1, _books[_book].title);
    text.replaceParam(2, lString32::itoa((int)_books[_book].quotes.size()));
    pbQuestion(ICON_QUESTION, "CoolReader", UnicodeToUtf8(text).c_str(), _("Yes"), _("No"), answered);
}

/// The text file of the citations of a book that is not open goes with the last of them, or is written anew.
void PbQuotes::textFileAnew(const PbQuoteBook & book)
{
    const lString32 name = main_win->getBookmarkDir() + pbQuoteTextName(book);
    CRFileHistRecord * left = pbQuoteRecord(*main_win->getDocView()->getHistory(), book);
    if (left == NULL || left->quoteCount() == 0) {
        LVDeleteFile(name);
    } else if (LVFileExists(name)) {
        const lString8 text = LVDocView::exportText(left);
        LVStreamRef memory = LVCreateMemoryStream(NULL, 0, false, LVOM_WRITE);
        if (memory->Write(text.c_str(), text.length(), NULL) != LVERR_OK || !LVWriteFileAtomic(name, memory))
            CRLog::error("citations: %s is not written, it is left as it was", UnicodeToUtf8(name).c_str());
    }
}

void PbQuotes::comment(const lString32 & text)
{
    const PbQuoteBook & book = _books[_book];
    PbQuote & quote = _books[_book].quotes[_quote];
    Comment edit(book, quote, text);
    bool done;
    // (a book left under the pages of a PDF is not the open one: its record is taken from the file when the history is saved)
    if (isOpenBook(book)) {
        done = edit.apply(*main_win->getDocView()->getHistory()) > 0;
        main_win->saveHistory(lString32::empty_str);
    } else {
        done = main_win->historyEdit(edit);
        if (done)
            textFileAnew(book);
    }
    if (done)
        quote.comment = text;
    else
        pbMessageLater(ICON_WARNING, "CoolReader", _("The file cannot be written."), 4000);
}

void PbQuotes::remove(const PbQuote * quote)
{
    const PbQuoteBook book = _books[_book];
    LVDocView * view = main_win->getDocView();
    CRFileHistRecord * rec = view->getOpenFileHistRecord();
    if (rec != NULL && rec->getFileSize() == book.size && rec->getFilePathName() == book.file) {
        // the view draws the citations of the book it has open: it takes them off itself
        for (int i = rec->getBookmarks().length() - 1; i >= 0; i--) {
            CRBookmark * bmk = rec->getBookmarks()[i];
            if (bmk->isQuote() && (quote == NULL || bmk == pbQuoteFind(rec, *quote))) {
                view->removeBookmark(bmk);
                if (quote != NULL)
                    break;
            }
        }
        if (isOpenBook(book)) {
            main_win->saveHistory(lString32::empty_str);
        } else {
            // the book is left under the pages of a PDF: the file takes its record from the file
            Deletion deletion(book, quote);
            if (!main_win->historyEdit(deletion))
                pbMessageLater(ICON_WARNING, "CoolReader", _("The file cannot be written."), 4000);
        }
        main_win->quotesDeleted();
    } else {
        Deletion deletion(book, quote);
        if (!main_win->historyEdit(deletion)) {
            // (the list is read from the file again: the citation is still there)
            CRLog::error("citations: the history file is not written, nothing is deleted");
            pbMessageLater(ICON_WARNING, "CoolReader", _("The file cannot be written."), 4000);
            read();
            _level = BOOKS;
            return;
        }
        textFileAnew(book);
    }
    read();
    // the same book, wherever it stands now; without citations it is no more in the list
    for (_book = 0; _book < (int)_books.size() && !_books[_book].same(book); _book++) { }
    _level = _book < (int)_books.size() ? QUOTES : BOOKS;
}

void PbQuotes::exportAll()
{
    int quotes = 0;
    for (size_t i = 0; i < _books.size(); i++)
        quotes += (int)_books[i].quotes.size();
    const lString8 text = pbQuotesText(_books);
    const lString32 dir = main_win->getBookmarkDir();
    LVCreateDirectory(dir);
    const lString32 name = dir + U"quotes.txt";
    LVStreamRef memory = LVCreateMemoryStream(NULL, 0, false, LVOM_WRITE);
    const bool written = memory->Write(text.c_str(), text.length(), NULL) == LVERR_OK && LVWriteFileAtomic(name, memory);
    CRLog::info("citations: %d of %d books, %d bytes: %s %s", quotes, (int)_books.size(), text.length(),
                written ? "written to" : "NOT written to", UnicodeToUtf8(name).c_str());
    lString32 told = written ? tr("Citations saved: $1. The file quotes.txt is in the folder cr3_notes.")
                             : tr("The file cannot be written.");
    told.replaceParam(1, lString32::itoa(quotes));
    pbMessageLater(written ? ICON_INFORMATION : ICON_WARNING, "CoolReader", UnicodeToUtf8(told).c_str(), 5000);
}

void PbQuotes::go(CRGUIWindowManager * wm)
{
    if (_level != TEXT || _book >= (int)_books.size() || _quote >= (int)_books[_book].quotes.size())
        return;
    const PbQuoteBook book = _books[_book];
    const PbQuote quote = book.quotes[_quote];
    LVDocView * view = main_win->getDocView();
    bool made = false;
    if (!isOpenBook(book)) {
#ifdef CR3_PAGEDOC
        made = pbPdfBookIsMade(book.file);
        if (made && PbPageWindow::instance != NULL && pbCurrentBookFile() == book.open) {
            // its pages are on the screen: the same file as a book
            PbPageWindow::instance->onCommand(PB_PAGEVIEW_CMD_AS_BOOK, 0);
        } else
#endif
        {
#ifdef CR3_PAGEDOC
            // (a citation belongs to the text: the file is opened as a book from now on)
            if (made)
                PbPageWindow::setMode(book.open, PB_PAGE_MODE_BOOK);
#endif
            if (!pbOpenBookOfManager(book.open))
                return;
        }
#ifdef CR3_PAGEDOC
        // (a book that is being made anew is opened when it is there)
        if (PbPageWindow::instance != NULL || pbBookWaitShown())
            return;
#endif
#ifdef POCKETBOOK_PRO
        // the place asked for is this one, not the one another device has sent
        PbKosync::instance().stayHere();
#endif
    }
    CRFileHistRecord * rec = view->getOpenFileHistRecord();
    // a file of the same size and name in place of the book has no such citation
    CRBookmark * bmk = pbQuoteFind(rec, quote);
    ldomXPointer place;
    if (bmk != NULL)
        place = view->getDocument()->createXPointer(bmk->getStartPos());
    CRLog::info("citations: %s at %d.%02d%%: the citation is %s, its place %s", UnicodeToUtf8(book.file).c_str(),
                quote.percent / 100, quote.percent % 100, bmk != NULL ? "in the record" : "not in the record",
                place.isNull() ? "is taken by the percent" : "is found");
    if (bmk == NULL && !made) {
        pbMessageLater(ICON_WARNING, "CoolReader", _("This is another book under the same name."), 4000);
        return;
    }
    // "Back by a link" returns to the place that was read
    PbJumpWatch jump(view, true);
    view->savePosToNavigationHistory();
    if (!place.isNull())
        view->goToBookmark(place);
    else
        view->doCommand(DCMD_GO_POS, (int)((lInt64)quote.percent * view->GetFullHeight() / 10000));
    jump.done();
    wm->update(true);
}
