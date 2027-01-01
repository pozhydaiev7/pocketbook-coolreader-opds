/***************************************************************************
 *   Copyright (C) 2007 by Vadim Lopatin   *
 *   vadim.lopatin@coolreader.org   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/
#ifndef CR_GUI_INCLUDED
#define CR_GUI_INCLUDED

#include "lvtypes.h"
#include "lvstring.h"
#include "lvptrvec.h"
#include "lvdrawbuf.h"
#include "lvdocview.h"
#include "crskin.h"

#ifdef CR_WX_SUPPORT
#include <wx/wx.h>
#endif

class CRGUIWindowManager;

#define KEY_FLAG_LONG_PRESS 1

/// Accelerator table entry: to convert keypress to command
class CRGUIAccelerator
{
    public:
        int keyCode;
        int keyFlags;
        int commandId;
        int commandParam;
};

/// accelerator table
class CRGUIAcceleratorTable
{
protected:
    LVPtrVector<CRGUIAccelerator> _items;
    int indexOf( int keyCode, int keyFlags )
    {
        //CRLog::trace( "indexOf( %d, %d )", (int)keyCode, (int)keyFlags );
        for ( int i=0; i<_items.length(); i++ ) {
            //CRLog::trace( " compare( %d, %d )", (int)_items[i]->keyCode, (int)_items[i]->keyFlags );
            if ( _items[i]->keyCode==keyCode && _items[i]->keyFlags==keyFlags ) {
                //CRLog::trace(" found index = %d", i);
                return i;
            }
        }
        return -1;
    }
public:
	/// find key by command
    bool findCommandKey( int cmd, int param, int & keyCode, int & keyFlags )
    {
        //CRLog::trace( "indexOf( %d, %d )", (int)keyCode, (int)keyFlags );
        for ( int i=0; i<_items.length(); i++ ) {
            //CRLog::trace( " compare( %d, %d )", (int)_items[i]->keyCode, (int)_items[i]->keyFlags );
			if ( _items[i]->commandId==cmd && _items[i]->commandParam==param ) {
                //CRLog::trace(" found index = %d", i);
				keyCode = _items[i]->keyCode;
				keyFlags = _items[i]->keyFlags;
				return true;
            }
        }
        return false;
    }
	/// get item by index
	const CRGUIAccelerator * get( int index ) const
	{
		return _items[ index ];
	}

	/// debug dump of table
    void dump()
    {
        if ( CRLog::isTraceEnabled() ) {
#if 0
            CRLog::trace("Accelerator table:");
            for ( int i=0; i<_items.length(); i++ ) {
                CRGUIAccelerator * p = _items[i];
                CRLog::trace("%d, %d => %d, %d\n", p->keyCode, p->keyFlags, p->commandId, p->commandParam);
            }
#endif
        }
    }
	/// returns number of entries
    int length() { return _items.length(); }
    /// remove accelerator from table
    bool remove( int keyCode, int keyFlags )
    {
        int index = indexOf( keyCode, keyFlags );
        if ( index >= 0 ) {
            _items.erase( index, 1 );
            return true;
        }
        return false;
    }

    /// add accelerator to table or change existing
    bool add( int keyCode, int keyFlags, int commandId, int commandParam );

	/// add all items from another table
	void addAll( const CRGUIAcceleratorTable & v );

    /// translate keycode to command, returns true if translated
    bool translate( int keyCode, int keyFlags, int & commandId, int & commandParam )
    {
        int index = indexOf( keyCode, keyFlags );
        if ( index<0 )
            return false;
        commandId = _items[index]->commandId;
        commandParam = _items[index]->commandParam;
        return true;
    }
    /// translate keycode to command, returns true if translated
    const CRGUIAccelerator * findKeyAccelerator( int keyCode, int keyFlags )
    {
        int index = indexOf( keyCode, keyFlags );
        if ( index<0 )
            return NULL;
        return get(index);
    }
    /// empty table constructor
    CRGUIAcceleratorTable() { }
    /// copy constructor
    CRGUIAcceleratorTable( const CRGUIAcceleratorTable& v) 
	{
		for ( int i=0; i<v._items.length(); i++ ) {
			_items.add( new CRGUIAccelerator(*v._items[i]) );
		}
	}
    /// constructor from int array: 4 ints per entry (keyCode, keyFlags, commandId, commandParam), keyCode==0 indicates end of list 
    CRGUIAcceleratorTable( const int * tableQuadsArray )
    {
        while( *tableQuadsArray ) {
            CRGUIAccelerator * item = new CRGUIAccelerator();
            item->keyCode = *tableQuadsArray++;
            item->keyFlags = *tableQuadsArray++;
            item->commandId = *tableQuadsArray++;
            item->commandParam = *tableQuadsArray++;
            _items.add(item);
        }
    }
};

/// accelerator table reference
typedef LVRef<CRGUIAcceleratorTable> CRGUIAcceleratorTableRef;

/**
 * \brief Container for list of named accelerator tables read from files
 *
 * File format:
 * there are two files: 
 *   1) definition file which has key code and command id definitions
 *   2) keymap file which has several key->command tables
 *
 * definition file format:
 *   # there may be comment lines started with # character
 *   other lines should be in format
 *   identifier=value
 *   where identifier is alphanumeric identifier to name value
 *   value is either decimal number, hex number with 0x prefix, or character in ''
 * example: 
 *
 * # this is sample definition file
 * XK_Return=0xFF01
 * KEY_1='1'
 * KEY_SPACE=32
 * CMD_CLOSE=100
 *
 * keymap file format:
 *   # there may be comment lines started with # character
 *   file should be divided into sections using lines like
 *   [sectionname]
 *   other lines should be in format
 *   key[,keyflags]=cmd[,cmdparam]
 *   (keyflags and cmdparam are optional)
 *   key, keyflags, cmd, and cmdparam should be either
 *   identifier defined in definition file, decimal number, hex number with 0x prefix, or character in ''
 *   it's better to avoid constants in this file, instead just place them to definition file and use by identifiers
 *
 * example:
 *
 * # this is sample keymap file
 * [mainwindow]
 * #this is keymap table for main window, accessible by name "mainwindow"
 * XK_Return=CMD_SHOW_MENU, 0
 * XK_Return,LONG=CMD_SHOW_MENU_SETTINGS
 * XK_Down,LONG=CMD_MOVE_FORWARD, 10
 * '1'=CMD_GO_TO_PAGE
 *
 */
class CRGUIAcceleratorTableList
{
private:
    LVHashTable<lString32, CRGUIAcceleratorTableRef> _table;
public:
	/// add all tables
	void addAll( const CRGUIAcceleratorTableList & v );
    /// remove all tables
    void clear() { _table.clear(); }
    /// add accelerator table definition from array
    void add( const char * name, const int * defs )
    {
        add( lString32( name ), defs );
    }
    /// add accelerator table definition from array
    void add( const lString32 & name, const int * defs )
    {
        _table.set( name, CRGUIAcceleratorTableRef( new CRGUIAcceleratorTable( defs ) ) );
    }
    /// find accelerator table by name
    CRGUIAcceleratorTableRef get( const lString32 & name ) { return _table.get( name ); }
    CRGUIAcceleratorTableRef get( const lString32 & name, CRPropRef keyRemappingOptions );
    /// find accelerator table by name
    CRGUIAcceleratorTableRef get( const char * name ) { return _table.get( lString32( name ) ); }
    /// returns true if there are no no tables in list
    bool empty() { return _table.length()==0; }
    /// constructs empty list, then it should be filled from file using openFromFile()
    CRGUIAcceleratorTableList() : _table( 32 )
    {
    }
    ~CRGUIAcceleratorTableList() { }
    /// reads definitions from files
    bool openFromFile( const char  * defFile, const char * mapFile );
    bool openFromStream( LVStreamRef defStream, LVStreamRef mapStream);
};

class CRKeyboardLayout
{
	lString32Collection _items;
public:
	CRKeyboardLayout() { }
	const lString32Collection & getItems() { return _items; }
	lString32 get( int i )
	{
		if ( i<0 || i>= (int)_items.length() )
            return lString32::empty_str;
		return _items[i];
	}
	void set( int index, lString32 chars )
	{
		if ( index<0 || index>20 )
			return;
		while ( (int)_items.length() <= index )
            _items.add(lString32::empty_str);
		_items[ index ] = chars;
	}
};

class CRKeyboardLayoutSet
{
public:
	lString32 name;
	LVRef<CRKeyboardLayout> vKeyboard;
	LVRef<CRKeyboardLayout> tXKeyboard;
	CRKeyboardLayoutSet()
		: vKeyboard( new CRKeyboardLayout() ), tXKeyboard( new CRKeyboardLayout() )
	{
	}
	CRKeyboardLayoutSet( const CRKeyboardLayoutSet & v )
		: name( v.name), vKeyboard( v.vKeyboard ), tXKeyboard( v.tXKeyboard )
	{
	}
	CRKeyboardLayoutSet & operator = ( const CRKeyboardLayoutSet & v )
	{
		name = v.name;
		vKeyboard = v.vKeyboard;
		tXKeyboard = v.tXKeyboard;
        return *this;
	}
};

typedef LVRef<CRKeyboardLayoutSet> CRKeyboardLayoutRef;

