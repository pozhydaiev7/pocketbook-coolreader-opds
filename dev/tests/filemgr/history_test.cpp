// The places of the books after the file manager has moved, renamed or copied them: the history alone,
// two copies of the program writing one file, and real books opened by the engine at their new path.
//   history_test <fonts folder> <hyph folder> <work folder> <book>...
#include <crengine.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>
#include "../../../cr3gui/src/pb_quotelist.h"
#include "../../../cr3gui/src/pb_pagecommon.h"

static int bad = 0;
#define CK(what, cond) do { const bool ok_ = (cond); if (!ok_) bad++; printf("%s %s\n", ok_ ? "ok  " : "FAIL", what); } while (0)

static lString32 u(const std::string & s) { return Utf8ToUnicode(lString8(s.c_str())); }

static CRFileHistRecord * rec(const std::string & path, int size, int percent, bool quoted = true)
{
    CRFileHistRecord * r = new CRFileHistRecord();
    const size_t slash = path.rfind('/');
    r->setFilePath(u(path.substr(0, slash + 1)));
    r->setFileName(u(path.substr(slash + 1)));
    r->setFileSize(size);
    r->getLastPos()->setPercent(percent);
    r->getLastPos()->setStartPos(u("/p[" + std::string(1, (char)('0' + percent % 10)) + "]"));
    CRBookmark * b = new CRBookmark();
    b->setType(quoted ? bmkt_comment : bmkt_pos);
    b->setPosText(lString32("quote"));
    r->getLastPos()->setTimestamp(1000);
    r->getBookmarks().add(b);
    return r;
}
static CRFileHistRecord * find(CRFileHist & h, const std::string & path)
{
    for (int i = 0; i < h.getRecords().length(); i++)
        if (h.getRecords()[i]->getFilePathName() == u(path))
            return h.getRecords()[i];
    return NULL;
}
static int percentOf(CRFileHist & h, const std::string & path)
{
    CRFileHistRecord * r = find(h, path);
    return r != NULL ? r->getLastPos()->getPercent() : -1;
}
static void store(CRFileHist & h, const std::string & file)
{
    LVStreamRef out = LVOpenFileStream(file.c_str(), LVOM_WRITE);
    h.saveToStream(out.get());
}
static void load(CRFileHist & h, const std::string & file)
{
    LVStreamRef in = LVOpenFileStream(file.c_str(), LVOM_READ);
    h.loadFromStream(in);
}
/// what V3DocViewWin::saveHistory does with the file
static void merge(CRFileHist & h, CRFileHistRecord * mine, const std::string & file)
{
    CRFileHist now;
    load(now, file);
    {
        LVStreamRef out = LVOpenFileStream((file + ".new").c_str(), LVOM_WRITE);
        h.saveMergedToStream(out.get(), now, mine, 32);
    }
    rename((file + ".new").c_str(), file.c_str());
}

