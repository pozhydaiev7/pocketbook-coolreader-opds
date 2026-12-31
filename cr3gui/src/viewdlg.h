//
// C++ Interface: document view dialog
//
// Description:
//
//
// Author: Vadim Lopatin <vadim.lopatin@coolreader.org>, (C) 2008
//
// Copyright: See COPYING file that comes with this distribution
//

#ifndef VIEWDLG_H_INCLUDED
#define VIEWDLG_H_INCLUDED

#include <crgui.h>
//#ifdef WITH_DICT
#include "dictdlg.h"
#include "sdk_compatibility.h"
//#endif



class CRViewDialog : public  CRDocViewWindow {
protected:
    lString8 _text;
    LVStreamRef _stream;
    bool _showScroll;
    bool _showFrame;
    int _lastNavigationDirection;
    lString32 _searchPattern;
    // where the finger went down on the page, to tell a swipe from a tap
    lvPoint _touchStart;
    bool _touchStarted;
	static LVRef<CRDictionary> _dict;
    virtual void draw( int pageOffset );
    virtual void draw();
    // a text in a frame; without the frame it is the book, which has the colors of the page
    virtual bool darkAtNight() { return _showFrame; }
    // (the page of the book turns by taps, it has no bar)
    virtual int scrollPages() { return _showFrame ? _pages : 1; }
public:

    int getLastNavigationDirection() { return _lastNavigationDirection; }
    void unsetLastNavigationDirection() { _lastNavigationDirection=0; }

    void prepareNextPageImage( int offset );

    void showWaitIcon() { /* _wm->showWaitIcon( lString32("cr3_wait_icon.png") );*/ }
    CRGUIAcceleratorTableRef getMenuAccelerators()
    {
        return  _wm->getAccTables().get("menu");
    }
    CRGUIAcceleratorTableRef getDialogAccelerators()
    {
        return  _wm->getAccTables().get("dialog");
    }

    void showGoToPageDialog();

    void showGoToPercentDialog();

    bool showLinksDialog(bool backPreffered = false);
    /// returns true if dictionaries found, shows warning window otherwise
    bool hasDictionaries();

    void showSearchDialog();

	void showDictWithVKeyboard();

    bool findText( lString32 pattern, int origin, int direction );

    int findPagesText( lString32 pattern, int origin, int direction );

	bool findInDictionary( lString32 pattern );

    void showKeymapDialog();

    /// The contents of the text of this window (the sections of the manual) as the touch list
    /// of the book contents; a chapter chosen there is a page of this window. False when the
    /// text has fewer than two entries or the device has no such list.
    bool showContentsList();

    /// adds XML and FictionBook tags for utf8 fb2 document
    static lString8 makeFb2Xml( const lString8 & body );
    virtual void setRect( const lvRect & rc );
    CRViewDialog(CRGUIWindowManager * wm, lString32 title, lString8 text, lvRect rect, bool showScroll, bool showFrame );

    virtual bool onCommand( int command, int params = 0 );
    /// a tap or a swipe on the page turns it
    virtual bool onClientTouch( lvPoint &pt, CRGUITouchEventType evType );
};

const char * getCommandName( int command, int param );
const char * getKeyName( int keyCode, int option );

#endif
