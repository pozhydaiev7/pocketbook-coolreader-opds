/*
 * The citations of all the books of the history: collected, looked for, deleted, written as a text.
 *
 * They were seen in the book they belong to and nowhere else (issue 3 of the repository). They stay where
 * they were, in the records of the reading history, which keeps every book that has some
 * (CRFileHist::limit). A book may be gone from the reader; its citations are not.
 *
 * Copies are given out, not pointers into the history: opening a book deletes and rewrites its records.
 *
 * Depends on the engine alone: the PC tests build it without the reader.
 */
#ifndef PB_QUOTELIST_H_INCLUDED
#define PB_QUOTELIST_H_INCLUDED

#include <crengine.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <vector>

struct PbQuote {
    lString32 text, comment, chapter;
    int percent;            ///< 0..10000
    PbQuote() : percent(0) { }
};

struct PbQuoteBook {
    lString32 title, authors;
    lString32 file;         ///< as the history has it: "archive.zip@/book.fb2" for a book of an archive
    lvpos_t size;
    time_t read;            ///< 0 when its place was forgotten
    bool here;              ///< the file is on the reader, and it is this book
    lString32 open;         ///< what is opened to read it: the file, or the PDF the book was made of
    std::vector<PbQuote> quotes;
    PbQuoteBook() : size(0), read(0), here(false) { }
    bool same(const PbQuoteBook & b) const { return file == b.file && size == b.size; }
};

/// The file of a book: the archive for "archive.zip@/book.fb2".
inline lString32 pbQuoteFileOf(const lString32 & path)
{
    const int at = path.pos(cs32("@/"));
    return at > 0 ? path.substr(0, at) : path;
}