static void records(const std::string & dir)
{
    const std::string file = dir + "/hist.xml";
    {
        CRFileHist h;
        h.getRecords().add(rec("/a/x.fb2", 100, 1000));
        h.getRecords().add(rec("/a/y.fb2", 200, 2000));
        h.getRecords().add(rec("/a/z.zip@/in.fb2", 300, 3000));
        CK("a move: one record", h.placed(u("/a/x.fb2"), u("/b/x.fb2"), false) == 1);
        CK("it has the new path only", percentOf(h, "/b/x.fb2") == 1000 && find(h, "/a/x.fb2") == NULL);
        CK("a new name", h.placed(u("/a/y.fb2"), u("/a/yy.fb2"), false) == 1 && percentOf(h, "/a/yy.fb2") == 2000);
        CK("a book of an archive goes with the archive", h.placed(u("/a/z.zip"), u("/b/zz.zip"), false) == 1
           && percentOf(h, "/b/zz.zip@/in.fb2") == 3000);
        CK("a file never read changes nothing", h.placed(u("/a/none.fb2"), u("/b/none.fb2"), false) == 0);
        CK("a name that only begins the same is another file", h.placed(u("/b/x.fb"), u("/c/x.fb"), false) == 0);
        CK("the quote is there", find(h, "/b/x.fb2")->getBookmarks().length() == 1);
    }
    {
        CRFileHist h;
        h.getRecords().add(rec("/a/x.fb2", 100, 1000));
        CK("a copy: a record more", h.placed(u("/a/x.fb2"), u("/b/x.fb2"), true) == 1 && h.getRecords().length() == 2);
        CK("each file finds its own", h.getRecord(u("/b/x.fb2"), 100) == find(h, "/b/x.fb2")
           && h.getRecord(u("/a/x.fb2"), 100) == find(h, "/a/x.fb2"));
        find(h, "/b/x.fb2")->getLastPos()->setPercent(5000);
        CK("their places are apart", percentOf(h, "/a/x.fb2") == 1000);
        delete find(h, "/b/x.fb2")->getBookmarks().remove(0);
        CK("their bookmarks too", find(h, "/a/x.fb2")->getBookmarks().length() == 1);
        store(h, file);
        // this copy of the program reads the copy of the book
        CRFileHist mine;
        load(mine, file);
        CRFileHistRecord * open = mine.getRecord(u("/b/x.fb2"), 100);
        open->getLastPos()->setPercent(6000);
        merge(mine, open, file);
        CRFileHist after;
        load(after, file);
        CK("merged: both are kept", after.getRecords().length() == 2 && percentOf(after, "/b/x.fb2") == 6000
           && percentOf(after, "/a/x.fb2") == 1000);
        CRFileHist other;
        load(other, file);
        mine.takeOthersFrom(other, open);
        CK("the list in memory has both", mine.getRecords().length() == 2 && percentOf(mine, "/a/x.fb2") == 1000);
        // one of them taken out of the recent books
        for (int i = 0; i < mine.getRecords().length(); i++)
            if (mine.getRecords()[i]->getFilePathName() == u("/a/x.fb2")) {
                mine.drop(i);
                break;
            }
        merge(mine, open, file);
        CRFileHist last;
        load(last, file);
        CK("dropped one, the other stays", last.getRecords().length() == 1 && percentOf(last, "/b/x.fb2") == 6000);
    }
    {
        // a book moved by a computer: the one record goes on, as before this change
        CRFileHist h;
        h.getRecords().add(rec("/a/x.fb2", 100, 1000));
        store(h, file);
        CRFileHist mine;
        load(mine, file);
        CRFileHistRecord * open = mine.getRecord(u("/b/x.fb2"), 100);
        CK("found under another folder", open != NULL);
        open->setFilePath(lString32("/b/"));
        open->getLastPos()->setPercent(7000);
        merge(mine, open, file);
        CRFileHist after;
        load(after, file);
        CK("still one record", after.getRecords().length() == 1 && percentOf(after, "/b/x.fb2") == 7000);
    }
    {
        CRFileHist h;
        h.getRecords().add(rec("/a/x.fb2", 100, 1000));
        h.getRecords().add(rec("/b/x.fb2", 150, 9000, false));
        h.placed(u("/a/x.fb2"), u("/b/x.fb2"), false);
        CK("a replaced file leaves no record", h.getRecords().length() == 1 && percentOf(h, "/b/x.fb2") == 1000);
        h.placed(u("/b/x.fb2"), u("/a/x.fb2"), false);
        CK("moved back", percentOf(h, "/a/x.fb2") == 1000);
    }
    {
        // renamed, then a file of the old name is not taken back from the history file
        CRFileHist h;
        h.getRecords().add(rec("/a/x.fb2", 100, 1000));
        store(h, file);
        CRFileHist mine;
        load(mine, file);
        mine.placed(u("/a/x.fb2"), u("/a/new.fb2"), false);
        merge(mine, find(mine, "/a/new.fb2"), file);
        CRFileHist after;
        load(after, file);
        CK("the old name does not come back", after.getRecords().length() == 1 && percentOf(after, "/a/new.fb2") == 1000);
    }
}

static void fullHistory(const std::string & dir)
{
    CRFileHist h;
    for (int i = 0; i < 33; i++)
        h.getRecords().add(rec("/a/b" + std::to_string(i) + ".fb2", 100 + i, 100 * i, false));
    h.placed(u("/a/b20.fb2"), u("/sd/b20.fb2"), true);
    h.placed(u("/a/b5.fb2"), u("/sd/b5.fb2"), true);
    h.limit(32);
    CK("a full history: the copies have their places", percentOf(h, "/sd/b20.fb2") == 2000 && percentOf(h, "/sd/b5.fb2") == 500
       && percentOf(h, "/a/b20.fb2") == 2000);
    CK("the oldest records gave way", h.getRecords().length() == 33 && find(h, "/a/b32.fb2") == NULL && find(h, "/a/b30.fb2") != NULL);
    (void)dir;
}

