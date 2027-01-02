// The process that makes the book of a PDF or a DjVu, and the window that waits for it (pb_bookmaker.h).
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#include "pb_bookmaker.h"
#include <cri18n.h>
#include "cr3pocketbook.h"
#include "mainwnd.h"
#include "settings.h"
#include "pb_busy.h"
#include "pb_color.h"
#include "pb_cores.h"
#include "pb_djvutext.h"
#include "pb_imageview.h"
#include "pb_linepic.h"
#include "pb_pagecommon.h"
#include "pb_pagedoc.h"
#include "pb_pageview.h"
#include "pb_pdfbook.h"
#include "pb_pdftext.h"

namespace {

double nowMs()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

// ------------------------------------------------------------------------------------ the process
// It tells its parent by lines on its standard output: "P done total" as the work goes on, "L text" for the log, and at the end
// "D pages" when the book is written, or "E reason".
bool step(void * context, int done, int total)
{
    double & told = *(double *)context;
    const double now = nowMs();
    if (now - told >= 300) {
        told = now;
        // (the parent is gone: it dies with it, PR_SET_PDEATHSIG; where that is not known the pipe tells)
        if (printf("P %d %d\n", done, total) < 0 || fflush(stdout) != 0)
            return false;
    }
    return true;
}

} // namespace

// What a reader of pages more may take: the store of the library, a large photograph unpacked and its copies.
#define PB_READER_MB 60

// argv: the program, PB_MAKE_BOOK_ARG, "pdf" or "djvu", "gray" or "colour", the file, the book, "one": by one thread
int pbMakeBookMain(int argc, char ** argv)
{
    if (argc < 6)
        return 2;
    const bool djvu = strcmp(argv[2], "djvu") == 0, colour = strcmp(argv[3], "colour") == 0;
    std::string error;
    double told = nowMs();
    const double t0 = told;
    bool made = false;
    int pages = 0;
    if (djvu) {
        PbDjvuTextStats s;
        memset(&s, 0, sizeof(s));
        made = pbDjvuToBook(argv[4], argv[5], step, &told, &s, &error, colour);
        pages = s.pages;
        printf("L perf: DjVu as a book: %d pages (%d with text) made a book of %ld bytes in %.1f ms: text %.1f, pictures %.1f "
               "(%d pages decoded, waited for %.1f, packed %.1f), writing %.1f; paragraphs %d (%s), headings %d, contents %d, "
               "tables %d, pictures %d (formulas %d), ornaments left out %d, running titles left out %d\n",
               s.pages, s.textPages, s.bytes, nowMs() - t0, s.textMs, s.imageMs, s.decoded, s.decodeMs, s.cutMs, s.writeMs,
               s.paragraphs, s.zones ? "of the file" : "by indents and gaps", s.headings, s.sections, s.tables, s.images, s.formulas,
               s.ornaments, s.running);
    } else {
        PbPdfTextStats s;
        memset(&s, 0, sizeof(s));
        made = pbPdfToBook(argv[4], argv[5], step, &told, &s, &error, colour,
                           argc > 6 && strcmp(argv[6], "one") == 0 ? 1 : pbWorkThreads(PB_READER_MB));
        pages = s.pages;
        printf("L perf: PDF as a book: %d pages made a book of %ld bytes in %.1f ms by %d threads (%d pages read twice): text %.1f (pages read %.1f, taken out by the "
               "library %.1f), pictures %.1f, writing %.1f; paragraphs %d, headings %d, contents %d, tables %d, pictures %d "
               "(drawings %d, formulas %d), footnotes %d, running titles left out %d\n",
               s.pages, s.bytes, nowMs() - t0, s.threads, s.again, s.textMs, s.loadMs, s.extractMs, s.imageMs, s.writeMs, s.paragraphs, s.headings,
               s.sections, s.tables, s.images, s.drawings, s.formulas, s.footnotes, s.running);
    }
    if (made)
        printf("D %d\n", pages);
    else
        printf("E %s\n", error.c_str());
    fflush(stdout);
    return made ? 0 : 1;
}

