//
// C++ Interface: settings
//
// Description:
//
//
// Author: Vadim Lopatin <vadim.lopatin@coolreader.org>, (C) 2008
//
// Copyright: See COPYING file that comes with this distribution
//
//
#ifndef MAINWND_H_INCLUDED
#define MAINWND_H_INCLUDED

#include <string>
#include <utility>
#include <vector>
#include <crengine.h>
#include <crgui.h>
#include <crtrace.h>
#include <inkview.h>
#include "fsmenu.h"
#include "settings.h"
#ifdef POCKETBOOK_PRO
    #include "pb_toc.h"
#endif
#include "t9encoding.h"

#ifndef WITH_DICT
#define WITH_DICT
#endif


#include "viewdlg.h"

#if defined(_WIN32) || !defined(CR_USE_XCB)

//define key codes here
#define XK_Return   0xFF0D
#define XK_Up       0xFF52
#define XK_Down     0xFF54
#define XK_Escape   0xFF1B
#define XK_KP_Add   0xffab 
#define XK_KP_Subtract 0xffad
#define XK_Left     0xFF51
#define XK_Right    0xFF53
#define XK_Prior    0xFF55
#define XK_Next     0xFF56	
#define XK_KP_Enter 0xFF8D
#define XK_Menu	    0xFF67
#define XF86XK_RotateWindows    0x1008FF74
#define XF86XK_Search           0x1008FF1B
#define XF86XK_AudioPlay        0x1008FF14

#else

//use standard X11 key defs
#define XK_MISCELLANY
#include <X11/keysymdef.h>
#include <X11/XF86keysym.h>

#endif

#define MAIN_MENU_COMMANDS_START 200
// don't forget to update keydefs.ini after editing of CRMainMenuCmd
enum CRMainMenuCmd
{
    MCMD_BEGIN = MAIN_MENU_COMMANDS_START,
    MCMD_QUIT,
    MCMD_MAIN_MENU,
    MCMD_GO_PAGE,
    MCMD_GO_PAGE_APPLY,
    MCMD_SETTINGS,
    MCMD_SETTINGS_APPLY,
    MCMD_SETTINGS_FONTSIZE,
    MCMD_SETTINGS_ORIENTATION,
    MCMD_GO_LINK,
    MCMD_GO_LINK_APPLY,
    MCMD_LONG_FORWARD,
    MCMD_LONG_BACK,
    MCMD_DICT,
    MCMD_BOOKMARK_LIST,
    MCMD_RECENT_BOOK_LIST,
    MCMD_OPEN_RECENT_BOOK,
    MCMD_ABOUT,
    MCMD_CITE,
    MCMD_SEARCH,
    MCMD_SEARCH_FINDFIRST,
    MCMD_DICT_VKEYBOARD,
    MCMD_DICT_FIND,
    MCMD_KBD_NEXTLAYOUT,
    MCMD_KBD_PREVLAYOUT,
    MCMD_HELP,
    MCMD_HELP_KEYS,
    MCMD_SWITCH_TO_RECENT_BOOK,
    MCMD_NEXT_MODE,
    MCMD_PREV_MODE,
    MCMD_BOOKMARK_LIST_GO_MODE,
    MCMD_GO_PERCENT,
    MCMD_GO_PERCENT_APPLY,
    MCMD_CITES_LIST,
    MCMD_SWAP
#ifdef POCKETBOOK_PRO
    ,MCMD_TOC_TOUCH
#endif
};

/// A change of the records of the history: called for the one kept here and for the one of the file.
struct PbHistoryEdit {
    virtual ~PbHistoryEdit() { }
    /// the number of the records or bookmarks changed
    virtual int apply( CRFileHist & history ) = 0;
};