class CRKeyboardLayoutList
{
    LVHashTable<lString32, CRKeyboardLayoutRef> _table;
	CRKeyboardLayoutRef _current;
public:
	// get currently set layout
	CRKeyboardLayoutRef getCurrentLayout();
	// get next layout
	CRKeyboardLayoutRef nextLayout();
	// get previous layout
	CRKeyboardLayoutRef prevLayout();

	CRKeyboardLayoutRef get( lString32 name ) { return _table.get( name ); }
	void set( lString32 name, CRKeyboardLayoutRef v ) { _table.set( name, v ); }
	CRKeyboardLayoutList() : _table(16) { }
    /// reads definitions from files
    bool openFromFile( const char  * layoutFile );
};

/// i18n support interface
class CRGUIStringTranslator
{
public:
    /// translate string by key, return default value if not found
    virtual lString32 translateString( const char *, const char * defValue )
    {
        return Utf8ToUnicode( lString8(defValue) );
    }
    virtual ~CRGUIStringTranslator() { }
};

enum CRGUIEventType {
    CREV_WINDOW_EVENTS_START=1,
    CREV_KEYDOWN = 1,
    CREV_KEYUP,
    CREV_COMMAND,
    CREV_TOUCH,

    CREV_WM_EVENTS_START=100,
    CREV_UPDATE = 100,
    CREV_RESIZE,
    CREV_LEAVE

};


enum CRGUITouchEventType {
    CRTOUCH_DOWN = 1,
    CRTOUCH_DOWN_LONG,
    CRTOUCH_DOUBLE,
    CRTOUCH_MOVE,
    CRTOUCH_MULTI_TOUCH,
    CRTOUCH_UP
};

class CRGUIWindow;
class CRGUIWindowManager;

class CRGUIEvent
{
protected:
    int _type;
    CRGUIWindow * _targetWindow;
    int _param1;
    int _param2;
public:
    virtual bool isForVisibleOnly() { return false; }
    virtual bool isForModalOnly() { return false; }
    virtual bool isWindowEvent() { return _type<CREV_WM_EVENTS_START; }
    virtual bool isWMEvent() { return _type>=CREV_WM_EVENTS_START; }
    int getType() { return _type; }
    virtual bool handle( CRGUIWindow * window ) { return false; }
    virtual bool handle( CRGUIWindowManager * wm ) { return false; }
    CRGUIEvent & setParam1( int v ) { _param1=v; return *this; }
    CRGUIEvent & setParam2( int v ) { _param2=v; return *this; }
    CRGUIEvent & setTargetWindow( CRGUIWindow * targetWindow ) { _targetWindow = targetWindow; return *this; }
    int getParam1() { return _param1; }
    int getParam2() { return _param2; }
    CRGUIEvent( int type ) : _type(type), _targetWindow(NULL)
    {

    }
    virtual ~CRGUIEvent() { }
};


/// Screen object - provides canvas and interface to device screen
class CRGUIScreen
{
    public:
        // for turbo updates
        enum UpdateMode {
            NormalMode,
            PrepareMode
        };
        virtual void setTurboUpdateEnabled( bool flg ) { }
        virtual bool getTurboUpdateEnabled() {  return false; }
        virtual bool getTurboUpdateSupported() {  return false; }
        virtual void setTurboUpdateMode( UpdateMode mode ) { }
        /// fast update feature parameter setting
        virtual void setFullUpdateInterval( int pagesBeforeFullupdate=1 ) = 0;
        /// creates compatible canvas of specified size
        virtual LVDrawBuf * createCanvas( int dx, int dy ) = 0;
        /// sets new screen size, returns true if size is changed
        virtual bool setSize( int dx, int dy ) = 0;
        /// returns screen width
        virtual int getWidth() = 0;
        /// returns screen height
        virtual int getHeight() = 0;
        /// returns screen dimension
        virtual lvRect getRect() { return lvRect(0, 0, getWidth(), getHeight() ); }
        /// return pointer to screen canvas
        virtual LVRef<LVDrawBuf> getCanvas() = 0;
        /// draw image on screen canvas
        virtual void draw( LVDrawBuf * img, int x = 0, int y = 0) = 0;
        /// transfers contents of buffer to device, if full==true, redraws whole screen, otherwise only changed area
        virtual void flush( bool full ) = 0;
        /// invalidates rectangle: add it to bounding box of next partial update
        virtual void invalidateRect( const lvRect & rc ) { }
        virtual bool isTouchSupported() { return false; }
        virtual ~CRGUIScreen() { }
};

/// window configure flag, on screen size change
#define CRGUI_CONFIGURE_FLAG_SCREEN_SIZE 1
/// window configure flag, on screen orientation change
#define CRGUI_CONFIGURE_FLAG_SCREEN_ORIENTATION 2

/// Window interface
class CRGUIWindow
{
    public:
        /// override to handle
        virtual bool handleEvent( CRGUIEvent * event )
        {
            if ( !event->isWindowEvent() )
                return false;
            // by default, allow event to do something with window
            return event->handle( this );
        }
        /// sets scroll label (e.g. "Page $1 of $2" or "$1 / $2")
        virtual void setScrollLabelTemplate( lString32 text ) = 0;
        /// returns scroll label (e.g. "$1 of $2")
        virtual lString32 getScrollLabelTemplate() = 0;
        /// sets skin name for window
        virtual void setSkinName( const lString32  & skin ) = 0;
        /// returns skin name for window
        virtual lString32 getSkinName() = 0;
        /// set accelerator table for window
        virtual void setAccelerators( CRGUIAcceleratorTableRef ) { }
        /// get window accelerator table
        virtual CRGUIAcceleratorTableRef getAccelerators() { return CRGUIAcceleratorTableRef(); }
        /// returns true if key is processed
        virtual bool onKeyPressed( int key, int flags = 0 ) = 0;
        /// returns true if event is processed
        virtual bool onTouch( int x, int y, CRGUITouchEventType evType ) = 0;
        /// returns true if event is processed
        virtual bool onTouchEvent(int x, int y, CRGUITouchEventType evType) = 0;
        /// For the scripts of the tests: where the control of this name stands (CRGUIControl::name; "#3": the third row
        /// of the screen), false and the names there are when it is not on the screen.
        virtual bool placeOf( const lString32 & name, lvRect & rc, lString32 & names ) { CR_UNUSED3(name, rc, names); return false; }
        /// a window of the settings or a menu: it has the cross that goes back to the page (CRGUIWindowManager::leaveToPage)
        virtual bool leavesToPage() { return false; }
        /// a menu over a list: its cross and a tap beside it close the menu and leave the list
        virtual bool leavesAlone() { return false; }
        /// returns true if command is processed
        virtual bool onCommand( int command, int params = 0 ) = 0;
        /// returns true if window is visible
        virtual bool isVisible() const = 0;
        /// returns true if window is fullscreen
        virtual bool isFullscreen() = 0;
        /// returns true if window is changed but now drawn
        virtual bool isDirty() = 0;
        /// sets dirty flag
        virtual void setDirty() = 0;
        /// shows or hides window
        virtual void setVisible( bool visible ) = 0;
        /// called on system configuration change: screen size and orientation
        virtual void reconfigure( int flags ) = 0;
        /// returns window rectangle
        virtual const lvRect & getRect() = 0;
        /// sets window rectangle
        virtual void setRect( const lvRect & rc ) = 0;
        /// draws content of window to screen
        virtual void flush() = 0;
        /// called if window gets focus
        virtual void activated() { setDirty(); }
        virtual void reactivated() {}
        /// called if window loss focus
        virtual void covered() { }
        /// called if window is being closed
        virtual void closing() { }
        /// a menu opened from another one: the menu it is an item of deletes it
        virtual bool isOwnedByParent() const { return false; }
        /// a menu shown over the page (CRMenu::setPanel): when the page is drawn anew, it is drawn whole after it
        virtual bool isPanel() { return false; }
        /// the next drawing is to draw everything, not only what has changed
        virtual void drawWhole() { }
        /// returns window manager
        virtual CRGUIWindowManager * getWindowManager() = 0;
        /// destroys window
        virtual ~CRGUIWindow() { }
};

/// A round corner of radius r with a line t pixels thick: what the pixel (x, y) of its box, counted from the outer corner,
/// has of the line and of what is outside of the arc, 0..15 each (the 16 grays of the screen); the rest is inside.
void crRoundCorner( int x, int y, int r, int t, int & line, int & outside );

/// The round corners of a window drawn with square ones. Made before the window is drawn, it keeps what is under its
/// corners; draw() puts that back outside of the arcs, and the arcs over the corners of the frame. So no window draws
/// round corners itself, and a window drawn again over itself finds the page where it was.
class CRRoundCorners
{
    LVDrawBuf & _buf;
    lvRect _rc;
    int _r;             // 0: square corners, nothing to do
    LVArray<lUInt32> _under;
    lvPoint corner( int k, int x, int y ) const;
public:
    CRRoundCorners( LVDrawBuf & buf, const lvRect & rc, int radius );
    bool isOf( const lvRect & rc ) const { return rc == _rc; }
    /// pale: the page beside the window is made pale on the screen, its parts in the corners too; dark: at night
    void draw( int line, lUInt32 color, bool pale, bool dark );
};