extern bool isStandByMode;      // cr3pocketbook.cpp

namespace {

// ------------------------------------------------------------------------------------ the parent
struct Job {
    lString32 path;
    std::string book, made;     // the name of the book, and the one it is written under
    bool djvu;
    pid_t pid;                  // 0: ended
    int from;                   // the pipe, -1: closed
    int done, total;
    PbBookJobState state;
    double started;
    std::string tail, reason;
    int pages;
};
Job * job = NULL;

const char * const MADE = ".new";   // written beside the book, renamed when it is whole

/// What a work that did not come to its end has left: of this file or of a program that was ended with it.
void sweep(const std::string & folder)
{
    DIR * dir = opendir(folder.c_str());
    if (dir == NULL)
        return;
    struct dirent * entry;
    while ((entry = readdir(dir)) != NULL) {
        static const char * const ends[] = { ".fb2.new", ".fb2.new.tmp", ".fb2.new.bin", ".fb2.tmp", ".fb2.bin" };
        // (the files of the pictures have a number behind them but for the first: ".bin1")
        size_t n = strlen(entry->d_name);
        while (n > 0 && entry->d_name[n - 1] >= '0' && entry->d_name[n - 1] <= '9')
            n--;
        for (size_t i = 0; i < sizeof(ends) / sizeof(ends[0]); i++) {
            const size_t k = strlen(ends[i]);
            if (n > k && strncmp(entry->d_name + n - k, ends[i], k) == 0) {
                unlink((folder + "/" + entry->d_name).c_str());
                break;
            }
        }
    }
    closedir(dir);
}

std::string folderOf(const std::string & file)
{
    const size_t slash = file.rfind('/');
    return slash == std::string::npos ? std::string(".") : file.substr(0, slash);
}

/// The process is waited for when it was killed, and asked after when not. True: it is gone.
bool gone(bool wait)
{
    if (job->pid == 0)
        return true;
    int status = 0;
    pid_t got;
    do
        got = waitpid(job->pid, &status, wait ? 0 : WNOHANG);
    while (got < 0 && errno == EINTR);
    if (got == 0)
        return false;
    // (got < 0: somebody else has taken its end; the lines of the pipe tell what became of it)
    if (got > 0 && WIFSIGNALED(status) && job->reason.empty()) {
        char text[64];
        snprintf(text, sizeof(text), "it was ended by the signal %d", WTERMSIG(status));
        job->reason = text;
    }
    job->pid = 0;
    return true;
}

/// Reads what the process has told; the end of its work is taken here.
void listen()
{
    if (job == NULL || job->state != PB_JOB_WORKS)
        return;
    bool closed = false;
    char block[2048];
    for (;;) {
        const ssize_t n = read(job->from, block, sizeof(block));
        if (n > 0) {
            job->tail.append(block, n);
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        closed = n == 0;
        break;
    }
    size_t end;
    while ((end = job->tail.find('\n')) != std::string::npos) {
        const std::string line = job->tail.substr(0, end);
        job->tail.erase(0, end + 1);
        int a = 0, b = 0;
        if (sscanf(line.c_str(), "P %d %d", &a, &b) == 2) {
            job->done = a;
            job->total = b;
        } else if (line.compare(0, 2, "L ") == 0) {
            CRLog::info("%s", line.c_str() + 2);
        } else if (sscanf(line.c_str(), "D %d", &a) == 1) {
            job->pages = a;
        } else if (line.compare(0, 2, "E ") == 0) {
            job->reason = line.substr(2);
        }
    }
    if (!closed)
        return;
    // the other end of the pipe is closed: the process has ended or is ending
    close(job->from);
    job->from = -1;
    gone(true);
    bool kept = job->pages > 0 && rename(job->made.c_str(), job->book.c_str()) == 0;
    if (kept && !pbPdfBookMade(job->path, lString8(job->book.c_str()), job->pages)) {
        kept = false;
        job->reason = "it is made, and there is no room to keep it";
    }
    if (kept) {
        job->state = PB_JOB_MADE;
        CRLog::info("the book of %s is there %.0f ms after it was asked for", UnicodeToUtf8(job->path).c_str(), nowMs() - job->started);
    } else {
        job->state = PB_JOB_FAILED;
        sweep(folderOf(job->book));
        CRLog::error("no book is made of %s: %s", UnicodeToUtf8(job->path).c_str(),
                     job->reason.empty() ? "it ended without a word" : job->reason.c_str());
    }
}

} // namespace

bool pbBookJobStart(const lString32 & path, const lString8 & file, const lString8 & book, bool djvu)
{
    pbBookJobStop("another file is begun");
    sweep(folderOf(book.c_str()));
    int ends[2];
    if (pipe(ends) != 0)
        return false;
    // (all that the process needs is made before the fork: between it and the start of the program there is no memory asked for
    // and no line of the log, whose lock another thread may hold)
    const std::string made = std::string(book.c_str()) + MADE;
    const bool colour = pbColorModeOn();
    char self[512];
    const ssize_t n = readlink("/proc/self/exe", self, sizeof(self) - 1);
    if (n <= 0) {
        close(ends[0]);
        close(ends[1]);
        return false;
    }
    self[n] = 0;
    // (the emulator of the tests: a program of another processor is started by its name)
    const char * starter = getenv("PB_MAKE_BOOK_STARTER");
    const char * program = starter != NULL ? starter : self;
    const bool several = (main_win->getProps()->getIntDef(PROP_POCKETBOOK_CORES, PB_CORES_ALL) & PB_CORES_BOOK) != 0;
    char * const args[] = { self, (char *)PB_MAKE_BOOK_ARG, (char *)(djvu ? "djvu" : "pdf"), (char *)(colour ? "colour" : "gray"),
                            (char *)file.c_str(), (char *)made.c_str(), (char *)(several ? "all" : "one"), NULL };
    const pid_t parent = getpid();
    const pid_t pid = fork();
    if (pid < 0) {
        CRLog::error("no process for the book of %s: %s", file.c_str(), strerror(errno));
        close(ends[0]);
        close(ends[1]);
        return false;
    }
    if (pid == 0) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);
        if (getppid() != parent)
            _exit(9);
        // when memory runs out it goes, and not the program
        const int oom = open("/proc/self/oom_score_adj", O_WRONLY);
        if (oom >= 0) {
            const ssize_t ignored = write(oom, "800", 3);
            (void)ignored;
            close(oom);
        }
        // the touches of the program come first
        setpriority(PRIO_PROCESS, 0, 5);
        dup2(ends[1], 1);
        for (int i = 3; i < 256; i++)
            close(i);
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        execv(program, args);
        static const char failed[] = "E the program could not be started once more\n";
        const ssize_t ignored = write(1, failed, sizeof(failed) - 1);
        (void)ignored;
        _exit(9);
    }
    close(ends[1]);
    fcntl(ends[0], F_SETFL, O_NONBLOCK);
    fcntl(ends[0], F_SETFD, FD_CLOEXEC);
    job = new Job;
    job->path = path;
    job->book = book.c_str();
    job->made = made;
    job->djvu = djvu;
    job->pid = pid;
    job->from = ends[0];
    job->done = job->total = job->pages = 0;
    job->state = PB_JOB_WORKS;
    job->started = nowMs();
    CRLog::info("the book of %s is made by the process %d", file.c_str(), (int)pid);
    return true;
}

