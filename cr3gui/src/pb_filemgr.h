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
 * downloads it to the folder of the downloads.
 *
 * A search finds the books by the words of their titles, authors, series and file names, in a folder with all
 * below it or in the whole storage (readSearch, pb_fmsearch.h; asked for in issue 2 of the repository).
 *
 * There are two panels, one of them on the screen, as in the file managers of phones (Total
 * Commander for Android; asked for by a tester): the strip at the right edge shows the other one, the
 * plus in it makes a folder. A tap on the cover or on the picture of a row marks it; while something
 * is marked, the buttons at the bottom copy or move it to the folder of the other panel, or delete
 * it. Either panel may be a folder of the reader or of a server (pb_fileops.h does the work, whole
 * folders with everything in them). A book moved or copied inside the reader keeps its place, its
 * bookmarks and the state of a PDF (the owner: not on a server).
 *
 * The titles and the covers are read from the files
 * after the screen is shown (pb_filemeta.h): the names of the files come first, the rest replaces
 * them screen by screen.
 */
#ifndef PB_FILEMGR_H_INCLUDED
#define PB_FILEMGR_H_INCLUDED

#include <crgui.h>
#include <set>
#include <string>
#include <utility>
#include <vector>

// The settings of the manager (the folder "File manager settings" of the settings). The names of
// CoolReader for Android are in brackets.
/// 0: the rows with the cover and three lines; 1: one line a row (app.browser.simple.mode); 2: one
/// line in a smaller font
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
/// the files that are no books are shown too
#define PROP_FM_ALL_FILES   "cr3.pocketbook.files.all"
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
    PB_FM_CMD_DELETE,       // + param: index, or -1: the marked rows; asks first
    PB_FM_CMD_COPY,         // the same, to the folder of the other panel
    PB_FM_CMD_MOVE,
    PB_FM_CMD_RENAME,       // + param: index
    PB_FM_CMD_PANEL,        // the other panel
    PB_FM_CMD_MARK,         // + param: index; the mark set or taken off
    PB_FM_CMD_MARK_ALL,
    PB_FM_CMD_MARK_NONE,
    PB_FM_CMD_FAVORITE_ADD,     // + param: index of a folder
    PB_FM_CMD_FAVORITE_REMOVE,  // + param: index of a folder
    PB_FM_CMD_FAVORITES_EDIT,   // the favourite folders from the settings: a tap takes one out
    PB_FM_CMD_HOME,             // the first screen (from the first screen: back to the book)
    PB_FM_CMD_DOWNLOAD,         // + param: index of a file of a server
    PB_FM_CMD_UPLOAD_TO,        // + param: the server; the book of the menu of the long tap
    PB_FM_CMD_NEW_FOLDER,       // a folder made in the folder shown
    PB_FM_CMD_SERVER_ADD,       // + param: the kind (pb_netsrc.h)
    PB_FM_CMD_SERVER_EDIT,      // + param: the server; its card
    PB_FM_CMD_SERVER_DELETE,    // + param: the server; asks first
    PB_FM_CMD_CARD,             // the card shown again
    PB_FM_CMD_CARD_ACTIVE,      // FTP: the active mode switched
    PB_FM_CMD_CARD_CHECK,       // the connection to the server tried
    PB_FM_CMD_CARD_OPEN,        // the server of the card opened
    PB_FM_CMD_DOWNLOAD_DIR,     // the folder of the downloads typed (from the settings)
    PB_FM_CMD_FIND,             // the words of a search typed
    PB_FM_CMD_TO_FOLDER,        // + param: index of a book of the recent ones or found; its folder shown
    PB_FM_CMD_UNLIST,           // + param: index; a book of the recent ones leaves the list, nothing of it is deleted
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
    /// The program shows a book it was started with: the next start from the item of the
    /// Applications screen opens the book, not the manager it was left in before.
    void bookShown();
    /// a question, asked by its timer after the list is on the screen (a question of the firmware is
    /// closed when the screen is drawn over it)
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
    enum Place { PLACE_ROOT, PLACE_FOLDER, PLACE_RECENT, PLACE_FAVORITES, PLACE_REMOTE, PLACE_SEARCH };
    enum EntryType {
        E_FOLDER, E_BOOK, E_RECENT, E_STORAGE, E_FAVORITE,
        E_HOME,         // "First screen", the first row of every other place
        E_SERVER,       // a network server on the first screen
        E_ADD_SERVER,   // "Add a server"
        E_RFOLDER,      // a folder of a server
        E_RFILE,        // a file of a server
        E_FILE,         // a file of the reader that is no book (PROP_FM_ALL_FILES)
        E_SEARCH,       // "Find a book" on the first screen
        E_SEARCH_ALL    // the same words in the whole storage: a row of what a folder gave
    };
    // a question of the firmware asked after the list is on the screen
    enum Ask { ASK_NONE, ASK_JOB_DELETE, ASK_JOB_REPLACE, ASK_REPLACE, ASK_OPEN, ASK_SERVER_DELETE };
    // what the keyboard of the firmware was opened for
    enum Typing { TYPE_NONE, TYPE_FIELD, TYPE_NEW_FOLDER, TYPE_RENAME, TYPE_DOWNLOAD_DIR, TYPE_SEARCH };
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

    // What a panel shows. The manager is the panel on the screen (_place, _entries...: every
    // function works with it), the other one waits in _other: swapPanels() changes them over.
    struct Panel {
        Place place;
        std::string folder;         // the folder of PLACE_FOLDER; of PLACE_SEARCH, empty: the whole storage
        std::string query;          // the words of PLACE_SEARCH
        std::string foundFor;       // the words the rows of PLACE_SEARCH are for; empty: to be looked for
        std::vector<Entry> entries;
        std::set<std::string> marks; // the paths of the rows marked
        int screen;                 // the screen of the list shown, from 0
        int server;                 // the server of PLACE_REMOTE
        std::string remotePath;     // its folder shown
        class PbNetSource * source; // the connection to a server; NULL: none yet
        int sourceServer;
        std::string emptyText;      // the text of a list without rows (the error of a server)
        Panel() : place(PLACE_ROOT), screen(0), server(-1), remotePath("/"), source(NULL), sourceServer(-1) {}
    };
    Panel _other;
    int _panel;                     // the number of the panel on the screen: 0 or 1
    bool _restored;                 // the panels of the state file were taken
    struct FmJob * _job;            // the copying, moving or deletion planned, waiting for an answer
    std::string _renamePath;        // the file or the folder renamed
    bool _wholeUpdate;              // the next place is shown with a refresh of the whole screen

    Place _place;
    std::string _folder;            // the folder of PLACE_FOLDER; of PLACE_SEARCH, empty: the whole storage
    std::string _query;             // the words of PLACE_SEARCH
    std::string _foundFor;          // the words the rows of PLACE_SEARCH are for; empty: to be looked for
    std::string _findIn;            // the folder the words typed now are for
    std::string _findWords;         // the words typed last, for the next search
    int _notRead;                   // the books of the last search known by the names of their files only
    std::vector<Entry> _entries;
    std::set<std::string> _marks;
    int _screen;                    // the screen of the list shown, from 0
    int _rows;                      // rows of a screen
    int _menuIndex;                 // the row of the menu of a long tap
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
    int _uploadIndex;               // the book of the menu of a long tap sent to a server
    std::string _downloaded;        // the book just downloaded

    /// whole: the whole screen is refreshed whatever the settings of the reader say: nothing of the
    /// other panel or of a window of the firmware shines through
    void showList(CRGUIWindowManager * wm, bool whole = false);
    void goPlace(CRGUIWindowManager * wm, Place place, const std::string & folder, int screen = 0);
    void readRoot();
    void readRemote();
    void insertHome();
    // two panels
    void swapPanels();
    void restorePanels();
    void switchPanel();
    bool twoPanels() const { return !(_place == PLACE_FAVORITES && _fromSettings); }
    /// the row can be marked, copied, moved and deleted
    bool isFile(int index) const;
    bool isMarked(int index) const;
    void toggleMark(int index);
    // the files
    void startJob(int kind, int index);
    void runJob(bool replace);
    void dropJob();
    lString32 jobDeleteQuestion();
    void renameTo(const std::string & name);
    void newFolder(const std::string & name);
    void filesPlaced(const std::vector<std::pair<std::string, std::string> > & files,
                     const std::vector<std::pair<std::string, std::string> > & folders, bool copy);
    bool holdsOpenBook(const std::string & path);
    /// the place shown is read again
    void reread(bool whole = false);
    bool ensureSource(int server);
    void dropSource();
    void dropSources();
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
    void readSearch();
    /// what was found is shown again: the rows without the files that are gone, with what was read since
    void refreshFound();
    /// a list of books from many folders
    bool gathered() const { return _place == PLACE_RECENT || _place == PLACE_SEARCH; }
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
    lString32 placeName();
    bool hiddenShown();

public:
    /// the timer of the reading of the titles: the rows of the screen shown are read, a few
    /// hundred milliseconds at a time, and drawn again
    void scanStep();
    /// the reading goes on after a message of the firmware over the list (its timer)
    void resumeScan();
};

#endif