/// True when the file of a record is there and may be the book of the record: a file of another size put
/// in its place is another book. A book in an archive is kept with its own size, not that of the archive.
inline bool pbQuoteBookHere(const lString32 & path, lvpos_t size)
{
    const lString8 file = UnicodeToUtf8(pbQuoteFileOf(path));
    struct stat st;
    if (stat(file.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
        return false;
    if ((lvpos_t)st.st_size == size || path.pos(cs32("@/")) > 0)
        return true;
    char sign[4] = { 0, 0, 0, 0 };
    FILE * f = fopen(file.c_str(), "rb");
    const bool zip = f != NULL && fread(sign, 1, 4, f) == 4 && memcmp(sign, "PK\x03\x04", 4) == 0;
    if (f != NULL)
        fclose(f);
    return zip;
}

inline bool pbQuoteReadLater(const PbQuoteBook & a, const PbQuoteBook & b)
{
    return a.read > b.read;
}

/// The books with citations, the one read last first, and their citations in the order of the book.
inline void pbQuotesCollect(CRFileHist & history, std::vector<PbQuoteBook> & books)
{
    struct Order {
        static bool before(const PbQuote & a, const PbQuote & b) { return a.percent < b.percent; }
    };
    books.clear();
    LVPtrVector<CRFileHistRecord> & records = history.getRecords();
    for (int i = 0; i < records.length(); i++) {
        CRFileHistRecord * rec = records[i];
        if (rec->quoteCount() == 0)
            continue;
        books.push_back(PbQuoteBook());
        PbQuoteBook & book = books.back();
        book.title = rec->getTitle();
        book.authors = rec->getAuthor();
        book.file = rec->getFilePathName();
        book.size = rec->getFileSize();
        book.read = rec->getLastTime();
        if (book.title.empty())
            book.title = rec->getFileName();
        for (int j = 0; j < rec->getBookmarks().length(); j++) {
            CRBookmark * bmk = rec->getBookmarks()[j];
            if (!bmk->isQuote())
                continue;
            PbQuote quote;
            quote.text = bmk->getPosText();
            quote.comment = bmk->getCommentText();
            quote.chapter = bmk->getTitleText();
            quote.percent = bmk->getPercent();
            book.quotes.push_back(quote);
        }
        std::stable_sort(book.quotes.begin(), book.quotes.end(), Order::before);
    }
    std::stable_sort(books.begin(), books.end(), pbQuoteReadLater);
}

inline CRFileHistRecord * pbQuoteRecord(CRFileHist & history, const PbQuoteBook & book)
{
    LVPtrVector<CRFileHistRecord> & records = history.getRecords();
    for (int i = 0; i < records.length(); i++)
        if (records[i]->getFileSize() == book.size && records[i]->getFilePathName() == book.file)
            return records[i];
    return NULL;
}

/// The citation in the record of its book; the pointers of a book are rewritten when the engine reads it
/// in another way, the text and the percent stay.
inline CRBookmark * pbQuoteFind(CRFileHistRecord * rec, const PbQuote & quote)
{
    for (int i = 0; rec != NULL && i < rec->getBookmarks().length(); i++) {
        CRBookmark * bmk = rec->getBookmarks()[i];
        if (bmk->isQuote() && bmk->getPercent() == quote.percent && bmk->getPosText() == quote.text
                && bmk->getCommentText() == quote.comment)
            return bmk;
    }
    return NULL;
}

/// Deletes a citation, or all of the book (quote NULL). A record kept for its citations alone goes with
/// the last of them. The number of those deleted.
inline int pbQuotesDelete(CRFileHist & history, const PbQuoteBook & book, const PbQuote * quote)
{
    CRFileHistRecord * rec = pbQuoteRecord(history, book);
    if (rec == NULL)
        return 0;
    const bool hidden = rec->isHidden();
    int deleted = 0;
    if (quote != NULL) {
        CRBookmark * bmk = pbQuoteFind(rec, *quote);
        if (bmk == NULL)
            return 0;
        delete rec->getBookmarks().remove(bmk);
        deleted = 1;
    } else {
        for (int i = rec->getBookmarks().length() - 1; i >= 0; i--)
            if (rec->getBookmarks()[i]->isQuote()) {
                rec->getBookmarks().erase(i, 1);
                deleted++;
            }
    }
    if (hidden && rec->quoteCount() == 0)
        delete history.getRecords().remove(rec);
    return deleted;
}

/// The name of the text file of the citations of a book, the one LVDocView::exportBookmarks writes.
inline lString32 pbQuoteTextName(const PbQuoteBook & book)
{
    return LVDocView::exportName(book.file);
}

inline void pbQuoteLines(lString8 & out, const lString32 & text, const char * before)
{
    lString32 line;
    for (int i = 0; i <= text.length(); i++) {
        if (i < text.length() && text[i] != '\n') {
            if (text[i] != '\r')
                line << text[i];
            continue;
        }
        line.trim();
        if (!line.empty())
            out << before << UnicodeToUtf8(line) << "\r\n";
        line.clear();
    }
}

/// All of them as one text: a plain file, and Markdown for a program that knows it.
inline lString8 pbQuotesText(const std::vector<PbQuoteBook> & books)
{
    lString8 out("\xEF\xBB\xBF");
    for (size_t i = 0; i < books.size(); i++) {
        const PbQuoteBook & book = books[i];
        if (i > 0)
            out << "\r\n";
        out << "# " << UnicodeToUtf8(book.title) << "\r\n";
        if (!book.authors.empty())
            out << UnicodeToUtf8(book.authors) << "\r\n";
        for (size_t j = 0; j < book.quotes.size(); j++) {
            const PbQuote & quote = book.quotes[j];
            char percent[16];
            snprintf(percent, sizeof(percent), "%d.%02d%%", quote.percent / 100, quote.percent % 100);
            out << "\r\n## " << percent;
            if (!quote.chapter.empty())
                out << " " << UnicodeToUtf8(quote.chapter);
            out << "\r\n\r\n";
            pbQuoteLines(out, quote.text, "> ");
            if (!quote.comment.empty()) {
                out << "\r\n";
                pbQuoteLines(out, quote.comment, "");
            }
        }
    }
    return out;
}

#endif // PB_QUOTELIST_H_INCLUDED
