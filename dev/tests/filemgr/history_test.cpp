// The places of the books after the file manager has moved, renamed or copied them: the history alone,
// two copies of the program writing one file, and real books opened by the engine at their new path.
//   history_test <fonts folder> <hyph folder> <work folder> <book>...
#include <crengine.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>

static int bad = 0;
#define CK(what, cond) do { const bool ok_ = (cond); if (!ok_) bad++; printf("%s %s\n", ok_ ? "ok  " : "FAIL", what); } while (0)

static lString32 u(const std::string & s) { return Utf8ToUnicode(lString8(s.c_str())); }

static CRFileHistRecord * rec(const std::string & path, int size, int percent)
{
    CRFileHistRecord * r = new CRFileHistRecord();
    const size_t slash = path.rfind('/');
    r->setFilePath(u(path.substr(0, slash + 1)));
    r->setFileName(u(path.substr(slash + 1)));
    r->setFileSize(size);
    r->getLastPos()->setPercent(percent);
    r->getLastPos()->setStartPos(u("/p[" + std::string(1, (char)('0' + percent % 10)) + "]"));
    CRBookmark * b = new CRBookmark();
    b->setType(bmkt_comment);
    b->setPosText(lString32("quote"));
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
        h.getRecords().add(rec("/b/x.fb2", 150, 9000));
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
        h.getRecords().add(rec("/a/b" + std::to_string(i) + ".fb2", 100 + i, 100 * i));
    h.placed(u("/a/b20.fb2"), u("/sd/b20.fb2"), true);
    h.placed(u("/a/b5.fb2"), u("/sd/b5.fb2"), true);
    h.limit(32);
    CK("a full history: the copies have their places", percentOf(h, "/sd/b20.fb2") == 2000 && percentOf(h, "/sd/b5.fb2") == 500
       && percentOf(h, "/a/b20.fb2") == 2000);
    CK("the oldest records gave way", h.getRecords().length() == 33 && find(h, "/a/b32.fb2") == NULL && find(h, "/a/b30.fb2") != NULL);
    (void)dir;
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
    fullHistory(argv[3]);
    for (int i = 4; i < argc; i++)
        book(argv[i], argv[3], i - 3);
    printf("history: %d failed\n", bad);
    return bad != 0;
}
