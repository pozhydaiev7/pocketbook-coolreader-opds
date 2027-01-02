/*
 * A PDF with text, or a DjVu with a text layer, read as a book: the glue between the translators
 * (pb_pdftext.h, pb_djvutext.h), the picture mode (pb_pageview.h) and the book window. The names
 * here say "PDF" since the PDF came first; all of it serves both kinds of files.
 *
 * The book made of a file is kept in system/state/cr3/pages as "<name of the file>-<hash>.fb2";
 * the hash covers the path, the size and the date of the file and the version of the translator,
 * so a changed file or a new translator makes the book anew. A file beside it, ".src", names the
 * PDF and its number of pages. A few books are kept; the oldest go.
 *
 * Whether a file is read as a book: what the reader chose for the file (remembered in the state
 * file of the picture mode), else the setting "A new file with text" of "PDF view settings" or "DjVu
 * view settings" when the file is a text: a PDF that is not scans (pbPdfKind), a DjVu with a text
 * layer on half of its pages and more (pbDjvuKind).
 */
#ifndef PB_PDFBOOK_H_INCLUDED
#define PB_PDFBOOK_H_INCLUDED

#include <crengine.h>
#include <string>

class CRGUIWindowManager;

/// True, and the book to load, when the file (a PDF, or an archive with one) is to be read as a book and the book is kept,
/// or made within PB_BOOK_SOON_MS. False: the file goes to the picture mode; or, with `waits`, the book is being made by a
/// process of its own, and the caller shows the window that waits for it (pbBookWaitShow, pb_bookmaker.h).
bool pbPdfBookFor(const lString32 & path, lString32 & book, bool & waits);
enum { PB_BOOK_SOON_MS = 3000 };
/// The book of the file is kept.
bool pbPdfBookKept(const lString32 & path);
/// The process that makes the book of the file is started.
bool pbPdfBookBegin(const lString32 & path);
/// It has made the book: its file with the name of the source is written, the oldest books go.
/// False: it is not kept (no room for its ".src"), and is gone.
bool pbPdfBookMade(const lString32 & path, const lString8 & book, int pages);

/// From the picture mode to the book, at the page (from 0) that was shown: the choice is
/// remembered for the file, the kept book is loaded and turned to the page.
/// The window of the picture mode is closed by the caller before. False when no book could be
/// made: the caller opens the picture mode again.
bool pbPdfBookFromPages(CRGUIWindowManager * wm, const lString32 & path, int page);

/// From the book to the pages as they are, at the page the place of the book comes from. False
/// when the book in the book window is not one made of a PDF.
bool pbPdfBookToPages(CRGUIWindowManager * wm);

/// True when the book in the book window is one made of a PDF or a DjVu (the main menu of the
/// book then begins with "View as the original").
bool pbPdfBookIsOpen();

// For the position sync of KOReader (pb_kosync.h), which knows a PDF or a DjVu by the file and by
// its page whatever view it is read in: KOReader reads them as pages.
/// The file the open book is made of, the page of that file (from 0) at the top of the screen and
/// the number of its pages; false when the book window holds no book made of a file.
bool pbPdfBookPlace(lString32 & source, int & page, int & pages);
/// The open book made of a file goes to the page of that file (from 0); false when it cannot.
bool pbPdfBookGoPage(int page);
/// A PDF or DjVu file of the reader was moved, renamed or copied: the book made of it goes along
/// with a move. True, with the paths of the book before and now, when the history of the book is to
/// follow them.
bool pbPdfBookPlaced(const std::string & from, const std::string & to, bool copy, std::string & oldBook,
                     std::string & newBook);
/// True for a book made of a file (kept with the made books), whichever is open.
bool pbPdfBookIsMade(const lString32 & file);
/// The file of the reader a made book comes from; also for a book that is kept no more.
bool pbPdfBookSource(const lString32 & book, lString32 & source);

// The recent books. A PDF or a DjVu may have two records in the history: that of its pages, under its own name, and that of
// the book made of it. The lists show the one read last.
/// The file of the reader the record is of: for a made book the file it was made of.
lString32 pbRecentFile(CRFileHistRecord * rec);
/// The records the lists show, by their numbers in the history, the newest first; the record of what is read now is left
/// out on demand.
void pbRecentRecords(CRFileHist * history, LVArray<int> & list, bool withOpen);
/// The file is taken out of the lists, both its records when it is a PDF; its place, bookmarks and citations stay, and it
/// is back when it is read again. False: the history file could not be written.
bool pbRecentTakeOut(const lString32 & file);
/// What was read before what is read now; -1: nothing.
int pbPreviousRecord(CRFileHist * history);

#endif // PB_PDFBOOK_H_INCLUDED
