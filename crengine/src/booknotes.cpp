// Notes of a book at the bottom of the page.
//
// The engine puts a note there when its block is marked (-cr-hint: footnote-inpage). fb2.css marks the
// sections of <body name="notes"> and <body name="comments">. In an EPUB a note is an ordinary link to
// an ordinary paragraph, and many FB2 files keep their notes in a body with another name or with none,
// at the end of the text, or as paragraphs of one section. So the notes are looked for here, once, when
// the book is parsed; what fb2.css marks already is left as it is.
//
// A link is a call of a note when the book says so (epub:type="noteref", role="doc-noteref", type="note"
// of FB2), or when its text is a number or an asterisk, it stands within a text and leads forward. A
// number neither raised nor in brackets needs a proof more: the note begins with the same number or
// links back.
//
// The marks: attribute NoteBody on the block of the note, with the id its calls lead to (lvrend.cpp gives
// the block the hint); attribute NotePart on what belongs to it, by which fb2.css and epub.css give the
// note the styles of the settings (footnote, footnote title, footnote link), the same the notes of
// <body name="notes"> have:
//   "note"    the block of the note, when it is not in a body styled as notes already
//   "number"  the number of the note, a block of its own: brought to the first line of the text
//   "part"    a block inside the number or the only paragraph of the text: made inline for that
//   "group"   a section fb2.css takes for one note, with several notes in it: its hint is taken off
//   "call"    the link to the note, when the book does not raise it itself
#include "../include/booknotes.h"
#include "../include/fb2def.h"
#include "../include/lvstyles.h"
#include "../include/crlog.h"

struct BookNoteCall {
    ldomNode * link;
    ldomNode * target;
    lString32 marker;  // the number or the asterisks of the link, without brackets
    bool byBook;       // named a note by the book itself
    bool byType;       // type="note" of FB2: some books give it to every link
    bool plain;        // neither raised nor in brackets
    bool raisedByBook; // in <sup> or raised by the styles of the book
    bool first;        // the first call of its note
};

#define BOOK_NOTE_MAX_TEXT 8000 // a longer target is a chapter rather than a note

static bool isNoteBracket( lChar32 c )
{
    return c=='[' || c==']' || c=='(' || c==')' || c=='{' || c=='}';
}

/// the number or the asterisks of the text; empty when it has anything else
static lString32 getNoteMarker( const lString32 & text, bool & brackets )
{
    lString32 res;
    brackets = false;
    bool digits = false, signs = false;
    for ( int i=0; i<text.length(); i++ ) {
        lChar32 c = text[i];
        if ( c<=' ' || c==0x00A0 || c==0x2009 || c==0x202F || c==0x200B || c==0xFEFF || c=='.' || c==':'
                || (c>=0x2190 && c<0x2200) ) // an arrow back to the text
            continue;
        if ( isNoteBracket(c) ) {
            brackets = true;
            continue;
        }
        if ( c>='0' && c<='9' )
            digits = true;
        else if ( c=='*' || c==0x2020 || c==0x2021 || c==0x2217 )
            signs = true;
        else if ( c==0x00B9 || c==0x00B2 || c==0x00B3 || (c>=0x2070 && c<=0x2079) ) {
            // digits written as raised characters
            c = c==0x00B9 ? '1' : c==0x00B2 ? '2' : c==0x00B3 ? '3' : (lChar32)('0' + (c - 0x2070));
            digits = true;
            brackets = true;
        }
        else
            return lString32::empty_str;
        res << c;
    }
    if ( res.length()>5 || (digits && signs) )
        return lString32::empty_str;
    return res;
}

static bool isBlankText( const lString32 & text )
{
    for ( int i=0; i<text.length(); i++ )
        if ( text[i]>' ' && text[i]!=0x00A0 && text[i]!=0xFEFF && text[i]!=0x200B )
            return false;
    return true;
}

