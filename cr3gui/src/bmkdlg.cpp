//
// C++ Implementation: bookmarks dialog
//
// Description: 
//      Allows to set or go to bookmarks
//
// Author: Vadim Lopatin <vadim.lopatin@coolreader.org>, (C) 2008
//
// Copyright: See COPYING file that comes with this distribution
//
// bmkdlg.cpp

#include <cri18n.h>
#include "bmkdlg.h"
#include "mainwnd.h"
#include "citedlg.h"


CRBookmarkMenuItem::CRBookmarkMenuItem( CRMenu * menu, int shortcut, CRBookmark * bookmark, int page )
: CRMenuItem(menu, shortcut, lString32(_("Empty slot")), LVImageSourceRef(), LVFontRef() ), _bookmark( bookmark ), _page(page)
{

}

/// What follows the page and the percent in the first line of the row of a bookmark: the name
/// given to the bookmark (its comment, see PB_CMD_BOOKMARK_NAME), then the chapter. The second
/// line stays the text of the page (the owner: it is by that text that one finds one's way; the
/// name stood in its place at first). A citation has no name: its comment is its own.
static lString32 bookmarkRowTitle( CRBookmark * bookmark )
{
    lString32 title = bookmark->getTitleText();
    if ( bookmark->getType() != bmkt_pos || bookmark->getCommentText().empty() )
        return title;
    if ( title.empty() )
        return bookmark->getCommentText();
    return bookmark->getCommentText() + Utf8ToUnicode(lString8(" \xC2\xB7 ")) + title;
}

void CRBookmarkMenuItem::Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected )
{
    _itemDirty = false;
    if ( !_bookmark ) {
        CRMenuItem::Draw( buf, rc, skin, valueSkin, selected );
        return;
    }
    lvRect itemBorders = skin->getBorderWidths();
    skin->draw( buf, rc );
    buf.SetTextColor( 0x000000 );
    buf.SetBackgroundColor( 0xFFFFFF );
    int imgWidth = DrawIcon( buf, rc, itemBorders );

    lvRect textRect = rc;
    textRect.left += imgWidth;
    lvRect posRect = textRect;
    lString32 text = _bookmark->getPosText();
    if ( !text.empty() ) {
        posRect.bottom = posRect.top + skin->getFont()->getHeight() + itemBorders.top + itemBorders.bottom;
        textRect.top = posRect.bottom - itemBorders.bottom;
    }
    lString32 postext(_("Page $1 ($2%)"));
    postext.replaceIntParam(1, _page+1);
    postext.replaceParam(2, lString32::itoa( _bookmark->getPercent()/100 ) << "." << fmt::decimal(_bookmark->getPercent()%100));
    postext << "  " << bookmarkRowTitle( _bookmark );
    skin->drawText( buf, posRect, postext );
    if ( !text.empty() )
        valueSkin->drawText( buf, textRect, text );
}

void CRBookmarkMenu::setMode( bool goToMode )
{
    //if ( _goToMode==goToMode )
    //    return;
    CRLog::trace("CRBookmarkMenu::setMode");
#ifdef CR_POCKETBOOK
    lString32 selKeyName = getCommandKeyName( MCMD_SELECT );
#else
    lString32 selKeyName = getItemNumberKeysName();
#endif
    lString32 modeKeyName = getCommandKeyName( MCMD_NEXT_MODE );
    bool hasModeSwitch = !modeKeyName.empty();
    _goToMode = goToMode;
    if ( _goToMode ) {
        _caption = lString32(_("Go to bookmark"));
        _label = _caption;
        _statusText = lString32(
                hasModeSwitch
                ? _("Short press $1 - go to bookmark,\n$2 - switch to SET mode")
                : _("Short press $1 - go to bookmark,\nlong press - set bookmark")
                );
    } else {
        _caption = lString32(_("Set bookmark"));
        _label = _caption;
        _statusText = lString32(
                hasModeSwitch
                ? _("$1 - set bookmark,\n$2 - switch to GO mode")
                : _("Short press $1 - set bookmark,\nlong press - go to bookmark")
                );
    }
    _statusText.replaceParam(1, selKeyName);
    _statusText.replaceParam(2, modeKeyName);
    setDirty();
}