class V3DocViewWin : public CRViewDialog, public LVDocViewCallback
{
protected:
    CRPropRef _props;
    CRPropRef _newProps;
    lString32 _dataDir;
    lString32 _settingsFileName;
    lString32 _historyFileName;
    lString8  _css;
    lString32 _dictConfig;
    lString32 _bookmarkDir;
	lString32 _helpFile;
    lString32 _cssDir;
    bool _settingsSaveFailed;
    bool _historySaveFailed;
    // What the last successful write put into the settings file and into the history file, and
    // the names of those files: the same content is not written again. A write is a new file,
    // a sync and a rename, up to 0.2 s on a PocketBook; the settings are saved at every close of
    // the settings menu, changed or not.
    lString8 _settingsSaved;
    lString32 _settingsSavedFile;
    lString8 _historySaved;
    lString32 _historySavedFile;
    void reportSaveResult(bool saved, bool history);
    bool writeHistoryFile(CRFileHist & file, const char * what, int changed);
    void convertFontWeight();
    void setDeviceDefaults();
    time_t _loadFileStart;
    lString32 _fileName;
    lString32 _pagesFile;       // pagesRead(); empty: a book is read
    lvsize_t _pagesFileSize;
    // Layout of the open book after a change of the settings, of the font size or a rotation:
    // the wait icon and the input made meanwhile
    bool _loadingFile;        // LVDocView::LoadDocument() is running
    bool _layoutOfLoad;       // the layout being made belongs to the loading of a book
    long long _layoutStart;   // ms, 0 when no such layout is checked or made
    bool _layoutWork;         // the engine lays the book out again, not only checks it
    bool _layoutIcon;         // the wait icon is on the screen
    int _lastLayoutMs;        // time the last layout of this book took, -1 not known
    int _lastPageCount;       // pages of the book after the last layout, 0 not known
    void layoutWorkStarted();
    void layoutProgress();
public:
    /// the file of the open book as it was given to loadDocument (an archive as it is)
    lString32 getBookFileName() { return _fileName; }
    lString32 getBookmarkDir() { return _bookmarkDir; }
    lString32 getBookLanguage();
    void setBookmarkDir( lString32 dir ) { _bookmarkDir = dir; }
    virtual void flush(); // override
    bool loadDocument( lString32 filename );
    bool loadDefaultCover( lString32 filename );
    bool loadCSS( lString32 filename );
    bool loadSettings( lString32 filename );
    bool saveSettings( lString32 filename );
    bool loadHistory( lString32 filename );
    bool saveHistory( lString32 filename, bool exportBookmarks = true );
    /// The file manager has moved (or renamed) or copied these files of the reader, the old and the
    /// new path of each: the places and the bookmarks of the books among them go along.
    bool historyPlaced( const std::vector<std::pair<std::string, std::string> > & files, bool copy );
    /// The records of books that are not open are changed: here and in the history file, which this
    /// copy of the program otherwise takes as it is (saveHistory).
    bool historyEdit( PbHistoryEdit & edit );
    /// The pages of a PDF or a DjVu are what is read now: the file goes first among the recent books. Until a book is loaded
    /// its record is the one this copy of the program answers for (openRecord), not that of the book left in the window
    /// under the pages.
    void pagesRead( const lString32 & path, int page, int pages );
    /// The place of the book read now goes into the history; over the pages nothing (they have put theirs there).
    void savePlace();
    /// The record of what is read now; NULL: none.
    CRFileHistRecord * openRecord();
    /// The first citation of the open book is there: a text file of citations left from the time the
    /// history lost the book is kept under another name, not written over.
    void quoteAdded();
    /// The reader has deleted citations of the open book: its text file goes with the last of them.
    void quotesDeleted();
    bool loadHistory( LVStreamRef stream );
    bool saveHistory( LVStreamRef stream );
    /// The records of the other books are taken from the history file as it is now: another copy
    /// of the program may have written them since this one read it (CRFileHist::takeOthersFrom).
    void refreshHistory();
    bool loadDictConfig( lString32 filename );
	bool setHelpFile( lString32 filename );
	lString32 getHelpFile( );
	/// on starting file loading
	virtual void OnLoadFileStart( lString32 filename );
	/// format detection finished
	virtual void OnLoadFileFormatDetected( doc_format_t fileFormat );
	/// file loading is finished successfully - drawCoveTo() may be called there
	virtual void OnLoadFileEnd();
	/// file progress indicator, called with values 0..100
	virtual void OnLoadFileProgress( int percent );
    /// first page is loaded from file an can be formatted for preview
    virtual void OnLoadFileFirstPagesReady();
	/// document formatting started
	virtual void OnFormatStart();
	/// document formatting finished
	virtual void OnFormatEnd();
	/// format progress, called with values 0..100
	virtual void OnFormatProgress( int percent );
	/// node style update started
	virtual void OnNodeStylesUpdateStart();
	/// node style update progress, called with values 0..100
	virtual void OnNodeStylesUpdateProgress( int percent );
	/// LVDocView::Render() is entered
	virtual void OnRenderStart();
	/// LVDocView::Render() is done
	virtual void OnRenderEnd();
	/// a layout that showed the wait icon, or took long, is finished: the input made meanwhile is stale
	virtual void onLayoutWaitEnd() { }
	/// file load finiished with error
	virtual void OnLoadFileError( lString32 message );
    /// Override to handle external links
    virtual void OnExternalLink( lString32 url, ldomNode * node );
    virtual void showProgress( lString32 filename, int progressPercent );
    /// returns current properties
    CRPropRef getProps() { return _props; }

    /// sets new properties
    void setProps( CRPropRef props )
    {
        _props = props;
        _docview->propsUpdateDefaults( _props );
    }

    V3DocViewWin( CRGUIWindowManager * wm, lString32 dataDir );

    void applySettings();

    /// The settings with what the view changed by itself (the font size of a gesture). The view
    /// keeps a copy of every setting it was given, and its values win over the settings; the
    /// settings of the program (cr3.pocketbook.*) are changed outside the view, which never changes
    /// them, so its copy of them is the one of the last settings menu or of the start: they are
    /// taken from the settings only, present or not.
    CRPropRef propsWithView();

    /// One setting changed outside the settings menu: applied to the book and saved.
    /// save false: the settings menu is opened right after and saves the settings when it is closed.
    void applySetting( const char * name, const lString32 & value, bool save = true );

    /// showItem: id of the menu item to open the menu at (0: the first page)
    void showSettingsMenu( int showItem = 0 );

#ifdef POCKETBOOK_PRO
    void showTocTouchMenu(tocentry *toc, int length, int currentPage);
#endif

#if CR_INTERNAL_PAGE_ORIENTATION==1 || defined(CR_POCKETBOOK)
    void showOrientationMenu();
#endif

    void showFontSizeMenu();

    void showMainMenu();

    void showBookmarksMenu( bool goMode=false );

    void showCitesMenu();

    void showRecentBooksMenu();

    void openRecentBook( int index );

    void showAboutDialog();

    void addProgramInfo( lString8 & txt );

    void showHelpDialog();
    void applyBookLook( LVDocView * view );


    virtual bool onCommand( int command, int params );

    virtual void closing();
};


#endif