PbBookJobState pbBookJobState(const lString32 & path)
{
    listen();
    return job == NULL || job->path != path ? PB_JOB_NONE : job->state;
}

PbBookJobState pbBookJobWait(int ms)
{
    if (job == NULL)
        return PB_JOB_NONE;
    const double t0 = nowMs();
    double shown = t0;
    while (pbBookJobState(job->path) == PB_JOB_WORKS && nowMs() - t0 < ms) {
        usleep(15000);
        // the sign of a long work once a second has passed
        if (nowMs() - shown >= 1000) {
            shown = nowMs();
            main_win->showProgress(lString32("cr3_wait_icon.png"), job->total > 0 ? (int)((long)job->done * 100 / job->total) : 0);
        }
    }
    return job->state;
}

void pbBookJobStop(const char * why)
{
    if (job == NULL)
        return;
    listen();       // (it may have come to its end since the last look: a book that is there is kept)
    const double t0 = nowMs();
    const bool works = job->state == PB_JOB_WORKS;
    if (works && job->pid != 0) {
        kill(job->pid, SIGKILL);
        gone(true);
    }
    if (job->from >= 0)
        close(job->from);
    if (works) {
        sweep(folderOf(job->book));
        CRLog::info("the book of %s is not made to its end: %s; stopped in %.0f ms", UnicodeToUtf8(job->path).c_str(), why, nowMs() - t0);
    }
    delete job;
    job = NULL;
}

