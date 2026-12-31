//
// C++ Implementation: selection navigation dialog
//
// Description:
//      Shows keyboard, and allows to input text string
//
// Author: Vadim Lopatin <vadim.lopatin@coolreader.org>, (C) 2009
//
// Copyright: See COPYING file that comes with this distribution
//
// selnavig.cpp

#include "selnavig.h"
#if CR_POCKETBOOK==1
#include "cr3pocketbook.h"
#include "opdsmenu.h"
#include "pb_findpage.h"
#include "pb_panel.h"
#include "pb_uitext.h"

using namespace opdsui;

namespace {
enum { FIND_CLOSE = 0, FIND_TEXT, FIND_PREV, FIND_NEXT, FIND_LIST, FIND_COUNT };
}

void CRSelNavigationDialog::panelRects( lvRect & panel, std::vector<lvRect> & buttons )
{
    const lvRect screen = _wm->getScreen()->getRect();
    const int bh = screen.height() / 14;
    // at the bottom; at the top when a place found on this page would lie under it
    bool top = false;
    LVDocView * view = _mainwin->getDocView();
    ldomMarkedRangeList * ranges = view->getMarkedRanges();
    // (the point of a place is the top of its line: a line and a half of room above the panel)
    const int line = view->getFontSize() * 3 / 2;
    for ( int i = 0; ranges != NULL && i < ranges->length(); i++ ) {
        lvPoint pt = ranges->get(i)->end;
        if ( view->docToWindowPoint( pt ) && pt.y > screen.bottom - bh - line )
            top = true;
    }
    panel = screen;
    if ( top )
        panel.bottom = panel.top + bh;
    else
        panel.top = panel.bottom - bh;
    // in eighths of the width: close 1, the text 3, back 1, on 1, the list 2
    static const int parts[FIND_COUNT + 1] = { 0, 1, 4, 5, 6, 8 };
    buttons.clear();
    for ( int i = 0; i < FIND_COUNT; i++ ) {
        lvRect rc = panel;
        rc.left = panel.left + panel.width() * parts[i] / 8;
        rc.right = panel.left + panel.width() * parts[i + 1] / 8;
        buttons.push_back( rc );
    }
}

void CRSelNavigationDialog::draw()
{
    // the page with the places found on it, then the panel over it
    _mainwin->setDirty();
    _mainwin->flush();
    LVDrawBuf * canvas = _wm->getScreen()->getCanvas().get();
    lvRect panel;
    std::vector<lvRect> buttons;
    panelRects( panel, buttons );
    LVFontRef font = pbPanelFont( panel.height() * 2 / 5 );
    for ( int i = 0; i < FIND_COUNT; i++ ) {
        const lvRect & rc = buttons[i];
        pbPanelFrame( canvas, rc );
        switch ( i ) {
        case FIND_CLOSE: pbPanelPicture( canvas, rc, PIC_NONE ); break;
        case FIND_PREV: pbPanelPicture( canvas, rc, PIC_PREV ); break;
        case FIND_NEXT: pbPanelPicture( canvas, rc, PIC_NEXT ); break;
        case FIND_LIST: pbPanelList( canvas, rc, font, tr("List") ); break;
        default:
            pbPanelField( canvas, rc, font, _pattern );
            break;
        }
    }
    pbPanelKey( canvas, buttons[_key] );
    // (the window has no height of its own, see the constructor: the panel is inverted here)
    if ( pbNightMode() )
        canvas->InvertRect( panel.left, panel.top, panel.right, panel.bottom );
}

bool CRSelNavigationDialog::redraw()
{
    // a touch posts no event by itself, and the window manager draws after an event it has handled
    setDirty();
    _wm->postEvent( new CRGUIUpdateEvent(false) );
    return true;
}