/// returns index of selected item, -1 if no item selected
int CRBookmarkMenu::getSelectedItemIndex()
{
    CRFileHistRecord * bookmarks = _docview->getCurrentFileHistRecord();
    int curPage = _docview->getCurPage();
    int n = bookmarks->getLastShortcutBookmark()+1;
    for ( int i=1; i<=n; i++ ) {
        CRBookmark * bm = bookmarks->getShortcutBookmark(i);
        int page = 0;
        if ( bm ) {
            ldomXPointer p = _docview->getDocument()->createXPointer( bm->getStartPos() );
            if ( !p.isNull() ) {
                /// get page number by bookmark
                page = _docview->getBookmarkPage( p );
                /// get bookmark position text
                if ( page>0 && page==curPage )
                    return i-1;
            }
        }
    }
    return -1;
}

#ifdef CR_POCKETBOOK
#include "cr3pocketbook.h"
#include "inkview.h"
#include "pb_quotes.h"

// the row of the citations of all books (the other rows have the number of a bookmark)
#define ALL_CITES_ITEM -2

static lString32 allCitesLabel( LVDocView * docview )
{
    lString32 label( _("Citations of all books") );
    const int count = PbQuotes::count( *docview->getHistory() );
    if ( count > 0 )
        label << U" (" << lString32::itoa( count ) << U")";
    return label;
}

static CRBookmarkMenu *bmkDialog = NULL;

static imenu _contextMenu[] = {
	{ITEM_ACTIVE, DCMD_BOOKMARK_SAVE_N, NULL, NULL},
	{ITEM_ACTIVE, DCMD_BOOKMARK_GO_N, NULL, NULL},
	{ITEM_ACTIVE, PB_CMD_BOOKMARK_NAME, NULL, NULL},
	{ITEM_ACTIVE, PB_CMD_BOOKMARK_REMOVE, NULL, NULL},
	{ 0, 0, NULL, NULL }
};

static void handle_contextMenu(int index)
{
	CRLog::trace("CRBookmarkMenu handle_contextMenu(%d)", index);
	bmkDialog->handleContextMenu(index);
}

void CRBookmarkMenu::activated()
{
	CRFullScreenMenu::activated();
	// A tester: on a touch screen the marked row (the triangle) of a list just opened says
	// nothing and misleads; it is for the keys of the readers without one. A tap marks the row
	// it chooses, as before. The list stays on the page of the bookmark of the page shown.
	if ( QueryTouchpanel() != 0 )
		_selectedItem = -1;
}

int CRBookmarkMenu::getDefaultSelectionIndex()
{
	if ( _goToMode )
		return hasCursor() && _items.length() > 0 ? 0 : -1;
    CRFileHistRecord * bookmarks = _docview->getCurrentFileHistRecord();
    for ( int i=0; i<_items.length(); i++ ) {
        CRBookmark * bm = bookmarks->getShortcutBookmark(i);
        if ( bm == NULL) 
			return i;
    }
    return -1;
}

void CRBookmarkMenu::showContextMenu()
{
	CRBookmarkMenuItem *item = static_cast<CRBookmarkMenuItem *>(_items[_selectedItem]);
	CRMenuSkinRef skin = getSkin();
	CRRectSkinRef separatorSkin = skin->getSeparatorSkin();
    int separatorHeight = 0;
    if ( !separatorSkin.isNull() )
        separatorHeight = separatorSkin->getMinSize().y;

    lvRect clientRect;
    getClientRect(clientRect);
    lvPoint itemSize = getMaxItemSize();
	// the name and the removal are for a place that has a bookmark
	_contextMenu[2].type = item->getBookmark() ? ITEM_ACTIVE : ITEM_INACTIVE;
	_contextMenu[3].type = item->getBookmark() ? ITEM_ACTIVE : ITEM_INACTIVE;
        int y = clientRect.top + (itemSize.y + separatorHeight) * (_selectedItem - _topItem) +
			((itemSize.y + separatorHeight)/4);
	if (_contextMenu[0].text == NULL) {
		_contextMenu[0].text = (char *)_("Set bookmark");
		_contextMenu[1].text = (char *)_("Go to bookmark");
		_contextMenu[2].text = (char *)_("Bookmark name");
		_contextMenu[3].text = (char *)_("Delete bookmark");
	}
	OpenMenu(_contextMenu, 
		_goToMode ? DCMD_BOOKMARK_GO_N : DCMD_BOOKMARK_SAVE_N,
		ScreenWidth()/4, 
		y, 
		handle_contextMenu);
}

