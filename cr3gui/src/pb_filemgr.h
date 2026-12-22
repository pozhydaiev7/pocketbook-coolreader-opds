/*
 * The file manager of CoolReader on PocketBook: the folders of the reader and the books in them,
 * as in CoolReader for Android (its FileBrowser), so that the program is not left to the library
 * of the firmware to find a book.
 *
 * It opens from the icon of the folder in the top row of the touch menu (right of "Home"), and at
 * a start from the item "CoolReader" of the Applications screen when the program was left in it.
 * Its screens are the full-screen touch lists of the program (opds/opdsmenu.h) with rows of their
 * own: the cover of a book (or a plate with its kind), its title, authors and series and what has
 * been read of it; a folder with the count of its books and folders.
 *
 * The first screen: the books read last, the internal storage, the SD card when there is one,
 * the favourite folders and the network folders (FTP, WebDAV, SMB: pb_netsrc.h), with
 * the row that adds one. Every other screen begins with the row "First screen", from any depth
 * (the owner). A tap opens a folder or a book; a long tap gives the menu of the row (open,
 * information, delete, a folder to the favourites or out of them, a book sent to a network folder;
 * a file of a server downloaded or deleted, a folder made there). A tap on a file of a server
 * downloads it to the folder of the downloads. The titles and the covers are read from the files
 * after the screen is shown (pb_filemeta.h): the names of the files come first, the rest replaces
 * them screen by screen.
 */
#ifndef PB_FILEMGR_H_INCLUDED
#define PB_FILEMGR_H_INCLUDED

#include <crgui.h>
#include <string>
#include <vector>

// The settings of the manager (the folder "File manager settings" of the settings). The names of
// CoolReader for Android are in brackets.
/// 0: the rows with the cover and three lines; 1: one line a row (app.browser.simple.mode)
#define PROP_FM_SIMPLE      "cr3.pocketbook.files.simple"
/// the covers of the books in the rows (app.browser.coverpages)
#define PROP_FM_COVERS      "cr3.pocketbook.files.covers"
/// 0 small, 1 medium, 2 large (app.browser.coverpage.size)
#define PROP_FM_COVER_SIZE  "cr3.pocketbook.files.cover.size"
/// the titles, authors and series read from the books, not the names of the files
/// (app.browser.fileprops.scan.enabled)
#define PROP_FM_SCAN        "cr3.pocketbook.files.scan"
/// PbFmSort (app.browser.sort.order)
#define PROP_FM_SORT        "cr3.pocketbook.files.sort"
/// 1: from the end
#define PROP_FM_SORT_DESC   "cr3.pocketbook.files.sort.desc"
/// the folders without a book in them (at any depth) are not shown (app.browser.hide.empty.folders)
#define PROP_FM_HIDE_EMPTY  "cr3.pocketbook.files.hide.empty"
/// the folders and files whose names begin with a dot are shown
#define PROP_FM_HIDDEN      "cr3.pocketbook.files.hidden"
/// PbFmStart: what a start from the item of the Applications screen shows (app.startup.action)
#define PROP_FM_START       "cr3.pocketbook.files.start"
/// the favourite folders: .0, .1, ... ; an empty one ends the list
#define PROP_FM_FAVORITE    "cr3.pocketbook.files.favorite."
/// the folder the books of the network servers are downloaded to
#define PROP_FM_DOWNLOAD_DIR "cr3.pocketbook.files.download.dir"
#define PB_FM_DEFAULT_DOWNLOAD_DIR "/mnt/ext1/Books"

enum PbFmSort {
    PB_FM_SORT_NAME = 0,
    PB_FM_SORT_AUTHOR,  // author, then title
    PB_FM_SORT_TITLE,   // title, then author
    PB_FM_SORT_DATE,
    PB_FM_SORT_SIZE
};

enum PbFmStart {
    PB_FM_START_LEFT = 0,   // the book, or the manager when the program was left in it
    PB_FM_START_BOOK,       // the book read last
    PB_FM_START_ROOT,       // the first screen of the manager
    PB_FM_START_RECENT,     // the books read last
    PB_FM_START_BOOK_FOLDER // the folder of the book read last
};