namespace {

// ------------------------------------------------------------------------------------ the windows
/// The first page of the file under the window of the work, drawn once: the file is closed again before it is read by the process.
class FirstPage : public CRGUIWindowBase
{
    lString32 _path;
    std::vector<unsigned char> _gray;
    int _w, _h;

    void render()
    {
        _rect = _wm->getScreen()->getRect();
        _w = _rect.width();
        _h = _rect.height();
        _gray.assign((size_t)_w * _h, 255);
        const double t0 = nowMs();
        PbPageDoc * doc = PbPageDoc::open(PbPageWindow::documentFile(_path).c_str());
        PbPageSize size;
        if (doc != NULL && doc->pageCount() > 0 && doc->pageSize(0, size)) {
            const PbPageBox box(0, 0, size.width, size.height);
            if (!doc->render(0, PbPageDoc::viewOfBox(box, 0, _w, _h), &_gray[0], _w, _h, _w))
                _gray.assign((size_t)_w * _h, 255);
        }
        delete doc;
        CRLog::info("perf: the first page under the waiting drawn in %.0f ms", nowMs() - t0);
    }
public:
    FirstPage(CRGUIWindowManager * wm, const lString32 & path) : CRGUIWindowBase(wm), _path(path), _w(0), _h(0)
    {
        _fullscreen = true;
        render();
    }
    virtual void reconfigure(int flags)
    {
        CR_UNUSED(flags);
        const lvRect screen = _wm->getScreen()->getRect();
        if (screen.width() != _w || screen.height() != _h)
            render();       // the screen was turned
        setDirty();
    }
    virtual bool darkAtNight() { return true; }
    virtual bool onCommand(int, int) { return true; }
    virtual void draw()
    {
        LVDrawBuf * canvas = _wm->getScreen()->getCanvas().get();
        if (canvas->GetWidth() != _w || canvas->GetHeight() != _h) {
            canvas->FillRect(_rect, 0xFFFFFF);      // (the screen was turned, and reconfigure() has not come yet)
            return;
        }
        std::vector<unsigned char> gray(_gray);     // (brought to the depth of the canvas in place)
        pbGrayToCanvas(canvas, _rect, gray);
    }
};

class WaitWindow : public CRGUIWindowBase
{
public:
    static WaitWindow * instance;

