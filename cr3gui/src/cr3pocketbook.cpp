/*
 *  CR3 for PocketBook, port by pkb
 */
#include <ctime>
#include <cmath>
#include <crengine.h>
#include <crgui.h>
#include <cri18n.h>
#include "viewdlg.h"
#include "cr3main.h"
#include "numedit.h"
#include "linksdlg.h"
#include "bmkdlg.h"
#include "mainwnd.h"
#include "selnavig.h"
#include <cr3version.h>
#include <lvxmlutils.h>
#include <crperf.h>
#include "cr3pocketbook.h"
#include <inkview.h>
#include <regex.h>
#ifdef POCKETBOOK_PRO
    #include <inkplatform.h>
    #ifdef POCKETBOOK_PRO_FW5
        #include <inkinternal.h>
    #endif
    #include "web.h"
    #include "ota_update.h"
    #include "pb_busy.h"
#include "pb_kosync.h"
    #include "pb_toc.h"
#endif
#include "opdsbrowser.h"
#include "pb_dict.h"
#include "pb_xdxf.h"
#include "pb_statsview.h"
#include "pb_debug.h"
#include "pb_quotes.h"
#include "pb_fontpick.h"
#include "pb_openwith.h"
#include "pb_filemgr.h"
#include "pb_fileutil.h"
#include "pb_fwlibrary.h"
#include "pb_wifitransfer.h"
#ifdef POCKETBOOK_PRO
#include "pb_appitem.h"
#endif
#ifdef CR3_PAGEDOC
#include "pb_pageview.h"
#include "pb_pdfbook.h"
#include "pb_bookmaker.h"
#include "pb_imageview.h"
#endif
#include "pb_toclist.h"
#include "pb_keyboard.h"
#include "pb_singlecopy.h"
#include "pb_marknames.h"
#include "pb_lightswipe.h"
#include "pb_color.h"
#include "pb_paper.h"
#include "pb_paperpick.h"
#include "pb_vfpguard.h"
#include "pb_linepic.h"
#include "pb_notes.h"
#include "pb_popup.h"
#include "pb_ribbon.h"
#include "pb_returnbar.h"
#include <stdarg.h>
#include <algorithm>
#include <vector>

#ifdef PB_DB_STATE_SUPPORTED
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <bookstate.h>
#endif

#define PB_CR3_TRANSLATE_DELAY 1000

#define PB_DICT_SELECT 0
#define PB_DICT_EXIT 1
#define PB_DICT_GOOGLE 2
#define PB_DICT_WIKIPEDIA 3
#define PB_DICT_ARTICLE_LIST 4
#define PB_DICT_DEACTIVATE 5
#define PB_DICT_SEARCH 6
// buttons in the skin image cr3_dict_tools.png
#define PB_DICT_IMAGE_BUTTONS 6
// toolbar buttons are drawn this much larger than the image, in percent; the title height of
// the skin's dict window limits it (pb740fw5: 90 px image, 144 px title, 135 px buttons)
#define PB_DICT_TOOLBAR_SCALE 150

#define PB_LINE_HEIGHT 30

extern ifont* header_font;
ifont * pbCrFont;
ifont * pbCrFontAA;
int pbCrFontSize = 10;

// The texts of the touch menu, the page number, the name of the chapter and the zoom: in the font of the menus when the reader
// has chosen one (pbApplyMenuFont), in the font of the firmware as always when nothing is chosen. (The owner: the menus got
// smaller letters, and the panel with the page number kept the large ones.)
static bool s_menuFontChosen = false;
static lString8 s_menuFontFace;
static int s_menuFontStyle = 0;
static int s_menuFontSize = 0;

/// the height the panel counts with
static int pbPanelTextSize() { return s_menuFontChosen ? s_menuFontSize : pbCrFontSize; }

static LVFontRef pbPanelTextFont(int size)
{
    return fontMan->GetFont(size, (s_menuFontStyle & 1) ? 700 : 400, (s_menuFontStyle & 2) != 0, css_ff_sans_serif, s_menuFontFace);
}

/// The font of the firmware has one size here: another one is drawn with the font of the menus.
static bool pbPanelTextOfFirmware(int size) { return !s_menuFontChosen && (size <= 0 || size == pbPanelTextSize()); }

/// size: 0, the one of the panel
static int pbPanelTextWidth(const char * text, int size = 0)
{
    if (pbPanelTextOfFirmware(size)) {
        // (the firmware measures with the font set last, whoever has set it)
        SetFont(pbCrFontAA, 0x00000000);
        return StringWidth(text);
    }
    const lString32 t = Utf8ToUnicode(lString8(text));
    return pbPanelTextFont(size > 0 ? size : s_menuFontSize)->getTextWidth(t.c_str(), t.length());
}

#ifdef POCKETBOOK_PRO
iv_mtinfo* (*inkview_GetTouchInfo)(void);    /* Pointer to GetTouchInfo() function. */

typedef struct iv_mtinfo_54_s {
    int active;
    int x;
    int y;
    int pressure;
    int devtype;
    int rsv_2;
    long long timems;
} iv_mtinfo_54;

// Firmware 6.8 has GetTouchInfoI(finger) in place of GetTouchInfo(), which gave all the fingers (a record of a reader,
// dev/probe): the pinch did nothing there. The fingers are put side by side as the old call gave them. How many are on the
// glass comes with EVT_MTSYNC: a finger that is lifted keeps its last place.
static iv_mtinfo * (*inkview_GetTouchInfoI)(unsigned int) = NULL;
static int pbFingers = 0;
static iv_mtinfo * pbTouchInfoByOne()
{
    static iv_mtinfo_54 fingers[2];
    for (int i = 0; i < 2; i++) {
        const iv_mtinfo_54 * one = pbFingers > i ? (const iv_mtinfo_54 *)inkview_GetTouchInfoI(i) : NULL;
        if (one != NULL)
            fingers[i] = *one;
        else
            memset(&fingers[i], 0, sizeof(fingers[i]));
    }
    return (iv_mtinfo *)fingers;
}

#ifdef POCKETBOOK_PRO_FW5
bool gotFrontLightColor = false;
int (*inkview_GetFrontlightColor)(void);       /* Pointer to GetFrontlightColor() function. */
void (*inkview_SetFrontlightColor)(int value); /* Pointer to SetFrontlightColor() function. */
#endif
#endif

typedef struct finger_s {
    lvPoint start;
    lvPoint current;
} finger_t;
finger_t finger1, finger2;

typedef struct fingersDistance_s {
    float start;
    float current;
} fingersDistance_t;
fingersDistance_t fingersDistance;

bool forcePartialBwUpdates;
bool forcePartialUpdates;
bool forceFullUpdates;
bool useDeveloperFeatures;
bool isStandByMode = false;

// The number the firmware gives for a key. A header of the system (linux/input.h, which the SDK brings by hwconfig.h) names the keys
// too, with numbers of its own: in this file KEY_BACK is 158 and KEY_POWER 116, and the reader sends 27 and 1. The power key was taken for
// any other key of the program because of it, and is left to the firmware again.
#ifdef IV_KEY_BACK
#define PB_KEY(name) IV_KEY_##name
#else
#define PB_KEY(name) KEY_##name
#endif

bool ignoreNextTouchRelease = false;
bool isTouchMenuVisible = false;
int TM_lastDragPage = 0;
// ibitmap *screenshot = NULL;
ibitmap *standByImage = NULL;
ibitmap *standByLockImage = NULL;
lString32 pbSkinFileName;
lString32 currentLang;

// The book the program has open is named in a file, so that a start without a book (the item of
// the Applications screen) opens it again: defined with the files of the starts, below.
void pbRememberLastBook(const lString32 & book);
int fw_major;
int fw_minor;
int touchPointing;
static float _pinchFrom = 0;    // how far apart two touches were first, 0: one touch
std::clock_t last_drawTemporaryZoom;

void pbDropCustomSystemTheme();

static const char *def_menutext[9] = {
    "@Goto_page", "@Exit", "@Search",
    "@Bookmarks", "@Menu", "@Rotate",
    "@Dictionary", "@Contents", "@Settings"
};

static const char *def_menuaction[9] = {
    "@KA_goto", "@KA_exit", "@KA_srch",
    "@KA_obmk", "@KA_none", "@KA_rtte",
    "@KA_dict", "@KA_cnts", "@KA_conf"
};

static cr_rotate_angle_t pocketbook_orientations[4] = {
    CR_ROTATE_ANGLE_0, CR_ROTATE_ANGLE_90, CR_ROTATE_ANGLE_270, CR_ROTATE_ANGLE_180
};

static int cr_oriantations[4] = {
    ROTATE0, ROTATE90, ROTATE180, ROTATE270
};

// The code dealing with G-sensor in order to support wrist page turn was taken from
// fbreadr180 (fbreader modification by SciFiFan, JAW, GrayNM, Antuanelli,
// Version 0.11.3
static const int angles_measured[] = { 19, 24, 29, 33, 38, 43, 47, 50, 52, 55, 57 };

// The window of the book is gone: the program is closing itself, and EVT_EXIT has not come yet. A timer due in between leaves
// it alone (main_win still points to where it was).
static bool pbBookWindowGone = false;

static void translate_timer();
static void rotate_timer();
static void paused_rotate_timer();
static void gsensor_timer();

// Auto rotation by the G-sensor ("Rotate" = 360): firmware 6.11 sends no EVT_ORIENTATION to
// CoolReader, so the sensor is read on a timer while the book is on the screen.
#define PB_GSENSOR_POLL_MS 1000
// the orientation of the firmware is already settled: asked more often, one reading is enough
#define PB_GSENSOR_FIRMWARE_POLL_MS 500
#define PB_GSENSOR_IDLE_MS 3000
// sensor value of the axis that points down: about 60 at 90 degrees (see angles_measured)
#define PB_GSENSOR_MIN 35
// Firmware 6.x: ReadGSensor fails (-1, zeros); the orientation the firmware sees comes from
// GetGSensorOrientation. These functions are not in the SDK headers: looked up at start.
static int (*pbGetGSensorOrientation)() = NULL;
static int (*pbIsGSensorEnabled)() = NULL;
static void (*pbSetGSensorEnabled)(int) = NULL;

// Timing of the stages of a screen update, for the log: one "perf:" line of the INFO level per
// event that reached the screen. Written only when crlog.ini turns the log on.
static long long pbPerfNow()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000000 + tv.tv_usec;
}

// Input made while the book was laid out again (the wait icon was on the screen). The firmware
// keeps the taps and the key presses of that time and gives them all when the layout is over:
// a tap repeated in impatience worked several times. A touch or a key press that comes before
// pbStaleInputUntil was made during the layout: it is dropped, with its events up to the release.
static long long pbStaleInputUntil = 0; // moment of pbPerfNow()
static bool pbLayoutWaitEnded = false;  // such a layout ended in the event being handled
static bool pbStaleTouch = false;       // the touch being dropped is not released yet
static int pbStaleKey = -1;             // the key being dropped is not released yet
static int pbStaleDropped = 0;          // events dropped, for the log

static void pbLayoutWaitEnd()
{
    // The page is still to be drawn and sent to the screen in the event being handled;
    // main_handler() sets the exact moment when it is done with that event.
    pbStaleInputUntil = pbPerfNow() + 1500000;
    pbLayoutWaitEnded = true;
}

// A question of the firmware asked by the program on its own (Dialog): the place of the book sent
// by another device, a new version found. The window of the question is the firmware's, and the
// touches go to it until it is answered. When the program draws its screen over the window (the
// program left by the Home key and given another book, a page drawn), the picture of the window is
// gone and the window is still open: the owner could not tap anything in any book until the
// question was asked once more and answered. So the program knows when such a question is open
// and closes it itself when it is about to be drawn over: an answer not given is "no".
static bool pbQuestionOpen = false;
bool pbQuestionIsOpen() { return pbQuestionOpen; }
static long long pbQuestionAt = 0; // moment of pbPerfNow() it was asked
static void (*pbQuestionHandler)(int) = NULL;

static void pbQuestionAnswered(int button)
{
    void (*handler)(int) = pbQuestionHandler;
    CRLog::info("question of the firmware: button %d%s", button, pbQuestionOpen ? "" : ", after it was closed by the program");
    pbQuestionOpen = false;
    pbQuestionHandler = NULL;
    if (handler != NULL)
        handler(button);
}

void pbQuestionClose(const char * why)
{
    if (!pbQuestionOpen)
        return;
    CRLog::info("question of the firmware: closed without an answer, %s", why);
    pbQuestionOpen = false;
    pbQuestionHandler = NULL;
    CloseDialog();
}

void pbQuestion(int icon, const char * title, const char * text, const char * button1, const char * button2,
                void (*handler)(int))
{
    pbQuestionClose("another question is asked");
    pbQuestionOpen = true;
    pbQuestionAt = pbPerfNow();
    pbQuestionHandler = handler;
    CRLog::info("question of the firmware: asked");
    Dialog(icon, title, text, button1, button2, pbQuestionAnswered);
}

static lString32 pbUnmarkName;
static int pbUnmarkPage = -1;

/// the page a bookmark of which is set or deleted now
static int pbPageToMark()
{
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        return PbPageWindow::instance->markPage();
#endif
    return main_win->getDocView()->getCurPage();
}

static void pbUnmarkAnswered(int button)
{
    // (a page turned by a key before the question was on the screen: the answer is not about that page)
    if (button == 1 && pbPageToMark() == pbUnmarkPage)
        executeCommand(PB_CMD_UNSET_BOOKMARK, 0);
}

static void pbUnmarkTimer()
{
    lString32 text(_("The bookmark of this page has a name: \"$1\". Delete it?"));
    text.replaceParam(1, pbUnmarkName);
    pbQuestion(ICON_QUESTION, "CoolReader", UnicodeToUtf8(text).c_str(), _("Yes"), _("No"), pbUnmarkAnswered);
}

void pbAskUnmark(const lString32 & name)
{
    // (a question is closed when the screen is drawn: it waits for the end of the tap)
    pbUnmarkName = name;
    pbUnmarkPage = pbPageToMark();
    SetWeakTimer("PbUnmark", pbUnmarkTimer, 200);
}

void pbQuestion3(int icon, const char * title, const char * text, const char * button1, const char * button2,
                 const char * button3, const char * textOfTwo, void (*handler)(int))
{
    typedef void (*Dialog3Proc)(int, const char *, const char *, const char *, const char *, const char *,
                                void (*)(int));
    static Dialog3Proc dialog3 = NULL;
    static bool looked = false;
    if (!looked) {
        looked = true;
        void * lib = dlopen("libinkview.so", RTLD_LAZY);
        if (lib != NULL)
            *(void **)(&dialog3) = dlsym(lib, "Dialog3");
    }
    if (dialog3 == NULL) {
        pbQuestion(icon, title, textOfTwo, button1, button2, handler);
        return;
    }
    pbQuestionClose("another question is asked");
    pbQuestionOpen = true;
    pbQuestionAt = pbPerfNow();
    pbQuestionHandler = handler;
    CRLog::info("question of the firmware: asked, three buttons");
    dialog3(icon, title, text, button1, button2, button3, pbQuestionAnswered);
}

// true: the input event was made during a layout and is not acted on
static bool pbStaleInput(int type, int par1)
{
    bool fresh = pbPerfNow() >= pbStaleInputUntil;
    bool drop = false;
    switch (type) {
    case EVT_POINTERDOWN:
        pbStaleTouch = !fresh;
        drop = pbStaleTouch;
        break;
    case EVT_POINTERUP:
        drop = pbStaleTouch;
        pbStaleTouch = false;
        break;
    case EVT_POINTERMOVE:
    case EVT_POINTERLONG:
    case EVT_POINTERHOLD:
#ifdef EVT_POINTERDRAG
    case EVT_POINTERDRAG:
#endif
#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
    case EVT_MTSYNC:
#endif
        drop = pbStaleTouch;
        break;
    case EVT_KEYPRESS:
        if (par1 == PB_KEY(POWER))
            return false;
        if (!fresh)
            pbStaleKey = par1;
        else if (pbStaleKey == par1)
            pbStaleKey = -1;
        drop = !fresh;
        break;
    case EVT_KEYREPEAT:
        drop = pbStaleKey == par1;
        break;
    case EVT_KEYRELEASE:
        drop = pbStaleKey == par1;
        if (drop)
            pbStaleKey = -1;
        break;
    default:
        return false;
    }
    if (drop) {
        pbStaleDropped++;
    } else if (pbStaleDropped > 0) {
        CRLog::info("layout: %d input events made during it were dropped", pbStaleDropped);
        pbStaleDropped = 0;
    }
    return drop;
}

struct PbPerf {
    long long draw;     // page image: text layout and drawing
    long long stats;    // reading statistics
    long long battery;  // battery state request
    long long compare;  // search of the changed lines, copy to the front buffer
    long long blit;     // copy to the screen buffer of the firmware
    long long eink;     // FullUpdate, SoftUpdate or PartialUpdate call
    long long start;    // the event came
    long long toScreen; // from the event to the first screen update call
    int updates;        // screen updates made
    int imageReady;     // the page image was there before the page was drawn: 1, 0; -1 no page drawn
    const char * imageWhy; // imageReady 0: what became of the preparation of that page
    const char * mode;  // the last update call
    void reset()
    {
        draw = stats = battery = compare = blit = eink = toScreen = 0;
        updates = 0;
        imageReady = -1;
        imageWhy = "";
        mode = "";
        start = pbPerfNow();
        // the engine counts its own parts of the work while the log is on
        crPerf.on = CRLog::isInfoEnabled();
        crPerf.reset();
    }
};
static PbPerf pbPerf;
static long long pbPerfProcessStart = 0;
// the start of the program, ms after the reader was turned on
static long long pbStartAfterPowerOnMs = 0;
static long long pbPerfLoadStart = 0;
static long long pbPerfFormatStart = 0;
static inline bool pbPerfOn() { return CRLog::isInfoEnabled(); }
// Frequency of the processor, for the log: a device that saves power may run our work at a part
// of its speed. Read from the files of the kernel; 0 and empty strings where they are not there.
static bool pbCpuRead(const char * name, char * buf, int size)
{
    char path[128];
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/%s", name);
    buf[0] = 0;
    FILE * f = fopen(path, "r");
    if (f == NULL)
        return false;
    if (fgets(buf, size, f) == NULL)
        buf[0] = 0;
    fclose(f);
    for (int i = 0; buf[i]; i++)
        if (buf[i] == '\n' || buf[i] == '\r')
            buf[i] = 0;
    return buf[0] != 0;
}

static int pbCpuStartMhz = 0;

// A file that is there while CoolReader runs: found at a start, it tells that the run before
// was cut short (see the check of the book cache in InitDoc)
#define PB_RUN_MARKER STATEPATH"/cr3/running.mark"

// the frequency of the first core now, MHz
static int pbCpuMhz()
{
    char buf[64];
    if (!pbCpuRead("cpu0/cpufreq/scaling_cur_freq", buf, sizeof(buf)))
        return 0;
    return atoi(buf) / 1000;
}

static void pbCpuLog(const char * when)
{
    char governor[64], lo[64], hi[64], online[64];
    pbCpuRead("cpu0/cpufreq/scaling_governor", governor, sizeof(governor));
    pbCpuRead("cpu0/cpufreq/scaling_min_freq", lo, sizeof(lo));
    pbCpuRead("cpu0/cpufreq/scaling_max_freq", hi, sizeof(hi));
    pbCpuRead("online", online, sizeof(online));
    CRLog::info("perf: processor %s: %d MHz now, governor \"%s\", range %d to %d MHz, cores online \"%s\"", when,
                pbCpuMhz(), governor, atoi(lo) / 1000, atoi(hi) / 1000, online);
}

// cover of the book for the power-off logo and the standby screen, see pbCoverMake()
static void pbCoverMake();
static void pbCoverArm();
#ifdef POCKETBOOK_PRO
static void pbInstanceWithdraw();
static void pbInstancePublish();
static void pbTasksToLog(const char * when);
#endif
static void pbCoverForStandBy();
// The moment the program went to the background; 0 while it is on the screen
static long long pbBackgroundAt = 0;
// microseconds as milliseconds, for "%.1f"
#define PB_PERF_MS(us) ((double)(us) / 1000.0)
// Tells the firmware that another book is open now. The home screen shows the list of the last
// opened books of the firmware (system/state/lastopen.txt); the firmware adds a book to it when
// it starts the reader for that book, so a book opened from inside CoolReader (a download from
// a catalog) was missing on the home screen until the library was visited.
// AddLastOpen and FlushLastOpen are looked up at run time: a firmware without them must still
// start the program.
static void pbAddLastOpen(const lString32 & path)
{
    void * lib = dlopen("libinkview.so", RTLD_LAZY);
    if (lib == NULL)
        return;
    void (*addLastOpen)(const char *) = NULL;
    void (*flushLastOpen)() = NULL;
    *(void **)(&addLastOpen) = dlsym(lib, "AddLastOpen");
    *(void **)(&flushLastOpen) = dlsym(lib, "FlushLastOpen");
    if (addLastOpen != NULL) {
        addLastOpen(UnicodeToLocal(path).c_str());
        if (flushLastOpen != NULL)
            flushLastOpen();
    }
    CRLog::info("last opened books of the firmware: AddLastOpen %s, FlushLastOpen %s",
                addLastOpen != NULL ? "called" : "not in libinkview", flushLastOpen != NULL ? "called" : "not in libinkview");
}

// Tells the firmware which book this running program shows now. The firmware keeps the program
// alive when the reader leaves to the home screen and remembers the book it was started for; a
// tap on that book brings the program back to the screen as it is. After a book was opened from
// inside CoolReader (a download from a catalog, the list of the recent books) the program was
// still known by the book of its start: a tap on that book showed the other one, and went on
// showing it until the program was closed (reported from InkPad 4).
// The task functions are looked up at run time, as AddLastOpen is. The log has the book the
// firmware knew before the call and the one it knows after.
static void pbTellTaskBook(const lString32 & path, const lString32 & title)
{
    void * lib = dlopen("libinkview.so", RTLD_LAZY);
    if (lib == NULL)
        return;
    int (*getCurrentTask)() = NULL;
    taskinfo * (*getTaskInfo)(int) = NULL;
    int (*setSubtaskInfo)(int, int, const char *, const char *) = NULL;
    *(void **)(&getCurrentTask) = dlsym(lib, "GetCurrentTask");
    *(void **)(&getTaskInfo) = dlsym(lib, "GetTaskInfo");
    *(void **)(&setSubtaskInfo) = dlsym(lib, "SetSubtaskInfo");
    if (getCurrentTask == NULL || getTaskInfo == NULL || setSubtaskInfo == NULL) {
        CRLog::info("book of the task: the task functions are not in libinkview, the firmware is not told");
        return;
    }
    int task = getCurrentTask();
    taskinfo * info = getTaskInfo(task);
    if (info == NULL || info->nsubtasks < 1 || info->subtasks == NULL) {
        CRLog::info("book of the task: no information of the task %d, the firmware is not told", task);
        return;
    }
    // the program has one subtask
    int subtask = info->subtasks[0].id;
    lString8 was(info->subtasks[0].book != NULL ? info->subtasks[0].book : "");
    lString8 book = UnicodeToLocal(path);
    lString8 name = UnicodeToUtf8(title.empty() ? LVExtractFilename(path) : title);
    int rc = setSubtaskInfo(task, subtask, name.c_str(), book.c_str());
    info = getTaskInfo(task);
    const char * now = (info != NULL && info->nsubtasks >= 1 && info->subtasks != NULL && info->subtasks[0].book != NULL)
                           ? info->subtasks[0].book : "";
    CRLog::info("book of the task %d, subtask %d (of %d): was \"%s\", SetSubtaskInfo(\"%s\", \"%s\") = %d, is \"%s\"",
                task, subtask, info != NULL ? info->nsubtasks : 0, was.c_str(), name.c_str(), book.c_str(), rc, now);
}

// The cache file of a new book is written in the background, in slices: the program does not
// answer a tap while a slice runs. 50 ms of writing and 150 ms of pause take the same share
// of the time as the former 150 and 450, with a third of the longest delay of a tap. (A piece
// that is begun is written whole: ldomDocument::saveChanges.)
#define PB_CACHE_FIRST_MS 1500
#define PB_CACHE_SLICE_MS 50
#define PB_CACHE_PAUSE_MS 150
#ifdef BACKGROUND_CACHE_FILE_CREATION
static void cache_timer();
#endif

int getdir(const char* dir, LVArray<lString32> &files) {
    CRLog::trace("getdir(): Open: %s", dir);

    DIR *dp;
    struct dirent *dirp;
    if( (dp = opendir(dir)) == NULL ) {
        CRLog::trace("getdir(): ERR=%d", errno);
        return errno;
    }

    while( (dirp = readdir(dp)) != NULL ) {
        files.add(lString32(dirp->d_name));
    }
    closedir(dp);

    CRLog::trace("getdir(): OK");
    return 0;
}

#ifdef PB_DB_STATE_SUPPORTED
typedef bsHandle (*bsLoadFuncPtr_t)(char *bookpath);
typedef void (*bsSetPageFuncPtr_t)(bsHandle bstate, int cpage);
typedef void (*bsSetOpenTimeFuncPtr_t)(bsHandle bstate, time_t opentime);
typedef int (*bsSaveCloseFuncPtr_t)(bsHandle bstate);

class CRPocketBookProStateSaver
{
private:
    void *_handle;
    bsLoadFuncPtr_t _bsLoadPtr;
    bsSetPageFuncPtr_t _bsSetCPagePtr;
    bsSetPageFuncPtr_t _bsSetNPagePtr;
    bsSetOpenTimeFuncPtr_t _bsSetOpenTimePtr;
    bsSaveCloseFuncPtr_t _bsClosePtr;
    bsSaveCloseFuncPtr_t _bsSavePtr;
public:
    CRPocketBookProStateSaver() : _handle(NULL), _bsLoadPtr(NULL), _bsSetCPagePtr(NULL),
        _bsSetNPagePtr(NULL), _bsSetOpenTimePtr(NULL), _bsClosePtr(NULL)
    {
        _handle = dlopen("/usr/lib/libbookstate.so", RTLD_LAZY);
        if (_handle)
        {
            _bsLoadPtr = (bsLoadFuncPtr_t)dlsym(_handle, "bsLoad");
            if (_bsLoadPtr)
            {
                _bsSetCPagePtr = (bsSetPageFuncPtr_t)dlsym(_handle, "bsSetCPage");
                if (_bsSetCPagePtr)
                {
                    _bsSetNPagePtr = (bsSetPageFuncPtr_t)dlsym(_handle, "bsSetNPage");
                    if (_bsSetNPagePtr)
                    {
                        _bsSetOpenTimePtr = (bsSetOpenTimeFuncPtr_t)dlsym(_handle, "bsSetOpenTime");
                        if (_bsSetOpenTimePtr) {
                            _bsClosePtr = (bsSaveCloseFuncPtr_t)dlsym(_handle, "bsClose");
                            if (_bsClosePtr)
                                _bsSavePtr = (bsSaveCloseFuncPtr_t)dlsym(_handle, "bsSave");
                        }
                    }
                }
            }
        }
    }

    virtual ~CRPocketBookProStateSaver()
    {
        // not while a thread is inside the library (see saveState)
        if (_handle && !jobBusy())
        {
            dlclose(_handle);
            _handle = NULL;
        }
    }

    /// the thread that tells the library of the firmware the page of a book (saveState) is at work
    static bool threadAtWork() { return jobBusy(); }

    bool isSaveStateSupported()
    {
        return (_bsLoadPtr != NULL && _bsSetCPagePtr != NULL && _bsSetNPagePtr != NULL &&
                _bsSetOpenTimePtr != NULL && _bsClosePtr != NULL);
    }

    // The page of a book for the library of the firmware, with what the call needs: the thread
    // that makes it touches nothing of the program.
    struct Job {
        std::string file;
        int cpage, npages;
        time_t openTime;
        bsLoadFuncPtr_t load;
        bsSetPageFuncPtr_t setCPage, setNPage;
        bsSetOpenTimeFuncPtr_t setOpenTime;
        bsSaveCloseFuncPtr_t save, close;
    };

    // each call of the firmware library is timed: one of them took 5 seconds on an InkPad 4
    static bool runJob(const Job & job, const char * by)
    {
        long long t0 = pbPerfNow();
        bsHandle bs = job.load((char *)job.file.c_str());
        long long tLoad = pbPerfNow();
        if (bs)
        {
            job.setCPage(bs, job.cpage + 1);
            job.setNPage(bs, job.npages);
            job.setOpenTime(bs, job.openTime);
            long long tSet = pbPerfNow();
            bool saved = job.save(bs) != 0;
            long long tSave = pbPerfNow();
            if (saved)
                CRLog::trace("Book(%s) state saved to db successfully", job.file.c_str());
            else
                CRLog::error("Book(%s) state saving to db failed", job.file.c_str());
            job.close(bs);
            if (pbPerfOn())
                CRLog::info("perf: book state of the firmware: bsLoad %.1f ms, page and time set %.1f, bsSave %.1f (%s), "
                            "bsClose %.1f; %s", PB_PERF_MS(tLoad - t0), PB_PERF_MS(tSet - tLoad), PB_PERF_MS(tSave - tSet),
                            saved ? "saved" : "FAILED", PB_PERF_MS(pbPerfNow() - tSave), by);
            return true;
        }
        if (pbPerfOn())
            CRLog::info("perf: book state of the firmware: bsLoad gave nothing in %.1f ms; %s", PB_PERF_MS(tLoad - t0), by);
        return false;
    }

    // one thread at a time; the page told while it is at work waits (the newest one only)
    static pthread_mutex_t & jobLock() { static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; return lock; }
    static bool & jobRunning() { static bool running = false; return running; }
    static Job * & jobWaiting() { static Job * waiting = NULL; return waiting; }

    static bool jobBusy()
    {
        pthread_mutex_lock(&jobLock());
        const bool busy = jobRunning();
        pthread_mutex_unlock(&jobLock());
        return busy;
    }

    static void * jobThread(void * arg)
    {
        Job * job = (Job *)arg;
        while (job != NULL) {
            runJob(*job, "asked by a thread, the program went on");
            delete job;
            pthread_mutex_lock(&jobLock());
            job = jobWaiting();
            jobWaiting() = NULL;
            if (job == NULL)
                jobRunning() = false;
            pthread_mutex_unlock(&jobLock());
        }
        return NULL;
    }

    // The library of the firmware is asked by a thread. Its first call (bsLoad) takes 5 seconds
    // and gives nothing when the firmware does not answer, which on an InkPad 4 is the usual case
    // right after the Home key; the program did nothing else meanwhile. With one copy of the
    // program (pb_singlecopy.h) that was in the way of the next book: a book tapped within those
    // seconds was opened only after them. The thread is given all it needs (Job) and is not waited
    // for; a page told while it is at work is told when it is done. Without a thread the call is
    // made here, as before.
    bool saveState(char *fileName, int cpage, int npages, time_t openTime)
    {
        Job * job = new Job;
        job->openTime = openTime;
        job->file = fileName;
        job->cpage = cpage;
        job->npages = npages;
        job->load = _bsLoadPtr;
        job->setCPage = _bsSetCPagePtr;
        job->setNPage = _bsSetNPagePtr;
        job->setOpenTime = _bsSetOpenTimePtr;
        job->save = _bsSavePtr;
        job->close = _bsClosePtr;
        pthread_mutex_lock(&jobLock());
        if (jobRunning()) {
            delete jobWaiting();
            jobWaiting() = job;
            pthread_mutex_unlock(&jobLock());
            if (pbPerfOn())
                CRLog::info("perf: book state of the firmware: the page waits, the library has not answered the call "
                            "before yet");
            return true;
        }
        jobRunning() = true;
        pthread_mutex_unlock(&jobLock());
        // the signals of the program stay with the thread of the program
        sigset_t all, before;
        sigfillset(&all);
        pthread_sigmask(SIG_BLOCK, &all, &before);
        pthread_t thread;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        const bool started = pthread_create(&thread, &attr, jobThread, job) == 0;
        pthread_attr_destroy(&attr);
        pthread_sigmask(SIG_SETMASK, &before, NULL);
        if (started)
            return true;
        pthread_mutex_lock(&jobLock());
        jobRunning() = false;
        pthread_mutex_unlock(&jobLock());
        const bool done = runJob(*job, "no thread could be started, asked by the program");
        delete job;
        return done;
    }
};
#endif

#ifdef POCKETBOOK_PRO
// The opening time and the page of a book written to the library of the firmware (pb_fwlibrary.h)
// by a thread, one after the other, in the order they were given. libbookstate does it through the
// scanner of the firmware, which gives no answer while it scans the library: the record was lost,
// and the home screen did not show the book as the last one read.
namespace {
struct PbLibraryRecord {
    std::string file, profile;
    long long openTime;
    int page, pages;
};
pthread_mutex_t pbLibraryLock = PTHREAD_MUTEX_INITIALIZER;
std::vector<PbLibraryRecord> pbLibraryQueue;    // under the lock
bool pbLibraryRunning = false;                  // under the lock
// the library did not take the last record (a book it has not scanned yet): told again when the
// book is left, whatever its page is
bool pbLibraryAgain = false;                    // under the lock

void * pbLibraryThread(void *)
{
    for (;;) {
        pthread_mutex_lock(&pbLibraryLock);
        if (pbLibraryQueue.empty()) {
            pbLibraryRunning = false;
            pthread_mutex_unlock(&pbLibraryLock);
            return NULL;
        }
        const PbLibraryRecord r = pbLibraryQueue.front();
        pbLibraryQueue.erase(pbLibraryQueue.begin());
        pthread_mutex_unlock(&pbLibraryLock);
        const long long t = pbPerfNow();
        std::string what;
        const PbFwLibraryResult res = pbFwLibraryBookOpened(PB_FWLIBRARY_DB, r.file, r.profile, r.openTime, r.page,
                                                            r.pages, what);
        pthread_mutex_lock(&pbLibraryLock);
        pbLibraryAgain = res == PB_FWLIB_NO_BOOK || res == PB_FWLIB_ERROR;
        pthread_mutex_unlock(&pbLibraryLock);
        CRLog::info("library of the firmware: the book opened at %lld, page %d of %d, %s%s in %.1f ms", r.openTime,
                    r.page, r.pages, res == PB_FWLIB_WRITTEN ? "written" : res == PB_FWLIB_NO_BOOK
                    ? "not written: the library does not have it yet" : res == PB_FWLIB_NOT_THERE
                    ? "not written: no such database here" : "NOT written: ", what.c_str(), PB_PERF_MS(pbPerfNow() - t));
    }
}

void pbLibraryTell(const PbLibraryRecord & record)
{
    pthread_mutex_lock(&pbLibraryLock);
    pbLibraryQueue.push_back(record);
    const bool start = !pbLibraryRunning;
    pbLibraryRunning = true;
    pthread_mutex_unlock(&pbLibraryLock);
    if (!start)
        return;
    // the signals of the program stay with the thread of the program
    sigset_t all, before;
    sigfillset(&all);
    pthread_sigmask(SIG_BLOCK, &all, &before);
    pthread_t thread;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    const bool started = pthread_create(&thread, &attr, pbLibraryThread, NULL) == 0;
    pthread_attr_destroy(&attr);
    pthread_sigmask(SIG_SETMASK, &before, NULL);
    if (!started)
        pbLibraryThread(NULL);
}

bool pbLibraryBusy()
{
    pthread_mutex_lock(&pbLibraryLock);
    const bool busy = pbLibraryRunning;
    pthread_mutex_unlock(&pbLibraryLock);
    return busy;
}

// At the end of the program the two threads above may still be at work. The objects of the program were taken apart under
// them then: seen in the emulator, an abort after everything was saved. They are waited for, as a rule some
// milliseconds; but the firmware may answer in five seconds or never (see saveState), so not longer than `ms`. False:
// one is still at work.
bool pbThreadsEnded(int ms)
{
    const long long from = pbPerfNow();
    while (pbLibraryBusy() || CRPocketBookProStateSaver::threadAtWork()) {
        if (pbPerfNow() - from >= ms * 1000LL)
            return false;
        usleep(5000);
    }
    return true;
}

bool pbLibraryAsksAgain()
{
    pthread_mutex_lock(&pbLibraryLock);
    const bool again = pbLibraryAgain;
    pthread_mutex_unlock(&pbLibraryLock);
    return again;
}
} // namespace
#endif

// The home screen has not been told of what was written to the library since it read its books
// (pbRefreshHome).
static bool pbHomeStale = false;

class CRPocketBookGlobals
{
private :
    lString32 _fileName;
    int _keepOrientation;
    lString8  _lang;
    lString8  _pbDictionary;
    bool _ready_sent;
    bool createFile(char *fName);
    bool _translateTimer;
    int _saved_page;
#ifdef PB_DB_STATE_SUPPORTED
    CRPocketBookProStateSaver proStateSaver;
#endif /* PB_DB_STATE_SUPPORTED */
public:
    CRPocketBookGlobals(char *fileName);
    lString32 getFileName() { return _fileName ; }
    // another book: its page is told to the firmware whatever the page of the book before was
    void setFileName( lString32 fn) {
        if (fn != _fileName) _saved_page = -1;
        _fileName = fn;
        pbRememberLastBook(fn);
    }
    // the page is told the next time whatever it is: the time the book was opened goes with it
    void forgetToldPage() { _saved_page = -1; }
    int getKeepOrientation() { return _keepOrientation; }
    const char *getLang() { return _lang.c_str(); }
    const char *getDictionary() { return _pbDictionary.c_str(); }
    void saveState(int cpage, int npages);

    virtual ~CRPocketBookGlobals() { }

    void BookReady()
    {
        if (!_ready_sent) {
            ::BookReady((char *)UnicodeToLocal(_fileName).c_str());
            _ready_sent = true;
        }
    }
    void startTranslateTimer()
    {
        SetHardTimer(const_cast<char *>("TranslateTimer"), translate_timer, PB_CR3_TRANSLATE_DELAY);
        _translateTimer = true;
    }
    void killTranslateTimer()
    {
        if (_translateTimer) {
            ClearTimer(translate_timer);
            _translateTimer = false;
        }
    }
    void translateTimerExpired()
    {
        _translateTimer = false;
    }
    bool isTranslateTimerRunning()
    {
        return _translateTimer;
    }
};

CRPocketBookGlobals::CRPocketBookGlobals(char *fileName)
{
    CRLog::trace("CRPocketBookGlobals(%s)", fileName);
    _fileName = lString32(fileName);
    pbRememberLastBook(_fileName);
    _ready_sent = false;
    _translateTimer = false;
    _saved_page = -1;
    iconfig *gc = OpenConfig(const_cast<char *>(GLOBALCONFIGFILE), NULL);
    _lang = ReadString(gc, const_cast<char *>("language"), const_cast<char *>("en"));
    CRLog::trace("language=%s", _lang.c_str());
    if (_lang == "ua")
        _lang = "uk";
    currentLang = lString32(_lang.c_str());
    _keepOrientation = ReadInt(gc, const_cast<char *>("keeporient"), 0);
    _pbDictionary = ReadString(gc, const_cast<char *>("dictionary"), const_cast<char *>(""));
    CloseConfig(gc);
}

bool CRPocketBookGlobals::createFile(char *fName)
{
    lString32 filename(Utf8ToUnicode(fName));
    if ( !LVFileExists(filename) ) {
        lString32 path16 = LVExtractPath( filename );
        if (LVCreateDirectory( path16 )) {
            LVStreamRef stream = LVOpenFileStream( filename.c_str(), LVOM_WRITE );
            if ( stream.isNull() ) {
                CRLog::error("Cannot create file %s", fName);
                return false;
            }
        } else {
            lString8 fn = UnicodeToUtf8(path16.c_str());
            CRLog::error("Cannot create directory %s", fn.c_str());
            return false;
        }
    }
    return true;
}

void CRPocketBookGlobals::saveState(int cpage, int npages)
{
    bool again = false;
#ifdef POCKETBOOK_PRO
    again = pbLibraryAsksAgain();
#endif
    if (cpage != _saved_page || again) {
        _saved_page = cpage;
        lString8 cf = UnicodeToLocal(_fileName);
        long long perfAssoc = pbPerfNow();
        char *af0 = GetAssociatedFile((char *)cf.c_str(), 0);

        if (createFile(af0)) {
            if (npages - cpage < 3 && cpage >= 5) {
                char *afz = GetAssociatedFile((char *)cf.c_str(), 'z');
                createFile(afz);
            }
        }
        if (pbPerfOn())
            CRLog::info("perf: book state of the firmware: associated file %.1f ms", PB_PERF_MS(pbPerfNow() - perfAssoc));
    #ifdef PB_DB_STATE_SUPPORTED
        // A reader with a colour screen: the book database of the firmware is not written. In the
        // logs of a PocketBook 700 Era Color bsSave of libbookstate took 5125 and 5127 ms, the
        // same to a few ms: the firmware waits its own 5 seconds in that call every time (a save
        // takes about 0.35 s on InkPad 4). The library of that firmware does not open after some
        // exits of the program, with the call cut short and with the call waited for alike, and
        // this is the only call into the firmware at the exit that goes wrong there. The cost:
        // the shelf of the firmware does not show the page read in this program. The place
        // itself is kept by the program (.cr3hist).
        if (pbColorScreenFound()) {
            static bool told = false;
            if (!told) {
                told = true;
                CRLog::info("book state of the firmware: not written on a reader with a colour screen, "
                            "libbookstate is not called");
            }
        } else {
            // Never the same second twice: when another book is opened, the one left is told first
            // and the new one right after it, and the new one is the last opened.
            static time_t lastOpenTime = 0;
            const time_t clock = time(0);
            lastOpenTime = clock == lastOpenTime ? clock + 1 : clock;
        #ifdef POCKETBOOK_PRO
            PbLibraryRecord record;
            record.file = UnicodeToUtf8(_fileName).c_str();
            const char * profile = GetCurrentProfile();
            record.profile = profile != NULL ? profile : "";
            record.openTime = (long long)lastOpenTime;
            record.page = cpage + 1;
            record.pages = npages;
            pbLibraryTell(record);
            pbHomeStale = true;
        #endif
            if (proStateSaver.isSaveStateSupported())
                proStateSaver.saveState((char *)cf.c_str(), cpage, npages, lastOpenTime);
        }
    #endif
    }
}

class CRPocketBookGlobals * pbGlobals = NULL;

// A book was opened inside the program (the file manager, a catalog, the recent books): the
// firmware is told at once, as it learns it by itself when it starts the program for a book. Its
// list of the last opened books, and the time and the page in its library: the time went there
// only with the page, half a second after the program had left the screen, when the home screen
// had read its books already.
static void pbTellBookOpened();
#ifdef POCKETBOOK_PRO
static void pbRefreshHomeLater();
#endif

static int keyPressed = -1;
static bool exiting = false;
#ifdef POCKETBOOK_PRO
// "Close book" (pbQuitViaBackground). 0: not asked for. 1: the files of the program are written,
// the firmware is asked to put the program to the background. 2: in the background, the firmware
// is being told the page. 3: all is done, the program ends. From 1 on nothing is written again.
static int pbQuitStage = 0;
static long long pbQuitAt = 0;
#endif


// (one byte more for the end of the text: the keyboards are told KEY_BUFFER_LEN characters, and the zero after a text
// was written into the variable that follows)
char key_buffer[KEY_BUFFER_LEN + 1];

#include <cri18n.h>

// ---- A colour screen, see pb_color.h ----
// The reader has one: the screen canvas of the firmware holds 24 bits a pixel.
static bool pbColorScreen = false;
// The buffers of the screen are 32 bits of colour: a colour screen and "cr3.pocketbook.color"
// not 0. Chosen once at the start, with the depth of the buffers.
static bool pbColorMode = false;
// "cr3.pocketbook.color.order=bgr" (cr3.ini only): the three bytes of a pixel go to the firmware
// as B, G, R. R, G, B is what KOReader writes to the screen of these readers; the format IMAGE_RGB
// of Stretch() and a bitmap of 24 bits are taken to be the same, which nobody of the authors has
// seen on a reader.
static bool pbColorBgr = false;
// Functions of newer firmware, looked up in its library: the SDK the program is built with (4.81)
// has no adjustAreaDefault, and the program must start on firmware that has none of the three.
static void (*inkview_adjustAreaDefault)(unsigned char * data, int scanline, int width, int height) = NULL;
static void (*inkview_FullUpdateHQ)(void) = NULL;
static void (*inkview_PartialUpdateHQ)(int x, int y, int w, int h) = NULL;

bool pbColorScreenFound()
{
    return pbColorScreen;
}

bool pbColorModeOn()
{
    return pbColorMode;
}

// Called once at the start, before the buffers of the screen are made: bpp is their depth on a
// gray screen, the depth to make them with is returned. The line of the log is written on every
// reader: it tells what the firmware of a colour reader gives, which the authors cannot look up.
//
// The only place that turns the colour on. On a gray screen it returns before the settings are
// read: "cr3.pocketbook.color=1" written into cr3.ini by hand, or brought with the settings of a
// colour reader, does nothing there (the word of the owner). Everything else that has to do with
// colour asks pbColorModeOn() or the depth of the buffers chosen here.
// The own NEON code of the screen of the firmware (epdc_neon_* of libhwconfig.so, run by the
// updates of the screen) does not keep the registers d8-d15. KOReader found it and turns its
// compiler off around the screen calls of such a firmware (_hasNeonEpdc in koreader-base,
// ffi/framebuffer_pocketbook.lua); this program keeps the registers out of its code on every
// reader (pb_vfp_reserve.h). Whether this firmware has that code, for the log only: the library
// is looked at when it is loaded already, nothing is loaded or started for it.
static void pbLogNeonEpdc()
{
    if (!pbPerfOn())
        return;
    void * lib = dlopen("libhwconfig.so", RTLD_LAZY | RTLD_NOLOAD);
    if (lib == NULL) {
        CRLog::info("registers: libhwconfig.so is not loaded, its NEON code of the screen is not looked for");
        return;
    }
    const bool found = dlsym(lib, "epdc_neon_0_step") != NULL;
    dlclose(lib);
    CRLog::info("registers: the NEON code of the screen of the firmware that does not keep d8-d15 "
                "(epdc_neon_0_step of libhwconfig.so): %s", found ? "there" : "not there");
}

static int pbColorSetup(CRPropRef props, int bpp)
{
    pbLogNeonEpdc();
    pbColorScreen = false;
    pbColorMode = false;
    icanvas * cv = GetCanvas();
    if (cv == NULL || cv->depth != 24) {
        const char * name = GetDeviceModel();
        CRLog::info("colour: off, a gray screen; model %s, canvas depth %d", name != NULL ? name : "?",
                    cv != NULL ? cv->depth : -1);
        return bpp;
    }
    pbColorScreen = true;
    ibitmap * probe = NewBitmap(1, 1);
    const int bitmapDepth = probe != NULL ? probe->depth : -1;
    free(probe);
    void * lib = dlopen("libinkview.so", RTLD_LAZY);
    if (lib != NULL) {
        *(void **)(&inkview_adjustAreaDefault) = dlsym(lib, "adjustAreaDefault");
        *(void **)(&inkview_FullUpdateHQ) = dlsym(lib, "FullUpdateHQ");
        *(void **)(&inkview_PartialUpdateHQ) = dlsym(lib, "PartialUpdateHQ");
    }
    lString32 order = props->getStringDef(PROP_POCKETBOOK_COLOR_ORDER, "rgb");
    order.lowercase();
    pbColorBgr = (order == U"bgr");
    pbColorMode = props->getIntDef(PROP_POCKETBOOK_COLOR, 1) != 0;
    const char * model = GetDeviceModel();
    const char * firmware = GetSoftwareVersion();
    CRLog::info("colour: %s; model %s, firmware %s, hardware depth %d, canvas %d x %d, scanline %d, "
                "depth %d, bitmap depth %d, adjustAreaDefault %s, FullUpdateHQ %s, PartialUpdateHQ %s, "
                "byte order %s",
                pbColorMode ? "on, the buffers of the screen are 32 bits" : "off in the settings",
                model != NULL ? model : "?", firmware != NULL ? firmware : "?", GetHardwareDepth(),
                cv->width, cv->height, cv->scanline, cv->depth, bitmapDepth,
                inkview_adjustAreaDefault != NULL ? "found" : "not found",
                inkview_FullUpdateHQ != NULL ? "found" : "not found",
                inkview_PartialUpdateHQ != NULL ? "found" : "not found", pbColorBgr ? "B, G, R" : "R, G, B");
    return pbColorMode ? 32 : bpp;
}

static void pbFwPartialUpdateBW(int x, int y, int w, int h);
static void pbFwPartialUpdate(int x, int y, int w, int h);

class CRPocketBookScreen : public CRGUIScreenBase {
private:
    // the frame has been on the screen since the program started or the screen was turned; before
    // that the rows beside an area are not in the front buffer (sendArea)
    bool _frameSent;
    bool _forceSoft;
    bool _update_gray;
    CRGUIWindowBase *m_mainWindow;
    int m_bpp;
    lUInt8 *_buf4bpp;
    // Direct copy to the screen canvas of the firmware, see draw()
    int _directState;            // 0 not checked yet, 1 checked and in use, -1 not usable
    int _directChecks;           // checks passed so far
    unsigned char * _directAddr; // the canvas the checks were made for
    int _directScanline;
    int _directOrientation;
    int _shiftState;             // shiftCanvasUp(): 0 not checked yet, 1 direct, -1 firmware calls
    lvRect _over;                // the window over the page, see setOver()
    bool _besideChanged;         // the update being made has changes beside that window
    bool _wholeNext, _fullNext;  // setOver()
    bool _fullAsked;             // the update being made is the full one of setOver(), whatever the counter says
    // the frame of the program was cleared when it left the screen: see blankFrame()
    bool _frameBlank;
    // A colour screen (m_bpp 32, pb_color.h)
    std::vector<unsigned char> _rgb;    // the area going to the firmware, three bytes a pixel
    bool _areaHasColor;                 // the area of the update being made has colour in it
    bool _panelHasColor;                // the screen shows colour since the last update of a page
    bool _adjustTold;                   // the log has the line about the canvas that is not adjusted
    std::vector<unsigned char> _rawCanvas;  // the canvas as it was drawn, kept while it is adjusted
    unsigned char * _rawAddr;           // ... and the canvas it was taken from
    bool colourUpdate(int top, int rows);
    bool adjustColour(bool keep);
    void restoreCanvas();
    void drawStretch(int x, int y, int w, int h);
    bool directUsable(icanvas * & cv);
    void checkDirect(icanvas * cv, int x, int y, int w, int h);
public:
    static CRPocketBookScreen * instance;
    bool shiftCanvasUp(int dy, int coveredFrom = -1);
protected:
    virtual void update( const lvRect & rc2, bool full );
public:
    virtual void draw(int x, int y, int w, int h);
    void copyOut(int x, int y, int w, int h);
    virtual ~CRPocketBookScreen()
    {
        instance = NULL;
        if (m_bpp == 4)
            delete [] _buf4bpp;
    }

    CRPocketBookScreen( int width, int height, int bpp)
        :  CRGUIScreenBase( width, height, true ), _forceSoft(false), _update_gray(false), m_bpp(bpp)
    {
        instance = this;
        _directState = 0;
        _directChecks = 0;
        _directAddr = NULL;
        _directScanline = 0;
        _directOrientation = -1;
        _shiftState = 0;
        _frameBlank = false;
        _frameSent = false;
        _besideChanged = false;
        _wholeNext = false;
        _fullNext = false;
        _fullAsked = false;
        _areaHasColor = false;
        _panelHasColor = false;
        _adjustTold = false;
        _rawAddr = NULL;
        if (m_bpp == 4) {
            if (width > height)
                _buf4bpp = new lUInt8[ (width + 1)/2 * width ];
            else
                _buf4bpp = new lUInt8[ (height + 1)/2 * height ];
        }
        _canvas = LVRef<LVDrawBuf>( createCanvas( width, height ) );
        if ( !_front.isNull() )
            _front = LVRef<LVDrawBuf>( createCanvas( width, height ) );
    }

    void MakeSnapShot()
    {
        ClearScreen();
        draw(0, 0, _front->GetWidth(), _front->GetHeight());
        PageSnapshot();
        // (the picture was for the firmware; the frame of a program that is off the screen
        // stays cleared)
        if (_frameBlank)
            ClearScreen();
    }
    /// The frame of the program is cleared, in the memory of the firmware only: nothing is sent to
    /// the screen. Called when the program leaves the screen. When the firmware brings the
    /// program back it shows that frame before the program gets a word: with another book to
    /// open (one copy of the program), the page of the book before was on the screen for half a
    /// second or a second (the owner: "I still see the previous book when I open a new one").
    /// A cleared frame is shown in its place. The page is copied anew, whole, by the next
    /// update(): of the same book when the program comes back to it, or of the new one.
    void blankFrame(bool black)
    {
        if (black)
            FillArea(0, 0, ScreenWidth(), ScreenHeight(), 0x00000000);
        else
            ClearScreen();
        _frameBlank = true;
    }
    bool frameBlank() const { return _frameBlank; }
    /// The canvas is the frame now: a page drawn anew under the touch menu, which is drawn over it next.
    void canvasIsFrame()
    {
        _canvas->DrawTo( _front.get(), 0, 0, 0, NULL );
        _updateRect.clear();
    }
    /// The frame sent to the screen last, into the memory of the firmware again, whole; nothing
    /// is sent to the screen. The touch menu is drawn over it (CRPocketBookQuickMenuWindow::DrawAgain).
    void frameAgain()
    {
        ClearScreen();
        draw(0, 0, _front->GetWidth(), _front->GetHeight());
        // A colour screen: the rows are as the program has drawn them, and pale without this.
        // The canvas stays adjusted here: it is the firmware that sends it to the screen, with
        // the menu over it, and the next update of the program draws its rows anew.
        if (colourUpdate(0, _front->GetHeight()))
            adjustColour(false);
        _frameBlank = false;
    }
    bool frameSent() const { return _frameSent; }
    /// A window over the page takes this rectangle, empty: there is none any more. The next flush sends all of the frame,
    /// not the rows that differ from the one before: what was drawn past the program (the touch menu) is still on the
    /// screen beside the window, and the page becomes pale there (draw). When the window goes, with the update that takes
    /// the traces away.
    void setOver(const lvRect & box)
    {
        _over = box;
        if (!box.isEmpty()) {
            // (columns the canvas of the firmware takes: multiples of 4)
            _over.left &= ~3;
            _over.right = (_over.right + 3) & ~3;
        }
        _wholeNext = true;
        _fullNext = box.isEmpty();
    }
    virtual bool setSize( int dx, int dy )
    {
        const bool changed = CRGUIScreenBase::setSize( dx, dy );
        if (changed)
            _frameSent = false;
        return changed;
    }
    /// see pbScreenArea(). The left and the right side stand on multiples of 4 pixels.
    void sendArea(const lvRect & rc, bool fast)
    {
        if (!_frameSent) {
            flush(true);
            return;
        }
        if (_frameBlank) {
            // nothing of the frame is in the memory of the firmware: all of it goes
            invalidateRect(rc);
            flush(false);
            return;
        }
        const int from = pbCanvasBytes(m_bpp, rc.left), size = pbCanvasBytes(m_bpp, rc.width());
        bool changed = false;
        for (int y = rc.top; y < rc.bottom; y++) {
            lUInt8 * front = _front->GetScanLine(y) + from;
            const lUInt8 * canvas = _canvas->GetScanLine(y) + from;
            if (memcmp(front, canvas, size) != 0) {
                memcpy(front, canvas, size);
                changed = true;
            }
        }
        if (!changed)
            return;
        draw(0, rc.top, _front->GetWidth(), rc.height());
        if (fast)
            pbFwPartialUpdateBW(rc.left, rc.top, rc.width(), rc.height());
        else
            pbFwPartialUpdate(rc.left, rc.top, rc.width(), rc.height());
    }
    bool setForceSoftUpdate(bool force)
    {
        bool ret = _forceSoft;
        _forceSoft = force;
        return ret;
    }
    virtual void flush( bool full );
    /// creates compatible canvas of specified size
    virtual LVDrawBuf * createCanvas( int dx, int dy )
    {
        // a colour screen: 32 bits of colour, and the page buffers of the engine follow the depth
        // of the canvas (CRDocViewWindow, LVDocView::createPageImageBuf)
        if (m_bpp == 32)
            return new LVColorDrawBuf( dx, dy, 32 );
        LVDrawBuf * buf = new LVGrayDrawBuf( dx, dy, m_bpp );
        return buf;
    }
    bool isTouchSupported()
    {
        return (QueryTouchpanel() != 0);
    }
};

CRPocketBookScreen * CRPocketBookScreen::instance = NULL;

/// The dots of the screen in an inch, as the firmware tells it (looked up at run time: a firmware without
/// the function must still start the program), else by the number of the dots.
static void pbChargeWatchArm();

static int pbScreenDpi()
{
    static int dpi = 0;
    if (dpi == 0) {
        void * lib = dlopen("libinkview.so", RTLD_LAZY);
        int (*getDpi)() = NULL;
        if (lib != NULL)
            *(void **)(&getDpi) = dlsym(lib, "get_screen_dpi");
        dpi = getDpi != NULL ? getDpi() : 0;
        if (dpi < 100 || dpi > 600)
            dpi = max(ScreenWidth(), ScreenHeight()) >= 1400 ? 300 : max(ScreenWidth(), ScreenHeight()) > 800 ? 212 : 200;
        CRLog::info("screen: %d x %d, %d dots in an inch, %.1f inches", ScreenWidth(), ScreenHeight(), dpi, pbScreenInches());
    }
    return dpi;
}

float pbScreenInches()
{
    const float w = ScreenWidth(), h = ScreenHeight();
    return sqrtf(w * w + h * h) / pbScreenDpi();
}

bool pbLargeScreen()
{
    return pbScreenInches() > 6.5f;
}

static const struct {
    char const *pbAction;
    int commandId;
    int commandParam;
} pbActions[] = {
    { "@KA_none", -1, 0},
    { "@KA_menu", PB_QUICK_MENU, 0},
    { "@KA_prev", DCMD_PAGEUP, 0},
    { "@KA_next", DCMD_PAGEDOWN, 0},
    { "@KA_pr10", PB_CMD_PAGEUP_REPEAT, 10},
    { "@KA_nx10", PB_CMD_PAGEDOWN_REPEAT, 10},
    { "@KA_goto", MCMD_GO_PAGE, 0},
    { "@KA_frst", DCMD_BEGIN, 0},
    { "@KA_last", DCMD_END, 0},
    { "@KA_prse", DCMD_MOVE_BY_CHAPTER, -1},
    { "@KA_nxse", DCMD_MOVE_BY_CHAPTER, 1},
    { "@KA_obmk", MCMD_BOOKMARK_LIST_GO_MODE, 0},
    { "@KA_nbmk", MCMD_BOOKMARK_LIST, 0},
    { "@KA_nnot", MCMD_CITE, 0},
    { "@KA_savp", GCMD_PASS_TO_PARENT, 0},
    { "@KA_onot", MCMD_CITES_LIST, 0},
    { "@KA_olnk", MCMD_GO_LINK, 0},
    { "@KA_blnk", DCMD_LINK_BACK , 0},
    { "@KA_cnts", PB_CMD_CONTENTS, 0},
    { "@KA_lght", PB_CMD_FRONT_LIGHT, 0},
    { "@KA_clca", PB_CMD_CLEAR_CACHE, 0},
    { "@KA_sbmk", PB_CMD_SET_BOOKMARK, 0},
    { "@KA_sbmk", PB_CMD_UNSET_BOOKMARK, 0},
    { "@KA_stby", PB_CMD_ENTER_STANDBY, 0},
    #ifdef POCKETBOOK_PRO
    { "@KA_tmgr", PB_CMD_TASK_MANAGER, 0},
    { "@KA_lock", PB_CMD_LOCK_DEVICE, 0},
    { "@KA_otau", PB_CMD_OTA_UPDATE, 0},
    { "@KA_otad", PB_CMD_OTA_UPDATE_DEV, 0},
    #ifndef POCKETBOOK_PRO_PRO2
    { "@KA_sysp", PB_CMD_SYSTEM_PANEL, 0},
    #endif
    #ifdef POCKETBOOK_PRO_FW5
    { "@KA_ossp", PB_CMD_OPEN_SYSTEM_PANEL, 0},
    { "@KA_tmgr", PB_CMD_FRONT_LIGHT_TOGGLE, 0},
    #endif
    #endif
    { "@KA_stln", PB_CMD_STATUS_LINE, 0},
    { "@KA_fuup", PB_CMD_FULL_UPDATE, 0},
    { "@KA_invd", PB_CMD_INVERT_DISPLAY, 0},
    { "@KA_srch", MCMD_SEARCH, 0},
    { "@KA_dict", MCMD_DICT, 0},
    { "@KA_zmin", DCMD_ZOOM_IN, 0},
    { "@KA_zout", DCMD_ZOOM_OUT, 0},
    { "@KA_hidp", GCMD_PASS_TO_PARENT, 0},
    { "@KA_rtte", PB_CMD_ROTATE, 0},
    { "@KA_mmnu", PB_CMD_MAIN_MENU, 0},
    { "@KA_exit", MCMD_QUIT, 0},
    { "@KA_mp3o", PB_CMD_MP3, 1},
    { "@KA_mp3p", PB_CMD_MP3, 0},
    { "@KA_volp", PB_CMD_VOLUME, 3},
    { "@KA_volm", PB_CMD_VOLUME, -3},
    { "@KA_conf", MCMD_SETTINGS, 0},
    { "@KA_abou", MCMD_ABOUT, 0}
};

static bool pbReturnKey(bool isLong);

// A PDF or a DjVu was opened and its book is being made (pb_bookmaker.h). Nothing is open then: the book window holds the book
// before it, or none, and neither the firmware nor the files of the program are told of it.
static bool pbNothingOpen = false;
// the file that was open before; empty: the program was started for the one that is waited for
static lString32 pbWaitBefore;

class CRPocketBookWindowManager : public CRGUIWindowManager
{
private:
    bool m_incommand;
protected:
    LVHashTable<lString8, int> _pbTable;

    void initPocketBookActionsTable() {
        for (unsigned i = 0; i < sizeof(pbActions)/sizeof(pbActions[0]); i++) {
            _pbTable.set(lString8(pbActions[i].pbAction), i);
        }
    }
public:
    /// translate string by key, return default value if not found
    virtual lString32 translateString( const char * key, const char * defValue )
    {
        CRLog::trace("Translate(%s)", key);
        lString32 res;

        if (key && key[0] == '@') {
            const char * res8 = GetLangText((char *)key);
            res = Utf8ToUnicode( lString8(res8) );
        } else {
            res = Utf8ToUnicode( lString8(defValue) );
        }
        return res;
    }

    static CRPocketBookWindowManager * instance;

    virtual ~CRPocketBookWindowManager()
    {
        instance = NULL;
    }

    void getPocketBookCommand(char *name, int &commandId, int &commandParam)
    {
        int index = _pbTable.get(lString8(name));
        commandId = pbActions[index].commandId;
        commandParam = pbActions[index].commandParam;
        CRLog::trace("getPocketBookCommand(%s), index = %d, commandId = %d, commandParam=%d",
                     name, index, commandId, commandParam);
    }

    int getPocketBookCommandIndex(char *name)
    {
        return _pbTable.get(lString8(name));
    }

    int getPocketBookCommandIndex(int command, int param)
    {
        int ret = 0;
        for( unsigned i=0; i < sizeof(pbActions)/sizeof(pbActions[0]); i++) {
            if( pbActions[i].commandId == command &&
                pbActions[i].commandParam == param) {
                ret = i;
                break;
            }
        }
        return ret;
    }

    CRPocketBookWindowManager(int dx, int dy, int bpp)
        : CRGUIWindowManager(NULL), m_incommand(false), _pbTable(32)
    {
        CRPocketBookScreen * s = new CRPocketBookScreen(dx, dy, bpp);
        _orientation = pocketbook_orientations[GetOrientation()];
        _screen = s;
        _ownScreen = true;
        instance = this;
        initPocketBookActionsTable();
    }

    void restoreOrientation(int storedOrientation)
    {
        if (_orientation != storedOrientation)
            reconfigure(ScreenWidth(), ScreenHeight(), (cr_rotate_angle_t)storedOrientation);
        // Nothing is sent to the screen before the page of the book, or the first sign of a long
        // work (showWaitIcon).
        _screen->getCanvas()->Clear(0xFFFFFF);
    }

    virtual bool nightMode() { return pbNightMode(); }

    // The bar that turns the screens of a list: as high as a finger is wide, by the size of the screen in
    // millimetres. A screen of five inches has a little less. Without a touch screen it is as high as its
    // text: the arrows tell that the keys Left and Right turn the screens.
    virtual int pagingBarHeight()
    {
        if (!_screen->isTouchSupported())
            return pbScaledSize(40);
        return (int)(pbScreenDpi() * (pbScreenInches() < 5.6f ? 7.5f : 9.0f) / 25.4f + 0.5f);
    }

    virtual void drawPagingArrow( LVDrawBuf & buf, const lvRect & rc, bool next, lUInt32 color, lUInt32 back )
    {
        const int size = rc.height() * 85 / 100;
        picDraw(buf, rc, next ? PIC_NEXT : PIC_PREV, size, color, back, size / 14.0f);
    }

    virtual void drawLeaveSign( LVDrawBuf & buf, const lvRect & rc, lUInt32 color, lUInt32 back )
    {
        const int size = rc.height() * 74 / 100;
        picDraw(buf, rc, PIC_NONE, size, color, back, size / 14.0f);
    }

    /// The gesture that turns the pages of a book, when it is on in the settings (Control settings)
    virtual int listSwipe( int dx, int dy )
    {
        const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        if (ax < ScreenWidth() * MIN_PAGE_TURN_SWIPE_WIDTH || ax <= ay)
            return 0;
        if (main_win != NULL && main_win->getProps()->getIntDef(PROP_CTRL_PAGE_TURN_SWIPES, 1) != 1)
            return 0;
        return dx < 0 ? 1 : -1;
    }

    /// A window over the page: four fifths of the screen, larger on a larger one (the owner: a window of
    /// one size would be lost in the middle of twelve inches).
    virtual lvRect getPanelRect()
    {
        lvRect rc = _screen->getRect();
        if (!pbLargeScreen() || main_win == NULL || main_win->getProps()->getIntDef(PROP_POCKETBOOK_MENU_WINDOW, 1) == 0)
            return rc;
        const int dx = rc.width() / 10 & ~3, dy = rc.height() / 10;
        return lvRect(rc.left + dx, rc.top + dy, rc.right - dx, rc.bottom - dy);
    }

    /// 2.7 millimetres on every screen: less is not seen at all (the owner, of three sizes)
    virtual int windowRadius() { return (int)(pbScreenDpi() * 2.7f / 25.4f + 0.5f); }

    virtual void panelShown( const lvRect & box )
    {
        if (CRPocketBookScreen::instance != NULL)
            CRPocketBookScreen::instance->setOver(box);
    }

    /// The sign of a long work (pb_busy.h) in place of the picture of the skin.
    virtual void showWaitIcon( lString32 filename, int progressPercent = -1 )
    {
        CR_UNUSED(filename);
        // the first one of a start, or after a turn of the screen: over an empty page
        if ( !CRPocketBookScreen::instance->frameSent() )
            _screen->getCanvas()->Clear(nightMode() ? 0x000000 : 0xFFFFFF);
        pbBusyShow(progressPercent);
    }

    /// The progress of a loading or of a long search. The sign turns its pages at its own pace.
    virtual void showProgress( lString32 filename, int progressPercent )
    {
        showWaitIcon(filename, progressPercent);
    }

    virtual void beforeDrawing() { pbBusyHide(false); }
    virtual void windowDrawn( const lvRect & rc ) { pbBusyDrawnOver(rc); }

    // runs event loop
    virtual int runEventLoop()
    {
        return 0; // NO EVENT LOOP AVAILABLE
    }

    bool doCommand( int cmd, int params )
    {
        m_incommand = true;
        if ( !onCommand( cmd, params ) )
            return false;
        update( false );
        m_incommand = false;
        return true;
    }

    bool getBatteryStatus(int & percent, bool & charging) {
        long long perfT0 = pbPerfNow();
        charging = IsCharging() > 0; // TODO: find out values returned by the IsCharging() function.
        percent = GetBatteryPower(); // It seems that the GetBatteryPower() returns what needed here
        if (charging)
            pbChargeWatchArm();
        pbPerf.battery += pbPerfNow() - perfT0;
        return true;
    }

    int hasKeyMapping(int key, int flags) {
        // NOTE: orientation related key substitution is performed by inkview
        for ( int i=_windows.length()-1; i>=0; i-- ) {
            if ( _windows[i]->isVisible() ) {
                int cmd, param;
                CRGUIAcceleratorTableRef accTable = _windows[i]->getAccelerators();

                if (!accTable.isNull() && accTable->translate( key, flags, cmd, param ) ) {
                    if (cmd != GCMD_PASS_TO_PARENT )
                        return cmd;
                }
            }
        }
        return -1;
    }
    bool onKeyPressed( int key, int flags )
    {
        CRLog::trace("CRPocketBookWindowManager::onKeyPressed(%d, %d)", key, flags);
        // without a touch screen: Back uses the plate that leads back after a jump, a long Back closes it
        if (key == PB_KEY(BACK) && CRMenu::keysOnly() && pbReturnKey(flags != 0))
            return true;
        if (pbGlobals->isTranslateTimerRunning()) {
            CRGUIAcceleratorTableRef accTable = _accTables.get("dict");
            if (!accTable.isNull()) {
                int cmd, param;
                if (accTable->translate(key, flags, cmd, param)) {
                    switch (cmd) {
                    case PB_CMD_LEFT:
                    case PB_CMD_RIGHT:
                    case PB_CMD_UP:
                    case PB_CMD_DOWN:
                    case MCMD_CANCEL:
                    case MCMD_OK:
                        CRLog::trace("Killing translate timer, cmd = %d", cmd);
                        pbGlobals->killTranslateTimer();
                        if (cmd == MCMD_OK)
                            onCommand(PB_CMD_TRANSLATE, 0);
                        break;
                    default:
                        break;
                    }
                }
            }
        }
        return CRGUIWindowManager::onKeyPressed(key, flags);
    }
#ifdef BACKGROUND_CACHE_FILE_CREATION
    void scheduleCacheSwap(int ms = PB_CACHE_FIRST_MS)
    {
        SetHardTimer(const_cast<char *>("UpdateCacheTimer"), cache_timer, ms);
    }
    void cancelCacheSwap()
    {
        ClearTimer(cache_timer);
    }
    void updateCache();
#endif
    void preparePage();
    void clockTick();
    /// the status line of the page alone is drawn again; false: a command runs, it is to be tried again
    bool statusLineAgain();
};

CRPocketBookWindowManager * CRPocketBookWindowManager::instance = NULL;
V3DocViewWin * main_win = NULL;

#ifdef BACKGROUND_CACHE_FILE_CREATION
void CRPocketBookWindowManager::updateCache()
{
    // not now: a command runs, events wait or another window is on top
    if (m_incommand || !_events.empty() || main_win != getTopVisibleWindow()) {
        scheduleCacheSwap();
        return;
    }
    CRTimerUtil timeout(PB_CACHE_SLICE_MS);
    long long perfT0 = pbPerfNow();
    bool more = CR_TIMEOUT == main_win->getDocView()->updateCache(timeout);
    if (pbPerfOn())
        CRLog::info("perf: cache file slice %.1f ms, %s", PB_PERF_MS(pbPerfNow() - perfT0),
                    more ? "more to write" : "done");
    if (more)
        scheduleCacheSwap(PB_CACHE_PAUSE_MS);
}

static void cache_timer()
{
    CRLog::trace("cache_timer()");
    CRPocketBookWindowManager::instance->updateCache();
}
#endif

// The sign of a long work does not outlive the event the work was made in: a window that was drawn has taken
// it off already, this is for a work that has left no window to draw. Stands in main_handler() and in
// executeCommand(), which the firmware calls through the handlers of its keyboard and menus. (Not after the
// first event, hide is false then: the sign of the loading stays for the layout, which the next one, EVT_SHOW,
// begins with.)
struct PbBusyGuard {
    const bool _hide;
    static int & depth() { static int d = 0; return d; }
    PbBusyGuard(bool hide = true) : _hide(hide) { depth()++; }
    ~PbBusyGuard() { if (--depth() == 0 && _hide) pbBusyHide(true); }
};

void executeCommand(int commandId, int commandParam)
{
    PbBusyGuard busyGuard;
    CRPocketBookWindowManager::instance->onCommand(commandId, commandParam);
    CRPocketBookWindowManager::instance->processPostedEvents();
}

void quickMenuHandler(int choice)
{
    executeCommand(PB_QUICK_MENU_SELECT, choice);
}

void rotateHandler(int angle)
{
    executeCommand(PB_CMD_ROTATE_ANGLE_SET, angle);
}

void pageSelector(int page) {
    executeCommand(MCMD_GO_PAGE_APPLY, page);
}

void searchHandler(char *s)
{
    if (s  && *s)
        executeCommand(MCMD_SEARCH_FINDFIRST, 1);
    else
        executeCommand(GCMD_PASS_TO_PARENT, 0);
}

// A page typed by the reader: of the screens, or of the paper book when its numbers are shown.
static bool pbPaperPagesShown()
{
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        return false;
#endif
    return main_win->getDocView()->publisherPagesShown();
}

void goToPageKeyboardHandler(char *s);

static void pageTyped(int page)
{
    if (pbPaperPagesShown()) {
        LVDocView * view = main_win->getDocView();
        const int found = view->findPublisherPage(lString32::itoa(page));
        CRLog::info("page %d of the paper book is on the screen page %d, which shows \"%s\"", page, found + 1,
                    found < 0 ? "" : UnicodeToUtf8(view->getPublisherPage(found)).c_str());
        // before the first number of the list: the beginning of the book
        page = found < 0 ? 1 : found + 1;
    }
    pageSelector(page);
}

// "Go to page" of a tap zone or of a key opened the page selector of the firmware: a small empty frame that was
// gone at once (a reader, issue 4). The number of a page in the touch menu opened this box, which worked.
// The window under the selector was closed by the first event after the tap, and the page was drawn anew over
// it; the keyboard waits for the end of the tap (CRPocketBookKeyboardWindow). The selector is used no more.
void pbAskPage(int page, bool now)
{
    // (not the text of the search, which has a buffer of its own)
    static char number[16];
    lString32 text = lString32::itoa(page);
    if (pbPaperPagesShown()) {
        // (the keyboard has digits only: a page "xii" is not put into it)
        int digits = 0;
        text = main_win->getDocView()->getPublisherPage(page - 1);
        if (!text.atoi(digits))
            text.clear();
    }
    snprintf(number, sizeof(number), "%s", UnicodeToUtf8(text).c_str());
    if (now)
        OpenKeyboard(const_cast<char *>("@Page"), number, sizeof(number) - 1, KBD_NUMERIC, goToPageKeyboardHandler);
    else
        pbOpenKeyboard("@Page", number, sizeof(number) - 1, goToPageKeyboardHandler, KBD_NUMERIC);
}

void goToPageKeyboardHandler(char *s)
{
    if (s  && *s) {
        int page = 0;
        lString32(s).atoi(page);
        pageTyped(page);
    }
    else {
        executeCommand(GCMD_PASS_TO_PARENT, 0);
    }
}

#if 0 && defined(POCKETBOOK_PRO)
int listTocHandler(int action, int x, int y, int idx, int state)
{
    executeCommand(MCMD_GO_PAGE_APPLY, idx);
    return 0;
}
#endif

int main_handler(int type, int par1, int par2);

// The answer to "Reset the file associations" of the settings: the program is taken out of the
// list of the reader, the settings show the list as it is now, the firmware is told.
static void pbOpenWithResetAnswered(int button)
{
    if (button != 1)
        return;
    const bool done = pbOpenWithReset();
#ifdef POCKETBOOK_PRO
    // the reader as it was before the program: its entry in the list of the Applications screen
    // goes too (put back at the next start of the program, if it is kept)
    pbAppItemRemove();
#endif
    int openWith[PB_OPEN_GROUP_COUNT];
    pbOpenWithStates(openWith);
    if (main_win != NULL)
        for (int g = 0; g < PB_OPEN_GROUP_COUNT; g++)
            main_win->getProps()->setInt(pbOpenWithProp(g), openWith[g]);
    if (done)
        pbOpenWithNotify();
    Message(done ? ICON_INFORMATION : ICON_WARNING, const_cast<char*>("CoolReader"),
            done ? _("CoolReader is taken out of the file associations.")
                 : _("The file associations could not be changed."), 3000);
}

static void pbOpenWithResetAsk()
{
    pbQuestion(ICON_QUESTION, "CoolReader",
               _("Take CoolReader out of the file associations? Books will open in the programs of the "
                 "reader, as before CoolReader was installed."),
               _("Yes"), _("No"), pbOpenWithResetAnswered);
}

static int link_altParm = 0;
void handle_LinksContextMenu(int index)
{
    // index <= 0: the menu was closed without a choice
    if (index > 0) {
        CRPocketBookWindowManager::instance->postCommand(index,
                                                         index == MCMD_GO_LINK ? 0 : link_altParm);
        CRPocketBookWindowManager::instance->processPostedEvents();
    }
    CRPocketBookWindowManager::instance->resetTillUp();
}

void Draw4Bits(LVDrawBuf & src, lUInt8 *dest, int x, int y, int w, int h)
{
    lUInt8 * line = src.GetScanLine(y);
    const int end = x + w;
    int scanline = (w + 1)/2;

    for (int yy = 0; yy < h; yy++) {
        int sx = x;
        for (int xx = 0; xx < scanline; xx++) {
            dest[xx] = line[sx++] & 0xF0;
            if (sx < end)       // (the last pixel of a row of an even width was left black: a line at the right edge)
                dest[xx] |= (line[sx++] >> 4);
        }
        line += src.GetRowSize();
        dest += scanline;
    }
}

// A picture drawn by the engine as a bitmap of the firmware. NewBitmap() gives the bitmap in the
// depth of the reader, 4 or 8 bits of gray on the readers the authors have: the picture is drawn
// into a gray buffer of that depth (grayDepth names another one: the cover for the screen of the
// reader turned off has always been drawn in the depth of the hardware). A bitmap of 24 bits (a
// colour reader may give one: the line "colour:" of the log tells) is filled from a colour
// buffer, three bytes a pixel as for the screen, with the gray of the picture when the colour is
// turned off.
class PbBitmapBuf {
    ibitmap * _bmp;
    LVDrawBuf * _buf;
    PbBitmapBuf(const PbBitmapBuf &);
    PbBitmapBuf & operator=(const PbBitmapBuf &);
public:
    PbBitmapBuf(int w, int h, int grayDepth = 0) : _bmp(NewBitmap(w, h)), _buf(NULL)
    {
        if (_bmp == NULL)
            return;
        if (_bmp->depth == 24)
            _buf = new LVColorDrawBuf(w, h, 32);
        else if (_bmp->depth >= 1 && _bmp->depth <= 8)
            _buf = new LVGrayDrawBuf(w, h, grayDepth >= 1 && grayDepth <= 8 ? grayDepth : _bmp->depth);
        else
            // A depth that is not known here (16, 32): the picture is drawn into a buffer that
            // is not copied, and the bitmap is left white (take()). Its rows were copied from a
            // buffer of a byte a pixel before, two to four times past the end of that buffer.
            _buf = new LVGrayDrawBuf(w, h, 8);
    }
    ~PbBitmapBuf()
    {
        delete _buf;
        // (not taken: a bitmap of the firmware is a block of malloc, as everywhere in this file)
        free(_bmp);
    }
    bool ok() const { return _bmp != NULL; }
    /// what the picture is drawn into
    LVDrawBuf & buf() { return *_buf; }
    /// The bitmap with what was drawn into buf(). The caller owns it.
    ibitmap * take()
    {
        ibitmap * bmp = _bmp;
        _bmp = NULL;
        if (bmp == NULL)
            return NULL;
        if (bmp->depth == 24) {
            if (bmp->scanline < bmp->width * 3) {
                // not three bytes a pixel after all: left white
                memset(bmp->data, 0xFF, (size_t)bmp->height * bmp->scanline);
                return bmp;
            }
            pbColorPack(_buf->GetScanLine(0), _buf->GetRowSize(), bmp->width, bmp->height,
                        bmp->data, bmp->scanline, pbColorBgr);
            if (!pbColorMode) {
                // the colour is turned off: the gray of the picture in the three bytes
                for (int y = 0; y < bmp->height; y++) {
                    unsigned char * px = bmp->data + (size_t)y * bmp->scanline;
                    for (int x = 0; x < bmp->width; x++, px += 3) {
                        // (the order of the bytes does not matter much for a gray: G is the middle one)
                        const unsigned char level = (unsigned char)((px[0] * 54 + px[1] * 150 + px[2] * 52) >> 8);
                        px[0] = px[1] = px[2] = level;
                    }
                }
            }
        } else if (bmp->depth == 4) {
            Draw4Bits(*_buf, bmp->data, 0, 0, bmp->width, bmp->height);
        } else if (bmp->depth >= 1 && bmp->depth <= 8) {
            // Row by row, no more of a row than the buffer and the bitmap both have. (The rows
            // of a bitmap may be longer than those of the buffer; they were copied in one piece
            // before, past the end of the buffer.)
            const int rowBytes = _buf->GetRowSize() < bmp->scanline ? _buf->GetRowSize() : bmp->scanline;
            for (int y = 0; y < bmp->height; y++)
                memcpy(bmp->data + (size_t)y * bmp->scanline, _buf->GetScanLine(y), rowBytes);
        } else {
            CRLog::info("colour: a bitmap of %d bits is left white", bmp->depth);
            memset(bmp->data, 0xFF, (size_t)bmp->height * bmp->scanline);
        }
        return bmp;
    }
};

/// y: the top of a line pbPanelTextSize() high. sharp: black and white alone, for a fast update.
static void pbPanelText(int x, int y, const char * text, bool sharp, int size = 0)
{
    if (pbPanelTextOfFirmware(size)) {
        SetFont(sharp ? pbCrFont : pbCrFontAA, 0x00000000);
        DrawString(x, y, text);
        return;
    }
    LVFontRef font = pbPanelTextFont(size > 0 ? size : s_menuFontSize);
    const lString32 t = Utf8ToUnicode(lString8(text));
    const int w = font->getTextWidth(t.c_str(), t.length()) + 4, h = font->getHeight();
    if (t.empty() || h < 1)
        return;
    PbBitmapBuf bitmap(w, h);
    if (!bitmap.ok())
        return;
    LVDrawBuf & buf = bitmap.buf();
    buf.Clear(0xFFFFFF);
    buf.SetTextColor(0x000000);
    buf.SetBackgroundColor(0xFFFFFF);
    font->DrawTextString(&buf, 2, 0, t.c_str(), t.length(), '?', NULL, false);
    const int bits = buf.GetBitsPerPixel();
    for (int j = 0; sharp && j < h; j++) {
        lUInt8 * row = buf.GetScanLine(j);
        for (int i = 0; i < w; i++)
            if (bits == 32)
                ((lUInt32 *)row)[i] = (((lUInt32 *)row)[i] & 0xFF00) < 0x8000 ? 0x000000 : 0xFFFFFF;
            else if (bits == 4 || bits == 8)
                row[i] = row[i] < 0x80 ? 0x00 : 0xFF;
    }
    ibitmap * picture = bitmap.take();
    // (the middle of the letters is where the firmware puts it)
    DrawBitmap(x - 2, y + pbPanelTextSize() * 6 / 10 - h / 2, picture);
    free(picture);
}

ibitmap* LVImageSourceRef_to_ibitmab(LVImageSourceRef &img) {

    if( !img.isNull() ) {
        PbBitmapBuf bitmap(img->GetWidth(), img->GetHeight());
        if (!bitmap.ok())
            return NULL;
        bitmap.buf().Draw(img, 0, 0, img->GetWidth(), img->GetHeight(), true);
        return bitmap.take();
    }

    return NULL;
}

// The front buffer goes to the screen canvas of the firmware. The firmware call for that,
// Stretch(), takes about 90 ms for a page of 1404 x 1872: twice the time of drawing the text.
// When the canvas has one byte per pixel and the size of the front buffer, its rows are written
// directly. The direct way is taken only after it has given the same bytes as Stretch()
// PB_DIRECT_CHECKS times on this canvas. A canvas of another kind (a color screen, another
// firmware, an orientation the firmware turns itself) or one different byte leaves Stretch().
// "cr3.pocketbook.direct.blit=0" in cr3.ini turns the direct way off.
#define PB_DIRECT_CHECKS 2
// a check counts when the area has at least this many pixels that differ from its first one
#define PB_DIRECT_MIN_DETAIL 2000

// the byte of the canvas for a byte of the front buffer
static inline lUInt8 pbCanvasGray(lUInt8 v, int bpp)
{
    if (bpp == 4) {
        v &= 0xF0;
        return (lUInt8)(v | (v >> 4));
    }
    return v;
}

// The calls of the firmware that show the canvas, each under a watch of the registers d8-d15
// (pb_vfpguard.h): the firmware of a colour reader changes them, the watch puts them back and
// the log tells which call it was.
static void pbFwFullUpdate()
{
    PbVfpGuard guard("FullUpdate");
    FullUpdate();
}

static void pbFwSoftUpdate()
{
    PbVfpGuard guard("SoftUpdate");
    SoftUpdate();
}

static void pbFwPartialUpdate(int x, int y, int w, int h)
{
    PbVfpGuard guard("PartialUpdate");
    PartialUpdate(x, y, w, h);
}

static void pbFwPartialUpdateBW(int x, int y, int w, int h)
{
    PbVfpGuard guard("PartialUpdateBW");
    PartialUpdateBW(x, y, w, h);
}

// (the two below: only after the caller has seen that the firmware has the function)
static void pbFwFullUpdateHQ()
{
    PbVfpGuard guard("FullUpdateHQ");
    inkview_FullUpdateHQ();
}

static void pbFwPartialUpdateHQ(int x, int y, int w, int h)
{
    PbVfpGuard guard("PartialUpdateHQ");
    inkview_PartialUpdateHQ(x, y, w, h);
}

void CRPocketBookScreen::drawStretch(int x, int y, int w, int h)
{
    if (m_bpp == 32) {
        // A colour screen: the area as three bytes a pixel; the firmware brings them to what its
        // canvas holds. (The direct copy and the shift of the canvas are for a canvas of one byte
        // a pixel: directUsable() refuses any other depth of the buffer.)
        if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > _front->GetWidth() || y + h > _front->GetHeight())
            return;
        _rgb.resize((size_t)w * 3 * h);
        pbColorPack(_front->GetScanLine(y) + x * 4, _front->GetRowSize(), w, h, &_rgb[0], w * 3, pbColorBgr);
        PbVfpGuard guard("Stretch of three bytes a pixel");
        Stretch(&_rgb[0], IMAGE_RGB, w, h, w * 3, x, y, w, h, 0);
        return;
    }
    if (m_bpp == 4) {
        Draw4Bits(*_front, _buf4bpp, x, y, w, h);
        PbVfpGuard guard("Stretch of 4 bits of gray");
        Stretch(_buf4bpp, IMAGE_GRAY4, w, h, (w + 1)/2, x, y, w, h, 0);
    } else {
        PbVfpGuard guard("Stretch of gray");
        // (from the column x on: update() gives multiples of four, whole bytes at every depth. It was the first column always,
        // right for the whole rows that were shown this way until a window of its own width was)
        Stretch(_front->GetScanLine(y) + x * m_bpp / 8, m_bpp, w, h, _front->GetRowSize(), x, y, w, h, 0);
    }
}

// The checks of the direct copy and of the canvas shift compare our bytes with those of the
// firmware calls: 130 to 190 ms each, at the first page, at the first page turn and at the first
// touch menu of every start and after every rotation. What they find depends on the firmware and
// on the canvas only, so a check that passed is kept in the settings under a key of both and is
// not made again: firmware version, canvas size and scanline, depth of the page buffer,
// orientation. A check that failed is not kept: it is made again in the next run.
#define PROP_POCKETBOOK_DIRECT_CHECKED "cr3.pocketbook.direct.checked"
#define PB_DIRECT_KEYS_MAX 16
static lString8 pbDirectKey(icanvas * cv, int bpp, int orientation, const char * what)
{
    char buf[160];
    snprintf(buf, sizeof(buf), "%s/%dx%d/%d/%d/%d/%s", GetSoftwareVersion(), cv->width, cv->height, cv->scanline,
             bpp, orientation, what);
    return lString8(buf);
}

static bool pbDirectKnown(const lString8 & key)
{
    if (main_win == NULL)
        return false;
    lString8 all = UnicodeToUtf8(main_win->getProps()->getStringDef(PROP_POCKETBOOK_DIRECT_CHECKED, ""));
    lString8 list, item;
    list << ";" << all << ";";
    item << ";" << key << ";";
    return list.pos(item) >= 0;
}

static void pbDirectRemember(const lString8 & key)
{
    if (main_win == NULL || pbDirectKnown(key))
        return;
    lString8 all = UnicodeToUtf8(main_win->getProps()->getStringDef(PROP_POCKETBOOK_DIRECT_CHECKED, ""));
    // the oldest keys go when the list is long: other firmware versions of the past
    int count = 1;
    for (int i = 0; i < all.length(); i++)
        if (all[i] == ';')
            count++;
    while (count >= PB_DIRECT_KEYS_MAX && !all.empty()) {
        int p = all.pos(";");
        all = p >= 0 ? all.substr(p + 1) : lString8::empty_str;
        count--;
    }
    if (!all.empty())
        all += ";";
    all += key;
    main_win->getProps()->setString(PROP_POCKETBOOK_DIRECT_CHECKED, Utf8ToUnicode(all));
}

// true when the canvas can take the rows of the front buffer as they are
bool CRPocketBookScreen::directUsable(icanvas * & cv)
{
    if (m_bpp != 4 && m_bpp != 8)
        return false;
    if (main_win == NULL || main_win->getProps()->getIntDef(PROP_POCKETBOOK_DIRECT_BLIT, 1) == 0)
        return false;
    cv = GetCanvas();
    if (cv == NULL || cv->addr == NULL || cv->depth != 8 || cv->width != _front->GetWidth() ||
            cv->height != _front->GetHeight() || cv->scanline < cv->width)
        return false;
    int orientation = GetOrientation();
    if (cv->addr != _directAddr || cv->scanline != _directScanline || orientation != _directOrientation) {
        // another canvas: checked again
        if (_directAddr != NULL)
            CRLog::info("direct blit: the canvas changed, it is checked again");
        _directAddr = cv->addr;
        _directScanline = cv->scanline;
        _directOrientation = orientation;
        _directState = 0;
        _directChecks = 0;
        _shiftState = 0;
        if (pbDirectKnown(pbDirectKey(cv, m_bpp, orientation, "blit"))) {
            _directState = 1;
            if (pbDirectKnown(pbDirectKey(cv, m_bpp, orientation, "shift")))
                _shiftState = 1;
            CRLog::info("direct blit on%s: checked on this firmware and canvas in an earlier run (buffer %d bpp, "
                        "canvas %d x %d, scanline %d, orientation %d)", _shiftState == 1 ? ", canvas shift on" : "",
                        m_bpp, cv->width, cv->height, cv->scanline, orientation);
        }
    }
    return true;
}

// Moves the picture on the canvas dy rows up, as BitmapFromScreen() + DrawBitmap() do for the
// touch menu: those two take 90 ms on 1404 x 1872. Done on the canvas directly once the direct
// copy of the page is in use and the firmware calls have given the same bytes on this canvas.
// Returns false when the caller has to use the firmware calls.
// coveredFrom: the moved rows from this one on are drawn over by the caller at once (the bottom
// part of the touch menu); they are not compared with the result of the firmware calls.
bool CRPocketBookScreen::shiftCanvasUp(int dy, int coveredFrom)
{
    icanvas * cv = NULL;
    if (!directUsable(cv) || _directState != 1 || _shiftState < 0 || dy <= 0 || dy >= cv->height)
        return false;
    int rows = cv->height - dy;
    if (coveredFrom < 0 || coveredFrom > rows)
        coveredFrom = rows;
    if (_shiftState == 1) {
        for (int yy = 0; yy < rows; yy++)
            memcpy(cv->addr + yy * cv->scanline, cv->addr + (yy + dy) * cv->scanline, cv->width);
        return true;
    }
    // not checked yet: the firmware makes the shift, its result is compared with the rows before it
    unsigned char * before = (unsigned char *)malloc(cv->width * cv->height);
    if (before == NULL)
        return false;
    int detail = 0;
    for (int yy = 0; yy < cv->height; yy++) {
        const unsigned char * row = cv->addr + yy * cv->scanline;
        memcpy(before + yy * cv->width, row, cv->width);
        for (int i = 0; i < cv->width; i++)
            if (row[i] != before[0])
                detail++;
    }
    ibitmap * bkg = BitmapFromScreen(0, dy, cv->width, rows);
    DrawBitmap(0, 0, bkg);
    free(bkg);
    bool same = true;
    // where the firmware calls gave other bytes, for the log: the first place and how many
    int diffRow = -1, diffCol = -1, diffWant = 0, diffGot = 0, diffBytes = 0, diffRows = 0, coveredRows = 0;
    int levelBytes = 0;
    for (int yy = 0; yy < cv->height; yy++) {
        // the rows moved up, the last dy rows stay as they were
        const unsigned char * expected = before + (yy < rows ? yy + dy : yy) * cv->width;
        const unsigned char * got = cv->addr + yy * cv->scanline;
        if (memcmp(got, expected, cv->width) == 0)
            continue;
        // The firmware calls go through a bitmap of the 16 grey levels of the screen and give
        // every byte with its high half repeated (bb for b2, ff for f6: InkPad 4, 2026-11-12).
        // The place of the pixel is what is checked here; a byte of the same level is the same
        // pixel on the screen, and the rows copied on the canvas keep their own bytes.
        bool rowDiffers = false;
        for (int i = 0; i < cv->width; i++) {
            if (got[i] == expected[i])
                continue;
            if (got[i] == ((expected[i] & 0xF0) | (expected[i] >> 4))) {
                levelBytes++;
                continue;
            }
            rowDiffers = true;
            break;
        }
        if (!rowDiffers)
            continue;
        if (yy >= coveredFrom && yy < rows) {
            coveredRows++;
            continue;
        }
        same = false;
        diffRows++;
        for (int i = 0; i < cv->width; i++) {
            if (got[i] == expected[i] || got[i] == ((expected[i] & 0xF0) | (expected[i] >> 4)))
                continue;
            if (diffBytes++ == 0) {
                diffRow = yy;
                diffCol = i;
                diffWant = expected[i];
                diffGot = got[i];
            }
        }
    }
    free(before);
    if (!same) {
        _shiftState = -1;
        CRLog::info("canvas shift off: the firmware calls give other bytes: %d bytes in %d rows of %d x %d, shift %d, "
                    "the first at row %d column %d: %02x for %02x; %d more rows differ from row %d on, drawn over",
                    diffBytes, diffRows, cv->width, cv->height, dy, diffRow, diffCol, diffGot, diffWant,
                    coveredRows, coveredFrom);
    } else if (detail >= PB_DIRECT_MIN_DETAIL) {
        _shiftState = 1;
        pbDirectRemember(pbDirectKey(cv, m_bpp, _directOrientation, "shift"));
        CRLog::info("canvas shift on: checked on canvas %d x %d (%d bytes differ by the grey level of the screen "
                    "only; %d rows from row %d on differ, they are drawn over)", cv->width, cv->height, levelBytes,
                    coveredRows, coveredFrom);
    }
    return true;
}

// compares what Stretch() has put on the canvas with the bytes the direct way would write
void CRPocketBookScreen::checkDirect(icanvas * cv, int x, int y, int w, int h)
{
    // (the last column is not compared: one pixel of a row says nothing of the way the rows are laid out)
    int cols = w - 1;
    if (cols <= 0 || h <= 0)
        return;
    lUInt8 first = _front->GetScanLine(y)[x];
    int detail = 0;
    for (int yy = y; yy < y + h; yy++) {
        const lUInt8 * src = _front->GetScanLine(yy) + x;
        const unsigned char * dst = cv->addr + yy * cv->scanline + x;
        for (int i = 0; i < cols; i++) {
            if (src[i] != first)
                detail++;
            if (dst[i] != pbCanvasGray(src[i], m_bpp)) {
                _directState = -1;
                CRLog::info("direct blit off: the canvas has %d at %d,%d where %d was expected (buffer %d bpp, "
                            "canvas %d x %d, scanline %d)", dst[i], x + i, yy, pbCanvasGray(src[i], m_bpp), m_bpp,
                            cv->width, cv->height, cv->scanline);
                return;
            }
        }
    }
    if (detail >= PB_DIRECT_MIN_DETAIL && ++_directChecks >= PB_DIRECT_CHECKS) {
        _directState = 1;
        pbDirectRemember(pbDirectKey(cv, m_bpp, _directOrientation, "blit"));
        CRLog::info("direct blit on: %d checks passed (buffer %d bpp, canvas %d x %d, scanline %d, orientation %d)",
                    _directChecks, m_bpp, cv->width, cv->height, cv->scanline, _directOrientation);
    }
}

/// An area of the frame into the canvas of the firmware. The page beside a window over it is pale there, as under the
/// touch menu and by the same call of the firmware (the owner); the frame of the program keeps the page as it is.
void CRPocketBookScreen::draw(int x, int y, int w, int h)
{
    copyOut(x, y, w, h);
    if (_over.isEmpty() || !fontAntiAliasingActivated())
        return;
    const int W = _front->GetWidth(), H = _front->GetHeight();
    const lvRect beside[4] = { lvRect(0, 0, W, _over.top), lvRect(0, _over.top, _over.left, _over.bottom),
                               lvRect(_over.right, _over.top, W, _over.bottom), lvRect(0, _over.bottom, W, H) };
    for (int i = 0; i < 4; i++) {
        lvRect rc = beside[i];
        if (rc.intersect(lvRect(x, y, x + w, y + h)) && !rc.isEmpty())
            DimArea(rc.left, rc.top, rc.width(), rc.height(), pbNightMode() ? 0x00000000 : 0x00FFFFFF);
    }
}

void CRPocketBookScreen::copyOut(int x, int y, int w, int h)
{
    icanvas * cv = NULL;
    if (!directUsable(cv) || _directState < 0 || x < 0 || y < 0 || w <= 0 || h <= 0 ||
            x + w > _front->GetWidth() || y + h > _front->GetHeight()) {
        drawStretch(x, y, w, h);
        return;
    }
    if (_directState == 0) {
        // not checked yet: the firmware draws, its bytes are compared with the direct ones
        drawStretch(x, y, w, h);
        checkDirect(cv, x, y, w, h);
        return;
    }
    for (int yy = y; yy < y + h; yy++) {
        const lUInt8 * src = _front->GetScanLine(yy) + x;
        unsigned char * dst = cv->addr + yy * cv->scanline + x;
        if (m_bpp == 8) {
            memcpy(dst, src, w);
        } else {
            for (int i = 0; i < w; i++) {
                lUInt8 v = src[i] & 0xF0;
                dst[i] = (unsigned char)(v | (v >> 4));
            }
        }
    }
}

// The page after the one being read is drawn ahead (LVDocView::preparePageImage), so that a page
// turn only has to show it: the text of a page takes most of the time a page turn is handled.
//  - It is drawn after a pause without taps and key presses, PB_PAGE_PREPARE_MS after the page
//    has gone to the screen: the screen is being updated at that time anyway. A tap or a key
//    press starts the pause anew.
//  - A reader who leafs through the book gets no pages drawn that are not read: when the page
//    before was on the screen for less than PB_PAGE_LEAFING_US, the pause is
//    PB_PAGE_PREPARE_LEAFING_MS, longer than the time between such page turns.
//  - The page is the next one in the direction of the last page turn.
//  - Nothing is drawn while a menu or another window is over the book, in the standby mode and
//    while CoolReader is not on the screen. The book is never laid out for it.
// Display settings, "Prepare next page" (cr3.pocketbook.page.prepare), turns it off.
#define PB_PAGE_PREPARE_MS 400
#define PB_PAGE_PREPARE_LEAFING_MS 1500
#define PB_PAGE_LEAFING_US 1000000
static bool pbPagePrepareWanted = false;
static int pbPagePrepareDelay = PB_PAGE_PREPARE_MS;
static int pbPagePrepareDir = 1;      // 1 the next page, -1 the previous one
static int pbPageShownNumber = -1;    // the page on the screen
static long long pbPageShownAt = 0;   // moment of pbPerfNow() it went there
// What became of the page that was to be prepared, for the log: a line of an event that had
// to draw its page says why the image was not there. Constant strings, compared by address.
static const char * const PB_PREPARE_NONE = "not asked for";
static const char * const PB_PREPARE_OFF = "turned off in the settings";
static const char * const PB_PREPARE_WAITING = "the pause without input was not over";
static const char * const PB_PREPARE_COVERED = "a window or the menu was over the book";
static const char * const PB_PREPARE_LEFT = "the program left the screen or went to standby";
static const char * const PB_PREPARE_DONE = "prepared, then dropped: the page, the selection, a bookmark or the settings changed";
static const char * pbPagePrepareState = PB_PREPARE_NONE;

static void page_prepare_timer()
{
    if (!pbBookWindowGone && CRPocketBookWindowManager::instance != NULL)
        CRPocketBookWindowManager::instance->preparePage();
}

// starts the pause, or starts it anew
static void pbPagePrepareArm()
{
    if (pbPagePrepareWanted)
        SetHardTimer(const_cast<char *>("PagePrepare"), page_prepare_timer, pbPagePrepareDelay);
}

static void pbPagePrepareCancel()
{
    if (pbPagePrepareWanted) {
        pbPagePrepareWanted = false;
        pbPagePrepareState = PB_PREPARE_LEFT;
        ClearTimer(page_prepare_timer);
    }
}

// A page of the book has gone to the screen
static void pbPageShown()
{
    if (main_win == NULL || isStandByMode)
        return;
#ifdef POCKETBOOK_PRO
    // the position sync: the time of the last page turned
    PbKosync::instance().pageShown(main_win->getDocView()->getCurPage());
#endif
    bool on = main_win->getProps()->getIntDef(PROP_POCKETBOOK_PAGE_PREPARE, 1) != 0;
    // once, and when the setting is changed: what the log lines below are about
    static int logged = -1;
    if (logged != (on ? 1 : 0) && pbPerfOn()) {
        logged = on ? 1 : 0;
        CRLog::info("page prepare: %s; the pause without input is %d ms, %d ms when the page before was shown for less "
                    "than %d ms", on ? "on" : "off", PB_PAGE_PREPARE_MS, PB_PAGE_PREPARE_LEAFING_MS,
                    PB_PAGE_LEAFING_US / 1000);
    }
    if (!on) {
        pbPagePrepareState = PB_PREPARE_OFF;
        return;
    }
    int page = main_win->getDocView()->getCurPage();
    long long now = pbPerfNow();
    if (page != pbPageShownNumber) {
        bool leafing = pbPageShownAt != 0 && now - pbPageShownAt < PB_PAGE_LEAFING_US;
        pbPagePrepareDelay = leafing ? PB_PAGE_PREPARE_LEAFING_MS : PB_PAGE_PREPARE_MS;
        pbPagePrepareDir = page == pbPageShownNumber - 1 ? -1 : 1;
        pbPageShownNumber = page;
        pbPageShownAt = now;
        // every 20 pages turned: what the reading holds
        static int turns = 0;
        if (++turns % 20 == 0)
            pbLogStep("20 pages turned");
    }
    pbPagePrepareWanted = true;
    pbPagePrepareState = PB_PREPARE_WAITING;
    pbPagePrepareArm();
}

void CRPocketBookWindowManager::preparePage()
{
    if (!pbPagePrepareWanted || main_win == NULL)
        return;
    // a command runs or events wait: a moment later
    if (m_incommand || !_events.empty()) {
        pbPagePrepareArm();
        return;
    }
    pbPagePrepareWanted = false;
    // a window or the touch menu is over the book: the page is shown again when it is closed,
    // and the pause starts then
    if (isStandByMode || isTouchMenuVisible || main_win != getTopVisibleWindow()) {
        pbPagePrepareState = isStandByMode ? PB_PREPARE_LEFT : PB_PREPARE_COVERED;
        if (pbPerfOn())
            CRLog::info("perf: page %d not prepared: %s", pbPageShownNumber + 1 + pbPagePrepareDir, pbPagePrepareState);
        return;
    }
    long long perfT0 = pbPerfNow();
    // the engine names the reason of a refusal with a constant string
    const char * reason = "";
    bool done = main_win->getDocView()->preparePageImage(pbPagePrepareDir, &reason);
    pbPagePrepareState = done ? PB_PREPARE_DONE : reason;
    if (pbPerfOn())
        CRLog::info("perf: page %d %s%s in %.1f ms, %d ms after the page before was shown (pause %d ms)",
                    pbPageShownNumber + 1 + pbPagePrepareDir, done ? "prepared ahead" : "not prepared: ",
                    done ? "" : reason, PB_PERF_MS(pbPerfNow() - perfT0),
                    (int)((perfT0 - pbPageShownAt) / 1000), pbPagePrepareDelay);
}

// The clock of the status line while a page is read without input. A page went to the screen
// with the time of that moment and kept it until the next page turn: a page read for ten minutes
// showed a time ten minutes old (testers). The status line is now drawn again when the minute
// changes:
//  - A hard timer, set for the start of the next minute. A weak one waits for the next event
//    while the device sleeps between the events, which it does with a page on the screen.
//  - The window on the screen is drawn again. The engine draws the page of a book anew because
//    its clock is another one (LVDocView::getPageImage, the stamp of the header); the pages of a
//    PDF or a DjVu draw their status line at every drawing. Only the rows that changed go to the
//    screen, by a partial update that is not counted towards the full one
//    (CRPocketBookScreen::update). The page is not taken as shown again (statistics, the page
//    prepared ahead).
//  - Nothing is drawn and the timer is not set again in the standby mode, in the background,
//    while the device is locked (get_keylock of the firmware, looked up at run time: a firmware
//    without it must still start the program) and PB_CLOCK_IDLE_MIN minutes after the last
//    input: a device left with a page open does not wake up every minute for hours. An input,
//    or the return to the screen, sets the timer again.
//  - With a window or the menu over the page, or while a command runs, nothing is drawn, and
//    the timer goes on.
// The original program had such an update for one day in March 2015 (statusUpdateThread: a weak
// timer, the whole page laid out and drawn), then turned off as "not working fine".
#define PB_CLOCK_IDLE_MIN 30
static bool pbClockTick = false;      // the window is being drawn again for the clock alone
static long long pbClockDue = 0;      // moment of pbPerfNow() the timer is set for; 0: not set
static long long pbClockInputAt = 0;  // moment of the last input
static void pbClockArm(bool input);

// 1 the device is locked, 0 it is not, -1 the firmware does not tell
static int pbKeyLocked()
{
    static int (*getKeylock)() = NULL;
    static bool looked = false;
    if (!looked) {
        looked = true;
        void * lib = dlopen("libinkview.so", RTLD_LAZY);
        if (lib != NULL)
            *(void **)(&getKeylock) = dlsym(lib, "get_keylock");
    }
    return getKeylock == NULL ? -1 : (getKeylock() != 0 ? 1 : 0);
}

// True when the status line of the settings has a clock
static bool pbClockWanted()
{
    if (main_win == NULL)
        return false;
    CRPropRef props = main_win->getProps();
    // The status line of the PocketBook settings: 0 at the top, 1 at the bottom, 2 off
    // (LVDocView::setStatusMode). 0 was taken for "off" here, so with the status line at the top
    // (the setting of the owner) the timer of the clock was never set: seen on his reader, the
    // clock stood still, and the log had no line of the clock at all.
    return props->getIntDef(PROP_STATUS_LINE, 0) != 2 && props->getBoolDef(PROP_SHOW_TIME, false);
}

// A dialog or a menu of the firmware is on the screen. Some are opened over the page without a
// window of ours under them (the page selector, the menu of a link): the page is the top window
// then, and its status line drawn for the clock would go over them. The firmware gives the events
// to the handler of its dialog while it is open: another handler than ours tells it
// (GetEventHandler, looked up at run time as get_keylock is).
static bool pbFirmwareDialogOn()
{
    typedef iv_handler (*GetHandlerFn)();
    static GetHandlerFn getHandler = NULL;
    static bool looked = false;
    if (!looked) {
        looked = true;
        void * lib = dlopen("libinkview.so", RTLD_LAZY);
        if (lib != NULL)
            *(void **)(&getHandler) = dlsym(lib, "GetEventHandler");
    }
    return getHandler != NULL && getHandler() != main_handler;
}

// A finger that stands on its place is a long tap, also when the firmware does not say so. With two touches on the glass, the
// finger and the palm beside it, no EVT_POINTERLONG comes (a record of a reader, dev/probe: the finger stood for 2.6 s and the
// dictionary did not open); with one it comes after three quarters of a second.
#define PB_LONG_TAP_MS 900
static struct { bool down, given, sending; int x, y; float apart; } pbHeld = { false, false, false, 0, 0, 0 };

static void pbLongTapTimer()
{
    if (!pbHeld.down || pbBookWindowGone || pbFirmwareDialogOn())
        return;
    pbHeld.down = false;
    CRLog::info("a long tap the firmware has not told of");
    // (said before it is handled: another touch may come from inside of that)
    pbHeld.given = pbHeld.sending = true;
    main_handler(EVT_POINTERLONG, pbHeld.x, pbHeld.y);
}

// true: the event is the long tap that was given already
static bool pbLongTapInput(int type, int x, int y)
{
    bool over = false;
    switch (type) {
    case EVT_POINTERDOWN:
        pbHeld.down = true;
        pbHeld.given = false;
        pbHeld.x = x;
        pbHeld.y = y;
        pbHeld.apart = 0;
        SetHardTimer("PbLongTap", pbLongTapTimer, PB_LONG_TAP_MS);
        return false;
    case EVT_POINTERLONG:
        if (pbHeld.sending) {
            pbHeld.sending = false;
            return false;
        }
        if (pbHeld.given)
            return true;
        over = true;
        break;
    case EVT_POINTERUP:
        over = true;
        break;
    case EVT_POINTERMOVE:
#ifdef EVT_POINTERDRAG
    case EVT_POINTERDRAG:
#endif
        over = abs(x - pbHeld.x) + abs(y - pbHeld.y) >= pbPinchMoves();
        break;
#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
    case EVT_MTSYNC: {
        int x1, y1, x2, y2;
        if (pbHeld.down && pbTwoFingersAt(x1, y1, x2, y2)) {
            const float apart = sqrtf((float)(x2 - x1) * (x2 - x1) + (float)(y2 - y1) * (y2 - y1));
            if (pbHeld.apart <= 0)
                pbHeld.apart = apart;
            over = fabsf(apart - pbHeld.apart) >= pbPinchMoves();
        }
        break;
    }
#endif
    }
    if (over && pbHeld.down) {
        pbHeld.down = false;
        ClearTimer(pbLongTapTimer);
    }
    return false;
}

// The window whose status line shows the clock now: the page of the book or the pages of a PDF
// or a DjVu, with nothing over it; NULL otherwise. shows: or the battery (PGHDR_BATTERY).
static bool pbPlaceOf(const char * name, int * x, int * y, char * names, int size)
{
    CRGUIWindow * top = CRPocketBookWindowManager::instance == NULL ? NULL : CRPocketBookWindowManager::instance->getTopVisibleWindow();
    lvRect rc;
    lString32 all;
    const bool found = top != NULL && top->placeOf(Utf8ToUnicode(lString8(name)), rc, all);
    *x = (rc.left + rc.right) / 2;
    *y = (rc.top + rc.bottom) / 2;
    snprintf(names, size, "%s", UnicodeToUtf8(all).c_str());
    return found;
}

static CRGUIWindow * pbClockWindow(int shows = PGHDR_CLOCK)
{
    if (main_win == NULL || CRPocketBookWindowManager::instance == NULL || isTouchMenuVisible || pbFirmwareDialogOn())
        return NULL;
    CRGUIWindow * top = CRPocketBookWindowManager::instance->getTopVisibleWindow();
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL && top == PbPageWindow::instance)
        return PbPageWindow::instance->showsInHead(shows) ? top : NULL;
#endif
    LVDocView * view = main_win->getDocView();
    if (top == main_win && view->getPageheaderPosition() != 0 && (view->getPageHeaderInfo() & shows) != 0)
        return top;
    return NULL;
}

static void pbClockTimer()
{
    pbClockDue = 0;
    if (!exiting && !pbBookWindowGone && CRPocketBookWindowManager::instance != NULL)
        CRPocketBookWindowManager::instance->clockTick();
}

// Sets the timer for the start of the next minute, unless it is set. input: the reader has
// touched the device or the program has come to the screen; the minutes are counted from now.
static void pbClockArm(bool input)
{
    long long now = pbPerfNow();
    if (input)
        pbClockInputAt = now;
    // a timer five seconds late is taken for lost
    if (pbClockDue != 0 && now >= pbClockDue - 61000000LL && now < pbClockDue + 5000000LL)
        return;
    pbClockDue = 0;
    if (exiting || pbBookWindowGone || isStandByMode || pbBackgroundAt != 0 || !pbClockWanted())
        return;
    // the seconds of the minute are the same in every time zone
    int ms = 60200 - (int)((now / 1000) % 60000);
    pbClockDue = now + (long long)ms * 1000;
    SetHardTimer(const_cast<char *>("ClockMinute"), pbClockTimer, ms);
}

static void pbClockCancel()
{
    if (pbClockDue != 0) {
        pbClockDue = 0;
        ClearTimer(pbClockTimer);
    }
}

// The sign of charging in the status line. The firmware sends no event when the cable is taken out, and the line was
// drawn again with the minute of its clock only, without a clock not before a tap (the owner: "the battery is not
// always drawn again when I unplug it"). While the sign is on the screen the charging is asked for every three
// seconds, by a timer that does not wake the reader; a reader that is not charged is asked nothing.
#define PB_CHARGE_WATCH_MS 3000

static void pbChargeWatchTimer()
{
    // (from the background and from the standby the program comes back with the page drawn anew)
    if (exiting || pbBookWindowGone || isStandByMode || pbBackgroundAt != 0 || CRPocketBookWindowManager::instance == NULL)
        return;
    if (IsCharging() > 0 || !CRPocketBookWindowManager::instance->statusLineAgain())
        pbChargeWatchArm();
    else
        CRLog::info("battery: the charging has ended, the status line is drawn again");
}

static void pbChargeWatchArm()
{
    SetWeakTimer("ChargeWatch", pbChargeWatchTimer, PB_CHARGE_WATCH_MS);
}

bool CRPocketBookWindowManager::statusLineAgain()
{
    if (m_incommand || !_events.empty())
        return false;
    // (under a window or the menu the page is drawn when that is closed)
    CRGUIWindow * window = pbClockWindow(PGHDR_BATTERY);
    if (window == NULL || pbKeyLocked() == 1)
        return true;
    window->setDirty();
    pbClockTick = true;
    update(false);
    pbClockTick = false;
    return true;
}

void CRPocketBookWindowManager::clockTick()
{
    long long now = pbPerfNow();
    int locked = pbKeyLocked();
    bool again = false;
    const char * state = "drawn";
    if (isStandByMode)
        state = "not drawn: standby";
    else if (pbBackgroundAt != 0)
        state = "not drawn: the program is in the background";
    else if (locked == 1)
        state = "not drawn: the device is locked";
    else if (now - pbClockInputAt > (long long)PB_CLOCK_IDLE_MIN * 60000000LL)
        state = "not drawn: no input for a long time";
    else if (!pbClockWanted())
        state = "not drawn: the status line has no clock";
    else {
        again = true;
        CRGUIWindow * window = pbClockWindow();
        if (m_incommand || !_events.empty())
            state = "not drawn: a command runs or events wait";
        else if (window == NULL)
            state = "not drawn: a window or the menu is over the page";
        else {
            window->setDirty();
            pbClockTick = true;
            update(false);
            pbClockTick = false;
        }
    }
    if (pbPerfOn())
        CRLog::info("clock: the minute has changed, the status line %s; key lock of the firmware %d, %d s after the "
                    "last input, %.1f ms; the timer is %s", state, locked, (int)((now - pbClockInputAt) / 1000000),
                    PB_PERF_MS(pbPerfNow() - now), again ? "set for the next minute" : "not set again");
    if (again)
        pbClockArm(false);
}

// Reading statistics of the page just drawn. Counted when the page has gone to the screen, at
// every exit of CRPocketBookScreen::flush(): the word count and the write to the log do not
// delay the page. The pause before the next page is drawn ahead starts here too.
static bool pbStatsPagePending = false;
struct PbStatsAfterFlush {
    ~PbStatsAfterFlush()
    {
        if (!pbStatsPagePending)
            return;
        pbStatsPagePending = false;
        // the same page with another minute in its status line: not shown again
        if (pbClockTick)
            return;
        long long perfT0 = pbPerfNow();
        if (main_win != NULL)
            PbStatsView::pageShown(main_win->getDocView());
        pbPerf.stats += pbPerfNow() - perfT0;
        pbPageShown();
    }
};

void CRPocketBookScreen::flush( bool full )
{
    PbStatsAfterFlush statsAfterFlush;
    long long perfT0 = pbPerfNow();
    full = full || _fullNext;
    _fullAsked = _fullNext;
    if ( _wholeNext && !full ) {
        _wholeNext = false;
        // (the page beside the window has grays)
        _update_gray = true;
        if (!_front.isNull())
            _canvas->DrawTo( _front.get(), 0, 0, 0, NULL );
        pbPerf.compare += pbPerfNow() - perfT0;
        update( getRect(), false );
        _updateRect.clear();
        return;
    }
    _wholeNext = _fullNext = false;
    if ( _updateRect.isEmpty() && !full && !getTurboUpdateEnabled() ) {
        CRLog::trace("CRGUIScreenBase::flush() - update rectangle is empty");
        return;
    }
    _besideChanged = false;
    if ( !_front.isNull() && !_updateRect.isEmpty() && !full ) {
        const int besideLeft = pbCanvasBytes(m_bpp, _over.left), besideRight = pbCanvasBytes(m_bpp, _over.right);
        // calculate really changed area
        lvRect rc;
        lvRect lineRect(_updateRect);
        _update_gray = pbPaperLaid();
        int sz = _canvas->GetRowSize();
        for ( int y = _updateRect.top; y < _updateRect.bottom; y++ ) {
            if ( y>=0 && y<_height ) {
                lUInt8 * line1 = _canvas->GetScanLine( y );
                lUInt8 * line2 = _front->GetScanLine( y );
                if ( memcmp( line1, line2, sz ) ) {
                    // check if gray pixels changed
                    if (m_bpp == 2) {
                        for (int i = 0; !_update_gray && i < sz; i++) {
                            if (line1[i] != line2[i]) {
                                for (int j = 0; !_update_gray && j < 4; j++) {
                                    lUInt8 color1 = (line1[i] >> (j << 1)) & 0x3;
                                    lUInt8 color2 = (line2[i] >> (j << 1)) & 0x3;
                                    _update_gray = color1 != color2 && (color1 == 1 || color1 == 2);
                                }
                                if (_update_gray)
                                    CRLog::trace("gray(%d) at [%d, %d]", line1[i], i, y);
                            }
                        }
                    } else if (m_bpp == 4) {
                        for (int i = 0; !_update_gray && i < sz; i++) {
                            if (line1[i] != line2[i])
                                _update_gray = line1[i] != 0 && line1[i] != 0xF0;
                            if (_update_gray)
                                CRLog::trace("gray(%d) at [%d, %d]", line1[i], i, y);
                        }
                    } else if (m_bpp == 8) {
                        for (int i = 0; !_update_gray && i < sz; i++) {
                            if (line1[i] != line2[i])
                                _update_gray = line1[i] != 0 && (line1[i] > 64 && line1[i] < 192);
                            if (_update_gray)
                                CRLog::trace("gray(%d) at [%d, %d]", line1[i], i, y);
                        }
                    } else if (m_bpp == 32) {
                        // the same rule as for 8 bits, by the green of the pixel
                        const lUInt32 * px1 = (const lUInt32 *)line1;
                        const lUInt32 * px2 = (const lUInt32 *)line2;
                        for (int i = 0; !_update_gray && i < sz / 4; i++) {
                            if (px1[i] != px2[i]) {
                                const lUInt32 level = (px1[i] >> 8) & 0xFF;
                                _update_gray = level > 64 && level < 192;
                            }
                        }
                    }
                    // line content is different
                    lineRect.top = y;
                    lineRect.bottom = y+1;
                    rc.extend( lineRect );
                    if (!_over.isEmpty() && !_besideChanged)
                        _besideChanged = memcmp(line1, line2, besideLeft) != 0
                            || (besideRight < sz && memcmp(line1 + besideRight, line2 + besideRight, sz - besideRight) != 0);
                    // copy line to front buffer
                    memcpy( line2, line1, sz );
                }
            }
        }
        if ( rc.isEmpty() ) {
            // no actual changes
            _updateRect.clear();
            return;
        }
        _updateRect.top = rc.top;
        _updateRect.bottom = rc.bottom;
    }
    if ( full) {
        _updateRect = getRect();
        // copy full screen to front buffer
        if (!_front.isNull())
            _canvas->DrawTo( _front.get(), 0, 0, 0, NULL );
    }
    pbPerf.compare += pbPerfNow() - perfT0;
    update( _updateRect, full );
    _updateRect.clear();
}

// A colour screen, before an area goes to it: true when the area gets the colour update of the
// firmware. The rule is that of KOReader (_shouldUseColorRefresh in framebuffer_pocketbook.lua):
// an area with colour, and any area while the screen shows colour, which lasts until an update of
// half the screen or more has none (the first gray page after a coloured one takes the coloured
// traces off the panel).
bool CRPocketBookScreen::colourUpdate(int top, int rows)
{
    _areaHasColor = false;
    if (m_bpp != 32)
        return false;
    if (top < 0) {
        rows += top;
        top = 0;
    }
    if (rows > _front->GetHeight() - top)
        rows = _front->GetHeight() - top;
    if (rows <= 0)
        return false;
    _areaHasColor = pbColorFound(_front->GetScanLine(top), _front->GetRowSize(), _front->GetWidth(), rows);
    const bool use = _areaHasColor || _panelHasColor;
    if (rows * 2 >= _front->GetHeight())
        _panelHasColor = _areaHasColor;
    else if (_areaHasColor)
        _panelHasColor = true;
    return use;
}

// The colour adjustment of the firmware: without it the panel shows the colours pale. Done the
// way KOReader does it (_adjustAreaColours, _updatePartial, _updateFull in
// framebuffer_pocketbook.lua): the whole canvas is adjusted, the update is made, and the canvas
// is put back as it was drawn (restoreCanvas). The function changes the canvas in place: rows
// left adjusted and not drawn anew before the next update would be adjusted twice. Only for an
// area with colour.
// keep: the canvas is saved for restoreCanvas(). True when it was saved and adjusted.
bool CRPocketBookScreen::adjustColour(bool keep)
{
    if (!_areaHasColor || inkview_adjustAreaDefault == NULL)
        return false;
    icanvas * cv = GetCanvas();
    if (cv == NULL || cv->addr == NULL || cv->depth != 24 || cv->width <= 0 || cv->height <= 0
            || cv->scanline < cv->width * 3) {
        // not a canvas of three bytes a pixel: left as the firmware has drawn it
        if (!_adjustTold) {
            _adjustTold = true;
            CRLog::info("colour: the canvas is not adjusted: %d x %d, scanline %d, depth %d for a buffer of %d x %d",
                        cv != NULL ? cv->width : -1, cv != NULL ? cv->height : -1, cv != NULL ? cv->scanline : -1,
                        cv != NULL ? cv->depth : -1, _front->GetWidth(), _front->GetHeight());
        }
        return false;
    }
    if (keep) {
        _rawCanvas.resize((size_t)cv->height * cv->scanline);
        memcpy(&_rawCanvas[0], cv->addr, _rawCanvas.size());
        _rawAddr = cv->addr;
    }
    {
        PbVfpGuard guard("adjustAreaDefault");
        inkview_adjustAreaDefault(cv->addr, cv->scanline, cv->width, cv->height);
    }
    return keep;
}

// The canvas as it was before adjustColour(true): called after the update that needed it adjusted.
void CRPocketBookScreen::restoreCanvas()
{
    icanvas * cv = GetCanvas();
    // (the same canvas, of the same size: the firmware gives another one after a turn of the screen)
    if (cv != NULL && cv->addr != NULL && cv->addr == _rawAddr && !_rawCanvas.empty()
            && (size_t)cv->height * cv->scanline == _rawCanvas.size())
        memcpy(cv->addr, &_rawCanvas[0], _rawCanvas.size());
}

void CRPocketBookScreen::update( const lvRect & rc2, bool full )
{
    // the frame was cleared when the program left the screen (blankFrame): all of it is copied
    // anew, also the rows that have not changed
    const bool wholeFrame = _frameBlank;
    _frameSent = true;
    _frameBlank = false;
    if (rc2.isEmpty() && !full && !wholeFrame)
        return;
    // A question of the firmware that is about to be drawn over is closed (pbQuestionClose): its
    // window would stay open, unseen. Not for the rows of the clock, which are beside the window,
    // and not in the first moments, for what the event that asked the question still draws.
    if (pbQuestionOpen && !pbClockTick && (full || rc2.height() > _front->GetHeight() / 4)
            && pbPerfNow() - pbQuestionAt > 700000)
        pbQuestionClose("the screen is drawn over it");
    bool isDocWnd = (main_win == CRPocketBookWindowManager::instance->getTopVisibleWindow());
    lvRect rc = rc2;
    if (wholeFrame)
        rc = lvRect(0, 0, _front->GetWidth(), _front->GetHeight());
    rc.left &= ~3;
    rc.right = (rc.right + 3) & ~3;

    // The minute of the clock (pbClockTick): the rows of the status line alone, by a partial
    // update that is not counted towards the full one. Rows of more than a quarter of the
    // screen are not a status line: they go the usual way.
    if (pbClockTick && !full && rc.height() <= _front->GetHeight() / 4) {
        draw(0, rc.top, _front->GetWidth(), rc.height());
        // A colour screen: a status line with colour in it gets the colour update, as any area
        // with colour; one without colour keeps the update of the clock. (No colour is found on
        // a gray screen and with the colour turned off.)
        colourUpdate(rc.top, rc.height());
        if (_areaHasColor && inkview_PartialUpdateHQ != NULL) {
            const bool adjustedRows = adjustColour(true);
            pbFwPartialUpdateHQ(0, rc.top, _front->GetWidth(), rc.height());
            if (adjustedRows)
                restoreCanvas();
            pbPerf.mode = "PartialUpdateHQ";
            return;
        }
        if (forcePartialBwUpdates)
            pbFwPartialUpdateBW(0, rc.top, _front->GetWidth(), rc.height());
        else
            pbFwPartialUpdate(0, rc.top, _front->GetWidth(), rc.height());
        pbPerf.mode = forcePartialBwUpdates ? "PartialUpdateBW" : "PartialUpdate";
        return;
    }

    if( forcePartialUpdates )
        full = false;
    else if (!_forceSoft && ( isDocWnd || rc.height() > 400)
#if ENABLE_UPDATE_MODE_SETTING==1
        && checkFullUpdateCounter()
#endif
        )
        full = true;
    else if (!_forceSoft)
        full = false;
    if (_fullAsked && !forcePartialUpdates)
        full = true;
    _fullAsked = false;

    long long perfT0 = pbPerfNow();
    long long perfT1;
    const bool whole = full || forceFullUpdates;
    // A colour screen (pb_color.h): the colour update of the firmware for an area with colour.
    // Always false on a gray screen and with the colour turned off.
    bool colour = colourUpdate(whole ? 0 : rc.top, whole ? _front->GetHeight() : rc.height());
    // A small area of a window where only black and white changed (a key of the keyboard, the
    // mark of a list) keeps its fast update while it has no colour itself: the colour update
    // flashes, and KOReader leaves its fast updates out of it as well.
    if (colour && !_areaHasColor && !whole && !isDocWnd && rc.height() < 300
            && !(_update_gray && !forcePartialBwUpdates))
        colour = false;
    // the canvas is adjusted for the update and put back after it (adjustColour)
    bool adjusted = false;
    if ( whole ) {
        draw(0, 0, _front->GetWidth(), _front->GetHeight());
        adjusted = colour && adjustColour(true);
        perfT1 = pbPerfNow();
        if (colour && inkview_FullUpdateHQ != NULL) {
            pbFwFullUpdateHQ();
            pbPerf.mode = "FullUpdateHQ";
        } else {
            pbFwFullUpdate();
            pbPerf.mode = "FullUpdate";
        }
        resetFullUpdateCounter();
    } else {
        // A change inside a window over the page: its columns alone. The pale page beside it stays as it is, a black and
        // white update would take its grays.
        const bool inside = !_over.isEmpty() && !_besideChanged && !wholeFrame && rc.top >= _over.top && rc.bottom <= _over.bottom;
        const int x = inside ? _over.left : 0, w = inside ? _over.width() : _front->GetWidth();
        draw(x, rc.top, w, rc.height());
        adjusted = colour && adjustColour(true);
        perfT1 = pbPerfNow();
        if (colour && inkview_PartialUpdateHQ != NULL) {
            pbFwPartialUpdateHQ(x, rc.top, w, rc.height());
            pbPerf.mode = "PartialUpdateHQ";
        } else if (!isDocWnd && rc.height() < 300) {
            // The rows draw() has just put on the canvas. (The firmware takes a width and a height:
            // given the right and the bottom edge here, it updated all the screen below the area.)
            if (_update_gray && !forcePartialBwUpdates) {
                pbFwPartialUpdate(x, rc.top, w, rc.height());
                pbPerf.mode = "PartialUpdate";
            } else {
                pbFwPartialUpdateBW(x, rc.top, w, rc.height());
                pbPerf.mode = "PartialUpdateBW";
            }
            CRLog::trace("%s: rows %d..%d", pbPerf.mode, rc.top, rc.bottom);
        } else if( !forcePartialBwUpdates ) {
            pbFwSoftUpdate();
            pbPerf.mode = "SoftUpdate";
        }
        else {
            pbFwPartialUpdateBW(0, 0, ScreenWidth(), ScreenHeight());
            pbPerf.mode = "PartialUpdateBW";
        }
    }
    if (adjusted)
        restoreCanvas();
    if (pbPerf.updates == 0)
        pbPerf.toScreen = perfT1 - pbPerf.start;
    pbPerf.blit += perfT1 - perfT0;
    pbPerf.eink += pbPerfNow() - perfT1;
    pbPerf.updates++;
}

class CRPocketBookInkViewWindow : public CRGUIWindowBase
{
protected:
    virtual void draw()
    {
        /*
         *	iv_handler handler = GetEventHandler();
         *	if (handler != main_handler)
         *		SendEvent(handler, EVT_REPAINT, 0, 0);
         */
        CRLog::trace("CRPocketBookInkViewWindow::draw()");
    }
    virtual void showWindow() = 0;
public:
    CRPocketBookInkViewWindow( CRGUIWindowManager * wm )
        : CRGUIWindowBase( wm )	{ }
    virtual bool onCommand( int command, int params = 0 )
    {
        CRLog::trace("CRPocketBookInkViewWindow::onCommand(%d, %d)", command, params);
        switch(command) {
        case PB_QUICK_MENU_SELECT:
        case PB_CMD_ROTATE_ANGLE_SET:
        case MCMD_GO_PAGE_APPLY:
        case MCMD_SEARCH_FINDFIRST:
        case GCMD_PASS_TO_PARENT:
            _wm->postCommand(command, params);
            _wm->closeWindow( this );
            return true;
        default:
            CRLog::trace("CRPocketBookInkViewWindow::onCommand() - unhandled");
        }
        return true;
    }
    virtual bool onTouch( int x, int y, CRGUITouchEventType evType )
    {
        _wm->postEvent( new CRGUITouchEvent(x, y, evType) );
        _wm->closeWindow( this );
        return true;

    }
    virtual bool onKeyPressed( int key, int flags )
    {
        _wm->postEvent( new CRGUIKeyDownEvent(key, flags) );
        _wm->closeWindow( this );
        return true;
    }
    virtual ~CRPocketBookInkViewWindow()
    {
        CRLog::trace("~CRPocketBookInkViewWindow()");
    }
    virtual void activated()
    {
        showWindow();
    }
};

#define TM_NB_ICONS 10

const char *touchMenuIcons[TM_NB_ICONS] = {
    "home",
    // the file manager (pb_filemgr.h): next to the way to the library of the firmware
    "files",
    "toc",
    // "goto",
    // "cite",
    "bookmarks",
    "dictionary",
    "search",
    "opds",
    "stats",
    "rotate",
    "settings"
};

// The touch menu serves a book of the engine and the pages of a PDF or DjVu shown as they are
// (PbPageWindow, while its window is open): what the menu shows of the thing being read is asked
// for here. A tester of the PDF and DjVu line: "the tap in the middle should open the top and the
// bottom panels, as in the usual mode"; the original view had a list of its own in their place.
static bool tmPages()
{
#ifdef CR3_PAGEDOC
    return PbPageWindow::instance != NULL;
#else
    return false;
#endif
}

/// The icon of a place of the top row. Over the pages of a PDF or DjVu the search gives its place
/// to the list of the view of a page (scale, leafing, the frame). The search in the text of the
/// pages is the first row of that list (PbPageWindow::showMenu) and an item of the main menu.
static const char * tmIcon(int i)
{
    if (tmPages() && strcmp(touchMenuIcons[i], "search") == 0)
        return "pageview";
    return touchMenuIcons[i];
}

static int tmPageCount()
{
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        return PbPageWindow::instance->pageCount();
#endif
    return main_win->getDocView()->getPageCount();
}

/// The page shown, from 0.
static int tmCurPage()
{
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        return PbPageWindow::instance->page();
#endif
    return main_win->getDocView()->getCurPage();
}

static bool tmBookmarked()
{
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        return PbPageWindow::instance->isMarked();
#endif
    return main_win->getDocView()->currentPageIsBookmarked() != NULL;
}

static void tmSectionBounds(LVArray<int> & bounds)
{
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL) {
        PbPageWindow::instance->sectionBounds(bounds);
        return;
    }
#endif
    bounds = main_win->getDocView()->getSectionBounds();
}

static lString32 tmProgress(int page, int count, bool tillChapterEnd)
{
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        return PbPageWindow::instance->progressText(page, tillChapterEnd);
#endif
    return main_win->getDocView()->getPageHeaderPages(page, count, tillChapterEnd);
}

static lString32 tmChapterName(int page)
{
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        return PbPageWindow::instance->chapterName(page);
#endif
    return main_win->getDocView()->getCurrentChapterName(page);
}

class CRPocketBookQuickMenuWindow : public CRPocketBookInkViewWindow
{
private:
    // 3x3 menu
    ibitmap *_menuBitmap;
    const char **_strings;

    // Touch top
    int icon_width;
    int icon_height;
    int icon_space;

    // Touch bottom
    // over the pages of a PDF or DjVu a row with the zoom stands above the page numbers, a part of bottomH
    enum { ZOOM_BUTTONS = 5 };
    int zoomH;
    // the row of the page number and the row of the bar: as high as the system panel each, lower with smaller letters of the
    // menus (the owner: the panel looked empty), but never too low for a finger
    int textRowH, barRowH;
    lvRect zoomRects[ZOOM_BUTTONS];
    int zoomDown;
    int bottomH;
    int bottomY;
    int barW;
    int barX1;
    int barX2;
    int barY;
    int textW;
    int textH;
    int textX;
    int textY;
    // the place a tap opens the page number box at (DrawBottom)
    int tapX;
    int tapW;

    // Track events
    bool draggingPage;

public:
    static CRPocketBookQuickMenuWindow* instance;

    CRPocketBookQuickMenuWindow( CRGUIWindowManager * wm, ibitmap *menu_bitmap, const char **strings)
        : CRPocketBookInkViewWindow( wm ), _menuBitmap(menu_bitmap), _strings(strings),
          icon_width(0), icon_height(0), icon_space(0), zoomH(0), textRowH(0), barRowH(0), zoomDown(-1), bottomH(0), bottomY(0), barW(0), barX1(0), barX2(0), barY(0),
          textW(0), textH(0), textX(0), textY(0), tapX(0), tapW(0), draggingPage(false) {
            instance = this;
        }

    virtual void showWindow() {
        CRLog::trace("CRPocketBookQuickMenuWindow::showWindow()");


    #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
        // Touch menu
        if( TouchMenuCanBeUsed() )
            OpenTouchMenu();
        // Or old menu
        else
    #endif
            OpenMenu3x3(_menuBitmap, _strings, quickMenuHandler);
    }

    #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)

    virtual bool onTouch( int x, int y, CRGUITouchEventType evType ) {
        CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(%d, %d, ?)", x, y);

        // PRESS
        if( evType == CRTOUCH_DOWN ) {
            CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): CRTOUCH_DOWN");

            finger1.start.x = x;
            finger1.start.y = y;

            zoomDown = zoomButtonAt(x, y);

            // BOTTOM Page Bar
            if( y >= bottomY + zoomH + textRowH && y < bottomY+bottomH ) {
                CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): bottom page bar");
                draggingPage = true;
                TM_lastDragPage = -1;
            }
            else {
                draggingPage = false;
            }
        }

        // DRAG
        else if( evType == CRTOUCH_MOVE ) {
            CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): CRTOUCH_MOVE");

            // BOTTOM
            if( draggingPage ) {
                CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): draggingPage");
                DrawBottom(true, -1, x);
            }
        }

        // LONG
        else if( evType == CRTOUCH_DOWN_LONG ) {
            CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): CRTOUCH_DOWN_LONG");

            // TOP
            if( max(finger1.start.y, y) <= icon_height ) {
                CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): TOP");

                // Match tapped icon
                int position = icon_space;
                for( int i = 0; i < TM_NB_ICONS; i++ ) {

                    // If found icon
                    if( x >= position && x <= position + icon_width ) {
                        IconTapped(i, position, CRTOUCH_DOWN_LONG);
                        return true;
                    }

                    // Increase position
                    position += icon_width + icon_space;
                }

                return true;
            }

            // If tapped the reading area
            SelfCloseFullUpdate();
            return true;
        }

        // RELEASE
        else if( evType == CRTOUCH_UP ) {
            CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): CRTOUCH_UP");

            // TOP
            if( max(finger1.start.y, y) <= icon_height ) {
                CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): TOP");

                // Match tapped icon
                int position = icon_space;
                for( int i = 0; i < TM_NB_ICONS; i++ ) {

                    // If found icon
                    if( x >= position && x <= position + icon_width ) {
                        IconTapped(i, position, CRTOUCH_UP);
                        return true;
                    }

                    // Increase position
                    position += icon_width + icon_space;
                }

                return true;
            }

            // Dragged page bar
            if( draggingPage ) {
                CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): Dragged page bar");

                if( TM_lastDragPage == -1 )
                    DrawBottom(true, -1, x);

                draggingPage = false;

                if( TM_lastDragPage != tmCurPage() ) {
                    CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): go to page %d", TM_lastDragPage);
                    SelfCloseNoUpdate();
                    pageSelector(TM_lastDragPage);
                    return true;
                }
                return true;
            }

            // the zoom of the pages: the menu stays, the page under it is drawn anew
            if( zoomH > 0 && y >= bottomY && y < bottomY+zoomH+zoomDrop() ) {
                const int button = zoomButtonAt(x, y);
                if( button >= 0 && button == zoomDown )
                    ZoomTapped(button);
                return true;
            }

            // Go to page (progress text)
            if( y >= bottomY && y < bottomY+zoomH+textRowH ) {
                CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): Bottom");

                if( x >= tapX-20 && x <= tapX+tapW+20 ) {
                    CRLog::trace("CRPocketBookQuickMenuWindow::onTouch(): progress text");
                    const int shown = TM_lastDragPage;
                    SelfCloseNoUpdate();
                    pbAskPage(shown, true);
                    return true;
                }
                return true;
            }

            // If tapped the reading area
            SelfCloseFullUpdate();
            return true;
        }

        return true;
    }

    virtual void IconTapped(int iconKey, int position, CRGUITouchEventType evType) {
        CRLog::trace("CRPocketBookQuickMenuWindow::IconTapped(%d, %d)", iconKey, position);
        CRLog::info("touch menu: icon %s tapped", tmIcon(iconKey));

        // Image name
        lString32 path;
        if( strcmp(tmIcon(iconKey), "bookmarks") == 0 && tmBookmarked() ) {
            path = lString32("icon_") + lString32(tmIcon(iconKey)) + lString32("_alt_tap.png");
        }
        else {
            path = lString32("icon_") + lString32(tmIcon(iconKey)) + lString32("_tap.png");
        }
        CRLog::trace("CRPocketBookQuickMenuWindow::IconTapped(): [%d] %s", iconKey, UnicodeToUtf8(path).c_str());

        // Get image
        LVImageSourceRef img = CRPocketBookWindowManager::instance->getSkin()->getImage(path);

        if( !img.isNull() ) {

            // Convert
            ibitmap* bmp = LVImageSourceRef_to_ibitmab(img);

            // Draw
            StretchBitmap(position, 0, icon_width, icon_height, bmp, 0);

            // Shitty bug fix (some black line shows up at the right of the icons)
            int shittyWidth = round(icon_width*0.04);
            FillArea(position+icon_width-shittyWidth, 0, shittyWidth, icon_height, 0x00FFFFFF);
            if( pbNightMode() )
                InvertArea(position, 0, icon_width, icon_height);

            // Free memory
            free(bmp);

            // Highlight tapped icon
            PartialUpdateBW(position, 0, icon_width, icon_height);
        }
        else {
            CRLog::trace("CRPocketBookQuickMenuWindow::IconTapped(): NOT FOUND: [%d] %s", iconKey, UnicodeToUtf8(path).c_str());
        }

        // Close current window
        SelfCloseNoUpdate();

        // Execute proper command
        if( strcmp(tmIcon(iconKey), "home") == 0 ) {
            executeCommand(PB_QUICK_MENU_SELECT, 1);
        }
        else if( strcmp(tmIcon(iconKey), "toc") == 0 ) {
            executeCommand(PB_QUICK_MENU_SELECT, 7);
        }
        else if( strcmp(tmIcon(iconKey), "cite") == 0 ) {
            executeCommand(MCMD_CITES_LIST, 0);
        }
        else if( strcmp(tmIcon(iconKey), "bookmarks") == 0 ) {
            if( evType == CRTOUCH_UP ) {
                executeCommand(PB_QUICK_MENU_SELECT, 3);
            }
            else if( evType == CRTOUCH_DOWN_LONG ) {
                if( tmBookmarked() ) {
                    executeCommand(PB_CMD_UNSET_BOOKMARK, 0);
                }
                else {
                    executeCommand(PB_CMD_SET_BOOKMARK, 0);
                }
            }
        }
        else if( strcmp(tmIcon(iconKey), "dictionary") == 0 ) {
            executeCommand(PB_QUICK_MENU_SELECT, 6);
        }
        else if( strcmp(tmIcon(iconKey), "search") == 0 ) {
            executeCommand(PB_QUICK_MENU_SELECT, 2);
        }
#ifdef CR3_PAGEDOC
        else if( strcmp(tmIcon(iconKey), "pageview") == 0 ) {
            // the list of the view of a page (pb_pageview.h); posted, as it opens a window
            CRPocketBookWindowManager::instance->postCommand(PB_PAGEVIEW_CMD_MENU, 0);
        }
#endif
        else if( strcmp(tmIcon(iconKey), "files") == 0 ) {
            // posted: the manager opens a window, after this touch is over
            CRPocketBookWindowManager::instance->postCommand(PB_CMD_FILE_MANAGER, 0);
        }
        else if( strcmp(tmIcon(iconKey), "opds") == 0 ) {
            // Posted, not executed: the catalog loads over the network and opens a window,
            // which must happen after this touch event has been fully processed.
            CRPocketBookWindowManager::instance->postCommand(PB_CMD_OPDS_BROWSER, 0);
        }
        else if( strcmp(tmIcon(iconKey), "stats") == 0 ) {
            CRPocketBookWindowManager::instance->postCommand(PB_CMD_READING_STATS, 0);
        }
        else if( strcmp(tmIcon(iconKey), "rotate") == 0 ) {
            executeCommand(PB_QUICK_MENU_SELECT, 5);
        }
        else if( strcmp(tmIcon(iconKey), "settings") == 0 ) {
            executeCommand(PB_QUICK_MENU_SELECT, 8);
        }
    }

    virtual void DrawTop(bool updateScreen) {
        CRLog::trace("CRPocketBookQuickMenuWindow::DrawTop(%d)", updateScreen?1:0);

        // The strip of the icons is kept as it was drawn, one for each of its two looks (the
        // page has a bookmark or not): unpacking the pictures of the icons and stretching them
        // took 54-58 ms of the 85 ms the menu opens in (InkPad 4), at every opening. A strip is
        // drawn anew when the screen, the size of the icons or the skin is another one.
        struct TopStrip { ibitmap * bmp; int sw, sh, iw, ih; bool night; lString32 skin; };
        // two more for the original view of a PDF or DjVu, whose row has another icon
        static TopStrip strips[4];
        bool bookmarked = tmBookmarked();
        TopStrip & strip = strips[(bookmarked ? 1 : 0) + (tmPages() ? 2 : 0)];
        lString32 skinName = main_win->getProps()->getStringDef(PROP_SKIN_FILE, "");
        const bool night = pbNightMode();
        if( strip.bmp != NULL && strip.sw == ScreenWidth() && strip.sh == ScreenHeight() &&
                strip.iw == icon_width && strip.ih == icon_height && strip.night == night && strip.skin == skinName ) {
            DrawBitmap(0, 0, strip.bmp);
            if( updateScreen )
                PartialUpdate(0, 0, ScreenWidth(), icon_height+1);
            return;
        }

        // Draw top background
        FillArea(0, 0, ScreenWidth(), icon_height+2, 0x00FFFFFF);
        FillArea(0, icon_height, ScreenWidth(), 1, 0x00000000);

        // Draw top icons
        int position = icon_space;
        for( int i = 0; i < TM_NB_ICONS; i++ ) {


            // Image name
            lString32 path;
            if( strcmp(tmIcon(i), "bookmarks") == 0 && bookmarked ) {
                path = lString32("icon_") + lString32(tmIcon(i)) + lString32("_alt.png");
            }
            else {
                path = lString32("icon_") + lString32(tmIcon(i)) + lString32(".png");
            }
            CRLog::trace("CRPocketBookQuickMenuWindow::DrawTop(): [%d] %s", i, UnicodeToUtf8(path).c_str());

            // Get image
            LVImageSourceRef img = CRPocketBookWindowManager::instance->getSkin()->getImage(path);

            if( !img.isNull() ) {

                // Convert
                ibitmap* bmp = LVImageSourceRef_to_ibitmab(img);

                // Draw
                StretchBitmap(position, 0, icon_width, icon_height, bmp, 0);

                // Shitty bug fix (some black line shows up at the right of the icons)
                int shittyWidth = round(icon_width*0.04);
                FillArea(position+icon_width-shittyWidth, 0, shittyWidth, icon_height, 0x00FFFFFF);

                // Free memory
                free(bmp);
            }
            else {
                CRLog::trace("CRPocketBookQuickMenuWindow::DrawTop(): NOT FOUND: [%d] %s", i, UnicodeToUtf8(path).c_str());
            }

            // Increase position
            position += icon_width + icon_space;
        }

        // the menu is drawn as by day and inverted in the night mode
        if( night )
            InvertArea(0, 0, ScreenWidth(), icon_height+2);

        // the strip as it is on the canvas now, for the next time
        if( strip.bmp != NULL )
            free(strip.bmp);
        strip.bmp = BitmapFromScreen(0, 0, ScreenWidth(), icon_height+2);
        strip.sw = ScreenWidth();
        strip.sh = ScreenHeight();
        strip.iw = icon_width;
        strip.ih = icon_height;
        strip.night = night;
        strip.skin = skinName;

        if( updateScreen ) {
            CRLog::trace("CRPocketBookQuickMenuWindow::DrawTop(): PartialUpdate(0, 0, %d, %d);", ScreenWidth(), icon_height+1);
            PartialUpdate(0, 0, ScreenWidth(), icon_height+1);
        }
    }

    // The buttons of the zoom stand lower than in the middle of their row, and the page number goes down with them: they
    // were all but on the line of the panel, with room to spare under them (the owner).
    int zoomDrop() const { return zoomH*17/100; }

    int zoomButtonAt(int x, int y) {
        for( int i = 0; zoomH > 0 && i < ZOOM_BUTTONS; i++ )
            if( zoomRects[i].isPointInside(lvPoint(x, y)) )
                return i;
        return -1;
    }

    // picFrame() of pb_linepic.h by the functions of the firmware, over white
    static void DrawButtonFrame(const lvRect & rc, int t) {
        const int r = picRadius(rc.height());
        FillArea(rc.left+r, rc.top, rc.width()-2*r, t, 0x00000000);
        FillArea(rc.left+r, rc.bottom-t, rc.width()-2*r, t, 0x00000000);
        FillArea(rc.left, rc.top+r, t, rc.height()-2*r, 0x00000000);
        FillArea(rc.right-t, rc.top+r, t, rc.height()-2*r, 0x00000000);
        for( int y = 0; y < r; y++ )
            for( int x = 0; x < r; x++ ) {
                int line, outside;
                crRoundCorner(x, y, r, t, line, outside);
                if( line == 0 )
                    continue;
                const int gray = 255-255*line/15, color = gray<<16|gray<<8|gray;
                FillArea(rc.left+x, rc.top+y, 1, 1, color);
                FillArea(rc.right-1-x, rc.top+y, 1, 1, color);
                FillArea(rc.left+x, rc.bottom-1-y, 1, 1, color);
                FillArea(rc.right-1-x, rc.bottom-1-y, 1, 1, color);
            }
    }

    // The row of the zoom: minus, the percent (a tap: the scale chosen for the pages again), plus, the width, the page.
    void DrawZoom() {
#ifdef CR3_PAGEDOC
        PbPageWindow * pages = PbPageWindow::instance;
        if( zoomH <= 0 || pages == NULL )
            return;
        static const int from[ZOOM_BUTTONS] = { 3, 14, 31, 45, 72 }, to[ZOOM_BUTTONS] = { 14, 31, 42, 70, 97 };
        const int gap = zoomH/8, W = ScreenWidth(), t = W/700+1, top = bottomY+zoomDrop(), middle = top+zoomH/2;
        // one size for the three labels: large letters do not fit the buttons, in width or within the frames (on a PB743G the
        // usual ones did not: "Whole page" in Russian stood over its frame)
        int size = pbPanelTextSize();
        while( size > 12 && ((s_menuFontChosen && pbPanelTextFont(size)->getHeight() > zoomH-gap*2-t*6)
                || pbPanelTextWidth(_("Fit width"), size) > W*(to[3]-from[3])/100-t*14
                || pbPanelTextWidth(_("Whole page"), size) > W*(to[4]-from[4])/100-t*14
                || pbPanelTextWidth("500 %", size) > W*(to[1]-from[1])/100-t*10) )
            size--;
        for( int i = 0; i < ZOOM_BUTTONS; i++ ) {
            const lvRect rc(W*from[i]/100, top+gap, W*to[i]/100+(i < 2 ? t : 0), top+zoomH-gap);
            zoomRects[i] = rc;
            // the frame of what is on the screen is thicker
            const bool now = (i == 3 && pages->zoomIs(PbPageWindow::ZOOM_WIDTH)) || (i == 4 && pages->zoomIs(PbPageWindow::ZOOM_PAGE));
            // (minus, the percent and plus have one frame, with lines between them)
            if( i == 0 )
                DrawButtonFrame(lvRect(rc.left, rc.top, W*to[2]/100, rc.bottom), t);
            else if( i == 1 ) {
                FillArea(rc.left, rc.top, t, rc.height(), 0x00000000);
                FillArea(rc.right-t, rc.top, t, rc.height(), 0x00000000);
            } else if( i > 2 )
                DrawButtonFrame(rc, now ? t*2 : t);
            if( i == 0 || i == 2 ) {
                // (gray: no step further)
                const int color = pages->zoomGoes(i == 0 ? PbPageWindow::ZOOM_OUT : PbPageWindow::ZOOM_IN) ? 0x00000000 : 0x00AAAAAA;
                const int side = zoomH*3/10, w = t*2, x = (rc.left+rc.right)/2;
                FillArea(x-side/2, middle-w/2, side, w, color);
                if( i == 2 )
                    FillArea(x-w/2, middle-side/2, w, side, color);
                continue;
            }
            lString8 label;
            if( i == 1 )
                label = lString8::itoa(pages->zoomPercent()) + " %";
            else
                label = i == 3 ? _("Fit width") : _("Whole page");
            pbPanelText(rc.left+(rc.width()-pbPanelTextWidth(label.c_str(), size))/2, middle-pbPanelTextSize()*6/10, label.c_str(),
                        forcePartialBwUpdates || !fontAntiAliasingActivated(), size);
        }
#endif
    }

    void ZoomTapped(int button) {
#ifdef CR3_PAGEDOC
        static const int steps[ZOOM_BUTTONS] = { PbPageWindow::ZOOM_OUT, PbPageWindow::ZOOM_CHOSEN, PbPageWindow::ZOOM_IN,
                                                 PbPageWindow::ZOOM_WIDTH, PbPageWindow::ZOOM_PAGE };
        PbPageWindow * pages = PbPageWindow::instance;
        if( pages == NULL )
            return;
        pages->zoomStep(steps[button]);
        if( !pages->isDirty() )
            return;
        // the page goes to the canvas and not to the screen: the menu over it is sent with it at once
        CRPocketBookWindowManager::instance->beforeDrawing();
        pages->flush();
        CRPocketBookScreen::instance->canvasIsFrame();
        CRPocketBookScreen::instance->frameAgain();
        OpenTouchMenu(true);
#endif
    }

    virtual void DrawBottom(bool updateScreen, int page, int px) {
        CRLog::trace("CRPocketBookQuickMenuWindow::DrawBottom(%d, %d, %d)", updateScreen?1:0, page, px);

        int drawPosition;
        int pageCount;
        int curPage;
        bool dragging = false;

        pageCount = tmPageCount();

        // Draw bottom background
        // (the row of the zoom stays as it is while the bar is dragged)
        const int kept = px > -1 ? zoomH+zoomDrop() : 0;
        FillArea(0, bottomY-1+kept, ScreenWidth(), bottomH+1-kept, 0x00FFFFFF);
        if( kept == 0 ) {
            FillArea(0, bottomY, ScreenWidth(), 1, 0x00000000);
            DrawZoom();
        }

        // Draw bar
        FillArea(barX1, barY, barW, 1, 0x00000000);

        // Draw by X axis
        if( px > -1 ) {
            drawPosition = min(max(px-barX1,0), barW);
            curPage = barW == 0 ? 0 : (int)(drawPosition * pageCount / barW);
            dragging = true;
        }

        // Draw by page
        else {
            curPage = page > -1 ? page : tmCurPage()+1;
            drawPosition = pageCount == 0 ? 0 : (curPage * barW / pageCount);
        }

        // Draw current position bar
        FillArea(barX1, barY-1, drawPosition, 3, 0x00000000);
        int dotRadius = round(PanelHeight()*0.19);
        if( !dragging ) {
            #ifdef POCKETBOOK_PRO_FW5
            DrawCircle(barX1+drawPosition, barY, dotRadius, 0x00000000);
            #else
            FillArea(barX1+drawPosition-dotRadius, barY-dotRadius, dotRadius*2, dotRadius*2, 0x00000000);
            #endif

            // Negative thick bar until current position
            if( drawPosition < dotRadius ) {
                FillArea(barX1, barY-1, drawPosition, 3, 0x00FFFFFF);
            }
            else {
                FillArea(barX1+drawPosition-dotRadius, barY-1, dotRadius, 3, 0x00FFFFFF);
            }

            // Negative thin bar from current position
            if( barX1+drawPosition+dotRadius > barX2 ) {
                FillArea(barX1+drawPosition, barY, barX2-barX1-drawPosition, 1, 0x00FFFFFF);
            }
            else {
                FillArea(barX1+drawPosition, barY, dotRadius, 1, 0x00FFFFFF);
            }
        }

        // Draw chapter marks
        if( showChapterMarks() ) {
            LVArray<int> dummy;
            LVArray<int> & sbounds = dummy;
            tmSectionBounds(sbounds);
            if( sbounds.length()<barW/5 ) {

                int sbound_index = 0;
                int markH = round(PanelHeight()*0.12);
                int markW = 1;

                if( markH % 2 == 0 ) {
                    markH--;
                }

                for ( int x = barX1; x<=barX2; x++ ) {
                    int currentMarkW = x <= barX1+drawPosition ? markW*2 : markW;
                    while ( sbound_index<sbounds.length() ) {
                        int sx = barX1 + sbounds[sbound_index] * barW / 10000;
                        if ( sx<x ) {
                            sbound_index++;
                            continue;
                        }
                        if ( sx==x ) {
                            if( x >= barX1+drawPosition-dotRadius && x <= barX1+drawPosition+dotRadius && !dragging ) {
                                FillArea(x, barY - (markH-1) / 2, currentMarkW, markH, 0x00FFFFFF);
                            }
                            else {
                                FillArea(x, barY - (markH-1) / 2, currentMarkW, markH, 0x00000000);
                            }
                        }
                        break;
                    }
                }
            }
        }

        // Mark page
        TM_lastDragPage = curPage;

        // Draw current position text
        const bool sharp = dragging || forcePartialBwUpdates || !fontAntiAliasingActivated();

        lString32 progress = tmProgress(
            curPage-1,
            pageCount,
            showPagesTilChapterEnd()
            );
        textW = pbPanelTextWidth( UnicodeToUtf8(progress).c_str() );
        if( textW < 1 )
            textW = (int)(ScreenWidth()*0.2);
        textX = (int)((ScreenWidth()-textW)/2);
        pbPanelText( textX, textY, UnicodeToUtf8(progress).c_str(), sharp );
        const int progressW = textW;

        // Draw chapter name
        lString32 chapterName = tmChapterName(curPage-1);
        textW = pbPanelTextWidth( UnicodeToUtf8(chapterName).c_str() );

        // Make sure the string isn't going over the screen width
        int initialLength = chapterName.length();
        while( textW > ScreenWidth()-30 ) {
            chapterName.limit(chapterName.length()-1);
            textW = pbPanelTextWidth( UnicodeToUtf8(chapterName).c_str() );
        }
        if( initialLength != chapterName.length() ) {
            chapterName.limit(chapterName.length()-4);
            chapterName.append("...");
            textW = pbPanelTextWidth( UnicodeToUtf8(chapterName).c_str() );
        }

        // Draw chapter name / authors - title
        int chapterH = 0;
        if( textW > 0 ) {
            int plusH = round(textH/2);
            chapterH = textH + plusH;
            textX = (int)((ScreenWidth()-textW)/2);
            if( dragging ) {
                FillArea(0, bottomY-chapterH, ScreenWidth(), chapterH, 0x00FFFFFF);
                FillArea(0, bottomY-chapterH+1, ScreenWidth(), 1, 0x00000000);
            }
            else {
                FillArea(textX-textH, bottomY-chapterH, textW+(2*textH), chapterH, 0x00FFFFFF);
                FillArea(textX-textH+1, bottomY-chapterH+1, textW+(2*textH)-2, 1, 0x00000000);
                FillArea(textX-textH+1, bottomY-chapterH+1, 1, chapterH-1, 0x00000000);
                FillArea(textX-textH+textW+(2*textH)-2, bottomY-chapterH+1, 1, chapterH-1, 0x00000000);
            }
            pbPanelText( textX, bottomY-textH-round(plusH/1.6), UnicodeToUtf8(chapterName).c_str(), sharp );
        }

        // Night mode: what was drawn above is inverted, the box of the chapter and the bar
        if( pbNightMode() ) {
            InvertArea(0, bottomY-1, ScreenWidth(), bottomH+1);
            if( chapterH > 1 ) {
                if( dragging )
                    InvertArea(0, bottomY-chapterH, ScreenWidth(), chapterH-1);
                else
                    InvertArea(textX-textH, bottomY-chapterH, textW+(2*textH), chapterH-1);
            }
        }

        // The place a tap opens the page number box at: the wider of the two texts, the page
        // numbers and the name of the chapter, both being centred. The tap was tested against
        // textX and textW, which the name of the chapter has taken by now: without such a name
        // (a PDF or a DjVu shown as its pages, a file without contents) that left the 40 pixels
        // before the first digit (a tester: the box opens from a very small place there).
        tapW = max(progressW, textW);
        tapX = (int)((ScreenWidth()-tapW)/2);

        // Update screen
        if( updateScreen ) {
            if( dragging ) {
                int upY = bottomY;
                int upH = bottomH;
                if( textW > 0 ) {
                    upY -= chapterH;
                    upH += chapterH;
                }
                CRLog::trace("CRPocketBookQuickMenuWindow::DrawBottom(): PartialUpdateBW(0, %d, %d, %d);",
                    bottomY, ScreenWidth(), bottomH);
                PartialUpdateBW(0, upY, ScreenWidth(), upH);

            }
            else {
                CRLog::trace("CRPocketBookQuickMenuWindow::DrawBottom(): PartialUpdate(0, %d, %d, %d);",
                    bottomY, ScreenWidth(), PanelHeight()+bottomH);
                PartialUpdate(0, bottomY, ScreenWidth(), PanelHeight()+bottomH);
            }
        }

    }

    virtual void OpenTouchMenu(bool again = false) {
        CRLog::trace("CRPocketBookQuickMenuWindow::OpenTouchMenu()");
        long long perfT0 = pbPerfNow();

        isTouchMenuVisible = true;
        TM_lastDragPage = -1;

        if( fontAntiAliasingActivated() ) {
            DimArea(0, 0, ScreenWidth(), ScreenHeight(), pbNightMode() ? 0x00000000 : 0x00FFFFFF);
        }

        // Activate system panel
        CRLog::trace("CRPocketBookQuickMenuWindow::OpenTouchMenu(): Activate system panel");
        showSystemPanel(false);
        // the menu drawn anew: the panel is on already, and it is drawn as when it was turned on
        if (again)
            DrawPanel(NULL, "", "", 0);
        long long perfPanel = pbPerfNow();

        // Offset the background
        CRLog::trace("CRPocketBookQuickMenuWindow::OpenTouchMenu(): Offset the background");
        // DrawBottom() fills the rows from bottomY - 1 to the system panel right after the shift
        zoomH = 0;
#ifdef CR3_PAGEDOC
        if (PbPageWindow::instance != NULL && PbPageWindow::instance->canZoom())
            zoomH = PanelHeight();
#endif
        icon_width = PanelHeight();
        icon_height = PanelHeight();
        // ten icons on a narrow screen: they are made smaller, so that a gap stays between them
        if (icon_width * TM_NB_ICONS + (TM_NB_ICONS + 1) * 2 > ScreenWidth()) {
            icon_width = (ScreenWidth() - (TM_NB_ICONS + 1) * 2) / TM_NB_ICONS;
            icon_height = icon_width;
        }
        textRowH = barRowH = icon_height;
        int menuBottomFrom = ScreenHeight() - PanelHeight() - (PanelHeight() * 2 + 1) - 1 - zoomH;
        textH = pbPanelTextSize();
        if (textH < pbCrFontSize) {
            // the padding of the letters goes down with them; 8 mm are left for the bar, 7 mm for a button of the zoom
            const int mm8 = pbScreenDpi() * 8 / 25, pad = icon_height - pbCrFontSize;
            textRowH = textH + pad * max(textH * 100 / pbCrFontSize, 55) / 100;
            barRowH = min(icon_height, max(mm8, icon_height * textH / pbCrFontSize));
            if (zoomH > 0)
                zoomH = min(zoomH, max(pbScreenDpi() * 7 / 25 * 4 / 3, zoomH * textH / pbCrFontSize));
            menuBottomFrom = ScreenHeight() - PanelHeight() - (textRowH + barRowH + 1) - 1 - zoomH;
        }
        if (!CRPocketBookScreen::instance->shiftCanvasUp(PanelHeight(), menuBottomFrom)) {
            ibitmap * bkg = BitmapFromScreen(0, PanelHeight(), ScreenWidth(), ScreenHeight()-PanelHeight());
            DrawBitmap(0, 0, bkg);
            free(bkg);
        }
        long long perfShift = pbPerfNow();

        // Draw side lines
        CRLog::trace("CRPocketBookQuickMenuWindow::OpenTouchMenu(): Draw side lines");
        const int sideColor = pbNightMode() ? 0x00FFFFFF : 0x00000000;
        FillArea(0, 0, 1, ScreenHeight()-PanelHeight(), sideColor);
        FillArea(ScreenWidth()-1, 0, 1, ScreenHeight()-PanelHeight(), sideColor);

        // Set class vars
        CRLog::trace("CRPocketBookQuickMenuWindow::OpenTouchMenu(): Set class vars");
        icon_space = (ScreenWidth() - icon_width * TM_NB_ICONS) / (TM_NB_ICONS + 1);

        bottomH = textRowH + barRowH + 1 + zoomH;
        bottomY = ScreenHeight()-PanelHeight()-bottomH;

        barW = (int)(ScreenWidth()*0.9);
        barX1 = (int)(ScreenWidth()*0.05);
        barX2 = barX1 + barW;
        barY = bottomY + bottomH - (barRowH*2+1)/4;
        textY = bottomY+zoomH+round((textRowH+PanelHeight()-icon_height-textH)/2)+zoomDrop()*3/4;

        // Draw
        CRLog::trace("CRPocketBookQuickMenuWindow::OpenTouchMenu(): Draw");
        long long perfT1 = pbPerfNow();
        DrawTop(false);
        long long perfT2 = pbPerfNow();
        DrawBottom(false, -1, -1);
        long long perfT3 = pbPerfNow();

        // Update screen
        CRLog::trace("CRPocketBookQuickMenuWindow::OpenTouchMenu(): PartialUpdate(0, 0, %d);",
            ScreenWidth(), ScreenHeight());
        PartialUpdate(0, 0, ScreenWidth(), ScreenHeight());
        if (pbPerfOn())
            CRLog::info("perf: touch menu: total %.1f ms: system panel %.1f, page shift %.1f, icons %.1f, "
                        "bottom %.1f, PartialUpdate %.1f", PB_PERF_MS(pbPerfNow() - perfT0),
                        PB_PERF_MS(perfPanel - perfT0), PB_PERF_MS(perfShift - perfPanel),
                        PB_PERF_MS(perfT2 - perfT1), PB_PERF_MS(perfT3 - perfT2), PB_PERF_MS(pbPerfNow() - perfT3));
    }

    /// The menu drawn anew over the page, while it is open. The firmware asks for the screen
    /// (EVT_SHOW, or the way back from the background) after its own panel was pulled down and
    /// put back. The windows were drawn then: the page alone, at the top of a canvas that the
    /// system panel of the menu still moves down by its height. A tester: the status line of the
    /// book stands lower by the height of the system panel, often, until the next tap (that tap
    /// went to the menu, which was still open and no longer seen). Seen in the code only: which
    /// of the two events his firmware sends is not known from a log.
    virtual void DrawAgain() {
        CRLog::info("touch menu: the screen is asked for while the menu is open, the menu is drawn anew over the page");
        draggingPage = false;
        CRPocketBookScreen::instance->frameAgain();
        OpenTouchMenu(true);
    }

    virtual bool TouchMenuCanBeUsed() {
        CRLog::trace("CRPocketBookQuickMenuWindow::TouchMenuCanBeUsed()");
        return
            isTouchFw5Skin() &&
            CRPocketBookScreen::instance->isTouchSupported() && /*touch device*/
            max(ScreenWidth(), ScreenHeight()) > 800; /*resolution greater than 600x800*/
    }

    virtual void SelfCloseFullUpdate() {
        if( fontAntiAliasingActivated() ) {
            forceFullUpdates = true;
        }
        SelfClose();
        if( fontAntiAliasingActivated() ) {
            forceFullUpdates = false;
        }
    }

    virtual void SelfClose() {
        SelfCloseNoUpdate();
        CRPocketBookWindowManager::instance->update(true);
        // PartialUpdate(0,0,ScreenWidth(),ScreenHeight());
    }

    virtual void SelfCloseNoUpdate() {
        CRLog::trace("CRPocketBookQuickMenuWindow::SelfClose()");
        isTouchMenuVisible = false;
        _wm->closeWindow( this );
        hideSystemPanel(false);
        ClearScreen();
        CRPocketBookScreen::instance->draw(0, 0, ScreenWidth(), ScreenHeight());
    }

    #endif

};

CRPocketBookQuickMenuWindow * CRPocketBookQuickMenuWindow::instance = NULL;

// a request is on its way (web.cpp): the sign of the waiting turns its page
static void pbNetWaits()
{
    pbBusyStep();
}

LVDrawBuf * pbScreenCanvas()
{
    return CRPocketBookScreen::instance != NULL ? CRPocketBookScreen::instance->getCanvas().get() : NULL;
}

void pbScreenArea(const lvRect & rc, bool fast)
{
    if (CRPocketBookScreen::instance != NULL)
        CRPocketBookScreen::instance->sendArea(rc, fast);
}

void pbScreenChanged(const lvRect & rc)
{
    if (CRPocketBookScreen::instance != NULL)
        CRPocketBookScreen::instance->invalidateRect(rc);
}

/// The windows drawn anew and sent to the screen, whole: the firmware asks for the screen, or
/// has brought the program back. With the touch menu open it is the menu over the page
/// (CRPocketBookQuickMenuWindow::DrawAgain).
static void pbScreenAnew()
{
#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
    if (isTouchMenuVisible && CRPocketBookQuickMenuWindow::instance != NULL && CRPocketBookScreen::instance != NULL) {
        CRPocketBookQuickMenuWindow::instance->DrawAgain();
        return;
    }
#endif
    CRPocketBookWindowManager::instance->update(true);
}

class CRPocketBookRotateWindow : public CRPocketBookInkViewWindow
{
public:
    CRPocketBookRotateWindow( CRGUIWindowManager * wm)
        : CRPocketBookInkViewWindow( wm )	{}
    virtual void showWindow()
    {
        OpenRotateBox(rotateHandler);
    }
};

// Placeholder window for an on-screen keyboard opened from a CR3 menu (OPDS search, catalog address).
// It keeps CR3 from repainting over the keyboard, swallows the rest of the tap that opened it, and
// opens the keyboard a moment later, when that tap has been fully processed.
class CRPocketBookKeyboardWindow : public CRPocketBookInkViewWindow
{
    const char * _title;
    char * _buffer;
    int _maxlen;
    int _flags;
    void (*_handler)(char *);
    bool _opened;
    static CRPocketBookKeyboardWindow * _pending;

    static void openPending()
    {
        if (!_pending)
            return;
        CRLog::info("Opening keyboard: %s", _pending->_title);
        _pending->_opened = true;
        OpenKeyboard(_pending->_title, _pending->_buffer, _pending->_maxlen, _pending->_flags, _pending->_handler);
    }
public:
    CRPocketBookKeyboardWindow( CRGUIWindowManager * wm, const char * title, char * buffer, int maxlen,
                                void (*handler)(char *), int flags )
        : CRPocketBookInkViewWindow( wm ), _title(title), _buffer(buffer), _maxlen(maxlen), _flags(flags), _handler(handler),
          _opened(false) {}
    virtual ~CRPocketBookKeyboardWindow()
    {
        if (_pending == this)
            _pending = NULL;
    }
    virtual void showWindow()
    {
        _pending = this;
        SetWeakTimer("CR3Keyboard", openPending, 300);
    }
    virtual bool onCommand( int command, int params = 0 )
    {
        // The keyboard handler executes this command: hand it to the reader window. Every screen
        // that asks for text here is named (the commands of another one were lost: the login and
        // the password of the position sync were not kept, and the next tap went to the book).
        if (OpdsBrowser::isOpdsCommand(command) || PbStatsView::isStatsCommand(command)
                || PbFileManager::isCommand(command) || PbWifiTransfer::isCommand(command)
                || PbTocList::isTocListCommand(command)
                || command == PB_CMD_BOOKMARK_NAME_APPLY || command == PB_CMD_BOOKMARK_NAME_CANCEL
                || command == PB_CMD_QUOTE_COMMENT_APPLY || command == PB_CMD_QUOTE_COMMENT_CANCEL
                || PbQuotes::isCommand(command)
#ifdef CR3_PAGEDOC
                || command == PB_PAGEVIEW_CMD_MARK_NAME_APPLY || command == PB_PAGEVIEW_CMD_MARK_NAME_CANCEL
#endif
#ifdef POCKETBOOK_PRO
                || PbKosync::isKosyncCommand(command)
#endif
                ) {
            _pending = NULL;
            _wm->postCommand(command, params);
            _wm->closeWindow( this );
            return true;
        }
        if (command == MCMD_GO_PAGE_APPLY || command == GCMD_PASS_TO_PARENT)
            _pending = NULL;
        return CRPocketBookInkViewWindow::onCommand(command, params);
    }
    virtual bool onTouch( int x, int y, CRGUITouchEventType evType )
    {
        if (!_opened)
            return true; // rest of the tap that opened the keyboard
        // The keyboard is gone without calling back: get out of the way.
        CRLog::info("Keyboard placeholder: touch after the keyboard closed, closing placeholder");
        _pending = NULL;
        return CRPocketBookInkViewWindow::onTouch(x, y, evType);
    }
    virtual bool onKeyPressed( int key, int flags )
    {
        if (!_opened)
            return true;
        _pending = NULL;
        return CRPocketBookInkViewWindow::onKeyPressed(key, flags);
    }
};

CRPocketBookKeyboardWindow * CRPocketBookKeyboardWindow::_pending = NULL;

// pbMessageLater: the message waits for the window of the command to be drawn (the owner: "a
// window appears for a moment and is gone", the message that a catalog wants a login)
static lString8 pbLaterTitle, pbLaterText;
static int pbLaterIcon = 0, pbLaterTimeout = 0;

static void pbMessageLaterTimer()
{
    Message(pbLaterIcon, const_cast<char *>(pbLaterTitle.c_str()), const_cast<char *>(pbLaterText.c_str()),
            pbLaterTimeout);
}

void pbMessageLater(int icon, const char * title, const char * text, int timeout)
{
    pbLaterIcon = icon;
    pbLaterTitle = title;
    pbLaterText = text;
    pbLaterTimeout = timeout;
    SetWeakTimer("PbMessageLater", pbMessageLaterTimer, 150);
}

bool pbNetConnecting = false;

int pbNetConnect()
{
    pbNetConnecting = true;
    const int rc = NetConnect(NULL);
    pbNetConnecting = false;
    return rc;
}

void pbOpenKeyboard(const char * title, char * buffer, int maxlen, void (*handler)(char *), int flags)
{
    CRPocketBookWindowManager::instance->activateWindow(
        new CRPocketBookKeyboardWindow(CRPocketBookWindowManager::instance, title, buffer, maxlen, handler, flags));
}

// The name of a bookmark of a book being typed (PB_CMD_BOOKMARK_NAME, PB_CMD_BOOKMARK_NEW): the
// place of the bookmark in the list, the mode the list was in, whether the bookmark is set when
// the keyboard is confirmed, and the text of the keyboard.
static int pbBookmarkNamePlace = 0;
static bool pbBookmarkNameGoMode = true;
static bool pbBookmarkNameNew = false;
static bool pbBookmarkNameThere = false; // the page shown had its bookmark: none is set, that one is named
static char pbBookmarkNameText[PB_MARK_NAME_MAX + 8];

// The keyboard gives the text typed, or no text at all (NULL) when it was left. A new bookmark is
// set by a confirmed keyboard also when nothing was typed (the owner: the name may be left out,
// Enter alone sets the bookmark as it was set before). The name of a bookmark that is there is
// changed by a text only: nothing typed leaves it as it is.
static void pbBookmarkNameTyped(char * s)
{
    CRLog::info("bookmark name: the keyboard gave %s", s == NULL ? "no text (it was left)" : *s ? "a text" : "an empty text");
    bool confirmed = pbBookmarkNameNew ? s != NULL : (s != NULL && *s);
    if (s == NULL)
        pbBookmarkNameText[0] = 0;
    executeCommand(confirmed ? PB_CMD_BOOKMARK_NAME_APPLY : PB_CMD_BOOKMARK_NAME_CANCEL, 0);
}

// The comment of a citation of the open book being typed (PB_CMD_QUOTE_COMMENT).
static int pbQuotePlace = 0;
static lString32 pbQuoteStart;      // where it begins: the number alone could be that of another one by then
static bool pbQuoteFromList = false;
static char pbQuoteCommentText[PB_QUOTE_COMMENT_MAX + 8];

static void pbQuoteCommentTyped(char * s)
{
    CRLog::info("comment of a citation: the keyboard gave %s", s == NULL ? "no text (it was left)" : *s ? "a text" : "an empty text");
    executeCommand(s != NULL ? PB_CMD_QUOTE_COMMENT_APPLY : PB_CMD_QUOTE_COMMENT_CANCEL, 0);
}

static CRBookmark * pbQuoteTyped(LVDocView * view)
{
    CRFileHistRecord * rec = view->getCurrentFileHistRecord();
    CRBookmark * bmk = rec != NULL && pbQuotePlace >= 0 && pbQuotePlace < rec->getBookmarks().length() ? rec->getBookmarks()[pbQuotePlace] : NULL;
    return bmk != NULL && bmk->isQuote() && (pbQuoteStart.empty() || bmk->getStartPos() == pbQuoteStart) ? bmk : NULL;
}

class CRPbDictionaryDialog;
class CRPbDictionaryMenu;

class CRPbDictionaryView : public CRViewDialog
{
private:
    CRPbDictionaryDialog *_parent;
    CRPbDictionaryMenu *_dictMenu;
    // the dictionary of the window: a .dic or a StarDict one, NULL when none opens;
    // with "Selected dictionaries" it is the one whose word list the list button shows
    PbDictSource *_dict;
    // "Selected dictionaries" is chosen: every lookup goes through the checked dictionaries
    bool _selectedDicts;
    // settings of the open list of dictionaries: the choice is read from here when it closes
    // (getNewProps() makes a new copy on every call, so a choice written there can get lost)
    CRPropRef _dictMenuProps;
    lString32 _word;
    lString32 _searchPattern;
    bool _active;
    int _selectedIndex;
    int _itemsCount;
    LVImageSourceRef _toolBarImg;
    // the last action came from the touch screen: no key cursor on the toolbar
    bool _touchUsed;
    // toolbar button under the finger, drawn inverted until the finger is lifted; 0 when none
    int _pressedIndex;
    // where the finger went down in the window: a vertical swipe turns the article or list page
    int _swipeX;
    int _swipeY;
    int _translateResult;
    // the word that starts the word list when the list button is pressed
    bool _haveNewWord;
    lString8 _newWord;
    lString8 _newTranslation;
private:
    void searchDictionary();
    bool openDictionary(const lString32 & id);
    bool translateMulti(const lString32 &w);
    void openListWord(const lString8 & word, const lString8 & translation);
    bool getToolbarRect(lvRect & rc, int & slotWidth, int & imageHeight);
    int toolbarButtons(int * buttons);
protected:
    virtual void selectDictionary();
    virtual void launchDictBrowser(const char *urlBase);
    virtual void onDictionarySelect();
    virtual bool onItemSelect();
public:
    CRPbDictionaryView(CRGUIWindowManager * wm, CRPbDictionaryDialog *parent);
    virtual ~CRPbDictionaryView();
    virtual void draw();
    virtual void translate(const lString32 &w);
    virtual lString8 createArticle(const char *word, const char *translation);
    lString8 createArticleBody(const char *translation);
    virtual bool onCommand( int command, int params );

    virtual bool onTouchEvent( int x, int y, CRGUITouchEventType evType );
    //{
    //  CRLog::trace("CRPbDictionaryView::onTouchEvent( %d, %d, %d )", x, y, int( evType ) );
    //  return CRViewDialog::onTouchEvent( x, y, evType );
    //}

    lString32 detectDictionaryRedirectFor(const char* translation);

    void doActivate();
    void doDeactivate();
    void setTouchMode(bool touch) { _touchUsed = touch; }
    int getCurItem() { return _selectedIndex; }
    void setTranslation(lString8 translation);
    void setCurItem(int index);
    /// Left and Right of the keys: along the title as it is drawn (toolbarButtons)
    void stepItem(int delta);
    virtual void drawTitleBar();
    virtual void Update();
    bool isArticleListActive();
    void closeDictionary();
    virtual void setRect( const lvRect & rc );
    void scheduleDictListUpdate(const lString8 & word, const lString8 & translation)
    {
        if (!_haveNewWord) {
            _haveNewWord = true;
            _newWord = word;
            _newTranslation = translation;
        }
    }
    PbDictSource * getDictionary() { return _dict; }
    virtual void reconfigure( int flags );
    int getDesiredHeight();
    virtual bool isDirty();
    virtual void clearSelection() { _word.clear(); }
    void noTranslation();
    /// the search of a word typed on the keyboard (a page of the original without text)
    void openSearch() { searchDictionary(); }
};

class CRPbDictionaryMenuItem : public CRMenuItem
{
private:
    // copies: the next lookup may reuse the memory the dictionary returned
    lString8 _word;
    lString8 _translation;
    lString32 _word16;
    lString32 _translation16;
protected:
    lString32 createItemValue(const char *_translation);
public:
    CRPbDictionaryMenuItem(CRMenu * menu, int id, const lString8 & word, const lString8 & translation);
    virtual void Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected );
    const lString8 & getWord() { return _word; }
    const lString8 & getTranslation() { return _translation; }
};

class CRPbDictionaryMenu : public CRMenu
{
private:
    CRPbDictionaryView *_parent;
    // font of the rows, percent of the size of the skin (Dictionary settings: Font size of the word list)
    int _fontScale;
protected:
    virtual void drawTitleBar() { _parent->drawTitleBar(); }
    // the word whose article is shown
    virtual int markedRow() { return _selectedItem; }
public:
    CRPbDictionaryMenu(CRGUIWindowManager * wm, CRPbDictionaryView *parent);
    virtual const lvRect & getRect() { return _rect; }
    virtual bool onCommand( int command, int params = 0 );
    virtual void setCurItem(int nItem);
    bool newPage(const lString8 & word, const lString8 & translation);
    bool nextPage();
    bool prevPage();
    int getTopItem() { return _topItem; }
    int getSelectedItem() { return _selectedItem; }
    lString8 getCurItemWord();
    lString8 getCurItemTranslation();
    // Index of the list item drawn at screen row y, or -1 (uses the same geometry as CRMenu::drawClient).
    int itemIndexAt(int y);
    // How many whole list rows fit into the dictionary window. The min-item-count of the skin is not
    // a lower limit: a row that does not fit is drawn over the book page under the window.
    int fittingPageItems();
    // Row height by the font of the skin and the font size of the dictionary settings, before the
    // rows are stretched over the client area.
    int baseItemHeight() { return CRMenu::getMaxItemSize().y * 3 / 4 * _fontScale / 100; }
    // The font of a part of a row: the one of its skin at the size of the dictionary settings.
    LVFontRef rowFont(CRRectSkinRef skin);
    int getPageInItemCount()
    {
        CRMenuSkinRef skin = getSkin();
        if ( !skin.isNull() )
           return skin->getMinItemCount();

        return 0;
    }
    virtual void draw();
    /// The rows end before the arrows that turn the page of the list (arrowsRect).
    virtual bool getClientRect( lvRect & rc );
    /// The strip with the arrows at the right of the list; false: there is none (without a touch screen).
    bool arrowsRect( lvRect & rc );
    // the window of the dictionary inverts itself with the list in it
    virtual bool darkAtNight() { return false; }
    virtual bool buttonsDark() { return _wm->nightMode(); }
    void invalidateMenu()
    {
        _pageUpdate = true;
        setDirty();
    }
    virtual void reconfigure( int flags );
    virtual lvPoint getMaxItemSize();
};

static void translate_timer()
{
    CRLog::trace("translate_timer()");
    if (pbBookWindowGone)
        return;
    pbGlobals->translateTimerExpired();
    CRPocketBookWindowManager::instance->onCommand(PB_CMD_TRANSLATE, 0);
}

class CRPbDictionaryProxyWindow;

class CRPbDictionaryDialog : public CRGUIWindowBase
{
    friend class CRPbDictionaryProxyWindow;
protected:
    CRViewDialog * _docwin;
    LVDocView * _docview;
    LVPageWordSelector * _wordSelector;
    CRPbDictionaryView * _dictView;
    bool _dictViewActive;
    bool _autoTranslate;
    bool _wordTranslated;
    lString32 _selText;
    lString8 _prompt;
protected:
    virtual void draw();
    void endWordSelection();
    bool isWordSelection() { return _wordSelector!=NULL; }
    void onWordSelection(bool translate=true);
    void selectWordOnCurrentPage(bool translate, bool fromEnd = false);
    bool turnBookPage(int command, int params);
    bool _docDirty;
    int _curPage;
    int _lastWordX;
    int _lastWordY;
    // where the finger went down over the book text, to tell a swipe from a tap
    int _touchDownX;
    int _touchDownY;
    // the finger went down in the dictionary window: the window gets the touch until it is lifted,
    // also where the finger leaves the window
    bool _touchInDictView;
    // the finger went down over the book: the book gets the touch until it is lifted, also where
    // the window comes under the finger
    bool _touchOnBook;
#ifdef CR3_PAGEDOC
    // The window over the pages of a PDF or a DjVu (its words: PbPageWindow::dictWord*), NULL over a
    // book. Set every time the window is shown (showDictDialog).
    PbPageWindow * _pages;
#endif
    bool overPages() const
    {
#ifdef CR3_PAGEDOC
        return _pages != NULL;
#else
        return false;
#endif
    }
    /// over the pages: the word chosen there is the word of the window
    void onPageWord(bool translate);
public:
#ifdef CR3_PAGEDOC
    void setPages(PbPageWindow * pages) { _pages = pages; }
#endif
    CRPbDictionaryDialog(CRGUIWindowManager * wm) : CRGUIWindowBase(wm), _docwin(NULL), _docview(NULL),
        _dictView(NULL), _dictViewActive(false), _autoTranslate(false), _wordTranslated(false), _docDirty(false),
        _curPage(0), _lastWordX(0), _lastWordY(0), _touchDownX(-1), _touchDownY(-1), _touchInDictView(false), _touchOnBook(false)
    {
#ifdef CR3_PAGEDOC
        _pages = NULL;
#endif
        _wordSelector = NULL;
        _fullscreen = true;
        CRGUIAcceleratorTableRef acc = _wm->getAccTables().get("dict");
        if ( acc.isNull() )
            acc = _wm->getAccTables().get("dialog");
        setAccelerators( acc );
    }
    CRPbDictionaryDialog( CRGUIWindowManager * wm, CRViewDialog * docwin,  lString8 css);
    virtual ~CRPbDictionaryDialog() {
        if (_wordSelector) {
            delete _wordSelector;
            _wordSelector = NULL;
        }
        if (_dictView) {
            delete _dictView;
            _dictView = NULL;
        }
    }
    /// returns true if command is processed
    virtual bool onCommand( int command, int params );
    virtual void activateDictView(bool active)
    {
        if (_dictViewActive != active) {
            _dictViewActive = active;
            if (!active && isWordSelection() && !overPages())
                _wordSelector->moveBy(DIR_ANY, 0);
            setDocDirty();
            Update();
        }
    }
    virtual void startWordSelection();
    virtual void startWordSelection(lvPoint &pt);
    virtual void Update();
    virtual bool isDocDirty() { return _docDirty; }
    virtual void setDocDirty() { _docDirty = true; }
    virtual void reconfigure( int flags )
    {
        CRGUIWindowBase::reconfigure(flags);
        _dictView->reconfigure(flags);
    }
    virtual bool isSelectingWord()
    {
        return (!_autoTranslate && !_wordTranslated);
    }
    virtual bool onTouchEvent( int x, int y, CRGUITouchEventType evType )
    {
      CRLog::trace("CRPbDictionaryDialog::onTouchEvent( %d, %d, %d )", x, y, int( evType ) );

        if( CRTOUCH_MULTI_TOUCH == evType ) {
            return false;
        }

        lvPoint pt (x, y);

        if (CRTOUCH_DOWN == evType) {
            _touchInDictView = _dictView->getRect().isPointInside(pt);
            _touchOnBook = !_touchInDictView;
        }
        // A touch that began over the book stays a touch of the book where the window has come
        // under the finger meanwhile (the word chosen at the touch moves the window to the other
        // half of the screen): the window took the lift of the finger for a tap on its article
        // or on its word list.
        const bool inWindow = !_touchOnBook && _dictView->getRect().isPointInside(pt);
        if (CRTOUCH_UP == evType)
            _touchOnBook = false;
        if (_touchInDictView && !inWindow)
        {
            // a swipe that started in the window and ends over the book: no word is selected
            if (CRTOUCH_UP == evType)
                _touchInDictView = false;
            return _dictView->onTouchEvent(x, y, evType);
        }
        if (inWindow)
        {
            _touchDownX = _touchDownY = -1;
            if (CRTOUCH_UP == evType)
                _touchInDictView = false;
            _dictView->setTouchMode(true);
            if (!_dictViewActive)
            {
                activateDictView(true);
                _dictView->doActivate();
            }
            CRLog::trace(" CRPbDictionaryDialog::onTouchEvent(...) _dictView->onTouchEvent()" );

            return _dictView->onTouchEvent(x, y, evType);
        }
        else
        if (CRTOUCH_DOWN == evType && _dictViewActive)
        {
            _dictView->doDeactivate();
        }

        // A horizontal swipe over the book text turns the page, the dictionary window stays open
        if (CRTOUCH_DOWN == evType) {
            _touchDownX = x;
            _touchDownY = y;
        } else if (_touchDownX >= 0) {
            int dx = x - _touchDownX;
            int dy = y - _touchDownY;
            int swipeWidth = _wm->getScreen()->getWidth() / 5;
            if (abs(dx) > abs(dy) && abs(dx) > swipeWidth / 2) {
                if (CRTOUCH_UP == evType) {
                    _touchDownX = _touchDownY = -1;
                    if (abs(dx) > swipeWidth)
                        return turnBookPage((dx < 0) != pbTurnsRightToLeft() ? DCMD_PAGEDOWN : DCMD_PAGEUP, 1);
                }
                // no word selection while the finger is swiping
                return true;
            }
            // a vertical swipe over the book selects no word either, so the window does not jump
            // to the other half of the screen (its place is a display setting)
            if (abs(dy) > abs(dx) && abs(dy) > swipeWidth / 2) {
                if (CRTOUCH_UP == evType)
                    _touchDownX = _touchDownY = -1;
                return true;
            }
            if (CRTOUCH_UP == evType)
                _touchDownX = _touchDownY = -1;
        }

#ifdef CR3_PAGEDOC
        if (_pages != NULL) {
            // the word of the text layer under the finger, or the nearest one
            if (!_pages->dictWordAt(x, y))
                return true;
            onPageWord(false);
            if (CRTOUCH_UP == evType)
                _wm->onCommand(PB_CMD_TRANSLATE, 0);
            return true;
        }
#endif
        ldomXPointer p = _docview->getNodeByPoint( pt );
        if ( !p.isNull() )
        {
            pt = p.toPoint();
            _wordSelector->selectWord(pt.x, pt.y);
            onWordSelection( false );
            if ( CRTOUCH_UP == evType )
                _wm->onCommand(PB_CMD_TRANSLATE, 0);
            return true;
        }
        return false;
    }
};

// PB_DICT_POSITION_* of the display settings
static int pbDictWindowPosition();

class CRPbDictionaryProxyWindow : public CRPbDictionaryDialog
{
private:
    CRPbDictionaryDialog *_dictDlg;
protected:
    virtual void draw() { _dictDlg->draw(); }
public:
    CRPbDictionaryProxyWindow(CRPbDictionaryDialog * dictDialog)
        : CRPbDictionaryDialog(dictDialog->getWindowManager() /*, dictDialog->_docwin, lString8()*/), _dictDlg(dictDialog)
/*        : CRPbDictionaryDialog(dictDialog->getWindowManager(), dictDialog->_docwin, lString8::empty_str), _dictDlg(dictDialog) */
    {
        _dictDlg->_wordTranslated = _dictDlg->_dictViewActive = false;
        _dictDlg->_selText.clear();
        CRPocketBookScreen::instance->setForceSoftUpdate(true);
        lvRect rect = _wm->getScreen()->getRect();
        _dictDlg->setRect(rect);
        if (pbDictWindowPosition() == PB_DICT_POSITION_TOP)
            rect.bottom = rect.top + _dictDlg->_dictView->getDesiredHeight();
        else
            rect.top = rect.bottom - _dictDlg->_dictView->getDesiredHeight();
        _dictDlg->_dictView->setRect(rect);
        _dictDlg->_dictView->reconfigure(0);
    }
    virtual ~CRPbDictionaryProxyWindow()
    {
        CRPocketBookScreen::instance->setForceSoftUpdate(false);
    }
    virtual void activateDictView(bool active)
    {
        _dictDlg->activateDictView(active);
    }
    virtual bool onCommand( int command, int params )
    {
        if (command == MCMD_CANCEL) {
            _dictDlg->_docview->clearSelection();
            _wm->closeWindow( this );
            return true;
        }
        return _dictDlg->onCommand(command, params);
    }
    virtual void startWordSelection()
    {
        _dictDlg->setDocDirty();
        _dictDlg->startWordSelection();
    }
    virtual void startWordSelection(lvPoint &pt)
    {
        _dictDlg->setDocDirty();
        _dictDlg->startWordSelection(pt);
    }
    virtual void Update()
    {
        _dictDlg->Update();
    }
    virtual bool isDocDirty()
    {
        return _dictDlg->isDocDirty();
    }
    virtual void setDocDirty()
    {
        _dictDlg->setDocDirty();
    }
    virtual void reconfigure( int flags )
    {
        _dictDlg->reconfigure(flags);
    }
    virtual bool isSelectingWord()
    {
        return _dictDlg->isSelectingWord();
    }
    virtual void setDirty()
    {
        _dictDlg->setDirty();
    }
    virtual bool isDirty()
    {
        return _dictDlg->isDirty();
    }
    virtual void setVisible( bool visible )
    {
        _dictDlg->setVisible(visible);
    }
    virtual bool isVisible() const
    {
        return _dictDlg->isVisible();
    }
    virtual const lvRect & getRect()
    {
        return _dictDlg->getRect();
    }
    virtual void activated()
    {
        _dictDlg->activated();
    }
    virtual bool onTouchEvent(int x, int y, CRGUITouchEventType type)
    {
        return _dictDlg->onTouchEvent(x, y, type);
    }
};

#ifdef CR3_PAGEDOC
// A long tap on a picture that is a link: the picture on the whole screen, or the link.
static LVImageSourceRef pbPictureAsked;

// The action "Pictures of the page": a reader without a touch screen has no long tap to put on a picture. The first
// picture of the page, and the next one each time after it.
static void pbOpenPagePicture(CRGUIWindowManager * wm, LVDocView * view)
{
    static int lastPage = -1, lastShown = -1;
    std::vector<LVImageSourceRef> pictures;
    std::vector<ldomNode *> nodes;
    // (a picture worth a window is a twelfth of the width or more on one side: no smaller step is needed)
    const int step = ScreenWidth() / 14;
    for (int y = step / 2; y < view->GetHeight(); y += step)
        for (int x = step / 2; x < view->GetWidth(); x += step) {
            LVImageSourceRef picture = view->getImageByPoint(lvPoint(x, y));
            if (!PbImageWindow::worthShowing(picture, ScreenWidth()))
                continue;
            ldomXPointer at = view->getNodeByPoint(lvPoint(x, y));
            if (at.isNull() || std::find(nodes.begin(), nodes.end(), at.getNode()) != nodes.end())
                continue;
            nodes.push_back(at.getNode());
            pictures.push_back(picture);
        }
    if (pictures.empty()) {
        Message(ICON_INFORMATION, const_cast<char *>("CoolReader"), const_cast<char *>(_("No pictures on this page")), 2000);
        return;
    }
    const int page = view->getCurPage();
    lastShown = page == lastPage ? (lastShown + 1) % (int)pictures.size() : 0;
    lastPage = page;
    PbImageWindow::open(wm, pictures[lastShown]);
}
static imenu picture_linkMenu[] = {
    {ITEM_ACTIVE, PB_CMD_VIEW_PICTURE, NULL, NULL},
    {ITEM_ACTIVE, MCMD_GO_LINK, NULL, NULL},
    { 0, 0, NULL, NULL }
};
#endif

static imenu link_contextMenu[] = {
    {ITEM_ACTIVE, MCMD_GO_LINK, NULL, NULL},
    {ITEM_ACTIVE, PB_CMD_NONE, NULL, NULL},
    { 0, 0, NULL, NULL }
};

bool pbOpenBookOfManager(const lString32 & path);

class CRPocketBookDocView : public V3DocViewWin {
private:
    ibitmap *_bm3x3;
    const char *_strings3x3[9];
    int _quick_menuactions[9];
    tocentry *_toc;
    int _tocLength;
    CRPbDictionaryDialog * _dictDlg;
    bool _rotatetimerset;
    bool _lastturn;
    int _gsUpright;       // sign of y in the upright portrait position, 0 while unknown
    int _gsCandidate;     // orientation the device is turned to, -1 when none
    int _gsCount;         // sensor readings in a row that showed it
    bool _gsEvents;       // the firmware sends EVT_ORIENTATION: no polling
    int _gsTicks;         // sensor readings so far, for the log
    int _gsLastX, _gsLastY, _gsLastZ, _gsLastReason;
    int _gsLastSensor;    // last GetGSensorOrientation value, for the log
    bool _gsEnabledByUs;  // the sensor was off and CoolReader turned it on: off again at exit
    bool _gsFromFirmware; // the last orientation came from the firmware, not from the raw values
    int _gsReported;      // orientation of the device the screen followed last, -1 before the first one
    bool _gsRawOk;        // ReadGSensor gives the raw values (it does not on firmware 6.x)
    bool _gsPolling;      // the polling timer was started
    long long _gsLastTick; // moment of pbPerfNow() the polling timer came last
    int _pausedRotation;
    bool _pauseRotationTimer;
    int  m_goToPage;
    bool _restore_globOrientation;
    bool m_skipEvent;
    bool m_saveForceSoft;
    bool m_bmFromSkin;
    lString32 m_link;
    void freeContents()
    {
        for (int i = 0; _toc != NULL && i < _tocLength; i++) {
            if (_toc[i].text)
                free(_toc[i].text);
        }
        free(_toc);
        _toc = NULL;
        _tocLength = 0;
    }
    void switchToRecentBook(int index)
    {
        LVPtrVector<CRFileHistRecord> & files = _docview->getHistory()->getRecords();
        if ( index >= 1 && index < files.length() ) {
            CRFileHistRecord * file = files.get( index );
            lString32 fn = file->getFilePathName();
            if ( LVFileExists(fn) ) {
                // Actually book opened in openRecentBook() we are in truble if it will fail
                pbGlobals->saveState(getDocView()->getCurPage(), getDocView()->getPageCount());
                pbGlobals->setFileName(fn);
            }
        }
    }
protected:
    LVImageSourceRef getQuickMenuImage()
    {
        const char *lang = pbGlobals->getLang();

        if ( lang && lang[0] ) {
            lString32 imgName("cr3_pb_quickmenu_$1.png");
            imgName.replaceParam(1, cs32(lang));
            CRLog::debug("Quick menu image name: %s",UnicodeToLocal(imgName).c_str());
            LVImageSourceRef img = _wm->getSkin()->getImage(imgName);
            if ( !img.isNull())
                return img;
        }
        return _wm->getSkin()->getImage(U"cr3_pb_quickmenu.png");
    }

    ibitmap * getQuickMenuBitmap() {
        if (_bm3x3 == NULL) {
            LVImageSourceRef img = getQuickMenuImage();
            if ( !img.isNull() ) {
                _bm3x3 = LVImageSourceRef_to_ibitmab(img);
                m_bmFromSkin = true;
            } else
                _bm3x3 = GetResource(const_cast<char*>(PB_QUICK_MENU_BMP_ID), NULL);

            if (_bm3x3 == NULL)
                _bm3x3 = NewBitmap(128, 128);
            CRGUIAcceleratorTableRef menuItems = _wm->getAccTables().get(lString32("quickMenuItems"));
            int count = 0;
            if ( !menuItems.isNull() && menuItems->length()>1 ) {
                for (int i=0; i < menuItems->length(); i++) {
                    const CRGUIAccelerator * acc = menuItems->get( i );
                    int cmd = acc->commandId;
                    int param = acc->commandParam;
                    if (cmd == PB_CMD_NONE) {
                         _strings3x3[count] = TR("@Menu");
                         _quick_menuactions[count++] = 0;
                    } else {
                        _strings3x3[count] = getCommandName( cmd, param );
                        _quick_menuactions[count++] =
                            CRPocketBookWindowManager::instance->getPocketBookCommandIndex( cmd, param );
                    }
                }
            }
            if ( 9 != count) {
                lString8 menuTextId(PB_QUICK_MENU_TEXT_ID);
                for (int i = 0; i < 9; i++) {
                    menuTextId[PB_QUICK_MENU_TEXT_ID_IDX] = '0' + i;
                    _strings3x3[i] = GetThemeString((char *)menuTextId.c_str(), (char *)def_menutext[i]);
                }
                lString8 menuActionId(PB_QUICK_MENU_ACTION_ID);
                for (int i = 0; i < 9; i++) {
                    menuActionId[PB_QUICK_MENU_ACTION_ID_IDX] = '0' + i;
                    char *action = (char*)GetThemeString((char *)menuActionId.c_str(), (char *)def_menuaction[i]);
                    _quick_menuactions[i] = CRPocketBookWindowManager::instance->getPocketBookCommandIndex(action);
                }
            }
        }
        return _bm3x3;
    }

    // Lays the windows out for the canvas the firmware gives now. The orientation and the size
    // are asked from the firmware after it was told to turn the screen: when it does not turn
    // it, or turns it back, a page laid out for one orientation is not copied to the canvas of
    // the other one (the left part of a landscape page over noise on a portrait screen).
    bool reconfigureToCanvas()
    {
        cr_rotate_angle_t oldOrientation = CRPocketBookWindowManager::instance->getScreenOrientation();
        cr_rotate_angle_t newOrientation = pocketbook_orientations[GetOrientation()];
        int dx = ScreenWidth();
        int dy = ScreenHeight();
        if (oldOrientation == newOrientation && dx == _wm->getScreen()->getWidth() &&
                dy == _wm->getScreen()->getHeight())
            return false;
        CRLog::info("screen: orientation %d -> %d, canvas %d x %d (windows were laid out for %d x %d)",
                    (int)oldOrientation, (int)newOrientation, dx, dy,
                    _wm->getScreen()->getWidth(), _wm->getScreen()->getHeight());
        _wm->reconfigure(dx, dy, newOrientation);
        return true;
    }

    // The firmware changed the canvas without telling CoolReader: the windows follow it. Its
    // size, or its orientation alone: with the sensor on the firmware turns the screen over
    // (0 <-> 180) itself and sends nothing, the page stayed upside down until something drew it.
    void syncCanvas()
    {
        int orientation = GetOrientation();
        if (ScreenWidth() == _wm->getScreen()->getWidth() && ScreenHeight() == _wm->getScreen()->getHeight() &&
                (orientation < 0 || orientation > 3 ||
                 pocketbook_orientations[orientation] == CRPocketBookWindowManager::instance->getScreenOrientation()))
            return;
        if (reconfigureToCanvas())
            _wm->update(true);
    }

    /// ofPages: the turn for the pages of a PDF or a DjVu with an orientation of their own
    /// (PB_CMD_ROTATE_FOR_PAGES), and back from it.
    bool rotateApply(int params,  bool saveOrient = true, bool ofPages = false)
    {
        int orient = GetOrientation();
        CRLog::info("rotation chosen by hand: %d, screen orientation %d, global orientation %d, keeporient %d",
                    params, orient, GetGlobalOrientation(), pbGlobals->getKeepOrientation());
        if (orient == params)
            return true;
        // The orientation of the pages of a PDF or a DjVu is that of the program only. With
        // "keeporient" 0 or 2 a turn is the orientation of the whole reader (SetGlobalOrientation):
        // for the pages it stayed after the program was left from them, where the turn back is
        // only posted and never done, and the library and the next book came turned.
        bool ownOfPages = ofPages;
#ifdef CR3_PAGEDOC
        ownOfPages = ownOfPages || (PbPageWindow::instance != NULL
                                    && getProps()->getIntDef(PROP_POCKETBOOK_PAGES_ORIENTATION, -1) >= 0);
#endif
        if (params == -1 || (!ownOfPages && (pbGlobals->getKeepOrientation() == 0 || pbGlobals->getKeepOrientation() == 2))) {
            SetGlobalOrientation(params);
        } else {
            SetOrientation(params);
        }
        cr_rotate_angle_t oldOrientation = pocketbook_orientations[orient];
        cr_rotate_angle_t newOrientation = pocketbook_orientations[GetOrientation()];
        bool pagesOwn = false;
#ifdef CR3_PAGEDOC
        // over the pages of a file with an orientation of their own, a turn chosen by hand is the
        // new orientation of the pages; that of the books stays
        if (saveOrient && PbPageWindow::instance != NULL
                && getProps()->getIntDef(PROP_POCKETBOOK_PAGES_ORIENTATION, -1) >= 0) {
            CRPropRef newProps = getNewProps();
            newProps->setInt(PROP_POCKETBOOK_PAGES_ORIENTATION, newOrientation);
            applySettings();
            saveSettings(lString32::empty_str);
            pagesOwn = true;
        }
#endif
        if (saveOrient && !pagesOwn) {
            CRPropRef newProps = getNewProps();
            newProps->setInt(PROP_POCKETBOOK_ORIENTATION, newOrientation);
            applySettings();
            saveSettings(lString32::empty_str);
        }
        reconfigureToCanvas();
        if ((oldOrientation & 1) == (newOrientation & 1))
            _wm->update(true);

        return true;
    }

    bool quickMenuApply(int params)
    {
        if (params >= 0 && params < 9) {
            int index = _quick_menuactions[params];
            if (pbActions[index].commandId >= 0) {
                _wm->postCommand(pbActions[index].commandId, pbActions[index].commandParam);
            }
        } else
            // Shouldn't happen
            CRLog::error("Unexpected parameter in CRPocketBookDocView::onCommand(%d, %d)",
                         PB_QUICK_MENU_SELECT, params);
        return true;
    }

    void draw()
    {
        if (m_goToPage != -1) {
            CRRectSkinRef skin = _wm->getSkin()->getWindowSkin( U"#dialog" )->getClientSkin();
            LVDrawBuf * buf = _wm->getScreen()->getCanvas().get();
            lString32 text = lString32::itoa(m_goToPage + 1);
            lvPoint text_size = skin->measureText(text);
            lvRect rc;
            rc.left = _wm->getScreen()->getWidth() - 65;
            rc.top = _wm->getScreen()->getHeight() - text_size.y - 30;
            rc.right = rc.left + 60;
            rc.bottom = rc.top + text_size.y * 3/2;
            buf->FillRect(rc, _docview->getBackgroundColor());
            buf->Rect(rc, _docview->getTextColor());
            rc.shrink(1);
            buf->Rect(rc, _docview->getTextColor());
            skin->drawText(*buf, rc, text);
        } else {
            // for the log: was the image of the page prepared ahead or kept from before
            if (pbPerfOn()) {
                pbPerf.imageReady = _docview->isPageImageReady(0) ? 1 : 0;
                pbPerf.imageWhy = pbPagePrepareState;
                if (pbPagePrepareState == PB_PREPARE_WAITING) {
                    // the timer has not come: too early, or it does not come on this device.
                    // The times tell which; a tap or a key press starts the pause anew.
                    static char waiting[112];
                    snprintf(waiting, sizeof(waiting), "the timer has not come, %d ms after the page before was shown "
                             "(pause %d ms)", (int)((pbPerfNow() - pbPageShownAt) / 1000), pbPagePrepareDelay);
                    pbPerf.imageWhy = waiting;
                }
            }
            long long perfT0 = pbPerfNow();
            V3DocViewWin::draw();
            pbPerf.draw += pbPerfNow() - perfT0;
            if (_docview->isCurrentPageMarked()) {
                lvRect page = _wm->getScreen()->getRect();
                if (_docview->getPageheaderPosition() == 1)
                    page.top += _docview->getPageHeaderHeight();
                pbDrawRibbon(*_wm->getScreen()->getCanvas(), pbRibbonRect(page, pbScreenDpi()), _docview->getTextColor(),
                             _docview->getBackgroundColor());
            }
            // the way back after a jump (pb_returnbar.h)
            PbReturnBar & bar = pbReturnBarOfBook();
            if (bar.isShown() && bar.pageShown(_docview->getNavigationPath(), _docview->getCurPage(), pbReturnPage(_docview),
                                                   _docview->getPageCount())) {
                // (after a new layout the place under the one just reached may be on this page too)
                int to = pbReturnPage(_docview);
                while (to >= 0 && to == _docview->getCurPage()) {
                    bar.drop(to);
                    to = pbReturnPage(_docview);
                }
                if (!bar.isShown()) {
                    // (nothing to go back to)
                } else if (to < 0) {
                    bar.close();
                } else {
                    lvRect page = _wm->getScreen()->getRect();
                    if (_docview->getPageheaderPosition() == 2)
                        page.bottom -= _docview->getPageHeaderHeight();
                    bar.draw(*_wm->getScreen()->getCanvas(), page, pbScreenDpi(), _docview->pageNumberText(to),
                             _docview->getTextColor(), _docview->getBackgroundColor());
                }
            }
            // the page is timed for the reading statistics when it has gone to the screen
            if (!isStandByMode)
                pbStatsPagePending = true;
        }
    }

    bool incrementPage(int delta)
    {
        if (m_goToPage == -1) {
            m_saveForceSoft = CRPocketBookScreen::instance->setForceSoftUpdate(true);
            m_goToPage = _docview->getCurPage();
        }
        m_goToPage = m_goToPage + delta * _docview->getVisiblePageCount();
        bool res = true;
        int page_count = _docview->getPageCount();
        if (m_goToPage >= page_count) {
            m_goToPage = page_count - 1;
            res = false;
        }
        if (m_goToPage < 0) {
            m_goToPage = 0;
            res = false;
        }
        if (res)
            setDirty();
        return res;
    }

    virtual bool placeOf( const lString32 & name, lvRect & rc, lString32 & names )
    {
        return pbReturnBarOfBook().placeOf(name, rc, names) || V3DocViewWin::placeOf(name, rc, names);
    }

    virtual bool onClientTouch(lvPoint &pt, CRGUITouchEventType evType)
    {
        PbReturnBar::Part pressed;
        if (pbReturnBarOfBook().touch(pt, evType == CRTOUCH_DOWN, evType == CRTOUCH_UP, pressed)) {
            if (pressed != PbReturnBar::NONE) {
                touchPointing = 0;
                returnBar(pressed);
            }
            return true;
        }
        // TOUCH DOWN
        if( evType == CRTOUCH_DOWN ) {
            finger1.start.x = pt.x;
            finger1.start.y = pt.y;

            touchPointing = 1;
            _pinchFrom = 0;
        }

        // RELEASE / LONG TAP
        else if (CRTOUCH_UP == evType || CRTOUCH_DOWN_LONG == evType) {

            // End of pinch
            #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
            if( touchPointing == 2 ) {

                drawTemporaryZoom();
                // free(screenshot);
                touchPointing = 0;

                int zoom = int((fingersDistance.current - fingersDistance.start)/40);
                int currentFontSize = main_win->getDocView()->getFontSize();
                int newFontSize = min(max(currentFontSize + zoom, 16), 150);

                if( newFontSize != currentFontSize ) {
                    main_win->getDocView()->setFontSize(newFontSize);
                    main_win->getProps()->setInt(PROP_FONT_SIZE, main_win->getDocView()->getFontSize());
                    main_win->saveSettings(lString32::empty_str);
                }
                else {
                    CRPocketBookWindowManager::instance->update(true);
                }

                return true;
            }
            #endif

            touchPointing = 0;

            // If it should be ignored (triggered front light swipe)
            if( ignoreNextTouchRelease && CRTOUCH_DOWN_LONG != evType ) {
                ignoreNextTouchRelease = false;
                return true;
            }

            // If page turn swipe
            if( CRTOUCH_DOWN_LONG != evType && abs(finger1.start.x-pt.x) >= ScreenWidth() * MIN_PAGE_TURN_SWIPE_WIDTH &&
                CRPocketBookDocView::instance->getProps()->getIntDef(PROP_CTRL_PAGE_TURN_SWIPES, 1) == 1 ) {

                if( (finger1.start.x-pt.x > 0) != pbTurnsRightToLeft() )
                    SendEvent(main_handler, EVT_NEXTPAGE, 0, 0);
                else
                    SendEvent(main_handler, EVT_PREVPAGE, 0, 0);
                return true;
            }

            // If tap/long tap
            int tapZone = getTapZone(pt.x, pt.y, getProps());
            if( tapZone == getTapZone(finger1.start.x, finger1.start.y, getProps()) ) {
                int command = 0, param = 0;
                pbCommandForBookZone(tapZone, getProps(), CRTOUCH_DOWN_LONG == evType, command, param);

#ifdef CR3_PAGEDOC
                // A long tap on a picture shows it on the whole screen (pb_imageview.h), whatever
                // the long tap of the zone does; a letter or an ornament drawn as a picture is none.
                if (CRTOUCH_DOWN_LONG == evType) {
                    LVImageSourceRef picture = _docview->getImageByPoint(pt);
                    if (PbImageWindow::worthShowing(picture, ScreenWidth())) {
                        ldomXPointer at = _docview->getNodeByPoint(pt);
                        const lString32 href = at.isNull() ? lString32::empty_str : at.getHRef();
                        if (href.empty()) {
                            if (PbImageWindow::open(_wm, picture)) {
                                _wm->postEvent(new CRGUIUpdateEvent(true));
                                return true;
                            }
                        } else {
                            // the picture is a link: the reader chooses
                            static lString8 viewText, linkText;
                            viewText = UnicodeToUtf8(lString32(_("View the picture")));
                            linkText = UnicodeToUtf8(lString32(_("Go to the link")));
                            picture_linkMenu[0].text = const_cast<char *>(viewText.c_str());
                            picture_linkMenu[1].text = const_cast<char *>(linkText.c_str());
                            pbPictureAsked = picture;
                            m_link = href;
                            link_altParm = 0;
                            pbPopup(_wm, picture_linkMenu, PB_CMD_VIEW_PICTURE, lString32(_("Link")), handle_LinksContextMenu);
                            return true;
                        }
                    }
                }
#endif
                // A footnote is shown over the page (pb_notes.h). Its mark is small: a tap is taken two millimetres around it,
                // but not where the tap or the long tap is for the word itself.
                const int notes = getProps()->getIntDef(PROP_POCKETBOOK_NOTES_WINDOW, PB_NOTES_TAP);
                if (notes == PB_NOTES_TAP || (notes == PB_NOTES_LONG_TAP && CRTOUCH_DOWN_LONG == evType)) {
                    PbNote note;
                    const int reach = CRTOUCH_DOWN_LONG == evType || command == MCMD_DICT ? 0 : pbScreenDpi() * 2 / 25;
                    if (pbNoteAt(_docview, pt, reach, note)) {
                        PbNoteWindow::open(_wm, _docview, note);
                        return true;
                    }
                }
                // the text node under the finger is used by the dictionary, a link and a long tap only
                ldomXPointer p;
                if (command == MCMD_DICT || command == MCMD_GO_LINK || CRTOUCH_DOWN_LONG == evType)
                    p = _docview->getNodeByPoint( pt );
                if ( !p.isNull() ) {
                    if (command == MCMD_DICT) {
                        lvPoint wordPoint = p.toPoint();
                        showDictDialog(wordPoint);
                        return true;
                    }
                    if (CRTOUCH_DOWN_LONG == evType || command == MCMD_GO_LINK) {
                        m_link = p.getHRef();

                        if ( !m_link.empty() ) {
                            if (command != 0 && command != MCMD_GO_LINK) {
                                if (NULL == link_contextMenu[0].text)
                                    link_contextMenu[0].text = const_cast<char *>(getCommandName(MCMD_GO_LINK, 0));
                                link_contextMenu[1].index = command;
                                link_altParm = param;
                                link_contextMenu[1].text = const_cast<char *>(getCommandName(command, param));
                                pbPopup(_wm, link_contextMenu, MCMD_GO_LINK, lString32(_("Link")), handle_LinksContextMenu);
                                return true;
                            } else {
                                followLink(m_link);
                                return true;
                            }
                        }
                    }
                }
                if (command != 0) {
                    _wm->postCommand(command, param);
                    return true;
                }
            }
        }

        // MULTI
        #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
        else if (CRTOUCH_MULTI_TOUCH == evType && touchPointing && max(pt.x,pt.y) > 2) {

            if( CRPocketBookDocView::instance->getProps()->getIntDef(PROP_CTRL_PINCH_ZOOM, 1) == 0 ) {
                return true;
            }

            iv_mtinfo *mti;
            iv_mtinfo_54 *mti54; // iv_mtinfo changed starting with firmware 5.4

            if (inkview_GetTouchInfo && (mti = (*inkview_GetTouchInfo)())) {

                mti54 = (iv_mtinfo_54*)mti;
                bool mtinfo_new = (fw_major > 5) || (fw_major == 5 && fw_minor >= 4);
                int X1 = (mtinfo_new) ? mti54[0].x : mti[0].x;
                int Y1 = (mtinfo_new) ? mti54[0].y : mti[0].y;
                int X2 = (mtinfo_new) ? mti54[1].x : mti[1].x;
                int Y2 = (mtinfo_new) ? mti54[1].y : mti[1].y;
                float distance = sqrt((X2-X1)*(X2-X1)+(Y2-Y1)*(Y2-Y1));

                if (touchPointing == 1) {
                    if( (X1 != 0 || Y1 != 0) && (X2 != 0 || Y2 != 0) ) {

                        // a palm beside the finger stays where it is: the fingers of a pinch move
                        if (_pinchFrom <= 0)
                            _pinchFrom = distance;
                        if (fabsf(distance - _pinchFrom) < pbPinchMoves())
                            return true;
                        touchPointing = 2;
                        finger1.current.x = finger1.start.x = X1;
                        finger1.current.y = finger1.start.y = Y1;
                        finger2.current.x = finger2.start.x = X2;
                        finger2.current.y = finger2.start.y = Y2;
                        fingersDistance.start = _pinchFrom;
                        fingersDistance.current = distance;

                        // screenshot = BitmapFromScreen(0, 0, ScreenWidth(), ScreenHeight());
                    }
                } else {
                    if( !(X2+Y2 == 0 || X1+Y1 == 0 || (X1==X2 && Y1==Y2) || distance < 5) ) {

                        finger1.current.x = X1;
                        finger1.current.y = Y1;
                        finger2.current.x = X2;
                        finger2.current.y = Y2;
                        fingersDistance.current = distance;

                        drawTemporaryZoom();
                    }
                }
            }
            return true;
        }
        #endif

        // DRAG
        #ifdef POCKETBOOK_PRO_FW5
        else if( evType == CRTOUCH_MOVE && touchPointing == 1 ) {
            // A vertical drag sets the front light: the color in the left half of the screen
            // where the device has one, the brightness elsewhere (pbFrontLightSwipe, shared with
            // the pages of a PDF or a DjVu). A horizontal drag does nothing until the finger is
            // lifted: it is a page turn then.
            if( pbPinching() )
                return true;
            if( pbFrontLightSwipe(finger1.start.x, finger1.start.y, pt.x, pt.y) )
                return true;
        }
        #endif

        return false;
    }
public:
    static CRPocketBookDocView * instance;
    /// The plate that leads back: used or closed.
    void returnBar(PbReturnBar::Part part)
    {
        if (part == PbReturnBar::BACK)
            pbReturnBack(_docview);
        else
            pbReturnBarOfBook().close();
        setDirty();
        _wm->postEvent(new CRGUIUpdateEvent(false));
    }

    CRPocketBookDocView( CRGUIWindowManager * wm, lString32 dataDir )
        : V3DocViewWin( wm, dataDir ), _bm3x3(NULL), _toc(NULL), _tocLength(0), _dictDlg(NULL), _rotatetimerset(false),
        _lastturn(true), _gsUpright(0), _gsCandidate(-1), _gsCount(0), _gsEvents(false),
        _gsTicks(0), _gsLastX(0), _gsLastY(0), _gsLastZ(0), _gsLastReason(-1), _gsLastSensor(-100), _gsEnabledByUs(false), _gsFromFirmware(false), _gsReported(-1), _gsRawOk(true), _gsPolling(false), _gsLastTick(0),_pauseRotationTimer(false), m_goToPage(-1), _restore_globOrientation(false), m_skipEvent(false),
        m_bmFromSkin(false)
    {
        instance = this;
    }

    // Opens a book downloaded from an OPDS catalog, the same way a recent book is switched to.
    void openDownloadedBook(const lString32 & fn)
    {
        CRLog::info("openDownloadedBook(%s)", UnicodeToUtf8(fn).c_str());
#ifdef BACKGROUND_CACHE_FILE_CREATION
        CRPocketBookWindowManager::instance->cancelCacheSwap();
#endif
        pbGlobals->saveState(getDocView()->getCurPage(), getDocView()->getPageCount());
        savePlace();
        saveHistory(lString32::empty_str);
        pbGlobals->setFileName(fn);
        bool opened = false;
        if (!loadDocument(fn)) {
            Message(ICON_WARNING, const_cast<char*>("CoolReader"), const_cast<char*>("@Cant_open_file"), 2000);
        } else {
            pbTellTaskBook(fn, _docview->getTitle());
            opened = true;
        }
        _wm->update(true);
        if (opened)
            pbTellBookOpened();
    }

    // The files the program keeps itself: the statistics, the position in the book, the settings,
    // the history. Returns the time the statistics and the sensor were done at.
    long long saveOwnFiles()
    {
        PbStatsView::flush();
        stopGSensor();
        readingOff();
        if (_restore_globOrientation) {
            SetGlobalOrientation(-1);
            _restore_globOrientation = false;
        }
        long long perfStats = pbPerfNow();
        V3DocViewWin::closing();
#ifdef CR3_PAGEDOC
        // the picture mode: the page, the frames and the bookmarks of the PDF or DjVu file
        if (PbPageWindow::instance != NULL)
            PbPageWindow::instance->keep();
#endif
        // The book and the settings are saved: this run ends the proper way. Said before the
        // firmware is asked: the firmware may take seconds to answer, and another copy of the
        // program started in that time puts its own marker.
        unlink( PB_RUN_MARKER );
        return perfStats;
    }

    // The page of the book for the library of the firmware (libbookstate). It takes 0.35 s, and
    // 5 s when the firmware does not answer (the request waits 5000 ms; logged on InkPad 4
    // while the library was being scanned, 14 s once). That wait is in the background, after
    // the home screen is shown (the Home key, and "Close book": pbQuitViaBackground). Giving
    // the page to the firmware while the book is read instead would cost its 0.35 s at every
    // page, so it stays here.
    void tellFirmwarePage()
    {
        // (a file whose book is being made: the book window holds the one before it, or none)
        if (pbNothingOpen)
            return;
#ifdef CR3_PAGEDOC
        // the picture mode: the book window holds no book, the page is that of the PDF or DjVu file
        if (PbPageWindow::instance != NULL)
            pbGlobals->saveState(PbPageWindow::instance->page(), PbPageWindow::instance->pageCount());
        else
#endif
        pbGlobals->saveState(getDocView()->getCurPage(), getDocView()->getPageCount());
    }

    // "Close book", behind the home screen: what is not written to the files of the program
    void quitTellFirmware()
    {
        // a book closed before the pause that makes its power-off cover was over
        if (!pbNothingOpen)
            pbCoverMake();
        tellFirmwarePage();
    }

    virtual void closing()
    {
        CRLog::trace("V3DocViewWin::closing();");
#ifdef POCKETBOOK_PRO
        // "Close book" has written the files already, before the home screen was shown
        // (pbQuitViaBackground). A second write at the end of the program could go over the
        // history written by another copy of the program, started for the next book meanwhile.
        if (pbQuitStage != 0)
            return;
#endif
        long long perfClosing = pbPerfNow();
        // a book closed before the pause that makes its power-off cover was over
        pbCoverMake();
        long long perfCover = pbPerfNow();
        long long perfStats = saveOwnFiles();
        long long perfSaved = pbPerfNow();
        tellFirmwarePage();
        if (pbPerfOn())
            CRLog::info("perf: exit: power-off cover %.1f ms, statistics and sensor %.1f, settings, history and "
                        "book cache %.1f, book state of the firmware %.1f", PB_PERF_MS(perfCover - perfClosing),
                        PB_PERF_MS(perfStats - perfCover), PB_PERF_MS(perfSaved - perfStats),
                        PB_PERF_MS(pbPerfNow() - perfSaved));
        if (!exiting) {
            free(standByImage);
            CloseApp();
        }
    }

    void reconfigure( int flags )
    {
        if ( m_bmFromSkin ) {
            free(_bm3x3);
            _bm3x3 = NULL;
            m_bmFromSkin = false;
        }
        V3DocViewWin::reconfigure(flags);
    }

    bool onCommand(int command, int params)
    {
        // a jump made by the reader: the slider, the contents, a page typed, a bookmark, the beginning and the end
        PbJumpWatch jump(_docview, command == MCMD_GO_PAGE_APPLY || command == MCMD_GO_PERCENT_APPLY || command == DCMD_GO_PAGE
                                       || command == DCMD_BEGIN || command == DCMD_END || command == DCMD_BOOKMARK_GO_N
                                       || command > PB_TOC_SAFE_CMD_RANGE);
#ifdef POCKETBOOK_PRO
        // "Close book": the files are written, then the home screen; the firmware is told the
        // page behind it
        if (command == MCMD_QUIT && pbQuitViaBackground())
            return true;
#endif
        // OPDS catalog browser
        if (OpdsBrowser::isOpdsCommand(command))
            return OpdsBrowser::instance().onCommand(_wm, command, params);
        if (command == PB_CMD_OPDS_BROWSER) {
            OpdsBrowser::instance().open(_wm);
            return true;
        }
        if (command == PB_CMD_OPDS_CATALOGS) {
            // parameter 1: from the settings menu, "Back" returns there
            OpdsBrowser::instance().openCatalogs(_wm, params == 1);
            return true;
        }
        // Contents in the plain list mode
        if (PbTocList::isTocListCommand(command))
            return PbTocList::instance().onCommand(_wm, command, params);
        // Reading statistics
        if (PbStatsView::isStatsCommand(command))
            return PbStatsView::instance().onCommand(_wm, command, params);
        if (command == PB_CMD_READING_STATS) {
            PbStatsView::instance().open(_wm, params == 1);
            return true;
        }
        if (command == PB_CMD_OPENWITH_RESET) {
            // asked after the settings are closed and the page is drawn: a question is closed by
            // the program when the screen is drawn over it (pbQuestion)
            SetWeakTimer("CR3OpenWithReset", pbOpenWithResetAsk, 200);
            return true;
        }
        // the citations of all books (pb_quotes.h)
        if (PbQuotes::isCommand(command))
            return PbQuotes::instance().onCommand(_wm, command, params);
        if (command == PB_CMD_ALL_QUOTES) {
            // parameter 1: from the citations of the open book, "Back" returns there
            PbQuotes::instance().open(_wm, params == 1);
            return true;
        }
        // the file manager (pb_filemgr.h)
        if (PbFileManager::isCommand(command))
            return PbFileManager::instance().onCommand(_wm, command, params);
        // the books sent over Wi-Fi (pb_wifitransfer.h)
        if (PbWifiTransfer::isCommand(command))
            return PbWifiTransfer::instance().onCommand(_wm, command, params);
#ifdef CR3_PAGEDOC
        if (command == PB_CMD_VIEW_PICTURE) {
            LVImageSourceRef picture = pbPictureAsked;
            pbPictureAsked.Clear();
            if (!picture.isNull())
                PbImageWindow::open(_wm, picture);
            return true;
        }
#endif
#ifdef CR3_PAGEDOC
        if (command == PB_CMD_PAGE_PICTURE) {
            pbOpenPagePicture(_wm, _docview);
            return true;
        }
        if (command == PB_CMD_PAGE_VIEW) {
            if (PbPageWindow::instance != NULL)
                PbPageWindow::instance->onCommand(PB_PAGEVIEW_CMD_MENU, 0);
            return true;
        }
#endif
        if (command == PB_CMD_FILE_MANAGER) {
            if (params == 1)
                PbFileManager::instance().openAtStart(_wm);
            else
                PbFileManager::instance().open(_wm);
            return true;
        }
#ifdef CR3_PAGEDOC
        // a PDF read as a book: its pages as they are, at the place of the book
        if (command == PB_CMD_PDF_PAGES) {
            pbPdfBookToPages(_wm);
            return true;
        }
#endif
        #ifdef POCKETBOOK_PRO
        // Program update over the network
        if (PbOta::isOtaCommand(command))
            return PbOta::instance().onCommand(_wm, command, params);
        // The position sync of KOReader: its screen and the actions
        if (PbKosync::isKosyncCommand(command))
            return PbKosync::instance().onCommand(_wm, command, params);
        if (command == PB_CMD_KOSYNC) {
            PbKosync::instance().open(_wm, params == 1);
            return true;
        }
        if (command == PB_CMD_KOSYNC_PUSH) {
            PbKosync::instance().sendNow();
            return true;
        }
        if (command == PB_CMD_KOSYNC_PULL) {
            PbKosync::instance().getNow();
            return true;
        }
        #endif
        // Debugging: the log of the program
        if (PbDebug::isDebugCommand(command))
            return PbDebug::instance().onCommand(_wm, command, params);
        if (command == PB_CMD_DEBUG) {
            PbDebug::instance().open(_wm, params == 1);
            return true;
        }
        // The background of the pages
        if (PbPaperPick::isPaperPickCommand(command))
            return PbPaperPick::instance().onCommand(_wm, command, params);
        if (command == PB_CMD_PAPER) {
            PbPaperPick::instance().open(_wm, params == 1 ? command : 0);
            return true;
        }
        // Font face, font size and font weight chosen by a sample
        if (PbFontPick::isFontPickCommand(command))
            return PbFontPick::instance().onCommand(_wm, command, params);
        if (command == PB_CMD_FONT_COLOR) {
            if (pbColorScreenFound())
                PbFontPick::instance().open(_wm, PbFontPick::COLOR, params == 1, command);
            return true;
        }
        if (command == PB_CMD_FONT_FACE || command == PB_CMD_FONT_SIZE || command == PB_CMD_FONT_WEIGHT) {
            PbFontPick::instance().open(_wm, command == PB_CMD_FONT_FACE ? PbFontPick::FACE
                                             : command == PB_CMD_FONT_SIZE ? PbFontPick::SIZE : PbFontPick::WEIGHT,
                                        params == 1, command);
            return true;
        }

        #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
        if( systemPanelShown() ) {
            toggleSystemPanel();
            return true;
        }
        #endif

        switch(command) {
        case PB_CMD_MAIN_MENU:
            OpenMainMenu();
            return true;
        case PB_CMD_UPDATE_WINDOW:
            {
                bool save = CRPocketBookScreen::instance->setForceSoftUpdate(true);
                _wm->update(true, true);
                CRPocketBookScreen::instance->setForceSoftUpdate(save);
                return true;
            }
        case PB_QUICK_MENU:
            {
                CRPocketBookQuickMenuWindow *wnd = new CRPocketBookQuickMenuWindow(_wm,
                                                                                   getQuickMenuBitmap(), (const char **)_strings3x3);
                _wm->activateWindow(wnd);
            }
            return true;
        case PB_CMD_ROTATE:
            {
                CRPocketBookRotateWindow *wnd = new CRPocketBookRotateWindow(_wm);
                _wm->activateWindow(wnd);
            }
            return true;
        case PB_QUICK_MENU_SELECT:
            return quickMenuApply(params);
        case mm_Orientation:
            {
                bool saveOrientation = (params != 1525); //magic number :)
                _newProps->getInt(PROP_POCKETBOOK_ORIENTATION, params);
                rotateApply(cr_oriantations[params], saveOrientation);
                return true;
            }
        case PB_CMD_ROTATE_ANGLE_SET:
            return rotateApply(params);
#ifdef CR3_PAGEDOC
        case PB_CMD_ROTATE_FOR_PAGES:
            // the angle of the pages of a PDF or a DjVu, or back to that of the books: not saved
            // as the orientation of the books
            if (params >= 0 && params <= 3)
                rotateApply(cr_oriantations[params], false, true);
#ifdef CR3_PAGEDOC
            else
                PbPageWindow::turnForBooks();
#endif
            return true;
#endif
        case MCMD_SEARCH:
            _searchPattern.clear();
            pbOpenKeyboard("@Search", key_buffer, KEY_BUFFER_LEN, searchHandler);
            return true;
        case MCMD_SEARCH_FINDFIRST:
            _searchPattern += Utf8ToUnicode(key_buffer);
            if ( !_searchPattern.empty() && params ) {
                int pageIndex = findPagesText( _searchPattern, 0, 1 );
                if (pageIndex == -1)
                    pageIndex = findPagesText( _searchPattern, -1, 1 );
                if ( pageIndex != -1 ) {
                    CRSelNavigationDialog * dlg = new CRSelNavigationDialog( _wm, this, _searchPattern );
                    _wm->activateWindow( dlg );
                } else
                    Message(ICON_INFORMATION, const_cast<char*>("@Search"), const_cast<char*>("@No_more_matches"), 2000);
            }
            _wm->update(false);
            return true;
        case MCMD_GO_PAGE:
            pbAskPage(_docview->getCurPage() + 1, false);
            return true;
        case MCMD_GO_PAGE_APPLY:
            if (params <= 0)
                params = 1;
            if (params > _docview->getPageCount())
                params = _docview->getPageCount();
            if (V3DocViewWin::onCommand( command, params )) {
                jump.done();    // (the page is drawn here, with the plate)
                _wm->update(true);
            }
            if (_toc)
                freeContents() ;
            return true;
        case MCMD_DICT:
            showDictDialog();
            return true;
        case PB_CMD_CONTENTS:
            showContents();
            pbLogStep("contents shown");
            return true;
        case PB_CMD_FRONT_LIGHT:
            showFrontLight();
            return true;

        #ifdef POCKETBOOK_PRO
        case PB_CMD_TASK_MANAGER:
            showTaskManager();
            return true;

        #ifndef POCKETBOOK_PRO_PRO2
        case PB_CMD_SYSTEM_PANEL:
            toggleSystemPanel();
            return true;
        #endif

        #ifdef POCKETBOOK_PRO_FW5
        case PB_CMD_FRONT_LIGHT_TOGGLE:
            toggleFrontLight();
            return true;
        case PB_CMD_OPEN_SYSTEM_PANEL:
            OpenControlPanel(NULL);
            return true;
        #endif

        case PB_CMD_LOCK_DEVICE:
            FlushEvents();
            SetWeakTimer("LockDevice", LockDevice, 350);
            return true;

        case PB_CMD_OTA_UPDATE:
        case PB_CMD_OTA_UPDATE_DEV:
            // the screen "Program update"; parameter 1: from the settings menu, "Back" returns there
            // (the second command is the test channel of the earlier versions: a switch of the screen now)
            if (PbOta::supported())
                PbOta::instance().open(_wm, params == 1);
            return true;
        #endif

        case PB_CMD_SET_BOOKMARK: {
            CRLog::trace("PB_CMD_SET_BOOKMARK");
            // The same tap zone or key takes the bookmark off again (a tester), as it does over the
            // pages of a PDF; a page gets no second bookmark. The icon of the touch menu sends this
            // for a page without one only.
            CRBookmark * there = main_win->getDocView()->currentPageIsBookmarked();
            if (there != NULL && !there->getCommentText().empty()) {
                pbAskUnmark(there->getCommentText());
                return true;
            }
            if (there == NULL)
                main_win->getDocView()->saveCurrentPageShortcutBookmark(0);
            else
                main_win->getDocView()->removeCurrentPageShortcutBookmark();
            saveHistory(lString32::empty_str);
            setDirty();     // the ribbon of the page
            _wm->postEvent(new CRGUIUpdateEvent(false));    // (the touch menu has drawn the page already)
            return true;
        }

        case PB_CMD_UNSET_BOOKMARK:
            CRLog::trace("PB_CMD_UNSET_BOOKMARK");
            main_win->getDocView()->removeCurrentPageShortcutBookmark();
            saveHistory(lString32::empty_str);
            setDirty();
            _wm->postEvent(new CRGUIUpdateEvent(false));
            return true;

        case PB_CMD_ENTER_STANDBY:
            CRLog::trace("PB_CMD_ENTER_STANDBY");
            enterStandByMode();
            return true;

        case PB_CMD_CLEAR_CACHE:
            // The engine clears its cache itself: it removes the cache files and writes the index.
            // The open book is laid out again when it is opened next time.
            if( ldomDocCache::enabled() && ldomDocCache::clear() ) {
                CRLog::trace("PB_CMD_CLEAR_CACHE: Cache cleared.");
                Message(ICON_INFORMATION, const_cast<char*>("CoolReader"),
                    _("Cache cleared."), 2000);
            }
            else {
                CRLog::trace("PB_CMD_CLEAR_CACHE: Unable to clear cache!");
                Message(ICON_WARNING, const_cast<char*>("CoolReader"),
                    _("Unable to clear cache!"), 2000);
            }
            return true;
        case PB_CMD_FULL_UPDATE:
            CRPocketBookScreen::instance->resetFullUpdateCounter();
            FullUpdate();
            return true;
        case PB_CMD_BOOKMARK_NAME:
        case PB_CMD_BOOKMARK_NEW: {
            // The name of a bookmark, from the list of the bookmarks. A tester: a bookmark is of
            // use when one can tell what it was set for. The name is the comment of the
            // bookmark, kept with it in the history file.
            //   _NAME: the keyboard with the name the bookmark of the place has.
            //   _NEW: a bookmark is being set in the place; the keyboard asks for its name first
            //         (the owner), and the bookmark is set when the keyboard is confirmed.
            pbBookmarkNameGoMode = params >= 1000;
            pbBookmarkNamePlace = params % 1000;
            pbBookmarkNameNew = command == PB_CMD_BOOKMARK_NEW;
            pbBookmarkNameText[0] = 0;
            // The page shown has its bookmark already: a second one of the same page tells
            // nothing (the owner), and the list had as many of them as places were tapped. No
            // bookmark is set then, in whatever place: the one of the page is kept where it is,
            // and the keyboard has its name, to be changed.
            pbBookmarkNameThere = false;
            if (pbBookmarkNameNew) {
                CRBookmark * there = _docview->currentPageIsBookmarked();
                if (there != NULL) {
                    pbBookmarkNameThere = true;
                    pbBookmarkNamePlace = there->getShortcut();
                }
            }
            if (!pbBookmarkNameNew || pbBookmarkNameThere) {
                CRFileHistRecord * rec = _docview->getCurrentFileHistRecord();
                CRBookmark * bm = rec != NULL ? rec->getShortcutBookmark(pbBookmarkNamePlace) : NULL;
                if (bm == NULL) {
                    showBookmarksMenu(pbBookmarkNameGoMode);
                    return true;
                }
                lString8 name = UnicodeToUtf8(bm->getCommentText());
                strncpy(pbBookmarkNameText, name.c_str(), sizeof(pbBookmarkNameText) - 1);
                pbBookmarkNameText[sizeof(pbBookmarkNameText) - 1] = 0;
            }
            pbOpenKeyboard(_("Bookmark name"), pbBookmarkNameText, sizeof(pbBookmarkNameText) - 1, pbBookmarkNameTyped);
            return true;
        }
        case PB_CMD_BOOKMARK_NAME_APPLY: {
            // one line, no spaces at its ends; spaces alone are no name
            lString32 name = Utf8ToUnicode(lString8(pbMarkNameClean(pbBookmarkNameText).c_str()));
            if (pbBookmarkNameNew) {
                // the bookmark of the page shown, as "Set bookmark" made it; the book again. A
                // page that has its bookmark keeps it: the name typed is given to it, nothing
                // typed leaves its name as it is.
                if (!pbBookmarkNameThere)
                    _docview->doCommand(DCMD_BOOKMARK_SAVE_N, pbBookmarkNamePlace);
                CRFileHistRecord * rec = _docview->getCurrentFileHistRecord();
                CRBookmark * bm = rec != NULL ? rec->getShortcutBookmark(pbBookmarkNamePlace) : NULL;
                if (bm != NULL && !name.empty())
                    bm->setCommentText(name);
                CRLog::info("bookmark name: %s the place %d, %s",
                            pbBookmarkNameThere ? "the page has its bookmark in" : "a bookmark set in", pbBookmarkNamePlace,
                            bm == NULL ? "not made" : name.empty() ? "no name typed" : "with the name typed");
                saveHistory(lString32::empty_str);
                return true;
            }
            CRFileHistRecord * rec = _docview->getCurrentFileHistRecord();
            CRBookmark * bm = rec != NULL ? rec->getShortcutBookmark(pbBookmarkNamePlace) : NULL;
            if (bm != NULL) {
                bm->setCommentText(name);
                saveHistory(lString32::empty_str);
            }
            showBookmarksMenu(pbBookmarkNameGoMode);
            return true;
        }
        case PB_CMD_BOOKMARK_NAME_CANCEL:
            // the keyboard was left: nothing is set or changed, the list again, as it was
            showBookmarksMenu(pbBookmarkNameGoMode);
            return true;
        case PB_CMD_QUOTE_COMMENT: {
            pbQuoteFromList = params >= PB_QUOTE_FROM_LIST;
            pbQuotePlace = params % PB_QUOTE_FROM_LIST;
            pbQuoteStart.clear();
            CRBookmark * bmk = pbQuoteTyped(_docview);
            if (bmk == NULL) {
                if (pbQuoteFromList)
                    _wm->postCommand(MCMD_CITES_LIST, 0);
                return true;
            }
            pbQuoteStart = bmk->getStartPos();
            snprintf(pbQuoteCommentText, sizeof(pbQuoteCommentText), "%s", pbMarkNameClean(UnicodeToUtf8(bmk->getCommentText()).c_str(), PB_QUOTE_COMMENT_MAX).c_str());
            pbOpenKeyboard(_("Comment"), pbQuoteCommentText, PB_QUOTE_COMMENT_MAX, pbQuoteCommentTyped);
            return true;
        }
        case PB_CMD_QUOTE_COMMENT_APPLY: {
            CRBookmark * bmk = pbQuoteTyped(_docview);
            if (bmk != NULL) {
                bmk->setCommentText(Utf8ToUnicode(lString8(pbMarkNameClean(pbQuoteCommentText, PB_QUOTE_COMMENT_MAX).c_str())));
                saveHistory(lString32::empty_str);
            }
        }
        // fallthrough
        case PB_CMD_QUOTE_COMMENT_CANCEL:
            // (left: the citation is saved already, its comment stays as it was)
            if (pbQuoteFromList)
                _wm->postCommand(MCMD_CITES_LIST, 0);
            return true;
        case PB_CMD_INVERT_DISPLAY:
            toggleInvertDisplay();
            return true;
        case PB_CMD_STATUS_LINE:
            toggleStatusLine();
            return true;
        case MCMD_GO_LINK:
            if (!m_link.empty()) {
                const lString32 link = m_link;
                m_link.clear();
                followLink(link);
                return true;
            }
            return showLinksDialog(false);
        case PB_CMD_MP3:
            if (params == 0)
                TogglePlaying();
            else
                OpenPlayer();
            return true;
        case PB_CMD_VOLUME:
            SetVolume(GetVolume() + params);
            return true;
        case DCMD_SAVE_TO_CACHE:
#ifdef BACKGROUND_CACHE_FILE_CREATION
            CRPocketBookWindowManager::instance->cancelCacheSwap();
#endif
            break;
        case MCMD_SWITCH_TO_RECENT_BOOK:
        case MCMD_OPEN_RECENT_BOOK: {
#ifdef BACKGROUND_CACHE_FILE_CREATION
            CRPocketBookWindowManager::instance->cancelCacheSwap();
#endif
#ifdef CR3_PAGEDOC
            // The pages of a PDF or a DjVu are shown, or are what was chosen: opened as the file manager opens a file, which
            // closes the window of the pages first and tells the firmware the page of the right file.
            savePlace();
            if (command == MCMD_SWITCH_TO_RECENT_BOOK) {
                command = MCMD_OPEN_RECENT_BOOK;
                params = pbPreviousRecord(_docview->getHistory());
            }
            {
                LVPtrVector<CRFileHistRecord> & files = _docview->getHistory()->getRecords();
                const lString32 chosen = params >= 0 && params < files.length() ? files.get(params)->getFilePathName()
                                                                               : lString32::empty_str;
                if (PbPageWindow::instance != NULL || PbPageWindow::isPageFile(chosen)) {
                    // (nothing to open: what is shown stays)
                    if (!chosen.empty() && LVFileExists(chosen))
                        pbOpenBookOfManager(chosen);
                    return true;
                }
            }
#endif
            // the book chosen in the list of the recent books, or the one read before this one
            switchToRecentBook(command == MCMD_SWITCH_TO_RECENT_BOOK ? _docview->getHistory()->previousBook() : params);
            bool handled = V3DocViewWin::onCommand( command, params );
            // the firmware learns which book the program shows now
            pbTellTaskBook(pbGlobals->getFileName(), _docview->getTitle());
            pbTellBookOpened();
            return handled;
        }
        case PB_CMD_PAGEUP_REPEAT:
        case PB_CMD_PAGEDOWN_REPEAT:
            if (m_skipEvent) {
                m_skipEvent = false;
                return false;
            }
            if (params < 1)
                params = 1;
            m_skipEvent = true;
            return incrementPage(command == PB_CMD_PAGEUP_REPEAT ? -params : params);
        case PB_CMD_REPEAT_FINISH:
            if (m_goToPage != -1) {
                CRPocketBookScreen::instance->setForceSoftUpdate(m_saveForceSoft);
                int page = m_goToPage;
                m_goToPage = -1;
                m_skipEvent = false;
                _docview->goToPage(page);
                return true;
            }
            break;
        default:
            break;
        }
        return V3DocViewWin::onCommand( command, params );
    }

    /// To the place of a link, of a footnote shown over the page too; the plate leads back (pb_returnbar.h).
    void followLink(const lString32 & link)
    {
        bool gone;
        {
            PbJumpWatch watch(_docview, true, true);
            gone = _docview->goLink(link);
        }
        if (gone) {
            setDirty();
            _wm->postEvent(new CRGUIUpdateEvent(false));
        }
    }

    bool showLinksDialog(bool backPreffered)
    {
        CRLinksDialog * dlg = CRLinksDialog::create( _wm, this, backPreffered );
        if ( !dlg )
            return false;
        dlg->setAccelerators( getDialogAccelerators() );
        _wm->activateWindow( dlg );
        return true;
    }

    CRPbDictionaryDialog *getDictDialog()
    {
        if (_dictDlg == NULL) {
            lString32 filename("dict.css");
            lString8 dictCss;
            if (_cssDir.length() > 0 && LVFileExists( _cssDir + filename ))
                LVLoadStylesheetFile( _cssDir + filename, dictCss );
            _dictDlg = new CRPbDictionaryDialog( _wm, this, dictCss );
        }
        return _dictDlg;
    }

    void showDictDialog(lvPoint &pt)
    {
#ifdef CR3_PAGEDOC
        getDictDialog()->setPages(NULL);
#endif
        CRPbDictionaryProxyWindow *dlg = new CRPbDictionaryProxyWindow(getDictDialog());
        _wm->activateWindow( dlg );
        dlg->startWordSelection(pt);
    }

    void showDictDialog()
    {
#ifdef CR3_PAGEDOC
        getDictDialog()->setPages(NULL);
#endif
        CRPbDictionaryProxyWindow *dlg = new CRPbDictionaryProxyWindow(getDictDialog());
        _wm->activateWindow( dlg );
        dlg->startWordSelection();
    }

#ifdef CR3_PAGEDOC
    /// The dictionary over the pages of a PDF or a DjVu: the word at the point of the screen
    /// (atPoint), or the first word of the screen; a page without text: the word is typed.
    void showDictOverPages(PbPageWindow * pages, bool atPoint, int x, int y)
    {
        getDictDialog()->setPages(pages);
        CRPbDictionaryProxyWindow *dlg = new CRPbDictionaryProxyWindow(getDictDialog());
        _wm->activateWindow( dlg );
        if (atPoint) {
            lvPoint pt(x, y);
            dlg->startWordSelection(pt);
        } else {
            dlg->startWordSelection();
        }
    }
#endif

    /// The entries of the contents of the engine that have a title, into _toc, with room for the
    /// entry "End" after them.
    void readContents() {
        LVPtrVector<LVTocItem, false> tocItems;
        _docview->getFlatToc(tocItems);
        _tocLength = 0;
        if (tocItems.length() == 0)
            return;
        _toc = (tocentry *) malloc((tocItems.length() + 1) * sizeof(tocentry));
        int j = 0;
        for (int i = 0; i < tocItems.length(); i++) {
            LVTocItem * item = tocItems[i];
            if (item->getName().empty())
                continue;
            _toc[j].level = item->getLevel();
            _toc[j].position = item->getPage() + 1;
            _toc[j].page = _toc[j].position;
            _toc[j].text = strdup(UnicodeToUtf8(item->getName()).c_str());
            char *p = _toc[j++].text;
            while (*p) {
                if (*p == '\r' || *p == '\n') *p = ' ';
                p++;
            }
        }
        _tocLength = j;
        if (j == 0) {
            free(_toc);
            _toc = NULL;
        }
    }

    void showContents() {
        if (_toc != NULL)
            freeContents();
        readContents();

        // A book with no contents of its own: the contents of its headings (h1 to h6, and the
        // headings a style marks so), which the engine makes. A tester sent an EPUB whose toc.ncx
        // lists nothing (written so by Calibre): its contents were "Start, Section 1, Section 2...,
        // End", made of the files of the book, with numbers that were not those of its chapters.
        // Made once: the engine keeps such contents in the cache of the book with their mark.
        ldomDocument * doc = _docview->getDocument();
        if( _tocLength < 2 && doc != NULL && !doc->isTocAlternativeToc() ) {
            freeContents();
            doc->buildAlternativeToc();
            _docview->updatePageNumbers(doc->getToc());
            readContents();
            CRLog::info("contents: the book has none, %d entries made of its headings", _tocLength);
        }

        int tocSize;

        // If there are no TOC entries try setting the section bounds as TOC
        if( _tocLength < 2 ) {
            if( _toc != NULL ) {
                freeContents();
            }
            LVArray<int> dummy;
            LVArray<int> & sbounds = dummy;
            sbounds = main_win->getDocView()->getSectionBoundsPages();

            if( sbounds.length() > 1 ) {

                // Start, the sections, and room for the entry "End"
                _tocLength = sbounds.length()+2;
                tocSize = _tocLength * sizeof(tocentry);
                _toc = (tocentry *) malloc(tocSize);

                int prevPage = 0;
                int index = 0;
                int page = 1;

                // Start
                _toc[index].level = 1;
                _toc[index].position = page;
                _toc[index].page = page;
                _toc[index].text = strdup(UnicodeToUtf8(lString32(_("Start"))).c_str());
                prevPage = page;

                // Content
                for( int sbound_index = 0; sbound_index < sbounds.length(); sbound_index++ ) {

                    page = sbounds[sbound_index]+1;
                    if( page == prevPage ) {
                        continue;
                    }

                    index++;
                    _toc[index].level = 1;
                    _toc[index].position = page;
                    _toc[index].page = page;
                    _toc[index].text = strdup(UnicodeToUtf8(lString32(_("Section")) +U" " + lString32::itoa(index)).c_str());
                    prevPage = page;
                }

                // Set real TOC real length
                _tocLength = index+1;
            }
        }

        if ( _tocLength < 2 ) {
            Message(ICON_INFORMATION, const_cast<char*>("CoolReader"),
                    const_cast<char*>("@No_contents"), 2000);
            return;
        }

        bool touchToc = false;
        #ifdef POCKETBOOK_PRO
        // If device supports touch, resolution is greater than 800x600 and a FW5 skin is used
        touchToc = canUseNewTouchToc() && main_win->getProps()->getIntDef(PROP_USE_NEW_TOUCH_TOC, 1) == 1;
        #endif

        // The last entry is "End" with the number of the last page, wherever the list shows the
        // pages (the plain list always does): a tester asked for it, as the contents made of the
        // sections had it and the contents of a book did not. Room for it is kept above.
        if (!touchToc || main_win->getProps()->getIntDef(PROP_TOC_PAGE_NUMBERS, 1) == 1) {
            const int page = _docview->getPageCount();
            _toc[_tocLength].level = 1;
            _toc[_tocLength].position = page;
            _toc[_tocLength].page = page;
            _toc[_tocLength].text = strdup(UnicodeToUtf8(lString32(_("End"))).c_str());
            _tocLength++;
        }

        #ifdef POCKETBOOK_PRO
        if (touchToc) {
            showTocTouchMenu(_toc, _tocLength, _docview->getCurPage() + 1);
            return;
        }
        #endif

        // The firmware contents window (OpenContents) crashes on firmware 6.11: a plain list instead.
        PbTocList::instance().open(_wm, _toc, _tocLength, _docview->getCurPage() + 1);
    }

    void showFrontLight() {
        if( isFrontLightSupported() ) {
            pbLaunchWaitBinary(PB_FRONT_LIGHT_BIN);
        }
        else {
            CRLog::trace("showFrontLight(): Front light isn't supported! You shouldn't be able to get here.");
            Message(ICON_WARNING,  const_cast<char*>("CoolReader"), "Couldn't find the front light binary  @ " PB_FRONT_LIGHT_BIN, 2000);
        }
    }

    #ifdef POCKETBOOK_PRO
    void showTaskManager() {
        if( isTaskManagerSupported() ) {
            CRLog::trace("showTaskManager(): OpenTaskList()");
            OpenTaskList();
        }
        else {
            CRLog::trace("showTaskManager(): Task manager isn't supported! You shouldn't be able to get here.");
        }
    }
    #endif

    void readingOff()
    {
        CRLog::trace("readingOff()");
        if (_rotatetimerset) {
            ClearTimer(rotate_timer);
            _rotatetimerset = false;
        }
    }

    void readingOn()
    {
        CRLog::trace("readingOn()");
        CRPropRef props = CRPocketBookDocView::instance->getProps();
        int rotate_mode = props->getIntDef(PROP_POCKETBOOK_ROTATE_MODE, PB_ROTATE_MODE_360);
        if (rotate_mode > PB_ROTATE_MODE_180_SLOW_PREV_NEXT && !_rotatetimerset) {
            SetWeakTimer("RotatePage", rotate_timer, 200);
            _rotatetimerset = true;
        }
    }

    virtual void activated()
    {
        V3DocViewWin::activated();
        readingOn();
    }

    virtual void covered()
    {
        V3DocViewWin::covered();
        readingOff();
    }

    virtual void reactivated()
    {
        V3DocViewWin::reactivated();
        readingOn();
    }

    virtual ~CRPocketBookDocView()
    {
        instance = NULL;
        pbBookWindowGone = true;
#ifdef POCKETBOOK_PRO
        // The timer of the automatic update check reads the settings of this window. The window is closed before the firmware
        // sends EVT_EXIT, and a timer due between the two (five seconds after the first page) found it gone: a fall at the exit.
        PbOta::instance().shutdown();
        // So does the one of the position sync: the place of the book just closed is on its way, and is waited for here.
        PbKosync::instance().shutdown();
#endif
        if (_dictDlg != NULL)
            delete _dictDlg;
        if (m_bmFromSkin) {
            free(_bm3x3);
            _bm3x3 = NULL;
            m_bmFromSkin = false;
        }
    }

    CRPropRef getNewProps() {
        _props = propsWithView();
        _newProps = LVClonePropsContainer( _props );
        return _newProps;
    }

    void onRotateTimer()
    {
        CRPropRef props = CRPocketBookDocView::instance->getProps();
        int rotate_mode = props->getIntDef(PROP_POCKETBOOK_ROTATE_MODE, PB_ROTATE_MODE_360);
        int rotate_angle = props->getIntDef(PROP_POCKETBOOK_ROTATE_ANGLE, 2);
        _rotatetimerset = false;
        int cn = GetOrientation();
        int x = 0, y = 0, z = 0, rotatepercent;
        bool turn = false;
        int rc = ReadGSensor(&x,&y,&z);
        // firmware 6.x gives no raw values: the page is turned by the orientation of the firmware
        // then (onAutoRotation), as in the "slow" modes
        bool rawOk = !(rc < 0 && pbGetGSensorOrientation != NULL);
        if (rawOk != _gsRawOk) {
            _gsRawOk = rawOk;
            CRLog::info("page turn by tilt: raw G-sensor values %s (ReadGSensor %d)",
                        rawOk ? "are read" : "are not available, the orientation of the firmware is used", rc);
        }

        if (rotate_angle < 0)
            rotate_angle = 0;
        else if (rotate_angle > 10)
            rotate_angle = 10;
        rotatepercent = angles_measured[rotate_angle];
        switch (cn) {
        case ROTATE0:
        case ROTATE180:
            turn = (abs(x) > rotatepercent);
            break;
        case ROTATE90:
        case ROTATE270:
            turn = (abs(y) > rotatepercent);
            break;

        }
        CRLog::trace("rotatepercent = %d, x = %d", rotatepercent, x);
        if (_lastturn != turn) {   // only one page turn at a time!
            _lastturn = turn;
            if (turn) {
                if (rotate_mode >= PB_ROTATE_MODE_180_FAST_PREV_NEXT) {
                    switch (cn) {
                    case ROTATE0:
                        turn = x < 0;
                        break;
                    case ROTATE90:
                        turn = y < 0;
                        break;
                    case ROTATE270:
                        turn = y > 0;
                        break;
                    case ROTATE180:
                        turn = x > 0;
                        break;
                    }
                    if (rotate_mode == PB_ROTATE_MODE_180_FAST_NEXT_PREV)
                        turn = !turn;
                }
                CRLog::info("page turn by tilt: x %d, y %d, threshold %d, orientation %d, mode %d: %s page",
                            x, y, rotatepercent, cn, rotate_mode, turn ? "next" : "previous");
                if (turn)
                    SendEvent(main_handler, EVT_NEXTPAGE, 0, 0);
                else
                    SendEvent(main_handler, EVT_PREVPAGE, 0, 0);
                SetAutoPowerOff(0);
                SetAutoPowerOff(1);  // reset auto-power-off timer!
            }
        }
        if (rotate_mode > PB_ROTATE_MODE_180_SLOW_PREV_NEXT) {
            SetWeakTimer("RotatePage", rotate_timer, 200);
            _rotatetimerset = true;
        }
    }

    // syncCanvas() for the event handler
    void onCanvasChanged()
    {
        syncCanvas();
    }

    // An event of the user, or CoolReader is on the screen again: the windows follow the screen
    // of the firmware, and the G-sensor polling goes on. Its weak timer sets itself again each
    // time it comes; after CoolReader was in the background it did not come any more, and the
    // screen stopped following the device until the end of the session.
    // cameBack: CoolReader is in the foreground again (after another program or the panel of the
    // firmware). The firmware then gives the orientation of the system, not the one the book was read in:
    // a book turned to landscape came back as its left part on a portrait screen, with noise
    // below it and the taps of a square. The orientation of the book is set again; when the
    // firmware does not take it, the windows are laid out for what it gives.
    void onUserEvent(bool cameBack)
    {
#ifdef CR3_PAGEDOC
        // The pages of a PDF or a DjVu with an orientation of their own: it is that of the
        // program alone (SetOrientation), so the firmware may put its own back without a word.
        // A tester, with 270 degrees set for the pages: after the cover was closed and opened the
        // screen was empty until the touch menu had been opened and closed (which turns the
        // screen for the pages again, PbPageWindow::reactivated). The orientation is set again at
        // every event of the user, as on the way back to the screen. (What the firmware does at
        // the wake-up is not known from a log.)
        if (!cameBack && PbPageWindow::instance != NULL) {
            const int own = getProps()->getIntDef(PROP_POCKETBOOK_PAGES_ORIENTATION, -1);
            cameBack = own >= 0 && own <= 3;
        }
#endif
        if (cameBack) {
            int have = GetOrientation();
            int want = cr_oriantations[CRPocketBookWindowManager::instance->getScreenOrientation() & 3];
            if (have != want) {
                SetOrientation(want);
                CRLog::info("screen: CoolReader is shown again with orientation %d, the book was read in %d: "
                            "set again, now %d", have, want, GetOrientation());
            }
        }
        syncCanvas();
        if (!_gsPolling || _gsEvents)
            return;
        long long idle = pbPerfNow() - _gsLastTick;
        if (idle < (long long)PB_GSENSOR_IDLE_MS * 2000)
            return;
        CRLog::info("G-sensor polling: no timer for %.1f s, started again", idle / 1000000.0);
        _gsLastTick = pbPerfNow();
        _gsLastReason = -1;
        SetWeakTimer("GSensorPoll", gsensor_timer, PB_GSENSOR_FIRMWARE_POLL_MS);
    }

    // A layout with the wait icon, or a long one, is over: what was tapped meanwhile is dropped
    virtual void onLayoutWaitEnd()
    {
        pbLayoutWaitEnd();
    }

    // The firmware reports rotations: the sensor is no longer read by CoolReader.
    // false: the device was not turned since the last report. With "Rotate" = 360 such an event
    // is not followed, or it would undo an orientation chosen by hand; in the other modes every
    // event counts (a tilt turns a page each time).
    bool onOrientationEvent(int par1)
    {
        int mode = getProps()->getIntDef(PROP_POCKETBOOK_ROTATE_MODE, PB_ROTATE_MODE_360);
        bool turned = par1 != _gsReported || mode != PB_ROTATE_MODE_360;
        CRLog::info("EVT_ORIENTATION %d (last %d, screen orientation %d, rotate mode %d)%s%s", par1, _gsReported,
                    GetOrientation(), mode, _gsEvents ? "" : ": the firmware reports rotations, G-sensor polling stops",
                    turned ? "" : ", the device was not turned: ignored");
        _gsEvents = true;
        _gsReported = par1;
        ClearTimer(gsensor_timer);
        return turned;
    }

    void startGSensorPolling()
    {
        CRLog::info("G-sensor: supported %d, QueryGSensor %d, orientation %d, global orientation %d, "
                    "keeporient %d, rotate mode %d", isGSensorSupported() ? 1 : 0, QueryGSensor(),
                    GetOrientation(), GetGlobalOrientation(), pbGlobals->getKeepOrientation(),
                    getProps()->getIntDef(PROP_POCKETBOOK_ROTATE_MODE, PB_ROTATE_MODE_360));
        // G-sensor functions of the firmware library, for the log
        static const char * const names[] = {
            "ReadGSensor", "QueryGSensor", "SetGSensor", "CalibrateGSensor", "GetGSensorOrientation",
            "SetGSensorEnabled", "IsGSensorEnabled", "GetGSensorEnabled", "SetAutoOrientation",
            "GetAutoOrientation", "iv_check_gsensor", "iv_setup_gsensor", "iv_update_orientation",
            "hw_read_gsensor", "hw_read_gsensor7", "hw_read_gsensor8", "hw_last_orientation",
            "hw_gsensor_ready", "GetSensorOrientation", "SetGSensorMode", NULL };
        void * lib = dlopen("libinkview.so", RTLD_LAZY);
        lString8 found;
        for (int i = 0; lib != NULL && names[i] != NULL; i++)
            if (dlsym(lib, names[i]) != NULL)
                found << " " << names[i];
        CRLog::info("G-sensor functions in libinkview:%s", found.c_str());
        if (lib != NULL) {
            *(void **)(&pbGetGSensorOrientation) = dlsym(lib, "GetGSensorOrientation");
            *(void **)(&pbIsGSensorEnabled) = dlsym(lib, "IsGSensorEnabled");
            *(void **)(&pbSetGSensorEnabled) = dlsym(lib, "SetGSensorEnabled");
        }
        if (pbGetGSensorOrientation != NULL)
            CRLog::info("G-sensor: enabled %d, firmware orientation %d",
                        pbIsGSensorEnabled != NULL ? pbIsGSensorEnabled() : -1, pbGetGSensorOrientation());
        if (isGSensorSupported() || pbGetGSensorOrientation != NULL) {
            _gsPolling = true;
            _gsLastTick = pbPerfNow();
            SetWeakTimer("GSensorPoll", gsensor_timer, PB_GSENSOR_POLL_MS);
        }
    }

    // the sensor turned on for CoolReader is turned off again when it exits
    void stopGSensor()
    {
        ClearTimer(gsensor_timer);
        if (_gsEnabledByUs && pbSetGSensorEnabled != NULL) {
            pbSetGSensorEnabled(0);
            _gsEnabledByUs = false;
            CRLog::info("G-sensor turned off again");
        }
    }

    // Orientation (ROTATE0..ROTATE180) the device is turned to, -1 when unknown. Two ways, for
    // every firmware: the orientation of the firmware (6.x, GetGSensorOrientation), and when that
    // is missing or gives nothing, the raw sensor values (ReadGSensor, earlier firmware).
    int sensorOrientation()
    {
        int cur = GetOrientation();
        int fromFirmware = -1;
        _gsFromFirmware = false;
        if (pbGetGSensorOrientation != NULL) {
            long long perfT0 = pbPerfNow();
            int sensor = pbGetGSensorOrientation();
            if (_gsTicks < 3 && pbPerfOn())
                CRLog::info("perf: GetGSensorOrientation call %.2f ms", PB_PERF_MS(pbPerfNow() - perfT0));
            if (sensor != _gsLastSensor) {
                CRLog::info("G-sensor read %d: firmware orientation %d, screen orientation %d, enabled %d",
                            _gsTicks, sensor, cur, pbIsGSensorEnabled != NULL ? pbIsGSensorEnabled() : -1);
                _gsLastSensor = sensor;
            }
            _gsTicks++;
            if (sensor < 0 && !_gsEnabledByUs && pbIsGSensorEnabled != NULL && pbSetGSensorEnabled != NULL &&
                !pbIsGSensorEnabled()) {
                // the firmware does not watch the sensor now: turned on while CoolReader runs
                pbSetGSensorEnabled(1);
                _gsEnabledByUs = true;
                CRLog::info("G-sensor was off: turned on, enabled now %d", pbIsGSensorEnabled());
            }
            if (sensor >= ROTATE0 && sensor <= ROTATE180) {
                _gsFromFirmware = true;
                return sensor;
            }
        }
        int x = 0, y = 0, z = 0;
        int rc = ReadGSensor(&x, &y, &z);
        if (rc < 0 && pbGetGSensorOrientation != NULL)
            return fromFirmware; // firmware 6.x: the raw values are not available
        // the first readings and every noticeable change go to the log
        if (_gsTicks < 5 || abs(x - _gsLastX) > 8 || abs(y - _gsLastY) > 8 || abs(z - _gsLastZ) > 8) {
            CRLog::info("G-sensor read %d: rc %d, x %d, y %d, z %d, orientation %d", _gsTicks, rc, x, y, z, cur);
            _gsLastX = x;
            _gsLastY = y;
            _gsLastZ = z;
        }
        _gsTicks++;
        int ax = abs(x), ay = abs(y);
        int want = -1;
        if (ax > PB_GSENSOR_MIN && ax * 2 > ay * 3) {
            // a side edge is down: x < 0 is the right edge, as for the page turn by tilt
            want = x < 0 ? ROTATE270 : ROTATE90;
        } else if (ay > PB_GSENSOR_MIN && ay * 2 > ax * 3) {
            int sign = y < 0 ? -1 : 1;
            // the sign of the upright position is learned while the book is read in it
            if (_gsUpright == 0 && cur == ROTATE0)
                _gsUpright = sign;
            else if (_gsUpright == 0 && cur == ROTATE180)
                _gsUpright = -sign;
            if (_gsUpright != 0)
                want = sign == _gsUpright ? ROTATE0 : ROTATE180;
            else if (cur == ROTATE90 || cur == ROTATE270)
                want = ROTATE0;
        }
        return want;
    }

    // turns the screen to the pocketbook orientation (ROTATE0..ROTATE180) for this application
    // only: the system orientation stays as it is
    void applySensorRotation(int orient)
    {
        cr_rotate_angle_t oldOrientation = CRPocketBookWindowManager::instance->getScreenOrientation();
        cr_rotate_angle_t newOrientation = pocketbook_orientations[orient];
        if (oldOrientation == newOrientation)
            return;
        SetOrientation(orient);
        reconfigureToCanvas();
        // the screen is drawn at once: without it the hourglass of the new layout stays on the
        // screen until something else repaints it
        _wm->update(true);
    }

    void onGSensorTimer()
    {
        _gsLastTick = pbPerfNow();
        if (_gsEvents)
            return;
        int mode = getProps()->getIntDef(PROP_POCKETBOOK_ROTATE_MODE, PB_ROTATE_MODE_360);
        // why the sensor is not read now, for the log: 2 standby, 3 another window
        int reason = isStandByMode ? 2 : _wm->getTopVisibleWindow() != this ? 3 : 0;
        if (reason != _gsLastReason) {
            CRLog::info("G-sensor polling: %s", reason == 0 ? "reading"
                        : reason == 2 ? "paused, standby" : "paused, another window is on top");
            _gsLastReason = reason;
        }
        if (reason != 0) {
            _gsCount = 0;
            SetWeakTimer("GSensorPoll", gsensor_timer, PB_GSENSOR_IDLE_MS);
            return;
        }
        syncCanvas();
        int cur = GetOrientation();
        int want = sensorOrientation();
        // The screen follows the device when the device is turned, not all the time: an
        // orientation chosen by hand stays until the device is turned to another side.
        if (want >= 0 && want != _gsReported) {
            if (want == _gsCandidate) {
                _gsCount++;
            } else {
                _gsCandidate = want;
                _gsCount = 1;
            }
            // raw values: two readings in a row, not a passing tilt; the firmware orientation is settled
            // The first one is asked for four times, two seconds: a reader taken into the hands gives the side it lay on for
            // a while, and the book was laid out on its side and back (a record of a reader: 6 s, two waiting signs).
            if (_gsCount >= (_gsReported < 0 ? 4 : _gsFromFirmware ? 1 : 2)) {
                CRLog::info("G-sensor: the device is turned %d -> %d, screen orientation %d, rotate mode %d",
                            _gsReported, want, cur, mode);
                // The first reading after the start is not a turn of the device. With the sensor
                // off the firmware gives the orientation it saw last, maybe in another session:
                // the book was shown upside down until the first tap. And a page is never turned
                // by the position the device is started in.
                bool first = _gsReported < 0;
                bool sensorOff = _gsFromFirmware && pbIsGSensorEnabled != NULL && !pbIsGSensorEnabled();
                _gsCount = 0;
                _gsCandidate = -1;
                _gsReported = want;
                if (first && (sensorOff || mode > PB_ROTATE_MODE_180))
                    CRLog::info("G-sensor: the first reading is taken as the position of the device, the screen "
                                "stays (sensor %s)", sensorOff ? "off" : "on");
                else if (mode == PB_ROTATE_MODE_360)
                    applySensorRotation(want);
                else
                    onAutoRotation(want); // 180: the screen is turned over; tilt modes: a page is turned
            }
        } else {
            _gsCount = 0;
            _gsCandidate = -1;
        }
        SetWeakTimer("GSensorPoll", gsensor_timer,
                     pbGetGSensorOrientation != NULL ? PB_GSENSOR_FIRMWARE_POLL_MS : PB_GSENSOR_POLL_MS);
    }

    void onPausedRotation()
    {
        _pauseRotationTimer = false;
        int orient = GetOrientation();
        if (orient != _pausedRotation)
            SetOrientation(_pausedRotation);
        cr_rotate_angle_t oldOrientation = CRPocketBookWindowManager::instance->getScreenOrientation();
        cr_rotate_angle_t newOrientation = pocketbook_orientations[GetOrientation()];
        CRLog::info("rotation after the pause: asked %d, screen orientation %d -> %d", _pausedRotation,
                    (int)oldOrientation, (int)newOrientation);
        if (oldOrientation == newOrientation)
            return;
        if ((oldOrientation & 1) != (newOrientation & 1)) {
            SetGlobalOrientation(_pausedRotation);
            _restore_globOrientation = true;
        }
        reconfigureToCanvas();
        _wm->update(true);
    }

    void onAutoRotation(int par1)
    {
        CRLog::trace("onAutoRotation(%d)", par1);
        if (par1 < 0 || par1 > 3)
            return;
        if (_pauseRotationTimer) {
            _pauseRotationTimer = false;
            ClearTimer(paused_rotate_timer);
        }
        cr_rotate_angle_t oldOrientation = CRPocketBookWindowManager::instance->getScreenOrientation();
        cr_rotate_angle_t newOrientation = pocketbook_orientations[par1];
        CRPropRef props = CRPocketBookDocView::instance->getProps();
        int rotate_mode = props->getIntDef(PROP_POCKETBOOK_ROTATE_MODE, PB_ROTATE_MODE_360);
        CRLog::info("rotation of the device: %d, screen orientation %d -> %d, rotate mode %d", par1,
                    (int)oldOrientation, (int)newOrientation, rotate_mode);
        if (oldOrientation == newOrientation)
            return;
        if (rotate_mode && (oldOrientation & 1) != (newOrientation & 1)) {
            // the "FAST" modes turn pages by the raw sensor values (onRotateTimer); without the
            // raw values they work as the "slow" ones
            if (rotate_mode == PB_ROTATE_MODE_180 || (rotate_mode > PB_ROTATE_MODE_180_SLOW_PREV_NEXT && _gsRawOk))
                return;
            bool prev = false;
            if (rotate_mode == PB_ROTATE_MODE_180_SLOW_PREV_NEXT || rotate_mode >= PB_ROTATE_MODE_180_FAST_PREV_NEXT) {    // back+forward
                switch (oldOrientation) {
                case CR_ROTATE_ANGLE_0:
                    prev = (newOrientation == CR_ROTATE_ANGLE_90);
                    break;
                case CR_ROTATE_ANGLE_90:
                    prev = (newOrientation == CR_ROTATE_ANGLE_180);
                    break;
                case CR_ROTATE_ANGLE_270:
                    prev = (newOrientation == CR_ROTATE_ANGLE_0);
                    break;
                case CR_ROTATE_ANGLE_180:
                    prev = (newOrientation == CR_ROTATE_ANGLE_270);
                    break;
                }
                if (rotate_mode == PB_ROTATE_MODE_180_FAST_NEXT_PREV)
                    prev = !prev;
            }
            CRLog::info("page turn by tilt: %s page", prev ? "previous" : "next");
            if (prev)
                SendEvent(main_handler, EVT_PREVPAGE, 0, 0);
            else
                SendEvent(main_handler, EVT_NEXTPAGE, 0, 0);
            SetAutoPowerOff(0);
            SetAutoPowerOff(1);  // reset auto-power-off timer!
        } else {
            if ((oldOrientation & 1) == (newOrientation & 1)) {
                SetOrientation(par1);
                reconfigureToCanvas();
                _wm->update(true);
            } else {
                // A pause: the device may be on its way to the opposite side. A hard timer: a
                // weak one waits for the next event when the device sleeps, and the screen was
                // turned only after a tap.
                _pausedRotation = par1;
                SetHardTimer("RotatePause", paused_rotate_timer, 400);
                _pauseRotationTimer = true;
            }
        }
    }
    // times of the book parsing and of its layout, for the log
    void OnLoadFileStart( lString32 filename )
    {
        pbPerfLoadStart = pbPerfNow();
        V3DocViewWin::OnLoadFileStart( filename );
    }
    void OnLoadFileEnd()
    {
        V3DocViewWin::OnLoadFileEnd();
        if (pbPerfOn())
            CRLog::info("perf: book file read and parsed in %.1f ms", PB_PERF_MS(pbPerfNow() - pbPerfLoadStart));
    }
    void OnFormatStart()
    {
        pbPerfFormatStart = pbPerfNow();
#ifdef BACKGROUND_CACHE_FILE_CREATION
        CRPocketBookWindowManager::instance->cancelCacheSwap();
#endif
        if (!_restore_globOrientation) {
            CRPropRef props = CRPocketBookDocView::instance->getProps();
            int rotate_mode = props->getIntDef(PROP_POCKETBOOK_ROTATE_MODE, PB_ROTATE_MODE_360);
            if (PB_ROTATE_MODE_360 == rotate_mode && -1 == GetGlobalOrientation()) {
                SetGlobalOrientation(GetOrientation());
                _restore_globOrientation = true;
            }
        }
        V3DocViewWin::OnFormatStart();
    }
    void OnFormatEnd()
    {
        V3DocViewWin::OnFormatEnd();
        // the engine reports the start of the layout only when a book is loaded
        if (pbPerfOn() && pbPerfFormatStart != 0)
            CRLog::info("perf: book layout %.1f ms, %d pages, processor at %d MHz at its end",
                        PB_PERF_MS(pbPerfNow() - pbPerfFormatStart), _docview->getPageCount(), pbCpuMhz());
        pbPerfFormatStart = 0;
        pbLogStep("book laid out");
#ifdef BACKGROUND_CACHE_FILE_CREATION
        CRPocketBookWindowManager::instance->scheduleCacheSwap();
#endif
        if (_restore_globOrientation) {
            SetGlobalOrientation(-1);
            _restore_globOrientation = false;
        }
    }
    void OnExternalLink( lString32 url, ldomNode * node )
    {
        lString32 protocol;
        lString32 path;

        if ( url.split2(lString32(":"), protocol, path ) ) {
            if (!protocol.compare(U"file") && path.startsWith(U"//") && path.length() > 5) {
                lString32 anchor;
                int p = path.pos(U"#");
                if (p > 2) {
                    anchor = path.substr(p + 1);
                    path = path.substr(2, p -2);
                } else
                    path = path.substr(2, path.length() - 1);
                OpenBook(UnicodeToLocal(path).c_str(), UnicodeToLocal(anchor).c_str(), 1);
            }
        } else
            Message(ICON_WARNING, "CR3", "@Is_ext_link", 2000);
    }
};

CRPocketBookDocView * CRPocketBookDocView::instance = NULL;

#ifdef CR3_PAGEDOC
void pbShowDictOverPages(bool atPoint, int x, int y)
{
    if (CRPocketBookDocView::instance != NULL && PbPageWindow::instance != NULL)
        CRPocketBookDocView::instance->showDictOverPages(PbPageWindow::instance, atPoint, x, y);
}

lString32 pbSearchTyped()
{
    return Utf8ToUnicode(key_buffer);
}
#endif

static int pbDictWindowPosition()
{
    if (CRPocketBookDocView::instance == NULL)
        return PB_DICT_POSITION_AUTO;
    return CRPocketBookDocView::instance->getProps()->getIntDef(PROP_POCKETBOOK_DICT_POSITION, PB_DICT_POSITION_AUTO);
}

bool pbTocCollapsed()
{
    if (CRPocketBookDocView::instance == NULL)
        return true;
    return CRPocketBookDocView::instance->getProps()->getIntDef(PROP_POCKETBOOK_TOC_COLLAPSED, 1) != 0;
}

// font of the word list of the dictionary window, percent of the size the skin gives it
static int pbDictListFontScale()
{
    if (CRPocketBookDocView::instance == NULL)
        return 100;
    int scale = CRPocketBookDocView::instance->getProps()->getIntDef(PROP_POCKETBOOK_DICT_LIST_FONT, 100);
    return scale < 50 ? 50 : scale > 200 ? 200 : scale;
}

// font size of the article of the dictionary window: the size of the texts of the touch menu
// (pbCrFontSize), by the percent of the setting "Font size of the article"
static int pbDictArticleFontSize()
{
    int scale = 100;
    if (CRPocketBookDocView::instance != NULL)
        scale = CRPocketBookDocView::instance->getProps()->getIntDef(PROP_POCKETBOOK_DICT_ARTICLE_FONT, 100);
    scale = scale < 50 ? 50 : scale > 200 ? 200 : scale;
    int size = pbCrFontSize * scale / 100;
    return size < 8 ? 8 : size;
}

// true when a word that is not in the dictionary gives "word not found" instead of the nearest words
static bool pbDictExactSearch()
{
    if (CRPocketBookDocView::instance == NULL)
        return false;
    return CRPocketBookDocView::instance->getProps()->getIntDef(PROP_POCKETBOOK_DICT_EXACT, 0) != 0;
}

// the keyboard of CoolReader for the dictionary search: only with a touch screen, unless the
// firmware keyboard is chosen in the dictionary settings
static bool pbDictCrKeyboard()
{
    if (!pbKeyboardUsable())
        return false;
    if (CRPocketBookDocView::instance == NULL)
        return true;
    return CRPocketBookDocView::instance->getProps()->getIntDef(PROP_POCKETBOOK_DICT_KEYBOARD,
                                                                 PB_DICT_KEYBOARD_CR) != PB_DICT_KEYBOARD_FIRMWARE;
}

static void rotate_timer()
{
    if (CRPocketBookDocView::instance != NULL)
        CRPocketBookDocView::instance->onRotateTimer();
}

static void paused_rotate_timer()
{
    if (CRPocketBookDocView::instance != NULL)
        CRPocketBookDocView::instance->onPausedRotation();
}

static void gsensor_timer()
{
    if (CRPocketBookDocView::instance != NULL)
        CRPocketBookDocView::instance->onGSensorTimer();
}

CRPbDictionaryView::CRPbDictionaryView(CRGUIWindowManager * wm, CRPbDictionaryDialog *parent)
    : CRViewDialog(wm, lString32::empty_str, lString8::empty_str, lvRect(), false, true), _parent(parent),
    _dict(NULL), _selectedDicts(false), _active(false), _itemsCount(7), _touchUsed(true), _pressedIndex(0), _swipeX(-1), _swipeY(-1), _translateResult(0),
    _haveNewWord(false)
{
    setSkinName(lString32("#dict"));
    lvRect rect = _wm->getScreen()->getRect();
    CRWindowSkinRef skin = getSkin();
    if ( !skin.isNull() ) {
        _toolBarImg = _wm->getSkin()->getImage(U"cr3_dict_tools.png");
        CRRectSkinRef clientSkin = skin->getClientSkin();
        if ( !clientSkin.isNull() ) {
            getDocView()->setBackgroundColor(clientSkin->getBackgroundColor());
            getDocView()->setTextColor(clientSkin->getTextColor());
            getDocView()->setFontSize(clientSkin->getFontSize());
            getDocView()->setDefaultFontFace(UnicodeToUtf8(clientSkin->getFontFace()));
            getDocView()->setPageMargins( clientSkin->getBorderWidths() );
        }
    }
    rect.top = rect.bottom - getDesiredHeight();
    _dictMenu = new CRPbDictionaryMenu(_wm, this);
    setRect(rect);
    _dictMenu->reconfigure(0);
    CRPropRef props = CRPocketBookDocView::instance->getProps();
    getDocView()->setVisiblePageCount(props->getIntDef(PROP_POCKETBOOK_DICT_PAGES, 1));
    PbDictManager & dicts = PbDictManager::instance();
    lString32 lastDict = props->getStringDef(PROP_POCKETBOOK_DICT, pbGlobals->getDictionary());
    bool opened = !lastDict.empty() && openDictionary(lastDict);
    if (!opened && dicts.count() > 0 && dicts.find(lastDict) == NULL) {
        // nothing chosen yet, or the chosen dictionary was deleted: take the first one
        CRLog::trace("dictionary %s not found, the first one is used", UnicodeToUtf8(lastDict).c_str());
        if ((opened = openDictionary(dicts.get(0)->id()))) {
            props->setString(PROP_POCKETBOOK_DICT, _dict->id());
            CRPocketBookDocView::instance->saveSettings(lString32());
        }
    }
    if (opened) {
        getDocView()->createDefaultDocument(lString32::empty_str, Utf8ToUnicode(TR("@Word_not_found")));
        return;
    }
    // a tap on the caption opens the list of dictionaries, so do not leave it empty
    _caption = Utf8ToUnicode(TR("@Dictionary"));
    getDocView()->createDefaultDocument(lString32::empty_str, Utf8ToUnicode(TR("@Dic_error")));
}

static void pbSearchDicts(LVPtrVector<PbDictSource, false> & found);
static lString32 pbSelectedDictsLabel(const char * name);

// Makes the dictionary with the id (or a plain .dic name saved by older versions) the window's one.
// "Selected dictionaries": lookups go through the checked dictionaries (none checked: no lookups,
// the window says so); the first of them that opens gives the word list until a lookup picks another one.
bool CRPbDictionaryView::openDictionary(const lString32 & id)
{
    PbDictManager & dicts = PbDictManager::instance();
    _selectedDicts = id == lString32(PB_DICT_ID_SELECTED);
    if (_selectedDicts) {
        LVPtrVector<PbDictSource, false> found;
        pbSearchDicts(found);
        _dict = NULL;
        for (int i = 0; i < found.length() && _dict == NULL; i++)
            if (found[i]->open())
                _dict = found[i];
        // "Dictionaries (3)", "Dictionaries (none)": the window searches several dictionaries
        _caption = pbSelectedDictsLabel(_("Dictionaries"));
        return true;
    }
    PbDictSource * dict = dicts.find(id);
    if (dict == NULL || !dict->open()) {
        CRLog::error("cannot open dictionary %s", UnicodeToUtf8(id).c_str());
        _dict = NULL;
        return false;
    }
    _dict = dict;
    _caption = dict->title();
    return true;
}

CRPbDictionaryView::~CRPbDictionaryView()
{
    // the firmware keeps one .dic open for the whole system; StarDict indexes stay loaded
    PbDictManager::instance().closeInkview();
    delete _dictMenu;
    _dictMenu = NULL;
}

void CRPbDictionaryView::setRect( const lvRect & rc )
{
    lvRect old = getRect();
    CRViewDialog::setRect(rc);
    _dictMenu->setRect(getRect());
    // The word list draws only the rows that have changed, unless it is told to draw its page:
    // at another place nothing of it is on the screen, so all of it is drawn there. Without this
    // a window moved with the list open left its caption alone, or nothing, at the new place.
    if (old.left != rc.left || old.top != rc.top || old.right != rc.right || old.bottom != rc.bottom)
        _dictMenu->invalidateMenu();
}

void CRPbDictionaryView::Update()
{
    if (isArticleListActive())
        _dictMenu->setDirty();
    else
        setDirty();
    _parent->Update();
}

bool CRPbDictionaryView::isDirty()
{
    if (isArticleListActive()) {
        return _dictMenu->isDirty();
    }
    return CRViewDialog::isDirty();
}

// Toolbar at the right of the title bar: the skin image (PB_DICT_IMAGE_BUTTONS buttons, drawn
// PB_DICT_TOOLBAR_SCALE percent large). Drawing and touch handling both use this geometry.
bool CRPbDictionaryView::getToolbarRect(lvRect & rc, int & slotWidth, int & imageHeight)
{
    lvRect titleRc;
    if (_toolBarImg.isNull() || _toolBarImg->GetHeight() <= 0 || !getTitleRect(titleRc))
        return false;
    CRWindowSkinRef skin(_wm->getSkin()->getWindowSkin(_skinName.c_str()));
    lvRect borders = skin->getTitleSkin()->getBorderWidths();
    int buttons[PB_DICT_IMAGE_BUTTONS];
    const int count = toolbarButtons(buttons);
    int innerHeight = titleRc.height() - borders.top - borders.bottom;
    imageHeight = _toolBarImg->GetHeight() * PB_DICT_TOOLBAR_SCALE / 100;
    if (imageHeight > innerHeight)
        imageHeight = innerHeight;
    slotWidth = _toolBarImg->GetWidth() * imageHeight / _toolBarImg->GetHeight() / PB_DICT_IMAGE_BUTTONS;
    if (slotWidth <= 0)
        return false;
    rc = titleRc;
    rc.right = titleRc.right - borders.right;
    rc.left = rc.right - slotWidth * count;
    return true;
}

// The buttons of the title from the left to the right (PB_DICT_*). The cross stands at the end, as in the other windows; the
// button that goes from the article to the text of the book is for the keys, a finger touches the book itself.
int CRPbDictionaryView::toolbarButtons(int * buttons)
{
    static const int all[PB_DICT_IMAGE_BUTTONS] = { PB_DICT_GOOGLE, PB_DICT_WIKIPEDIA, PB_DICT_ARTICLE_LIST, PB_DICT_DEACTIVATE,
                                                    PB_DICT_SEARCH, PB_DICT_EXIT };
    int count = 0;
    for (int i = 0; i < PB_DICT_IMAGE_BUTTONS; i++)
        if (all[i] != PB_DICT_DEACTIVATE || CRMenu::keysOnly())
            buttons[count++] = all[i];
    return count;
}

void CRPbDictionaryView::stepItem(int delta)
{
    // (the name of the dictionary, then the buttons; where the article is read and has no button, from that of the list on)
    int buttons[PB_DICT_IMAGE_BUTTONS];
    const int count = toolbarButtons(buttons);
    int at = 0;
    const int now = _selectedIndex == PB_DICT_DEACTIVATE && !CRMenu::keysOnly() ? PB_DICT_ARTICLE_LIST : _selectedIndex;
    for (int i = 0; i < count; i++)
        if (buttons[i] == now)
            at = i + 1;
    if (now != _selectedIndex && delta < 0)
        at++;
    at = (at + delta + count + 1) % (count + 1);
    setCurItem(at == 0 ? PB_DICT_SELECT : buttons[at - 1]);
}

void CRPbDictionaryView::drawTitleBar()
{
    CRLog::trace("CRPbDictionaryView::drawTitleBar()");
    LVDrawBuf & buf = *_wm->getScreen()->getCanvas();
    CRWindowSkinRef skin( _wm->getSkin()->getWindowSkin(_skinName.c_str()) );
    CRRectSkinRef titleSkin = skin->getTitleSkin();
    lvRect titleRc;

    if ( !getTitleRect( titleRc ) )
        return;

   // CRLog::trace("CRPbDictionaryView::drawTitleBar() titleRc ( %d, %d, %d, %d ) w= %d", titleRc.left, titleRc.top, titleRc.right, titleRc.bottom, titleRc.width() );
    titleSkin->draw( buf, titleRc );
    lvRect borders = titleSkin->getBorderWidths();
    buf.SetTextColor( skin->getTextColor() );
    buf.SetBackgroundColor( skin->getBackgroundColor() );
    int imgWidth = 0;
    int hh = titleRc.bottom - titleRc.top;
    if ( !_icon.isNull() ) {
        int w = _icon->GetWidth();
        int h = _icon->GetHeight();
        buf.Draw( _icon, titleRc.left + hh/2-w/2, titleRc.top + hh/2 - h/2, w, h );
        imgWidth = w + 8;
       // CRLog::trace("CRPbDictionaryView::drawTitleBar() _icon ( %d, %d, %d, %d )", titleRc.left + hh/2-w/2, titleRc.top + hh/2 - h/2, w, h );
    }
    lvRect tbRc;
    int slotWidth = 0, imageHeight = 0;
    if (getToolbarRect(tbRc, slotWidth, imageHeight))
    {
        int y = tbRc.top + (tbRc.height() - imageHeight) / 2;
        // every button is a part of the image of the skin, but for the cross, which is that of the other windows
        int buttons[PB_DICT_IMAGE_BUTTONS];
        const int count = toolbarButtons(buttons);
        lvRect clip;
        buf.GetClipRect(&clip);
        for (int i = 0; i < count; i++) {
            lvRect slot(tbRc.left + slotWidth * i, y, tbRc.left + slotWidth * (i + 1), y + imageHeight);
            buf.SetClipRect(&clip);
            if (buttons[i] == PB_DICT_EXIT) {
                _wm->drawLeaveSign(buf, slot, 0x000000, 0xFFFFFF);
                continue;
            }
            lvRect part = slot;
            if (!part.intersect(clip))
                continue;
            buf.SetClipRect(&part);
            buf.Draw(_toolBarImg, slot.left - slotWidth * (buttons[i] - 1), y, slotWidth * PB_DICT_IMAGE_BUTTONS, imageHeight);
        }
        buf.SetClipRect(&clip);
        titleRc.right = tbRc.left;
    }
    lvRect textRect = titleRc;
    textRect.left += imgWidth;
    lString32 caption = _caption, pages;
    // "1/4": the article is longer than the window, a swipe or a tap turns its pages
    if (!isArticleListActive() && getDocView()->getPageCount() > 1)
        pages << "  " << lString32::itoa(getDocView()->getCurPage() + 1) << "/"
              << lString32::itoa(getDocView()->getPageCount());
    // a name longer than its place ends with an ellipsis
    const int room = textRect.width() - borders.left - borders.right - hh / 8;
    if (titleSkin->measureText(caption + pages).x > room) {
        while (caption.length() > 1 && titleSkin->measureText(caption + U"\x2026" + pages).x > room)
            caption = caption.substr(0, caption.length() - 1);
        caption.trim();
        caption << U"\x2026";
    }
    caption << pages;
    titleSkin->drawText( buf, textRect, caption );
    if (_pressedIndex > 0 && slotWidth > 0)
    {
        // the button under the finger, until the finger is lifted
        lvRect pressedRc = tbRc;
        pressedRc.left = tbRc.left + slotWidth * (_pressedIndex - 1);
        pressedRc.right = pressedRc.left + slotWidth;
        pressedRc.top += borders.top;
        pressedRc.bottom -= borders.bottom;
        buf.InvertRect(pressedRc.left, pressedRc.top, pressedRc.right, pressedRc.bottom);
    }
    // the key cursor; on touch it would jump to buttons that were not pressed
    else if (_active && !_touchUsed)
    {
        lvRect selRc;

        if (_selectedIndex != 0 && slotWidth > 0) {
            int buttons[PB_DICT_IMAGE_BUTTONS], slot = -1;
            for (int i = toolbarButtons(buttons) - 1; i >= 0; i--)
                if (buttons[i] == _selectedIndex)
                    slot = i;
            if (slot < 0)
                return;     // (the article is read)
            selRc = tbRc;
            selRc.left = tbRc.left + slotWidth * slot;
            selRc.right = selRc.left + slotWidth;
            CRLog::trace("CRPbDictionaryView::drawTitleBar() _selectedIndex=%d, ( %d, %d, %d, %d )", _selectedIndex, selRc.left, selRc.top, selRc.right, selRc.bottom );
        } else {
            selRc = textRect;
            selRc.left += borders.left;
            CRLog::trace("CRPbDictionaryView::drawTitleBar() else textRect _selectedIndex=%d, ( %d, %d, %d, %d )", _selectedIndex, selRc.left, selRc.top, selRc.right, selRc.bottom );
        }
        selRc.top += borders.top;
        selRc.bottom -= borders.bottom;
        buf.InvertRect(selRc.left, selRc.top, selRc.right, selRc.bottom);
       // CRLog::trace("CRPbDictionaryView::drawTitleBar() InvertRect ( %d, %d, %d, %d )", selRc.left, selRc.top, selRc.right, selRc.bottom );
    }
}

// Night mode as the reader sees it: the page background is darker than the text (the inverse of
// the display, or a dark page with light text set for the books). Asked by the dictionary
// window, by the keyboard and by the window of the pages of a PDF or a DjVu.
bool pbNightMode()
{
    if (main_win == NULL)
        return false;
    lUInt32 back = main_win->getDocView()->getBackgroundColor();
    lUInt32 text = main_win->getDocView()->getTextColor();
    int backLevel = ((back >> 16) & 0xFF) + ((back >> 8) & 0xFF) + (back & 0xFF);
    int textLevel = ((text >> 16) & 0xFF) + ((text >> 8) & 0xFF) + (text & 0xFF);
    return backLevel < textLevel;
}

void CRPbDictionaryView::draw()
{
    int antialiasingMode = fontMan->GetAntialiasMode();
    if (antialiasingMode == font_aa_big)
        fontMan->SetAntialiasMode(font_aa_none);
    // nothing of the window is drawn over the book page next to it
    LVDrawBuf & canvas = *_wm->getScreen()->getCanvas();
    lvRect saveClip;
    canvas.GetClipRect(&saveClip);
    lvRect windowRc = getRect();
    canvas.SetClipRect(&windowRc);
    if (isArticleListActive()) {
        // In night mode the whole window is inverted after drawing, so redraw all list rows
        if (pbNightMode())
            _dictMenu->invalidateMenu();
        _dictMenu->draw();
    } else {
        CRViewDialog::draw();
        _dirty = false;
    }
    canvas.SetClipRect(&saveClip);
    if (antialiasingMode == font_aa_big)
        fontMan->SetAntialiasMode(font_aa_big);
}

// Ids of the dictionaries chosen for the search in several dictionaries
// (plain .dic names saved by the previous beta become "dic:" ids)
static void pbGetMultiDicts(lString32Collection & names)
{
    names.clear();
    lString32 value = CRPocketBookDocView::instance->getProps()->getStringDef(PROP_POCKETBOOK_DICT_MULTI, "");
    if (!value.empty())
        names.split(value, lString32("|"));
    for (int i = 0; i < names.length(); i++)
        names[i] = PbDictManager::normalizeId(names[i]);
}

// Checked dictionaries that are still on the device
static int pbCountMultiDicts(const lString32Collection & names)
{
    int count = 0;
    for (int i = 0; i < names.length(); i++)
        if (PbDictManager::instance().find(names[i]) != NULL)
            count++;
    return count;
}

// Dictionaries "Selected dictionaries" looks the word up in: the checked ones that are still on the
// device; none checked, none searched
static void pbSearchDicts(LVPtrVector<PbDictSource, false> & found)
{
    PbDictManager & dicts = PbDictManager::instance();
    lString32Collection names;
    pbGetMultiDicts(names);
    found.clear();
    for (int i = 0; i < names.length(); i++) {
        PbDictSource * dict = dicts.find(names[i]);
        if (dict != NULL)
            found.add(dict);
    }
}

// "Selected dictionaries (3)"; with nothing checked "(none)"
static lString32 pbSelectedDictsLabel(const char * name)
{
    lString32Collection names;
    pbGetMultiDicts(names);
    lString32 label = lString32(name);
    int checked = pbCountMultiDicts(names);
    if (checked > 0)
        label << " (" << lString32::itoa(checked) << ")";
    else
        label << " (" << lString32(_("none")) << ")";
    return label;
}

// Row of the "several dictionaries" list: a tap adds the dictionary to the search or removes it
class CRPbMultiDictItem : public CRMenuItem
{
private:
    lString32 _dictName; // dictionary id
    lString32 _dictLabel;
    bool _checked;
    void updateLabel()
    {
        setLabel((_checked ? lString32("[x]  ") : lString32("[  ]  ")) + _dictLabel);
    }
public:
    CRPbMultiDictItem(CRMenu * menu, int id, PbDictSource * dict, bool checked)
        : CRMenuItem(menu, id, lString32::empty_str, LVImageSourceRef(), LVFontRef()),
          _dictName(dict->id()), _dictLabel(dict->label()), _checked(checked),
          _selectedRow(NULL), _selectedMenu(NULL)
    {
        updateLabel();
    }
    virtual int onSelect()
    {
        lString32Collection names;
        pbGetMultiDicts(names);
        if (!_checked && pbCountMultiDicts(names) >= PB_DICT_SELECTED_MAX) {
            // each dictionary adds to the lookup time (the text names PB_DICT_SELECTED_MAX)
            Message(ICON_INFORMATION, const_cast<char*>("CoolReader"),
                    const_cast<char*>(_("No more than 5 dictionaries")), 2000);
            return 1;
        }
        _checked = !_checked;
        updateLabel();
        lString32 value;
        bool added = false;
        for (int i = 0; i < names.length(); i++) {
            if (names[i] == _dictName) {
                if (!_checked)
                    continue;
                added = true;
            }
            if (!value.empty())
                value << "|";
            value << names[i];
        }
        if (_checked && !added) {
            if (!value.empty())
                value << "|";
            value << _dictName;
        }
        // straight into the settings: getNewProps() would replace the copy the dictionary list uses
        CRPocketBookDocView::instance->getProps()->setString(PROP_POCKETBOOK_DICT_MULTI, value);
        CRPocketBookDocView::instance->saveSettings(lString32());
        _menu->setDirty();
        // the count in "Selected dictionaries (N)" of the list under this one
        if (_selectedRow != NULL && _selectedMenu != NULL) {
            pbGetMultiDicts(names);
            _selectedRow->setLabel(pbSelectedDictsLabel(_("Selected dictionaries")));
            _selectedRow->setItemDirty();
            _selectedMenu->setDirty();
        }
        return 1;
    }
    CRMenuItem * _selectedRow;
    CRMenu * _selectedMenu;
};

// Second row of the dictionary menu: the dictionaries checked for "Selected dictionaries"
class CRPbMultiDictOpenItem : public CRMenuItem
{
private:
    CRGUIWindowManager * _wm;
    CRMenuItem * _selectedRow; // "Selected dictionaries (N)" of the same list
public:
    CRPbMultiDictOpenItem(CRMenu * menu, CRGUIWindowManager * wm, CRMenuItem * selectedRow)
        : CRMenuItem(menu, -1, lString32(_("Check dictionaries...")), LVImageSourceRef(), LVFontRef()),
          _wm(wm), _selectedRow(selectedRow)
    {
    }
    virtual int onSelect()
    {
        LVFontRef valueFont(fontMan->GetFont( VALUE_FONT_SIZE, 400, true, css_ff_sans_serif, lString8("Liberation Sans")));
        CRMenu * multiMenu = new CRMenu(_wm, NULL, PB_CMD_SELECT_DICT,
                                        lString32(_("Check dictionaries...")),
                                        LVImageSourceRef(), LVFontRef(), valueFont);
        multiMenu->setAccelerators(_wm->getAccTables().get("menu"));
        multiMenu->setSkinName(lString32("#settings"));
        lString32Collection names;
        pbGetMultiDicts(names);
        PbDictManager & dicts = PbDictManager::instance();
        for (int i = 0; i < dicts.count(); i++) {
            PbDictSource * dict = dicts.get(i);
            bool checked = false;
            for (int j = 0; j < names.length() && !checked; j++)
                checked = names[j] == dict->id();
            CRPbMultiDictItem * item = new CRPbMultiDictItem(multiMenu, i, dict, checked);
            item->_selectedRow = _selectedRow;
            item->_selectedMenu = _menu;
            multiMenu->addItem(item);
        }
        multiMenu->reconfigure(0);
        _wm->activateWindow(multiMenu);
        return 1;
    }
};

void CRPbDictionaryView::selectDictionary()
{
    CRLog::trace("selectDictionary()");
    LVFontRef valueFont(fontMan->GetFont( VALUE_FONT_SIZE, 400, true, css_ff_sans_serif, lString8("Liberation Sans")));
    // the list writes the choice into a copy of its own, read back in onDictionarySelect();
    // the current dictionary is marked by its id, also for a plain name saved by older versions
    _dictMenuProps = LVClonePropsContainer(CRPocketBookDocView::instance->getProps());
    _dictMenuProps->setString(PROP_POCKETBOOK_DICT,
                              PbDictManager::normalizeId(_dictMenuProps->getStringDef(PROP_POCKETBOOK_DICT, "")));
    CRMenu * dictsMenu = new CRMenu(_wm, NULL, PB_CMD_SELECT_DICT,
                                    lString32(""), LVImageSourceRef(), LVFontRef(), valueFont,
                                    _dictMenuProps, PROP_POCKETBOOK_DICT);
    dictsMenu->setAccelerators(_wm->getAccTables().get("menu"));
    dictsMenu->setSkinName(lString32("#settings"));
    PbDictManager & dicts = PbDictManager::instance();
    if (dicts.count() > 1) {
        // "Selected dictionaries (3)": lookups in the checked dictionaries together
        lString32 selected = pbSelectedDictsLabel(_("Selected dictionaries"));
        CRMenuItem * selectedRow = new CRMenuItem(dictsMenu, dicts.count(), selected, LVImageSourceRef(), LVFontRef(),
                                                  lString32(PB_DICT_ID_SELECTED).c_str());
        dictsMenu->addItem(selectedRow);
        dictsMenu->addItem(new CRPbMultiDictOpenItem(dictsMenu, _wm, selectedRow));
    }
    for (int i = 0; i < dicts.count(); i++) {
        PbDictSource * dict = dicts.get(i);
        dictsMenu->addItem( new CRMenuItem(dictsMenu, i,
                                           dict->label(),
                                           LVImageSourceRef(),
                                           LVFontRef(),
                                           dict->id().c_str()));
    }
    dictsMenu->reconfigure( 0 );
    _wm->activateWindow(dictsMenu);
}

bool CRPbDictionaryView::isArticleListActive()
{
    return (_selectedIndex == PB_DICT_ARTICLE_LIST && _translateResult != 0 &&
            !_parent->isSelectingWord());
}

void CRPbDictionaryView::onDictionarySelect()
{
    CRPropRef props = CRPocketBookDocView::instance->getProps();
    // the choice made in the list of dictionaries (the checkbox list closes with the same command)
    if (!_dictMenuProps.isNull())
        props->setString(PROP_POCKETBOOK_DICT, _dictMenuProps->getStringDef(PROP_POCKETBOOK_DICT, ""));
    lString32 lastDict = props->getStringDef(PROP_POCKETBOOK_DICT);
    CRLog::trace("CRPbDictionaryView::onDictionarySelect(%s)", UnicodeToUtf8(lastDict).c_str());
    // "Selected dictionaries" is opened again: the checked dictionaries may have changed
    if (_selectedDicts || lastDict == lString32(PB_DICT_ID_SELECTED) || _dict == NULL ||
        _dict->id() != PbDictManager::normalizeId(lastDict) || !_dict->isOpen()) {
        if (openDictionary(lastDict))
            CRPocketBookDocView::instance->saveSettings(lString32());
        else
            _caption = Utf8ToUnicode(TR("@Dictionary"));
    }
    lString32 word = _word;
    _word.clear();
    _parent->setDocDirty();
    _selectedIndex = PB_DICT_DEACTIVATE;
    translate(word);
}

void CRPbDictionaryView::noTranslation()
{
    setTranslation(CRViewDialog::makeFb2Xml(lString8::empty_str));
    _haveNewWord = false;
    setCurItem(PB_DICT_EXIT);
}

void CRPbDictionaryView::setCurItem(int index)
{
    CRLog::trace("setCurItem(%d)", index);
    if (index < 0)
        index = _itemsCount -1;
    else if (index >= _itemsCount)
        index = 0;
    _selectedIndex = index;
    if (index == PB_DICT_ARTICLE_LIST) {
        if (_haveNewWord) {
            _haveNewWord = false;
            _dictMenu->newPage(_newWord, _newTranslation);
        } else
            _dictMenu->invalidateMenu();
    }
    Update();
}

void CRPbDictionaryView::searchDictionary()
{
    _searchPattern.clear();

    // a "word" may be longer than the buffer: an address, a line of a text without spaces
    strcpy(key_buffer, pbUtf8Head(UnicodeToUtf8(_word).c_str(), KEY_BUFFER_LEN - 1).c_str());
    // The keyboard of CoolReader: it follows the night mode. Without a touch screen it cannot be
    // used, the firmware keyboard is opened as before; it can also be chosen in the settings.
    if (pbDictCrKeyboard()) {
        pbOpenCrKeyboard(_wm, _("Find in dictionary"), key_buffer, KEY_BUFFER_LEN, searchHandler, pbNightMode());
        return;
    }
    // OpenKeyboard(const_cast<char *>("@Search"), key_buffer, KEY_BUFFER_LEN, 0, searchHandler);
    OpenCustomKeyboard(DICKEYBOARD, const_cast<char *>("@Search"), key_buffer, KEY_BUFFER_LEN, 0, searchHandler);
}

void CRPbDictionaryView::launchDictBrowser(const char *urlBase) {
    lString32 lang = main_win->getBookLanguage();
    CRLog::trace("launchDictBrowser(): main_win->getBookLanguage() = %s", UnicodeToUtf8(lang).c_str());
    if( lang.empty() ) {
        lang = currentLang;
        CRLog::trace("launchDictBrowser(): currentLang = %s", UnicodeToUtf8(lang).c_str());
    }
    if( lang.empty() ) {
        lang = lString32("en");
        CRLog::trace("launchDictBrowser(): default to en");
    }

    lString32 url = lString32(urlBase);
    url.replace(lString32("[LANG]"), lang);
    launchBrowser( url + _word );
}

void CRPbDictionaryView::closeDictionary()
{
    _active = false;
    _parent->activateDictView(false);
    _wm->postCommand(MCMD_CANCEL, 0);
}

bool CRPbDictionaryView::onItemSelect()
{
    CRLog::trace("onItemSelect() : %d", _selectedIndex);
    switch(_selectedIndex) {
    case PB_DICT_SELECT:
        selectDictionary();
        return true;
    case PB_DICT_EXIT:
        closeDictionary();
        return true;
    case PB_DICT_ARTICLE_LIST:
        return true;
    case PB_DICT_DEACTIVATE:
        doDeactivate();
        return true;
    case PB_DICT_SEARCH:
        searchDictionary();
        return true;
    case PB_DICT_GOOGLE:
        launchDictBrowser(PB_BROWSER_QUERY_GOOGLE);
        return true;
    case PB_DICT_WIKIPEDIA:
        launchDictBrowser(PB_BROWSER_QUERY_WIKIPEDIA);
        return true;
    }
    return false;
}

bool CRPbDictionaryView::onCommand( int command, int params )
{
    CRLog::trace("CRPbDictionaryView::onCommand(%d, %d)", command, params);

    if (isArticleListActive())
        return _dictMenu->onCommand(command, params);

    switch (command) {
    case MCMD_CANCEL:
      closeDictionary();
        return true;
    case MCMD_OK:
        _touchUsed = false;
        return onItemSelect();
    case PB_CMD_RIGHT:
        _touchUsed = false;
        stepItem(1);
        return true;
    case PB_CMD_LEFT:
        _touchUsed = false;
        stepItem(-1);
        return true;
    case PB_CMD_SELECT_DICT:
        onDictionarySelect();
        return true;
    case PB_CMD_UP:
        command = DCMD_PAGEUP;
        break;
    case PB_CMD_DOWN:
        command = DCMD_PAGEDOWN;
        break;
    case MCMD_SEARCH_FINDFIRST:
        _searchPattern += Utf8ToUnicode(key_buffer);
        if ( !_searchPattern.empty() && params ) {
            translate(_searchPattern);
            setDirty();
            _parent->Update();
        }
        return true;
    default:
        break;
    }
    if (CRViewDialog::onCommand(command, params)) {
        Update();
        return true;
    }
    return false;
}

bool CRPbDictionaryView::onTouchEvent( int x, int y, CRGUITouchEventType evType )
{
 // CRLog::trace("CRPbDictionaryView::onTouchEvent( %d, %d, %d )", x, y, int( evType ) );
  _touchUsed = true;

  if (_active)
  {
   // CRLog::trace("CRPbDictionaryView::onTouchEvent _active %d ( %d, %d, %d )",  _active, x, y, int( evType ) );
    lvRect titleArea;
    bool inTitle = getTitleRect( titleArea ) && titleArea.isPointInside( lvPoint( x, y ) );
    if ( evType == CRTOUCH_DOWN )
    {
      _swipeX = inTitle ? -1 : x;
      _swipeY = inTitle ? -1 : y;
      // the toolbar button under the finger turns inverted at once
      lvRect tbRc;
      int slotWidth = 0, imageHeight = 0;
      if ( inTitle && getToolbarRect( tbRc, slotWidth, imageHeight ) && x >= tbRc.left )
      {
        int buttons[PB_DICT_IMAGE_BUTTONS];
        const int index = ( x - tbRc.left ) / slotWidth + 1, count = toolbarButtons( buttons );
        _pressedIndex = index > count ? count : index;
        setDirty();
        Update();
      }
      return true;
    }
    if ( evType == CRTOUCH_UP )
    {
      if ( _pressedIndex > 0 )
      {
        _pressedIndex = 0;
        setDirty();
      }
      // a vertical swipe in the window turns the page of the article or of the word list
      int dx = _swipeX >= 0 ? x - _swipeX : 0;
      int dy = _swipeY >= 0 ? y - _swipeY : 0;
      _swipeX = _swipeY = -1;
      if ( abs(dy) > abs(dx) && abs(dy) > _wm->getScreen()->getHeight() / 20 )
      {
        int command = dy < 0 ? PB_CMD_DOWN : PB_CMD_UP;
        if ( isArticleListActive() )
          return _dictMenu->onCommand( command, 1 );
        return onCommand( command, 1 );
      }
    }
    switch ( evType )
    {
    case CRTOUCH_UP:
      CRLog::trace("CRPbDictionaryView::onTouchEvent( x=%d, y=%d,evType= %d )", x, y, int( evType ) );

      CRLog::trace("CRPbDictionaryView::onTouchEvent _selectedIndex=%d )", _selectedIndex );
      {

        lvPoint pn( x, y );
        CRWindowSkinRef skin( _wm->getSkin()->getWindowSkin(_skinName.c_str()) );
        CRRectSkinRef titleSkin = skin->getTitleSkin();
        lvRect titleRc;
        lvRect clientRc= _dictMenu->getRect();
        lvPoint pnItm= _dictMenu->getMaxItemSize();
        //pnItm= _dictMenu->getItemSize();
        if ( _toolBarImg.isNull() || !getTitleRect( titleRc ) || !getClientRect( titleRc ) || !pnItm.y )
          return true;

        // CRLog::trace("CRDV::onTouchEvent() titleRc ( %d, %d, %d, %d )", titleRc.left, titleRc.top, titleRc.right, titleRc.bottom );
        // CRLog::trace("CRDV::onTouchEvent() clientRc( %d, %d, %d, %d ) pnItm.x=%d pnItm.y=%d", clientRc.left, clientRc.top, clientRc.right, clientRc.bottom, pnItm.x, pnItm.y );

        titleRc.bottom= titleRc.top;
        titleRc.top= clientRc.top;
        clientRc.top= titleRc.bottom;

        CRLog::trace("===========================================================================================" );
        // CRLog::trace("CRDV::onTouchEvent() titleRc ( %d, %d, %d, %d )", titleRc.left, titleRc.top, titleRc.right, titleRc.bottom );
        // CRLog::trace("CRDV::onTouchEvent() clientRc( %d, %d, %d, %d ) pnItm.x=%d pnItm.y=%d", clientRc.left, clientRc.top, clientRc.right, clientRc.bottom, pnItm.x, pnItm.y );

        int command = 0;
        lvRect tmpRc;
        if ( titleRc.isPointInside( pn ) )
        {
          CRLog::trace("onTouchEvent() point inside title" );

          // the same toolbar geometry as drawTitleBar()
          lvRect tbRc;
          int slotWidth = 0, imageHeight = 0;
          if ( !getToolbarRect( tbRc, slotWidth, imageHeight ) || pn.x < tbRc.left )
          {
            _selectedIndex= PB_DICT_SELECT;
            selectDictionary();
            CRLog::trace("onTouchEvent() PB_DICT_SELECT %d", _selectedIndex );
            return true;
          }

          int buttons[PB_DICT_IMAGE_BUTTONS];
          const int count = toolbarButtons( buttons ), slot = ( pn.x - tbRc.left ) / slotWidth;
          const int index = buttons[slot < count ? slot : count - 1];
          CRLog::trace("onTouchEvent() toolbar button %d", index );
          switch ( index )
          {
          case PB_DICT_EXIT:
            closeDictionary();
            return true;
          case PB_DICT_SEARCH:
            setCurItem( PB_DICT_SEARCH );
            searchDictionary();
            Update();
            return true;
          default:
            setCurItem( index );
            onItemSelect();
            Update();
            return true;
          }

        }//if ( titleRc.isPointInside

        if ( clientRc.isPointInside( pn ) )
        {
          CRLog::trace("onTouchEvent() point inside client" );

          switch ( _selectedIndex )
          {
          case PB_DICT_SELECT:
            break;

          case PB_DICT_EXIT:
            tmpRc= clientRc;
            tmpRc.bottom -= clientRc.height()/2;
            CRLog::trace("CRDV::onTouchEvent() PB_DICT_EXIT tmpRc ( %d, %d, %d, %d )", tmpRc.left, tmpRc.top, tmpRc.right, tmpRc.bottom );
            if ( tmpRc.isPointInside( pn ) )
              command = PB_CMD_UP;
            else
              command = PB_CMD_DOWN;

             _wm->postCommand( command, 0 );
             return true;
            break;

          case PB_DICT_ARTICLE_LIST:
            // The arrows at the right turn the page of the list; a vertical swipe (above) and the keys do it too. The right
            // third of the rows did, with nothing to show it: a word tapped there did not open (a tester: "a word opens every
            // other time").
            if ( _dictMenu->arrowsRect( tmpRc ) && x >= tmpRc.left )
            {
              command = y < ( tmpRc.top + tmpRc.bottom ) / 2 ? PB_CMD_UP : PB_CMD_DOWN;
              CRLog::trace("CRDV::onTouchEvent() PB_DICT_ARTICLE_LIST leafed %s", command == PB_CMD_UP ? "back" : "forward" );
              return _dictMenu->onCommand( command, 1 );
            }
            // a tap on the rest of a row opens the article of the row
            {
                // Same row geometry as the list drawing; out-of-list taps are ignored
                // instead of turning the page (the PB743 word selection problem).
                int nselect = _dictMenu->itemIndexAt( y );

                if( nselect >= 0 ) {

                    if ( nselect != _dictMenu->getSelectedItem() )
                        _dictMenu->setCurItem( nselect );
                    // (copies: the rows of the list are made anew while the word is looked up)
                    lString8 rowWord = _dictMenu->getCurItemWord();
                    lString8 rowTranslation = _dictMenu->getCurItemTranslation();
                    openListWord( rowWord, rowTranslation );
                    Update();
                    _wm->postCommand( PB_DICT_DEACTIVATE, 0 );
                }

                CRLog::trace("CRDV::onTouchEvent() PB_DICT_ARTICLE_LIST y=%d _SelectedItem=%d _topItem=%d nselect=%d",
                             y, _dictMenu->getSelectedItem(), _dictMenu->getTopItem(), nselect );

                return true;
            }
            break;

          case PB_DICT_DEACTIVATE:
            tmpRc= clientRc;
            tmpRc.bottom -= clientRc.height()/2;
            CRLog::trace("CRDV::onTouchEvent() PB_DICT_DEACTIVATE tmpRc ( %d, %d, %d, %d )", tmpRc.left, tmpRc.top, tmpRc.right, tmpRc.bottom );
            if ( tmpRc.isPointInside( pn ) )
              command = PB_CMD_UP;
            else
              command = PB_CMD_DOWN;

             _wm->postCommand( command, 0 );
             return true;
           // return this->onCommand( command, 1 );

            break;

          case PB_DICT_SEARCH:
            break;
          }
        }//if ( clientRc.isPointInside ..
      }

    break;

    default:
    break;

    }
    return true;
  }

 // return true;
  return false;
  //return CRViewDialog::onTouchEvent( x, y, evType );
}

// Makes HTML from a dictionary article loadable as FB2 XML: <br> becomes <br/>,
// <font color=x> becomes <span style="color:x">. Other tags are kept as they are.
static lString32 pbDictNormalizeHtml(const lString32 & src)
{
    if (src.pos("<") < 0)
        return src;
    lString32 dst;
    int i = 0;
    while (i < src.length()) {
        lChar32 ch = src[i];
        int end = (ch == '<') ? src.pos(">", i) : -1;
        if (end < 0) {
            dst << ch;
            i++;
            continue;
        }
        lString32 tag = src.substr(i + 1, end - i - 1);
        lString32 lower = tag;
        lower.lowercase();
        lower.trim();
        if (lower == "br" || lower == "br/" || lower == "br /") {
            dst << "<br/>";
        } else if (lower == "/font") {
            dst << "</span>";
        } else if (lower.startsWith("font")) {
            lString32 color;
            int p = lower.pos("color");
            if (p >= 0) {
                p = lower.pos("=", p);
                if (p >= 0) {
                    p++;
                    while (p < lower.length() && (lower[p] == ' ' || lower[p] == '"' || lower[p] == '\''))
                        p++;
                    int q = p;
                    while (q < lower.length() && lower[q] != ' ' && lower[q] != '"' && lower[q] != '\'')
                        q++;
                    color = lower.substr(p, q - p);
                }
            }
            if (color.empty())
                dst << "<span>";
            else
                dst << "<span style=\"color:" << color << "\">";
        } else {
            dst << "<" << tag << ">";
        }
        i = end + 1;
    }
    return dst;
}

// Length of an apostrophe at position i: ' or &#x27; &#39; &apos;, 0 when there is none
static int pbDictApostropheAt(const lString32 & s, int i)
{
    static const char * forms[] = { "'", "&#x27;", "&#39;", "&apos;", NULL };
    for (int f = 0; forms[f]; f++) {
        int n = 0;
        while (forms[f][n] && i + n < s.length() && s[i + n] == (lChar32)forms[f][n])
            n++;
        if (!forms[f][n])
            return n;
    }
    return 0;
}

// Drops the Lingvo DSL stress marks [']и[/'] that some converted .dic files keep
// in the article text (the apostrophe may be written as a character entity).
static lString32 pbDictStripStressMarks(const lString32 & src)
{
    if (src.pos("[") < 0)
        return src;
    lString32 dst;
    int i = 0;
    while (i < src.length()) {
        if (src[i] == '[') {
            int p = i + 1;
            if (p < src.length() && src[p] == '/')
                p++;
            int n = pbDictApostropheAt(src, p);
            if (n > 0 && p + n < src.length() && src[p + n] == ']') {
                i = p + n + 1;
                continue;
            }
        }
        dst << src[i];
        i++;
    }
    return dst;
}

lString8 CRPbDictionaryView::createArticle(const char *word, const char *translation)
{
    lString8 article;

    article << "<title><p>" << word << "</p></title>";
    article << createArticleBody(translation);
    return article;
}

lString8 CRPbDictionaryView::createArticleBody(const char *translation)
{
    lString8 article;

    if (translation != NULL) {
        lString32 src = pbDictNormalizeHtml(pbDictStripStressMarks(Utf8ToUnicode(translation))), dst;
        //article << "<section style=\"text-align: left; text-indent: 0; font-size: 70%\">";
        article << "<section>";
        article << "<p>";
        int offset = 0, count = 0;
        const lChar8 *closeTag = NULL;
        for (int i = 0; i < src.length(); i++) {
            lChar32 currentChar = src[i];
            if (currentChar == 1 || currentChar == 2 || currentChar == 3 ||
                currentChar == '\n') {
                if (count > 0) {
                    dst.append(src, offset, count);
                    count = 0;
                }
                offset = i + 1;
                switch (currentChar) {
                case 1:
                    if (closeTag != NULL) {
                        dst << closeTag;
                        closeTag = NULL;
                    }
                    break;
                case 2:
                    dst << "<emphasis>";
                    closeTag = "</emphasis>";
                    break;
                case 3:
                    dst << "<strong>";
                    closeTag = "</strong>";
                    break;
                case '\n':
                    dst << "</p><p>";
				default:
                    break;
                }
            } else
                count++;
        }
        if (offset != 0) {
            if (count > 0)
                dst.append(src, offset, count);
            if (closeTag != NULL)
                dst.append(closeTag);
            dst << "</p>";
            article << UnicodeToUtf8(dst);
        } else
            article << UnicodeToUtf8(src);
        article << "</section>";
    }
    return article;
}

#define CR_PB_DICT_REDIRECT_PREFIXES "to|of|see|from"
lString32 CRPbDictionaryView::detectDictionaryRedirectFor(const char* translation) {

    if( _dict == NULL || _dict->id() != PbDictManager::normalizeId(lString32("Webster's 1913 Dictionary")) ) {
        return lString32("");
    }

    regex_t pregx;
    regmatch_t pmatch[10];
    int rule, i;

    static const char *regex_rules[2] = {
        "^[\n\t ]+?\\([^\\)]+?\\)[\t ]+(" CR_PB_DICT_REDIRECT_PREFIXES ")[\t ]+([a-z]+)[\\. \t\n]+?$",
        "^[\n\t ]+?\\([^\\)]+?\\)[\t ]+([a-z\\.]+[ ])?(" CR_PB_DICT_REDIRECT_PREFIXES ")[\t ]+([a-z]+)[\\. \n\t]+?$"
        };

    for( rule = 0; rule < 2; rule++ ) {
        if( regcomp(&pregx, regex_rules[rule], REG_ICASE|REG_EXTENDED) == 0 ) {
            const bool matched = regexec(&pregx, translation, 5, pmatch,0) == 0;
            regfree(&pregx);
            if( matched ) {
                for( i = 0 ; i < 5 && pmatch[i].rm_so!=-1 ; i++ );
                if( i > 0 && pmatch[--i].rm_so!=-1 )
                    return lString32(&translation[pmatch[i].rm_so], pmatch[i].rm_eo-pmatch[i].rm_so);
            }
        }
    }

    return lString32("");
}

static lString8 pbXmlText(const lString32 & text)
{
    lString32 s;
    for (int i = 0; i < text.length(); i++) {
        lChar32 ch = text[i];
        if (ch == '&')
            s << "&amp;";
        else if (ch == '<')
            s << "&lt;";
        else if (ch == '>')
            s << "&gt;";
        else
            s << ch;
    }
    return UnicodeToUtf8(s);
}

// Length of the common beginning of two words
static int pbCommonPrefix(const lString32 & a, const lString32 & b)
{
    int n = 0;
    while (n < a.length() && n < b.length() && a[n] == b[n])
        n++;
    return n;
}

// "Selected dictionaries": the checked dictionaries in turn, of any type (none checked: the window
// says that no dictionary is selected). Each one that has the word (or, in StarDict and XDXF, its
// form) adds its article under a line and a subtitle that names the dictionary and, for a word
// form, the dictionary word found. When none has the word,
// the word list of the dictionary whose nearest word shares the longest beginning with the word
// is shown: for a Russian word that is a dictionary from Russian, without guessing directions.
// Returns false when "Selected dictionaries" is not chosen.
bool CRPbDictionaryView::translateMulti(const lString32 &w)
{
    if (!_selectedDicts)
        return false;
    LVPtrVector<PbDictSource, false> found;
    pbSearchDicts(found);
    lString8 body;
    _haveNewWord = false;
    _translateResult = 0;
    _selectedIndex = PB_DICT_DEACTIVATE;
    if (found.length() == 0) {
        body << "<p>" << pbXmlText(lString32(_("No dictionaries are selected for the search."))) << "</p>";
        body << "<p>" << pbXmlText(lString32(_("Tap the dictionary name above and check them under \"Check dictionaries...\"."))) << "</p>";
        setTranslation(CRViewDialog::makeFb2Xml(body));
        setDirty();
        return true;
    }

    lString32 wanted = w;
    wanted.lowercase();
    lString8 parts;
    lString8 firstWord, firstTranslation;
    int firstResult = 0;
    PbDictSource * first = NULL;
    PbDictSource * nearest = NULL;
    int nearestLength = -1;
    for (int i = 0; i < found.length(); i++) {
        PbDictSource * dict = found[i];
        // an inkview dictionary closes the other inkview one: the firmware keeps one open
        lString8 word, translation;
        int rc = dict->lookup(w, word, translation);
        if (rc == 0)
            continue;
        lString32 got = Utf8ToUnicode(word);
        lString32 gotLower = got;
        gotLower.lowercase();
        // StarDict reports a word form found through its synonyms as the word itself
        bool exact = gotLower == wanted || (rc == 2 && dict->type() != PB_DICT_TYPE_INKVIEW);
        if (!exact) {
            int length = pbCommonPrefix(gotLower, wanted);
            if (length > nearestLength) {
                nearestLength = length;
                nearest = dict;
            }
            continue;
        }
        lString32 subtitle = dict->title();
        if (gotLower != wanted)
            subtitle << Utf8ToUnicode(lString8(" \xE2\x80\x94 ")) << got; // " - dictionary word"
        if (first != NULL)
            parts << "<hr/>"; // line between the articles of two dictionaries (dict.css)
        parts << "<subtitle>" << pbXmlText(subtitle) << "</subtitle>";
        parts << createArticleBody(translation.c_str());
        if (first == NULL) {
            first = dict;
            firstWord = word;
            firstTranslation = translation;
            firstResult = rc;
        }
    }

    lString8 word, translation;
    if (first != NULL) {
        // the list button shows the words around it in the first dictionary that has it
        _dict = first;
        int rc = firstResult;
        // (a dictionary of the firmware was closed by the next one: it is opened at the word again)
        if (_dict->type() == PB_DICT_TYPE_INKVIEW) {
            rc = _dict->lookup(w, word, translation);
        } else {
            word = firstWord;
            translation = firstTranslation;
        }
        _translateResult = rc != 0 ? 2 : 0;
        _haveNewWord = rc != 0;
        _newWord = word;
        _newTranslation = translation;
        body << "<title><p>" << pbXmlText(w) << "</p></title>" << parts;
    } else if (nearest != NULL && !pbDictExactSearch()
               && (_translateResult = nearest->lookup(w, word, translation)) != 0) {
        _dict = nearest;
        _selectedIndex = PB_DICT_ARTICLE_LIST;
        _dictMenu->newPage(word, translation);
        setDirty();
        return true;
    } else {
        _translateResult = 0;
        body << TR("@Word_not_found");
    }
    setTranslation(CRViewDialog::makeFb2Xml(body));
    setDirty();
    return true;
}

void CRPbDictionaryView::translate(const lString32 &w)
{
    // (taken at every word, so a change of the setting is seen in the next article)
    getDocView()->setFontSize( pbDictArticleFontSize() );

    lString8 body;

    lString32 s16 = w;
    if (s16 == _word) {
        CRLog::trace("CRPbDictionaryView::translate() - the same word");
        return;
    }
    _word = s16;

    CRLog::trace("CRPbDictionaryView::translate() start, dictionary %s",
                 _dict != NULL ? UnicodeToUtf8(_dict->id()).c_str() : "none");
    if (translateMulti(s16))
        return;
    if (_dict != NULL && _dict->open()) {
        lString8 word, translation;

        // Exact-match lookup is disabled (as in the 4pda 0.0.6-17-62.2 build): the lookup also
        // returns the nearest words, so word forms that are not in the dictionary still get a list.
        // The word as written, then in lower case (StarDict also capitalized and word forms).
        _translateResult = _dict->lookup(s16, word, translation);
        CRLog::trace("lookup(%s) returned %d", UnicodeToUtf8(s16).c_str(), _translateResult);
        if (_translateResult != 0 && pbDictExactSearch()) {
            // exact search: the word itself in any letter case; StarDict and XDXF report a word
            // form found through the synonyms as found (2), the firmware .dic may return the
            // article of the nearest word, so its word is compared
            lString32 got = Utf8ToUnicode(word);
            lString32 wanted = s16;
            got.lowercase();
            wanted.lowercase();
            bool exact = got == wanted || (_translateResult == 2 && _dict->type() != PB_DICT_TYPE_INKVIEW);
            if (!exact)
                _translateResult = 0;
        }

        if (_translateResult != 0) {

            // Check if it's a translation redirection
            lString32 redirect = detectDictionaryRedirectFor(translation.c_str());
            if( !redirect.empty() ) {
                lString32 tmp = redirect;
                tmp.lowercase();
                s16.lowercase();

                // Avoid infinite loops
                if( tmp != s16 ) {
                    translate(redirect);
                    return;
                }
            }

            if (_translateResult == 1) {
                _selectedIndex = PB_DICT_ARTICLE_LIST;
                _dictMenu->newPage(word, translation);
                _haveNewWord = false;
                setDirty();
                return;
            }
            body = createArticle(word.c_str(), translation.c_str());
            _haveNewWord = true;
            _newWord = word;
            _newTranslation = translation;
        } else {
            _haveNewWord = false;
            body << TR("@Word_not_found");
        }
    } else if (PbDictManager::instance().count() <= 0) {
        body << TR("@Dic_not_installed");
    } else {
        body << TR("@Dic_error");
    }
    setDirty();
    _selectedIndex = PB_DICT_DEACTIVATE;
    setTranslation(CRViewDialog::makeFb2Xml( body ));
    CRLog::trace("CRPbDictionaryView::translate() end");
}

// The article of a row of the word list, chosen by a tap. It is the article the row has. The word
// of the row used to be looked up instead, and that gave another article, or nothing new:
//   - the dictionary of the firmware gives "-appointed" for "appointed" when it has both, so the
//     second of the two never opened (a tester);
//   - the row of the word looked up last (the first row of the list opened from its article) was
//     "the same word" for translate(), which left the list as it was.
// With "Selected dictionaries" the word is looked up in all of them first, for the articles of
// the others; the article of the row is shown when that does not end with an article.
void CRPbDictionaryView::openListWord(const lString8 & word, const lString8 & translation)
{
    lString32 w = Utf8ToUnicode(word);
    if (_selectedDicts) {
        PbDictSource * ofList = _dict;
        _word.clear();
        translate(w);
        if (_translateResult != 0 && _selectedIndex != PB_DICT_ARTICLE_LIST) {
            // the list stays as it was here too, and so does the dictionary its next page comes from
            _haveNewWord = false;
            if (ofList != NULL && ofList->open())
                _dict = ofList;
            return;
        }
    }
    getDocView()->setFontSize( pbDictArticleFontSize() );
    _word = w;
    // an article that only sends to another word
    lString32 redirect = detectDictionaryRedirectFor(translation.c_str());
    if (!redirect.empty()) {
        lString32 to = redirect;
        lString32 from = w;
        to.lowercase();
        from.lowercase();
        if (to != from) {
            translate(redirect);
            return;
        }
    }
    _translateResult = 2;
    // The list button brings back the list as it was, with this row marked. (It was made anew from this word on, and the
    // rows after the first came from where the dictionary stood, after the last row of the list: the words between them were
    // gone.)
    _haveNewWord = false;
    _selectedIndex = PB_DICT_DEACTIVATE;
    setTranslation(CRViewDialog::makeFb2Xml(createArticle(word.c_str(), translation.c_str())));
    setDirty();
}

void CRPbDictionaryView::setTranslation(lString8 translation)
{
    _stream = LVCreateStringStream( translation );
    getDocView()->LoadDocument(_stream, U"dictionary.fb2");
}

void CRPbDictionaryView::reconfigure( int flags )
{
    CRViewDialog::reconfigure(flags);
    _dictMenu->reconfigure(flags);
}

void CRPbDictionaryView::doActivate()
{
    _active = true;
    setCurItem(getCurItem());
}

void CRPbDictionaryView::doDeactivate()
{
    setDirty();
    _parent->activateDictView(_active = false);
}

int CRPbDictionaryView::getDesiredHeight()
{
    int dh = (_wm->getScreenOrientation() & 0x1) ? 200 : 300;

    CRWindowSkinRef skin = getSkin();
    if (skin.isNull())
        return dh;
    lvRect screenRect = _wm->getScreen()->getRect();
    lvRect skinRect;
    skin->getRect(skinRect, screenRect);
    int sh = (screenRect.height() >> 1) - PB_LINE_HEIGHT;
    if (skinRect.height() <= 0)
        return dh;
    if (skinRect.height() > sh)
        return sh;
    return skinRect.height();
}

// Plain one-line text of a dictionary translation for the word list:
// drops the inkview style marks (1, 2, 3), DSL stress marks and HTML tags, decodes character entities.
static lString32 pbDictPlainText(const lString32 & text)
{
    lString32 src = pbDictStripStressMarks(text);
    lString32 dst;
    bool inTag = false;
    for (int i = 0; i < src.length(); i++) {
        lChar32 currentChar = src[i];
        if (inTag) {
            if (currentChar == '>')
                inTag = false;
            continue;
        }
        if (currentChar == '<') {
            inTag = true;
            dst << ' ';
            continue;
        }
        if (currentChar == 1 || currentChar == 2 || currentChar == 3)
            continue;
        dst << currentChar;
    }
    // decodes &#39; &amp; &nbsp; ... and folds line breaks and repeated spaces
    PreProcessXmlString(dst, 0);
    dst.trim();
    return dst;
}

lString32 CRPbDictionaryMenuItem::createItemValue(const char * translation)
{
    lString32 dst = pbDictPlainText(Utf8ToUnicode(translation));
    if (dst.length() > 256)
        dst = dst.substr(0, 256);
    return dst;
}

CRPbDictionaryMenuItem::CRPbDictionaryMenuItem(CRMenu * menu, int id, const lString8 & word, const lString8 & translation)
    : CRMenuItem(menu, id, lString32::empty_str, LVImageSourceRef(), LVFontRef() ), _word( word ), _translation(translation)
{
    _word16 = pbDictPlainText(Utf8ToUnicode(_word));
    _translation16 = createItemValue(_translation.c_str());
}

void CRPbDictionaryMenuItem::Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected)
{
    _itemDirty = false;
    lvRect itemBorders = skin->getBorderWidths();
    skin->draw( buf, rc );
    buf.SetTextColor( 0x000000 );
    buf.SetBackgroundColor( 0xFFFFFF );
    int imgWidth = DrawIcon( buf, rc, itemBorders );
    lvRect textRect = rc;
    textRect.left += imgWidth;
    // the fonts of the skin at the size of the dictionary settings (an item of this class is
    // made by the word list only)
    CRPbDictionaryMenu * list = static_cast<CRPbDictionaryMenu *>(_menu);
    LVFontRef wordFont = list->rowFont(skin);
    LVFontRef valueFont = list->rowFont(valueSkin);
    lString32 word = _word16 + " ";
    lvPoint sz = skin->measureTextItem(word);
    // the width by the font the word is drawn with; what the skin adds to a text is kept
    sz.x += wordFont->getTextWidth(word.c_str(), word.length())
            - skin->getFont()->getTextWidth(word.c_str(), word.length());
    textRect.right = textRect.left + sz.x;
    skin->drawText( buf, textRect, word, wordFont );
    textRect.left = textRect.right + 1;
    textRect.right = rc.right;
    valueSkin->drawText( buf, textRect, _translation16, valueFont );
    if (selected) {
#ifdef CR_INVERT_PRSERVE_GRAYS
        if (buf.GetBitsPerPixel() > 2){
		buf.InvertRect( rc.left, rc.top, rc.right, rc.bottom);
		buf.InvertRect( rc.left + 2, rc.top + 2, rc.right -2 , rc.bottom - 2);
           // buf.Rect(rc, 2, buf.GetTextColor());
	}
        else
#endif /* CR_INVERT_PRSERVE_GRAYS */
            buf.InvertRect(rc.left, rc.top, rc.right, rc.bottom);
    }
}


CRPbDictionaryMenu::CRPbDictionaryMenu(CRGUIWindowManager * wm, CRPbDictionaryView *parent)
    : CRMenu(wm, NULL, 0, lString32::empty_str, LVImageSourceRef(), LVFontRef(), LVFontRef() ), _parent(parent),
    _fontScale(100)
{
    _fullscreen = false;
    setSkinName(lString32("#dict-list"));
}

static int dictMenuSeparatorHeight(CRMenuSkinRef skin)
{
    if (skin.isNull() || skin->getSeparatorSkin().isNull())
        return 0;
    return skin->getSeparatorSkin()->getMinSize().y;
}

bool CRPbDictionaryMenu::getClientRect(lvRect & rc)
{
    if (!CRMenu::getClientRect(rc))
        return false;
    lvRect arrows;
    if (arrowsRect(arrows))
        rc.right = arrows.left;
    return true;
}

bool CRPbDictionaryMenu::arrowsRect(lvRect & rc)
{
    if (CRMenu::keysOnly() || !CRMenu::getClientRect(rc))
        return false;
    int width = pbScreenDpi() * 11 / 25;
    if (width > rc.width() / 8)
        width = rc.width() / 8;
    rc.left = rc.right - width;
    return true;
}

void CRPbDictionaryMenu::draw()
{
    CRMenu::draw();
    _dirty = false;
    lvRect rc;
    if (!arrowsRect(rc))
        return;
    LVDrawBuf & buf = *_wm->getScreen()->getCanvas();
    buf.FillRect(rc, 0xFFFFFF);
    buf.FillRect(rc.left, rc.top, rc.left + 2, rc.bottom, 0x000000);
    const int middle = (rc.top + rc.bottom) / 2, size = rc.width() * 3 / 5;
    buf.FillRect(rc.left, middle - 1, rc.right, middle + 1, 0xAAAAAA);
    picDraw(buf, lvRect(rc.left, rc.top, rc.right, middle), PIC_UP, size, 0x000000, 0xFFFFFF, size / 12.0f);
    picDraw(buf, lvRect(rc.left, middle, rc.right, rc.bottom), PIC_DOWN, size, 0x000000, 0xFFFFFF, size / 12.0f);
}

int CRPbDictionaryMenu::itemIndexAt(int y)
{
    lvRect client;
    if (!getClientRect(client))
        return -1;
    int step = getMaxItemSize().y + dictMenuSeparatorHeight(getSkin());
    if (step <= 0 || y < client.top || y >= client.bottom)
        return -1;
    int index = (y - client.top) / step;
    if (index >= _pageItems || _topItem + index >= _items.length())
        return -1;
    return _topItem + index;
}

LVFontRef CRPbDictionaryMenu::rowFont(CRRectSkinRef skin)
{
    if (_fontScale == 100)
        return skin->getFont();
    int size = skin->getFontSize() * _fontScale / 100;
    if (size < 8)
        size = 8;
    return fontMan->GetFont(size, skin->getFontBold() ? 700 : 400, skin->getFontItalic(), css_ff_sans_serif,
                            UnicodeToUtf8(skin->getFontFace()));
}

// The rows of the page share the client area: nothing of one more row is left under them.
lvPoint CRPbDictionaryMenu::getMaxItemSize()
{
    lvPoint pt = CRMenu::getMaxItemSize();
    pt.y = baseItemHeight();
    lvRect client;
    if (_pageItems > 0 && getClientRect(client)) {
        int stretched = (client.height() - dictMenuSeparatorHeight(getSkin()) * (_pageItems - 1)) / _pageItems;
        if (stretched > pt.y)
            pt.y = stretched;
    }
    return pt;
}

int CRPbDictionaryMenu::fittingPageItems()
{
    CRMenuSkinRef skin = getSkin();
    // the count of the skin: only while the window has no size yet
    int skinItems = skin.isNull() ? 0 : skin->getMinItemCount();
    if (skinItems <= 0)
        skinItems = _pageItems > 0 ? _pageItems : 7;
    lvRect client;
    if (!getClientRect(client) || client.height() <= 0)
        return skinItems;
    int sep = dictMenuSeparatorHeight(skin);
    int step = baseItemHeight() + sep;
    if (step <= 0)
        return skinItems;
    int fit = (client.height() + sep) / step;
    if (fit < 1)
        fit = 1;
    if (fit > 30)
        fit = 30;
    return fit;
}

// The page starts with the word given; the dictionary position is right after the lookup of it
bool CRPbDictionaryMenu::newPage(const lString8 & firstWord, const lString8 & firstTranslation)
{
    PbDictSource *dict = _parent->getDictionary();
    lString8 word, translation;
    _pageItems = fittingPageItems();
    _items.clear();
    addItem(new CRPbDictionaryMenuItem(this, 0, firstWord, firstTranslation));
    for (int i = 1; i < _pageItems && dict != NULL; i++) {
        if (!dict->next(word, translation))
            break;
        addItem(new CRPbDictionaryMenuItem(this, i, word, translation));
    }
    _topItem = _selectedItem = 0;
    invalidateMenu();
    return true;
}

bool CRPbDictionaryMenu::nextPage()
{
    PbDictSource *dict = _parent->getDictionary();
    lString8 word, translation;
    if (_items.length() == 0 || dict == NULL)
        return false;
    CRPbDictionaryMenuItem *last = static_cast<CRPbDictionaryMenuItem *>(_items[_items.length() - 1]);

    if (dict->seek(last->getWord()) && dict->next(word, translation))
        return newPage(word, translation);
    return false;
}

bool CRPbDictionaryMenu::prevPage()
{
    PbDictSource *dict = _parent->getDictionary();
    lString8 word, translation;
    if (_items.length() == 0 || dict == NULL)
        return false;
    CRPbDictionaryMenuItem *first = static_cast<CRPbDictionaryMenuItem *>(_items[_topItem]);

    if (dict->seek(first->getWord())) {
        for (int i = 0; i < _pageItems; i++) {
            if (!dict->prev(word, translation))
                break;
            _items.insert(0, new CRPbDictionaryMenuItem(this, i, word, translation));
        }
        int l = _items.length();
        if (l > _pageItems)
            _items.erase(_pageItems, l - _pageItems);
        _selectedItem = getLastOnPage() -1;
        invalidateMenu();
        return true;
    }
    return false;
}

void CRPbDictionaryMenu::setCurItem(int nItem)
{
    int lastOnPage = getLastOnPage();
    if (nItem < _topItem) {
        prevPage();
    } else if (nItem > lastOnPage -1) {
        nextPage();
    } else {
        _items[_selectedItem]->onLeave();
        _items[_selectedItem = nItem]->onEnter();
    }
    _parent->Update();
}

lString8 CRPbDictionaryMenu::getCurItemWord()
{
    CRPbDictionaryMenuItem *item = static_cast<CRPbDictionaryMenuItem *>(_items[_selectedItem]);
    return item->getWord();
}

lString8 CRPbDictionaryMenu::getCurItemTranslation()
{
    CRPbDictionaryMenuItem *item = static_cast<CRPbDictionaryMenuItem *>(_items[_selectedItem]);
    return item->getTranslation();
}

bool CRPbDictionaryMenu::onCommand( int command, int params )
{
    CRLog::trace("CRPbDictionaryMenu::onCommand( %d, %d )", command, params);
    switch (command) {
    case MCMD_CANCEL:
        _parent->closeDictionary();
        return true;
    case MCMD_OK:
        // the article of the row
        _parent->setCurItem(PB_DICT_DEACTIVATE);
        break;
    case PB_CMD_RIGHT:
        _parent->stepItem(1);
        break;
    case PB_CMD_LEFT:
        _parent->stepItem(-1);
        break;
    case PB_CMD_UP:
        if (params > 0)
        {
            prevPage();
            setCurItem( _selectedItem );
        }
        else
            setCurItem(_selectedItem - 1);
        return true;
    case PB_CMD_DOWN:
        if (params > 0)
        {
            nextPage();
            setCurItem( _selectedItem );
        }
        else
            setCurItem(_selectedItem + 1);
        return true;
    default:
        return false;
    }
    if (_selectedItem >= 0 && _selectedItem < _items.length()) {
        CRPbDictionaryMenuItem *item = static_cast<CRPbDictionaryMenuItem *>(_items[_selectedItem]);

        _parent->setTranslation(CRViewDialog::makeFb2Xml(
                _parent->createArticle(item->getWord().c_str(), item->getTranslation().c_str())));
    }
    return true;
}

void CRPbDictionaryMenu::reconfigure( int flags )
{
    int pageitems = _pageItems;
    CRMenu::reconfigure(flags);
    // the window is set up anew at every opening, so a change of the setting is taken here
    _fontScale = pbDictListFontScale();
    _pageItems = fittingPageItems();
    if (_items.length() == 0)
        return;
    if (_pageItems != pageitems) {
        CRPbDictionaryMenuItem *item = static_cast<CRPbDictionaryMenuItem *>(_items[0]);
        if (_parent->isArticleListActive())
            // reload menu contents
            newPage(item->getWord(), item->getTranslation());
        else
            _parent->scheduleDictListUpdate(item->getWord(), item->getTranslation());
    }
}

CRPbDictionaryDialog::CRPbDictionaryDialog( CRGUIWindowManager * wm, CRViewDialog * docwin, lString8 css )
    : CRGUIWindowBase( wm ), _docwin(docwin), _docview(docwin->getDocView()), _docDirty(true), _curPage(0),
    _lastWordX(0), _lastWordY(0), _touchDownX(-1), _touchDownY(-1), _touchInDictView(false), _touchOnBook(false)
{
    _wordSelector = NULL;
    _fullscreen = true;
    CRGUIAcceleratorTableRef acc = _wm->getAccTables().get("dict");
    if ( acc.isNull() )
        acc = _wm->getAccTables().get("dialog");
    _dictView = new CRPbDictionaryView(wm, this);
    if (!css.empty())
        _dictView->getDocView()->setStyleSheet(css);
    int fs = _docview->getDocProps()->getIntDef( PROP_FONT_SIZE, 22 );
    _dictView->getDocView()->setFontSize(fs);
    setAccelerators( acc );
    CRPropRef props = CRPocketBookDocView::instance->getProps();
    _autoTranslate = props->getBoolDef(PROP_POCKETBOOK_DICT_AUTO_TRANSLATE, true);
    _wordTranslated = _dictViewActive = false;
#ifdef CR3_PAGEDOC
    _pages = NULL;
#endif
    CRGUIAcceleratorTableRef mainAcc = CRPocketBookDocView::instance->getAccelerators();
    if (!mainAcc.isNull()) {
        int upKey = 0, upFlags = 0;
        int downKey = 0, downFlags = 0;
        int leftKey = 0, leftFlags = 0;
        int rightKey = 0, rightFlags = 0;
        int key = 0, keyFlags = 0;
        _acceleratorTable->findCommandKey(PB_CMD_UP, 0, upKey, upFlags);
        _acceleratorTable->findCommandKey(PB_CMD_DOWN, 0, downKey, downFlags);
        _acceleratorTable->findCommandKey(PB_CMD_LEFT, 0, leftKey, leftFlags);
        _acceleratorTable->findCommandKey(PB_CMD_RIGHT, 0, rightKey, rightFlags);

#define PB_CHECK_DICT_KEYS(key, flags)\
        (!((key == upKey && flags == upFlags) || (key = downKey && flags == downFlags) ||\
           (key == leftKey && flags == leftFlags) || (key == rightKey && flags == rightFlags)))

        if (mainAcc->findCommandKey(DCMD_PAGEUP, 0, key, keyFlags)) {
            if (PB_CHECK_DICT_KEYS(key, keyFlags))
                _acceleratorTable->add(key, keyFlags, DCMD_PAGEUP, 0);
        }
        if (mainAcc->findCommandKey(DCMD_PAGEDOWN, 0, key, keyFlags)) {
            if (PB_CHECK_DICT_KEYS(key, keyFlags))
                _acceleratorTable->add(key, keyFlags, DCMD_PAGEDOWN, 0);
        }
    }
}

void CRPbDictionaryDialog::startWordSelection()
{
    selectWordOnCurrentPage(true);
}

// Selects the remembered word on the current page; after a page change the first word of the
// page, or a word of its end (fromEnd)
void CRPbDictionaryDialog::selectWordOnCurrentPage(bool translate, bool fromEnd)
{
#ifdef CR3_PAGEDOC
    if (_pages != NULL) {
        // the first word of the screen of the pages, or one of its end
        if (_pages->dictWordEdge(fromEnd)) {
            onPageWord(translate);
            return;
        }
        // a page without text (a scan): the word is typed (the list of the words of the
        // dictionary and its search with the keyboard)
        _selText.clear();
        _dictView->noTranslation();
        _wordTranslated = false;
        setDocDirty();
        if (translate) {
            activateDictView(true);
            _dictView->doActivate();
            _dictView->openSearch();
        }
        Update();
        return;
    }
#endif
    if (isWordSelection())
        endWordSelection();
    _wordSelector = new LVPageWordSelector(_docview);
    int curPage = _docview->getCurPage();
    CRLog::trace("CRPbDictionaryDialog::startWordSelection(), _curPage = %d, _lastWordX=%d, _lastWordY=%d",
                 _curPage, _lastWordX, _lastWordY);
    if (_curPage != curPage) {
        _curPage = curPage;
        _lastWordY = _docview->GetPos();
        _lastWordX = 0;
        if (fromEnd) {
            // the word nearest to the bottom right corner of the page
            _lastWordY += _docview->GetHeight();
            _lastWordX = _docview->GetWidth();
        }
        _selText.clear();
    }
    _wordSelector->selectWord(_lastWordX, _lastWordY);
    if (!translate && !_wordSelector->getSelectedWord()) {
        // a page without words: keep the current article
        setDocDirty();
        return;
    }
    onWordSelection(translate);
}

// Turns the book page from the dictionary; the dictionary window and its article stay as they are
bool CRPbDictionaryDialog::turnBookPage(int command, int params)
{
    if (params == 0)
        params = 1;
#ifdef CR3_PAGEDOC
    if (_pages != NULL) {
        // the next screen of the pages under the window; its first word, or one of its end
        const bool back = command == DCMD_PAGEUP;
        _pages->dictTurn(back ? -1 : 1);
        selectWordOnCurrentPage(false, back && pbDictWindowPosition() == PB_DICT_POSITION_AUTO);
        setDocDirty();
        Update();
        return true;
    }
#endif
    int curPage = _docview->getCurPage();
    bool ret = _docview->doCommand((LVDocCmd)command, params);
    if (curPage != _docview->getCurPage()) {
        // A page turned back is looked at from its end (a tester: "to see once more what text it
        // ended with, the window has to be driven away by hand"). With the window kept away from
        // the word a word of the end of the page is selected, so the window goes to the top;
        // turned forward, the first word is selected and the window is at the bottom, as before.
        // A window set to the top or to the bottom stays there.
        bool back = command == DCMD_PAGEUP && pbDictWindowPosition() == PB_DICT_POSITION_AUTO;
        selectWordOnCurrentPage(false, back);
        if (_dictViewActive)
            _docview->clearSelection();
        setDocDirty();
        Update();
    }
    return ret;
}

void CRPbDictionaryDialog::startWordSelection(lvPoint &pt)
{
#ifdef CR3_PAGEDOC
    if (_pages != NULL) {
        _selText.clear();
        if (_pages->dictWordAt(pt.x, pt.y))
            onPageWord(true);
        else
            selectWordOnCurrentPage(true);
        return;
    }
#endif
    if (isWordSelection())
        endWordSelection();
    _wordSelector = new LVPageWordSelector(_docview);
    _curPage = _docview->getCurPage();
    _selText.clear();
    _lastWordY = pt.y;
    _lastWordX = pt.x;
    _wordSelector->selectWord(_lastWordX, _lastWordY);
    onWordSelection();
}

void CRPbDictionaryDialog::endWordSelection()
{
    if (isWordSelection()) {
        delete _wordSelector;
        _wordSelector = NULL;
        _docview->clearSelection();
        _dictView->clearSelection();
    }
}

void CRPbDictionaryDialog::onWordSelection(bool translate)
{
    CRLog::trace("CRPbDictionaryDialog::onWordSelection()");
    ldomWordEx * word = _wordSelector->getSelectedWord();
    if (!word) {
        _dictView->noTranslation();
        _wordTranslated = false;
        return;
    }
    lvRect dictRc = _dictView->getRect();
    lvRect rc(dictRc);
    lvRect wRc;
    _docview->setCursorPos(word->getWord().getStartXPointer());
    _docview->getCursorRect(wRc);
    lvRect docRect;
    _docwin->getClientRect(docRect);
    // the window stays where the display settings put it, or goes to the half away from the word
    int position = pbDictWindowPosition();
    bool top = position == PB_DICT_POSITION_TOP ||
               (position == PB_DICT_POSITION_AUTO && wRc.bottom > docRect.height() / 2);
    bool bottom = position == PB_DICT_POSITION_BOTTOM ||
                  (position == PB_DICT_POSITION_AUTO && wRc.bottom < docRect.height() / 2);
    if (top) {
        rc.top = 0;
        rc.bottom = _dictView->getDesiredHeight();
        _dictView->setRect(rc);
    } else if (bottom) {
        rc.bottom = _wm->getScreen()->getHeight();
        rc.top = rc.bottom - _dictView->getDesiredHeight();
        _dictView->setRect(rc);
    }
    lvPoint middle = word->getMark().getMiddlePoint();
    _lastWordX = middle.x;
    _lastWordY = middle.y;
    bool firstTime = _selText.empty();
    _selText = word->getText();
    CRLog::trace("_selText = %s", UnicodeToUtf8( _selText).c_str());
    if (!translate) {
        setDocDirty();
        Update();
    } else if (_autoTranslate) {
        if (!firstTime) {
            setDocDirty();
            Update();
            pbGlobals->startTranslateTimer();
        } else
            _wm->onCommand(PB_CMD_TRANSLATE, 0);
    } else {
        if (_wordTranslated || firstTime) {
            if (_prompt.empty()) {
                int key = 0;
                int keyFlags = 0;
                lString32 prompt_msg = lString32(_("Press $1 to translate"));
                if (_acceleratorTable->findCommandKey(MCMD_OK, 0, key, keyFlags))
                    prompt_msg.replaceParam(1, lString32(getKeyName(key, keyFlags)));
                else
                    prompt_msg.replaceParam(1, lString32::empty_str);
                lString8 body;
                body << "<p>" << UnicodeToUtf8(prompt_msg) << "</p";
                _prompt = CRViewDialog::makeFb2Xml(body);
            }
            _dictView->setTranslation(_prompt);
            _wordTranslated = false;
        }
        setDocDirty();
        Update();
    }
}

// The word chosen over the pages of a PDF or a DjVu: as onWordSelection for a word of a book, with
// its text and its place taken from the window of the pages.
void CRPbDictionaryDialog::onPageWord(bool translate)
{
#ifdef CR3_PAGEDOC
    lString32 text;
    lvRect wRc;
    if (_pages == NULL || !_pages->dictWord(text, wRc)) {
        _dictView->noTranslation();
        _wordTranslated = false;
        return;
    }
    // the window stays where the display settings put it, or goes to the half away from the word
    lvRect rc(_dictView->getRect());
    const int middle = _wm->getScreen()->getHeight() / 2;
    const int position = pbDictWindowPosition();
    const bool top = position == PB_DICT_POSITION_TOP || (position == PB_DICT_POSITION_AUTO && wRc.bottom > middle);
    const bool bottom = position == PB_DICT_POSITION_BOTTOM || (position == PB_DICT_POSITION_AUTO && wRc.bottom <= middle);
    if (top) {
        rc.top = 0;
        rc.bottom = _dictView->getDesiredHeight();
        _dictView->setRect(rc);
    } else if (bottom) {
        rc.bottom = _wm->getScreen()->getHeight();
        rc.top = rc.bottom - _dictView->getDesiredHeight();
        _dictView->setRect(rc);
    }
    const bool firstTime = _selText.empty();
    _selText = text;
    setDocDirty();
    if (!translate) {
        Update();
    } else if (_autoTranslate) {
        if (!firstTime) {
            Update();
            pbGlobals->startTranslateTimer();
        } else
            _wm->onCommand(PB_CMD_TRANSLATE, 0);
    } else {
        Update();
    }
#else
    (void)translate;
#endif
}

bool CRPbDictionaryDialog::onCommand( int command, int params )
{
    MoveDirection dir = DIR_ANY;

    CRLog::trace("CRPbDictionaryDialog::onCommand(%d,%d) _dictActive=%d", command, params, _dictViewActive);
    // Page keys turn the book page even when the dictionary window has the focus,
    // like the firmware reader; the article is scrolled inside the dictionary window
    if (command == DCMD_PAGEUP || command == DCMD_PAGEDOWN)
        return turnBookPage(command, params);

    if (_dictViewActive)
        return _dictView->onCommand(command, params);

    if (params == 0)
        params = 1;

    switch ( command ) {
    case MCMD_OK:
        if (!_autoTranslate && !_wordTranslated) {
            _wm->postCommand(PB_CMD_TRANSLATE, 0);
            return true;
        }
        _dictViewActive = true;
        _docview->clearSelection();
        setDocDirty();
        _dictView->setTouchMode(false);
        _dictView->doActivate();
        return true;
    case MCMD_CANCEL:
        _docview->clearSelection();
        _wm->closeWindow( this );
        return true;
    case PB_CMD_LEFT:
        dir = DIR_LEFT;
        break;
    case PB_CMD_RIGHT:
        dir = DIR_RIGHT;
        break;
    case PB_CMD_UP:
        dir = DIR_UP;
        break;
    case PB_CMD_DOWN:
        dir = DIR_DOWN;
        break;
    case PB_CMD_TRANSLATE:
        _dictView->translate(_selText);
        _wordTranslated = true;
        Update();
        return true;
    default:
        return false;
    }
#ifdef CR3_PAGEDOC
    if (_pages != NULL) {
        // the word to the side, or on the line above or under, of the screen of the pages
        _pages->dictWordMove(dir == DIR_LEFT ? -1 : dir == DIR_RIGHT ? 1 : 0,
                             dir == DIR_UP ? -1 : dir == DIR_DOWN ? 1 : 0);
        onPageWord(true);
        return true;
    }
#endif
    CRLog::trace("Before move");
    _wordSelector->moveBy(dir, 1);
    onWordSelection();
    CRLog::trace("After move");
    return true;
}

void CRPbDictionaryDialog::draw()
{
#ifdef CR3_PAGEDOC
    if (_docDirty && _pages != NULL) {
        // the screen of the pages with the word chosen, beside the window
        LVDrawBuf & canvas = *_wm->getScreen()->getCanvas();
        lvRect saveClip;
        canvas.GetClipRect(&saveClip);
        lvRect docRc = getRect();
        lvRect dictRc = _dictView->getRect();
        if (dictRc.top > 0)
            docRc.bottom = dictRc.top - 1;
        else
            docRc.top = dictRc.bottom + 1;
        canvas.SetClipRect(&docRc);
        _pages->dictDrawPage(&canvas);
        canvas.SetClipRect(&saveClip);
        _docDirty = false;
    }
#endif
    if (_docDirty) {
        LVDocImageRef page = _docview->getPageImage(0);
        LVDrawBuf & canvas = *_wm->getScreen()->getCanvas();
        lvRect saveClip;
        canvas.GetClipRect(&saveClip);
        LVDrawBuf * buf = page->getDrawBuf();
        lvRect docRc = getRect();
        lvRect dictRc = _dictView->getRect();
        if (dictRc.top > 0)
            docRc.bottom = dictRc.top - 1;
        else
            docRc.top = dictRc.bottom + 1;
        canvas.SetClipRect(&docRc);
        _wm->getScreen()->draw( buf );
        pbPaperUnder(canvas, _docview, buf);
        canvas.SetClipRect(&saveClip);
        _docDirty = false;
    }
    if (_dictView->isDirty()) {
        _dictView->draw();
        // Night mode: the dictionary window is drawn with the skin colors, invert it like the page
        if (pbNightMode()) {
            lvRect dictRc = _dictView->getRect();
            _wm->getScreen()->getCanvas()->InvertRect(dictRc.left, dictRc.top, dictRc.right, dictRc.bottom);
        }
    }
}

void CRPbDictionaryDialog::Update()
{
    setDirty();
    _wm->update(false);
}

class CRPbIniFile
{
private:
    LVHashTable<lString8, CRPropRef> m_sections;
public:
    CRPbIniFile() : m_sections(8)
    {
    }

    virtual ~CRPbIniFile()
    {
    }

    virtual lString32 getStringDef( const char * sectionName, const char * propName,
                                   const char * defValue = NULL )
    {
        const lString8 name(sectionName);
        CRPropRef section = m_sections.get(name);

        if (section.isNull())
            return lString32( defValue );
        return section->getStringDef( propName, defValue );
    }

    virtual bool loadFromFile( const char * iniFile )
    {
        LVStreamRef stream = LVOpenFileStream( iniFile, LVOM_READ );
        if ( stream.isNull() ) {
            CRLog::error( "cannot open ini file %s", iniFile );
            return false;
        }
        return loadFromStream( stream.get() );
    }

    virtual bool loadFromStream( LVStream * stream )
    {
        lString8 line;
        lString8 section;
        bool eof = false;
        CRPropRef props;
        do {
            eof = !readIniLine(stream, line);
            if ( eof || (!line.empty() && line[0]=='[') ) {
                // eof or [section] found
                // save old section
                if ( !section.empty() ) {
                    m_sections.set( section, props );
                    section.clear();
                }
                // begin new section
                if ( !eof ) {
                    int endbracket = line.pos( cs8("]") );
                    if ( endbracket<=0 )
                        endbracket = line.length();
                    if ( endbracket >= 2 )
                        section = line.substr( 1, endbracket - 1 );
                    else
                        section.clear(); // wrong sectino
                    if ( !section.empty())
                        props = LVCreatePropsContainer();
                }
            } else if ( !section.empty() ) {
                // read definition
                lString8 name;
                lString8 value;
                if ( splitLine( line, cs8("="), name, value ) )  {
                    props->setString( name.c_str(), Utf8ToUnicode(value) );
                } else if ( !line.empty() )
                    CRLog::error("Invalid property in line %s", line.c_str() );

            }
        } while ( !eof );
        return true;
    }
protected:
    bool readIniLine( LVStream *stream, lString8 & dst )
    {
        lString8 line;
        bool flgComment = false;
        bool crSeen = false;
        for ( ; ; ) {
            int ch = stream->ReadByte();
            if ( ch<0 )
                break;
            if ( ch=='#' && line.empty() )
                flgComment = true;
            if ( ch =='\r' ) {
                crSeen = true;
            } else if ( ch=='\n' || crSeen ) {
                if ( flgComment ) {
                    flgComment = false;
                    line.clear();
                    if ( ch!= '\n')
                        line << ch;
                } else {
                    if ( ch!='\n' )
                        stream->SetPos( stream->GetPos()-1 );
                    if ( !line.empty() ) {
                        dst = line;
                        return true;
                    }
                }
                crSeen = false;
            } else {
                line << ch;
            }
        }
        return false;
    }

    bool splitLine( lString8 line, const lString8 & delimiter, lString8 & key, lString8 & value )
    {
        if ( !line.empty() ) {
            int n = line.pos(delimiter);
            value.clear();
            key = line;
            if ( n>0 && n <line.length()-1 ) {
                value = line.substr( n+1, line.length() - n - 1 );
                key = line.substr( 0, n );
                key.trim();
                value.trim();
                return key.length()!=0 && value.length()!=0;
            }
        }
        return false;
    }
};

static void loadPocketBookKeyMaps(CRGUIWindowManager & winman)
{
    // the panels of buttons (keymaps.ini, [panel]): a key map of the user, or one made before them, has no such table
    static const int panelKeys[] = {
        PB_KEY(OK), 0, MCMD_OK, 0,              PB_KEY(BACK), 0, MCMD_CANCEL, 0,        PB_KEY(MENU), 0, MCMD_CANCEL, 0,
        PB_KEY(LEFT), 0, PB_CMD_LEFT, 0,        PB_KEY(RIGHT), 0, PB_CMD_RIGHT, 0,
        PB_KEY(UP), 0, MCMD_SCROLL_BACK, 0,     PB_KEY(DOWN), 0, MCMD_SCROLL_FORWARD, 0,
        PB_KEY(PREV), 0, DCMD_PAGEUP, 0,        PB_KEY(NEXT), 0, DCMD_PAGEDOWN, 0,
        0
    };
    if (winman.getAccTables().get("panel").isNull())
        winman.getAccTables().add("panel", panelKeys);

    CRGUIAcceleratorTable pbTable;
    int commandId, commandParam;

    char *keypress[32], *keypresslong[32];
    #ifdef POCKETBOOK_PRO_FW5
    /**
     * (const char**) is added so that the code will build with the 5.12 inkview.sh
     */
    GetKeyMapping((const char**)keypress, (const char**)keypresslong);
    #else
    GetKeyMapping(keypress, keypresslong);
    #endif

    for (int i = 0; i < 32; i++) {
        if (keypress[i]) {
            CRPocketBookWindowManager::instance->getPocketBookCommand(keypress[i], commandId, commandParam);
            CRLog::trace("keypress[%d] = %s, cmd = %d, param=%d", i, keypress[i], commandId, commandParam);
            if (commandId != -1)
                pbTable.add(i, 0, commandId, commandParam);
        }
        if (keypresslong[i]) {
            CRPocketBookWindowManager::instance->getPocketBookCommand(keypresslong[i], commandId, commandParam);
            CRLog::trace("keypresslong[%d] = %s, cmd = %d, param=%d", i, keypresslong[i], commandId, commandParam);
            if (commandId != -1)
                pbTable.add(i, 1, commandId, commandParam);
        }
    }
    CRGUIAcceleratorTableRef mainTable = winman.getAccTables().get("main");
    if (!mainTable.isNull()) {
        CRLog::trace("main accelerator table is not null");
        mainTable->addAll(pbTable);
    }
}

// The inverse is turned on or off as the item of the settings menu does it: the view swaps the
// colors it shows (LVDocView::propsApply), the colors of the settings stay. This command swapped
// the colors of the view itself as well, and setTextColor() wrote the swapped color of the text
// into the settings: white text on a white page once the inverse was off (the owner, an empty
// screen twice).
void toggleInvertDisplay() {

    CRPropRef props = CRPocketBookDocView::instance->getProps();
    int currentMode = props->getIntDef(PROP_DISPLAY_INVERSE, 0) == 1 ? 0 : 1;
    CRLog::trace("toggleInvertDisplay(): %d", currentMode);

    CRPocketBookDocView::instance->applySetting(PROP_DISPLAY_INVERSE, lString32::itoa(currentMode));

    CRPocketBookWindowManager::instance->update(true);
}

#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)

bool systemPanelShown() {
    return GetPanelType()!=PANEL_DISABLED;
}
void hideSystemPanel(bool screenUpdate) {
    if( systemPanelShown() ) {
        CRLog::trace("hideSystemPanel(): PANEL_DISABLED");
        SetPanelType(PANEL_DISABLED);
        if( screenUpdate )
            CRPocketBookWindowManager::instance->update(true);
    }
}
void showSystemPanel(bool screenUpdate) {
    if( !systemPanelShown() ) {
        CRLog::trace("showSystemPanel(): PANEL_ENABLED");
        SetPanelType(PANEL_ENABLED);
        DrawPanel(NULL, "", "", 0);
        if( screenUpdate )
            PartialUpdate(0, 0, ScreenWidth(), ScreenHeight());
    }
}
void toggleSystemPanel(bool screenUpdate) {
    if( systemPanelShown() )
        hideSystemPanel(screenUpdate);
    else
        showSystemPanel(screenUpdate);
}
void toggleSystemPanel() {
    toggleSystemPanel(true);
}

#endif

// (where the line stood is kept by V3DocViewWin::applySettings when it is turned off)
int pbStatusLineToggled()
{
    CRPropRef props = main_win->getProps();
    if (props->getIntDef(PROP_STATUS_LINE, 0) != 2)
        return 2;
    return props->getIntDef(PROP_POCKETBOOK_STATUS_PLACE, 0) == 1 ? 1 : 0;
}

void toggleStatusLine() {
    const int mode = pbStatusLineToggled();
    CRLog::trace("toggleStatusBar(): %d", mode);
    main_win->applySetting(PROP_STATUS_LINE, lString32::itoa(mode));
    CRPocketBookWindowManager::instance->update(true);
}

#ifndef POCKETBOOK_PRO
extern unsigned long long hwconfig;
#define HWC_KEYBOARD     ((int)((hwconfig >> 12) & 31))
#define HWC_GSENSOR      ((int)((hwconfig >> 20) & 15))
#define HWC_DISPLAY      ((int)((hwconfig >> 4) & 15))
#define HWC_HAS_GSENSOR (HWC_GSENSOR != 0)
#endif

int getPB_keyboardType()
{
    return HWC_KEYBOARD;
}

int getPB_screenType()
{
    return HWC_DISPLAY;
}

bool isGSensorSupported()
{
    return HWC_HAS_GSENSOR;
}

bool isFrontLightSupported() {
    return access( PB_FRONT_LIGHT_BIN, F_OK ) != -1;
}

#ifdef POCKETBOOK_PRO
bool isNetworkSupported() {
    return access( PB_NETWORK_BIN, F_OK ) != -1;
}

bool isAutoConnectSupported() {
    return access( PB_AUTO_CONNECT_BIN, F_OK ) != -1;
}

bool isTaskManagerSupported() {
    return MultitaskingSupported();
}
#endif

bool isBrowserSupported() {
    return access( PB_BROWSER_BINARY, F_OK ) != -1;
}

#ifdef POCKETBOOK_PRO_FW5
bool isBrowserScriptSupported() {
    return access( PB_BROWSER_EXEC_SCRIPT, F_OK ) != -1 && access( PB_BROWSER_SCRIPT, F_OK ) != -1;
}
#endif

void pbLaunchWaitBinary(const char *binary, const char *param1, const char *param2, const char *param3) {
    pid_t cpid;
    cpid = fork();

    switch (cpid) {
        case -1:
            CRLog::error("pbLaunchWaitBinary(): Fork failed!");
            break;

        case 0:
            // The child does nothing but start the program: no line of the log between fork()
            // and exec. The program has a second thread now (the position sync, pb_kosync.cpp),
            // and a lock that thread held at the moment of the fork (the lock of the logger) stays
            // taken in the child for ever: the child waited for it, and the program for the child.
            // A program that does not start ends the child at once, without the exit handlers
            // and the destructors of this program.
            execl(
                binary,
                binary,
                param1,
                param2,
                param3,
                NULL
                );
            _exit(127);

        default:
            CRLog::trace("pbLaunchWaitBinary(): Parent: Waiting for %d to finish", cpid);
            waitpid(cpid, NULL, 0);
            CRLog::trace("pbLaunchWaitBinary(): Parent: Returned from %s", binary);

            #ifdef POCKETBOOK_PRO_FW5

            if( isBrowserScriptSupported() ) {
                CRLog::trace("pbLaunchWaitBinary(): Parent: Restore system panel state (failsafe)");
                toggleSystemPanel(false);
                toggleSystemPanel(false);
            }

            #endif

            CRPocketBookWindowManager::instance->update(true);
    }
}
void pbLaunchWaitBinary(const char *binary, const char *param1, const char *param2) {
    pbLaunchWaitBinary(binary, param1, param2, "");
}
void pbLaunchWaitBinary(const char *binary, const char *param) {
    pbLaunchWaitBinary(binary, param, "");
}
void pbLaunchWaitBinary(const char *binary) {
    pbLaunchWaitBinary(binary, "");
}

void launchBrowser(lString32 url) {

#ifdef POCKETBOOK_PRO_FW5
    if( isBrowserScriptSupported() ) {
        pbLaunchWaitBinary(PB_BROWSER_EXEC_SCRIPT, PB_BROWSER_SCRIPT, UnicodeToUtf8(url).c_str());
        return;
    }
#endif
    if( isBrowserSupported() ) {
        pbLaunchWaitBinary(PB_BROWSER_EXEC, PB_BROWSER_BINARY, UnicodeToUtf8(url).c_str());
    }
    else {
        CRLog::trace("launchBrowser(): The browser binary is not present @ %s", PB_BROWSER_BINARY);
        Message(ICON_WARNING,  const_cast<char*>("CoolReader"), "Couldn't find the browser binary @ " PB_BROWSER_BINARY, 2000);
    }
}


int InitDoc(const char *exename, char *fileName)
{
    static const lChar32 * css_file_name = U"fb2.css"; // fb2

#ifdef __i386__
    CRLog::setStdoutLogger();
    CRLog::setLogLevel(CRLog::LL_TRACE);
#else
    pbLogByDefault();
    InitCREngineLog(USERDATA"/share/cr3/crlog.ini");
#endif

    CRLog::trace("InitDoc()");
    // times of the start stages, see the "perf: start" line
    long long perfT[9];
    perfT[0] = pbPerfNow();

    pbGlobals = new CRPocketBookGlobals(fileName);
    char manual_file[512] = USERDATA"/share/cr3/manual/cr3-manual-en.fb2";
    {
        const char *lang = pbGlobals->getLang();

        if ( lang && lang[0] ) {
            // set translator
            CRLog::info("Current language is %s, looking for translation file", lang);
            lString32 mofilename = USERDATA"/share/cr3/i18n/" + lString32(lang) + ".mo";
            lString32 mofilename2 = USERDATA2"/share/cr3/i18n/" + lString32(lang) + ".mo";
            CRMoFileTranslator * t = new CRMoFileTranslator();
            if ( t->openMoFile( mofilename2 ) || t->openMoFile( mofilename ) ) {
                CRLog::info("translation file %s.mo found", lang);
                CRI18NTranslator::setTranslator( t );
            } else {
                CRLog::info("translation file %s.mo not found", lang);
                delete t;
            }
            sprintf( manual_file, USERDATA"/share/cr3/manual/cr3-manual-%s.fb2", lang );
            if ( !LVFileExists( lString32(manual_file).c_str() ) )
                sprintf( manual_file, USERDATA2"/share/cr3/manual/cr3-manual-%s.fb2", lang );
            // no manual in this language: the English one
            if ( !LVFileExists( lString32(manual_file).c_str() ) )
                strcpy( manual_file, USERDATA"/share/cr3/manual/cr3-manual-en.fb2" );
        }
    }

    const lChar32 * ini_fname = U"cr3.ini";
#ifdef SEPARATE_INI_FILES
    if ( strstr(fileName, ".txt")!=NULL || strstr(fileName, ".tcr")!=NULL) {
        ini_fname = U"cr3-txt.ini";
        css_file_name = U"txt.css";
    } else if ( strstr(fileName, ".rtf")!=NULL ) {
        ini_fname = U"cr3-rtf.ini";
        css_file_name = U"rtf.css";
    } else if ( strstr(fileName, ".htm")!=NULL ) {
        ini_fname = U"cr3-htm.ini";
        css_file_name = U"htm.css";
    } else if ( strstr(fileName, ".epub")!=NULL ) {
        ini_fname = U"cr3-epub.ini";
        css_file_name = U"epub.css";
    } else if ( strstr(fileName, ".doc")!=NULL ) {
        ini_fname = U"cr3-doc.ini";
        css_file_name = U"doc.css";
    } else if ( strstr(fileName, ".chm")!=NULL ) {
        ini_fname = U"cr3-chm.ini";
        css_file_name = U"chm.css";
    } else if ( strstr(fileName, ".pdb")!=NULL ) {
        ini_fname = U"cr3-txt.ini";
        css_file_name = U"txt.css";
    } else {
        ini_fname = U"cr3-fb2.ini";
        css_file_name = U"fb2.css";
    }
#endif

    lString32Collection fontDirs;
    fontDirs.add(lString32(U"" USERFONTDIR));
    fontDirs.add(lString32(U"" SYSTEMFONTDIR));
    fontDirs.add(lString32(U"" USERDATA "/share/cr3/fonts"));
    fontDirs.add(lString32(U"" USERDATA2 "/fonts"));
    CRLog::info("INIT...");
    perfT[1] = pbPerfNow();
    // the list of the fonts is kept between the runs: the font files are not opened one by one
    SetFontListCacheFile(STATEPATH"/cr3/fontlist.cache", CR_PB_VERSION " " CR_PB_BUILD_DATE);
    if (!InitCREngine(exename, fontDirs))
        return 0;
    perfT[2] = pbPerfNow();

    {
        lString32 filename16(fileName);
        lString32 dir = LVExtractPath(filename16);

        CRLog::trace("choosing init file...");
        static const lChar32 * dirs[] = {
            dir.c_str(),
            U"" CONFIGPATH "/cr3/",
            U"" USERDATA2 "/share/cr3/",
            U"" USERDATA "/share/cr3/",
            U"" CONFIGPATH "/cr3/",
            NULL
        };
        lString32 ini;
        CRPropRef props = LVCreatePropsContainer();
        int bpp = 0;

        int fb2Pos = filename16.pos(lString32(U".fb2"));
        if (fb2Pos < 0)
            ini = dir + LVExtractFilenameWithoutExtension(filename16);
        else
            ini = filename16.substr(0, fb2Pos);
        ini.append((lChar32 *)U"_cr3.ini");
        LVStreamRef stream = LVOpenFileStream( ini.c_str(), LVOM_READ );
        if ( stream.isNull() || !props->loadFromStream( stream.get())) {
            for (int i = 0; dirs[i]; i++ ) {
                ini = lString32(dirs[i]) + ini_fname;
                CRLog::debug("Try %s file", UnicodeToUtf8(ini).c_str());
                LVStreamRef stream = LVOpenFileStream( ini.c_str(), LVOM_READ );
                if ( !stream.isNull() ) {
                    if ( props->loadFromStream( stream.get() ) ) {
                        break;
                    }
                }
            }
        }
        int bppOption = props->getIntDef(PROP_POCKETBOOK_GRAYBUFFER_BPP, 0);
        if( bppOption == 0 || (bppOption != 2 && bppOption != 3 && bppOption != 4 && bppOption != 8) ) {
            bpp = GetHardwareDepth();
        }
        if (bpp != 2 && bpp != 3 && bpp != 4 && bpp != 8) {
            bpp = bppOption;
            if (bpp != 2 && bpp != 3 && bpp != 4 && bpp != 8) {
                #ifdef POCKETBOOK_PRO
                bpp = 4;
                #else
                bpp = 2;
                #endif
            }
        }
        // a colour screen: 32 bits of colour (pb_color.h)
        bpp = pbColorSetup(props, bpp);
        CRLog::debug("settings at %s", UnicodeToUtf8(ini).c_str() );
        CRLog::trace("creating window manager...");
        CRPocketBookWindowManager * wm = new CRPocketBookWindowManager(ScreenWidth(), ScreenHeight(), bpp);
        CRMenu::setKeysOnly(QueryTouchpanel() == 0);
        // the library of the emulator (dev/tests/ui) asks where a row of the screen stands; that of a reader has no such
        // function, and nothing is done
        void (*cr3EmulatorNames)(bool (*)(const char *, int *, int *, char *, int)) = NULL;
        *(void **)(&cr3EmulatorNames) = dlsym(RTLD_DEFAULT, "cr3EmulatorNames");
        if (cr3EmulatorNames != NULL)
            cr3EmulatorNames(pbPlaceOf);

        CRPbIniFile devices;
        if ( devices.loadFromFile(USERDATA"/share/cr3/devices.ini") ) {
            lString8 kbdType = lString8::itoa(getPB_keyboardType());

            lString32 keymapFile = devices.getStringDef("keyboard", kbdType.c_str());
            if( !keymapFile.empty() ) {
                CRLog::info("Keymap file specified in the device config: %s",
                            UnicodeToUtf8(keymapFile).c_str());
                props->setStringDef(PROP_KEYMAP_FILE, LVExtractFilenameWithoutExtension(keymapFile));
            }
            lString8 displayType = lString8::itoa(getPB_screenType());

            lString32 skinFile = devices.getStringDef("screen", displayType.c_str());
            if ( !skinFile.empty() ) {
                CRLog::info("Skin file specified in the device config: %s",
                            UnicodeToUtf8(skinFile).c_str());
                props->setStringDef(PROP_SKIN_FILE, LVExtractFilenameWithoutExtension(skinFile));
            }
        } else {
            CRLog::error("Error loading devices configuration");
        }

        const char * keymap_locations [] = {
            CONFIGPATH"/cr3/keymaps",
            USERDATA"/share/cr3/keymaps",
            USERDATA2"/share/cr3/keymaps",
            NULL,
        };

        lString32 keymapFile = props->getStringDef(PROP_KEYMAP_FILE, "keymaps.ini");
        int extPos = keymapFile.pos(".");
        if ( -1==extPos )
            keymapFile.append(".ini");
        if ( !loadKeymaps(*wm, UnicodeToUtf8(keymapFile).c_str(), keymap_locations) &&
                !loadKeymaps(*wm, "keymaps.ini",  keymap_locations)) {
            ShutdownCREngine();
            CRLog::error("Error loading keymap");
            return 0;
        }
        loadPocketBookKeyMaps(*wm);
        // the headers of the pattern files are kept between the runs: the files are not opened
        HyphSetDictListCacheFile(STATEPATH"/cr3/hyphlist.cache");
        // the index of a large XDXF dictionary is kept too: its file is not read whole again
        XdxfDict::setIndexCacheDir(STATEPATH"/cr3");
        HyphMan::initDictionaries(lString32(USERDATA"/share/cr3/hyph/"));

        perfT[3] = pbPerfNow();
        bool skinSet = false;
        CRSkinList &skins = wm->getSkinList();
        skins.openDirectory(NULL, lString32(USERDATA"/share/cr3/skins"));
        skins.openDirectory("flash", lString32(FLASHDIR"/cr3/skins"));
        skins.openDirectory("SD", lString32(USERDATA2"/share/cr3/skins"));
        if ( skins.length() > 0 ) {
            lString32 skinName;

            CRLog::trace("There are some skins - try to select");
            if (props->getString(PROP_SKIN_FILE, skinName)) {
                CRLog::trace("Skin file specified in the settings: %s", skinName.c_str());
                skinSet = wm->setSkin(skinName);
            }
            if (!skinSet) {
                CRLog::info("Try to load default skin");

                lString32 defaultSkin;

                #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
                    // the pb631fw5 skin is drawn for 1072x1448, pb700fw5 for 1264x1680, pb740fw5 for 1404x1872
                    int maxPx = max(ScreenWidth(),ScreenHeight());
                    if( maxPx >= 1872 )
                        defaultSkin = U"pb740fw5";
                    else if( maxPx >= 1680 )
                        defaultSkin = U"pb700fw5";
                    else if( maxPx > 1024 )
                        defaultSkin = U"pb631fw5";
                    else if( maxPx > 800 )
                        defaultSkin = U"pb626fw5";
                    else
                        defaultSkin = U"pb62x";
                #else
                    defaultSkin = U"default";
                #endif

                skinSet = wm->setSkin(defaultSkin);
            }
        }
        if (!skinSet && !wm->loadSkin(lString32(CONFIGPATH"/cr3/skin"))) {
            if (!wm->loadSkin(lString32(USERDATA2"/share/cr3/skin"))) {
                if (!wm->loadSkin(lString32(USERDATA"/share/cr3/skin"))) {
                    CRLog::error("Error loading skin");
                    delete wm;
                    ShutdownCREngine();
                    return 0;
                }
            }
        }

        pbApplyMenuFont(wm, props);

        perfT[4] = pbPerfNow();
        CRLog::trace("init cache...");
        ldomDocCache::init(lString32(STATEPATH"/cr3/.cache"), PB_CR3_CACHE_SIZE);
        if (!ldomDocCache::enabled())
            ldomDocCache::init(lString32(USERDATA2"/share/cr3/.cache"), PB_CR3_CACHE_SIZE);
        if (!ldomDocCache::enabled())
            ldomDocCache::init(lString32(USERDATA"/share/cr3/.cache"), PB_CR3_CACHE_SIZE);
        // Memory of the open book. The engine keeps the text and the layout of a book in blocks
        // and holds unpacked only as many of them as a limit lets it; the others are read from
        // the cache file and unpacked again when they are needed. The limit of the build is
        // 10 MB, a quarter of it for the text: a book of 1160 pages had 2.8 MB of text and every
        // layout read 113 blocks back, 125 to 180 ms (InkPad 4, 2026-11-17). The limit is taken
        // from the memory of the device now: a quarter of it, 10 to 256 MB; reading is what the
        // device is for. It is a ceiling, not an allocation: a book takes what its size needs,
        // so a small book takes as little as before.
        {
            long totalKb = 0;
            FILE * meminfo = fopen( "/proc/meminfo", "r" );
            if ( meminfo != NULL ) {
                char line[128];
                while ( fgets( line, sizeof(line), meminfo ) ) {
                    if ( sscanf( line, "MemTotal: %ld kB", &totalKb ) == 1 )
                        break;
                }
                fclose( meminfo );
            }
            double limitMb = totalKb / 1024.0 / 4;
            if ( limitMb < 10 )
                limitMb = 10;
            if ( limitMb > 256 )
                limitMb = 256;
            setStorageMaxUncompressedSizeFactor( (float)( limitMb / 10 ) );
            CRLog::info("book memory: the device has %ld MB, up to %.0f MB of a book are held unpacked", totalKb / 1024, limitMb);
        }
        // The cache file of a book is read and checked whole when it is opened: 67 ms for a file
        // of 3.8 MB, more for a larger book, at every start. Each block is checked again when
        // it is read, and a file that was being written is marked as such in its header. So the
        // whole file is checked only after a run that did not end the proper way.
        {
            bool cleanExit = access( PB_RUN_MARKER, F_OK ) == -1;
            enableCacheFileContentsValidation( !cleanExit );
            FILE * marker = fopen( PB_RUN_MARKER, "wb" );
            if ( marker != NULL )
                fclose( marker );
            CRLog::info("book cache: the whole file is %s when a book is opened (the run before %s)",
                        cleanExit ? "not checked" : "checked", cleanExit ? "ended properly" : "did not end properly");
        }

        perfT[5] = pbPerfNow();
        CRLog::trace("creating main window...");
        // (on a gray screen a color written into the settings by hand works as ever)
        LVDocView::setTextColorTurned(pbColorScreenFound());
        main_win = new CRPocketBookDocView(wm, lString32(USERDATA"/share/cr3"));
        CRLog::trace("setting colors...");
        main_win->getDocView()->setBackgroundColor(0xFFFFFF);
        main_win->getDocView()->setTextColor(0x000000);
        main_win->getDocView()->setFontSize( 20 );
        if (manual_file[0])
            main_win->setHelpFile( lString32( manual_file ) );
        if (!main_win->loadDefaultCover(lString32(CONFIGPATH"/cr3/cr3_def_cover.png")))
            if (!main_win->loadDefaultCover(lString32(USERDATA2"/share/cr3/cr3_def_cover.png")))
                main_win->loadDefaultCover(lString32(USERDATA"/share/cr3/cr3_def_cover.png"));
        if ( !main_win->loadCSS(lString32(CONFIGPATH"/cr3/")   + lString32(css_file_name) ) )
            if ( !main_win->loadCSS(  lString32(USERDATA"/share/cr3/" ) + lString32(css_file_name) ) )
                main_win->loadCSS( lString32(USERDATA2"/share/cr3/" ) + lString32(css_file_name) );
        main_win->setBookmarkDir(lString32(FLASHDIR"/cr3_notes/"));
        CRLog::debug("Loading settings...");
        main_win->loadSettings( ini );
        // PocketBook settings that are not in cr3.ini yet get the value the code uses for them,
        // so that the settings menu shows which choice is in effect
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_DICT_POSITION, PB_DICT_POSITION_AUTO);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_DICT_EXACT, 0);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_NOTES_WINDOW, PB_NOTES_TAP);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_DICT_LIST_FONT, 100);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_DICT_ARTICLE_FONT, 100);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_DICT_KEYBOARD, PB_DICT_KEYBOARD_CR);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_ROTATE_MODE, PB_ROTATE_MODE_360);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_PAGE_PREPARE, 1);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_TOC_COLLAPSED, 1);
        // (without a value the row of the settings showed none, and a tap on it could not change it)
        main_win->getProps()->setIntDef(PROP_CTRL_RTL_PAGE_TURN, 1);
        main_win->getProps()->setIntDef(PROP_TAP_ZONE_HEIGHT_1, 33);
        main_win->getProps()->setIntDef(PROP_TAP_ZONE_HEIGHT_2, 33);
        main_win->getProps()->setIntDef(PROP_TAP_ZONE_WIDTH_1, 33);
        main_win->getProps()->setIntDef(PROP_TAP_ZONE_WIDTH_2, 33);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_GRAYBUFFER_BPP, 0);
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_PAPER_STRENGTH, PB_PAPER_STRENGTH_USUAL);
        PbFileManager::setDefaults(main_win->getProps());
        PbWifiTransfer::setDefaults(main_win->getProps());
        if (pbColorScreenFound())
            main_win->getProps()->setIntDef(PROP_POCKETBOOK_COLOR, 1);
#ifdef CR3_PAGEDOC
        // the picture mode: a new file starts with every page levelled by itself and its content
        // in the screen (the owner's word: a scan is crooked more often than not), and a page turn
        // that shows the next page at once
        // A PDF with text and a DjVu with a text layer are read as books. The values are one set
        // for both kinds of files; a reader that ran a build with a set for each kind keeps what
        // it had chosen for PDF.
        {
            CRPropRef pages = main_win->getProps();
            pages->setIntDef(PROP_POCKETBOOK_PAGES_SCALE,
                             pages->getIntDef("cr3.pocketbook.pdf.scale", PB_PAGE_SCALE_AUTO));
            pages->setIntDef(PROP_POCKETBOOK_PAGES_LEAFING,
                             pages->getIntDef("cr3.pocketbook.pdf.leafing", PB_PAGE_LEAF_PAGE));
            pages->setIntDef(PROP_POCKETBOOK_PAGES_TEXT, pages->getIntDef("cr3.pocketbook.pdf.text", 1));
            pages->setIntDef(PROP_POCKETBOOK_PAGES_ORIENTATION, -1);
            pages->setIntDef(PROP_POCKETBOOK_PAGES_LAST_LINE, 0);
        }
#endif
        main_win->getProps()->setIntDef(PROP_POCKETBOOK_MENU_WINDOW, 1);
        {
            // The first start of the program on this reader puts it first for its kinds of files
            // (pb_openwith.h); the firmware is told that its list has changed.
            const int firstStart = pbOpenWithFirstStart();
            if (firstStart == PB_OPEN_FIRST_SET)
                pbOpenWithNotify();
            // The switch of the Applications screen of the versions up to 0.0.8.7 goes at that first
            // start (a package copied by hand leaves it there; the update over the network removes
            // it, install.sh). Once: a switch the user puts there afterwards stays.
            if (firstStart != PB_OPEN_FIRST_DONE_BEFORE
                    && unlink("/mnt/ext1/applications/Cool Reader Selector.app") == 0)
                CRLog::info("the switch \"Cool Reader Selector\" of the Applications screen is removed");
#ifdef POCKETBOOK_PRO
            // the title and the icon of the item "CoolReader" of the Applications screen
            pbAppItemSet();
#endif
            // "Open with": the settings show what the list of the reader says, whoever wrote it
            int openWith[PB_OPEN_GROUP_COUNT];
            pbOpenWithStates(openWith);
            for (int g = 0; g < PB_OPEN_GROUP_COUNT; g++)
                main_win->getProps()->setInt(pbOpenWithProp(g), openWith[g]);
        }
        #ifdef POCKETBOOK_PRO
        PbOta::setDefaults(main_win->getProps());
        PbKosync::setDefaults(main_win->getProps());
        #endif

        int orient;
        if (GetGlobalOrientation() == -1 || pbGlobals->getKeepOrientation() == 0 || pbGlobals->getKeepOrientation() == 2) {
            orient = pocketbook_orientations[GetOrientation()];
        } else {
            orient = main_win->getProps()->getIntDef(PROP_POCKETBOOK_ORIENTATION,
                                                     pocketbook_orientations[GetOrientation()]);
            SetOrientation(cr_oriantations[orient]);
        }
        perfT[6] = pbPerfNow();
        PbStatsView::init(lString32(STATEPATH"/cr3"));
        if ( !main_win->loadHistory(lString32(STATEPATH"/cr3/.cr3hist")) )
            CRLog::error("Cannot read history file");
        perfT[7] = pbPerfNow();
        LVDocView * _docview = main_win->getDocView();
        _docview->setBatteryState(CR_BATTERY_STATE_DISCHARGING, CR_BATTERY_CHARGER_NO, GetBatteryPower());
        wm->activateWindow( main_win );
        wm->restoreOrientation(orient);
        web::waiting = pbNetWaits;
        long long perfActivated = pbPerfNow();
#ifdef CR3_PAGEDOC
        // A PDF with text is read as a book made of it (pb_pdfbook.h): the book window loads
        // that book. Any other PDF or DjVu file (or an archive with one) is shown by the picture
        // mode: its window stands over the book window, which holds no book then.
        lString32 pdfBook;
        bool waits = false;
        if ( PbPageWindow::isPageFile( lString32(fileName) ) && pbPdfBookFor( lString32(fileName), pdfBook, waits )
                && main_win->loadDocument( pdfBook ) ) {
            // read as a book
        } else if ( waits ) {
            // its book is being made: nothing is open until it is there
            pbNothingOpen = true;
            pbWaitBefore.clear();
            pbBookWaitShow( wm, lString32(fileName), PB_WAIT_OPEN );
        } else if ( PbPageWindow::isPageFile( lString32(fileName) ) ) {
            if ( !PbPageWindow::open( wm, lString32(fileName) ) ) {
                printf("Cannot open file %s\n", fileName);
                delete wm;
                return 0;
            }
        } else
#endif
        if ( !main_win->loadDocument( lString32(fileName) ) ) {
            printf("Cannot open book file %s\n", fileName);
            delete wm;
            return 0;
        }
        perfT[8] = pbPerfNow();
        if (pbPerfOn()) {
            pbCpuLog("after the start");
            CRLog::info("perf: processor when the program started: %d MHz", pbCpuStartMhz);
            // Only what is known already goes to the log. The number of bookmarks was here: the
            // record of the reading history it was taken from is made by asking the book for its
            // position, and that lays the book out. The log must not change what the program does.
            CRLog::info("perf: fonts registered %s", FontListWasCached() ? "from the kept list"
                                                                         : "from the font files, the list is written");
            CRLog::info("perf: start: before init %.1f ms, language %.1f, fonts %.1f (%d fonts), keymaps and "
                        "hyphenation %.1f, skin %.1f, cache %.1f, window and settings %.1f, history %.1f, "
                        "window activation and orientation %.1f, book %.1f; screen %d x %d, depth %d (hardware %d), "
                        "pages %d",
                        PB_PERF_MS(perfT[0] - pbPerfProcessStart), PB_PERF_MS(perfT[1] - perfT[0]),
                        PB_PERF_MS(perfT[2] - perfT[1]), fontMan->GetFontCount(), PB_PERF_MS(perfT[3] - perfT[2]),
                        PB_PERF_MS(perfT[4] - perfT[3]), PB_PERF_MS(perfT[5] - perfT[4]),
                        PB_PERF_MS(perfT[6] - perfT[5]), PB_PERF_MS(perfT[7] - perfT[6]),
                        PB_PERF_MS(perfActivated - perfT[7]), PB_PERF_MS(perfT[8] - perfActivated),
                        ScreenWidth(), ScreenHeight(), bpp, GetHardwareDepth(),
                        _docview->getPageCount());
            pbLogStep("start");
        }
        CRPocketBookDocView::instance->startGSensorPolling();


    }
    return 1;
}

const char * getEventName(int evt)
{
    static char buffer[64];

    switch(evt) {
    case EVT_INIT:
        return "EVT_INIT";
    case EVT_EXIT:
        return "EVT_EXIT";
    case EVT_SHOW:
        return "EVT_SHOW";
    case EVT_HIDE:
        return "EVT_HIDE";
    case EVT_KEYPRESS:
        return "EVT_KEYPRESS";
    case EVT_KEYRELEASE:
        return "EVT_KEYRELEASE";
    case EVT_KEYREPEAT:
        return "EVT_KEYREPEAT";
    case EVT_POINTERUP:
        return "EVT_POINTERUP";
    case EVT_POINTERDOWN:
        return "EVT_POINTERDOWN";
    case EVT_POINTERMOVE:
        return "EVT_POINTERMOVE";
    case EVT_POINTERLONG:
        return "EVT_POINTERLONG";
    case EVT_POINTERHOLD:
        return "EVT_POINTERHOLD";
    case EVT_ORIENTATION:
        return "EVT_ORIENTATION";
    case EVT_SNAPSHOT:
        return "EVT_SNAPSHOT";
    case EVT_MP_STATECHANGED:
        return "EVT_MP_STATECHANGED";
    case EVT_MP_TRACKCHANGED:
        return "EVT_MP_TRACKCHANGED";
    case EVT_PREVPAGE:
        return "EVT_PREVPAGE";
    case EVT_NEXTPAGE:
        return "EVT_NEXTPAGE";
    case EVT_OPENDIC:
        return "EVT_OPENDIC";
#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
    case EVT_MTSYNC:
        return "EVT_MTSYNC";
#endif
#ifdef POCKETBOOK_PRO
    case EVT_BACKGROUND:
        return "EVT_BACKGROUND";
    case EVT_FOREGROUND:
        return "EVT_FOREGROUND";
    case EVT_ACTIVATE:
        return "EVT_ACTIVATE";
#endif
    default:
        sprintf(buffer, "%d", evt);
        return buffer;
    }
    return "";
}

static bool commandCanRepeat(int command)
{
    switch (command) {
    case DCMD_LINEUP:
    case PB_CMD_PAGEUP_REPEAT:
    case PB_CMD_PAGEDOWN_REPEAT:
    case DCMD_LINEDOWN:
    case MCMD_SCROLL_FORWARD_LONG:
    case MCMD_SCROLL_BACK_LONG:
    case MCMD_NEXT_ITEM:
    case MCMD_PREV_ITEM:
    case MCMD_NEXT_PAGE:
    case MCMD_PREV_PAGE:
    case MCMD_LONG_FORWARD:
    case MCMD_LONG_BACK:
    case PB_CMD_LEFT:
    case PB_CMD_RIGHT:
    case PB_CMD_UP:
    case PB_CMD_DOWN:
        return true;
    }
    return false;
}

CRGUITouchEventType getTouchEventType(int inkview_evt)
{
    switch (inkview_evt) {
    case EVT_POINTERDOWN:
        return CRTOUCH_DOWN;
    case EVT_POINTERLONG:
        return CRTOUCH_DOWN_LONG;
    case EVT_POINTERUP:
        return CRTOUCH_UP;
    #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
    case EVT_MTSYNC:
        return CRTOUCH_MULTI_TOUCH;
    #endif
    }
    return CRTOUCH_MOVE;
}

lString32 getPbModelNumber() {
    CRLog::trace("getPbModelNumber()");
    lString32 model = lString32(GetDeviceModel());
    model.replace(lString32(" "), lString32(""));
    model.replace(lString32("PocketBook"), lString32(""));
    model.replace(lString32("PB"), lString32(""));
    CRLog::trace("getPbModelNumber(): %s", UnicodeToUtf8(model).c_str());
    return model;
}

#ifdef POCKETBOOK_PRO
// "Close book" took as long as the firmware took to answer about the book (libbookstate, see
// CRPocketBookDocView::tellFirmwarePage): the page stayed on the screen for 5 seconds when the
// firmware was busy, and half a second more when the power-off cover was not made yet. The Home
// key had no such wait: the firmware shows the home screen and the program works behind it.
// "Close book" goes the same way now, in three steps.
// 1. On the screen: the files the program keeps itself are written (the statistics, the position,
//    the settings, the history; 0.1 to 0.2 s), then the firmware is asked to put the program to
//    the background. The reader can open the next book only after the home screen is shown, so
//    another copy of the program started for that book finds the files complete, and this copy
//    writes none of them again.
// 2. In the background (EVT_BACKGROUND, SetSaveStateTimer): the power-off cover and the page for
//    the library of the firmware.
// 3. The program ends, a moment later: when the reader has tapped the same book meanwhile the
//    firmware puts this copy back on the screen (EVT_FOREGROUND), and it stays, as after the
//    Home key.
// GoToBackground is looked up at run time; without it, or when no EVT_BACKGROUND comes, the book
// is closed as before, on the screen.
#define PB_QUIT_FALLBACK_MS 1500
#define PB_QUIT_END_MS 150
#define PB_QUIT_SEND_MS 8000    // the longest the program stays behind the home screen for the place being sent

static void pbQuitFallback()
{
    if (pbQuitStage != 1)
        return;
    pbQuitStage = 0;
    CRLog::info("Close book: no EVT_BACKGROUND in %d ms, the book is closed on the screen", PB_QUIT_FALLBACK_MS);
    if (CRPocketBookWindowManager::instance->getWindowCount() != 0)
        CRPocketBookWindowManager::instance->closeAllWindows();
}

static void pbQuitEnd()
{
    if (pbQuitStage != 3)
        return;
#ifdef POCKETBOOK_PRO
    // the position sync: the place of the book is on its way to the server, nobody waits for it on the screen
    if (PbKosync::instance().sending() && pbPerfNow() - pbQuitAt < PB_QUIT_SEND_MS * 1000LL) {
        SetHardTimer("QuitEnd", pbQuitEnd, PB_QUIT_END_MS);
        return;
    }
#endif
    CRLog::info("Close book: done %.1f ms after the command, the program ends", PB_PERF_MS(pbPerfNow() - pbQuitAt));
    pbLogStep("close book");
#ifdef POCKETBOOK_PRO
    // what the firmware lists as the program leaves: a tester of a colour reader tells that the
    // library does not open after it
    pbTasksToLog("as the program ends after \"Close book\"");
#endif
    pbVfpReport();
    CloseApp();
}

// EVT_FOREGROUND: the firmware has put the program back on the screen
static void pbQuitForegrounded()
{
    // 1: the answer to the request has not come yet, the fallback decides
    if (pbQuitStage < 2)
        return;
    ClearTimer(pbQuitEnd);
    pbQuitStage = 0;
    CRLog::info("Close book: the reader came back to the book before the program ended, the program stays");
    // it gave up its name when the book was closed (pbQuitViaBackground): without one the next book would be opened by a
    // second copy of the program beside this one
    pbInstancePublish();
}

bool pbQuitInProgress()
{
    return pbQuitStage != 0;
}

void SetSaveStateTimer(){
    if (exiting || !CRPocketBookDocView::instance) return;
    if (pbQuitStage == 1) {
        // "Close book": the files are written already
        ClearTimer(pbQuitFallback);
        pbQuitStage = 2;
        long long t = pbPerfNow();
        CRPocketBookDocView::instance->quitTellFirmware();
        pbRefreshHomeLater();
        CRLog::info("Close book: in the background %.1f ms after the command; the power-off cover and the page "
                    "for the firmware took %.1f ms", PB_PERF_MS(t - pbQuitAt), PB_PERF_MS(pbPerfNow() - t));
        pbQuitStage = 3;
        SetHardTimer("QuitEnd", pbQuitEnd, PB_QUIT_END_MS);
        return;
    }
    if (pbQuitStage != 0)
        return;
    exiting = true;
    CRPocketBookDocView::instance->closing();
    exiting = false;
    pbRefreshHomeLater();
}

bool pbQuitViaBackground()
{
    if (pbQuitStage != 0)
        return true; // a second command while the first is at work
    // A reader with a colour screen closes its book on the screen, as every version before
    // 0.0.8-opds did. On a PocketBook 700 Era Color (PB700K3, firmware 6.10) the library of the
    // firmware did not open after "Close book" until the reader was restarted, and the way the
    // program ends is what it does differently from other programs there. Whether that is the
    // cause is not known yet. (The screen, not the colour setting: the hang was seen with the
    // release 0.0.8.6-opds, which has no colour.) Gray readers keep the fast way.
    if (pbColorScreenFound()) {
        static bool told = false;
        if (!told) {
            told = true;
            CRLog::info("Close book: a reader with a colour screen, the book is closed on the screen");
        }
        return false;
    }
    if (exiting || CRPocketBookDocView::instance == NULL || !MultitaskingSupported())
        return false;
    static void (*goToBackground)() = NULL;
    static bool looked = false;
    if (!looked) {
        looked = true;
        void * lib = dlopen("libinkview.so", RTLD_LAZY);
        if (lib != NULL)
            *(void **)(&goToBackground) = dlsym(lib, "GoToBackground");
        if (goToBackground == NULL)
            CRLog::info("Close book: GoToBackground is not in libinkview, the book is closed on the screen");
    }
    if (goToBackground == NULL)
        return false;
    pbQuitAt = pbPerfNow();
    // one copy of the program: this one closes its book and takes no more books
    pbInstanceWithdraw();
    CRPocketBookDocView::instance->saveOwnFiles();
    pbQuitStage = 1;
    SetHardTimer("QuitFallback", pbQuitFallback, PB_QUIT_FALLBACK_MS);
    CRLog::info("Close book: the files are written in %.1f ms, the firmware is asked for the home screen",
                PB_PERF_MS(pbPerfNow() - pbQuitAt));
    goToBackground();
    return true;
}

#ifdef POCKETBOOK_PRO_FW5

bool restoringFrontLightRequired = false;

void toggleFrontLight() {
    SwitchFrontlightState();
}
void turnOffFrontLightIfNeeded() {
    restoringFrontLightRequired = GetFrontlightState() >= 0;
    if( restoringFrontLightRequired )
        SwitchFrontlightState();
}
void restoreFrontLightIfNeeded() {
    if( restoringFrontLightRequired ) {
        SwitchFrontlightState();
        restoringFrontLightRequired = false;
    }
}
int getFrontLightValue() {
    return min(max(GetFrontlightState(), 0), 100);
}
void setFrontLightValue(int value) {

    // Turn off front light
    if( value <= 0 ) {
        if( GetFrontlightState() > 0 )
            SetFrontlightState(-1);
    }

    // Max value
    else if( value >= 100 ) {
        if( GetFrontlightState() < 100 )
            SetFrontlightState(100);
    }

    // Adjust brightness
    else {
        SetFrontlightState(value);
    }
}

int getFrontLightColorValue() {
    return min(max((*inkview_GetFrontlightColor)(), 0), 100);
}
void setFrontLightColorValue(int value) {

    // Min
    if( value <= 0 ) {
        if( (*inkview_GetFrontlightColor)() > 0 )
            (*inkview_SetFrontlightColor)(0);
    }

    // Max
    else if( value >= 100 ) {
        if( (*inkview_GetFrontlightColor)() < 100 )
            (*inkview_SetFrontlightColor)(100);
    }

    // Adjust brightness
    else {
        (*inkview_SetFrontlightColor)(value);
    }
}

#endif

// The next page of a right-to-left book is on the left: a swipe and the tap zones turn its pages
// the other way ("Right-to-left books" of the control settings). The keys of the reader are not
// changed: they are named "next" and "back", not left and right.
bool pbTurnsRightToLeft()
{
    CRPocketBookDocView * win = CRPocketBookDocView::instance;
    if (win == NULL || win->getProps()->getIntDef(PROP_CTRL_RTL_PAGE_TURN, 1) != 1)
        return false;
    return win->getDocView()->isRightToLeftBook();
}

static bool isPageTurnCommand(int command)
{
    // (the moves by a chapter go forward and back as the page turns do: in a right-to-left
    // book their zones change sides with them)
    return command == DCMD_PAGEDOWN || command == DCMD_PAGEUP || command == DCMD_MOVE_BY_CHAPTER
        || command == PB_CMD_PAGEDOWN_REPEAT || command == PB_CMD_PAGEUP_REPEAT;
}

void pbCommandForBookZone(int zone, CRPropRef props, bool longTap, int & command, int & param)
{
    getCommandForTapZone(zone, props, longTap, command, param);
    if (zone < 1 || zone > 9 || !isPageTurnCommand(command) || !pbTurnsRightToLeft())
        return;
    // The zones are in rows of three. The left and the right one change places only when both
    // turn pages: "next" set on both sides stays so, and a zone with another action keeps it.
    const int row = (zone - 1) / 3;
    const int column = (zone - 1) % 3;
    int otherCommand = 0, otherParam = 0;
    getCommandForTapZone(row * 3 + (2 - column) + 1, props, longTap, otherCommand, otherParam);
    if (isPageTurnCommand(otherCommand)) {
        command = otherCommand;
        param = otherParam;
    }
}

// A vertical drag of a finger sets the front light ("Front Light Swipes" of the control
// settings): the color in the left half of the screen where the device has one, the brightness
// elsewhere. The window of a book and the window of the pages of a PDF or a DjVu both call it (a
// tester: over the pages the gestures did not set the light as they do over a text). True when
// the drag is a vertical one: the caller does nothing else with it. A drag that has set the
// light makes the lift of the finger do nothing (ignoreNextTouchRelease, pbTouchReleaseTaken).
// startY is moved to the finger when the light follows the way of the finger.
bool pbFrontLightSwipe(int startX, int & startY, int x, int y)
{
#ifdef POCKETBOOK_PRO_FW5
    if (!pbLightSwipeVertical(startX, startY, x, y))
        return false;
    const int mode = main_win->getProps()->getIntDef(PROP_CTRL_FRONT_LIGHT_SWIPES, PB_LIGHT_SWIPE_DYNAMIC);
    if (mode != PB_LIGHT_SWIPE_FIXED && mode != PB_LIGHT_SWIPE_DYNAMIC)
        return true;
    const bool color = gotFrontLightColor && startX < ScreenWidth() / 2;
    const int current = mode == PB_LIGHT_SWIPE_DYNAMIC ? (color ? getFrontLightColorValue() : getFrontLightValue()) : 0;
    const int value = pbLightSwipeValue(mode, current, startY, y, ScreenHeight());
    if (color)
        setFrontLightColorValue(value);
    else
        setFrontLightValue(value);
    if (mode == PB_LIGHT_SWIPE_DYNAMIC)
        startY = y;
    ignoreNextTouchRelease = true;
    return true;
#else
    return false;
#endif
}

// True, once, when the finger that is lifted has set the front light on its way: its lift is
// no tap and no page turn.
bool pbTouchReleaseTaken()
{
    if (!ignoreNextTouchRelease)
        return false;
    ignoreNextTouchRelease = false;
    return true;
}

// True while two fingers are on the screen: the firmware reports the places of both (the same
// test the window of a book starts its pinch with).
bool pbTwoFingersAt(int & x1, int & y1, int & x2, int & y2)
{
#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
    iv_mtinfo * mti;
    if (inkview_GetTouchInfo && (mti = (*inkview_GetTouchInfo)())) {
        iv_mtinfo_54 * mti54 = (iv_mtinfo_54 *)mti; // iv_mtinfo changed starting with firmware 5.4
        const bool mtinfo_new = (fw_major > 5) || (fw_major == 5 && fw_minor >= 4);
        x1 = mtinfo_new ? mti54[0].x : mti[0].x;
        y1 = mtinfo_new ? mti54[0].y : mti[0].y;
        x2 = mtinfo_new ? mti54[1].x : mti[1].x;
        y2 = mtinfo_new ? mti54[1].y : mti[1].y;
        return (x1 != 0 || y1 != 0) && (x2 != 0 || y2 != 0) && (x1 != x2 || y1 != y2);
    }
#endif
    (void)x1; (void)y1; (void)x2; (void)y2;
    return false;
}

bool pbTwoFingersDown()
{
    int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    return pbTwoFingersAt(x1, y1, x2, y2);
}

int pbPinchMoves()
{
    return pbScreenDpi() / 8;
}

bool pbPinching()
{
    return main_win != NULL && main_win->getProps()->getIntDef(PROP_CTRL_PINCH_ZOOM, 1) != 0 && pbTwoFingersDown();
}

bool pbNetworkConnected() {
    return strlen(web::get(PB_NETWORK_TEST_URL).c_str()) > 100;
}

/**
 * Enable/Disable pocketbook network
 *
 * @param  action  connect/disconnect
 */
bool pbNetwork(const char *action) {

    CRLog::trace("pbNetwork(%s)", action);

    if( strcmp(action,"connect") && pbNetworkConnected() ) {
        CRLog::trace("pbNetwork(): Already connected");
        return true;
    }
    if( strcmp(action,"connect") == 0 && isAutoConnectSupported() ) {
        CRLog::trace("pbNetwork(): Connect using '%s'", PB_AUTO_CONNECT_BIN);
        pbLaunchWaitBinary(PB_AUTO_CONNECT_BIN);
    }
    else if( isNetworkSupported() ) {
        CRLog::trace("pbNetwork(): Connect using '%s'", PB_NETWORK_BIN);
        pbLaunchWaitBinary(PB_NETWORK_BIN, action);
    }
    else {
        CRLog::error("pbNetwork(): Network isn't supported! You shouldn't be able to get here.");
        Message(ICON_WARNING,  const_cast<char*>("CoolReader"), "Couldn't find the network binary  @ " PB_NETWORK_BIN, 2000);
    }

    bool connected = pbNetworkConnected();
    if( connected )
        CRLog::trace("pbNetwork(): Conected");
    else
        CRLog::error("pbNetwork(): Couldn't connect");

    return connected;
}

#endif

void stopStandByTimer();
void restartStandByTimer();
void enterStandByMode() {

    if( isStandByMode || pbBookWindowGone )
        return;

    // the page is not read while the device is in standby
    PbStatsView::flush();
    pbPagePrepareCancel();
    pbClockCancel();

    #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)

    // Hide menu if visible
    if( isTouchMenuVisible ) {
        CRPocketBookQuickMenuWindow::instance->SelfClose();
    }

    // Hide system panel if visible
    hideSystemPanel(false);

    #endif

    // Draw cover
    pbCoverForStandBy();
    if( standByImage ) {
        // ClearScreen();
        DrawBitmap(0, 0, standByImage);
    }

    // Or dim screen
    else {
        DimArea(0, 0, ScreenWidth(), ScreenHeight(), 128);
    }

    // Draw bottom centered lock image
    if( standByLockImage ) {
        DrawBitmap(
            (ScreenWidth() - standByLockImage->width) / 2,
            ScreenHeight() - standByLockImage->height - 10,
            standByLockImage
            );
    }

    // DitherArea(0, 0, ScreenWidth(), ScreenHeight(), A2DITHER, DITHER_DIFFUSION);

    FullUpdate();
    #ifdef POCKETBOOK_PRO_FW5
    turnOffFrontLightIfNeeded();
    #endif
    isStandByMode = true;
    stopStandByTimer();
}
void exitStandByMode() {
    if( !isStandByMode )
        return;
    #ifdef POCKETBOOK_PRO_FW5
    restoreFrontLightIfNeeded();
    #endif

    int updateInterval = CRPocketBookScreen::instance->getFullUpdateInterval();
    CRPocketBookScreen::instance->setFullUpdateInterval(1);
    CRPocketBookWindowManager::instance->update(true);
    CRPocketBookScreen::instance->setFullUpdateInterval(updateInterval);

    isStandByMode = false;
    restartStandByTimer();
    pbClockArm(true);
}
void restartStandByTimer() {

    // CloseApp can synchronously destroy the document during an input event.
    if (exiting || !CRPocketBookDocView::instance) return;
    CRPropRef props = CRPocketBookDocView::instance->getProps();
    int delay = props->getIntDef(PROP_DISPLAY_STANDBY, 5);

    // called on every event: the touch panel does not appear or vanish while the program runs
    static int touchPanel = -1;
    if( touchPanel < 0 )
        touchPanel = QueryTouchpanel() != 0 ? 1 : 0;
    if( delay < 1 || !touchPanel )
        return;

    stopStandByTimer();
    SetHardTimer("enterStandByMode", enterStandByMode, delay * 60000);
}
void stopStandByTimer() {
    ClearTimer(enterStandByMode);
}

// One line of the log for an event that reached the screen: where its time went
static void pbPerfLog(const char * what, long long start)
{
    long long total = pbPerfNow() - start;
    long long other = total - pbPerf.draw - pbPerf.stats - pbPerf.battery - pbPerf.compare - pbPerf.blit -
            pbPerf.eink;
    // The page number is asked only of a book that is laid out. Asking it of a book whose
    // settings have just been changed lays the book out at once: with the log on, a font size
    // chosen in its list was applied under the settings menu, with the wait icon left on the menu
    // (InkPad 4, 2026-11-17), while without the log the book is laid out when it is shown again.
    // (an event that closed the program has no book any more)
    int page = main_win != NULL && !pbBookWindowGone && main_win->getDocView()->IsRendered() ? main_win->getDocView()->getCurPage() + 1 : 0;
    CRLog::info("perf: %s: total %.1f ms, to screen %.1f: page draw %.1f, stats %.1f, battery %.1f, compare %.1f, "
                "blit %.1f, %s %.1f, other %.1f; updates %d, page %d, processor %d MHz; engine: %d paragraphs "
                "formatted in %.1f ms, %d pictures drawn in %.1f, %d scaled from a buffer in %.1f%s%s%s",
                what, PB_PERF_MS(total),
                PB_PERF_MS(pbPerf.toScreen), PB_PERF_MS(pbPerf.draw),
                PB_PERF_MS(pbPerf.stats), PB_PERF_MS(pbPerf.battery), PB_PERF_MS(pbPerf.compare),
                PB_PERF_MS(pbPerf.blit), pbPerf.mode, PB_PERF_MS(pbPerf.eink), PB_PERF_MS(other), pbPerf.updates,
                page, pbCpuMhz(),
                crPerf.formats, crPerf.formatMs, crPerf.images, crPerf.imageMs, crPerf.rescales, crPerf.rescaleMs,
                pbPerf.imageReady == 1 ? ", image ready" : (pbPerf.imageReady == 0 ? ", image drawn now" : ""),
                pbPerf.imageReady == 0 && *pbPerf.imageWhy ? ": page prepare " : "",
                pbPerf.imageReady == 0 ? pbPerf.imageWhy : "");
}

// Cover of the book for the power-off logo of the firmware (USERLOGOPATH/bookcover) and for the
// standby screen of CoolReader. The firmware call that makes it takes 0.5 to 1.8 s, and it was
// made at the first show of every start, right after the first page: taps waited all that time.
//  - The cover is kept with the key of its book (PB_COVER_KEY_FILE): file, size, time, screen.
//    The same book at the next start: nothing is made, and the saved picture is read only when
//    the standby screen needs it.
//  - Another book: the cover is made after PB_COVER_PAUSE_MS without taps and key presses, or
//    when the standby screen needs it, or when the book is closed, whatever comes first.
#define PB_COVER_KEY_FILE STATEPATH"/cr3/bookcover.key"
#define PB_COVER_PAUSE_MS 3000
static bool pbCoverPending = false;    // the cover of the open book is not made yet
static bool pbCoverLoadTried = false;  // the saved cover was asked for the standby screen

static lString8 pbCoverKey()
{
    lString8 name = UnicodeToLocal(pbGlobals->getFileName());
    struct stat st;
    long long size = 0, mtime = 0;
    if (stat(name.c_str(), &st) == 0) {
        size = (long long)st.st_size;
        mtime = (long long)st.st_mtime;
    }
    char tail[96];
    snprintf(tail, sizeof(tail), "|%lld|%lld|%dx%d|%d", size, mtime, ScreenWidth(), ScreenHeight(), GetHardwareDepth());
    name += tail;
    return name;
}

static lString8 pbCoverKeyStored()
{
    lString8 key;
    FILE * f = fopen(PB_COVER_KEY_FILE, "rb");
    if (f == NULL)
        return key;
    char buf[2048];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    key = buf;
    return key;
}

static void pbCoverTimer();

// starts the pause, or starts it anew
static void pbCoverArm()
{
    if (pbCoverPending)
        SetHardTimer(const_cast<char *>("PowerOffCover"), pbCoverTimer, PB_COVER_PAUSE_MS);
}

static void pbCoverMake()
{
    if (!pbCoverPending || pbGlobals == NULL || main_win == NULL)
        return;
    // the file that is open by its name is not open yet: the cover would be that of the book before it (pbOpenedTold asks anew)
    if (pbNothingOpen)
        return;
    pbCoverPending = false;
    ClearTimer(pbCoverTimer);
    long long perfT0 = pbPerfNow();
    bool save = true;
    ibitmap *cover = NULL;

    // Try getting cover with the system function
    cover = GetBookCover(
        UnicodeToLocal(pbGlobals->getFileName()).c_str(),
        ScreenWidth(),
        ScreenHeight()
        );
    CRLog::trace("GetBookCover(): GetBookCover(%s, %d, %d);",
        UnicodeToLocal(pbGlobals->getFileName()).c_str(),
        ScreenWidth(),
        ScreenHeight()
        );
    CRLog::trace("GetBookCover(): ibitmap *cover = %p", cover);

    #ifdef POCKETBOOK_PRO

    // Try getting library cached cover
    if( !cover ) {
        lString8 libCachePath = lString8(USERDATA"/cover_chache/1");
        libCachePath += lString8(UnicodeToLocal(pbGlobals->getFileName())).substr(strlen(FLASHDIR));
        libCachePath += lString8(".png");

        if( access( libCachePath.c_str(), F_OK ) != -1 ) {

            // Load image
            LVImageSourceRef cachedFile = LVCreateFileCopyImageSource( lString32(libCachePath.c_str()) );

            // Stretch image
            if( !cachedFile.isNull() ) {
                cachedFile = LVCreateStretchFilledTransform(
                    cachedFile,
                    ScreenWidth(),
                    ScreenHeight(),
                    IMG_TRANSFORM_STRETCH,
                    IMG_TRANSFORM_STRETCH
                    );

                // Convert to ibitmap
                if( !cachedFile.isNull() )
                    cover = LVImageSourceRef_to_ibitmab(cachedFile);
            }
        }
    }

    #endif

    // If none worked - generate an ugly ass cover
    if( !cover ) {

        PbBitmapBuf coverBuf( ScreenWidth(), ScreenHeight(), GetHardwareDepth() );

        lString32 authors = main_win->getDocView()->getAuthors();
        lString32 title = main_win->getDocView()->getTitle();
        lString32 series = main_win->getDocView()->getSeries();
        if (title.empty())
            title = _("Untitled");

        if (coverBuf.ok())
        LVDrawBookCover(
            coverBuf.buf(),
            main_win->getDocView()->getCoverPageImage(),
            true,
            lString8(DEFAULTFONT),
            title,
            authors,
            series,
            0
            );

        cover = coverBuf.take();
    }

    // If somehow there is a cover
    if (cover) {

        // Get previous cover
        ibitmap *cover_prev = LoadBitmap( USERLOGOPATH"/bookcover");
        if (cover_prev) {

            // Compare covers
            if( cover->scanline * cover->height == cover_prev->scanline * cover_prev->height &&
                memcmp(cover->data,cover_prev->data,cover->scanline * cover->height) == 0 ) {
                save = false;
            }
        }
        // free(cover_prev);

        // Save new cover if needed
        if (save) {
            CRLog::trace("Save bookcover for power off logo");
            SaveBitmap( USERLOGOPATH"/bookcover", cover);
            // WriteStartupLogo(cover); // Not used but added here... just in case it might be needed
            standByImage = cover;
            free(cover_prev);
        }
        else {
            standByImage = cover_prev;
            free(cover);
        }
    }

    if (cover) {
        FILE * f = fopen(PB_COVER_KEY_FILE, "wb");
        if (f != NULL) {
            lString8 key = pbCoverKey();
            fwrite(key.c_str(), 1, key.length(), f);
            fclose(f);
        }
    }
    pbCoverLoadTried = true;
    if (pbPerfOn())
        CRLog::info("perf: power-off cover made in %.1f ms, %s", PB_PERF_MS(pbPerfNow() - perfT0),
                    !cover ? "no cover" : (save ? "saved" : "the saved one is the same"));
}

static void pbCoverTimer()
{
    // in the standby mode the cover is made by enterStandByMode() itself
    if (exiting || isStandByMode)
        return;
    pbCoverMake();
}

// The picture of the standby screen: the cover made in this run, or the one saved by an earlier one
static void pbCoverForStandBy()
{
    pbCoverMake();
    if (standByImage == NULL && !pbCoverLoadTried) {
        pbCoverLoadTried = true;
        long long perfT0 = pbPerfNow();
        standByImage = LoadBitmap( USERLOGOPATH"/bookcover");
        if (pbPerfOn())
            CRLog::info("perf: saved power-off cover read for the standby screen in %.1f ms", PB_PERF_MS(pbPerfNow() - perfT0));
    }
}

static bool need_save_cover = false;
#ifdef POCKETBOOK_PRO
// Back from the background: the reader comes back to the book. The firmware keeps the program
// alive when the reader leaves to the home screen, and opening the same book later shows the
// program as it was left, with the settings menu or the touch menu still open over the page
// (reported from InkPad 4: "sometimes a menu is open when I enter the book"). The touch menu is
// closed, and every window over the book (or over the pages of a PDF or a DjVu): the settings
// menu the way the Back key closes it, level by level, so what was changed in it is applied; the
// main menu, the lists, a catalog, the dictionary and the others too (the owner, 2026-11-22: the
// program must not remember a menu left open; a catalog and the dictionary had been kept).
// Returns the number of the windows closed. The caller draws the page: the firmware shows the
// canvas as the program left it, and without a draw of ours the closed menu stayed on the screen
// over a program that already was in the book (InkPad 4, 2026-11-17).
static bool pbMenusClosedOnReturn = false;
static int pbCloseMenusOverBook()
{
    CRPocketBookWindowManager * wm = CRPocketBookWindowManager::instance;
    if (wm == NULL)
        return 0;
#ifdef CR3_PAGEDOC
    // (the window that waits for a book is no menu: it goes on, pbBookWaitBack)
    if (pbBookWaitShown())
        return 0;
#endif
    int closed = 0;
    if (isTouchMenuVisible && CRPocketBookQuickMenuWindow::instance != NULL) {
        CRPocketBookQuickMenuWindow::instance->SelfCloseNoUpdate();
        closed++;
    }
    for (int guard = 0; guard < 16 && wm->getWindowCount() > 1; guard++) {
        CRGUIWindow * top = wm->getTopVisibleWindow();
        if (top == NULL || top == main_win
#ifdef CR3_PAGEDOC
                || top == PbPageWindow::instance
#endif
                )
            break;
        const int count = wm->getWindowCount();
        if (top->getSkinName() == lString32("#settings")) {
            // the way the Back key closes it: what was changed in the settings is applied
            top->onCommand(MCMD_CANCEL, 0);
            wm->processPostedEvents();
        } else if (top->leavesAlone()) {
            // the menu of a long tap with its submenu: closed by the menu itself, which owns the submenu and tells the
            // list under it
            wm->askToLeave();
            wm->processPostedEvents();
        } else {
            // closed as it is: its Back key would open the screen it came from (a list of
            // catalogs, the settings) over the book again
            wm->closeWindow(top);
        }
        if (wm->getWindowCount() >= count)
            break;
        closed++;
    }
    if (closed > 0) {
        // A window closed here has not tidied up as its Back key does: the word chosen for the
        // dictionary, the text found, the link picked would stay marked on the page.
        if (main_win != NULL && main_win->getDocView() != NULL)
            main_win->getDocView()->clearSelection();
        CRLog::info("Back from the background: %d menu window(s) over the book closed", closed);
    }
    return closed;
}
#endif

// The thread the program runs in (main). The position sync has a thread of its own that calls
// the firmware to turn Wi-Fi on (pb_kosync.cpp): should the firmware hand events of the program
// to that thread while it is there, they are not handled in it (the program is made for one
// thread), and the log tells.
static pthread_t pbMainThread;

#ifdef POCKETBOOK_PRO
// ---- One copy of the program at a time (pb_singlecopy.h has the rules and the reason).
// The copy that runs names itself in PB_INSTANCE_FILE when it shows its first page. A start of the
// program that finds it there (the launcher script first, the program itself when the script could
// not) leaves the book in PB_OPEN_FILE, gives the running copy the screen and ends; the running
// copy opens the book when it comes to the screen (pbTakeOpenRequest). KOReader does the same on
// these readers (platform/pocketbook/koreader.app, tryOpenBook of its device.lua).
// Every step goes to the log with the words "one copy:". A start that gives its book away ends
// before it has a log of its own: its lines go to PB_COPIES_LOG, while the log is on.
//
// Tried first, on the reader of the owner: a new copy asked the older ones to end (CloseTask). A
// copy idle in the background ended in 0.2 s and all was well; one that was still writing its files
// ended 1.5 to 2 s later, and at that moment the firmware made its home screen the active task and
// took the new copy off the screen. That way is not taken.
#define PB_INSTANCE_FILE "/tmp/cr3-pb.instance"
#define PB_OPEN_FILE "/tmp/cr3-pb.open"
#define PB_COPIES_LOG "/mnt/ext1/cr3log.copies.log"

// A small file as a string; empty when it is not there
static std::string pbSmallFile(const char * path)
{
    std::string text;
    FILE * f = fopen(path, "rb");
    if (f == NULL)
        return text;
    char buf[4096];
    const size_t n = fread(buf, 1, sizeof(buf), f);
    fclose(f);
    text.assign(buf, n);
    return text;
}

// A small file written whole under another name and put in place
static bool pbSmallFileWrite(const char * path, const std::string & text)
{
    const std::string temp = std::string(path) + ".new";
    FILE * f = fopen(temp.c_str(), "wb");
    if (f == NULL)
        return false;
    const bool written = fwrite(text.data(), 1, text.size(), f) == text.size();
    if (fclose(f) != 0 || !written || rename(temp.c_str(), path) != 0) {
        unlink(temp.c_str());
        return false;
    }
    return true;
}

// A start without a book (the item "CoolReader" of the Applications screen) opens the book that
// was open last: its name is kept in this file, written when a book is named to the program.
#define PB_LAST_BOOK_FILE STATEPATH "/cr3/last.book"

void pbRememberLastBook(const lString32 & book)
{
    static std::string written;
    const std::string name = UnicodeToUtf8(book).c_str();
    if (name.empty() || name == written)
        return;
    // on a reader that never had the program the folder is not there yet
    mkdir(STATEPATH, 0777);
    mkdir(STATEPATH "/cr3", 0777);
    if (pbSmallFile(PB_LAST_BOOK_FILE) == name || pbSmallFileWrite(PB_LAST_BOOK_FILE, name))
        written = name;
}

// The book of a start without a book: the one that was open last, if its file is there; else the
// manual in the language of the reader (the first start on a reader, or the book was removed).
static std::string pbBookForStart(bool & manual)
{
    std::string book = pbSmallFile(PB_LAST_BOOK_FILE);
    manual = false;
    // a book of an archive is named "archive@/file": the archive is the file to be there
    const std::string file = book.substr(0, book.find("@/"));
    if (!file.empty() && access(file.c_str(), R_OK) == 0)
        return book;
    manual = true;
    std::string lang = "en";
    iconfig * gc = OpenConfig(const_cast<char *>(GLOBALCONFIGFILE), NULL);
    if (gc != NULL) {
        lang = ReadString(gc, const_cast<char *>("language"), const_cast<char *>("en"));
        CloseConfig(gc);
    }
    if (lang == "ua")
        lang = "uk";
    const char * dirs[] = { USERDATA "/share/cr3/manual/", USERDATA2 "/share/cr3/manual/" };
    for (int i = 0; i < 2; i++) {
        book = std::string(dirs[i]) + "cr3-manual-" + lang + ".fb2";
        if (access(book.c_str(), R_OK) == 0)
            return book;
    }
    return USERDATA "/share/cr3/manual/cr3-manual-en.fb2";
}

// A line of a start of the program that has no log of its own (see above)
static void pbCopiesFileLog(const char * fmt, ...)
{
    if (access(USERDATA "/share/cr3/crlog.ini", F_OK) != 0)
        return;
    struct stat st;
    const bool tooBig = stat(PB_COPIES_LOG, &st) == 0 && st.st_size > 200 * 1024;
    FILE * f = fopen(PB_COPIES_LOG, tooBig ? "w" : "a");
    if (f == NULL)
        return;
    struct timeval tv;
    gettimeofday(&tv, NULL);
    const time_t sec = tv.tv_sec;
    struct tm t;
    localtime_r(&sec, &t);
    fprintf(f, "%04d/%02d/%02d %02d:%02d:%02d.%04d INFO ", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour,
            t.tm_min, t.tm_sec, (int)(tv.tv_usec / 100));
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}

// The tasks of the firmware; `toLog`: a line for each of them
static std::vector<PbTaskRow> pbTaskRows(bool toLog, int ownTask)
{
    std::vector<PbTaskRow> rows;
    int list[64];
    memset(list, 0, sizeof(list));
    const int answered = GetTaskList(list, 64);
    int n = answered > 64 ? 64 : answered;
    if (n <= 0) {
        // the answer is no count: the numbers written to the list are taken
        n = 0;
        while (n < 64 && list[n] != 0)
            n++;
    }
    if (toLog)
        CRLog::info("one copy: the firmware lists %d tasks (GetTaskList = %d)", n, answered);
    for (int i = 0; i < n; i++) {
        taskinfo * info = GetTaskInfo(list[i]);
        const subtaskinfo * sub = info != NULL && info->nsubtasks > 0 && info->subtasks != NULL ? &info->subtasks[0] : NULL;
        const PbTaskRow row(list[i], info != NULL ? (int)info->mainpid : 0,
                            info != NULL && info->appname != NULL ? info->appname : "", info != NULL,
                            sub != NULL ? sub->id : 0);
        rows.push_back(row);
        if (!toLog)
            continue;
        if (info == NULL)
            CRLog::info("one copy:   task %d: the firmware gives no information", list[i]);
        else
            CRLog::info("one copy:   task %d: process %d, application \"%s\", flags 0x%x, %d subtasks; the first: number %d, "
                        "name \"%s\", book \"%s\"%s", list[i], (int)info->mainpid, row.app.c_str(), info->flags,
                        info->nsubtasks, row.subtask, sub != NULL && sub->name != NULL ? sub->name : "",
                        sub != NULL && sub->book != NULL ? sub->book : "",
                        PbSingleCopy::isOwn(row, ownTask, (int)getpid(), (int)getppid()) ? " (this copy)" : "");
    }
    return rows;
}

// The tasks of the firmware to the log, at a moment named by `when`. The firmware is asked only
// while the log is on: the log must not change what the program does.
static void pbTasksToLog(const char * when)
{
    if (!pbPerfOn() || !MultitaskingSupported())
        return;
    CRLog::info("one copy: the tasks of the firmware %s:", when);
    pbTaskRows(true, GetCurrentTask());
}

// This copy shows its first page: it can be given books now. The log gets the tasks of the
// firmware and the number of other copies of the program that run (none is expected).
static void pbInstancePublish()
{
    const int pid = (int)getpid();
    if (!MultitaskingSupported()) {
        CRLog::info("one copy: process %d: the firmware runs one program at a time, there are no other copies", pid);
        return;
    }
    const int own = GetCurrentTask();
    const std::vector<PbTaskRow> rows = pbTaskRows(true, own);
    const size_t others = PbSingleCopy::others(rows, own, pid, (int)getppid()).size();
    // A reader with a colour screen: the copy does not name itself, so nothing is handed over
    // and every start opens its book itself, as before the rule of one copy. It is one of the
    // two things the program does with the tasks of the firmware; on a PocketBook 700 Era Color
    // the library of the firmware did not open after a book was closed (see pbQuitViaBackground),
    // and until the cause is known the program leaves the tasks alone there.
    if (pbColorScreenFound()) {
        CRLog::info("one copy: process %d is the task %d of the firmware; other copies of the program running: %d; "
                    "off on a reader with a colour screen: a later start opens its book itself", pid, own, (int)others);
        return;
    }
    const bool written = own > 0 && pbSmallFileWrite(PB_INSTANCE_FILE, PbSingleCopy::instanceText(own, pid));
    CRLog::info("one copy: process %d is the task %d of the firmware; other copies of the program running: %d; %s", pid,
                own, (int)others, written ? "a later start of the program gives its book to this copy ("
                                            PB_INSTANCE_FILE ")"
                                          : "this copy could NOT name itself, a later start opens its book itself");
}

// This copy ends or closes its book: it takes no more books
static void pbInstanceWithdraw()
{
    int task = 0, pid = 0;
    if (!PbSingleCopy::parseInstance(pbSmallFile(PB_INSTANCE_FILE), task, pid) || pid != (int)getpid())
        return;
    unlink(PB_INSTANCE_FILE);
    CRLog::info("one copy: process %d takes no more books (it ends or closes its book)", pid);
}

// A start of the program, before anything is loaded: a running copy gets the book and the screen.
// The launcher script does this before the program is started at all; this is for a firmware
// where the script could not (no iv2sh). True: the book is given away, this start ends.
static bool pbHandBookToRunningCopy(const char * book)
{
    int task = 0, pid = 0;
    if (!PbSingleCopy::parseInstance(pbSmallFile(PB_INSTANCE_FILE), task, pid) || pid == (int)getpid())
        return false;
    char proc[64];
    sprintf(proc, "/proc/%d/cmdline", pid);
    if (!PbSingleCopy::isOurProcess(pbSmallFile(proc)) || !MultitaskingSupported() || GetTaskInfo(task) == NULL) {
        // the copy named there is gone
        unlink(PB_INSTANCE_FILE);
        pbCopiesFileLog("one copy: process %d: the copy named in " PB_INSTANCE_FILE " (task %d, process %d) does not run; "
                        "this start opens the book itself", (int)getpid(), task, pid);
        return false;
    }
    // a start without a book (the item of the Applications screen): the copy is shown as it is
    const bool noBook = book == NULL || book[0] == 0;
    if (!noBook) {
        const std::string text = PbSingleCopy::openText(book);
        if (text.empty() || !pbSmallFileWrite(PB_OPEN_FILE, text))
            return false;
    }
    const int rc = SetActiveTask(task, 0);
    pbCopiesFileLog("one copy: process %d, started %s%s, gives the screen to the running copy (task %d, process %d): "
                    "SetActiveTask = %d, %.0f ms after the start; this start ends", (int)getpid(),
                    noBook ? "without a book" : "for the book ", noBook ? "" : book, task, pid, rc,
                    PB_PERF_MS(pbPerfNow() - pbPerfProcessStart));
    return true;
}

// The book another start of the program was made for is opened in this copy, the way the first
// file is opened (InitDoc). False, with the reason: what was open is open again.
/// The Back key over a page with the plate that leads back (pb_returnbar.h): uses it, a long press closes it. False: there is none.
static bool pbReturnKey(bool isLong)
{
    CRGUIWindow * top = CRPocketBookWindowManager::instance->getTopVisibleWindow();
    const PbReturnBar::Part part = isLong ? PbReturnBar::CROSS : PbReturnBar::BACK;
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL) {
        if (top != PbPageWindow::instance || !pbReturnBarOfPages().isShown())
            return false;
        PbPageWindow::instance->returnBar(part == PbReturnBar::BACK);
        return true;
    }
#endif
    if (top != CRPocketBookDocView::instance || !pbReturnBarOfBook().isShown())
        return false;
    CRPocketBookDocView::instance->returnBar(part);
    return true;
}

void pbFollowLink(const lString32 & link)
{
    if (CRPocketBookDocView::instance != NULL)
        CRPocketBookDocView::instance->followLink(link);
}

static void pbTellBookOpened();

/// A book is open: the firmware learns which one the task shows now; the cover for the power-off logo.
static void pbOpenedTold(const lString32 & file)
{
    pbTellTaskBook(file, main_win->getDocView()->getTitle());
    if (pbCoverKeyStored() != pbCoverKey()) {
        pbCoverPending = true;
        pbCoverArm();
    }
}

static bool pbOpenHandedFile(const lString32 & fn, const char * & why)
{
    CRPocketBookWindowManager * wm = CRPocketBookWindowManager::instance;
    if (wm == NULL || main_win == NULL) {
        why = "the program has no book window";
        return false;
    }
    if (!LVFileExists(pbQuoteFileOf(fn))) {
        why = "the file is not there";
        return false;
    }
#ifdef BACKGROUND_CACHE_FILE_CREATION
    wm->cancelCacheSwap();
#endif
    lString32 before = pbGlobals->getFileName();
    LVDocView * view = main_win->getDocView();
#ifdef CR3_PAGEDOC
    if (pbBookWaitShown()) {
        // another book instead of the one that is being made: that one was never open
        before = pbWaitBefore;
        pbBookWaitDrop("another book is opened");
    }
#endif
    // What was read here is kept: the position of the book, or the page of the PDF or DjVu file
    // (the window of its pages goes, as for a book of the list of the recent ones). The page was
    // told to the firmware when this copy left the screen.
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        wm->closeWindow(PbPageWindow::instance);    // (it keeps its page when it goes)
    else
#endif
        view->savePosition();
    main_win->saveHistory(lString32::empty_str);
    bool opened = false;
    for (int attempt = 0; attempt < 2 && !opened; attempt++) {
        // the book asked for; when it does not open, the one that was open
        const lString32 path = attempt == 0 ? fn : before;
        if (path.empty())
            break;
        pbGlobals->setFileName(path);
#ifdef CR3_PAGEDOC
        lString32 pdfBook;
        bool waits = false;
        if (PbPageWindow::isPageFile(path) && pbPdfBookFor(path, pdfBook, waits) && main_win->loadDocument(pdfBook))
            opened = true;
        else if (waits) {
            // opened by pbBookWaitDone() when its book is made; until then nothing is told to anybody
            pbNothingOpen = true;
            pbWaitBefore = before;
            pbBookWaitShow(wm, path, PB_WAIT_OPEN);
            return true;
        } else if (PbPageWindow::isPageFile(path))
            opened = PbPageWindow::open(wm, path);
        else
#endif
            opened = main_win->loadDocument(path);
        if (opened)
            pbNothingOpen = false;
        if (attempt == 0 && !opened)
            why = "the file is not opened";
        else if (attempt == 1)
            return false;
    }
    if (!opened)
        return false;
    pbOpenedTold(fn);
    return true;
}

static bool pbOpenHandedBook(const lString32 & fn, const char * & why)
{
    const bool opened = pbOpenHandedFile(fn, why);
#ifdef CR3_PAGEDOC
    // instead of a file that was waited for, and neither this one nor the one before it opens: there is nothing to show
    if (!opened && pbNothingOpen && !pbBookWaitShown())
        CRPocketBookWindowManager::instance->postCommand(MCMD_QUIT, 0);
#endif
    return opened;
}

#ifdef CR3_PAGEDOC
/// The file that was waited for is not read: the book that was open before it again, or out of the program.
static void pbWaitGoBack()
{
    CRPocketBookWindowManager * wm = CRPocketBookWindowManager::instance;
    const lString32 before = pbWaitBefore;
    const char * why = "";
    const bool opened = !before.empty() && pbOpenHandedFile(before, why);
    if (!opened && pbNothingOpen) {
        // (the program closes as by "Close book"; nothing was open, and nothing is told of it)
        CRLog::info("nothing is open: the program ends%s%s", before.empty() ? "" : ", the book before is not opened: ", why);
        wm->postCommand(MCMD_QUIT, 0);
        return;
    }
    wm->update(true);
    if (opened)
        pbTellBookOpened();
}

void pbBookWaitDone(const lString32 & path, PbBookWaitKind kind, bool made)
{
    CRPocketBookWindowManager * wm = CRPocketBookWindowManager::instance;
    if (!made) {
        // (it is not tried at every opening; "View as a book" of the menu tries again)
        PbPageWindow::setMode(path, PB_PAGE_MODE_PAGES);
        pbMessageLater(ICON_INFORMATION, "CoolReader", _("No book could be made of this file, it is shown as it is."), 4000);
    }
    if (kind == PB_WAIT_PAGES) {
        if (made && PbPageWindow::instance != NULL && PbPageWindow::instance->path() == path)
            PbPageWindow::instance->onCommand(PB_PAGEVIEW_CMD_AS_BOOK, 0);
        wm->update(true);
        return;
    }
    lString32 book;
    bool waits = false;
    bool opened = made && pbPdfBookFor(path, book, waits) && main_win->loadDocument(book);
    if (waits)
        pbBookJobStop("the book that was made is not there");
    if (!opened)
        opened = PbPageWindow::open(wm, path);
    if (!opened) {
        pbWaitGoBack();
        return;
    }
    pbNothingOpen = false;
    pbOpenedTold(path);
    PbFileManager::instance().bookShown();
    wm->update(true);
    pbTellBookOpened();
}

void pbBookWaitCancelled(const lString32 & path, PbBookWaitKind kind)
{
    CRPocketBookWindowManager * wm = CRPocketBookWindowManager::instance;
    CRLog::info("the book of %s is not waited for: %s", UnicodeToUtf8(path).c_str(),
                kind == PB_WAIT_PAGES ? "its pages are shown again" : pbWaitBefore.empty() ? "the program leaves the file"
                                                                                          : "the book before it is opened again");
    if (kind == PB_WAIT_PAGES) {
        pbBookWaitDrop("the cross was pressed");
        wm->postEvent(new CRGUIUpdateEvent(true));
        return;
    }
    pbWaitGoBack();
}
#endif

// This copy comes to the screen: a start of the program may have left it a book to open.
// True when the screen was drawn here (the book opened, or the one that was open shown again).
static bool pbTakeOpenRequest()
{
    if (access(PB_OPEN_FILE, F_OK) != 0)
        return false;
    const std::string book = PbSingleCopy::parseOpen(pbSmallFile(PB_OPEN_FILE));
    unlink(PB_OPEN_FILE);
    const int pid = (int)getpid();
    if (book.empty()) {
        CRLog::info("one copy: process %d: the request to open a book names no book", pid);
        return false;
    }
    const lString32 fn(book.c_str());
    if (fn == pbGlobals->getFileName()) {
        CRLog::info("one copy: process %d is given the book it has open: %s", pid, book.c_str());
        return false;
    }
    if (exiting || pbQuitStage != 0) {
        CRLog::info("one copy: process %d is given the book %s and does not open it: it is ending", pid, book.c_str());
        return false;
    }
    CRLog::info("one copy: process %d is given the book %s by another start of the program", pid, book.c_str());
    const long long t = pbPerfNow();
    const char * why = "";
    // the screens of the file manager go: the book is shown
    PbFileManager::instance().closeForBook(CRPocketBookWindowManager::instance);
    // (every other screen over the book is closed already: pbCloseMenusOverBook at EVT_FOREGROUND)
    const bool opened = pbOpenHandedBook(fn, why);
    if (CRPocketBookWindowManager::instance != NULL)
        CRPocketBookWindowManager::instance->update(true);
    // after the screen is drawn: a message shown before it was drawn over at once
    if (!opened)
        pbMessageLater(ICON_WARNING, "CoolReader", "@Cant_open_file", 3000);
    CRLog::info("one copy: process %d: the book is %s in %.0f ms%s%s", pid, opened ? "opened" : "NOT opened",
                PB_PERF_MS(pbPerfNow() - t), opened ? "" : ": ", opened ? "" : why);
    return CRPocketBookWindowManager::instance != NULL;
}
#endif

#ifdef POCKETBOOK_PRO
// A reader turned off in a book starts with that book, and starts its home screen and the scan of
// the library after it. When that is done it puts the book on the screen once more: 9.4 to 10.0 s
// after the start of the program in four logs of an InkPad 4 (14.3 to 14.8 s after the reader was
// turned on in the two that tell it), with no other start of the program. A reader who had pressed
// Home in those seconds was returned to the book. Such a return is given back: the program asks
// for the home screen again and draws nothing.
// A tap on the same book on the home screen comes the same way, the event 95 and EVT_FOREGROUND
// with no start of the program (a tap on another book goes through the launcher and leaves the
// book in PB_OPEN_FILE). What tells the two apart in those logs: the first EVT_FSCHANGED of the
// run comes within 0.14 s of the return of the firmware (5 of 5); at a tap it is seconds old.
// The time between the event 95 and EVT_FOREGROUND does not: 0.1 to 0.2 ms in four returns of
// the firmware and 21 ms in the fifth, as at a tap; that fifth return was left as it was for it.
// The return is taken for the one of the firmware when the program was started with the reader,
// the reader was turned on less than PB_POWER_ON_RETURN_MS ago, the program had been off the
// screen for 0.3 s or more, the first EVT_FSCHANGED is not older than a second and no start has
// left a book for it; once in a run.
// Not on a reader with a colour screen (GoToBackground is not called there, see
// pbQuitViaBackground). When no EVT_BACKGROUND follows, the book is shown after all.
#define PB_POWER_ON_START_MS 10000
#define PB_POWER_ON_RETURN_MS 25000
#define PB_POWER_ON_FALLBACK_MS 1500
// moments of pbMonotonicMs(); 0: none yet
static long long pbFirstFsChangedMs = 0;   // the first EVT_FSCHANGED of the run
static long long pbLastEvent95Ms = 0;      // the last event 95
static long long pbBackgroundMs = 0;       // the program left the screen; 0 while it is on it
// the home screen was asked for again and EVT_BACKGROUND has not come yet
static bool pbPowerOnReturnGiven = false;

static void pbPowerOnReturnFallback()
{
    if (!pbPowerOnReturnGiven)
        return;
    pbPowerOnReturnGiven = false;
    CRLog::info("back on the screen: no EVT_BACKGROUND in %d ms after the home screen was asked for, the book is shown",
                PB_POWER_ON_FALLBACK_MS);
    SendEvent(main_handler, EVT_FOREGROUND, 0, 0);
}

static bool pbReturnOfPowerOn()
{
    static bool done = false;
    const long long now = pbMonotonicMs();
    const long long away = pbBackgroundMs != 0 ? now - pbBackgroundMs : -1;
    const long long gap = pbLastEvent95Ms != 0 ? now - pbLastEvent95Ms : -1;
    const long long fs = pbFirstFsChangedMs != 0 ? now - pbFirstFsChangedMs : -1;
    CRLog::info("back on the screen: the reader was turned on %.1f s ago, the program was started %.1f s after that, "
                "it was off the screen for %lld ms, the event 95 came %lld ms ago, the first event 73 %lld ms ago",
                now / 1000.0, pbStartAfterPowerOnMs / 1000.0, away, gap, fs);
    if (away >= 0 && now < 40000)
        pbTasksToLog("as the program comes back to the screen");
    if (done || pbStartAfterPowerOnMs > PB_POWER_ON_START_MS || now > PB_POWER_ON_RETURN_MS || away < 300)
        return false;
    // the return of the firmware has passed: a tap of the reader
    if (fs > 1000)
        return false;
    if (pbNetConnecting || exiting || pbQuitStage != 0 || access(PB_OPEN_FILE, F_OK) == 0 || !MultitaskingSupported()
        || pbColorScreenFound())
        return false;
    void (*goToBackground)() = NULL;
    void * lib = dlopen("libinkview.so", RTLD_LAZY);
    if (lib != NULL)
        *(void **)(&goToBackground) = dlsym(lib, "GoToBackground");
    if (goToBackground == NULL)
        return false;
    done = true;
    pbPowerOnReturnGiven = true;
    SetHardTimer("PowerOnReturn", pbPowerOnReturnFallback, PB_POWER_ON_FALLBACK_MS);
    CRLog::info("back on the screen: put back by the start of the reader after the Home key, "
                "the firmware is asked for the home screen again");
    goToBackground();
    return true;
}
#endif

int main_handler(int type, int par1, int par2)
{
    if (!pthread_equal(pthread_self(), pbMainThread)) {
        // seen on the reader of the owner: the event 94 (the panel of the firmware is about to
        // open) comes in a thread of the firmware; the program does nothing with it
        CRLog::info("event of the firmware %s (%d) came in another thread than that of the program: left out",
                    getEventName(type), type);
        return 0;
    }

    PbBusyGuard busyGuard(type != EVT_INIT);

    // The registers d8-d15 leave the event as they came. The calls of the firmware that show the
    // canvas have a watch of their own (CRPocketBookScreen::update); a change found here was made
    // by another call of the firmware within the event.
    PbVfpGuard eventGuard("a call that is not watched, in the event", type);
    // the program has closed its windows: a key let go or a touch has nothing to go to, only the end is waited for
    if (pbBookWindowGone && type != EVT_EXIT)
        return 0;
    if( isStandByMode ) switch (type) {

        // Events that restore the normal mode
        case EVT_PREVPAGE:
        case EVT_NEXTPAGE:
        case EVT_ORIENTATION:
        case EVT_POINTERUP:
        case EVT_KEYRELEASE:
            exitStandByMode();
            return 0;

        // Ignored events
        case EVT_KEYPRESS:
        case EVT_KEYREPEAT:
        case EVT_POINTERDOWN:
        case EVT_POINTERMOVE:
        case EVT_POINTERLONG:
        case EVT_SHOW:
#ifdef EVT_POINTERDRAG
        case EVT_POINTERDRAG:
#endif
            return 0;

        // Anything else goes normally
        default:
            break;
    }

#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
    if (type == EVT_MTSYNC)
        pbFingers = par2;
    else if (type == EVT_POINTERDOWN || type == EVT_POINTERUP)
        pbFingers = type == EVT_POINTERDOWN ? 1 : 0;
#endif
    if (pbLongTapInput(type, par1, par2) || pbStaleInput(type, par1))
        return 0;

    // The events of the firmware that are no tap and no key go to the log, with the number of
    // the process: the log shows when the program is shown, hidden and ended (see
    // pbTakeOpenRequest). The events of the keys and of the fingers are left out by their
    // numbers: keys 25..28 and 40..42, the pointer 29..31, 34, 35 and 44..46, the scroll 33,
    // several fingers 39 and 47..49, the quick navigation 51..53.
    if (!((type >= 25 && type <= 31) || (type >= 33 && type <= 35) || (type >= 39 && type <= 53)))
        CRLog::info("event of the firmware: %s (%d), values %d and %d; process %d", getEventName(type), type,
                    par1, par2, (int)getpid());
#ifdef POCKETBOOK_PRO
    if (type == 95)
        pbLastEvent95Ms = pbMonotonicMs();
    else if (type == EVT_FSCHANGED && pbFirstFsChangedMs == 0)
        pbFirstFsChangedMs = pbMonotonicMs();
    if (type == EVT_BACKGROUND) {
        pbLogStep("to the background");
        pbBackgroundMs = pbMonotonicMs();
        CRLog::info("the reader was turned on %lld s ago", pbBackgroundMs / 1000);
        if (pbPowerOnReturnGiven) {
            pbPowerOnReturnGiven = false;
            ClearTimer(pbPowerOnReturnFallback);
        }
    } else if (type == EVT_FOREGROUND) {
        pbLogStep("back on the screen");
        if (pbReturnOfPowerOn())
            return 0;
    }
#endif
    if (type == EVT_EXIT)
        pbLogStep("exit");

    // the next page is drawn ahead after a pause without input: a tap or a key press starts the
    // pause anew; nothing is drawn for a program that leaves the screen
    switch (type) {
    case EVT_POINTERDOWN:
    case EVT_POINTERUP:
    case EVT_POINTERMOVE:
    case EVT_POINTERLONG:
    case EVT_POINTERHOLD:
    case EVT_KEYPRESS:
    case EVT_KEYREPEAT:
    case EVT_KEYRELEASE:
        pbPagePrepareArm();
        pbCoverArm();
        pbClockArm(true);
        break;
    case EVT_HIDE:
    case EVT_EXIT:
#ifdef POCKETBOOK_PRO
    case EVT_BACKGROUND:
        if (type == EVT_BACKGROUND)
            pbBackgroundAt = pbPerfNow();
#endif
        pbPagePrepareCancel();
        pbClockCancel();
        // the transfer over Wi-Fi stops when the program leaves the screen, but not for the dialog
        // of the networks of the firmware, which the transfer itself may have asked for
        if (type != EVT_HIDE && !pbNetConnecting)
            PbWifiTransfer::instance().stopNow(type == EVT_EXIT ? "the program ends" : "the program left the screen");
#ifdef CR3_PAGEDOC
        // the book that is being made: nothing works behind the home screen
        if (type == EVT_EXIT)
            pbBookJobStop("the program ends");
        else if (type != EVT_HIDE && !pbNetConnecting)
            pbBookWaitLeft();
#endif
        break;
#ifdef POCKETBOOK_PRO
    case EVT_FOREGROUND:
        // a question of the firmware left without an answer when the program left the screen:
        // the screen is drawn anew now, and the window of the question would stay open, unseen
        pbQuestionClose("the program is back on the screen");
        // back after two seconds or more, or with a book another start has left for this copy:
        // to the book, not to a menu left open over it (not from the dialog of the networks of
        // the firmware, which a window of ours asked for and waits for: pbNetConnecting). The
        // windows are closed before the book left is opened (pbTakeOpenRequest, below): it was
        // opened under the menu, which was then shown over it.
        if (PbSingleCopy::closeMenusOnReturn(access(PB_OPEN_FILE, F_OK) == 0,
                                             pbBackgroundAt != 0 ? pbPerfNow() - pbBackgroundAt : -1, pbNetConnecting))
            pbMenusClosedOnReturn = pbCloseMenusOverBook() > 0;
        pbBackgroundAt = 0;
        pbBackgroundMs = 0;
        pbQuitForegrounded();
        pbClockArm(true);
        break;
#endif
    default:
        break;
    }

    // the layout follows the screen of the firmware and the G-sensor polling is alive: checked
    // at the events of the user and when CoolReader comes to the screen
    switch (type) {
    case EVT_SHOW:
    case EVT_POINTERDOWN:
    case EVT_POINTERUP:
    case EVT_KEYPRESS:
    case EVT_KEYRELEASE:
#ifdef POCKETBOOK_PRO
    case EVT_FOREGROUND:
    case EVT_ACTIVATE:
#endif
        if (CRPocketBookDocView::instance != NULL && CRPocketBookWindowManager::instance != NULL)
#ifdef POCKETBOOK_PRO
            CRPocketBookDocView::instance->onUserEvent(type == EVT_FOREGROUND || type == EVT_ACTIVATE);
#else
            CRPocketBookDocView::instance->onUserEvent(false);
#endif
        break;
    default:
        break;
    }

    bool process_events = false;
    int ret = 0;
    pbPerf.reset();
    long long perfStart = pbPerf.start;
    if (CRLog::LL_TRACE == CRLog::getLogLevel()) {
        CRLog::trace("main_handler(%s, %d, %d)", getEventName(type), par1, par2);
    }
    switch (type) {
    case EVT_SHOW:

        // What was posted before the program came to the screen is done before the first
        // picture: a PDF or a DjVu opened at the start posts the turn of the screen to the
        // orientation of its pages (PbPageWindow::followOrientation), and posted commands were
        // done only after an event of the user. A tester, with 270 degrees set for the pages: the
        // file came upright and turned at the first tap.
        CRPocketBookWindowManager::instance->processPostedEvents();
        pbScreenAnew();
        pbGlobals->BookReady();

        // CRLog::trace("COVER_OFF_SAVE");
        // CRLog::trace(USERLOGOPATH"/bookcover");
        if (need_save_cover) {
            need_save_cover = false;
            long long perfFirst = pbPerfNow();
            const char * perfSecondUpdate = "no";

            // Check if it's a fresh cr3 update
            if( access( PB_FRESH_UPDATE_MARKER, F_OK ) != -1 ) {
                Message(ICON_INFORMATION,  const_cast<char*>("CoolReader"),
                    (
                        lString8( _("Updated to v") ) +
                        lString8( CR_PB_VERSION ) +
                        lString8( " / " ) +
                        lString8( CR_PB_BUILD_DATE )
                    ).c_str(), 4000);
                iv_unlink(PB_FRESH_UPDATE_MARKER);
            }

            #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)

            // Else a full screen update, unless the page has just gone to the screen with one:
            // two in a row are two flashes of the screen for the same picture
            else if( strcmp(pbPerf.mode, "FullUpdate") != 0 ) {
                FullUpdate();
                perfSecondUpdate = "yes";
            }

            #endif
            long long perfUpdated = pbPerfNow();

            // The system theme an earlier version could put into the firmware is taken out
            #ifdef POCKETBOOK_PRO_FW5
            pbDropCustomSystemTheme();
            #endif
            long long perfTheme = pbPerfNow();

            // The cover for the power-off logo: not made here, see pbCoverMake()
            bool coverKept = pbCoverKeyStored() == pbCoverKey() && access( USERLOGOPATH"/bookcover", F_OK ) != -1;
            if( !coverKept ) {
                pbCoverPending = true;
                pbCoverArm();
            }

            // Load standby lock image
            LVImageSourceRef standByLockImageTmp = CRPocketBookWindowManager::instance->getSkin()->getImage(U"standby.png");
            if( !standByLockImageTmp.isNull() ) {
                standByLockImage = LVImageSourceRef_to_ibitmab(standByLockImageTmp);
            }
            long long perfLock = pbPerfNow();

            #ifdef POCKETBOOK_PRO
            // a failed update is reported, the automatic check for a newer version is planned
            PbOta::started();
            // one copy of the program: a later start gives its book to this copy
            pbInstancePublish();
            #endif
            if (pbPerfOn())
                CRLog::info("perf: first show: message and second full update (%s) %.1f ms, system theme %.1f, "
                            "power-off cover %s, standby lock image %.1f, update check planned %.1f",
                            perfSecondUpdate, PB_PERF_MS(perfUpdated - perfFirst), PB_PERF_MS(perfTheme - perfUpdated),
                            coverKept ? "kept: the same book" : "to be made after a pause without input",
                            PB_PERF_MS(perfLock - perfTheme), PB_PERF_MS(pbPerfNow() - perfLock));
        }
        restartStandByTimer();
        pbClockArm(true);
        break;
#ifdef POCKETBOOK_PRO
    case EVT_BACKGROUND:
        // after "Close book" nothing is waited for: the reader does not come back to this run
        SetWeakTimer("SaveStateTimer", SetSaveStateTimer, pbQuitStage == 1 ? 50 : 500);
        stopStandByTimer();
        // the position sync: the place sent while Wi-Fi is on, otherwise kept
        PbKosync::instance().bookClosing();
        // The frame of the program is cleared: it is what the firmware shows first when it brings
        // the program back, and with another book to open that was the page of the book before
        // (CRPocketBookScreen::blankFrame). Not for the dialog of the networks a window of the
        // program waits for: the program is back at once, with the same screen.
        if (!pbNetConnecting && CRPocketBookScreen::instance != NULL) {
            CRPocketBookScreen::instance->blankFrame(pbNightMode());
            CRLog::info("frame: cleared, the program has left the screen");
        }
        break;
    case EVT_FOREGROUND:
        // one copy of the program: a start of it may have left a book for this copy to open
        // (the screen is drawn with it then, and not once more for the menus closed)
        if (pbTakeOpenRequest() && pbMenusClosedOnReturn) {
            pbMenusClosedOnReturn = false;
            restartStandByTimer();
        }
#ifdef CR3_PAGEDOC
        // the same file again: its book is made from the beginning
        pbBookWaitBack();
#endif
        // the menus over the book were closed: the page goes to the canvas and to the screen
        if (pbMenusClosedOnReturn) {
            pbMenusClosedOnReturn = false;
            CRPocketBookWindowManager::instance->update(true);
            restartStandByTimer();
        }
        // the frame was cleared when the program left the screen and nothing has drawn it since
        // (the program is back with the book it had): the page again, whole
        if (CRPocketBookScreen::instance != NULL && CRPocketBookScreen::instance->frameBlank()) {
            const long long frameT = pbPerfNow();
            pbScreenAnew();
            CRLog::info("frame: drawn anew in %.0f ms, the program is back with the screen it had",
                        PB_PERF_MS(pbPerfNow() - frameT));
        }
        // the position sync: the places kept sent, the place asked for
        PbKosync::instance().foregrounded();
        // What was posted above is carried out now: the end of the program when nothing could be opened (pbWaitGoBack), the turn of the
        // screen between the pages of a file and a book. No other event comes after this one on a reader: left in the queue, it waited
        // for the first touch.
        process_events = true;
        break;
    case PB_EVT_NET_CONNECTED:
        // Wi-Fi turned on (firmware 6): the places kept sent, the place asked for
        PbKosync::instance().networkConnected();
        break;
#endif
    case EVT_EXIT:
        exiting = true;
        pbVfpReport();
#ifdef POCKETBOOK_PRO
        // one copy of the program: this one ends and takes no more books
        pbInstanceWithdraw();
        // (after "Close book" behind the home screen the list is in the log already: pbQuitEnd)
        if (pbQuitStage == 0)
            pbTasksToLog("as the program ends on the screen");
#endif
        stopStandByTimer();
#ifdef POCKETBOOK_PRO
        ClearTimer(SetSaveStateTimer);
        // the thread of the automatic position sync: a request on its way is waited for
        PbKosync::instance().shutdown();
        // and the one of the automatic update check: stopped
        PbOta::instance().shutdown();
#endif
        {
            long long perfExit = pbPerfNow();
            if (CRPocketBookWindowManager::instance->getWindowCount() != 0)
                CRPocketBookWindowManager::instance->closeAllWindows();
            // a book closed right after a change of the settings is laid out once more, with the sign:
            // the engine and its log are gone when this event ends
            pbBusyHide(false);
            // the last line of the log: the engine is shut down with its logger
            if (pbPerfOn())
                CRLog::info("perf: exit: windows closed, the book and its cache file released in %.1f ms",
                            PB_PERF_MS(pbPerfNow() - perfExit));
#ifdef POCKETBOOK_PRO
            // after "Close book" the marker may be that of another copy of the program
            if (pbQuitStage == 0)
#endif
            unlink( PB_RUN_MARKER );
#ifdef POCKETBOOK_PRO
            // the connection kept between the requests to a catalog
            web::cleanup();
            const long long waited = pbPerfNow();
            const bool ended = pbThreadsEnded(500);
            if (!ended || pbPerfNow() - waited > 20000)
                CRLog::info("exit: the library of the firmware was waited for %.0f ms%s", PB_PERF_MS(pbPerfNow() - waited),
                            ended ? "" : ", it has not answered");
#endif
        }
        ShutdownCREngine();
        break;
    case EVT_PREVPAGE:
        CRPocketBookWindowManager::instance->postCommand(DCMD_PAGEUP, 0);
        process_events = true;
        restartStandByTimer();
        break;
    case EVT_NEXTPAGE:
        CRPocketBookWindowManager::instance->postCommand(DCMD_PAGEDOWN, 0);
        process_events = true;
        restartStandByTimer();
        break;
    case EVT_ORIENTATION:
        if (CRPocketBookDocView::instance->onOrientationEvent(par1))
            CRPocketBookDocView::instance->onAutoRotation(par1);
        CRPocketBookDocView::instance->onCanvasChanged();
        restartStandByTimer();
        break;
    case EVT_KEYPRESS:
        if (par1 == PB_KEY(POWER)) {
            return 0;
        }
        if (CRPocketBookWindowManager::instance->hasKeyMapping(par1, KEY_FLAG_LONG_PRESS) < 0) {
            CRPocketBookWindowManager::instance->onKeyPressed(par1, 0);
            process_events = true;
            keyPressed = par1;
        } else
            keyPressed = -1;
        ret = 1;
        restartStandByTimer();
        break;
    case EVT_KEYREPEAT:
    case EVT_KEYRELEASE:
        if (par1 == PB_KEY(POWER)) {
            return 0;
        }
        if (keyPressed == par1) {
            keyPressed = -1;
            break;
        }
        if (type == EVT_KEYRELEASE) {
            if (par2 == 0)
                CRPocketBookWindowManager::instance->onKeyPressed(par1, 0);
            else
                CRPocketBookWindowManager::instance->postCommand(PB_CMD_REPEAT_FINISH, 0);
        } else if (type == EVT_KEYREPEAT) {
            int cmd = CRPocketBookWindowManager::instance->hasKeyMapping(par1, KEY_FLAG_LONG_PRESS);
            if (par2 == 1 || (par2 > 1 && commandCanRepeat(cmd)))
                CRPocketBookWindowManager::instance->onKeyPressed(par1, KEY_FLAG_LONG_PRESS);
        }
        process_events = true;
        keyPressed = -1;
        ret = 1;
        restartStandByTimer();
        break;
    case EVT_SNAPSHOT:
        CRPocketBookScreen::instance->MakeSnapShot();
        restartStandByTimer();
        break;
    case EVT_POINTERDOWN:
    case EVT_POINTERUP:
    // case EVT_POINTERMOVE:
#ifdef EVT_POINTERDRAG
    case EVT_POINTERDRAG:
#endif
    case EVT_POINTERLONG:
#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
    case EVT_MTSYNC:
#endif
        CRPocketBookWindowManager::instance->onTouch(par1, par2, getTouchEventType(type));
        process_events = true;
        restartStandByTimer();
        break;
    case EVT_INIT:
        SetPanelType(1);
        // Page counter / chapter text in the touch menu: larger on high-density screens.
        pbCrFontSize = round(PanelHeight() * (pbScaledSize(2) > 2 ? 0.42 : 0.32));
        pbCrFontAA = OpenFont(DEFAULTFONT, pbCrFontSize, 1);
        pbCrFont = OpenFont(DEFAULTFONT, pbCrFontSize, 0);
        SetPanelType(0);
        need_save_cover = true;
        picControlSize() = (int)(pbScreenDpi() * 2.0f / 25.4f + 0.5f);
        break;
    default:
        break;
    }
    if (process_events)
        CRPocketBookWindowManager::instance->processPostedEvents();
    if (pbPerf.updates > 0 && pbPerfOn())
        pbPerfLog(getEventName(type), perfStart);
    if (pbLayoutWaitEnded) {
        // The event that made the layout is done and the page is on its way to the screen:
        // what the firmware gives in the next half a second was made during the layout.
        pbLayoutWaitEnded = false;
        pbStaleInputUntil = pbPerfNow() + 500000;
    }
    return ret;
}

const char* TR(const char *label)
{
    const char* tr = GetLangText(const_cast<char*> (label));
    CRLog::trace("Translation for %s is %s", label, tr);
    return tr;
}

#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
void drawTemporaryZoom() {

    // Hide system panel
    hideSystemPanel(true);

    int zoom = min(max(main_win->getDocView()->getFontSize() + int((fingersDistance.current - fingersDistance.start)/40), 16), 150);

    FillArea(ScreenWidth()/2/2-1, 0, ScreenWidth()/2+2, 51, 0x00000000);
    FillArea(ScreenWidth()/2/2, 0, ScreenWidth()/2, 50, 0x00FFFFFF);

    SetFont(pbCrFont, 0x00000000);
    DrawString(ScreenWidth()/2-30, 10, UnicodeToUtf8(lString32::itoa(zoom)).c_str());
    PartialUpdateBW(ScreenWidth()/2/2-1, 0, ScreenWidth()/2+2, 51);

    // return;

    // std::clock_t now = std::clock();
    // if( 1000.0 * (now - last_drawTemporaryZoom) / CLOCKS_PER_SEC < 160 ) {
    //     return;
    // }
    // last_drawTemporaryZoom = now;

    // // Hide system panel
    // hideSystemPanel(true);

    // // Fingers dragged distance
    // float distance = fingersDistance.current - fingersDistance.start;
    // float absDistance = distance<0 ? 0-distance : distance;

    // // Pixels zoom
    // int zoomX, zoomY, zoomXoffset, zoomYoffset;
    // if( ScreenWidth() < ScreenHeight() ) {
    //     zoomY = absDistance;
    //     zoomX = int(ScreenWidth() * absDistance / ScreenHeight());
    // }
    // else {
    //     zoomY = int(ScreenHeight() * absDistance / ScreenWidth());
    //     zoomX = absDistance;
    // }
    // zoomXoffset = int(zoomX/2);
    // zoomYoffset = int(zoomY/2);

    // FillArea(0, 0, ScreenWidth()/2, ScreenHeight()/2, 0x00FFFFFF);

    // int y = 10;

    // DrawString(10, y, UnicodeToUtf8(U"finger1.start.x = " + lString32::itoa(int(finger1.start.x))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"finger1.start.y = " + lString32::itoa(int(finger1.start.y))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"finger2.start.x = " + lString32::itoa(int(finger2.start.x))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"finger2.start.y = " + lString32::itoa(int(finger2.start.y))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"finger1.current.x = " + lString32::itoa(int(finger1.current.x))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"finger1.current.y = " + lString32::itoa(int(finger1.current.y))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"finger2.current.x = " + lString32::itoa(int(finger2.current.x))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"finger2.current.y = " + lString32::itoa(int(finger2.current.y))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"distance = " + lString32::itoa(int(distance))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"absDistance = " + lString32::itoa(int(absDistance))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"zoomX = " + lString32::itoa(int(zoomX))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"zoomY = " + lString32::itoa(int(zoomY))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"zoomXoffset = " + lString32::itoa(int(zoomXoffset))).c_str()); y += 30;
    // DrawString(10, y, UnicodeToUtf8(U"zoomYoffset = " + lString32::itoa(int(zoomYoffset))).c_str()); y += 30;

    // // Update screen
    // PartialUpdateBW(0, 0, ScreenWidth(), ScreenHeight());

    // return;

    // // Clear screen
    // FillArea(0, 0, ScreenWidth(), ScreenHeight(), 0x00FFFFFF);

    // // Zoom in
    // if( distance > 0 ) {

    //     // Create stretched image
    //     ibitmap * stretchedImage = BitmapStretchCopy(
    //         // Source image
    //         screenshot,
    //         // Image part
    //         zoomXoffset, zoomYoffset, ScreenWidth()-zoomX, ScreenHeight()-zoomY,
    //         // Stretched size
    //         ScreenWidth(), ScreenHeight()
    //         );

    //     // Draw image
    //     DrawBitmap(0, 0, stretchedImage);

    //     // Free memory
    //     free(stretchedImage);
    // }

    // // Zoom out
    // else {

    //     // Create stretched image
    //     ibitmap * stretchedImage = BitmapStretchCopy(
    //         // Source image
    //         screenshot,
    //         // Image part
    //         0, 0, ScreenWidth(), ScreenHeight(),
    //         // Stretched size
    //         ScreenWidth()-zoomX, ScreenHeight()-zoomY
    //         );

    //     // Draw image
    //     DrawBitmap(zoomXoffset, zoomYoffset, stretchedImage);

    //     // Free memory
    //     free(stretchedImage);
    // }

    // // Update screen
    // PartialUpdateBW(0, 0, ScreenWidth(), ScreenHeight());
}
#endif

void exitApp() {
    exiting = false;
    if( CRPocketBookDocView::instance ) {
        CRPocketBookDocView::instance->closing();
    }
    else {
        free(standByImage);
        CloseFont(pbCrFontAA);
        CloseFont(pbCrFont);
        CloseApp();
    }
}

#ifdef POCKETBOOK_PRO_FW5

// The versions up to 0.0.8-opds had the setting "Custom system theme". Turned on, it copied
// LineCustom.pbt into the themes of the user (system/themes) and named it in the settings of the
// firmware (global.cfg, "theme") in place of "Line". The file is a whole theme of the firmware
// made in 2015 for PocketBook 626 (theme.device), the home screen laid out in points of a screen
// 758 wide. A reader with a current firmware was reported left with its top panel only, and a restart
// of the reader did not help: the name stays in global.cfg. The setting and the file are gone.
// Here a reader where the theme was turned on gets "Line" back, the only theme the setting was
// ever applied over, and the copies of the file are deleted, so that the firmware does not offer
// the theme either.
void pbDropCustomSystemTheme() {

    // the file of a package before 0.0.8.1-opds, left by an install over the old folder
    if( access( USERDATA"/share/cr3/systemtheme/LineCustom.pbt", F_OK ) != -1 )
        iv_unlink(USERDATA"/share/cr3/systemtheme/LineCustom.pbt");
    rmdir(USERDATA"/share/cr3/systemtheme");

    // the setting did nothing on a screen smaller than this
    if( max(ScreenWidth(), ScreenHeight()) < 1000 )
        return;

    if( access( USERTHEMESPATH"/LineCustom.pbt", F_OK ) != -1 )
        iv_unlink(USERTHEMESPATH"/LineCustom.pbt");

    iconfig *gcfg = OpenConfig(const_cast<char *>(GLOBALCONFIGFILE), NULL);
    if( strcmp(ReadString(gcfg, "theme", "Line"), "LineCustom") != 0 ) {
        CloseConfigNoSave(gcfg);
        return;
    }
    CRLog::info("The system theme LineCustom of an earlier version is replaced by Line");
    WriteString(gcfg, "theme", "Line");
    SaveConfig(gcfg);
    CloseConfig(gcfg);
    NotifyConfigChanged();

    Message(ICON_INFORMATION, const_cast<char*>("CR3"), _("Restored default system theme. CR3 will now restart."), 3000);

    // the program is started again by its launcher: it drew with the theme taken out
    FILE *marker = fopen(OTA_RESTART_MARK, "wb");
    if( marker != NULL ) {
        fwrite("x", 1, 1, marker);
        fclose(marker);
    }
    ShowPureHourglassForce();
    PartialUpdate(0, 0, ScreenWidth(), ScreenHeight());
    exitApp();
}

#endif

bool showPagesTilChapterEnd() {
    return CRPocketBookDocView::instance->getProps()->getBoolDef(PROP_SHOW_CHAPTER_PAGES_REMAIN, false);
}
bool showChapterMarks() {
    return CRPocketBookDocView::instance->getProps()->getBoolDef(PROP_STATUS_CHAPTER_MARKS, true);
}
bool fontAntiAliasingActivated() {
    return CRPocketBookDocView::instance->getProps()->getIntDef(PROP_FONT_ANTIALIASING, 2) != 0;
}

int pbScaledSize(int size) {
    int longSide = max(ScreenWidth(), ScreenHeight());
    return longSide >= 1400 ? size * 3 / 2 : size;
}

// The size of the font of the menus. Too small or too large, it would leave the reader without the menu to set it back in, so it
// is kept within what can be read and what fits, here and not only in the list of the settings: the file of the settings may
// come from another reader. In millimetres of the glass; the large end by the width of the screen too, it is the small
// screens that run out of room.
int pbMenuFontSize() { return s_menuFontSize; }

void pbMenuFontRange(CRGUIWindowManager * wm, int & least, int & usual, int & most)
{
    // (the usual size is the one of the skin: with nothing chosen the menus look as they always did)
    usual = wm->getSkin()->getMenuSkin(U"#settings")->getItemSkin()->getFontSize();
    const float mm = pbScreenDpi() / 25.4f;
    const bool big = pbScreenInches() >= 9;     // held farther from the eyes
    least = min(usual, (int)(mm * (big ? 2.6f : 2.3f) + 0.5f));
    // (by the window of the menus: on a large screen it does not take all of it)
    const lvRect window = wm->getPanelRect();
    most = max(usual, min((int)(mm * 5.5f), min(window.width(), window.height()) / 18));
}

void pbApplyMenuFont(CRGUIWindowManager * wm, CRPropRef props)
{
    if (wm == NULL || wm->getSkin().isNull() || props.isNull())
        return;
    int least = 0, usual = 0, most = 0;
    pbMenuFontRange(wm, least, usual, most);
    const int set = props->getIntDef(PROP_POCKETBOOK_MENU_FONT_SIZE, 0);
    s_menuFontSize = set <= 0 ? usual : min(max(set, least), most);
    const int style = props->getIntDef(PROP_POCKETBOOK_MENU_FONT_STYLE, 0) & 3;
    s_menuFontChosen = set > 0 || style != 0;
    s_menuFontFace = UnicodeToUtf8(wm->getSkin()->getMenuSkin(U"#settings")->getItemSkin()->getFontFace());
    s_menuFontStyle = style;
    // (none chosen: every menu keeps the size of its own in the skin, they are not all alike)
    crSetMenuFont(set <= 0 ? 0 : s_menuFontSize, (style & 1) != 0, (style & 2) != 0);
}

bool isTouchFw5Skin() {
    return
        pbSkinFileName == lString32("pb626fw5.cr3skin") ||
        pbSkinFileName == lString32("pb631fw5.cr3skin") ||
        pbSkinFileName == lString32("pb740fw5.cr3skin") ||
        pbSkinFileName == lString32("pb700fw5.cr3skin") ||
        pbSkinFileName == lString32("pbXfw5.cr3skin") ||
        pbSkinFileName == lString32("pb617fw5.cr3skin") ||
        pbSkinFileName == lString32("pb618fw5.cr3skin");
}

#ifdef POCKETBOOK_PRO
// The home screen reads the last opened books from the library of the firmware when it comes to the
// screen, and the page of the book left is written after that. When it is written, the home screen
// gets the event it gets at the end of a scan of the library (EVT_SCANSTOPPED): it asks the library
// again, and draws itself anew only when the books have changed (read in bookshelf.app of 6.11).
#define PB_HOME_REFRESH_MS 300
#define PB_HOME_REFRESH_TRIES 10
static int pbHomeRefreshTries = 0;

static void pbRefreshHome()
{
    // back on the screen meanwhile: told the next time
    if (!pbHomeStale || pbBackgroundMs == 0 || !MultitaskingSupported())
        return;
    if (pbLibraryBusy() && ++pbHomeRefreshTries < PB_HOME_REFRESH_TRIES) {
        SetHardTimer("RefreshHome", pbRefreshHome, PB_HOME_REFRESH_MS);
        return;
    }
    pbHomeStale = false;
    const std::vector<PbTaskRow> rows = pbTaskRows(false, GetCurrentTask());
    for (size_t i = 0; i < rows.size(); i++) {
        if (rows[i].app.find("bookshelf.app") == std::string::npos)
            continue;
        const int rc = SendEventTo(rows[i].task, EVT_SCANSTOPPED, 0, 0);
        CRLog::info("home screen: told to read its books anew (task %d, SendEventTo = %d)", rows[i].task, rc);
        return;
    }
    CRLog::info("home screen: not told of the change in the library, no task bookshelf.app");
}

static void pbRefreshHomeLater()
{
    if (!pbHomeStale)
        return;
    pbHomeRefreshTries = 0;
    SetHardTimer("RefreshHome", pbRefreshHome, PB_HOME_REFRESH_MS);
}
#endif

static void pbTellBookOpened()
{
    if (pbNothingOpen || pbGlobals == NULL || main_win == NULL || pbGlobals->getFileName().empty())
        return;
    pbAddLastOpen(pbGlobals->getFileName());
    pbGlobals->forgetToldPage();
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        pbGlobals->saveState(PbPageWindow::instance->page(), PbPageWindow::instance->pageCount());
    else
#endif
        pbGlobals->saveState(main_win->getDocView()->getCurPage(), main_win->getDocView()->getPageCount());
}

// A book chosen in the file manager (pb_filemgr.h): the page of the book read is kept and told to
// the firmware, the book is opened as one given by another start (the PDF and DjVu files in the
// picture mode too), or the one that was open stays.
bool pbOpenBookOfManager(const lString32 & path)
{
    CRPocketBookWindowManager * wm = CRPocketBookWindowManager::instance;
    if (wm == NULL || main_win == NULL || pbGlobals == NULL)
        return false;
    if (path == pbGlobals->getFileName()) {
        wm->update(true);
        pbTellBookOpened();
        return true;
    }
#ifdef CR3_PAGEDOC
    if (PbPageWindow::instance != NULL)
        pbGlobals->saveState(PbPageWindow::instance->page(), PbPageWindow::instance->pageCount());
    else
#endif
        pbGlobals->saveState(main_win->getDocView()->getCurPage(), main_win->getDocView()->getPageCount());
    const long long t = pbPerfNow();
    const char * why = "";
    const bool opened = pbOpenHandedBook(path, why);
    wm->update(true);
    if (opened)
        pbTellBookOpened();
    // after the screen is drawn: a message shown before it was drawn over at once (the owner saw
    // nothing when a book downloaded from FTP did not open)
    if (!opened)
        pbMessageLater(ICON_WARNING, "CoolReader", "@Cant_open_file", 3000);
    CRLog::info("file manager: the book is %s in %.0f ms%s%s", opened ? "opened" : "NOT opened",
                PB_PERF_MS(pbPerfNow() - t), opened ? "" : ": ", opened ? "" : why);
    return opened;
}

// the book the program has open, for the file manager
lString32 pbCurrentBookFile()
{
    return pbGlobals != NULL ? pbGlobals->getFileName() : lString32();
}

void pbOpenDownloadedBook(const lString32 & path) {
    if (CRPocketBookDocView::instance)
        CRPocketBookDocView::instance->openDownloadedBook(path);
}

#ifdef POCKETBOOK_PRO
bool canUseNewTouchToc() {
    return
        QueryTouchpanel() != 0 &&
        max(ScreenWidth(), ScreenHeight()) > 800 &&
        isTouchFw5Skin();
}
#endif

#if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
void getInkviewFeatures() {
    void *handle;

    if ((handle = dlopen("libinkview.so", RTLD_LAZY))) {

        // Get pointers
        *(void **) (&inkview_GetTouchInfo) = dlsym(handle, "GetTouchInfo");
        *(void **) (&inkview_GetTouchInfoI) = dlsym(handle, "GetTouchInfoI");
        if (inkview_GetTouchInfo == NULL && inkview_GetTouchInfoI != NULL)
            inkview_GetTouchInfo = pbTouchInfoByOne;

        #ifdef POCKETBOOK_PRO_FW5
        *(void **) (&inkview_GetFrontlightColor) = dlsym(handle, "GetFrontlightColor");
        *(void **) (&inkview_SetFrontlightColor) = dlsym(handle, "SetFrontlightColor");
        gotFrontLightColor = inkview_GetFrontlightColor && inkview_SetFrontlightColor;
        #endif

        // Close lib
        dlclose(handle);
    } else {
        inkview_GetTouchInfo       = NULL;

        #ifdef POCKETBOOK_PRO_FW5
        inkview_GetFrontlightColor = NULL;
        inkview_SetFrontlightColor = NULL;
        #endif
    }
}

#endif

int main(int argc, char **argv)
{
#ifdef CR3_PAGEDOC
    // started by this program to make a book of a PDF or a DjVu: nothing of the firmware is touched
    if (argc > 1 && strcmp(argv[1], PB_MAKE_BOOK_ARG) == 0)
        return pbMakeBookMain(argc, argv);
#endif
    pbMainThread = pthread_self();
    pbPerfProcessStart = pbPerfNow();
    pbStartAfterPowerOnMs = pbMonotonicMs();
    pbCpuStartMhz = pbCpuMhz();
    forcePartialBwUpdates = false;
    forcePartialUpdates = false;
    forceFullUpdates = false;
    useDeveloperFeatures = access( PB_DEV_MARKER, F_OK ) != -1;
    last_drawTemporaryZoom = std::clock();
    int foo;
    sscanf(GetSoftwareVersion(), "%*[^0-9]%u.%u.%u.%*u", &foo, &fw_major, &fw_minor);

    #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
    getInkviewFeatures();
    #endif

    OpenScreen();
    // A start without a book: the item "CoolReader" of the Applications screen. The program
    // opens the book that was open last; on a reader that has read nothing with it, its manual.
    const bool noBook = argc < 2 || strlen(argv[1]) == 0;
#ifdef POCKETBOOK_PRO
    // one copy of the program: a copy that runs gets the book and the screen, this start ends
    if (pbHandBookToRunningCopy(noBook ? "" : argv[1]))
        return 0;
#endif
    std::string startBook;
    bool startManual = false;
    if (noBook)
        startBook = pbBookForStart(startManual);
    else
        startBook = argv[1];
    std::vector<char> bookName(startBook.begin(), startBook.end());
    bookName.push_back(0);
    if (!InitDoc(argv[0], &bookName[0])) {
        // the book named for a start without a book does not open: the next such start opens the manual
        if (noBook && !startManual)
            unlink(PB_LAST_BOOK_FILE);
        Message(ICON_WARNING,  const_cast<char*>("CoolReader"), const_cast<char*>("@Cant_open_file"), 2000);
        return 2;
    }
    if (noBook) {
        CRLog::info("start without a book: %s is opened: %s", startManual ? "the manual" : "the book read last",
                    startBook.c_str());
        // the file manager, when the program was left in it (or the setting asks for it): done
        // before the first picture (EVT_SHOW handles what was posted)
        CRPocketBookWindowManager::instance->postCommand(PB_CMD_FILE_MANAGER, 1);
    } else {
        // a book from the library: the next start from the item of the Applications screen opens it
        if (!pbNothingOpen)
            PbFileManager::instance().bookShown();
    }
    header_font->color = WHITE;
    InkViewMain(main_handler);
#ifdef POCKETBOOK_PRO
    // (all is saved and closed: with a thread still inside the library of the firmware the program ends at once, its
    // objects are not taken apart)
    if (!pbThreadsEnded(0)) {
        fflush(NULL);
        _exit(0);
    }
#endif
    return 0;
}