static bool isBlankOrNoteMarker( const lString32 & text )
{
    bool brackets;
    return isBlankText( text ) || !getNoteMarker( text, brackets ).empty();
}

static bool isInlineNode( ldomNode * node )
{
    css_style_ref_t style = node->getStyle();
    return style.isNull() || style->display==css_d_inline;
}

static bool isRaisedNode( ldomNode * node )
{
    if ( node->getNodeId()==el_sup )
        return true;
    css_style_ref_t style = node->getStyle();
    return !style.isNull() && style->vertical_align.type==css_val_unspecified
            && style->vertical_align.value==css_va_super;
}

static ldomNode * getParentOfBook( ldomNode * node )
{
    node = node->getParentNode();
    while ( node && node->isBoxingNode() )
        node = node->getParentNode();
    return node;
}

static ldomNode * getBlockOf( ldomNode * node )
{
    while ( node && ( node->isBoxingNode() || isInlineNode(node) ) )
        node = node->getParentNode();
    return node;
}

static bool hasBlockInside( ldomNode * node )
{
    for ( int i=0; i<node->getChildCount(); i++ ) {
        ldomNode * child = node->getChildNode(i);
        if ( !child || !child->isElement() )
            continue;
        if ( !child->isBoxingNode() && !isInlineNode(child) )
            return true;
        if ( hasBlockInside(child) )
            return true;
    }
    return false;
}

/// counts the letters outside of links, no more than needed: a row of links has none
static void countLettersOutsideLinks( ldomNode * node, int needed, int & count )
{
    if ( node->isText() ) {
        lString32 text = node->getText();
        for ( int i=0; i<text.length() && count<needed; i++ ) {
            lChar32 c = text[i];
            if ( (c>='A' && c<='Z') || (c>='a' && c<='z') || (c>=0x00C0 && !(c>=0x2000 && c<0x2E80)) )
                count++;
        }
        return;
    }
    for ( int i=0; i<node->getChildCount() && count<needed; i++ ) {
        ldomNode * child = node->getChildNode(i);
        if ( child && !( child->isElement() && child->getNodeId()==el_a ) )
            countLettersOutsideLinks( child, needed, count );
    }
}

/// text of the block before the node; returns true when the node was met
static bool getTextBefore( ldomNode * block, ldomNode * node, lString32 & text )
{
    if ( block==node )
        return true;
    if ( block->isText() ) {
        if ( text.length()<40 )
            text << block->getText();
        return false;
    }
    for ( int i=0; i<block->getChildCount(); i++ ) {
        ldomNode * child = block->getChildNode(i);
        if ( child && getTextBefore( child, node, text ) )
            return true;
        if ( text.length()>=40 )
            return false;
    }
    return false;
}

static bool startsBlock( ldomNode * block, ldomNode * node )
{
    lString32 text;
    return getTextBefore( block, node, text ) && isBlankOrNoteMarker( text );
}

static bool isInside( ldomNode * node, ldomNode * block )
{
    for ( ; node; node = node->getParentNode() )
        if ( node==block )
            return true;
    return false;
}

static ldomNode * getLinkTarget( ldomDocument * doc, ldomNode * link )
{
    lString32 href = link->getAttributeValue( LXML_NS_ANY, attr_href );
    if ( href.length()<2 || href[0]!='#' )
        return NULL;
    lUInt32 idIndex = doc->findAttrValueIndex( href.substr(1).c_str() );
    if ( idIndex==(lUInt32)-1 )
        return NULL;
    return doc->getNodeById( idIndex );
}

static bool hasLinkTo( ldomDocument * doc, ldomNode * node, ldomNode * block )
{
    if ( !node->isElement() )
        return false;
    if ( node->getNodeId()==el_a ) {
        ldomNode * target = getLinkTarget( doc, node );
        if ( target && isInside( target, block ) )
            return true;
    }
    for ( int i=0; i<node->getChildCount(); i++ ) {
        ldomNode * child = node->getChildNode(i);
        if ( child && hasLinkTo( doc, child, block ) )
            return true;
    }
    return false;
}