/// Window manager
class CRGUIWindowManager : public CRGUIStringTranslator
{
    protected:
        LVPtrVector<CRGUIWindow, true> _windows;
        LVPtrVector<CRGUIEvent, true> _events;
        CRGUIScreen * _screen;
        /// if true, we should delete screen in destructor
        bool _ownScreen;
        LVRef<CRGUIStringTranslator> _i18n;
        int _postedCommand;
        int _postedCommandParam;
        time_t _lastProgressUpdate;
        int _lastProgressPercent;
        bool _leaving;  // leaveToPage() is at work: nothing is drawn
        lvRect _panelBox;   // what the windows over the page took at the last update(), empty: there was none
        CRSkinRef _skin;
        CRGUIAcceleratorTableList _accTables;
        CRGUIAcceleratorTableList _skinAccTables;
        CRKeyboardLayoutList _kbLayouts;
        CRSkinList _skins;
        cr_rotate_angle_t _orientation;
        LVRefVec<LVImageSource> m_batteryIcons;
        bool _stopFlag;
        bool _ignoreTillUp;
        lString32 _keymapFilePath;
        lString32 _skinFilePath;

        void reconfigureWindows(int flags);
        void loadSkinKeymaps();
    public:
        /// forward events from system queue to application queue
        virtual void forwardSystemEvents( bool waitForEvent ) { }
        /// post application event to message queue
        virtual void postEvent( CRGUIEvent * event );
        /// peeks head of application message queue, w/o removing from queue (returns NULL if no events in queue)
        virtual CRGUIEvent * peekEvent()
        {
            forwardSystemEvents( false );
            return _events.peekHead();
        }
        /// returns head of application message queue, removing from queue (returns NULL if no events in queue)
        virtual CRGUIEvent * getEvent()
        {
            forwardSystemEvents( false );
            return _events.popHead();
        }
        /// handle all events from queue
        virtual bool handleAllEvents( bool waitForEvent );
        /// override to handle
        virtual bool handleEvent( CRGUIEvent * event );
        /// called when message queue is empty and application is going to wait for event
        virtual void idle() { }

        /// returns list of battery icons
        virtual LVRefVec<LVImageSource> & getBatteryIcons() { return m_batteryIcons; }
        /// set list of battery icons to display battery state
        virtual void setBatteryIcons( LVRefVec<LVImageSource> icons )
        {
            m_batteryIcons.clear();
            m_batteryIcons.add(icons);
        }
        /// draw battery state to specified rectangle of screen
        virtual void drawBattery( LVDrawBuf & buf, const lvRect & rc );
        /// sets screen orientation value, to be red by corresponding getter. Doesn't rotate screen actually.
        virtual void setScreenOrientation( cr_rotate_angle_t angle ) { _orientation = angle; }
        /// returns current screen orientation
        virtual cr_rotate_angle_t getScreenOrientation() { return _orientation; }
        /// draws icon at center of screen, with optional progress gauge
        virtual void showWaitIcon( lString32 filename, int progressPercent=-1 );
        /// draws icon with gauge at center of screen, skipping too frequent updates
        virtual void showProgress( lString32 filename, int progressPercent );
		/// loads skin from file
	    virtual bool loadSkin( lString32 pathname );
		/// returns keyboard layouts
		virtual CRKeyboardLayoutList & getKeyboardLayouts() { return _kbLayouts; }
        /// returns accelerator table list
        virtual CRGUIAcceleratorTableList & getAccTables() { return _accTables; }
        /// returns accelerator table list from current skin
        CRGUIAcceleratorTableList & getSkinAccTables() { return _skinAccTables; }
        /// returns skins list
        virtual CRSkinList & getSkinList() { return _skins; }
        /// return battery status
        virtual bool getBatteryStatus( int & percent, bool & charging )
        {
            // stub
            percent = 0; charging = false; return false;
        }
        /// set skin
        virtual void setSkin( CRSkinRef skin );
        /// set skin using its name
        virtual bool setSkin( lString32 name );
        /// returns currently selected skin
        virtual CRSkinRef getSkin() { return _skin; }
        /// sets another i18n translator
        virtual void setTranslator( LVRef<CRGUIStringTranslator> i18n )
        {
            _i18n = i18n;
        }
        /// translate string by key, return default value if not found
        virtual lString32 translateString( const char * key, const char * defValue )
        {
            if ( _i18n.isNull() )
                return Utf8ToUnicode( lString8(defValue) );
            return _i18n->translateString( key, defValue );
        }
        /// returns count of windows
        virtual int getWindowCount() { return _windows.length(); }
        /// changes screen size and orientation
        virtual void reconfigure( int dx, int dy, cr_rotate_angle_t orientation );
        /// adds command to message queue
        virtual void postCommand( int command, int params = 0 );
        /// runs posted events (commands)
        virtual bool processPostedEvents()
        {
            return handleAllEvents( false );
        }
        /// returns true if command is processed
        virtual bool onCommand( int command, int params = 0 )
        {
            for ( int i=_windows.length()-1; i>=0; i-- ) {
                if ( _windows[i]->isVisible() && _windows[i]->onCommand( command, params ) )
                    return true;
            }
            return false;
        }
        /// returns true if key is processed
        virtual bool onKeyPressed( int key, int flags = 0 );

        virtual bool onTouch( int x, int y, CRGUITouchEventType evType );

        /// returns top visible window
        CRGUIWindow * getTopVisibleWindow()
        {
            for ( int i=_windows.length()-1; i>=0; i-- ) {
                if ( !_windows[i]->isVisible() )
                    continue;
                return _windows[i];
            }
            return NULL;
        }
        /// shows or hides window
        void showWindow( CRGUIWindow * window, bool visible )
        {
            int index = _windows.indexOf( window );
            if ( index >= 0  ) { //&& window->isVisible()!=visible
                window->setVisible( visible );
                if ( !visible ) {
                    window->covered();
                    CRGUIWindow * wnd = getTopVisibleWindow();
                    if ( wnd )
                        activateWindow( wnd );
                } else
                    activateWindow( window );
            }
        }
        /// activates window, brings it on top; add to stack if not added
        void activateWindow( CRGUIWindow * window );
        /// closes window, removes from stack, destroys object
        void closeWindow( CRGUIWindow * window );
        /// redraw one window
        virtual void updateWindow( CRGUIWindow * window );
        /// full redraw of all windows
        void update( bool fullScreenUpdate, bool forceFlushScreen=true );
        /// the page read is light on dark: the windows are shown so too (CRGUIWindowBase::flush)
        virtual bool nightMode() { return false; }
        /// The bar at the bottom that turns the screens of a list, in place of the small arrows a skin has in
        /// the title: its height in pixels; 0: the arrows of the skin.
        virtual int pagingBarHeight() { return 0; }
        /// Closes the windows that belong to the settings and the menus one after another, each as the arrow of its title
        /// does it: what was changed is kept. The windows on the way are not drawn.
        void leaveToPage();
        /// It is at work: a window that goes up by one level with its arrow closes at once.
        bool leaving() const { return _leaving; }
        /// The same from inside a window, which is deleted by it: when the event at work is done.
        void askToLeave();
        /// The cross of leaveToPage(), in the title.
        virtual void drawLeaveSign( LVDrawBuf & buf, const lvRect & rc, lUInt32 color, lUInt32 back ) { CR_UNUSED4(buf, rc, color, back); }
        /// The arrow of that bar, in the middle of its part of it.
        virtual void drawPagingArrow( LVDrawBuf & buf, const lvRect & rc, bool next, lUInt32 color, lUInt32 back ) { CR_UNUSED5(buf, rc, next, color, back); }
        /// A finger that went dx to the side and dy down turns the screens of a list (1 the next one, -1 the
        /// one before), or it is no such gesture (0).
        virtual int listSwipe( int dx, int dy ) { CR_UNUSED2(dx, dy); return 0; }
        /// The rectangle of a window shown over the page (CRMenu::setPanel); the whole screen on a small one.
        virtual lvRect getPanelRect() { return _screen->getRect(); }
        /// The radius of the corners of a window over the page; 0: square ones. Only a window that stands free has them: one
        /// that is joined to an edge of the screen (the note, the dictionary) looks odd with two round corners (the owner).
        virtual int windowRadius() { return 0; }
        /// Such a window has come to the screen, or one of another size in its place, or none is left (empty). Told by
        /// update(), which sees what is on the screen, before the windows are drawn.
        virtual void panelShown( const lvRect & box ) { CR_UNUSED(box); }
        /// called before the windows are drawn (the sign of a long work is taken off the canvas)
        virtual void beforeDrawing() { }
        /// called after a window has been drawn on the canvas
        virtual void windowDrawn( const lvRect & rc ) { CR_UNUSED(rc); }
        /// returns screen associated with window manager
        virtual CRGUIScreen * getScreen()
        {
            return _screen;
        }
        /// runs event loop
        virtual int runEventLoop();
        /// constructor
        CRGUIWindowManager(CRGUIScreen * screen)
        : _screen( screen ), _ownScreen(false)
        , _postedCommand(0)
        , _postedCommandParam(0)
        ,_lastProgressUpdate(0)
        ,_lastProgressPercent(-1), _leaving(false)
        ,_orientation(CR_ROTATE_ANGLE_0)
        ,_stopFlag(false)
        ,_ignoreTillUp(false)
        {
        }
        virtual void closeAllWindows()
        {
            // A submenu on the screen is a window here and an item of the menu it was opened from,
            // which deletes its items: it is taken out of the list, the menu under it deletes it.
            // Deleted here too, it was deleted twice: a program ended with a group of the settings
            // open crashed before the window of the book was closed and its place written.
            for ( int i=_windows.length()-1; i>=0; i-- )
                if ( _windows[i]->isOwnedByParent() )
                    _windows.remove( i );
            while ( _windows.length() > 0 )
                closeWindow( _windows[_windows.length()-1] );
        }
        /// destroy all windows on close
        virtual ~CRGUIWindowManager()
        {
            closeAllWindows();
            if ( _ownScreen )
                delete _screen;
        }
        lString32 getKeymapFilePath() { return _keymapFilePath; }
        void setKeymapFilePath(lString32 keymapPath) { _keymapFilePath = keymapPath; }
        lString32 getSkinFilePath() { return _skinFilePath; }
        void setSkinFilePath(lString32 skinPath) { _skinFilePath = skinPath; }
        /// call when long tap processed and it is known touch up event will not arrive
        void resetTillUp() { _ignoreTillUp = false; }
};

