/*
 * Screen "Debugging" of CoolReader on PocketBook: turns the log of the program on and off from
 * the settings menu, so that a user does not have to make crlog.ini on a computer.
 *
 * The log is on while system/share/cr3/crlog.ini exists with a level other than OFF
 * (InitCREngineLog, cr3main.cpp). Turning the debugging on writes that file and starts the log
 * at once; turning it off stops the log and deletes crlog.ini and the log file.
 */
#ifndef PB_DEBUG_H_INCLUDED
#define PB_DEBUG_H_INCLUDED

#include <crgui.h>

/// settings of the log, read at the start of the program
#define PB_LOG_CONFIG_FILE "/mnt/ext1/system/share/cr3/crlog.ini"
/// the log file the screen turns on: the root of the device memory, seen from a computer
#define PB_LOG_FILE "/mnt/ext1/cr3log.log"
/// the older half of the log: what it was when it had grown to 2 MB (InitCREngineLog)
#define PB_LOG_FILE_PREV "/mnt/ext1/cr3log.prev.log"
/// level of the log the screen turns on: INFO (the work of the program and errors) or ERROR
#define PROP_POCKETBOOK_LOG_LEVEL "cr3.pocketbook.log.level"

// Command ids posted by the screen: after the contents list (65000..65009).
enum PbDebugCommands {
    PB_DEBUG_CMD_FIRST = 65100,
    PB_DEBUG_CMD_MENU = PB_DEBUG_CMD_FIRST, // the screen again
    PB_DEBUG_CMD_CLOSE,
    PB_DEBUG_CMD_TOGGLE, // turns the log on, or off with the log file deleted
    PB_DEBUG_CMD_LEVEL,  // INFO <-> ERROR
    PB_DEBUG_CMD_LAST = 65109
};

/// Called before the log is started. In a package for a tester (PB_LOG_DEFAULT_ON) it writes
/// crlog.ini when there is none, so the log is on from the first start. A crlog.ini that is there
/// is left as it is; "Debugging" turned off leaves one with the level OFF in such a package.
void pbLogByDefault();

/// A step of the work of the program in the log (INFO), with what it holds at that moment: the
/// memory in use and the most it has used (VmRSS, VmHWM), its threads, its open files, its process
/// and the seconds since it started. The same steps repeated show what grows: a leak of memory, of
/// files or of threads, a copy of the program too many (dev/tools/analyze_cr3log.py reads them).
/// Nothing is read when the log is off.
void pbLogStep(const char * what);

class PbDebug
{
public:
    static PbDebug & instance();
    static bool isDebugCommand(int command) { return command >= PB_DEBUG_CMD_FIRST && command <= PB_DEBUG_CMD_LAST; }

    /// opens the screen; fromSettings: "Back" opens the settings menu again
    void open(CRGUIWindowManager * wm, bool fromSettings);
    /// handles PB_DEBUG_CMD_FIRST..PB_DEBUG_CMD_LAST; true when consumed
    bool onCommand(CRGUIWindowManager * wm, int command, int params);

private:
    PbDebug() : _fromSettings(false) {}

    bool _fromSettings; // opened from the settings menu

    void showMenu(CRGUIWindowManager * wm);
};

#endif