static bool startsWithMarker( ldomNode * block, const lString32 & marker )
{
    lString32 text = block->getText( ' ', 40 );
    int i = 0;
    while ( i<text.length() && ( text[i]<=' ' || text[i]==0x00A0 || isNoteBracket(text[i]) ) )
        i++;
    if ( text.length()-i < marker.length() || text.substr( i, marker.length() )!=marker )
        return false;
    i += marker.length();
    return i>=text.length() || text[i]<'0' || text[i]>'9';
}

static bool findNoteCall( ldomDocument * doc, ldomNode * link, BookNoteCall & call )
{
    if ( !link->hasAttribute( LXML_NS_ANY, attr_href ) )
        return false;
    call.byBook = link->getAttributeValue( LXML_NS_ANY, attr_type ).pos( "noteref" )>=0
            || link->getAttributeValue( attr_role ).pos( "doc-noteref" )>=0;
    call.byType = !call.byBook && link->getAttributeValue( LXML_NS_ANY, attr_type ) == "note";
    bool brackets = false;
    call.marker = getNoteMarker( link->getText( ' ', 24 ), brackets );
    if ( !call.byBook && !call.byType && call.marker.empty() )
        return false;
    call.link = link;
    call.target = getLinkTarget( doc, link );
    if ( !call.target )
        return false;
    // a link back is the way from a note to its place in the text
    if ( ldomXPointerEx( call.target, 0 ).compare( ldomXPointerEx( link, 0 ) )<=0 )
        return false;
    call.plain = false;
    ldomNode * block = getBlockOf( link );
    call.raisedByBook = false;
    for ( ldomNode * n = link; !call.raisedByBook && n && n!=block; n = n->getParentNode() )
        call.raisedByBook = isRaisedNode( n );
    for ( ldomNode * n = link; !call.raisedByBook && n && n->isElement() && n->getChildCount()==1; n = n->getChildNode(0) )
        call.raisedByBook = isRaisedNode( n );
    if ( call.byBook )
        return true;
    if ( !block )
        return false;
    // a list of numbers with links is a table of contents or an index
    int letters = 0;
    countLettersOutsideLinks( block, 3, letters );
    if ( letters<3 )
        return false;
    call.plain = !( call.raisedByBook || call.byType || brackets || call.marker[0]<'0' || call.marker[0]>'9' );
    return true;
}

static void collectNoteCalls( ldomDocument * doc, ldomNode * node, LVArray<BookNoteCall*> & calls,
                              LVHashTable<lUInt32, int> & targets )
{
    if ( node->getNodeId()==el_a ) {
        BookNoteCall call;
        if ( findNoteCall( doc, node, call ) ) {
            call.first = targets.get( call.target->getDataIndex() )==0;
            targets.set( call.target->getDataIndex(), 1 );
            calls.add( new BookNoteCall( call ) );
        }
        return;
    }
    for ( int i=0; i<node->getChildCount(); i++ ) {
        ldomNode * child = node->getChildNode(i);
        if ( child && child->isElement() )
            collectNoteCalls( doc, child, calls, targets );
    }
}