class CRGUIControl;

/// Window base implementation
class CRGUIWindowBase : public CRGUIWindow
{
    protected:
        CRGUIWindowManager * _wm;
        lvRect _rect;
        bool _visible;
        bool _fullscreen;
        bool _dirty;
        bool _passKeysToParent;
        bool _passCommandsToParent;
        int _page;
        int _pages;
        CRGUIAcceleratorTableRef _acceleratorTable;
        lString32 _skinName;
        lString32 _baseSkinName;
        lString32 _scrollLabel;
        lString32 _caption;
        lString32 _statusText;
        lString32 _inputText;
        LVImageSourceRef _icon; // window title icon
        LVPtrVector<CRGUIControl> _controls;
        bool _controlsCreated;
        bool _sortZorder;
        CRGUIControl *_selectedControl;
        bool _drawnDark; // the last flush() has inverted the window
        CRWindowSkinRef _skin;

        /// draws frame, title, status and client
        virtual void draw();
        /// use to override status text
        virtual lString32 getStatusText() { return _statusText; }
        /// draw status bar using current skin, with optional status text and scroll/tab/page indicator
        virtual void drawStatusBar();
        /// draw status text
        virtual void drawStatusText( LVDrawBuf & buf, const lvRect & rc, CRRectSkinRef skin );
        /// draw title bar using current skin, with optional scroll/tab/page indicator
        virtual void drawTitleBar();
        /// draw input box, if any
        virtual void drawInputBox();
        /// draw title bar using current skin, with optional scroll/tab/page indicator
        virtual void drawClient();
        /// draw scroll bar using current skin
        virtual void drawScroll(CRScrollSkinRef sskin, lvRect scrollRc, bool vertical, int pos, int maxpos, int pagesize);
        /// The thickness of the frame of a window over the page (CRMenu::setPanel); 0: none.
        virtual int frameWidth() { return 0; }
        void drawFrame();
        /// How many screens the content has. The bar of the screens takes its place in the layout by it, so
        /// it is known before the window is drawn.
        virtual int scrollPages() { return _pages; }
        /// The height of the bar that turns the screens (CRGUIWindowManager::pagingBarHeight); 0: one screen,
        /// or a window whose skin has its arrows elsewhere than in the title.
        int getPagingBar();
        /// The title is as high as that bar and leads back all along, its arrow is drawn by the program: the arrow of
        /// the skins was as small as those that turned the screens.
        bool hasBackTitle();
        /// the arrow of the title; a window with the cross alone has none
        virtual bool hasBackArrow() { return true; }
        /// the skin has its arrows in the title, and the bar stands in for them
        virtual bool hasPagingBar();
        void drawPagingBar( const lvRect & rc );
        int _drawnBar;          // the height of the bar the controls were made with
        /// calculates tap zone [1-9] corresponding to given coordinates
        int getTapZone(int x, int y, CRPropRef props);
    public:
        /// use to override status text
        virtual void setStatusText( lString32 s ) { _statusText = s; }
        /// formats scroll label (like "1 of 2")
        virtual lString32 getScrollLabel( int page, int pages );
        /// calculates minimum scroll size
        virtual lvPoint getMinScrollSize( int page, int pages );
        /// sets scroll label (e.g. "Page $1 of $2" or "$1 / $2")
        virtual void setScrollLabelTemplate( lString32 text ) { _scrollLabel=text; }
        /// returns scroll label (e.g. "$1 of $2")
        virtual lString32 getScrollLabelTemplate() { return _scrollLabel; }
        /// called on system configuration change: screen size and orientation
        virtual void reconfigure( int flags );
        /// sets skin name for window
        virtual void setSkinName( const lString32  & skin );
        /// sets skin name for window, if a skin doesn't exist set name to the baseSkin
        virtual void setSkinName( const lString32  & skin, const lString32 & baseSkin );
        /// returns skin of this window
        CRWindowSkinRef getSkin();
        /// returns skin name for window
        virtual lString32 getSkinName() { return _skinName; }
        /// returns true if command is processed
        virtual bool onCommand( int command, int params = 0 ) { return !_passCommandsToParent; }
        /// returns true if key is processed (by default, let's translate key to command using accelerator table)
        virtual bool onKeyPressed( int key, int flags = 0 );
        virtual bool onTouch( int x, int y, CRGUITouchEventType evType );
        virtual bool onTouchEvent(int x, int y, CRGUITouchEventType evType);
        virtual bool onClientTouch(lvPoint &pt, CRGUITouchEventType evType )
        {
            return false;
        }
        /// calculates title rectangle for window rectangle
        virtual bool getTitleRect( lvRect & rc );
        /// calculates status rectangle for window rectangle
        virtual bool getStatusRect( lvRect & rc );
        /// calculates client rectangle for window rectangle
        virtual bool getClientRect( lvRect & rc );
        /// calculates input box rectangle for window rectangle
        virtual bool getInputRect( lvRect & rc );
        /// calculates scroll rectangle for window rectangle
        virtual bool getScrollRect( lvRect & rc );
        /// set accelerator table for window
        virtual void setAccelerators( CRGUIAcceleratorTableRef table ) { _acceleratorTable = table; }
        /// get window accelerator table
        virtual CRGUIAcceleratorTableRef getAccelerators() { return _acceleratorTable; }
        /// returns window width
        inline int getWidth() { return getRect().width(); }
        /// returns window height
        inline int getHeight() { return getRect().height(); }
        /// sets dirty flag
        virtual void setDirty() { _dirty = true; }
        /// returns true if window is changed but now drawn
        virtual bool isDirty() { return _dirty; }
        /// shows or hides window
        virtual void setVisible( bool visible ) { _visible = visible; setDirty(); }
        virtual bool isVisible() const { return _visible; }
        virtual const lvRect & getRect() { return _rect; }
        virtual void setRect( const lvRect & rc ) { _rect = rc; setDirty(); }
        // The night mode (CRGUIWindowManager::nightMode): such a window is drawn as by day and then
        // inverted whole, so that no skin and no window needs colors of its own for the night.
        virtual void flush()
        {
            const bool dark = darkAtNight() && _wm->nightMode();
            CRRoundCorners corners( *_wm->getScreen()->getCanvas(), getRect(), frameWidth() > 0 ? _wm->windowRadius() : 0 );
            if ( dark || _drawnDark )
                drawWhole();
            draw();
            _dirty = false;
            _drawnDark = dark;
            const lvRect & rc = getRect();
            if ( dark )
                _wm->getScreen()->getCanvas()->InvertRect( rc.left, rc.top, rc.right, rc.bottom );
            if ( corners.isOf( rc ) )   // (a list that has become shorter while it was drawn: at its next drawing)
                corners.draw( frameWidth(), dark ? 0xFFFFFF : 0x000000, isPanel(), dark );
            _wm->windowDrawn( rc );
        }
        /// true for a window that flush() inverts in the night mode; the others follow it themselves
        virtual bool darkAtNight() { return false; }
        virtual bool placeOf( const lString32 & name, lvRect & rc, lString32 & names );
        /// true when a button drawn on the window outside of draw() has to be inverted
        virtual bool buttonsDark() { return darkAtNight() && _wm->nightMode(); }
        /// the next draw() is to draw everything, not only what has changed
        virtual void drawWhole() { }
        /// returns true if window is fullscreen
        virtual bool isFullscreen() { return _fullscreen; }
        /// set fullscreen state for window
        virtual void setFullscreen( bool fullscreen ) { _fullscreen = fullscreen; }
        virtual CRGUIWindowManager * getWindowManager() { return _wm; }
        void addControl(CRGUIControl *control);
        void invalidateControls();
        virtual bool isScrollEnabled(bool down) { return false; }
        CRGUIWindowBase( CRGUIWindowManager * wm )
        : _wm(wm), _visible(true), _fullscreen(true), _dirty(true), _passKeysToParent(false), _passCommandsToParent(false)
        , _page(0), _pages(0), _controlsCreated(false), _sortZorder(true), _selectedControl(0), _drawnDark(false), _drawnBar(0)
        {
            // fullscreen visible by default
            _rect = _wm->getScreen()->getRect();
            //_statusText = "Sample status text";
        }
        virtual ~CRGUIWindowBase() { }
};