/// A bookmark is being set in the selected place of the list. The window of the book asks for its
/// name first and sets the bookmark when the keyboard is confirmed, with the name typed or, when
/// nothing was typed, without one, as it was set before; the keyboard left, nothing is set and
/// the list is shown again (PB_CMD_BOOKMARK_NEW; the owner asked for this order). The mode of the
/// list goes with the place, for the list shown again.
void CRBookmarkMenu::newBookmark()
{
    closeMenu( PB_CMD_BOOKMARK_NEW, _selectedItem + 1 + (_goToMode ? 1000 : 0) );
}

void CRBookmarkMenu::handleContextMenu(int index)
{
    // the command may close the menu, which is deleted then: see CRCitesMenu::handleContextMenu
    CRGUIWindowManager * wm = _wm;
    pbFirmwareMenuClosed(index);
    // index <= 0: the menu was closed without a choice
    if (index > 0) {
        wm->postCommand(index, 0);
        wm->processPostedEvents();
    }
    wm->resetTillUp();
}

#endif

// The places of the list are the numbers of the bookmarks of a book, 1 to 63 (hist.cpp,
// MAX_SHORTCUT_BOOKMARKS).
#define MAX_BOOKMARK_ITEMS 63
CRBookmarkMenu::CRBookmarkMenu(CRGUIWindowManager * wm, LVDocView * docview, int numItems, lvRect & rc, bool goToMode)
    : CRFullScreenMenu( wm, MCMD_BOOKMARK_LIST, lString32(_("Bookmarks")), numItems, rc )
    , _docview(docview)
{
    CRFileHistRecord * bookmarks = docview->getCurrentFileHistRecord();
    CRGUIAcceleratorTableRef acc = _wm->getAccTables().get("bookmarks");
    if ( acc.isNull() )
        acc = _wm->getAccTables().get("menu");
    setAccelerators( acc );
    setSkinName(lString32("#bookmarks"));
    int mc = getSkin()->getMinItemCount();
    if ( _pageItems < mc )
        _pageItems = mc;
    // The places up to the last bookmark and one empty place after it, to set the next one. A
    // tester: there were pages of empty places (32 at least), which did nothing more than the one.
    int n = bookmarks->getLastShortcutBookmark() + 1;
    if ( n < 1 )
        n = 1;
    if ( n > MAX_BOOKMARK_ITEMS )
        n = MAX_BOOKMARK_ITEMS;
    for ( int i=1; i<=n; i++ ) {
        CRBookmark * bm = bookmarks->getShortcutBookmark(i);
        int page = 0;
        if ( bm ) {
            ldomXPointer p = docview->getDocument()->createXPointer( bm->getStartPos() );
            if ( !p.isNull() ) {
                /// get page number by bookmark
                page = docview->getBookmarkPage( p );
                /// get bookmark position text
                if ( page<0 )
                    bm = NULL;
            }
        }
        CRBookmarkMenuItem * item = new CRBookmarkMenuItem( this, i, bm, page );
        addItem( item );
    }
    setMode( goToMode );
#ifdef CR_POCKETBOOK
    bmkDialog = this;
#endif
}