    WaitWindow(CRGUIWindowManager * wm, const lString32 & path, PbBookWaitKind kind, FirstPage * under);
    virtual ~WaitWindow();
    virtual bool isPanel() { return true; }
    virtual int frameWidth() { return get_screen_dpi() / 110 + 1; }
    virtual void setRect(const lvRect & rc) { CR_UNUSED(rc); layout(); }
    virtual void reconfigure(int flags) { CR_UNUSED(flags); layout(); }
    virtual bool onCommand(int command, int params = 0);
    virtual bool onTouch(int x, int y, CRGUITouchEventType evType);
    virtual bool placeOf(const lString32 & name, lvRect & rc, lString32 & names);
    void tick();
    void startClock();
    const lString32 & path() const { return _path; }
    PbBookWaitKind kind() const { return _kind; }
    FirstPage * under() const { return _under; }
    CRGUIWindowManager * manager() const { return _wm; }
    void resume() { left = _cancelled = false; startClock(); setDirty(); }
    bool left;                  ///< the program is off the screen, the work was stopped
protected:
    virtual void draw();
    virtual bool darkAtNight() { return true; }
private:
    lString32 _path;
    PbBookWaitKind _kind;
    FirstPage * _under;
    bool _cancelled, _started;
    lvRect _logo, _bar, _cross;
    int _frame;
    int _percent, _minutes;     // what the window shows; minutes: -1 not known yet, 0 less than one
    double _countedFrom;        // the pace is taken from here on
    int _countedDone;
    lvPoint _down;