void CRSelNavigationDialog::press( int button )
{
    // (closing deletes this window: the window manager is taken before)
    CRGUIWindowManager * wm = _wm;
    switch ( button ) {
    case FIND_CLOSE:
        onCommand( MCMD_CANCEL, 0 );
        wm->postEvent( new CRGUIUpdateEvent(false) );
        break;
    case FIND_TEXT:
        // another text: the search is left and its keyboard opened
        onCommand( MCMD_CANCEL, 0 );
        wm->postCommand( MCMD_SEARCH, 0 );
        break;
    case FIND_PREV: moveBy( -1 ); redraw(); break;
    case FIND_NEXT: moveBy( 1 ); redraw(); break;
    default:
        showList();
        wm->postEvent( new CRGUIUpdateEvent(false) );
        break;
    }
}

void CRSelNavigationDialog::showList()
{
    LVDocView * view = _mainwin->getDocView();
    const int width = _wm->getScreen()->getWidth();
    if ( !_placesMade || _placesPages != view->getPageCount() || _placesWidth != width ) {
        pbFindAllPlaces( view, _pattern, _places, _placesMore );
        _placesMade = true;
        _placesPages = view->getPageCount();
        _placesWidth = width;
    }
    lvRect rc = _wm->getScreen()->getRect();
    lString32 caption = tr("Found") + U": " + lString32::itoa( (int)_places.size() );
    if ( _placesMore )
        caption << U"+";
    OpdsMenu * menu = new OpdsMenu( _wm, caption, rc, false );
    menu->setupRows( true );
    menu->setCloseCommand( PB_SEARCHLIST_CMD_CLOSE );
    const int current = view->getCurPage();
    int first = -1;
    for ( size_t i = 0; i < _places.size(); i++ ) {
        const PbFoundPlace & place = _places[i];
        OpdsItem * item = new OpdsItem( menu, PB_SEARCHLIST_CMD_ITEM + (int)i, place.text,
                                        view->getCurrentChapterName( place.page ) );
        item->aside = lString32::itoa( place.page + 1 );
        // the places of the page shown are marked, and the list opens on their screen
        item->mark = place.page == current;
        if ( item->mark && first < 0 )
            first = (int)i;
        menu->addItem( item );
    }
    if ( _placesMore )
        menu->addItem( new OpdsItem( menu, PB_SEARCHLIST_CMD_CLOSE,
                                     tr("The first 500 places are shown"), lString32::empty_str ) );
    const int rows = menu->rowsFor( menu->getItems().length() );
    if ( first >= 0 && rows > 0 )
        menu->setFirstRow( first % rows );
    activate( _wm, menu, first > 0 && rows > 0 ? first / rows : 0 );
}

bool CRSelNavigationDialog::onTouch( int x, int y, CRGUITouchEventType evType )
{
    if ( evType == CRTOUCH_DOWN ) {
        _touchStart = lvPoint( x, y );
        _touchStarted = true;
        return true;
    }
    if ( evType != CRTOUCH_UP || !_touchStarted )
        return true;
    _touchStarted = false;
    lvRect panel;
    std::vector<lvRect> buttons;
    panelRects( panel, buttons );
    const int dx = x - _touchStart.x, dy = y - _touchStart.y;
    const bool tap = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) < _wm->getScreen()->getWidth() / 40;
    if ( tap && panel.isPointInside( lvPoint(x, y) ) ) {
        for ( int i = 0; i < FIND_COUNT; i++ )
            if ( buttons[i].isPointInside( lvPoint(x, y) ) ) {
                press( i );
                break;
            }
        return true;
    }
    // On the page: a tap on its right half or a swipe to the left goes to the next place, the
    // left half or a swipe to the right to the one before (the search holds the page until it
    // is closed, as it did; the keys of the page turn do the same).
    if ( tap )
        moveBy( x >= _wm->getScreen()->getWidth() / 2 ? 1 : -1 );
    else if ( (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) )
        moveBy( dx < 0 ? 1 : -1 );
    else
        return true;
    return redraw();
}
#endif