/// returns true if command is processed
bool CRBookmarkMenu::onCommand( int command, int params )
{
    if ( command>=MCMD_SELECT_1 && command<=MCMD_SELECT_9 ) {
        int index = command - MCMD_SELECT_1 + 1;
        if ( index >=1 && index <= _pageItems ) {
            index += _topItem;
            int cmd = _goToMode ? DCMD_BOOKMARK_GO_N : DCMD_BOOKMARK_SAVE_N;
            closeMenu( cmd, index );
            return true;
        }
    } else if ( command>=MCMD_SELECT_1_LONG && command<=MCMD_SELECT_9_LONG ) {
        int index = command - MCMD_SELECT_1_LONG + 1;
        if ( index >=1 && index <= _pageItems ) {
            index += _topItem;
            int cmd = _goToMode ? DCMD_BOOKMARK_SAVE_N : DCMD_BOOKMARK_GO_N;
            closeMenu( cmd, index );
            return true;
        }
    } else if ( command==MCMD_NEXT_MODE || command==MCMD_PREV_MODE ) {
        setMode( !_goToMode );
        return true;
    } else if (command == MCMD_SELECT) {
		if (_selectedItem >= 0) {
#ifdef CR_POCKETBOOK
			// A tap that sets a bookmark (the mode that sets, or an empty place in either mode)
			// asks for the name of the bookmark first: see newBookmark().
			if ( !_goToMode || static_cast<CRBookmarkMenuItem *>(_items[_selectedItem])->getBookmark() == NULL ) {
				newBookmark();
				return true;
			}
#endif
			closeMenu( _goToMode ? DCMD_BOOKMARK_GO_N : DCMD_BOOKMARK_SAVE_N, _selectedItem + 1 );
		}
		return true;
	} else if (command == MCMD_SELECT_LONG) {
#ifdef CR_POCKETBOOK
		if (_selectedItem >= 0)
			showContextMenu();
#else
		if (_selectedItem >= 0)
			closeMenu( _goToMode ? DCMD_BOOKMARK_SAVE_N : DCMD_BOOKMARK_GO_N, _selectedItem + 1 );
#endif
		return true;
	} else if (command == MCMD_PREV_PAGE) {
		if (_topItem == 0) {
			closeMenu(0);
			return true;
		}
	}
#ifdef CR_POCKETBOOK
	 else if (command == DCMD_BOOKMARK_SAVE_N || command == DCMD_BOOKMARK_GO_N) {
		 // from the menu of a long press; "Go to bookmark" of an empty place sets one
		 if (_selectedItem < 0)
			 return true;
		 if (command == DCMD_BOOKMARK_SAVE_N || static_cast<CRBookmarkMenuItem *>(_items[_selectedItem])->getBookmark() == NULL)
			 newBookmark();
		 else
			 closeMenu( command, _selectedItem + 1 );
		 return true;
	 } else if (command == PB_CMD_BOOKMARK_NAME) {
		 // the keyboard is opened by the window of the book, which has the bookmark by its place
		 if (_selectedItem >= 0 && static_cast<CRBookmarkMenuItem *>(_items[_selectedItem])->getBookmark() != NULL)
			 closeMenu( command, _selectedItem + 1 + (_goToMode ? 1000 : 0) );
		 return true;
	 } else if (command == PB_CMD_BOOKMARK_REMOVE && _selectedItem >= 0) {
		 CRBookmarkMenuItem *item = static_cast<CRBookmarkMenuItem *>(_items[_selectedItem]);
		 CRBookmark *bm = item->getBookmark();
		 if (bm && _docview->removeBookmark(bm)) {
			 item->setBookmark(NULL);
			 setDirty();
		 }
		 return true;
	 }
#endif	
    else if ((DCMD_BUTTON_PRESSED == command || DCMD_BUTTON_PRESSED_LONG == command) &&
        BTN_CLOSE == params) {
        closeMenu( 0 );
        return true;
    }
    return CRMenu::onCommand(command, params);
    //closeMenu( 0 );
    //return true;
}

#ifdef CR_POCKETBOOK
extern V3DocViewWin * main_win;

static CRCitesMenu *citesDialog = NULL;

// The actions with a citation of the list: shown by a tap on the citation on the devices with a
// touch screen, by a long press of OK on the others. The index of an item is the command the
// list gets.
static imenu _cites_contextMenu[] = {
        {ITEM_ACTIVE, DCMD_BOOKMARK_GO_N, NULL, NULL},
        {ITEM_ACTIVE, MCMD_CITE, NULL, NULL},
        {ITEM_ACTIVE, PB_CMD_BOOKMARK_REMOVE, NULL, NULL},
        { 0, 0, NULL, NULL }
};

static void handle_citesContextMenu(int index)
{
    citesDialog->handleContextMenu(index);
}

