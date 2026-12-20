/*
 * Books sent to the reader over Wi-Fi: the reader is a small web server (CivetWeb), a phone or a
 * computer in the same network opens its address in a browser and sends files to a folder of the
 * reader. As the transfer of KOReader and of the Android CoolReader forks, written anew.
 *
 * The owner: it works without setting up (the folder Books, the port 8080, a stop after 10
 * minutes without files); no password and no list of kinds (any file is taken; the network is the
 * home one); no limit on the size of a book, only the room of the reader: 200 MB are always left
 * free for the databases of the firmware, a file over 4 GB is refused on FAT32, the size is checked
 * before a file is taken and while it is written. A file is written as "name.part" and renamed
 * when it is whole.
 *
 * The screen of the transfer shows the address (and its QR code), the folder, the files taken, a
 * word about the battery and a big Stop button. While it is on, the reader is kept from sleeping
 * and the Wi-Fi from turning off; the transfer stops with the button, with the arrow of the screen,
 * when the program leaves the screen, and after the minutes of the settings without files; the
 * library of the firmware is then scanned for the books taken.
 *
 * The settings: the folder "Wi-Fi transfer settings" of the settings.
 */
#ifndef PB_WIFITRANSFER_H_INCLUDED
#define PB_WIFITRANSFER_H_INCLUDED

#include <crgui.h>
#include <string>

/// the folder the files go to
#define PROP_WT_FOLDER  "cr3.pocketbook.transfer.folder"
/// the port of the server; the next ones are tried when it is taken
#define PROP_WT_PORT    "cr3.pocketbook.transfer.port"
/// the minutes without files after which the transfer stops; 0: it does not
#define PROP_WT_IDLE    "cr3.pocketbook.transfer.idle"
#define PB_WT_DEFAULT_FOLDER "/mnt/ext1/Books"

// Command ids of the transfer. Nothing else uses 59000..59099.
enum PbWtCommands {
    PB_WT_CMD_FIRST = 59000,
    PB_WT_CMD_START = PB_WT_CMD_FIRST, // the transfer started and its screen shown
    PB_WT_CMD_STOP,         // stopped, its screen closed
    PB_WT_CMD_RECONNECT,    // Wi-Fi connected again
    PB_WT_CMD_FOLDER,       // the folder typed (from the settings)
    PB_WT_CMD_TYPED,        // the keyboard gave its text (param 1) or was left (0)
    PB_WT_CMD_LAST = PB_WT_CMD_FIRST + 99
};

class PbWifiTransfer
{
public:
    static PbWifiTransfer & instance();
    static bool isCommand(int command) { return command >= PB_WT_CMD_FIRST && command <= PB_WT_CMD_LAST; }
    /// the settings of the transfer, with their values for a reader that has none
    static void setDefaults(CRPropRef props);
    /// handles PB_WT_CMD_FIRST..PB_WT_CMD_LAST; true when consumed
    bool onCommand(CRGUIWindowManager * wm, int command, int params);
    /// the server is on
    bool running();
    /// the server stopped at once (the program leaves the screen or ends); why goes to the log
    void stopNow(const char * why);
    /// the timer of the screen: what came is shown, the reader is kept awake, the idle stop
    void tick();
};

#endif