/// the block with the whole text of the note; inside: how many notes begin in every element
static ldomNode * getNoteBlock( const BookNoteCall & call, LVHashTable<lUInt32, int> & inside )
{
    ldomNode * target = call.target;
    ldomNode * block = target;
    if ( isInlineNode(target) && !hasBlockInside(target) ) {
        // <p><a id="n1">1</a> text</p>
        ldomNode * outer = getBlockOf( target );
        if ( outer && inside.get( outer->getDataIndex() )==1 && startsBlock( outer, target ) )
            block = outer;
    }
    // an empty paragraph with the id over the note: <p><a id="n1"></a></p><p>1 text</p>
    if ( block && !isInlineNode( block ) && isBlankText( block->getText( ' ', 40 ) ) && !call.marker.empty() ) {
        ldomNode * parent = block->getParentNode();
        for ( int i=block->getNodeIndex()+1; parent && i<parent->getChildCount(); i++ ) {
            ldomNode * next = parent->getChildNode(i);
            if ( !next || ( next->isText() && isBlankText( next->getText() ) ) )
                continue;
            if ( next->isElement() && !next->isBoxingNode() && !isInlineNode( next )
                    && inside.get( next->getDataIndex() )==0 && startsWithMarker( next, call.marker ) )
                block = next;
            break;
        }
    }
    // the number of the note is a paragraph of its own: <div><p id="n1">1</p><p>text</p></div>
    while ( block && isBlankOrNoteMarker( block->getText( ' ', 40 ) ) ) {
        ldomNode * outer = getParentOfBook( block );
        if ( !outer || inside.get( outer->getDataIndex() )!=1 || !startsBlock( outer, block ) )
            return NULL;
        block = outer;
    }
    if ( !block || inside.get( block->getDataIndex() )>1 )
        return NULL;
    lUInt16 id = block->getNodeId();
    if ( id==el_body || id==el_html || id==el_DocFragment || (id>=el_h1 && id<=el_h6) )
        return NULL;
    // a section with sections in it is a part of the book
    if ( !call.byBook )
        for ( int i=0; i<block->getChildCount(); i++ ) {
            ldomNode * child = block->getChildNode(i);
            if ( child && child->isElement() && child->getNodeId()==el_section )
                return NULL;
        }
    css_style_ref_t style = block->getStyle();
    if ( style.isNull() || style->display==css_d_none
            || ( style->display>=css_d_table && style->display<=css_d_table_caption ) )
        return NULL;
    return block;
}

/// The number of the note is a block of its own over the text: brought to the first line of the text,
/// as fb2.css does with the titles of the notes of FB2 (display: run-in)
static void joinNoteNumber( ldomNode * block )
{
    for (;;) {
        ldomNode * first = NULL;
        ldomNode * second = NULL;
        for ( int i=0; i<block->getChildCount() && !second; i++ ) {
            ldomNode * child = block->getChildNode(i);
            if ( !child )
                continue;
            if ( child->isText() ) {
                lString32 text = child->getText();
                if ( IsEmptySpace( text.c_str(), text.length() ) )
                    continue;
                return;
            }
            if ( child->isBoxingNode() || isInlineNode( child ) )
                return;
            if ( !first )
                first = child;
            else
                second = child;
        }
        if ( !first )
            return;
        lString32 text = first->getText( ' ', 40 );
        bool brackets;
        if ( getNoteMarker( text, brackets ).empty() ) {
            block = first;
            continue;
        }
        if ( !second || isBlankOrNoteMarker( second->getText( ' ', 40 ) ) )
            return;
        // The engine joins the number to a paragraph only. <dt>1</dt><dd><p>text</p></dd>: the only
        // paragraph of the text is made inline, so the text is a paragraph itself
        LVArray<ldomNode*> nodes;
        for ( ldomNode * n = second; hasBlockInside( n ); ) {
            ldomNode * only = NULL;
            for ( int i=0; i<n->getChildCount(); i++ ) {
                ldomNode * child = n->getChildNode(i);
                if ( !child || ( child->isText() && isBlankText( child->getText() ) ) )
                    continue;
                if ( only || !child->isElement() || child->isBoxingNode() || isInlineNode( child ) )
                    return;
                only = child;
            }
            if ( !only )
                return;
            nodes.add( only );
            n = only;
        }
        for ( int n=0; n<nodes.length(); n++ )
            nodes[n]->setAttributeValue( LXML_NS_NONE, attr_NotePart, U"part" );
        nodes.clear();
        first->setAttributeValue( LXML_NS_NONE, attr_NotePart, U"number" );
        nodes.add( first );
        for ( int n=0; n<nodes.length(); n++ )
            for ( int i=0; i<nodes[n]->getChildCount(); i++ ) {
                ldomNode * child = nodes[n]->getChildNode(i);
                if ( !child || !child->isElement() )
                    continue;
                if ( !isInlineNode( child ) )
                    child->setAttributeValue( LXML_NS_NONE, attr_NotePart, U"part" );
                nodes.add( child );
            }
        return;
    }
}

