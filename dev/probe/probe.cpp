// The recorder of the engineering build (see build.sh): it stands between the program and the firmware library and writes
// down what the firmware really does on a reader, for the emulator of dev/tests/ui to be set right. Nothing of it is in the
// program or in a usual package: the linker puts it between by --wrap, the object files of the program are the same.
//
// (In the folder system, which the file manager does not show.) It works only when the folder /mnt/ext1/system/cr3probe is there; without it every call goes straight on. Records are kept in
// memory and written once a second by a thread of its own, so a call does not wait for the storage. Not written: a typed text
// (its length alone) and the values of the texts of the settings.
//
// A line: milliseconds from the start, then
//   E type: par1 par2              an event given to the program;  < the end of it: how long, what it gave back, drawing calls
//   C name(...) took ms = result  a call of the firmware;  T a timer set, fired, cleared;  A an answer to a window
//   I about the device;  M memory;  P a picture of the canvas written
#include "inkview.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define DIR_ "/mnt/ext1/system/cr3probe"
#define BUF (4 << 20)
#define FILE_MAX (30 << 20)
#define SHOTS_MAX 60

static bool on = false, inEmulator = false;
static volatile bool ending = false;     // the program waits for its threads at the end and would wait for this one
static char * buf = NULL;
static int used = 0, lost = 0;
static long long written = 0;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER, disk = PTHREAD_MUTEX_INITIALIZER;
static int out = -1;
static long long t0 = 0;
static icanvas canvas;                  // as the main thread has seen it last
static long long shotAt[4] = { 0, 0, 0, 0 };
static char shotName[4][24];
static int shots = 0;
static int nFill, nText, nPic, nInv, nWidth, nCfg;

static long long us() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000LL + t.tv_nsec / 1000; }

static void rec(const char * f, ...)
{
    if (!on)
        return;
    char s[1400];
    const int e = errno;
    int n = snprintf(s, sizeof(s), "%.1f ", (us() - t0) / 1000.0);
    va_list a;
    va_start(a, f);
    n += vsnprintf(s + n, sizeof(s) - n - 1, f, a);
    va_end(a);
    if (n > (int)sizeof(s) - 2)
        n = sizeof(s) - 2;
    for (int i = 0; i < n; i++)
        if (s[i] == '\n' || s[i] == '\r')
            s[i] = '|';
    s[n++] = '\n';
    pthread_mutex_lock(&lock);
    if (used + n <= BUF) { memcpy(buf + used, s, n); used += n; } else lost++;
    pthread_mutex_unlock(&lock);
    errno = e;
}

static void flush()
{
    static char * other = NULL;
    pthread_mutex_lock(&disk);
    if (other == NULL)
        other = (char *)malloc(BUF);
    pthread_mutex_lock(&lock);
    char * mine = buf;
    const int n = used;
    if (other != NULL && n > 0) { buf = other; used = 0; }
    pthread_mutex_unlock(&lock);
    if (other != NULL && n > 0) {
        other = mine;
        for (int at = 0; out >= 0 && at < n && written < FILE_MAX;) {
            const int w = write(out, mine + at, n - at);
            if (w <= 0)
                break;
            at += w;
            written += w;
        }
    }
    pthread_mutex_unlock(&disk);
}

static void memoryLine()
{
    char s[2048];
    long rss = 0, avail = 0;
    int f = open("/proc/self/status", O_RDONLY);
    if (f >= 0) { int n = read(f, s, sizeof(s) - 1); close(f); s[n > 0 ? n : 0] = 0; const char * p = strstr(s, "VmRSS:"); if (p) rss = atol(p + 6); }
    f = open("/proc/meminfo", O_RDONLY);
    if (f >= 0) {
        int n = read(f, s, sizeof(s) - 1); close(f); s[n > 0 ? n : 0] = 0;
        const char * p = strstr(s, "MemAvailable:"), * q = strstr(s, "MemFree:");
        avail = p ? atol(p + 13) : q ? atol(q + 8) : 0;
    }
    timespec c; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &c);
    rec("M rss %ld kB, free %ld kB, cpu %.1f s%s", rss, avail, c.tv_sec + c.tv_nsec / 1e9, lost ? ", LINES LOST" : "");
}

