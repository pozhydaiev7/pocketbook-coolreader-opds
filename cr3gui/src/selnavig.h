//
// C++ Interface: selection navigation dialog
//
// Description:
//
//
// Author: Vadim Lopatin <vadim.lopatin@coolreader.org>, (C) 2008
//
// Copyright: See COPYING file that comes with this distribution
//
// selnavig.h

#ifndef SELNAVIG_H_INCLUDED
#define SELNAVIG_H_INCLUDED

#include "bgfit.h"
#if CR_POCKETBOOK==1
#include <vector>
#include "pb_searchlist.h"
#include "pb_panelcursor.h"
#endif

class CRSelNavigationDialog : public BackgroundFitWindow
{
protected:
    CRViewDialog * _mainwin;
    lString32 _pattern;
    void moveBy( int delta );
#if CR_POCKETBOOK==1
    // The panel of the search over the page: close, the text looked for (a tap types another),
    // the place before, the next one, the list of all places. The window had no height and
    // nothing on the screen told that a search was on, or how to go on with it by touch.
    std::vector<PbFoundPlace> _places;
    bool _placesMore;
    bool _placesMade;
    // the layout the places were found in: their pages are pages of it (a turn of the screen
    // lays the book out anew, and the list is made again)
    int _placesPages, _placesWidth;
    lvPoint _touchStart;
    bool _touchStarted;
    PbPanelCursor _cursor;
    void press( int button );
    void panelRects( lvRect & panel, std::vector<lvRect> & buttons );
    void showList();
    bool redraw();
    virtual void draw();
public:
    virtual bool onTouch( int x, int y, CRGUITouchEventType evType );
#endif
public:
    CRSelNavigationDialog(  CRGUIWindowManager * wm, CRViewDialog * mainwin, lString32 pattern );

    /// returns true if command is processed
    virtual bool onCommand( int command, int params );
};

#endif