class CRGUIControl
{
protected:
    CRGUIWindowBase *_parent;
    lvRect _rect;
    int _zOrder;
public:
    CRGUIControl(CRGUIWindowBase *parent, lvRect rc, int zOrder = 0)
        : _parent(parent), _rect(rc), _zOrder(zOrder) {}
    virtual bool hitTest(lvPoint &pt) { return _rect.isPointInside(pt); }
    virtual bool onTouch(CRGUITouchEventType evType) { return false; }
    virtual bool setSelected(bool selected) { return false; }
    virtual bool isEnabled() const { return true; }
    int getZorder() const { return _zOrder; }
    /// What the control is called for the scripts of the tests (CRGUIWindow::placeOf): the text of a row, "@back", "@next".
    virtual lString32 name() const { return lString32(); }
    /// a row of a list: its number on the screen, from 1
    virtual int row() const { return 0; }
    const lvRect & rect() const { return _rect; }
    virtual ~CRGUIControl() {}
};

/// Base Screen class implementation
class CRGUIScreenBase : public CRGUIScreen
{
    protected:
        int _width;
        int _height;
        lvRect _updateRect;
        LVRef<LVDrawBuf> _canvas;
        LVRef<LVDrawBuf> _front;
        int _fullUpdateInterval;
        int _fullUpdateCounter;
        /// override in ancessor to transfer image to device
        virtual void update( const lvRect & rc, bool full ) = 0;
    public:
        /// fast update feature parameter setting
        virtual void setFullUpdateInterval( int pagesBeforeFullupdate=1 )
        {
            _fullUpdateInterval = pagesBeforeFullupdate;
            if ( _fullUpdateInterval>0 )
                _fullUpdateCounter = _fullUpdateInterval;
        }
        virtual int getFullUpdateInterval()
        {
            return _fullUpdateInterval;
        }
        virtual bool checkFullUpdateCounter()
        {
            if ( _fullUpdateInterval<=0 )
                return false; // always partial update
            if ( _fullUpdateInterval==1 )
                return true;  // always full update
            _fullUpdateCounter--;
            if ( _fullUpdateCounter<=0 ) {
                _fullUpdateCounter = _fullUpdateInterval;
                return true; // full update
            }
            return false; // partial update
        }
        virtual void resetFullUpdateCounter()
        {
            _fullUpdateCounter = _fullUpdateInterval;
        }

        /// creates compatible canvas of specified size
        virtual LVDrawBuf * createCanvas( int dx, int dy )
        {
#if (COLOR_BACKBUFFER==1)
            LVDrawBuf * buf = new LVColorDrawBuf( dx, dy );
#else
            LVDrawBuf * buf = new LVGrayDrawBuf( dx, dy, GRAY_BACKBUFFER_BITS );
#endif
            return buf;
        }
        /// sets new screen size
        virtual bool setSize( int dx, int dy )
        {
            if ( _width!=dx || _height != dy ) {
                _width = dx;
                _height = dy;
                _canvas = LVRef<LVDrawBuf>( createCanvas( dx, dy ) );
                if ( !_front.isNull() )
                    _front = LVRef<LVDrawBuf>( createCanvas( dx, dy ) );
                return true;
            }
            return false;
        }

        /// returns screen width
        virtual int getWidth() { return _width; }
        /// returns screen height
        virtual int getHeight() { return _height; }
        /// return pointer to screen canvas
        virtual LVRef<LVDrawBuf> getCanvas() { return _canvas; }
        /// draw image on screen canvas
        virtual void draw( LVDrawBuf * img, int x = 0, int y = 0)
        {
            img->DrawTo( _canvas.get(), x, y, 0, NULL );
        }
        /// transfers contents of buffer to device, if full==true, redraws whole screen, otherwise only changed area
        virtual void flush( bool full );
        /// invalidates rectangle: add it to bounding box of next partial update
        virtual void invalidateRect( const lvRect & rc )
        {
            _updateRect.extend( rc );
        }
        CRGUIScreenBase( int width, int height, bool doublebuffer  )
        : _width( width ), _height( height ), _canvas(NULL), _front(NULL)
        , _fullUpdateInterval(1)
        , _fullUpdateCounter(1)
        {
            if ( width && height ) {
                _canvas = LVRef<LVDrawBuf>( createCanvas( width, height ) );
                if ( doublebuffer )
                    _front = LVRef<LVDrawBuf>( createCanvas( width, height ) );
            }
        }
        virtual ~CRGUIScreenBase()
        {
        }
};

#ifdef CR_WX_SUPPORT
/// WXWidget support: draw to wxImage
class CRWxScreen : public CRGUIScreenBase
{
    protected:
        wxBitmap _wxbitmap;
        virtual void update( const lvRect & rc, bool full )
        {
            wxImage img;
            int dyy = _canvas->GetHeight();
            int dxx = _canvas->GetWidth();
            int dx = dxx;
            int dy = dyy;
            img.Create(dx, dy, true);
            unsigned char * bits = img.GetData();
            for ( int y=0; y<dy && y<dyy; y++ ) {
                int bpp = _canvas->GetBitsPerPixel();
                if ( bpp==32 ) {
                    const lUInt32* src = (const lUInt32*) _canvas->GetScanLine( y );
                    unsigned char * dst = bits + y*dx*3;
                    for ( int x=0; x<dx && x<dxx; x++ )
                    {
                        lUInt32 c = *src++;
                        *dst++ = (c>>16) & 255;
                        *dst++ = (c>>8) & 255;
                        *dst++ = (c>>0) & 255;
                    }
                } else if ( bpp==2 ) {
                    //
                    static const unsigned char palette[4][3] = {
                        { 0xff, 0xff, 0xff },
                        { 0xaa, 0xaa, 0xaa },
                        { 0x55, 0x55, 0x55 },
                        { 0x00, 0x00, 0x00 },
                    };
                    const lUInt8* src = (const lUInt8*) _canvas->GetScanLine( y );
                    unsigned char * dst = bits + y*dx*3;
                    for ( int x=0; x<dx && x<dxx; x++ )
                    {
                        lUInt32 c = (( src[x>>2] >> ((3-(x&3))<<1) ))&3;
                        *dst++ = palette[c][0];
                        *dst++ = palette[c][1];
                        *dst++ = palette[c][2];
                    }
                } else if ( bpp==1 ) {
                    //
                    static const unsigned char palette[2][3] = {
                        { 0xff, 0xff, 0xff },
                        { 0x00, 0x00, 0x00 },
                    };
                    const lUInt8* src = (const lUInt8*) _canvas->GetScanLine( y );
                    unsigned char * dst = bits + y*dx*3;
                    for ( int x=0; x<dx && x<dxx; x++ )
                    {
                        lUInt32 c = (( src[x>>3] >> ((7-(x&7))) ))&1;
                        *dst++ = palette[c][0];
                        *dst++ = palette[c][1];
                        *dst++ = palette[c][2];
                    }
                }
            }

            // copy to bitmap
            wxBitmap bmp( img );
            _wxbitmap = bmp;
        }
    public:
        CRWxScreen( int width, int height )
        :  CRGUIScreenBase( width, height, true ) { }
        wxBitmap getWxBitmap() { return _wxbitmap; }
};
#endif

/// Window to show LVDocView contents
class CRDocViewWindow : public CRGUIWindowBase
{
    protected:
        LVDocView * _docview;
        virtual void draw();
    public:
        LVDocView * getDocView()
        {
            return _docview;
        }
        CRDocViewWindow( CRGUIWindowManager * wm )
        : CRGUIWindowBase( wm )
        {
            CRLog::trace("CRDocViewWindow()");
            _docview = new LVDocView( wm->getScreen()->getCanvas()->GetBitsPerPixel() );
            CRLog::trace("resizing...");
            _docview->Resize( getWidth(), getHeight() );
            _docview->setPageMargins( lvRect(10, 10, 10, 10) );
            CRLog::trace("CRDocViewWindow() finished");
        }
        virtual ~CRDocViewWindow()
        {
            delete _docview;
            _docview = NULL;
        }

        virtual void setRect( const lvRect & rc );

        /// returns true if command is processed
        virtual bool onCommand( int command, int params );

		/// returns true if window is changed but now drawn
        virtual bool isDirty()
        {
            return _dirty || !_docview->isPageImageReady( 0 );
        }

        virtual bool isScrollEnabled(bool down)
        {
            if (down)
                return _docview->getCurPage() + _docview->getVisiblePageCount() < _docview->getPageCount();
            else
                return _docview->getCurPage() != 0;
        }
};





//===========================================================================================
// MENU SUPPORT