// A picture of the canvas. write() is given the memory of the canvas itself: an address that is gone is an error of the
// call and no crash.
static void shot(const char * name)
{
    icanvas c = canvas;
    if (c.addr == NULL || c.width < 1 || c.height < 1 || c.scanline < 1 || shots >= SHOTS_MAX)
        return;
    char p[128], h[64];
    snprintf(p, sizeof(p), DIR_ "/%d-%02d-%s.raw", (int)getpid(), ++shots, name);
    const int f = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (f < 0)
        return;
    const int n = snprintf(h, sizeof(h), "CANVAS %d %d %d %d\n", c.width, c.height, c.scanline, c.depth);
    bool ok = write(f, h, n) == n && write(f, c.addr, (size_t)c.scanline * c.height) > 0;
    close(f);
    rec("P %s %dx%d depth %d %s", p, c.width, c.height, c.depth, ok ? "" : "not written");
}

static void shotIn(int ms, const char * name)
{
    for (int i = 0; on && i < 4; i++)
        if (shotAt[i] == 0) { snprintf(shotName[i], sizeof(shotName[i]), "%s", name); __sync_synchronize(); shotAt[i] = us() + ms * 1000LL; return; }
}

static void * writer(void *)
{
    for (int k = 0; !ending; k++) {
        usleep(100000);
        for (int i = 0; i < 4; i++)
            if (shotAt[i] != 0 && us() > shotAt[i]) { shot(shotName[i]); shotAt[i] = 0; }
        if (k % 10 == 9)
            flush();
        if (k % 150 == 149)
            memoryLine();
    }
    return NULL;
}

extern "C" {
icanvas * __real_GetCanvas();
void * __real_dlsym(void *, const char *);
}

static void seeCanvas()
{
    icanvas * c = __real_GetCanvas();
    if (c != NULL)
        canvas = *c;
}

static const char * const NAMES[] = {
#include "names.h"
    NULL
};

static void device()
{
    rec("I model %s, hardware %s, software %s", GetDeviceModel(), GetHardwareType(), GetSoftwareVersion());
    rec("I screen %d x %d, orientation %d, panel %d high, type %d, dpi %d, depth of the hardware %d", ScreenWidth(), ScreenHeight(), GetOrientation(),
        PanelHeight(), GetPanelType(), get_screen_dpi(), GetHardwareDepth());
    seeCanvas();
    rec("I canvas %d x %d, line %d, depth %d, clip %d..%d %d..%d", canvas.width, canvas.height, canvas.scanline, canvas.depth, canvas.clipx1, canvas.clipx2, canvas.clipy1, canvas.clipy2);
    rec("I touch panel %d, sensor of the turn %d, several tasks %d, charging %d, battery %d, network %x, light %d", QueryTouchpanel(), QueryGSensor(), MultitaskingSupported(),
        IsCharging(), GetBatteryPower(), QueryNetwork(), GetFrontlightState());
    void * lib = dlopen("libinkview.so", RTLD_LAZY);
    char line[1200];
    int n = 0, have = 0, all = 0;
    for (int i = 0; lib != NULL && NAMES[i] != NULL; i++) {
        all++;
        if (__real_dlsym(lib, NAMES[i]) != NULL) { have++; continue; }
        n += snprintf(line + n, sizeof(line) - n, " %s", NAMES[i]);
        if (n > 1100) { rec("I not in this firmware:%s", line); n = 0; }
    }
    if (n > 0)
        rec("I not in this firmware:%s", line);
    rec("I functions of the header: %d, in this firmware %d", all, have);
    FILE * f = fopen("/proc/self/maps", "r");
    char last[256] = "";
    while (f != NULL && fgets(line, sizeof(line), f) != NULL) {
        char * p = strchr(line, '/');
        if (p == NULL)
            continue;
        p[strcspn(p, "\n")] = 0;
        if (strcmp(p, last) != 0) { snprintf(last, sizeof(last), "%s", p); rec("I in the memory: %s", p); }
    }
    if (f != NULL)
        fclose(f);
    f = fopen("/proc/cpuinfo", "r");
    while (f != NULL && fgets(line, sizeof(line), f) != NULL)
        if (strstr(line, "Hardware") || strstr(line, "model name") || strstr(line, "BogoMIPS"))
            rec("I %s", line);
    if (f != NULL)
        fclose(f);
}

// ---------------------------------------------------------------------------------------- the events

static iv_handler program = NULL;
static int seq = 0, deep = 0;