    void layout();
    void cancel();
    lString32 left_() const;
};

WaitWindow * WaitWindow::instance = NULL;

enum { TICK_MS = 1000 };

void timer()
{
    if (WaitWindow::instance != NULL)
        WaitWindow::instance->tick();
}

LVFontRef fontOf(int size, bool bold)
{
    return fontMan->GetFont(pbScaledSize(size), bold ? 700 : 400, false, css_ff_sans_serif, lString8("Liberation Sans"));
}

WaitWindow::WaitWindow(CRGUIWindowManager * wm, const lString32 & path, PbBookWaitKind kind, FirstPage * under)
    : CRGUIWindowBase(wm), left(false), _path(path), _kind(kind), _under(under), _cancelled(false), _started(false), _frame(0)
{
    instance = this;
    _fullscreen = false;
    setAccelerators(main_win->getDialogAccelerators());
    startClock();
    layout();
    SetWeakTimer("PbBookWait", timer, TICK_MS);
}

WaitWindow::~WaitWindow()
{
    ClearTimer(timer);
    instance = NULL;
    // (a book that is there is kept: this forgets the work alone)
    pbBookJobStop("its window is closed");
}

void WaitWindow::startClock()
{
    _percent = 0;
    _minutes = -1;
    _countedFrom = 0;
    _countedDone = -1;
}

void WaitWindow::layout()
{
    const lvRect screen = _wm->getScreen()->getRect();
    const int shorter = screen.width() < screen.height() ? screen.width() : screen.height();
    const int pad = pbScaledSize(36), logo = (shorter / 6 + 3) & ~3, head = pbScaledSize(84);
    // as wide as the longest of its lines, and not narrower than half of the screen
    lString32 words(_("About $1 min left"));
    words.replaceIntParam(1, 100);
    int width = fontOf(32, false)->getTextWidth(words.c_str(), words.length()) + pad * 2;
    if (width < shorter / 2)
        width = shorter / 2;
    const int height = head / 2 + logo + pad / 2 + pbScaledSize(14) + pad / 2 + fontOf(40, true)->getHeight() + pad / 4
                       + fontOf(32, false)->getHeight() + pad;
    const int x = (screen.width() - width) / 2, y = (screen.height() - height) / 2;
    _rect = lvRect(x, y, x + width, y + height);
    const int logoX = (x + (width - logo) / 2) & ~3, logoY = y + head / 2;
    _logo = lvRect(logoX, logoY, logoX + logo, logoY + logo);
    _bar = lvRect(x + pad, _logo.bottom + pad / 2, x + width - pad, _logo.bottom + pad / 2 + pbScaledSize(14));
    _cross = lvRect(_rect.right - head, _rect.top, _rect.right, _rect.top + head);
    setDirty();
}

lString32 WaitWindow::left_() const
{
    if (_minutes < 0)
        return lString32(_("Making the book..."));
    if (_minutes == 0)
        return lString32(_("Less than a minute left"));
    lString32 text(_("About $1 min left"));
    text.replaceIntParam(1, _minutes);
    return text;
}

void WaitWindow::draw()
{
    LVDrawBuf & buf = *_wm->getScreen()->getCanvas();
    const lUInt32 black = 0x000000, white = 0xFFFFFF;
    buf.FillRect(_rect, black);
    lvRect in = _rect;
    in.shrink(frameWidth());
    buf.FillRect(in, white);
    pbBusyLogo(buf, _logo, _frame);
    _wm->drawLeaveSign(buf, _cross, black, white);
    buf.DrawFrame(_bar, black, 2);
    buf.FillRect(_bar.left, _bar.top, _bar.left + _bar.width() * _percent / 100, _bar.bottom, black);
    buf.SetTextColor(black);
    buf.SetBackgroundColor(white);
    LVFontRef bold = fontOf(40, true), plain = fontOf(32, false);
    lString32 percent = lString32::itoa(_percent);
    percent << " %";
    const int pad = pbScaledSize(36);
    int y = _bar.bottom + pad / 2;
    bold->DrawTextString(&buf, (_rect.left + _rect.right - bold->getTextWidth(percent.c_str(), percent.length())) / 2, y,
                         percent.c_str(), percent.length(), U'?', NULL, false, 0);
    y += bold->getHeight() + pad / 4;
    const lString32 text = left_();
    plain->DrawTextString(&buf, (_rect.left + _rect.right - plain->getTextWidth(text.c_str(), text.length())) / 2, y, text.c_str(),
                          text.length(), U'?', NULL, false, 0);
}

bool WaitWindow::placeOf(const lString32 & name, lvRect & rc, lString32 & names)
{
    names << "@close | @wait | ";
    if (name != "@close" && name != "@wait")
        return false;
    rc = name == "@close" ? _cross : _logo;
    return true;
}

void WaitWindow::tick()
{
    if (left || _cancelled)
        return;
    if (isStandByMode) {
        // the cover of the standby is on the screen: nothing is drawn over it, and a book that is ready waits for the reader
        SetWeakTimer("PbBookWait", timer, TICK_MS);
        return;
    }
    const PbBookJobState state = pbBookJobState(_path);
    if (state != PB_JOB_WORKS) {
        const lString32 path = _path;
        const PbBookWaitKind kind = _kind;
        CRGUIWindowManager * wm = _wm;
        pbBookWaitDrop("it is over");           // (this window is deleted)
        pbBookWaitDone(path, kind, state == PB_JOB_MADE);
        wm->processPostedEvents();              // (this is a timer: no event of the firmware comes after it)
        return;
    }
    int percent = 0, minutes = _minutes;
    if (job->total > 0) {
        const int done = job->done, total = job->total;
        percent = (int)((long)done * 100 / total);
        // a fifth of the work on a DjVu is its text, which goes many times faster than its pictures
        const int from = job->djvu ? total / 5 + 1 : 1;
        const double now = nowMs();
        if (done >= from && _countedDone < 0) {
            _countedDone = done;
            _countedFrom = now;
        } else if (_countedDone >= 0 && done > _countedDone && now - _countedFrom >= 4000) {
            const double rest = (now - _countedFrom) * (total - done) / (done - _countedDone);
            minutes = (int)(rest / 60000 + 0.5);
            // (not up by one and down again at every look)
            if (_minutes >= 0 && minutes == _minutes + 1)
                minutes = _minutes;
        }
    }
    if (percent != _percent || minutes != _minutes) {
        _percent = percent;
        _minutes = minutes;
        // (this is a timer: no event of the firmware comes after it to draw what is posted)
        setDirty();
        _wm->update(false);
    } else if (_wm->getTopVisibleWindow() == this) {
        // the book turns its pages meanwhile, by the fast update, as the sign of a long work does (pb_busy.h)
        LVDrawBuf & buf = *_wm->getScreen()->getCanvas();
        _frame++;
        pbBusyLogo(buf, _logo, _frame);
        if (_wm->nightMode())
            buf.InvertRect(_logo.left, _logo.top, _logo.right, _logo.bottom);
        pbScreenArea(_logo, _frame % 4 != 0);
    }
    SetWeakTimer("PbBookWait", timer, TICK_MS);
}

void WaitWindow::cancel()
{
    if (_cancelled)
        return;
    _cancelled = true;
    const lString32 path = _path;
    const PbBookWaitKind kind = _kind;
    left = true;        // (should the firmware bring this copy back with the same file, the work is begun anew)
    pbBookJobStop("the cross was pressed");
    pbBookWaitCancelled(path, kind);
}

bool WaitWindow::onCommand(int command, int params)
{
    // (the cross over a file that was being opened: the program closes as by its own command, this window stays on the screen)
    if (_cancelled && command == MCMD_QUIT)
        return main_win->onCommand(command, params);
    // the pages of the file before this one had the screen turned, and it is turned back for the books: posted when they were closed,
    // it came here, and the book was opened lying on its side
    if (command == PB_CMD_ROTATE_FOR_PAGES)
        return main_win->onCommand(command, params);
    // (Back alone: OK may be pressed by chance, and minutes of work would be gone)
    if (command == MCMD_CANCEL)
        cancel();
    return true;
}

bool WaitWindow::onTouch(int x, int y, CRGUITouchEventType evType)
{
    const lvPoint pt(x, y);
    if (evType == CRTOUCH_DOWN) {
        _down = pt;
        _started = true;
        return true;
    }
    if (evType != CRTOUCH_UP || !_started)
        return true;
    _started = false;
    // (a tap beside the cross does nothing: minutes of work are not thrown away by chance)
    if (_cross.isPointInside(pt) && _cross.isPointInside(_down))
        cancel();
    return true;
}

} // namespace