enum CRMenuControlCmd {
    MCMD_CANCEL=500,
    MCMD_OK,
    MCMD_SCROLL_FORWARD,
    MCMD_SCROLL_BACK,
    MCMD_SELECT_0,
    MCMD_SELECT_1,
    MCMD_SELECT_2,
    MCMD_SELECT_3,
    MCMD_SELECT_4,
    MCMD_SELECT_5,
    MCMD_SELECT_6,
    MCMD_SELECT_7,
    MCMD_SELECT_8,
    MCMD_SELECT_9,
    MCMD_SELECT_0_LONG,
    MCMD_SELECT_1_LONG,
    MCMD_SELECT_2_LONG,
    MCMD_SELECT_3_LONG,
    MCMD_SELECT_4_LONG,
    MCMD_SELECT_5_LONG,
    MCMD_SELECT_6_LONG,
    MCMD_SELECT_7_LONG,
    MCMD_SELECT_8_LONG,
    MCMD_SELECT_9_LONG,
    MCMD_SCROLL_FORWARD_LONG,
    MCMD_SCROLL_BACK_LONG,
    MCMD_CLEAR,
    MCMD_NEXT_ITEM,
    MCMD_PREV_ITEM,
    MCMD_NEXT_PAGE,
    MCMD_PREV_PAGE,
    MCMD_SELECT,
    MCMD_SELECT_LONG,
    MCMD_SCROLL_LEFT,
    MCMD_SCROLL_RIGHT,
    MCMD_SCROLL_LEFT_LONG,
    MCMD_SCROLL_RIGHT_LONG
};

enum CRGUICmd {
    GCMD_PASS_TO_PARENT = 550
};

class CRMenu;

/// CRGUI menu item base class
class CRMenuItem
{
    protected:
        CRMenu * _menu;
        int _id;
        lString32 _label;
        LVImageSourceRef _image;
        LVFontRef _defFont;
        lString32 _propValue;
        bool _itemDirty;
        lString32 _imageId;
    public:
        /// id of item
        int getId() { return _id; }
        /// set id of item
        void setId( int id ) { _id = id; }
        /// item label
        lString32 getLabel() { return _label; }
        void setLabel(lString32 label) { _label = label; setItemDirty(); }
        /// item icon
        LVImageSourceRef getItemIcon();
        void setItemIcon(LVImageSourceRef icon) { _image = icon; }
        /// item label font
        virtual LVFontRef getFont() { return _defFont; }
        /// constructor
        CRMenuItem( CRMenu * menu, int id, lString32 label, LVImageSourceRef image, LVFontRef defFont,
                   const lChar32 * propValue=NULL  ) :
            _menu(menu), _id(id), _label(label), _image(image), _defFont(defFont), _propValue(propValue) { }
        /// constructor
        CRMenuItem( CRMenu * menu, int id, const char * label, LVImageSourceRef image, LVFontRef defFont,
                   const lChar32 * propValue=NULL  ) :
            _menu(menu), _id(id), _label(label), _image(image), _defFont(defFont), _propValue(propValue) { }
        CRMenuItem( CRMenu * menu, int id, lString32 label, const char *imageId, LVFontRef defFont,
                   const lChar32 * propValue=NULL  ) :
            _menu(menu), _id(id), _label(label), _image(NULL), _defFont(defFont), _propValue(propValue), _imageId(imageId) { }
        CRMenuItem( CRMenu * menu, int id, const char * label, const char *imageId, LVFontRef defFont,
                   const lChar32 * propValue=NULL  ) :
            _menu(menu), _id(id), _label(label), _image(NULL), _defFont(defFont), _propValue(propValue), _imageId(imageId) { }
        /// measures item size
        virtual lvPoint getItemSize( CRRectSkinRef skin );
        /// draws item
        virtual void Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected );
        virtual int DrawIcon(LVDrawBuf & buf, lvRect & rc, lvRect & bordersRc);
        /// returns true if submenu
        virtual bool isSubmenu() const { return false; }
        /// returns true if main menu
        virtual bool isMainMenu() const { return false; }
        /// called on item selection
        virtual int onSelect() { return 0; }
        virtual ~CRMenuItem() { }
        /// submenu for options dialog support
        virtual lString32 getSubmenuValue() { return lString32::empty_str; }
        /// property value, for options editor support
        virtual lString32 getPropValue() { return _propValue; }
        virtual bool isItemDirty() { return _itemDirty; }
        virtual void setItemDirty() { _itemDirty = true; }
        virtual void onLeave() { CRLog::trace("Menu item %d leave", _id); setItemDirty(); }
        virtual void onEnter() { CRLog::trace("Menu item %d enter", _id); setItemDirty(); }
};

/// CRGUI menu base class
class CRMenu : public CRGUIWindowBase, public CRMenuItem {
    protected:
        LVPtrVector<CRMenuItem> _items;
        CRPropRef _props;
        lString32 _propName;
        LVFontRef _valueFont;
        int _topItem;
        int _pageItems;
        int _helpHeight;
        int _cmdToHighlight;
        int _selectedItem;
        bool _pageUpdate;
        bool _panel;            // a window over the page, see setPanel()
        bool _panelFit;
        bool _toPage;           // setPanel() was called, also where the screen is too small for a window
        bool _besideDown;       // a finger went down beside the window
        lvPoint _beside;
        int _unfitItems;        // the rows of a screen as the menu and its skin want them, before fitRows() and fitPanel()
        lvPoint _swipeStart;
        bool _swipeStarted;
        /// A horizontal swipe turns the screens of the list. True when the touch was one: the row under the
        /// finger is not chosen then.
        bool swipeTouch( int x, int y, CRGUITouchEventType evType );
        virtual int frameWidth();
        virtual int scrollPages() { return _pageItems > 0 ? getPageCount() : 1; }
        /// the rectangle of a menu that takes the whole screen, or the window over the page it belongs to
        lvRect getMenuRect();
        /// The row drawn with the mark of the skin, -1: none. The value that is set, in a list of values, wherever a
        /// finger was put. (A reader without a touch screen has a bar beside the row its keys stand on instead.)
        virtual int markedRow() { return hasCursor() ? -1 : getSelectedItemIndex(); }
        /// a window over the page with few rows is as high as they need
        virtual void fitPanel();
        /// the row the keys stand on goes with the screen turned
        void cursorToPage();
        /// Fewer rows a screen when they would be too low for a label and the value under it: in a window over
        /// the page, and in a menu with values beside the bar that turns the screens.
        virtual void fitRows();
        CRMenuSkinRef _skin;// = _wm->getSkin()->getMenuSkin( path.c_str() );
        // override for CRGUIWindow method
        virtual void draw();
        virtual void Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected );
        //virtual void Draw( LVDrawBuf & buf, int x, int y );
        virtual bool onItemSelect(int command, int params = 0 );
        int getLastOnPage();
        void doCloseMenu(int command, bool highlight = false, int param = 0);
        // The cursor moves to the same row of the page a menu is turned to. Without a cursor, in a list of the values
        // of a setting, the selected row stays where it is, so that the mark of the current value is seen on its own
        // page only.
        bool cursorFollowsPage() { return hasCursor() || getSelectedItemIndex() < 0; }
        static bool s_keysOnly;
    public:
        /// A reader without a touch screen: its texts speak of keys, and what a finger does elsewhere has a key.
        static bool keysOnly() { return s_keysOnly; }
        static void setKeysOnly( bool keysOnly ) { s_keysOnly = keysOnly; }
        /// The keys go from row to row and from button to button, and what they stand on is marked. Another question
        /// than keysOnly(), though the answer is the same today: a reader with a touch screen and a joystick would have
        /// a cursor too, and only this line would change.
        static bool hasCursor() { return s_keysOnly; }
        /// The menu and its submenus are a window over the page (CRGUIWindowManager::getPanelRect), not the
        /// whole screen. The page takes no touches until the menu is closed. fit: a menu of few rows is as
        /// high as they need. Before the rows are counted (OpdsMenu::setupRows).
        void setPanel( bool fit );
        virtual bool isPanel() { return getRootMenu()->_panel; }
        virtual bool leavesToPage() { return getRootMenu()->_toPage; }
        virtual bool onTouch( int x, int y, CRGUITouchEventType evType );
        virtual bool onTouchEvent( int x, int y, CRGUITouchEventType evType );
        virtual void highlightCommandItem( int cmd );
        /// returns index of selected item, -1 if no item selected
        virtual int getSelectedItemIndex();
        virtual int getDefaultSelectionIndex() {
#ifdef CR_POCKETBOOK
            if ( ( getProps().isNull() || hasCursor() ) && getItems().length() > 0 )
                return 0;
#endif
            return -1;
        }
        virtual void activated();
        virtual void drawClient();
        virtual int getScrollHeight();
        CRMenuSkinRef getSkin();
        CRMenu( CRGUIWindowManager * wm, CRMenu * parentMenu, int id, lString32 label, LVImageSourceRef image,
               LVFontRef defFont, LVFontRef valueFont, CRPropRef props=CRPropRef(), const char * propName=NULL,
               int pageItems=8 ) :
            CRGUIWindowBase( wm ), CRMenuItem( parentMenu, id, label, image, defFont ), _props(props),
                _propName(Utf8ToUnicode(lString8(propName))), _valueFont(valueFont), _topItem(0),
                _pageItems(pageItems), _cmdToHighlight(-1), _selectedItem(-1), _pageUpdate(true), _panel(false), _panelFit(false), _toPage(false), _besideDown(false), _unfitItems(0), _swipeStarted(false)
                    { _fullscreen = false; _helpHeight=0; }
        CRMenu( CRGUIWindowManager * wm, CRMenu * parentMenu, int id, const char * label,
               LVImageSourceRef image, LVFontRef defFont, LVFontRef valueFont, CRPropRef props=CRPropRef(),
               const char * propName=NULL, int pageItems=8 ) :
            CRGUIWindowBase( wm ), CRMenuItem( parentMenu, id, label, image, defFont ), _props(props),
                _propName(Utf8ToUnicode(lString8(propName))), _valueFont(valueFont), _topItem(0),
                _pageItems(pageItems), _cmdToHighlight(-1), _selectedItem(-1), _pageUpdate(true), _panel(false), _panelFit(false), _toPage(false), _besideDown(false), _unfitItems(0), _swipeStarted(false)
                    { _fullscreen = false; _helpHeight=0; }
        CRMenu( CRGUIWindowManager * wm, CRMenu * parentMenu, int id, const char * label,
               const char *imageId, LVFontRef defFont, LVFontRef valueFont, CRPropRef props=CRPropRef(),
               const char * propName=NULL, int pageItems=8 ) :
            CRGUIWindowBase( wm ), CRMenuItem( parentMenu, id, label, imageId, defFont ), _props(props),
                _propName(Utf8ToUnicode(lString8(propName))), _valueFont(valueFont), _topItem(0),
                _pageItems(pageItems), _cmdToHighlight(-1), _selectedItem(-1), _pageUpdate(true), _panel(false), _panelFit(false), _toPage(false), _besideDown(false), _unfitItems(0), _swipeStarted(false)
                    { _fullscreen = false; _helpHeight=0; }
        CRMenu( CRGUIWindowManager * wm, CRMenu * parentMenu, int id, lString32 label,
               const char *imageId, LVFontRef defFont, LVFontRef valueFont, CRPropRef props=CRPropRef(),
               const char * propName=NULL, int pageItems=8 ) :
            CRGUIWindowBase( wm ), CRMenuItem( parentMenu, id, label, imageId, defFont ), _props(props),
                _propName(Utf8ToUnicode(lString8(propName))), _valueFont(valueFont), _topItem(0),
                _pageItems(pageItems), _cmdToHighlight(-1), _selectedItem(-1), _pageUpdate(true), _panel(false), _panelFit(false), _toPage(false), _besideDown(false), _unfitItems(0), _swipeStarted(false)
                    { _fullscreen = false; _helpHeight=0; }
        virtual bool isSubmenu() const { return true; }
        virtual bool isMainMenu() const { return ( _menu==NULL ); }
        LVPtrVector<CRMenuItem> & getItems() { return _items; }
        CRPropRef getProps() const { return _props; }
        lString32 getPropName() const { return _propName; }
        LVFontRef getValueFont() const { return _valueFont; }
        void setValueFont( LVFontRef font ) { _valueFont = font; }
        void addItem( CRMenuItem * item ) { _items.add( item ); }
        CRMenuItem * findItem( int id ) {
            for ( int i=0; i<_items.length(); i++ )
                if ( _items[i]->getId()==id )
                    return _items[i];
            return NULL;
        }
        CRMenu * findSubmenu( int id ) {
            for ( int i=0; i<_items.length(); i++ )
                if ( _items[i]->getId()==id && _items[i]->isSubmenu() )
                    return (CRMenu*)_items[i];
            return NULL;
        }
        /// called on system configuration change: screen size and orientation
        virtual void reconfigure( int flags );
        virtual int getPageCount();
        /// returns true if current page is changed
        virtual bool setCurPage( int nPage );
        /// turns the menu to the page of the item with this id and selects the item
        void showItem( int id );
        /// the menu that has the item with this id: this one, or a submenu of it; NULL when none
        CRMenu * findMenuOfItem( int id );
        /// the top level menu this one is a submenu of (the menu itself when it has no parent)
        CRMenu * getRootMenu();
        virtual void setCurItem(int nItem);
        virtual int getCurPage( );
        virtual int getTopItem();
        virtual lString32 getSubmenuValue();
        virtual void toggleSubmenuValue();
        virtual int getItemHeight();
        virtual lvPoint getMaxItemSize();
        virtual lvPoint getItemSize();
        virtual lvPoint getSize();
        virtual ~CRMenu() { }
        // CRGUIWindow
        virtual const lvRect & getRect();
        /// overriden to disable passing key to parent windows
        virtual bool onKeyPressed( int key, int flags );
        /// returns true if command is processed
        virtual bool onCommand( int command, int params = 0 );
        /// closes menu and its submenus, posts command
        virtual void closeMenu( int command, int params = 0 );
        /// closes top level menu and its submenus, posts command
        virtual void closeAllMenu( int command, int params = 0 );
        /// closes menu and its submenus
        virtual void destroyMenu();
        virtual void covered() { _pageUpdate = true; }
        virtual bool darkAtNight() { return true; }
        virtual void drawWhole() { _pageUpdate = true; }
        virtual bool isOwnedByParent() const { return _menu != NULL; }
        virtual void reactivated() { _pageUpdate = true; }
        virtual bool isScrollEnabled(bool downScroll)
        {
            if (downScroll)
                return (_topItem + _pageItems < (int)_items.length());
            return (_topItem > 0);
        }
        LVImageSourceRef getImage(lString32 imageId) { return getImage( imageId.c_str()); }
        LVImageSourceRef getImage(const lChar32 * imageId);
};