static int handler(int type, int a, int b)
{
    if (!on)
        return program(type, a, b);
    if (type == EVT_INIT)
        device();
    const int no = ++seq;
    nFill = nText = nPic = nInv = nWidth = nCfg = 0;
    rec("E%d %d: %d %d%s", no, type, a, b, deep ? " inside another" : "");
    if (type == EVT_EXIT)
        ending = true;
    const long long t = us();
    deep++;
    const int r = program(type, a, b);
    deep--;
    seeCanvas();
    rec("<%d %.1f ms = %d; fill %d text %d pictures %d invert %d widths %d settings %d", no, (us() - t) / 1000.0, r, nFill, nText, nPic, nInv, nWidth, nCfg);
    if (inEmulator || type == EVT_EXIT || type == EVT_BACKGROUND || type == EVT_HIDE)
        flush();
    return r;
}

static iv_handler ours(iv_handler h) { return on && h == program ? handler : h; }

extern "C" {
void __real_InkViewMain(iv_handler);
void __wrap_InkViewMain(iv_handler h)
{
    program = h;
    struct stat st;
    if (stat(DIR_, &st) == 0 && S_ISDIR(st.st_mode)) {
        char p[128];
        snprintf(p, sizeof(p), DIR_ "/%ld-%d.txt", (long)time(NULL), (int)getpid());
        out = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        buf = (char *)malloc(BUF);
        t0 = us();
        pthread_t th;
        on = out >= 0 && buf != NULL;
        // (the emulator jumps over the pauses only while the program has no thread at work: written after every event there)
        inEmulator = getenv("UI_SCRIPT") != NULL && getenv("UI_PROBE_THREAD") == NULL;
        if (on && !inEmulator && pthread_create(&th, NULL, writer, NULL) == 0)
            pthread_detach(th);
        rec("I the engineering build starts, process %d", (int)getpid());
    }
    __real_InkViewMain(on ? handler : h);
    rec("I InkViewMain is left");
    flush();
}
void __real_SendEvent(iv_handler, int, int, int);
void __wrap_SendEvent(iv_handler h, int type, int a, int b) { rec("C SendEvent(%d, %d, %d)", type, a, b); __real_SendEvent(ours(h), type, a, b); }

// ------------------------------------------------------------------------------------------ the calls
// V: gives nothing back; R: a number. The arguments of the line first, then those of the call.
#define V(name, params, args, ...) \
    void __real_##name params; \
    void __wrap_##name params { const long long t = us(); __real_##name args; if (on) { char s[900]; snprintf(s, sizeof(s), __VA_ARGS__); rec("C " #name "(%s) %.1f ms", s, (us() - t) / 1000.0); } }
#define R(type, name, params, args, ...) \
    type __real_##name params; \
    type __wrap_##name params { const long long t = us(); type r = __real_##name args; if (on) { char s[900]; snprintf(s, sizeof(s), __VA_ARGS__); rec("C " #name "(%s) %.1f ms = %d", s, (us() - t) / 1000.0, (int)(long)r); } return r; }
#define S_(x) ((x) ? (x) : "-")

V(FullUpdate, (), (), "%s", "")
V(SoftUpdate, (), (), "%s", "")
V(PartialUpdate, (int x, int y, int w, int h), (x, y, w, h), "%d, %d, %d, %d", x, y, w, h)
V(PartialUpdateBW, (int x, int y, int w, int h), (x, y, w, h), "%d, %d, %d, %d", x, y, w, h)
V(DimArea, (int x, int y, int w, int h, int c), (x, y, w, h, c), "%d, %d, %d, %d, %x", x, y, w, h, c)
V(ClearScreen, (), (), "%s", "")
V(FlushEvents, (), (), "%s", "")
V(SetOrientation, (int n), (n), "%d", n)
V(SetGlobalOrientation, (int n), (n), "%d", n)
V(SetPanelType, (int n), (n), "%d", n)
V(SetAutoPowerOff, (int n), (n), "%d", n)
V(SetFrontlightState, (int n), (n), "%d", n)
V(SwitchFrontlightState, (), (), "%s", "")
V(ShowPureHourglassForce, (), (), "%s", "")
V(CloseApp, (), (), "%s", "")
V(CloseDialog, (), (), "%s", "")
V(CloseProgressbar, (), (), "%s", "")
V(OpenTaskList, (), (), "%s", "")
V(OpenMainMenu, (), (), "%s", "")
V(OpenScreen, (), (), "%s", "")
V(LockDevice, (), (), "%s", "")
V(NotifyConfigChanged, (), (), "%s", "")
V(BookReady, (const char * p), (p), "%s", S_(p))
V(Message, (int i, const char * t1, const char * t2, int ms), (i, t1, t2, ms), "%d, %s, %.300s, %d", i, S_(t1), S_(t2), ms)
V(OpenControlPanel, (control_panel * c), (c), "%p", (void *)c)
R(int, DrawPanel, (const ibitmap * i, const char * t1, const char * t2, int p), (i, t1, t2, p), "%s, %s, %d", S_(t1), S_(t2), p)
R(int, UpdateProgressbar, (const char * t1, int p), (t1, p), "%s, %d", S_(t1), p)
R(int, NetConnect, (const char * n), (n), "%s", n ? "a name" : "-")
R(int, QueryNetwork, (), (), "%s", "")
R(int, IsCharging, (), (), "%s", "")
R(int, GetBatteryPower, (), (), "%s", "")
R(int, GetFrontlightState, (), (), "%s", "")
R(int, GetOrientation, (), (), "%s", "")
R(int, GetGlobalOrientation, (), (), "%s", "")
R(int, GetCurrentTask, (), (), "%s", "")
R(int, SetActiveTask, (int a, int b), (a, b), "%d, %d", a, b)
R(int, SendEventTo, (int k, int a, int b, int c), (k, a, b, c), "%d, %d, %d, %d", k, a, b, c)
R(int, OpenBook, (const char * p, const char * q, int f), (p, q, f), "%s, %s, %d", S_(p), S_(q), f)
R(int, PageSnapshot, (), (), "%s", "")
R(int, SaveConfig, (iconfig * c), (c), "%p", (void *)c)
R(iconfig *, OpenConfig, (const char * p, iconfigedit * e), (p, e), "%s", S_(p))
R(int, OpenDictionary, (const char * n), (n), "%s", S_(n))
R(int, LookupWord, (const char * w, char ** a, char ** b), (w, a, b), "%d letters", (int)strlen(S_(w)))
R(ibitmap *, GetBookCover, (const char * p, int w, int h), (p, w, h), "%s, %d, %d", S_(p), w, h)

// drawing: counted by events
icanvas * __wrap_GetCanvas() { icanvas * c = __real_GetCanvas(); if (on && c != NULL && !deep) canvas = *c; return c; }
#define N(type, name, params, args, count) type __real_##name params; type __wrap_##name params { count++; return __real_##name args; }
N(void, FillArea, (int x, int y, int w, int h, int c), (x, y, w, h, c), nFill)
N(void, InvertArea, (int x, int y, int w, int h), (x, y, w, h), nInv)
N(void, DrawString, (int x, int y, const char * s), (x, y, s), nText)
N(int, StringWidth, (const char * s), (s), nWidth)
N(void, DrawBitmap, (int x, int y, const ibitmap * b), (x, y, b), nPic)
N(int, ReadInt, (iconfig * c, const char * n, int d), (c, n, d), nCfg)

// ------------------------------------------------------------------- the windows of the firmware
static iv_menuhandler menuTo;
static void menuDone(int index) { iv_menuhandler h = menuTo; rec("A the menu: %d", index); const long long t = us(); h(index); rec("A< %.1f ms", (us() - t) / 1000.0); }
void __real_OpenMenu(imenu *, int, int, int, iv_menuhandler);
void __wrap_OpenMenu(imenu * m, int pos, int x, int y, iv_menuhandler h)
{
    for (int i = 0; on && m != NULL && m[i].type != 0 && i < 60; i++)
        rec("C   row %d: type %d index %d %s", i, m[i].type, m[i].index, S_(m[i].text));
    if (on && h != NULL) menuTo = h;
    const long long t = us();
    __real_OpenMenu(m, pos, x, y, on && h != NULL ? menuDone : h);
    rec("C OpenMenu(%d, %d, %d) %.1f ms", pos, x, y, (us() - t) / 1000.0);
    shotIn(900, "menu");
}
static iv_menuhandler menu9To;
static void menu9Done(int index) { iv_menuhandler h = menu9To; rec("A the menu of nine: %d", index); h(index); }
void __real_OpenMenu3x3(const ibitmap *, const char **, iv_menuhandler);
void __wrap_OpenMenu3x3(const ibitmap * b, const char ** s, iv_menuhandler h)
{
    if (on && h != NULL) menu9To = h;
    __real_OpenMenu3x3(b, s, on && h != NULL ? menu9Done : h);
    rec("C OpenMenu3x3()");
    shotIn(900, "menu9");
}
static iv_dialoghandler dialogTo;
static void dialogDone(int button) { iv_dialoghandler h = dialogTo; rec("A the question: button %d", button); const long long t = us(); h(button); rec("A< %.1f ms", (us() - t) / 1000.0); }
// the program asks whether its question is still open by the same pointer: it is given ours each time, and compares none
void __real_Dialog(int, const char *, const char *, const char *, const char *, iv_dialoghandler);
void __wrap_Dialog(int i, const char * t1, const char * t2, const char * b1, const char * b2, iv_dialoghandler h)
{
    if (on && h != NULL) dialogTo = h;
    const long long t = us();
    __real_Dialog(i, t1, t2, b1, b2, on && h != NULL ? dialogDone : h);
    rec("C Dialog(%d, %s, %.400s, %s, %s) %.1f ms", i, S_(t1), S_(t2), S_(b1), S_(b2), (us() - t) / 1000.0);
    shotIn(900, "question");
}
typedef void (*Dialog3Proc)(int, const char *, const char *, const char *, const char *, const char *, void (*)(int));
static Dialog3Proc dialog3;
static void ourDialog3(int i, const char * t1, const char * t2, const char * b1, const char * b2, const char * b3, void (*h)(int))
{
    if (on && h != NULL) dialogTo = h;
    dialog3(i, t1, t2, b1, b2, b3, on && h != NULL ? dialogDone : h);
    rec("C Dialog3(%d, %s, %.400s, %s, %s, %s)", i, S_(t1), S_(t2), S_(b1), S_(b2), S_(b3));
    shotIn(900, "question3");
}
static iv_dialoghandler barTo;
static void barDone(int button) { iv_dialoghandler h = barTo; rec("A the progress: button %d", button); h(button); }
void __real_OpenProgressbar(int, const char *, const char *, int, iv_dialoghandler);
void __wrap_OpenProgressbar(int i, const char * t1, const char * t2, int p, iv_dialoghandler h)
{
    if (on && h != NULL) barTo = h;
    __real_OpenProgressbar(i, t1, t2, p, on && h != NULL ? barDone : h);
    rec("C OpenProgressbar(%d, %s, %.300s, %d)", i, S_(t1), S_(t2), p);
    shotIn(900, "progress");
}
static iv_keyboardhandler keysTo;
static void keysDone(char * s) { iv_keyboardhandler h = keysTo; rec("A the keyboard: %d bytes", s ? (int)strlen(s) : -1); const long long t = us(); h(s); rec("A< %.1f ms", (us() - t) / 1000.0); }
void __real_OpenKeyboard(const char *, char *, int, int, iv_keyboardhandler);
void __wrap_OpenKeyboard(const char * t1, char * b, int n, int f, iv_keyboardhandler h)
{
    if (on && h != NULL) keysTo = h;
    __real_OpenKeyboard(t1, b, n, f, on && h != NULL ? keysDone : h);
    rec("C OpenKeyboard(%s, %d, %x)", S_(t1), n, f);
    shotIn(1200, "keyboard");
}
void __real_OpenCustomKeyboard(const char *, const char *, char *, int, int, iv_keyboardhandler);
void __wrap_OpenCustomKeyboard(const char * p, const char * t1, char * b, int n, int f, iv_keyboardhandler h)
{
    if (on && h != NULL) keysTo = h;
    __real_OpenCustomKeyboard(p, t1, b, n, f, on && h != NULL ? keysDone : h);
    rec("C OpenCustomKeyboard(%s, %s, %d, %x)", S_(p), S_(t1), n, f);
    shotIn(1200, "keyboard");
}
static iv_rotatehandler turnTo;
static void turnDone(int d) { iv_rotatehandler h = turnTo; rec("A the turn: %d", d); h(d); }
void __real_OpenRotateBox(iv_rotatehandler);
void __wrap_OpenRotateBox(iv_rotatehandler h) { if (on && h != NULL) turnTo = h; __real_OpenRotateBox(on && h != NULL ? turnDone : h); rec("C OpenRotateBox()"); shotIn(900, "turn"); }

// ---------------------------------------------------------------------------------------- the timers
// Each function of the program has a slot with a function of its own, so the firmware tells them apart as before.
}   // extern "C": the templates are C++
enum { SLOTS = 48 };
static struct { iv_timerproc to; const char * name; long long due; } slots[SLOTS];
template <int I> static void fired()
{
    const long long t = us();
    rec("T %s fired, %.1f ms late", slots[I].name, (t - slots[I].due) / 1000.0);
    slots[I].to();
    rec("T< %s %.1f ms", slots[I].name, (us() - t) / 1000.0);
}

