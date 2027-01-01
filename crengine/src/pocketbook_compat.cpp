#include "lvdocview.h"

// PocketBook navigation helpers carried forward from this fork.

void LVDocView::addBoundsPage( ldomNode * lsection, int fh, lUInt16 section_id )
{
    int cnt = lsection->getChildCount();

    for ( int i= 0; i < cnt; i++ ) {
        ldomNode * l1section = lsection->getChildElementNode( i, section_id );
        if ( !l1section )
            continue;
        lvRect rc;
        l1section->getAbsRect(rc);
        int p;
        if ( getViewMode() == DVM_SCROLL )
            p = (int) ( (lInt64) rc.top );
        else
            p = (int) ( (lInt64) m_pages.FindNearestPage(rc.top, 0) );
        m_section_bounds_page.add(p);
        addBoundsPage( l1section, fh, section_id );
    }
}

LVArray<int> & LVDocView::getSectionBoundsPages() {
    if (m_section_bounds_page_valid)
        return m_section_bounds_page;
    m_section_bounds_page.clear();
    m_section_bounds_page.add(0);
    // Get sections from FB2 books
    ldomNode * body = m_doc->nodeFromXPath(cs32("/FictionBook/body[1]"));
    lUInt16 section_id = m_doc->getElementNameIndex(U"section");
    if (body == NULL) {
        // Get sections from EPUB books
        body = m_doc->nodeFromXPath(cs32("/body[1]"));
        section_id = m_doc->getElementNameIndex(U"DocFragment");
    }
    int fh = GetFullHeight();
    if (body && fh > 0) {
        if ( getViewMode() == DVM_PAGES ) {
            fh = m_pages.length();
            int pc = getVisiblePageCount();
            if ( ( pc==2 && (fh&1) ) )
                fh++;
            if ( fh > 1 )
                addBoundsPage( body, fh, section_id );
        } else
            addBoundsPage( body, fh, section_id );
    }
    m_section_bounds_page_valid = true;
    return m_section_bounds_page;
}

// ---- the pages of the paper book

bool LVDocView::hasPublisherPages() {
    return m_doc != NULL && m_doc->getPageMap()->getChildCount() > 0;
}

bool LVDocView::publisherPagesShown() {
    return m_props->getBoolDef(PROP_SHOW_PUBLISHER_PAGES, false) && hasPublisherPages();
}

bool LVPageMap::isInOrder() {
    if (_in_order < 0) {
        _in_order = 1;
        ldomXPointerEx before;
        for (int i = 0; i < _children.length() && _in_order == 1; i++) {
            const ldomXPointer place = _children[i]->getXPointer();
            if (place.isNull())
                continue;
            const ldomXPointerEx here(place);
            if (!before.isNull() && before.compare(here) > 0)
                _in_order = 0;
            before = here;
        }
    }
    return _in_order == 1;
}

// Found by the places in the text, not by getPageMap(): that one asks the height of every entry in the
// document, which lays out again a paragraph for each of some hundreds of pages. This takes ten comparisons.
lString32 LVDocView::getPublisherPage(int pageIndex) {
    if (!hasPublisherPages())
        return lString32::empty_str;
    LVRef<ldomXRange> range = getPageDocumentRange(pageIndex);
    if (range.isNull() || range->getStart().isNull())
        return lString32::empty_str;
    const ldomXPointerEx start = range->getStart(), end = range->getEnd();
    LVPageMap * map = m_doc->getPageMap();
    if (!map->isInOrder()) {
        // a list written in another order: every entry is looked at
        int last = -1, first = -1;
        ldomXPointerEx lastAt, firstAt;
        for (int i = 0; i < map->getChildCount(); i++) {
            const ldomXPointer place = map->getChild(i)->getXPointer();
            if (place.isNull())
                continue;
            const ldomXPointerEx here(place);
            if (here.compare(start) <= 0) {
                if (last < 0 || here.compare(lastAt) >= 0) {
                    last = i;
                    lastAt = here;
                }
            } else if (!end.isNull() && here.compare(end) <= 0 && (first < 0 || here.compare(firstAt) < 0)) {
                first = i;
                firstAt = here;
            }
        }
        const int at = first >= 0 ? first : last;
        return at < 0 ? lString32::empty_str : map->getChild(at)->getLabel();
    }
    int found = -1;
    for (int from = 0, to = map->getChildCount() - 1; from <= to;) {
        const int middle = (from + to) / 2;
        // an entry whose place is not in the text: the one before it stands for it
        int at = middle;
        ldomXPointer place;
        for (; at >= from; at--) {
            place = map->getChild(at)->getXPointer();
            if (!place.isNull())
                break;
        }
        if (at < from) {
            from = middle + 1;
            continue;
        }
        if (ldomXPointerEx(place).compare(start) <= 0) {
            found = at;
            from = middle + 1;
        } else {
            to = at - 1;
        }
    }
    // A paper page that begins on this screen names it: the page typed by the reader is shown then. (By the first
    // line alone "go to 40" ended on "39": the page 40 began in the middle of the screen.)
    if (found + 1 < map->getChildCount() && !end.isNull()) {
        const ldomXPointer next = map->getChild(found + 1)->getXPointer();
        if (!next.isNull() && ldomXPointerEx(next).compare(start) > 0 && ldomXPointerEx(next).compare(end) <= 0)
            found++;
    }
    return found < 0 ? lString32::empty_str : map->getChild(found)->getLabel();
}