class CRToolBar;

class CRToolButton
{
public:
    CRToolButton(CRToolBar *toolbar, int id, lString32 label, int command, int param = 0,
                 int paramLong=-1, int commandLong=DCMD_BUTTON_PRESSED_LONG) :
        m_toolbar(toolbar), m_id(id), m_command(command), m_param(param),
        m_commandLong(commandLong), m_paramLong(paramLong),
        m_label(label), m_enabled(true) {}
    virtual ~CRToolButton() { }
    bool isEnabled() { return m_enabled; }
    bool setEnabled(bool value) { m_enabled = value; return true; }
    inline int getCommand(bool longPress=false)
    {
        if (longPress)
            return m_commandLong;
        return m_command;
    }
    inline int getParam(bool longPress=false)
    {
        if (longPress)
            return m_paramLong;
        return m_param;
    }
    inline int getId() { return m_id; }
private:
    CRToolBar *m_toolbar;
    int m_id;
    int m_command;
    int m_param;
    int m_commandLong;
    int m_paramLong;
    lString32 m_label;
    LVImageSourceRef m_image;
    bool m_enabled;
};

class CRToolBar
{
public:
    CRToolBar(CRGUIWindowBase *window, lString32 id, CRToolBarSkinRef tbskin, bool active = true);
    virtual ~CRToolBar() { }
    void addButton( CRToolButton * button )
    {
        m_buttons.add( button );
    }
    virtual bool init(lString32 id);
    virtual void initDefault() {}
    void init()
    {
        m_buttons.clear();
        if ( !init(m_id) )
            initDefault();
    }
    LVPtrVector<CRToolButton> & getButtons() { return m_buttons; }
    bool selectFirstButton();
    bool selectLastButton();
    bool selectNextButton(bool wrapAround = true);
    bool selectPrevButton(bool wrapAround = true);
    bool selectButton(int index);
    bool isEnabled(int index);
    bool setEnabled(int index, bool value);
    bool isActive() { return m_active; }
    bool setActive( bool value );
    inline int getButtonsCount() { return m_buttons.length(); }
    int getCurrentButtonIndex();
    CRToolButton * getCurrentButton();
    bool getRect( lvRect & rc );
    bool getRect( lvRect & rc, const lvRect & baseRect )
    {
        if ( !_tbSkin.isNull() )
            return _tbSkin->getRect( rc, baseRect );
        return false;
    }
    void draw( LVDrawBuf & buf, const lvRect & rc)
    {
        draw( _tbSkin, buf, rc );
    }
    void draw()
    {
        lvRect rc;

        if ( getRect(rc) ) {
            LVDrawBuf & buf = *m_window->getWindowManager()->getScreen()->getCanvas();
            draw( _tbSkin, buf, rc );
        }
    }
    void setSkin(CRToolBarSkinRef tbskin)
    {
        _tbSkin = tbskin;
        _controlsCreated = false;
        m_window->reconfigure(0);
        init();
    }
    void draw(CRToolBarSkinRef tbskin, LVDrawBuf & buf, const lvRect & rect);
    void controlRemoved()
    {
        _controlsCreated = false;
    }
    /// returns index of button having specified command and param properties
    int findButton(int command, int param);
protected:
    LVPtrVector<CRToolButton> m_buttons;
private:
    bool selectButton(int from, int delta);

    CRGUIWindowBase *m_window;
    int m_currentButton;
    bool m_active;
    bool _controlsCreated;
    lString32 m_id;
    CRToolBarSkinRef _tbSkin;
};

class CRMenuItemControl : public CRGUIControl
{
private:
    int _id;
public:
    CRMenuItemControl(CRMenu *parent, lvRect rc, int id) : CRGUIControl(parent, rc, 2), _id(id) {}
    virtual int row() const { return _id + 1; }
    virtual lString32 name() const
    {
        CRMenu * menu = (CRMenu *)_parent;
        const int at = menu->getTopItem() + _id;
        return at < menu->getItems().length() ? menu->getItems()[at]->getLabel() : lString32();
    }
    virtual bool onTouch(CRGUITouchEventType evType)
    {
        if (CRTOUCH_UP == evType) {
            _parent->getWindowManager()->postCommand(MCMD_SELECT, 0);
        } else if (CRTOUCH_DOWN_LONG == evType) {
            _parent->getWindowManager()->postCommand(MCMD_SELECT_LONG, 0);
        }
        return false;
    }

