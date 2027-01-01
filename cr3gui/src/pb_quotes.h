/*
 * The citations of all books: the books that have some, the citations of one, the text of one with the
 * way to its place. Opened from the list of the citations of the open book, over the pages of a PDF or a
 * DjVu from the main menu, and by an action. See pb_quotelist.h for what is behind it.
 */
#ifndef PB_QUOTES_H_INCLUDED
#define PB_QUOTES_H_INCLUDED

#include <crgui.h>
#include <vector>
#include "pb_quotelist.h"

// Command ids posted by the screens: after the list of the search (69000..69501).
enum PbQuotesCommands {
    PB_QUOTES_CMD_FIRST = 69600,
    PB_QUOTES_CMD_BACK = PB_QUOTES_CMD_FIRST,   // one screen up; from the first one to where it was opened
    PB_QUOTES_CMD_PREV,
    PB_QUOTES_CMD_NEXT,
    PB_QUOTES_CMD_SAME,         // the same screen again
    PB_QUOTES_CMD_EXPORT,       // all of them into one text file
    PB_QUOTES_CMD_GO,
    PB_QUOTES_CMD_DELETE,
    PB_QUOTES_CMD_DELETE_ALL,   // of the book: asks
    PB_QUOTES_CMD_ANSWERED,     // the parameter is 1 for "yes"
    PB_QUOTES_CMD_COMMENT,      // the comment of the citation is typed
    PB_QUOTES_CMD_TYPED,        // the keyboard was confirmed (1) or left (0)
    PB_QUOTES_CMD_ROW = 69700,  // + the number of the row
    PB_QUOTES_CMD_LAST = 69799
};

class PbQuotes
{
public:
    static PbQuotes & instance();
    static bool isCommand(int command) { return command >= PB_QUOTES_CMD_FIRST && command <= PB_QUOTES_CMD_LAST; }
    /// fromBook: "Back" returns to the citations of the open book.
    void open(CRGUIWindowManager * wm, bool fromBook);
    bool onCommand(CRGUIWindowManager * wm, int command, int params);
    /// The number of the citations of all books, for the row that opens them.
    static int count(CRFileHist & history);
    void askNow();
private:
    enum Level { BOOKS, QUOTES, TEXT };
    std::vector<PbQuoteBook> _books;
    Level _level;
    int _book, _quote;      // of _books, of its quotes
    int _screen[3];         // by the level
    int _perScreen;
    bool _fromBook;
    bool _asking;
    PbQuotes() : _level(BOOKS), _book(0), _quote(0), _perScreen(1), _fromBook(false), _asking(false)
    {
        _screen[0] = _screen[1] = _screen[2] = 0;
    }
    void read();
    void show(CRGUIWindowManager * wm);
    void go(CRGUIWindowManager * wm);
    void remove(const PbQuote * quote);
    void comment(const lString32 & text);
    static void textFileAnew(const PbQuoteBook & book);
    void exportAll();
};

#endif // PB_QUOTES_H_INCLUDED