/// the citations of all books: kept beyond the limit of the history, out of its lists, deleted for good
static void quotes(const std::string & dir, const std::string & archive)
{
    const std::string file = dir + "/quotes.xml";
    CRFileHist h;
    for (int i = 0; i < 45; i++)
        h.getRecords().add(rec("/a/q" + std::to_string(i) + ".fb2", 100 + i, 100 * i, i % 5 == 4));
    store(h, file);
    CRFileHist mine;
    load(mine, file);
    mine.limit(32);
    CK("the books with citations stay beyond the limit", mine.getRecords().length() == 33 + 3 && find(mine, "/a/q44.fb2") != NULL
       && find(mine, "/a/q43.fb2") == NULL);
    CK("they are no recent books", mine.isRecent(32) && !mine.isRecent(33) && mine.previousBook() == 1);
    CRFileHistRecord * open = find(mine, "/a/q0.fb2");
    merge(mine, open, file);
    CRFileHist after;
    load(after, file);
    CK("merged into the file: the same", after.getRecords().length() == 36 && find(after, "/a/q44.fb2")->quoteCount() == 1);

    // taken out of the lists of the recent books: all of it stays, in the file too, with the records after it; read again, it is back
    {
        const int percent = percentOf(after, "/a/q3.fb2");
        find(after, "/a/q3.fb2")->setUnlisted(true);
        store(after, file);
        CRFileHist unlisted;
        load(unlisted, file);
        CRFileHistRecord * three = find(unlisted, "/a/q3.fb2");
        CK("out of the lists: no recent book, its place stays", three != NULL && three->isUnlisted() && !unlisted.isRecent(3) && unlisted.isRecent(4)
           && percentOf(unlisted, "/a/q3.fb2") == percent);
        CK("no record after it is lost", unlisted.getRecords().length() == after.getRecords().length());
        unlisted.savePosition(u("/a/q3.fb2"), three->getFileSize(), three->getTitle(), three->getAuthor(), three->getSeries(), ldomXPointer());
        CK("read again: back, the first one", find(unlisted, "/a/q3.fb2") == unlisted.getRecords()[0] && unlisted.isRecent(0));
        find(after, "/a/q3.fb2")->setUnlisted(false);
        store(after, file);
    }

    // taken out of the recent books: the citations stay, the place goes
    find(after, "/a/q4.fb2")->forgetPlace();
    CRBookmark * mark = new CRBookmark();
    mark->setType(bmkt_pos);
    find(after, "/a/q9.fb2")->getBookmarks().add(mark);
    find(after, "/a/q9.fb2")->forgetPlace();
    store(after, file);
    CRFileHist read;
    load(read, file);
    CRFileHistRecord * four = find(read, "/a/q4.fb2");
    CK("a forgotten book: hidden, with its citation", four != NULL && four->isHidden() && four->quoteCount() == 1 && !read.isRecent(4));
    CK("its bookmarks are gone", find(read, "/a/q9.fb2")->getBookmarks().length() == 1);
    CK("a book read is not hidden", !find(read, "/a/q14.fb2")->isHidden() && !find(read, "/a/q1.fb2")->isHidden());
    std::vector<PbQuoteBook> books;
    pbQuotesCollect(read, books);
    CK("all books with citations", books.size() == 9 && books[0].file == u("/a/q14.fb2") && books[8].read == 0);
    CK("the file is not there", !pbQuoteBookHere(books[0].file, books[0].size));

    // a citation deleted here and in the file does not come back
    const PbQuoteBook target = books[0];
    PbQuote wrong;
    wrong.text = lString32("none");
    CK("a wrong citation deletes nothing", pbQuotesDelete(read, target, &wrong) == 0);
    CRFileHist memory, disk;
    load(memory, file);
    load(disk, file);
    CK("deleted", pbQuotesDelete(memory, target, &target.quotes[0]) == 1 && pbQuotesDelete(disk, target, &target.quotes[0]) == 1);
    store(disk, file);
    merge(memory, find(memory, "/a/q0.fb2"), file);
    CRFileHist last;
    load(last, file);
    CK("it does not come back", find(last, "/a/q14.fb2") != NULL && find(last, "/a/q14.fb2")->quoteCount() == 0);
    PbQuoteBook hidden;
    hidden.file = u("/a/q4.fb2");
    hidden.size = 104;
    CK("the record of a forgotten book goes with its last citation", pbQuotesDelete(last, hidden, NULL) == 1 && find(last, "/a/q4.fb2") == NULL);

    // the file of a book is replaced: by another book, by the same one
    {
        CRFileHist r;
        r.getRecords().add(rec("/a/new.fb2", 500, 100, false));
        r.getRecords().add(rec("/b/old.fb2", 600, 200));
        r.placed(u("/a/new.fb2"), u("/b/old.fb2"), false);
        CK("another book in its place: the citations stay", r.getRecords().length() == 2 && r.getRecord(u("/b/old.fb2"), 600)->quoteCount() == 1
           && r.getRecord(u("/b/old.fb2"), 600)->isHidden() && r.getRecord(u("/b/old.fb2"), 500)->quoteCount() == 0);
        // the book in its place moves on, is copied: it keeps its place, the old one stays where it was
        CK("moved on: one record", r.placed(u("/b/old.fb2"), u("/c/old.fb2"), false) == 1);
        CK("the place of the book goes along", r.getRecords().length() == 2 && percentOf(r, "/c/old.fb2") == 100 && !find(r, "/c/old.fb2")->isHidden()
           && find(r, "/b/old.fb2")->isHidden() && find(r, "/b/old.fb2")->quoteCount() == 1);
        r.placed(u("/c/old.fb2"), u("/b/old.fb2"), false);
        CK("copied", r.placed(u("/b/old.fb2"), u("/d/old.fb2"), true) == 1 && r.getRecords().length() == 3 && percentOf(r, "/d/old.fb2") == 100);
    }
    for (int copy = 0; copy < 2; copy++) {
        // a file replaced by a computer: both books are seen, neither is lost when the file moves
        CRFileHist r;
        r.getRecords().add(rec("/b/x.fb2", 500, 700, false));
        r.getRecords().add(rec("/b/x.fb2", 600, 200));
        r.placed(u("/b/x.fb2"), u("/c/x.fb2"), copy == 1);
        CRFileHistRecord * now = r.getRecord(u("/c/x.fb2"), 500), * before = r.getRecord(u("/c/x.fb2"), 600);
        CK(copy ? "two books on one path, copied" : "two books on one path, moved", now != NULL && before != NULL && r.getRecords().length() == (copy ? 4 : 2)
           && now->getFilePathName() == u("/c/x.fb2") && now->getLastPos()->getPercent() == 700 && before->quoteCount() == 1 && before->getLastPos()->getPercent() == 200);
    }
    {
        CRFileHist r;
        r.getRecords().add(rec("/a/x.fb2", 500, 100, false));
        r.getRecords().add(rec("/b/x.fb2", 500, 200));
        r.placed(u("/a/x.fb2"), u("/b/x.fb2"), false);
        CK("the same book: one record with them", r.getRecords().length() == 1 && r.getRecords()[0]->quoteCount() == 1);
    }
    {
        CRFileHist r;
        r.getRecords().add(rec("/a/gone.fb2", 500, 100));
        r.getRecords()[0]->setFingerprint(lString32("f1"));
        CK("a book back under another name takes its citations", r.renamedTo(u("/c/other.fb2"), lString32("f1"))
           && find(r, "/c/other.fb2") != NULL && find(r, "/c/other.fb2")->quoteCount() == 1);
    }

    // the text of all of them, the names of the files
    std::vector<PbQuoteBook> two(1);
    two[0].title = u("Книга");
    two[0].authors = u("Автор");
    PbQuote quote;
    quote.text = u("Первая строка\n\nвторая");
    quote.comment = u("заметка");
    quote.chapter = u("Глава 1");
    quote.percent = 1234;
    two[0].quotes.push_back(quote);
    CK("the text file", pbQuotesText(two) == lString8("\xEF\xBB\xBF# Книга\r\nАвтор\r\n\r\n## 12.34% Глава 1\r\n\r\n> Первая строка\r\n> вторая\r\n\r\nзаметка\r\n"));
    PbQuoteBook named;
    named.file = u("/a/книга.fb2.zip");
    CK("the name of the text of a book", pbQuoteTextName(named) == u("книга.fb2.zip.bmk.txt"));
    named.file = u("/a/three.zip@/two/lab.fb2");
    {
        LVDocView view(8);
        view.Resize(600, 800);
        CK("the open book has the same name", view.LoadDocument(u(archive).c_str())
           && view.exportFileName(lString32("/notes/")) == lString32("/notes/") + LVDocView::exportName(u(archive))
           && LVDocView::exportName(u(archive)) == u("several.zip.lab.fb2.bmk.txt"));
    }
    CK("of a book of an archive", pbQuoteTextName(named) == u("three.zip.lab.fb2.bmk.txt") && pbQuoteFileOf(named.file) == u("/a/three.zip"));
}