    virtual bool setSelected(bool selected)
    {
        if (selected) {
            ((CRMenu *) _parent)->setCurItem(((CRMenu *) _parent)->getTopItem() + _id);
            return _parent->isDirty();
        }
        return false;
    }
};

class CRCommandControl : public CRGUIControl
{
protected:
    int _command;
    int _param;
public:
    CRCommandControl(CRGUIWindowBase *parent, lvRect rc, int cmd, int param) : CRGUIControl(parent, rc, 1),
        _command(cmd), _param(param) {}
    virtual bool onTouch(CRGUITouchEventType evType)
    {
        if (CRTOUCH_UP == evType || CRTOUCH_DOWN_LONG == evType) {
            _parent->getWindowManager()->postCommand(_command, _param);
            if (CRTOUCH_UP == evType)
                return setSelected(CRTOUCH_DOWN_LONG == evType);
        }
        return false;
    }
    virtual bool setSelected(bool selected)
    {
        return false;
    }
};

enum CRGuiButtons {
    BTN_CLOSE = -1,
    BTN_SCROLL_DOWN = -2,
    BTN_SCROLL_UP = -3
};

class CRButtonControl : public CRGUIControl
{
protected:
    CRButtonSkinRef _btnSkin;
    bool _selected;
    int  _command;
    int  _param;
    int  _commandLong;
    int  _paramLong;
    int _btnId;
public:
    CRButtonControl(CRGUIWindowBase *parent, lvRect rc, CRButtonSkinRef skin, int id, int command, int param = -1,
                    int paramLong = -1, int commandLong = DCMD_BUTTON_PRESSED_LONG)
        : CRGUIControl(parent, rc, 2),
        _btnSkin(skin), _selected(false), _command(command), _param(param),
        _commandLong(commandLong), _paramLong(paramLong), _btnId(id) {}
    virtual bool onTouch(CRGUITouchEventType evType)
    {
        switch (evType) {
        case CRTOUCH_UP:
            if ( _command == DCMD_BUTTON_PRESSED && _param==-1 )
                _parent->getWindowManager()->postCommand(_command, _btnId);
            else
                _parent->getWindowManager()->postCommand(_command, _param);
            return setSelected(false);
        case CRTOUCH_DOWN_LONG:
            if ( _commandLong == DCMD_BUTTON_PRESSED_LONG && _paramLong==-1 )
                _parent->getWindowManager()->postCommand(DCMD_BUTTON_PRESSED_LONG, _btnId);
            else
                _parent->getWindowManager()->postCommand(_commandLong, _paramLong);
            // fallthrough - return false;
        default:
            ;
        }
        return false;
    }
    virtual bool setSelected(bool selected)
    {
        if (selected != _selected) {
            LVDrawBuf & buf = *_parent->getWindowManager()->getScreen()->getCanvas();
            int flags = selected ? CRButtonSkin::ENABLED|CRButtonSkin::PRESSED : CRButtonSkin::ENABLED;
            _btnSkin->drawButton(buf, _rect, flags);
            if ( _parent->buttonsDark() )
                buf.InvertRect( _rect.left, _rect.top, _rect.right, _rect.bottom );
            return true;
        }
        return false;
    }
};

class CRScrollButtonControl : public CRButtonControl
{
protected:
    bool _down;
public:
    CRScrollButtonControl(CRGUIWindowBase *parent, lvRect rc, CRButtonSkinRef skin, bool down) :
        CRButtonControl(parent, rc, skin, down ? BTN_SCROLL_DOWN : BTN_SCROLL_UP, DCMD_BUTTON_PRESSED),
        _down(down) {}
    virtual bool isEnabled() const { return _parent->isScrollEnabled(_down); }
};

/// A part of the bar that turns the screens (CRGUIWindowBase::drawPagingBar): it has no picture of a skin.
class CRPagingControl : public CRScrollButtonControl
{
    bool _next;
public:
    CRPagingControl(CRGUIWindowBase *parent, lvRect rc, bool down) : CRScrollButtonControl(parent, rc, CRButtonSkinRef(), down), _next(down) {}
    virtual lString32 name() const { return lString32(_next ? U"@next" : U"@prev"); }
    virtual bool setSelected(bool selected) { CR_UNUSED(selected); return false; }
};

/// the title of a window (CRGUIWindowBase::hasBackTitle)
class CRBackControl : public CRButtonControl
{
public:
    CRBackControl(CRGUIWindowBase *parent, lvRect rc) : CRButtonControl(parent, rc, CRButtonSkinRef(), BTN_CLOSE, DCMD_BUTTON_PRESSED) {}
    virtual lString32 name() const { return lString32(U"@back"); }
    virtual bool setSelected(bool selected) { CR_UNUSED(selected); return false; }
};

/// the cross of the title (CRGUIWindowManager::leaveToPage)
class CRLeaveControl : public CRGUIControl
{
public:
    CRLeaveControl(CRGUIWindowBase *parent, lvRect rc) : CRGUIControl(parent, rc, 3) {}
    virtual lString32 name() const { return lString32(U"@close"); }
    virtual bool onTouch(CRGUITouchEventType evType)
    {
        if (CRTOUCH_UP == evType)
            _parent->getWindowManager()->askToLeave();
        return false;
    }
};

class CRToolBarControl : public CRGUIControl
{
protected:
    int m_touchIndex;
    LVPtrVector<CRButtonControl> m_buttons;
public:
    CRToolBarControl(CRGUIWindowBase *parent, CRToolBar *toolbar, lvRect rc) : CRGUIControl(parent, rc, 3),
        m_toolbar(toolbar) {}
    void addButton( CRButtonControl * button );
    virtual bool hitTest(lvPoint &pt);
    virtual bool onTouch(CRGUITouchEventType evType);
    virtual bool setSelected(bool selected);
    virtual ~CRToolBarControl()
    {
        m_toolbar->controlRemoved();
    }
private:
    CRToolBar *m_toolbar;
};

class CRClientControl : public CRGUIControl
{
protected:
    lvPoint _touchPt;
public:
    CRClientControl(CRGUIWindowBase *parent, lvRect rc) : CRGUIControl(parent, rc) {}
    virtual bool hitTest(lvPoint &pt)
    {
        _touchPt = pt;
        return CRGUIControl::hitTest(pt);
    }
    virtual bool onTouch(CRGUITouchEventType evType)
    {
        return _parent->onClientTouch(_touchPt, evType);
    }
};

/// The settings and the menus are left for the page at once (CRGUIWindowManager::leaveToPage).
class CRGUILeaveEvent : public CRGUIEvent
{
public:
    CRGUILeaveEvent() : CRGUIEvent( CREV_LEAVE ) { }
    virtual bool handle( CRGUIWindow * window ) { CR_UNUSED(window); return false; }
    virtual bool handle( CRGUIWindowManager * wm ) { wm->leaveToPage(); return true; }
};

class CRGUIUpdateEvent : public CRGUIEvent
{
public:
    CRGUIUpdateEvent( bool fullScreen=false )
    : CRGUIEvent( CREV_UPDATE )
    {
        _param1 = fullScreen ? 1 : 0;
    }
    virtual bool handle( CRGUIWindow * window )
    {
        return false;
    }
    virtual bool handle( CRGUIWindowManager * wm )
    {
        wm->update( _param1!=0, false );
        return true;
    }
};

class CRGUIResizeEvent : public CRGUIEvent
{
    cr_rotate_angle_t _angle;
public:
    CRGUIResizeEvent( int dx, int dy, cr_rotate_angle_t angle )
    : CRGUIEvent( CREV_RESIZE )
    {
        _param1 = dx;
        _param2 = dy;
        _angle = angle;
    }
    virtual bool handle( CRGUIWindow * window )
    {
        return false;
    }
    virtual bool handle( CRGUIWindowManager * wm )
    {
        wm->reconfigure(_param1, _param2, _angle);
        return true;
    }
};

class CRGUIKeyDownEvent : public CRGUIEvent
{
public:
    virtual bool isForVisibleOnly() { return true; }
    virtual bool isForModalOnly() { return true; }
    CRGUIKeyDownEvent( int key, int params )
    : CRGUIEvent( CREV_KEYDOWN )
    {
        _param1 = key;
        _param2 = params;
    }
    virtual bool handle( CRGUIWindow * window );
    virtual bool handle( CRGUIWindowManager * wm ) { return false; }
};

class CRGUICommandEvent : public CRGUIEvent
{
public:
    CRGUICommandEvent( int cmd, int params )
    : CRGUIEvent( CREV_COMMAND )
    {
        _param1 = cmd;
        _param2 = params;
    }
    virtual bool handle( CRGUIWindow * window );
    virtual bool handle( CRGUIWindowManager * wm ) { return false; }
    virtual bool isForModalOnly() { return false; }
    virtual bool isForVisibleOnly() { return true; }
};

class CRGUITouchEvent : public CRGUIEvent
{
    CRGUITouchEventType _type;
public:
    CRGUITouchEvent( int x, int y, CRGUITouchEventType evType )
        : CRGUIEvent( CREV_TOUCH )
    {
        _param1 = x;
        _param2 = y;
        _type = evType;
    }
    virtual bool handle( CRGUIWindow * window );
    virtual bool handle( CRGUIWindowManager * wm ) { return false; }
    virtual bool isForVisibleOnly() { return true; }
};

#endif// CR_GUI_INCLUDED