void CRCitesMenu::showContextMenu()
{
    CRBookmarkMenuItem *item = static_cast<CRBookmarkMenuItem *>(_items[_selectedItem]);
    if (item->getBookmark() == NULL)
        return;
    CRMenuSkinRef skin = getSkin();
    CRRectSkinRef separatorSkin = skin->getSeparatorSkin();
    int separatorHeight = 0;
    if ( !separatorSkin.isNull() )
        separatorHeight = separatorSkin->getMinSize().y;
    lvRect clientRect;
    getClientRect(clientRect);
    lvPoint itemSize = getMaxItemSize();
    int y = clientRect.top + (itemSize.y + separatorHeight) * (_selectedItem - _topItem) +
                        ((itemSize.y + separatorHeight)/4);
    if (_cites_contextMenu[0].text == NULL) {
        _cites_contextMenu[0].text = (char *)_("Go to citation");
        _cites_contextMenu[1].text = (char *)_("Edit citation");
        _cites_contextMenu[2].text = (char *)_("Delete citation");
    }
    OpenMenu(_cites_contextMenu, DCMD_BOOKMARK_GO_N, ScreenWidth()/4, y,
                handle_citesContextMenu);
}

void CRCitesMenu::handleContextMenu(int index)
{
    // "Go to citation" and "Edit citation" close the list, and the list is deleted while its
    // command is processed: the window manager is taken before that. It was read from the
    // deleted list after it; with "Edit citation", which opens a window in the memory just
    // freed, the program stopped with a segmentation fault.
    CRGUIWindowManager * wm = _wm;
    pbFirmwareMenuClosed(index);
    // index <= 0: the menu was closed without a choice
    if (index > 0) {
        CRLog::info("CRCitesMenu: action %d of the citation menu", index);
        wm->postCommand(index, 0);
        wm->processPostedEvents();
    }
    wm->resetTillUp();
    CRLog::info("CRCitesMenu: action done");
}
#endif

CRCitesMenu::CRCitesMenu(CRGUIWindowManager * wm, LVDocView * docview, int numItems, lvRect & rc)
    : CRFullScreenMenu( wm, MCMD_CITES_LIST, lString32(_("Citations of the book")), numItems, rc )
    , _docview(docview)
{
    CRGUIAcceleratorTableRef acc = _wm->getAccTables().get("bookmarks");
    if ( acc.isNull() )
        acc = _wm->getAccTables().get("menu");
    setAccelerators( acc );
    setSkinName(lString32("#cites-list"), lString32("#bookmarks"));
    int mc = getSkin()->getMinItemCount();
    if ( _pageItems < mc )
        _pageItems = mc;
    // The first row of the list always opens the window of a new citation. Before, that row was
    // shown only while the book had no citations, so a second citation could not be added here.
    createDefaultItem();
#ifdef CR_POCKETBOOK
    // the citations of the other books, which were seen only with those books open
    CRBookmarkMenuItem * all = new CRBookmarkMenuItem( this, ALL_CITES_ITEM, NULL, 0 );
    all->setLabel( allCitesLabel( docview ) );
    addItem( all );
#endif
    CRFileHistRecord * rec = docview->getCurrentFileHistRecord();
    LVPtrVector < CRBookmark > &bookmarks = rec->getBookmarks();
    for ( int i=0; i < bookmarks.length(); i++ ) {
        CRBookmark * bmk = bookmarks[i];
        if (!bmk || ((bmk->getType() != bmkt_comment && bmk->getType() != bmkt_correction)))
            continue;
        ldomXPointer p = docview->getDocument()->createXPointer( bmk->getStartPos() );
        if ( p.isNull() )
            continue;
        int page = docview->getBookmarkPage( p );
        /// get bookmark position text
        if ( page<0 )
            continue;
        CRBookmarkMenuItem * item = new CRBookmarkMenuItem( this, i, bmk, page );
        addItem( item );
    }
#ifdef CR_POCKETBOOK
    citesDialog = this;
#endif
}