void pbBookWaitShow(CRGUIWindowManager * wm, const lString32 & path, PbBookWaitKind kind)
{
    if (WaitWindow::instance != NULL)
        return;
    FirstPage * under = NULL;
    if (kind == PB_WAIT_OPEN) {
        under = new FirstPage(wm, path);
        wm->activateWindow(under);
    }
    wm->activateWindow(new WaitWindow(wm, path, kind, under));
}

bool pbBookWaitShown()
{
    return WaitWindow::instance != NULL;
}

void pbBookWaitDrop(const char * why)
{
    WaitWindow * window = WaitWindow::instance;
    if (window == NULL)
        return;
    pbBookJobStop(why);
    CRGUIWindowManager * wm = window->manager();
    FirstPage * under = window->under();
    wm->closeWindow(window);
    if (under != NULL)
        wm->closeWindow(under);
}

void pbBookWaitLeft()
{
    WaitWindow * window = WaitWindow::instance;
    if (window == NULL || window->left)
        return;
    if (window->kind() == PB_WAIT_PAGES) {
        pbBookWaitDrop("the program left the screen");      // (the pages are there when it is back)
        return;
    }
    window->left = true;
    pbBookJobStop("the program left the screen");
}

void pbBookWaitBack()
{
    WaitWindow * window = WaitWindow::instance;
    if (window == NULL || !window->left)
        return;
    const lString32 path = window->path();
    if (pbPdfBookKept(path)) {
        // it was ready in the moment the program left the screen
        pbBookWaitDrop("it is there");
        pbBookWaitDone(path, PB_WAIT_OPEN, true);
        return;
    }
    window->resume();
    if (!pbPdfBookBegin(path)) {
        pbBookWaitDrop("it cannot be begun again");
        pbBookWaitDone(path, PB_WAIT_OPEN, false);
        return;
    }
    SetWeakTimer("PbBookWait", timer, TICK_MS);
}