void CRSelNavigationDialog::moveBy( int delta )
{
#if CR_POCKETBOOK==1
    int pageIndex = -1;
    if ( delta==1 ) {
        // forward
        pageIndex = _mainwin->findPagesText(_pattern, 1, 1);
        if (pageIndex == -1)
            pageIndex = _mainwin->findPagesText(_pattern, -1, 1);
    } else if ( delta==-1 ) {
        // backward
        pageIndex = _mainwin->findPagesText(_pattern, 1, -1);
        if (pageIndex == -1)
            pageIndex = _mainwin->findPagesText(_pattern, -1, -1);
    }
#else
    if ( delta==1 ) {
        // forward
        if ( !_mainwin->findText(_pattern, 1, 1) )
            _mainwin->findText(_pattern, -1, 1);
    } else if ( delta==-1 ) {
        // backward
        if ( !_mainwin->findText(_pattern, 1, -1) )
            _mainwin->findText(_pattern, -1, -1);
    }
    ldomMarkedRangeList * ranges = _mainwin->getDocView()->getMarkedRanges();
    if ( ranges ) {
        if ( ranges->length()>0 ) {
            int pos = ranges->get(0)->start.y;
            _mainwin->getDocView()->SetPos(pos);
        }
    }
#endif
    setDirty();
    _mainwin->setDirty();
}

CRSelNavigationDialog::CRSelNavigationDialog(  CRGUIWindowManager * wm, CRViewDialog * mainwin, lString32 pattern )
: BackgroundFitWindow(  wm, mainwin ), _mainwin(mainwin), _pattern(pattern)
{
    _rect = _wm->getScreen()->getRect();
#if CR_POCKETBOOK==1
    // the whole screen: a window with an empty rectangle is not drawn by the window manager,
    // and the panel is drawn by this window (draw() draws the page under it first)
    _placesMore = false;
    _placesMade = false;
    _placesPages = 0;
    _placesWidth = 0;
    _touchStarted = false;
    _key = FIND_NEXT;
#else
    _rect.top = _rect.bottom; // null height
#endif
    CRGUIAcceleratorTableRef acc = _wm->getAccTables().get("panel");
    setAccelerators( acc.isNull() ? _wm->getAccTables().get("dialog") : acc );
    moveBy(0);
}


/// returns true if command is processed
bool CRSelNavigationDialog::onCommand( int command, int params )
{
#if CR_POCKETBOOK==1
    if ( command == PB_SEARCHLIST_CMD_CLOSE ) {
        // the list was left: the page as it was
        setDirty();
        return true;
    }
    if ( command >= PB_SEARCHLIST_CMD_ITEM && command <= PB_SEARCHLIST_CMD_LAST ) {
        const size_t index = (size_t)( command - PB_SEARCHLIST_CMD_ITEM );
        if ( index < _places.size() ) {
            LVDocView * view = _mainwin->getDocView();
            LVArray<ldomWord> words;
            view->clearSelection();
            view->goToPage( _places[index].page );
            if ( pbFindOnPage( view, _places[index].page, _pattern, words ) )
                view->selectWords( words );
            _mainwin->setDirty();
        }
        setDirty();
        return true;
    }
    if ( CRMenu::keysOnly() ) {
        if ( command == PB_CMD_LEFT || command == PB_CMD_RIGHT ) {
            _key = ( _key + ( command == PB_CMD_RIGHT ? 1 : FIND_COUNT - 1 ) ) % FIND_COUNT;
            setDirty();
            return true;
        }
        if ( command == MCMD_OK ) {
            press( _key );
            return true;
        }
    }
    if ( command == DCMD_PAGEDOWN )
        command = MCMD_SCROLL_FORWARD;
    else if ( command == DCMD_PAGEUP )
        command = MCMD_SCROLL_BACK;
#endif
    switch ( command ) {
    case MCMD_OK:
    case MCMD_CANCEL:
        {
            _mainwin->getDocView()->clearSelection();
            _wm->closeWindow( this );
        }
        return true;
    case MCMD_SCROLL_FORWARD:
        {
            moveBy( 1 );
        }
        break;
    case MCMD_SCROLL_BACK:
        {
            moveBy( -1 );
        }
        break;
    }
    return true;
}