/// returns true if command is processed
bool CRCitesMenu::onCommand( int command, int params )
{
    if ( command>=MCMD_SELECT_1 && command<=MCMD_SELECT_9 ) {
        int index = command - MCMD_SELECT_1 + 1;
        if ( index >=1 && index <= _pageItems ) {
            index += _topItem;
            goToCitePage( index - 1);
            return true;
        }
    } else if (command == MCMD_SELECT) {
        if (_selectedItem >= 0 && _selectedItem < _items.length()) {
#ifdef CR_POCKETBOOK
            // A tap on a citation shows what can be done with it: go to it, edit it, delete it.
            // Before, the tap went to the citation, and the menu was shown only by a long tap,
            // which nothing on the screen tells about.
            CRBookmarkMenuItem *item = static_cast<CRBookmarkMenuItem *>(_items[_selectedItem]);
            if (item->getBookmark() != NULL && QueryTouchpanel() != 0) {
                showContextMenu();
                return true;
            }
#endif
            goToCitePage(_selectedItem );
        }
        return true;
    } else if (command == MCMD_SELECT_LONG) {
#ifdef CR_POCKETBOOK
        if (_selectedItem >= 0 && _selectedItem < _items.length())
            showContextMenu();
#endif
        return true;
    } else if (command == MCMD_PREV_PAGE) {
        if (_topItem == 0) {
            closeMenu(0);
            return true;
        }
    }
#ifdef CR_POCKETBOOK
    else if (command == DCMD_BOOKMARK_GO_N) {
        goToCitePage( _selectedItem );
        return true;
    } else if (command == MCMD_CITE) {
        editCite( _selectedItem );
        return true;
    } else if (command == PB_CMD_BOOKMARK_REMOVE && _selectedItem >= 0 && _selectedItem < _items.length()) {
        CRBookmarkMenuItem *item = static_cast<CRBookmarkMenuItem *>(_items[_selectedItem]);
        CRBookmark *bm = item->getBookmark();
        if (bm && _docview->removeBookmark(bm)) {
            // saved at once, as a new citation is; before, a deleted citation was back after a
            // failure of the program
            if (main_win != NULL) {
                main_win->saveHistory(lString32::empty_str);
                main_win->quotesDeleted();
            }
            item =static_cast<CRBookmarkMenuItem *>(_items.remove(_selectedItem));
            delete item;
            for ( int i=0; i<_items.length(); i++ )
                if ( _items[i]->getId() == ALL_CITES_ITEM )
                    _items[i]->setLabel( allCitesLabel( _docview ) );
            // the first row (new citation) is always there, so the list is never empty
            if (_selectedItem >= _items.length())
                _selectedItem = _items.length() - 1;
            // the last page may have become empty
            if (_topItem >= _items.length())
                _topItem = (_items.length() - 1) / _pageItems * _pageItems;
            invalidateControls();
            setDirty();
            _pageUpdate = true;
        }
        return true;
    }
#endif
    else if ((DCMD_BUTTON_PRESSED == command || DCMD_BUTTON_PRESSED_LONG == command) &&
        BTN_CLOSE == params) {
        closeMenu( 0 );
        return true;
    }
    return CRMenu::onCommand(command, params);
}

void CRCitesMenu::goToCitePage(int selecteditem)
{
    if (selecteditem >= 0 && selecteditem < _items.length()) {
        CRBookmarkMenuItem *item = static_cast<CRBookmarkMenuItem *>(_items[selecteditem]);
#ifdef CR_POCKETBOOK
        if (item->getId() == ALL_CITES_ITEM) {
            closeMenu(PB_CMD_ALL_QUOTES, 1);
            return;
        }
#endif
        if (item->getBookmark() == NULL)
            closeMenu(MCMD_CITE, CITE_PARAM_FROM_LIST); // the row of a new citation
        else
            closeMenu( DCMD_GO_PAGE, item->getPage() );
    }
}

/// Closes the list and opens the window of citations on a saved citation, to change its text.
void CRCitesMenu::editCite(int selecteditem)
{
    if (selecteditem < 0 || selecteditem >= _items.length())
        return;
    CRBookmark * bmk = static_cast<CRBookmarkMenuItem *>(_items[selecteditem])->getBookmark();
    CRFileHistRecord * rec = _docview->getCurrentFileHistRecord();
    int index = (bmk && rec) ? rec->getBookmarks().indexOf(bmk) : -1;
    if (index >= 0)
        closeMenu(MCMD_CITE, CITE_PARAM_EDIT_BASE + index);
}

int CRCitesMenu::getSelectedItemIndex()
{
    int curPage = _docview->getCurPage();
    for (int i = 0; i < _items.length(); i++) {
        CRBookmarkMenuItem *item = static_cast<CRBookmarkMenuItem *>(_items[i]);
        if (item->getBookmark() != NULL && item->getPage() == curPage)
            return i;
    }
    return -1;
}

void CRCitesMenu::createDefaultItem()
{
    CRBookmarkMenuItem * item = new CRBookmarkMenuItem( this, 0, NULL, 0 );
    item->setLabel(lString32(_("Cite selection dialog")));
    addItem( item );
}