// Command ids posted by the screens of the manager. Below the commands of the contents (65000),
// before them nothing uses 60000..64999.
enum PbFmCommands {
    PB_FM_CMD_FIRST = 60000,
    PB_FM_CMD_CLOSE = PB_FM_CMD_FIRST, // back to the book
    PB_FM_CMD_UP,           // one level up; from the first screen back to the book
    PB_FM_CMD_PREV,         // the previous screen of the list
    PB_FM_CMD_NEXT,
    PB_FM_CMD_SHOW,         // the place shown again
    PB_FM_CMD_ROOT,         // the first screen
    PB_FM_CMD_OPEN,         // + param: index; from the menu of a long tap
    PB_FM_CMD_INFO,         // + param: index
    PB_FM_CMD_DELETE,       // + param: index; asks first
    PB_FM_CMD_DELETE_APPLY,
    PB_FM_CMD_FAVORITE_ADD,     // + param: index of a folder
    PB_FM_CMD_FAVORITE_REMOVE,  // + param: index of a folder
    PB_FM_CMD_FAVORITES_EDIT,   // the favourite folders from the settings: a tap takes one out
    PB_FM_CMD_HOME,             // the first screen (from the first screen: back to the book)
    PB_FM_CMD_DOWNLOAD,         // + param: index of a file of a server
    PB_FM_CMD_UPLOAD_TO,        // + param: the server; the book of the menu of the long tap
    PB_FM_CMD_NEW_FOLDER,       // a folder made in the folder of the server shown
    PB_FM_CMD_SERVER_ADD,       // + param: the kind (pb_netsrc.h)
    PB_FM_CMD_SERVER_EDIT,      // + param: the server; its card
    PB_FM_CMD_SERVER_DELETE,    // + param: the server; asks first
    PB_FM_CMD_CARD,             // the card shown again
    PB_FM_CMD_CARD_ACTIVE,      // FTP: the active mode switched
    PB_FM_CMD_CARD_CHECK,       // the connection to the server tried
    PB_FM_CMD_CARD_OPEN,        // the server of the card opened
    PB_FM_CMD_DOWNLOAD_DIR,     // the folder of the downloads typed (from the settings)
    PB_FM_CMD_REMOTE_DELETE,    // + param: index of a file or a folder of a server; asks first
    PB_FM_CMD_TYPED,            // the keyboard gave its text (param 1) or was left (0)
    PB_FM_CMD_CARD_FIELD_FIRST = 60100, // + the field of the card to type
    PB_FM_CMD_CARD_FIELD_LAST = 60199,
    PB_FM_CMD_ENTRY = 61000,    // + index of the row in the place
    PB_FM_CMD_LAST = 64999
};

class PbFileManager
{
public:
    static PbFileManager & instance();
    static bool isCommand(int command) { return command >= PB_FM_CMD_FIRST && command <= PB_FM_CMD_LAST; }
    /// the settings the manager reads, with their values for a reader that has none
    static void setDefaults(CRPropRef props);

    /// The icon of the touch menu: the place the manager was left at; the first time the folder
    /// of the book that is open.
    void open(CRGUIWindowManager * wm);
    /// A start from the item of the Applications screen: true when the manager is shown at once
    /// (PROP_FM_START, and the manager was on the screen when the program was left).
    bool openAtStart(CRGUIWindowManager * wm);
    /// handles PB_FM_CMD_FIRST..PB_FM_CMD_LAST; true when consumed
    bool onCommand(CRGUIWindowManager * wm, int command, int params);
    /// a screen of the manager is the top window
    bool isShown(CRGUIWindowManager * wm);
    /// Another start of the program gave this copy a book: the screens of the manager go, the
    /// book is shown (the next start from the item of the Applications screen opens the book).
    void closeForBook(CRGUIWindowManager * wm);

    /// the menu of a long tap on a row was answered (the menu of the firmware)
    void contextChosen(int index);
    /// the menu of the kinds of a new server was answered
    void kindChosen(int index);
    /// the question of the deletion was answered
    void deleteAnswered(int button);
    /// the question of the deletion, asked by its timer after the list is on the screen (a question
    /// of the firmware is closed when the screen is drawn over it)
    void askDeleteNow();
    /// The program shows a book it was started with: the next start from the item of the
    /// Applications screen opens the book, not the manager it was left in before.
    void bookShown();
    /// a question of the network servers, asked by its timer after the list is on the screen
    void askNow();
    /// that question was answered
    void answered(int button);
    /// the menu of the kinds of a new server, opened by its timer after the list is on the screen
    void showKindMenu();

private:
    PbFileManager();
    // the list and its rows (pb_filemgr.cpp) read the rows of the place
    friend class FmMenu;
    friend class FmItem;