template <int I> struct Fill { static void in(iv_timerproc * t) { t[I - 1] = fired<I - 1>; Fill<I - 1>::in(t); } };
template <> struct Fill<0> { static void in(iv_timerproc *) { } };

static iv_timerproc slotOf(iv_timerproc p, const char * name, int ms)
{
    static iv_timerproc table[SLOTS];
    if (table[0] == NULL)
        Fill<SLOTS>::in(table);
    for (int i = 0; i < SLOTS; i++)
        if (slots[i].to == p || slots[i].to == NULL) {
            if (slots[i].to == NULL && name == NULL)
                break;
            slots[i].to = p;
            if (name != NULL) { free((void *)slots[i].name); slots[i].name = strdup(name); slots[i].due = us() + ms * 1000LL; }
            return table[i];
        }
    return p;
}

extern "C" {
void __real_SetHardTimer(const char *, iv_timerproc, int);
void __wrap_SetHardTimer(const char * n, iv_timerproc p, int ms) { rec("T %s set in %d ms, hard", S_(n), ms); __real_SetHardTimer(n, on && p ? slotOf(p, S_(n), ms) : p, ms); }
void __real_SetWeakTimer(const char *, iv_timerproc, int);
void __wrap_SetWeakTimer(const char * n, iv_timerproc p, int ms) { rec("T %s set in %d ms, weak", S_(n), ms); __real_SetWeakTimer(n, on && p ? slotOf(p, S_(n), ms) : p, ms); }
void __real_ClearTimer(iv_timerproc);
void __wrap_ClearTimer(iv_timerproc p) { __real_ClearTimer(on && p ? slotOf(p, NULL, 0) : p); }

// ------------------------------------------------------------------- what the program looks up by name
static iv_handler (*getHandler)();
static iv_handler ourGetHandler() { iv_handler h = getHandler(); return h == handler ? program : h; }
static void (*fullHq)();
static void ourFullHq() { const long long t = us(); fullHq(); rec("C FullUpdateHQ() %.1f ms", (us() - t) / 1000.0); }
static void (*partHq)(int, int, int, int);
static void ourPartHq(int x, int y, int w, int h) { const long long t = us(); partHq(x, y, w, h); rec("C PartialUpdateHQ(%d, %d, %d, %d) %.1f ms", x, y, w, h, (us() - t) / 1000.0); }
static iv_mtinfo * (*touchInfo)();
static iv_mtinfo * ourTouchInfo()
{
    iv_mtinfo * m = touchInfo();
    if (on && m != NULL)
        rec("C GetTouchInfo() = %d %d,%d p%d t%lld | %d %d,%d p%d t%lld", m[0].active, m[0].x, m[0].y, m[0].pressure, m[0].timems, m[1].active, m[1].x, m[1].y, m[1].pressure, m[1].timems);
    return m;
}
void * __wrap_dlsym(void * lib, const char * name)
{
    void * p = __real_dlsym(lib, name);
    if (!on || name == NULL)
        return p;
    rec("C dlsym(%s) %s", name, p ? "is there" : "is not there");
    if (p == NULL)
        return p;
#define LOOK(text, keep, give) if (strcmp(name, text) == 0) { *(void **)(&keep) = p; return (void *)give; }
    LOOK("GetEventHandler", getHandler, ourGetHandler)
    LOOK("FullUpdateHQ", fullHq, ourFullHq)
    LOOK("PartialUpdateHQ", partHq, ourPartHq)
    LOOK("GetTouchInfo", touchInfo, ourTouchInfo)
    LOOK("Dialog3", dialog3, ourDialog3)
    return p;
}
}