lString32 LVDocView::getPublisherPageLast() {
    if (!hasPublisherPages())
        return lString32::empty_str;
    LVPageMap * map = m_doc->getPageMap();
    return map->getChild(map->getChildCount() - 1)->getLabel();
}

int LVDocView::findPublisherPage(const lString32 & label) {
    if (!hasPublisherPages())
        return -1;
    lString32 wanted = label;
    wanted.trim();
    wanted.lowercase();
    int number = 0, best = -1, bestNumber = 0;
    const bool isNumber = wanted.atoi(number);
    LVPageMap * map = m_doc->getPageMap();
    for (int i = 0; i < map->getChildCount(); i++) {
        lString32 text = map->getChild(i)->getLabel();
        text.lowercase();
        int n = 0;
        const bool same = text == wanted;
        if (!same && !(isNumber && text.atoi(n) && n <= number && (best < 0 || n > bestNumber)))
            continue;
        if (map->getChild(i)->getXPointer().isNull())
            continue;
        best = i;
        bestNumber = n;
        if (same)
            break;
    }
    return best < 0 ? -1 : getBookmarkPage(map->getChild(best)->getXPointer());
}

lString32 LVDocView::pageNumberText(int pageIndex) {
    if (!publisherPagesShown())
        return lString32::itoa(pageIndex + 1);
    // two pages on the screen: the line stands over the right one, the menu asks for the left one
    if (getVisiblePageCount() == 2 && (pageIndex & 1))
        pageIndex--;
    const lString32 label = getPublisherPage(pageIndex);
    return label.empty() ? lString32("-") : label;
}

lString32 LVDocView::pageCountText(int pageCount) {
    return publisherPagesShown() ? getPublisherPageLast() : lString32::itoa(pageCount);
}

lString32 LVDocView::getPageHeaderPages(int pageIndex, int pageCount, bool pagesTilChapterEnd) {

    LVArray<int> dummy;

    // Get page info
    lString32 pageinfo;
    if (pageCount > 0) {
        pageinfo += pageNumberText(pageIndex);
        if ( !pageinfo.empty() )
            pageinfo += " / ";

        if( pagesTilChapterEnd ) {
            LVArray<int> & sbounds = dummy;
            sbounds = getSectionBounds();
            int pageToBorder = 0;
            int lenght_index = sbounds.length();
            if ( pageCount ) {
                for ( int sbound_index = 0; sbound_index < lenght_index; sbound_index++ ) {
                    int pTB = (int) ( ( (lInt64) sbounds[sbound_index] * pageCount ) / 10000 );

                    if ( pTB >= pageIndex ) {
                        pageToBorder = pTB - pageIndex;
                        // last chapter
                        if ( sbound_index != lenght_index - 1 )
                            pageToBorder++;
                        break;
                    }
                }
            }
            if( pageToBorder + pageIndex + 1 != pageCount ) {
                pageinfo += fmt::decimal( pageToBorder );
                pageinfo += " / ";
            }
        }

        pageinfo += pageCountText(pageCount);
    }

    return pageinfo;
}