/// The notes fb2.css marks: true when this one is shown already. A section with several notes in it is
/// shown for its first id only, so its own mark is taken off, and the notes are marked one by one
/// (inGroup: the note is in such a section, which has the styles of a note already).
static bool isMarkedByCss( const BookNoteCall & call, LVHashTable<lUInt32, int> & inside,
                           LVHashTable<lUInt32, int> & targets, bool & inGroup )
{
    inGroup = false;
    ldomNode * node = call.target;
    while ( node ) {
        css_style_ref_t style = node->getStyle();
        if ( !style.isNull() && STYLE_HAS_CR_HINT( style, FOOTNOTE_INPAGE ) )
            break;
        node = node->getParentNode();
    }
    if ( !node )
        return false;
    if ( inside.get( node->getDataIndex() )<=1 || targets.get( node->getDataIndex() )!=0 )
        return true;
    if ( !node->hasAttribute( attr_NotePart ) )
        node->setAttributeValue( LXML_NS_NONE, attr_NotePart, U"group" );
    inGroup = true;
    return false;
}

int markNotesOfBook( ldomDocument * doc )
{
    ldomNode * root = doc->getRootNode();
    if ( !root )
        return 0;
    LVArray<BookNoteCall*> calls;
    LVHashTable<lUInt32, int> targets( 1024 );
    collectNoteCalls( doc, root, calls, targets );
    LVHashTable<lUInt32, int> inside( 1024 );
    for ( int i=0; i<calls.length(); i++ )
        for ( ldomNode * n = calls[i]->first ? calls[i]->target : NULL; n; n = n->getParentNode() )
            inside.set( n->getDataIndex(), inside.get( n->getDataIndex() ) + 1 );
    LVHashTable<lUInt32, int> found( 1024 ); // the targets of the notes marked here
    int marked = 0;
    for ( int i=0; i<calls.length(); i++ ) {
        BookNoteCall * call = calls[i];
        if ( !call->first )
            continue;
        bool inGroup;
        ldomNode * block = isMarkedByCss( *call, inside, targets, inGroup ) ? NULL : getNoteBlock( *call, inside );
        if ( block && !isInside( call->link, block )
                && ( call->byBook || block->getText( ' ', BOOK_NOTE_MAX_TEXT+1 ).length()<=BOOK_NOTE_MAX_TEXT )
                && ( !call->plain || startsWithMarker( block, call->marker )
                     || hasLinkTo( doc, block, getBlockOf( call->link ) ) ) ) {
            block->setAttributeValue( LXML_NS_NONE, attr_NoteBody, call->target->getAttributeValue( attr_id ).c_str() );
            if ( !inGroup )
                block->setAttributeValue( LXML_NS_NONE, attr_NotePart, U"note" );
            joinNoteNumber( block );
            found.set( call->target->getDataIndex(), 1 );
            marked++;
        }
    }
    // the calls of the notes look as the links to the notes of FB2 do
    for ( int i=0; i<calls.length(); i++ ) {
        BookNoteCall * call = calls[i];
        if ( !call->raisedByBook && found.get( call->target->getDataIndex() )!=0 )
            call->link->setAttributeValue( LXML_NS_NONE, attr_NotePart, U"call" );
        delete call;
    }
    CRLog::info( "%d notes marked for the bottom of the page, %d links looked like calls of notes", marked, calls.length() );
    return marked;
}