/// a larger history: what it costs at a start and at a save
static void large(const std::string & dir)
{
    CRFileHist h;
    for (int i = 0; i < 100; i++) {
        CRFileHistRecord * r = rec("/a/l" + std::to_string(i) + ".fb2", 100 + i, i);
        for (int k = 0; k < 10; k++) {
            CRBookmark * b = new CRBookmark();
            b->setType(bmkt_comment);
            lString32 text;
            text.append(400, (lChar32)0x0444);
            b->setPosText(text);
            b->setStartPos(lString32("/FictionBook/body/section[12]/p[34]/text().0"));
            r->getBookmarks().add(b);
        }
        h.getRecords().add(r);
    }
    const std::string file = dir + "/large.xml";
    store(h, file);
    const clock_t t0 = clock();
    CRFileHist in;
    load(in, file);
    const clock_t t1 = clock();
    merge(in, in.getRecords()[0], file);
    const clock_t t2 = clock();
    printf("ok   100 books with 1000 citations: read in %.1f ms, merged and written in %.1f ms\n", (t1 - t0) * 1000.0 / CLOCKS_PER_SEC,
           (t2 - t1) * 1000.0 / CLOCKS_PER_SEC);
}

/// the frame of the odd and of the even pages, the row of the line
static void pages()
{
    PbPageOwnFrame own[2];
    float angle[2] = { 1.5f, 0 };
    own[0].cx = 100; own[0].cy = 200; own[0].zoom = 2; own[0].set = true;
    pbPageFramesRead(own, angle);
    CK("a state with one frame set: it is of all pages", own[1].set && own[1].cx == 100 && angle[1] == 1.5f && pbPageFramesAlike(own, angle));
    own[1].cx = 100.004f;
    CK("alike as the state keeps them", pbPageFramesAlike(own, angle));
    own[1].cx = 103;
    CK("moved: separate", !pbPageFramesAlike(own, angle));
    pbPageFramesRead(own, angle);
    CK("two frames set are read as they are", own[1].cx == 103);
    own[1].cx = 100; angle[1] = 2;
    CK("turned: separate", !pbPageFramesAlike(own, angle));
    // the zoom of the pages (issue 4)
    CK("the steps of the zoom", pbPageZoomStep(1.0f, 1) == 1.25f && pbPageZoomStep(1.25f, 1) == 1.5f && pbPageZoomStep(1.25f, -1) == 1.0f
       && pbPageZoomStep(5.0f, 1) == 5.0f && pbPageZoomStep(1.0f, -1) == 1.0f);
    CK("a zoom set by two fingers goes on to the steps", pbPageZoomStep(1.7f, 1) == 2.0f && pbPageZoomStep(1.7f, -1) == 1.5f);
    CK("the page to set a frame on", pbPageOfParity(4, 0, 10) == 4 && pbPageOfParity(4, 1, 10) == 5 && pbPageOfParity(9, 0, 10) == 8
       && pbPageOfParity(0, 1, 1) == -1);
    std::vector<PbPageView> frames(3);
    for (int i = 0; i < 3; i++) { frames[i].cx = 300; frames[i].cy = 200 + 230.0f * i; frames[i].zoom = 4; }
    CK("the frame nearest to a point", pbPageFrameNearest(frames, frames[2].cx + 1, frames[2].cy) == 2 && pbPageFrameNearest(frames, frames[0].cx, frames[0].cy) == 0
       && pbPageFrameNearest(std::vector<PbPageView>(), 1, 1) == 0);
    CK("the line: the end of the frame above", pbPageRowSeen(frames, 1, 1000) == 80 && pbPageRowSeen(frames, 0, 1000) == 0);
    frames[1].cy = 200; frames[1].cx = 500;     // two columns, then the next row
    CK("beside it no line, below it one", pbPageRowSeen(frames, 1, 1000) == 0 && pbPageRowSeen(frames, 2, 3000) == 3000 - 1840);
    CK("frames that do not meet have none", pbPageRowSeen(frames, 2, 1000) == 0);
}