    // the numbers are kept in the state file: new places go at the end
    enum Place { PLACE_ROOT, PLACE_FOLDER, PLACE_RECENT, PLACE_FAVORITES, PLACE_REMOTE };
    enum EntryType {
        E_FOLDER, E_BOOK, E_RECENT, E_STORAGE, E_FAVORITE,
        E_HOME,         // "First screen", the first row of every other place
        E_SERVER,       // a network server on the first screen
        E_ADD_SERVER,   // "Add a server"
        E_RFOLDER,      // a folder of a server
        E_RFILE         // a file of a server
    };
    // a question of the firmware asked after the list is on the screen
    enum Ask { ASK_NONE, ASK_DELETE, ASK_REMOTE_DELETE, ASK_REPLACE, ASK_OPEN, ASK_SERVER_DELETE };
    // what the keyboard of the firmware was opened for
    enum Typing { TYPE_NONE, TYPE_FIELD, TYPE_NEW_FOLDER, TYPE_DOWNLOAD_DIR };
    struct Entry {
        EntryType type;
        std::string path;   // a book in an archive of the history: "archive.zip@/book.fb2"
        std::string name;   // the name of the file or of the folder, or the label of the row
        long long size;
        long long mtime;
        int percent;        // what was read of the book, 0..10000; -1: never opened
        bool metaRead;      // the title and the authors are known (or the file names none)
        lString32 title, authors, series;
        int seriesNumber;
        std::string kind;
        bool cover;
        int books, folders; // a folder: what is in it; -1: not counted yet
        int server;         // E_SERVER: its number in the list of the servers
        Entry() : type(E_BOOK), size(0), mtime(0), percent(-1), metaRead(false), seriesNumber(0), cover(false),
                  books(-1), folders(-1), server(-1) {}
    };

    Place _place;
    std::string _folder;            // the folder of PLACE_FOLDER
    std::vector<Entry> _entries;
    int _screen;                    // the screen of the list shown, from 0
    int _rows;                      // rows of a screen
    int _menuIndex;                 // the row of the menu of a long tap
    int _deleteIndex;               // the book asked about
    bool _shown;                    // a screen of the manager is on the screen
    bool _fromSettings;             // the favourites were opened from the settings
    // A menu, a question or a message of the firmware is over the list: the rows are not read and
    // not drawn again until it is gone (a list drawn over a window of the firmware leaves that
    // window open and unseen; a question is closed by the program when it is drawn over).
    bool _hold;
    std::string _focus;             // the row whose screen the next list shows (the folder come from)
    std::string _stateWritten;      // the state as it is in its file
    CRGUIWindowManager * _wm;
    // the network servers (pb_netsrc.h)
    int _server;                    // the server of PLACE_REMOTE
    std::string _remotePath;        // its folder shown
    class PbNetSource * _source;    // the connection to _server; NULL: none yet
    int _sourceServer;
    std::vector<std::string> _serverFolders; // the folder last shown of every server: books are sent there
    std::string _emptyText;         // the text of a list without rows (the error of a server)
    int _cardServer;                // the server of the card
    int _cardField;                 // the field typed
    Typing _typing;
    Ask _ask;
    int _askIndex;                  // the row the question is about
    std::string _askName;           // what the question names
    std::string _askPath;           // the path on the server the question is about
    bool _askDir;
    int _uploadIndex;               // the book of the menu of a long tap sent to a server
    std::string _downloaded;        // the book just downloaded

    void showList(CRGUIWindowManager * wm);
    void goPlace(CRGUIWindowManager * wm, Place place, const std::string & folder, int screen = 0);
    void readRoot();
    void readRemote();
    void insertHome();
    bool ensureSource(int server);
    void dropSource();
    void downloadEntry(int index, bool replace);
    void uploadBook(int index, int server);
    void showCard(CRGUIWindowManager * wm);
    void cardField(int field);
    void keyboardDone(bool typed);
    std::string downloadDir();
    void askLater(Ask ask, int index);
    void notify(int icon, const lString32 & text, int ms);
    void typeText(Typing typing, const char * title, const std::string & value);
    void readFolder();
    void readRecent();
    void readFavorites();
    void sortEntries();
    /// the rows put in this order (indexes of the rows as they are)
    void takeOrder(const std::vector<int> & order);
    void openEntry(CRGUIWindowManager * wm, int index);
    void openBook(CRGUIWindowManager * wm, const std::string & path);
    void showContextMenu(int index);
    void showInfo(int index);
    std::vector<std::string> favorites();
    void setFavorites(const std::vector<std::string> & list);
    void writeState();
    std::string rootOf(const std::string & folder);
    lString32 caption();
    bool hiddenShown();

public:
    /// the timer of the reading of the titles: the rows of the screen shown are read, a few
    /// hundred milliseconds at a time, and drawn again
    void scanStep();
    /// the reading goes on after a message of the firmware over the list (its timer)
    void resumeScan();
};

#endif