lString32 LVDocView::getPageHeaderTitle(int pageIndex) {

    lString32 authors = getAuthors();
    lString32 title = getTitle();

    if( !authors.empty() && !title.empty() )
        return authors + " - " + title;

    if( title.empty() && authors.empty() )
        return m_doc_props->getStringDef(DOC_PROP_FILE_NAME);

    if( !title.empty() )
        return title;

    if( !authors.empty() )
        return authors;

    return lString32("");
}

lString32 LVDocView::getCurrentChapterName() {
    return getCurrentChapterName(-2);
}

lString32 LVDocView::getCurrentChapterName(int currentPage) {
    lString32 chapterName = lString32("");
	/// returns pointer to TOC root node
	LVPtrVector < LVTocItem, false > items;

    // current page
    int cp = (currentPage==-2?getCurPage():currentPage)+1;
    int page;

    // try getting real TOC chapter
    if( getFlatToc(items) && items.length() >= 3 ) {
        page = -1;
        int vcp = getVisiblePageCount();
        if (vcp < 1 || vcp > 2)
            vcp = 1;
        for (int i = 0; i < items.length(); i++) {
            LVTocItem * item = items[i];
            int p = item->getPage();
            if (p < cp && (page == -1 || page < p)) {
                page = p;
                chapterName = item->getName();
            }
        }
        return chapterName;
    }

    // show book authors - name if there are less than 3 chapters
    chapterName = getPageHeaderTitle(cp);

    // try getting sections
    LVArray<int> dummy;
    LVArray<int> & sbounds = dummy;
    sbounds = getSectionBoundsPages();
    if( sbounds.length() > 1 ) {

        int prevPage = 0;
        int index = 0;
        page = 1;

        lString32 plus = U"";

        // Start
        if( cp >= 1 ) {
            plus = U" - Start";
        }
        prevPage = page;

        // Content
        for( int sbound_index = 0; sbound_index < sbounds.length(); sbound_index++ ) {

            page = sbounds[sbound_index]+1;
            if( page == prevPage ) {
                continue;
            }

            index++;
            if( cp >= page ) {
                plus = U" - Section " + lString32::itoa(index);
            }
            else {
                break;
            }
            prevPage = page;
        }

        // End
        if( cp == getPageCount() ) {
            plus = U" - End";
        }

        // Return if got value
        if( !plus.empty() ) {
            return chapterName + plus;
        }
    }

    // return authors + title
	return chapterName;
}

CRBookmark * LVDocView::currentPageIsBookmarked() {
    CRFileHistRecord * bookmarks = getCurrentFileHistRecord();
    if (!bookmarks) return NULL;
    int curPage = getCurPage();
    int n = bookmarks->getLastShortcutBookmark()+1;
    for ( int i=1; i<=n; i++ ) {
        CRBookmark * bm = bookmarks->getShortcutBookmark(i);
        int page = 0;
        if ( bm ) {
            ldomXPointer p = getDocument()->createXPointer( bm->getStartPos() );
            if ( !p.isNull() ) {
                /// get page number by bookmark
                page = getBookmarkPage( p );
                /// get bookmark position text
                if ( page>=0 && page==curPage )
                    return bm;
            }
        }
    }
    return NULL;
}

bool LVDocView::isCurrentPageMarked() {
    CRFileHistRecord * rec = getOpenFileHistRecord();
    if (!rec || !getDocument())
        return false;
    const int curPage = getCurPage();
    LVPtrVector<CRBookmark> & marks = rec->getBookmarks();
    for ( int i=0; i<marks.length(); i++ ) {
        if ( marks[i]->getShortcut() <= 0 || marks[i]->getType() != bmkt_pos )
            continue;
        ldomXPointer p = getDocument()->createXPointer( marks[i]->getStartPos() );
        if ( !p.isNull() && getBookmarkPage( p ) == curPage )
            return true;
    }
    return false;
}

bool LVDocView::removeCurrentPageShortcutBookmark() {
    return removeBookmark( currentPageIsBookmarked() );
}