struct Seen { int page, pages, marks; lString32 text; Seen() : page(-1), pages(0), marks(0) {} };

/// the book opened as the program does: its place restored from the history; page >= 0: gone to first
static bool look(const std::string & path, const std::string & hist, int page, Seen & seen)
{
    LVDocView view(8);
    view.setBatteryState(CR_BATTERY_STATE_NO_BATTERY, CR_BATTERY_CHARGER_NO, 0);
    view.setViewMode(DVM_PAGES, 1);
    view.setFontSize(44);
    view.Resize(1404, 1872);
    load(*view.getHistory(), hist);
    if (!view.LoadDocument(u(path).c_str()))
        return false;
    view.restorePosition();
    view.checkRender();
    // the place asked for before the first draw of a book is not kept
    view.getPageImage(0);
    if (page >= 0) {
        view.goToPage(page);
        CRFileHistRecord * r = view.getCurrentFileHistRecord();
        CRBookmark * b = new CRBookmark(view.getBookmark());
        b->setType(bmkt_pos);
        b->setShortcut(1);
        r->getBookmarks().add(b);
    }
    seen.page = view.getCurPage();
    seen.pages = view.getPageCount();
    seen.text = view.getPageText(false);
    CRFileHistRecord * r = view.getCurrentFileHistRecord();
    seen.marks = r != NULL ? r->getBookmarks().length() : 0;
    store(*view.getHistory(), hist);
    return true;
}

