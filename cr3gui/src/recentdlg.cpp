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
#include "recentdlg.h"
#include "mainwnd.h"

extern V3DocViewWin * main_win;

#ifdef CR3_PAGEDOC
#include "pb_pdfbook.h"
#endif

typedef LVPtrVector<CRFileHistRecord> FileList;

class CRRecentBookMenuItem : public CRMenuItem
{
private:
    CRFileHistRecord * _book;
public:
    CRRecentBookMenuItem( CRMenu * menu, int index, CRFileHistRecord * book );
    virtual void Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected );
};

CRRecentBookMenuItem::CRRecentBookMenuItem( CRMenu * menu, int index, CRFileHistRecord * book )
: CRMenuItem(menu, index, lString32::empty_str, LVImageSourceRef(), LVFontRef() ), _book( book )
{
}

void CRRecentBookMenuItem::Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected )
{
    if ( !_book ) {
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

    lString32 author = _book->getAuthor();
    lString32 title = _book->getTitle();
    lString32 series = _book->getSeries();
    if ( title.empty() )
        title = _book->getFileName();
    else if ( !series.empty() )
        title << " - " << series;

    lvRect posRect = textRect;
    if ( !author.empty() ) {
        posRect.bottom = posRect.top + skin->getFont()->getHeight() + itemBorders.top + itemBorders.bottom;
        textRect.top = posRect.bottom - itemBorders.bottom;
        skin->drawText( buf, posRect, author );
    }
    if ( !title.empty() )
        valueSkin->drawText( buf, textRect, title );
}

#ifdef CR_POCKETBOOK
#include "cr3pocketbook.h"
#include "inkview.h"

static CRRecentBooksMenu *bmkDialog = NULL;

static imenu _contextMenu[] = {
    {ITEM_ACTIVE, MCMD_OPEN_RECENT_BOOK, NULL, NULL},
    {ITEM_ACTIVE, PB_CMD_BOOKMARK_REMOVE, NULL, NULL},
    { 0, 0, NULL, NULL }
};

static void handle_contextMenu(int index)
{
    bmkDialog->handleContextMenu(index);
}

void CRRecentBooksMenu::showContextMenu()
{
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
    if (_contextMenu[0].text == NULL) {
        _contextMenu[0].text = (char *)_("Open book");
        _contextMenu[1].text = (char *)_("Delete record");
    }
    OpenMenu(_contextMenu, MCMD_OPEN_RECENT_BOOK,
             ScreenWidth()/4,
             y,
             handle_contextMenu);
}

void CRRecentBooksMenu::handleContextMenu(int index)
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

CRRecentBooksMenu::CRRecentBooksMenu(CRGUIWindowManager * wm, LVDocView * docview, int numItems, lvRect & rc)
    : CRFullScreenMenu( wm, MCMD_BOOKMARK_LIST, lString32(_("Open recent book")), numItems, rc )
{
    main_win->savePlace(); // to move current file to top
    LVPtrVector<CRFileHistRecord> & files = docview->getHistory()->getRecords();
    _files = &files;
    _history = docview->getHistory();
    // (not a book kept for its citations alone, and a PDF once, in the view it was read in last)
    LVArray<int> shown;
#ifdef CR3_PAGEDOC
    pbRecentRecords( _history, shown, false );
#else
    for ( int k=1; k<files.length(); k++ )
        if ( _history->isRecent( k ) )
            shown.add( k );
#endif
    for ( int k=0; k<shown.length(); k++ ) {
        const int i = shown[k];
        CRFileHistRecord * file = files.get( i );
        CRRecentBookMenuItem * item = new CRRecentBookMenuItem( this, i, file );
        addItem( item );
    }
    //_helpText = "Long press 1..8 = set, short press = go to";
    //_helpHeight = 36;
    CRGUIAcceleratorTableRef acc = _wm->getAccTables().get("bookmarks");
    if ( acc.isNull() )
        acc = _wm->getAccTables().get("menu");
    setAccelerators( acc );
    setSkinName(lString32("#recent-books"), lString32("#bookmarks"));
    lString32 pattern(_("$1 - open book\n$2, $3 - close"));
#ifdef CR_POCKETBOOK
	pattern.replaceParam(1, getCommandKeyName( MCMD_SELECT ));
#else    
    pattern.replaceParam(1, getItemNumberKeysName());
#endif
    pattern.replaceParam(2, getCommandKeyName(MCMD_OK) );
    pattern.replaceParam(3, getCommandKeyName(MCMD_CANCEL) );
    _statusText = pattern;
#ifdef CR_POCKETBOOK
    bmkDialog = this;
#endif
}

/// returns true if command is processed
bool CRRecentBooksMenu::onCommand( int command, int params )
{
    if ( command==MCMD_SCROLL_FORWARD ) {
        setCurPage( getCurPage()+1 );
        return true;
    }
    if ( command==MCMD_SCROLL_BACK ) {
        setCurPage( getCurPage()-1 );
        return true;
    }
    if ( command>=MCMD_SELECT_1 && command<=MCMD_SELECT_9 ) {
        int index = command - MCMD_SELECT_1 + getTopItem();
        if ( index < 0 || index >= getItems().length() ) {
            closeMenu( 0 );
            return true;
        }
        CRMenuItem * item = getItems()[index];
        int n = item->getId();
        highlightCommandItem( n );
        closeMenu( MCMD_OPEN_RECENT_BOOK, n );
        return true;
    } else if ( command>=MCMD_SELECT_1_LONG && command<=MCMD_SELECT_9_LONG ) {
        int index = command - MCMD_SELECT_1_LONG + getTopItem();
        if ( index >=0 && index < _pageItems ) {
            //TODO: allow removing book from history
            //closeMenu( MCMD_REMOVE_RECENT_BOOK, index );
            removeItem( index );
            setDirty();
            return true;
        }
    } else if (command == MCMD_SELECT) {
		if (_selectedItem >= 0) {
			CRMenuItem * item = getItems()[_selectedItem];
			int n = item->getId();
			closeMenu( MCMD_OPEN_RECENT_BOOK, n );
			return true;
		}
		closeMenu( 0 );
		return true;
	} else if (command == MCMD_SELECT_LONG) {
            if (_selectedItem >= 0) {
#ifdef CR_POCKETBOOK
                showContextMenu();
#else
                removeItem( _selectedItem );
                setDirty();
#endif
                return true;
            }
	} else if (command == MCMD_PREV_PAGE) {
		if (_topItem == 0) {
			closeMenu(0);
			return true;
		}
	}
#ifdef CR_POCKETBOOK
	else if (command == MCMD_OPEN_RECENT_BOOK) {
		// (the number of the record: the rows skip the books kept for their citations)
		if (_selectedItem >= 0 && _selectedItem < _items.length())
			closeMenu( command, _items[_selectedItem]->getId() );
		return true;
	} else if (command == PB_CMD_BOOKMARK_REMOVE && _selectedItem >= 0) {
		removeItem( _selectedItem );
		setDirty();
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

bool CRRecentBooksMenu::removeItem( int index )
{
    if ( index <0 || index >= _items.length() )
        return false;
	int last = getLastOnPage();
    CRMenuItem * item = getItems()[index];
    int n = item->getId();
    bool gone = true;
#ifdef CR_POCKETBOOK
    CRFileHistRecord * rec = n >= 0 && n < _files->length() ? _files->get( n ) : NULL;
    if ( rec != NULL && rec->quoteCount() > 0 ) {
        // Its citations stay ("Citations of all books"): the record keeps its place in the history
        // and is not shown here until the book is read again.
        struct Forget : public PbHistoryEdit {
            lString32 file;
            lvpos_t size;
            virtual int apply( CRFileHist & history ) {
                for ( int i=0; i<history.getRecords().length(); i++ ) {
                    CRFileHistRecord * r = history.getRecords()[i];
                    if ( r->getFileSize() != size || r->getFilePathName() != file || r->isHidden() )
                        continue;
                    r->forgetPlace();
                    return 1;
                }
                return 0;
            }
        } forget;
        forget.file = rec->getFilePathName();
        forget.size = rec->getFileSize();
        main_win->historyEdit( forget );
        gone = false;
    }
#endif
#ifdef CR3_PAGEDOC
    // the other record of a PDF (its pages, or the book made of it) would take the place of the one deleted
    if ( rec != NULL ) {
        const lString32 file = pbRecentFile( rec );
        for ( int k=_files->length()-1; k>n; k-- ) {
            if ( _files->get( k )->quoteCount() > 0 || pbRecentFile( _files->get( k ) ) != file )
                continue;
            _history->drop( k );
            for ( int i=0; i<_items.length(); i++ )
                if ( _items[i]->getId() > k )
                    _items[i]->setId( _items[i]->getId() - 1 );
        }
    }
#endif
    // deleted for good: not taken back from the history file when it is written
    if ( gone )
        _history->drop( n );
    _items.erase( index, 1 );
    for ( int i=0; i<_items.length() && gone; i++ ) {
        if ( _items[i]->getId() > n ) {
            _items[i]->setId( _items[i]->getId() - 1 );
            _items[i]->setItemDirty();
		}
    }
    if (_items.length() < last) {
		_pageUpdate = true;
		_selectedItem = _items.length() -1;
	}
    // (the screen stays: it jumped to the last one)
    if ( _selectedItem >= _items.length() )
        _selectedItem = _items.length() - 1;
    _pageUpdate = true;
    setCurPage( getCurPage() );
    return true;
}