static void change(const std::string & hist, const std::string & from, const std::string & to, bool copy)
{
    CRFileHist h;
    load(h, hist);
    h.placed(u(from), u(to), copy);
    store(h, hist);
}

static void book(const std::string & given, const std::string & dir, int number)
{
    // "archive.zip@/book.fb2": the archive is what is moved, the book in it is what is read
    const size_t at = given.find("@/");
    const std::string source = given.substr(0, at), inner = at == std::string::npos ? "" : given.substr(at);
    const std::string name = source.substr(source.rfind('/') + 1), hist = dir + "/books.xml";
    unlink(hist.c_str());
    { CRFileHist empty; store(empty, hist); }
    if (system(("rm -rf '" + dir + "/one' '" + dir + "/two'; mkdir -p '" + dir + "/one' '" + dir + "/two'; cp '" + source + "' '" + dir + "/one/" + name + "'").c_str())) {}
    const std::string a = dir + "/one/" + name, b = dir + "/two/" + name, c = dir + "/two/" + "другое имя " + name;
    char label[300];
    Seen first, moved, renamed, copied, original;
    snprintf(label, sizeof(label), "book %d %s opens", number, name.c_str());
    const bool opened = look(a + inner, hist, 5, first);
    CK(label, opened && first.pages > 6 && first.page == 5);
    if (!opened)
        return;
    // what the same book shows when it is opened again where it was: the rest is compared with that
    const int gone = first.page;
    look(a + inner, hist, -1, first);
    printf("     page %d, opened again: %d of %d, bookmarks %d\n", gone, first.page, first.pages, first.marks);
    rename(a.c_str(), b.c_str());
    change(hist, a, b, false);
    CK("moved: the same page, text and bookmark", look(b + inner, hist, -1, moved) && moved.page == first.page && moved.text == first.text && moved.marks == first.marks);
    rename(b.c_str(), c.c_str());
    change(hist, b, c, false);
    CK("renamed: the same", look(c + inner, hist, -1, renamed) && renamed.page == first.page && renamed.text == first.text && renamed.marks == first.marks);
    if (system(("cp '" + c + "' '" + a + "'").c_str())) {}
    change(hist, c, a, true);
    CK("a copy opens at the same page", look(a + inner, hist, -1, copied) && copied.page == first.page && copied.marks == first.marks);
    look(a + inner, hist, 1, copied);
    CK("read on in the copy: the first one stays where it was", look(c + inner, hist, -1, original) && original.page == first.page && original.marks == first.marks);
    CRFileHist h;
    load(h, hist);
    CK("two records", h.getRecords().length() == 2);
}

int main(int argc, char ** argv)
{
    if (argc < 4)
        return 2;
    InitFontManager(lString8());
    const char * fonts[] = { "arial.ttf", "arialbd.ttf", "georgia.ttf", "georgiab.ttf", "georgiai.ttf", NULL };
    for (int i = 0; fonts[i] != NULL; i++)
        fontMan->RegisterFont(lString8(argv[1]) + "/" + fonts[i]);
    HyphMan::initDictionaries(lString32(argv[2]) + "/");
    records(argv[3]);
    quotes(argv[3], argv[argc - 1]);
    large(argv[3]);
    pages();
    fullHistory(argv[3]);
    for (int i = 4; i < argc; i++)
        book(argv[i], argv[3], i - 3);
    printf("history: %d failed\n", bad);
    return bad != 0;
}
