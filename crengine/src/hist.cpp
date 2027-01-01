/***************************************************************************
 *   CoolReader engine                                                     *
 *   Copyright (C) 2007-2013,2015 Vadim Lopatin <coolreader.org@gmail.com> *
 *   Copyright (C) 2010 Alexander V. Nikolaev <avn@daemon.hole.ru>         *
 *   Copyright (C) 2018 EXL <exlmotodev@gmail.com>                         *
 *   Copyright (C) 2020 Konstantin Potapov <pkbo@users.sourceforge.net>    *
 *   Copyright (C) 2020,2021 Aleksey Chernov <valexlin@gmail.com>          *
 *   Copyright (C) 2020 poire-z <poire-z@users.noreply.github.com>         *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or         *
 *   modify it under the terms of the GNU General Public License           *
 *   as published by the Free Software Foundation; either version 2        *
 *   of the License, or (at your option) any later version.                *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the Free Software           *
 *   Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston,            *
 *   MA 02110-1301, USA.                                                   *
 ***************************************************************************/

/**
 * \file hist.cpp
 * \brief file history and bookmarks container
 */

#include "../include/lvtinydom.h"
#include "../include/hist.h"
#include "../include/lvstreamutils.h"
#include "../include/lvxmlparser.h"
#include "../include/lvxmlutils.h"
#include "../include/crlog.h"

void CRFileHist::clear()
{
    _records.clear();
}

/// XML parser callback interface
class CRHistoryFileParserCallback : public LVXMLParserCallback
{
protected:
	LVFileFormatParser * _parser;
    CRFileHist *  _hist;
    CRBookmark * _curr_bookmark;
    CRFileHistRecord * _curr_file;
    enum state_t {
        in_xml,
        in_fbm,
        in_file,
        in_file_info,
        in_bm_list,
        in_bm,
        in_start_point,
        in_end_point,
        in_header_txt,
        in_selection_txt,
        in_comment_txt,
        in_title,
        in_author,
        in_series,
        in_filename,
        in_filepath,
        in_filesize,
        in_dom_version,
        in_fingerprint,
        in_unlisted
    };
    state_t state;
public:
    ///
    CRHistoryFileParserCallback( CRFileHist *  hist )
        : _hist(hist), _curr_bookmark(NULL), _curr_file(NULL)
    {
        state = in_xml;
    }
    virtual lUInt32 getFlags() { return TXTFLG_PRE; }
    /// called on parsing start
    virtual void OnStart(LVFileFormatParser * parser)
    {
        _parser = parser;
        parser->SetSpaceMode(false);
    }
    /// called on parsing end
    virtual void OnStop()
    {
    }
    /// called on opening tag end
    virtual void OnTagBody()
    {
    }
    /// add named BLOB data to document
    virtual bool OnBlob(lString32 name, const lUInt8 * data, int size) {
        CR_UNUSED3(name, data, size);
        return true;
    }
    /// called on opening tag
    virtual ldomNode * OnTagOpen( const lChar32 * nsname, const lChar32 * tagname)
    {
        CR_UNUSED(nsname);
        if ( lStr_cmp(tagname, "FictionBookMarks")==0 && state==in_xml ) {
            state = in_fbm;
        } else if ( lStr_cmp(tagname, "file")==0 && state==in_fbm ) {
            state = in_file;
            _curr_file = new CRFileHistRecord();
        } else if ( lStr_cmp(tagname, "file-info")==0 && state==in_file ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "bookmark-list")==0 && state==in_file ) {
            state = in_bm_list;
        } else if ( lStr_cmp(tagname, "doc-title")==0 && state==in_file_info ) {
            state = in_title;
        } else if ( lStr_cmp(tagname, "doc-author")==0 && state==in_file_info ) {
            state = in_author;
        } else if ( lStr_cmp(tagname, "doc-series")==0 && state==in_file_info ) {
            state = in_series;
        } else if ( lStr_cmp(tagname, "doc-filename")==0 && state==in_file_info ) {
            state = in_filename;
        } else if ( lStr_cmp(tagname, "doc-filepath")==0 && state==in_file_info ) {
            state = in_filepath;
        } else if ( lStr_cmp(tagname, "doc-filesize")==0 && state==in_file_info ) {
            state = in_filesize;
        } else if ( lStr_cmp(tagname, "doc-dom-version")==0 && state==in_file_info ) {
            state = in_dom_version;
        } else if ( lStr_cmp(tagname, "doc-fingerprint")==0 && state==in_file_info ) {
            state = in_fingerprint;
        } else if ( lStr_cmp(tagname, "doc-unlisted")==0 && state==in_file_info ) {
            state = in_unlisted;
        } else if ( lStr_cmp(tagname, "bookmark")==0 && state==in_bm_list ) {
            state = in_bm;
            _curr_bookmark = new CRBookmark();
        } else if ( lStr_cmp(tagname, "start-point")==0 && state==in_bm ) {
            state = in_start_point;
        } else if ( lStr_cmp(tagname, "end-point")==0 && state==in_bm ) {
            state = in_end_point;
        } else if ( lStr_cmp(tagname, "header-text")==0 && state==in_bm ) {
            state = in_header_txt;
        } else if ( lStr_cmp(tagname, "selection-text")==0 && state==in_bm ) {
            state = in_selection_txt;
        } else if ( lStr_cmp(tagname, "comment-text")==0 && state==in_bm ) {
            state = in_comment_txt;
        }
        return NULL;
    }
    /// called on closing
    virtual void OnTagClose( const lChar32 * nsname, const lChar32 * tagname, bool self_closing_tag=false )
    {
        if ( lStr_cmp(nsname, "FictionBookMarks")==0 && state==in_fbm ) {
            state = in_xml;
        } else if ( lStr_cmp(tagname, "file")==0 && state==in_file ) {
            state = in_fbm;
            if ( _curr_file )
                _hist->getRecords().add( _curr_file );
            _curr_file = NULL;
        } else if ( lStr_cmp(tagname, "file-info")==0 && state==in_file_info ) {
            state = in_file;
        } else if ( lStr_cmp(tagname, "bookmark-list")==0 && state==in_bm_list ) {
            state = in_file;
        } else if ( lStr_cmp(tagname, "doc-title")==0 && state==in_title ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "doc-author")==0 && state==in_author ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "doc-series")==0 && state==in_series ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "doc-filename")==0 && state==in_filename ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "doc-filepath")==0 && state==in_filepath ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "doc-filesize")==0 && state==in_filesize ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "doc-dom-version")==0 && state==in_dom_version ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "doc-fingerprint")==0 && state==in_fingerprint ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "doc-unlisted")==0 && state==in_unlisted ) {
            state = in_file_info;
        } else if ( lStr_cmp(tagname, "bookmark")==0 && state==in_bm ) {
            state = in_bm_list;
            if ( _curr_bookmark ) {
                if ( _curr_bookmark->getType() == bmkt_lastpos ) {
                    _curr_file->setLastPos(_curr_bookmark);
                    delete _curr_bookmark;
                } else {
                    _curr_file->getBookmarks().add(_curr_bookmark);
                }
                _curr_bookmark = NULL;
            }
        } else if ( lStr_cmp(tagname, "start-point")==0 && state==in_start_point ) {
            state = in_bm;
        } else if ( lStr_cmp(tagname, "end-point")==0 && state==in_end_point ) {
            state = in_bm;
        } else if ( lStr_cmp(tagname, "header-text")==0 && state==in_header_txt ) {
            state = in_bm;
        } else if ( lStr_cmp(tagname, "selection-text")==0 && state==in_selection_txt ) {
            state = in_bm;
        } else if ( lStr_cmp(tagname, "comment-text")==0 && state==in_comment_txt ) {
            state = in_bm;
        }
    }
    /// called on element attribute
    virtual void OnAttribute( const lChar32 * nsname, const lChar32 * attrname, const lChar32 * attrvalue )
    {
        CR_UNUSED(nsname);
        if ( lStr_cmp(attrname, "type")==0 && state==in_bm ) {
            static const char * tnames[] = {"lastpos", "position", "comment", "correction"};
            for ( int i=0; i<4; i++) {
                if ( lStr_cmp(attrvalue, tnames[i])==0 ) {
                    _curr_bookmark->setType( (bmk_type)i );
                    return;
                }
            }
        } else if ( lStr_cmp(attrname, "shortcut")==0 && state==in_bm ) {
            int n = lString32( attrvalue ).atoi();
            _curr_bookmark->setShortcut( n );
        } else if ( lStr_cmp(attrname, "percent")==0 && state==in_bm ) {
            int n1=0, n2=0;
            int i=0;
            for ( ; attrvalue[i]>='0' && attrvalue[i]<='9'; i++)
                n1 = n1*10 + (attrvalue[i]-'0');
            if ( attrvalue[i]=='.' ) {
                i++;
                if (attrvalue[i]>='0' && attrvalue[i]<='9')
                    n2 = (attrvalue[i++]-'0')*10;
                // added to the tens: "42.60%" used to be read as 42.00, "2.34%" as 2.04
                if (attrvalue[i]>='0' && attrvalue[i]<='9')
                    n2 += (attrvalue[i++]-'0');
            }
            _curr_bookmark->setPercent( n1*100 + n2 );
        } else if ( lStr_cmp(attrname, "timestamp")==0 && state==in_bm ) {
            time_t n1=0;
            int i=0;
            for ( ; attrvalue[i]>='0' && attrvalue[i]<='9'; i++)
                n1 = n1*10 + (attrvalue[i]-'0');
            _curr_bookmark->setTimestamp( n1 );
        } else if (lStr_cmp(attrname, "page")==0 && state==in_bm) {
            _curr_bookmark->setBookmarkPage(lString32( attrvalue ).atoi());
        }
    }
    /// called on text
    virtual void OnText( const lChar32 * text, int len, lUInt32 flags )
    {
        CR_UNUSED(flags);
        lString32 txt( text, len );
        switch (state) {
        case in_start_point:
            _curr_bookmark->setStartPos( txt );
            break;
        case in_end_point:
            _curr_bookmark->setEndPos( txt );
            break;
        case in_header_txt:
            _curr_bookmark->setTitleText( txt );
            break;
        case in_selection_txt:
            _curr_bookmark->setPosText( txt );
            break;
        case in_comment_txt:
            _curr_bookmark->setCommentText( txt );
            break;
        case in_author:
            _curr_file->setAuthor( txt );
            break;
        case in_title:
            _curr_file->setTitle( txt );
            break;
        case in_series:
            _curr_file->setSeries( txt );
            break;
        case in_fingerprint:
            _curr_file->setFingerprint( txt );
            break;
        case in_unlisted:
            _curr_file->setUnlisted( txt.atoi() != 0 );
            break;
        case in_filename:
            _curr_file->setFileName( txt );
            break;
        case in_filepath:
            _curr_file->setFilePath( txt );
            break;
        case in_filesize: {
            lInt64 size = 0;
            if (txt.atoi(size))
                _curr_file->setFileSize( size );
            break;
        }
        case in_dom_version:
            _curr_file->setDOMversion( txt.atoi() );
            break;
        default:
            break;
        }
    }
    /// destructor
    virtual ~CRHistoryFileParserCallback()
    {
        if ( _curr_file )
            delete _curr_file;
    }
};

bool CRFileHist::loadFromStream( LVStreamRef stream )
{
    CRHistoryFileParserCallback cb(this);
    LVXMLParser parser( stream, &cb );
    if ( !parser.CheckFormat() )
        return false;
    if ( !parser.Parse() )
        return false;
    return true;
}

static void putTagValue( LVStream * stream, int level, const char * tag, lString32 value )
{
    // Escape once, here, for metadata, filenames and all bookmark text.
    lString32 escaped;
    for (int i = 0; i < value.length(); ++i) {
        switch (value[i]) {
        case '&': escaped << "&amp;"; break;
        case '<': escaped << "&lt;"; break;
        case '>': escaped << "&gt;"; break;
        default: escaped.append(1, value[i]); break;
        }
    }
    value = escaped;
    for ( int i=0; i<level; i++ )
        *stream << "  ";
    *stream << "<" << tag;
    if ( value.empty() ) {
        *stream << "/>\r\n";
    } else {
        *stream << ">" << UnicodeToUtf8( value ).c_str() << "</" << tag << ">\r\n";
    }
}

static void putTag( LVStream * stream, int level, const char * tag )
{
    for ( int i=0; i<level; i++ )
        *stream << "  ";
    *stream << "<" << tag << ">\r\n";
}

static void putBookmark( LVStream * stream, CRBookmark * bmk )
{
    static const char * tnames[] = {"lastpos", "position", "comment", "correction"};
    const char * tname = bmk->getType()>=bmkt_lastpos && bmk->getType()<=bmkt_correction ? tnames[bmk->getType()] : "unknown";
    char bmktag[256];
    sprintf(bmktag, "bookmark type=\"%s\" percent=\"%d.%02d%%\" timestamp=\"%d\" shortcut=\"%d\" page=\"%d\"", tname,
            bmk->getPercent()/100, bmk->getPercent()%100,
            (int)bmk->getTimestamp(), (int)bmk->getShortcut(), (int)bmk->getBookmarkPage());
    putTag(stream, 3, bmktag);
    putTagValue( stream, 4, "start-point", bmk->getStartPos() );
    putTagValue( stream, 4, "end-point", bmk->getEndPos() );
    putTagValue( stream, 4, "header-text", bmk->getTitleText() );
    putTagValue( stream, 4, "selection-text", bmk->getPosText() );
    putTagValue( stream, 4, "comment-text", bmk->getCommentText() );
    putTag(stream, 3, "/bookmark");
}

static const char * hist_xml_hdr = "\xef\xbb\xbf<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n<FictionBookMarks>\r\n";
static const char * hist_xml_ftr = "</FictionBookMarks>\r\n";

static void putRecord( LVStream * stream, CRFileHistRecord * rec )
{
    putTag( stream, 1, "file" );
    putTag( stream, 2, "file-info" );
    putTagValue( stream, 3, "doc-title", rec->getTitle() );
    putTagValue( stream, 3, "doc-author", rec->getAuthor() );
    putTagValue( stream, 3, "doc-series", rec->getSeries() );
    putTagValue( stream, 3, "doc-filename", rec->getFileName() );
    putTagValue( stream, 3, "doc-filepath", rec->getFilePath() );
    putTagValue( stream, 3, "doc-filesize", lString32::itoa( (unsigned int)rec->getFileSize() ) );
    putTagValue( stream, 3, "doc-dom-version", lString32::itoa( (unsigned int)rec->getDOMversion() ) );
    // (a version of the program that does not know the tag passes it by)
    if ( !rec->getFingerprint().empty() )
        putTagValue( stream, 3, "doc-fingerprint", rec->getFingerprint() );
    if ( rec->isUnlisted() )
        putTagValue( stream, 3, "doc-unlisted", cs32("1") );
    putTag( stream, 2, "/file-info" );
    putTag( stream, 2, "bookmark-list" );
    putBookmark( stream, rec->getLastPos() );
    for ( int j=0; j<rec->getBookmarks().length(); j++) {
        CRBookmark * bmk = rec->getBookmarks()[j];
        putBookmark( stream, bmk );
    }
    putTag( stream, 2, "/bookmark-list" );
    putTag( stream, 1, "/file" );
}

bool CRFileHist::saveToStream( LVStream * targetStream )
{
    if (!targetStream) return false;
    LVStreamRef streamref = LVCreateMemoryStream(NULL, 0, false, LVOM_WRITE);
    LVStream * stream = streamref.get();
    *stream << hist_xml_hdr;
    for ( int i=0; i<_records.length(); i++ )
        putRecord( stream, _records[i] );
    *stream << hist_xml_ftr;
    return LVPumpStream(targetStream, stream) == stream->GetSize();
}

// the name and the size of a record, as the records taken out of the history are kept
static lString32 droppedKey( const lString32 & name, lvpos_t size )
{
    return name + "/" + lString32::itoa( (unsigned int)size );
}

bool CRFileHist::isDropped( CRFileHistRecord * rec )
{
    if ( _dropped.length() == 0 )
        return false;
    lString32 key = droppedKey( rec->getFileName(), rec->getFileSize() );
    for ( int i=0; i<_dropped.length(); i++ )
        if ( _dropped[i] == key )
            // (a copy of the book in another folder has a record of its own, which stays)
            return !hasRecordOfFile( rec );
    return false;
}

void CRFileHist::dropped( const lString32 & name, lvpos_t size )
{
    lString32 key = droppedKey( name, size );
    for ( int i=0; i<_dropped.length(); i++ )
        if ( _dropped[i] == key )
            return;
    _dropped.add( key );
}

void CRFileHist::drop( int index )
{
    if ( index<0 || index>=_records.length() )
        return;
    dropped( _records[index]->getFileName(), _records[index]->getFileSize() );
    _records.erase( index, 1 );
}

// the record of the same book: the history finds a book by its name and its size (findEntry)
static bool sameBook( CRFileHistRecord * a, CRFileHistRecord * b )
{
    return a->getFileSize() == b->getFileSize() && a->getFileName() == b->getFileName();
}

static bool sameFile( CRFileHistRecord * a, CRFileHistRecord * b )
{
    return sameBook( a, b ) && a->getFilePath() == b->getFilePath();
}

bool CRFileHist::hasRecordOfFile( CRFileHistRecord * rec ) const
{
    for ( int i=0; i<_records.length(); i++ )
        if ( sameFile( _records[i], rec ) )
            return true;
    return false;
}

// Two copies of a book in two folders have two records (placed()): the other copy stays. A book
// moved to another folder by other means keeps its one record, found by the name and the size:
// the file still has it under the old folder, where nothing here has it any more.
bool CRFileHist::givesWay( CRFileHistRecord * rec, const CRFileHist & file, CRFileHistRecord * mine ) const
{
    if ( !mine || !sameBook( rec, mine ) )
        return false;
    return sameFile( rec, mine ) || ( !file.hasRecordOfFile( mine ) && !hasRecordOfFile( rec ) );
}

bool CRFileHist::saveMergedToStream( LVStream * targetStream, CRFileHist & file, CRFileHistRecord * mine, int maxItems )
{
    if (!targetStream) return false;
    LVStreamRef streamref = LVCreateMemoryStream(NULL, 0, false, LVOM_WRITE);
    LVStream * stream = streamref.get();
    *stream << hist_xml_hdr;
    int written = 0, taken = 0, leftOut = 0;
    if ( mine ) {
        putRecord( stream, mine );
        written++;
    }
    for ( int i=0; i<file._records.length(); i++ ) {
        CRFileHistRecord * rec = file._records[i];
        if ( givesWay( rec, file, mine ) )
            continue; // the record of the book open here, written above
        if ( isDropped( rec ) || ( written > maxItems && rec->quoteCount() == 0 ) ) {
            leftOut++;
            continue;
        }
        // the fingerprint this copy has counted for the book goes with its record
        if ( rec->getFingerprint().empty() ) {
            int own = findEntry( rec->getFileName(), rec->getFilePath(), (lvsize_t)rec->getFileSize() );
            if ( own >= 0 )
                rec->setFingerprint( _records[own]->getFingerprint() );
        }
        putRecord( stream, rec );
        written++;
        taken++;
    }
    *stream << hist_xml_ftr;
    if ( mine )
        CRLog::info("history: the record of the open book %s goes first, at %d.%02d%% [%s]; %d records of the other books "
                    "are taken from the file, %d left out", LCSTR(mine->getFileName()), mine->getLastPos()->getPercent()/100,
                    mine->getLastPos()->getPercent()%100, LCSTR(mine->getLastPos()->getStartPos()), taken, leftOut);
    else
        CRLog::info("history: no book is open here; %d records are taken from the file, %d left out", taken, leftOut);
    return LVPumpStream(targetStream, stream) == stream->GetSize();
}

void CRFileHist::takeOthersFrom( CRFileHist & file, CRFileHistRecord * mine )
{
    // told before the records kept here go
    LVArray<int> leaves;
    for ( int i=0; i<file._records.length(); i++ )
        leaves.add( givesWay( file._records[i], file, mine ) || isDropped( file._records[i] ) ? 1 : 0 );
    if ( mine && _records.remove( mine ) == NULL )
        mine = NULL; // not a record of this history
    _records.clear();
    if ( mine )
        _records.add( mine );
    for ( int i=0; file._records.length() > 0; i++ ) {
        CRFileHistRecord * rec = file._records.remove( 0 );
        if ( leaves[i] )
            delete rec;
        else
            _records.add( rec );
    }
}

static void splitFName( lString32 pathname, lString32 & path, lString32 & name )
{
    //
    int spos = -1;
    for ( spos=pathname.length()-1; spos>=0; spos-- ) {
        lChar32 ch = pathname[spos];
        if ( ch=='\\' || ch=='/' ) {
            break;
        }
    }
    if ( spos>=0 ) {
        path = pathname.substr( 0, spos+1 );
        name = pathname.substr( spos+1, pathname.length()-spos-1 );
    } else {
        path.clear();
        name = pathname;
    }
}

CRBookmark * CRFileHistRecord::setShortcutBookmark( int shortcut, ldomXPointer ptr )
{
    if ( ptr.isNull() )
        return NULL;
    CRBookmark * bmk = new CRBookmark( ptr );
    bmk->setType( bmkt_pos );
    bmk->setShortcut( shortcut );
    for ( int i=0; i<_bookmarks.length(); i++ ) {
        if ( _bookmarks[i]->getShortcut() == shortcut ) {
            _bookmarks[i] = bmk;
            return bmk;
        }
    }
    _bookmarks.insert( 0, bmk );
    return bmk;
}

CRBookmark * CRFileHistRecord::getShortcutBookmark( int shortcut )
{
    for ( int i=0; i<_bookmarks.length(); i++ ) {
        if ( _bookmarks[i]->getShortcut() == shortcut && _bookmarks[i]->getType() == bmkt_pos )
            return _bookmarks[i];
    }
    return NULL;
}

#define MAX_SHORTCUT_BOOKMARKS 64

/// returns first available placeholder for new bookmark, -1 if no more space
int CRFileHistRecord::getLastShortcutBookmark()
{
    int last = -1;
    for ( int i=0; i<_bookmarks.length(); i++ ) {
        if ( _bookmarks[i]->getShortcut()>0 && _bookmarks[i]->getShortcut() > last && _bookmarks[i]->getShortcut() < MAX_SHORTCUT_BOOKMARKS
                && _bookmarks[i]->getType() == bmkt_pos )
            last = _bookmarks[i]->getShortcut();
    }
    return last;
}

/// returns first available placeholder for new bookmark, -1 if no more space
int CRFileHistRecord::getFirstFreeShortcutBookmark()
{
    //int last = -1;
    char flags[MAX_SHORTCUT_BOOKMARKS+1] = { 0 };
    for ( int i=0; i<_bookmarks.length(); i++ ) {
        if ( _bookmarks[i]->getShortcut()>0 && _bookmarks[i]->getShortcut() < MAX_SHORTCUT_BOOKMARKS && _bookmarks[i]->getType() == bmkt_pos )
            flags[ _bookmarks[i]->getShortcut() ] = 1;
    }
    for ( int j=1; j<MAX_SHORTCUT_BOOKMARKS; j++ ) {
        if ( flags[j]==0 )
            return j;
    }
    return -1;
}

int CRFileHist::findEntry( const lString32 & fname, const lString32 & fpath, lvsize_t sz ) const
{
    // the file itself first: a copy in another folder has the same name and size
    for ( int i=0; i<_records.length(); i++ ) {
        CRFileHistRecord * rec = _records[i];
        if ( rec->getFileSize() == sz && rec->getFileName() == fname && rec->getFilePath() == fpath )
            return i;
    }
    for ( int i=0; i<_records.length(); i++ ) {
        CRFileHistRecord * rec = _records[i];
        if ( rec->getFileName().compare(fname) )
            continue;
        if ( rec->getFileSize()!=sz ) {
            CRLog::warn("CRFileHist::findEntry() Filename matched %s but sizes are different %d!=%d", LCSTR(fname), sz, rec->getFileSize() );
            continue;
        }
        return i;
    }
    return -1;
}

bool CRFileHist::renamedTo( const lString32 & fpathname, const lString32 & fingerprint )
{
    if ( fingerprint.empty() )
        return false;
    lString32 name;
    lString32 path;
    splitFName( fpathname, path, name );
    // a book the history has under this name is that book, or another one of the same name
    for ( int i=0; i<_records.length(); i++ )
        if ( _records[i]->getFileName() == name )
            return false;
    for ( int i=0; i<_records.length(); i++ ) {
        CRFileHistRecord * rec = _records[i];
        if ( rec->getFingerprint() != fingerprint )
            continue;
        if ( LVFileExists( rec->getFilePathName() ) )
            continue;
        CRLog::info("history: %s is the book read as %s: its record takes the new name",
                    LCSTR(fpathname), LCSTR(rec->getFilePathName()));
        dropped( rec->getFileName(), rec->getFileSize() );
        rec->setFileName( name );
        rec->setFilePath( path );
        // the new name may be one this book had before in this run of the program (renamed and
        // renamed back): it is a name of the history again
        const lString32 key = droppedKey( name, rec->getFileSize() );
        for ( int k=_dropped.length()-1; k>=0; k-- )
            if ( _dropped[k] == key )
                _dropped.erase( k, 1 );
        return true;
    }
    return false;
}

int CRFileHist::placed( const lString32 & from, const lString32 & to, bool copy )
{
    int changed = 0;
    const lString32 inside = from + "@/";
    // The records that go along, told before any of them has a new path. A path may have two: the book that is
    // there and, hidden, one it has replaced, kept for its citations: that one is not the file that moves.
    LVArray<int> goes;
    for ( int i=0; i<_records.length(); i++ ) {
        int go = 1;
        for ( int k=0; k<_records.length() && go && _records[i]->isHidden(); k++ )
            if ( !_records[k]->isHidden() && _records[k]->getFilePathName() == _records[i]->getFilePathName() )
                go = 0;
        goes.add( go );
    }
    // Two that go along do not replace each other: a file put in place of another one by a computer leaves two
    // records that are both seen.
    LVArray<CRFileHistRecord *> placedNow;
    for ( int i=0, was=0; i<_records.length(); i++, was++ ) {
        CRFileHistRecord * rec = _records[i];
        if ( !goes[was] )
            continue;
        const lString32 full = rec->getFilePathName();
        lString32 target;
        if ( full == from )
            target = to;
        else if ( full.startsWith( inside ) )
            target = to + full.substr( from.length() );
        else
            continue;
        lString32 name, path;
        splitFName( target, path, name );
        CRFileHistRecord * placedRecord = copy ? new CRFileHistRecord( *rec ) : rec;
        if ( !copy )
            // the history of another copy of the program may write it under the old name
            dropped( rec->getFileName(), rec->getFileSize() );
        placedRecord->setFileName( name );
        placedRecord->setFilePath( path );
        const lString32 key = droppedKey( name, rec->getFileSize() );
        for ( int k=_dropped.length()-1; k>=0; k-- )
            if ( _dropped[k] == key )
                _dropped.erase( k, 1 );
        if ( copy )
            _records.insert( ++i, placedRecord );
        placedNow.add( placedRecord );
        // the file that was there is replaced; citations are not lost with it: those of the same
        // book (the size tells) go to the record, another book keeps a record of its own for them
        for ( int k=_records.length()-1; k>=0; k-- ) {
            CRFileHistRecord * old = _records[k];
            if ( old == placedRecord || old == rec || old->getFilePathName() != target )
                continue;
            bool together = false;
            for ( int j=0; j<placedNow.length() && !together; j++ )
                together = placedNow[j] == old;
            if ( together )
                continue;
            if ( old->quoteCount() > 0 && old->getFileSize() != placedRecord->getFileSize() ) {
                old->forgetPlace();
                continue;
            }
            placedRecord->takeQuotes( old );
            old->setFileName( lString32::empty_str );
        }
        changed++;
    }
    for ( int k=_records.length()-1; k>=0; k-- )
        if ( _records[k]->getFileName().empty() )
            _records.erase( k, 1 );
    return changed;
}

void CRFileHist::makeTop( int index )
{
    if ( index<=0 || index>=_records.length() )
        return;
    CRFileHistRecord * rec = _records[index];
    for ( int i=index; i>0; i-- )
        _records[i] = _records[i-1];
    _records[0] = rec;
}

CRFileHistRecord* CRFileHist::getRecord(const lString32 &fileName, size_t fileSize)
{
    lString32 name;
    lString32 path;
    splitFName( fileName, path, name );
    int index = findEntry( name, path, (lvsize_t)fileSize );
    if ( index>=0 ) {
        return _records[index];
    }
    return NULL;
}

int CRFileHistRecord::quoteCount() const
{
    int count = 0;
    for ( int i=0; i<_bookmarks.length(); i++ )
        if ( _bookmarks[i]->isQuote() )
            count++;
    return count;
}

void CRFileHistRecord::takeQuotes( CRFileHistRecord * from )
{
    for ( int i=0; i<from->_bookmarks.length(); i++ ) {
        CRBookmark * quote = from->_bookmarks[i];
        bool known = !quote->isQuote();
        for ( int k=0; k<_bookmarks.length() && !known; k++ )
            known = _bookmarks[k]->isQuote() && _bookmarks[k]->getPosText() == quote->getPosText()
                    && _bookmarks[k]->getStartPos() == quote->getStartPos();
        if ( !known )
            _bookmarks.add( new CRBookmark( *quote ) );
    }
}

void CRFileHistRecord::forgetPlace()
{
    _lastpos = CRBookmark();
    for ( int i=_bookmarks.length()-1; i>=0; i-- )
        if ( !_bookmarks[i]->isQuote() )
            _bookmarks.erase( i, 1 );
}

void CRFileHistRecord::setLastPos( CRBookmark * bmk )
{
    _lastpos = *bmk;
}

bool CRFileHistRecord::convertBookmarks(ldomDocument *doc, int newDOMversion)
{
    // The last reading position is stored separately from explicit bookmarks.
    // Every pointer is staged before the history is modified. A pointer that is not found in the
    // tree of the old version is kept as it is: it is found in no tree, and one such bookmark must
    // not stop the book from being opened or leave the other positions unconverted.
    int documentVersion = doc->getDOMVersionRequested();
    LVArray<lString32> starts, ends;
    for (int i = -1; i < _bookmarks.length(); ++i) {
        CRBookmark *bmk = i < 0 ? &_lastpos : _bookmarks[i];
        lString32 positions[2] = {bmk->getStartPos(), bmk->getEndPos()};
        for (int j = 0; j < 2; ++j) {
            if (positions[j].empty()) continue;
            doc->setDOMVersionRequested(getDOMversion());
            ldomXPointer ptr = doc->createXPointer(positions[j]);
            if (ptr.isNull()) {
                CRLog::warn("history: pointer %s is not found in the book, kept as it is", LCSTR(positions[j]));
                continue;
            }
            doc->setDOMVersionRequested(newDOMversion);
            lString32 converted = ptr.toString();
            if (!converted.empty())
                positions[j] = converted;
        }
        starts.add(positions[0]);
        ends.add(positions[1]);
    }
    doc->setDOMVersionRequested(documentVersion);
    for (int i = -1; i < _bookmarks.length(); ++i) {
        CRBookmark *bmk = i < 0 ? &_lastpos : _bookmarks[i];
        bmk->setStartPos(starts[i+1]);
        bmk->setEndPos(ends[i+1]);
    }
    setDOMversion(newDOMversion);
    return true;
}

lString32 CRBookmark::getChapterName( ldomXPointer ptr )
{
    //CRLog::trace("CRBookmark::getChapterName()");
	lString32 chapter;
	int lastLevel = -1;
	bool foundAnySection = false;
    lUInt16 section_id = ptr.getNode()->getDocument()->getElementNameIndex( U"section" );
	if ( !ptr.isNull() )
	{
		ldomXPointerEx p( ptr );
		p.nextText();
		while ( !p && !p.isNull() ) {
			if ( !p.prevElement() )
				break;
            bool foundSection = p.findElementInPath( section_id ) > 0;
            //(p.toString().pos("section") >=0 );
            foundAnySection = foundAnySection || foundSection;
            if ( !foundSection && foundAnySection )
                continue;
			lString32 nname = p.getNode()->getNodeName();
            if ( !nname.compare("title") || !nname.compare("h1") || !nname.compare("h2")  || !nname.compare("h3") ) {
				if ( lastLevel!=-1 && p.getLevel()>=lastLevel )
					continue;
				lastLevel = p.getLevel();
				if ( !chapter.empty() )
                    chapter = " / " + chapter;
				chapter = p.getText(' ') + chapter;
				if ( !p.parent() )
					break;
			}
		}
	}
	return chapter;
}

CRFileHistRecord * CRFileHist::savePosition( lString32 fpathname, size_t sz,
                            const lString32 & title,
                            const lString32 & author,
                            const lString32 & series,
                            ldomXPointer ptr )
{
    //CRLog::trace("CRFileHist::savePosition");
    lString32 name;
	lString32 path;
    splitFName( fpathname, path, name );
    CRBookmark bmk( ptr );
    //CRLog::trace("Bookmark created");
    int index = findEntry( name, path, (lvsize_t)sz );
    //CRLog::trace("findEntry exited");
    if ( index>=0 ) {
        makeTop( index );
        _records[0]->setLastPos( &bmk );
        _records[0]->setLastTime( (time_t)time(0) );
        _records[0]->setUnlisted( false );
        return _records[0];
    }
    CRFileHistRecord * rec = new CRFileHistRecord();
    rec->setTitle( title );
    rec->setAuthor( author );
    rec->setSeries( series );
    rec->setFileName( name );
    rec->setFilePath( path );
    rec->setFileSize( (lvsize_t)sz );
    rec->setLastPos( &bmk );
    rec->setLastTime( (time_t)time(0) );
    rec->setDOMversion( gDOMVersionCurrent );

    _records.insert( 0, rec );
    //CRLog::trace("CRFileHist::savePosition - exit");
    return rec;
}

CRFileHistRecord * CRFileHist::savePagesPlace( const lString32 & fpathname, lvsize_t sz, int page, int percent )
{
    lString32 name;
    lString32 path;
    splitFName( fpathname, path, name );
    int index = findEntry( name, path, sz );
    // the same name and size in another folder: this file, moved by other means, or a copy, which keeps its own record
    if ( index >= 0 && _records[index]->getFilePath() != path && LVFileExists( _records[index]->getFilePathName() ) )
        index = -1;
    if ( index >= 0 ) {
        makeTop( index );
    } else {
        CRFileHistRecord * rec = new CRFileHistRecord();
        rec->setFileName( name );
        rec->setFileSize( sz );
        rec->setDOMversion( gDOMVersionCurrent );
        _records.insert( 0, rec );
    }
    _records[0]->setFilePath( path );
    CRBookmark place;
    place.setType( bmkt_lastpos );
    place.setStartPos( cs32("#page ") + lString32::itoa( page ) );
    place.setPercent( percent );
    _records[0]->setLastPos( &place );
    _records[0]->setLastTime( (time_t)time(0) );
    _records[0]->setUnlisted( false );
    return _records[0];
}

ldomXPointer CRFileHist::restorePosition( ldomDocument * doc, lString32 fpathname, size_t sz, int * lostPercent )
{
    if ( lostPercent )
        *lostPercent = -1;
    lString32 name;
    lString32 path;
    splitFName( fpathname, path, name );
    int index = findEntry( name, path, (lvsize_t)sz );
    if ( index>=0 ) {
        makeTop( index );
        CRBookmark * last = _records[0]->getLastPos();
        ldomXPointer pos = doc->createXPointer( last->getStartPos() );
        // The pointer is not one of this document: the book was laid out another way when it was
        // kept (another version of the program builds another tree of a page of bad HTML), or the
        // pointer cannot be read. The percent kept with it still tells the place.
        if ( pos.isNull() && lostPercent && !last->getStartPos().empty() )
            *lostPercent = last->getPercent();
        return pos;
    }
    return ldomXPointer();
}

CRBookmark::CRBookmark (ldomXPointer ptr )
: _startpos(lString32::empty_str)
, _endpos(lString32::empty_str)
, _percent(0)
, _type(0)
, _shortcut(0)
, _postext(lString32::empty_str)
, _titletext(lString32::empty_str)
, _commenttext(lString32::empty_str)
, _timestamp(time_t(0))
, _page(0)
{
    //
    if ( ptr.isNull() )
        return;

    //CRLog::trace("CRBookmark::CRBookmark() started");
    lString32 path;

    //CRLog::trace("CRBookmark::CRBookmark() calling ptr.toPoint");
    lvPoint pt = ptr.toPoint();
    //CRLog::trace("CRBookmark::CRBookmark() calculating percent");
    ldomDocument * doc = ptr.getNode()->getDocument();
    int h = doc->getFullHeight();
    if ( pt.y > 0 && h > 0 ) {
        if ( pt.y < h ) {
            _percent = (int)((lInt64)pt.y * 10000 / h);
        } else {
            _percent = 10000;
        }
    }
    //CRLog::trace("CRBookmark::CRBookmark() calling getChaptername");
	setTitleText( CRBookmark::getChapterName( ptr ) );
    _startpos = ptr.toString();
    //CRLog::debug("new Xpath: %s, old Xpath: %s", LCSTR(_startpos), LCSTR(ptr.toString(XPATH_USE_NAMES)));
    _timestamp = (time_t)time(0);
    lvPoint endpt = pt;
    endpt.y += 100;
    //CRLog::trace("CRBookmark::CRBookmark() creating xpointer for endp");
    ldomXPointer endptr = doc->createXPointer( endpt );
    //CRLog::trace("CRBookmark::CRBookmark() finished");
}


lString32 CRFileHistRecord::getLastTimeString( bool longFormat )
{

    time_t t = getLastTime();
    tm * bt = localtime(&t);
    char str[20];
    if ( !longFormat )
        sprintf(str, "%02d.%02d.%04d", bt->tm_mday, 1+bt->tm_mon, 1900+bt->tm_year );
    else
        sprintf(str, "%02d.%02d.%04d %02d:%02d", bt->tm_mday, 1+bt->tm_mon, 1900+bt->tm_year, bt->tm_hour, bt->tm_min);
    return Utf8ToUnicode( lString8( str ) );
}


#define START_TAG            "# start record"
#define END_TAG              "# end record"
#define START_TAG_BYTES      "# start record\n"
#define END_TAG_BYTES        "# end record\n"
#define ACTION_TAG           "ACTION"
#define ACTION_DELETE_TAG    "DELETE"
#define ACTION_UPDATE_TAG    "UPDATE"
#define FILE_TAG             "FILE"
#define TYPE_TAG             "TYPE"
#define START_POS_TAG        "STARTPOS"
#define END_POS_TAG          "ENDPOS"
#define TIMESTAMP_TAG        "TIMESTAMP"
#define PERCENT_TAG          "PERCENT"
#define SHORTCUT_TAG         "SHORTCUT"
#define TITLE_TEXT_TAG       "TITLETEXT"
#define POS_TEXT_TAG         "POSTEXT"
#define COMMENT_TEXT_TAG     "COMMENTTEXT"

static lString8 encodeText(lString32 text32) {
    if (text32.empty())
        return lString8::empty_str;
    lString8 text = UnicodeToUtf8(text32);
    lString8 buf;
    for (int i=0; i<text.length(); i++) {
        char ch = text[i];
        switch (ch) {
        case '\\':
            buf << "\\\\";
            break;
        case '\n':
            buf << "\\n";
            break;
        case '\r':
            buf << "\\r";
            break;
        case '\t':
            buf << "\\t";
            break;
        default:
            buf << ch;
            break;
        }
    }
    return buf;
}

static lString32 decodeText(lString8 text) {
    if (text.empty())
        return lString32::empty_str;
    lString8 buf;
    bool lastControl = false;
    for (int i=0; i<text.length(); i++) {
        char ch = buf[i];
        if (lastControl) {
            switch (ch) {
            case 'r':
                buf.append(1, '\r');
                break;
            case 'n':
                buf.append(1, '\n');
                break;
            case 't':
                buf.append(1, '\t');
                break;
            default:
                buf.append(1, ch);
                break;
            }
            lastControl = false;
            continue;
        }
        if (ch == '\\') {
            lastControl = true;
            continue;
        }
        buf.append(1, ch);
    }
    return Utf8ToUnicode(buf);
}

static int findBytes(lChar8 * buf, int start, int end, const lChar8 * pattern) {
    int len = lStr_len(pattern);
    for (int i = start; i <= end - len; i++) {
        int j = 0;
        for (; j < len; j++) {
            if (buf[i+j] != pattern[j])
                break;
        }
        if (j == len)
            return i;
    }
    return -1;
}

ChangeInfo::ChangeInfo(CRBookmark * bookmark, lString32 fileName, bool deleted)
    : _bookmark(bookmark ? new CRBookmark(*bookmark) : NULL), _fileName(fileName), _deleted(deleted)
{
    _timestamp = bookmark && bookmark->getTimestamp() > 0 ? bookmark->getTimestamp() : (time_t)time(0);
}

lString8 ChangeInfo::toString() {
    lString8 buf;
    buf << START_TAG << "\n";
    buf << FILE_TAG << "=" << encodeText(_fileName) << "\n";
    buf << ACTION_TAG << "=" << (_deleted ? ACTION_DELETE_TAG : ACTION_UPDATE_TAG) << "\n";
    buf << TIMESTAMP_TAG << "=" << fmt::decimal(_timestamp * 1000) << "\n";
    if (_bookmark) {
        buf << TYPE_TAG << "=" << fmt::decimal(_bookmark->getType()) << "\n";
        buf << START_POS_TAG << "=" << encodeText(_bookmark->getStartPos()) << "\n";
        buf << END_POS_TAG << "=" << encodeText(_bookmark->getEndPos()) << "\n";
        buf << PERCENT_TAG << "=" << fmt::decimal(_bookmark->getPercent()) << "\n";
        buf << SHORTCUT_TAG << "=" << fmt::decimal(_bookmark->getShortcut()) << "\n";
        buf << TITLE_TEXT_TAG << "=" << encodeText(_bookmark->getTitleText()) << "\n";
        buf << POS_TEXT_TAG << "=" << encodeText(_bookmark->getPosText()) << "\n";
        buf << COMMENT_TEXT_TAG << "=" << encodeText(_bookmark->getCommentText()) << "\n";
    }
    buf << END_TAG << "\n";
    return buf;
}

ChangeInfo * ChangeInfo::fromString(lString8 s) {
    lString8Collection rows(s, cs8("\n"));
    if (rows.length() < 3 || rows[0] != START_TAG || rows[rows.length() - 1] != END_TAG)
        return NULL;
    ChangeInfo * ci = new ChangeInfo();
    CRBookmark bmk;
    for (int i=1; i<rows.length() - 1; i++) {
        lString8 row = rows[i];
        int p = row.pos("=");
        if (p<1)
            continue;
        lString8 name = row.substr(0, p);
        lString8 value = row.substr(p + 1);
        if (name == ACTION_TAG) {
            ci->_deleted = (value == ACTION_DELETE_TAG);
        } else if (name == FILE_TAG) {
            ci->_fileName = decodeText(value);
        } else if (name == TYPE_TAG) {
            bmk.setType(value.atoi());
        } else if (name == START_POS_TAG) {
            bmk.setStartPos(decodeText(value));
        } else if (name == END_POS_TAG) {
            bmk.setEndPos(decodeText(value));
        } else if (name == TIMESTAMP_TAG) {
            ci->_timestamp = value.atoi64() / 1000;
            bmk.setTimestamp(ci->_timestamp);
        } else if (name == PERCENT_TAG) {
            bmk.setPercent(value.atoi());
        } else if (name == SHORTCUT_TAG) {
            bmk.setShortcut(value.atoi());
        } else if (name == TITLE_TEXT_TAG) {
            bmk.setTitleText(decodeText(value));
        } else if (name == POS_TEXT_TAG) {
            bmk.setPosText(decodeText(value));
        } else if (name == COMMENT_TEXT_TAG) {
            bmk.setCommentText(decodeText(value));
        }
    }
    if (bmk.isValid())
        ci->_bookmark = new CRBookmark(bmk);
    if (ci->_fileName.empty() || ci->_timestamp == 0 || (!ci->_bookmark && !ci->_deleted)) {
        delete ci;
        return NULL;
    }
    return ci;
}

ChangeInfo * ChangeInfo::fromBytes(lChar8 * buf, int start, int end) {
    lString8 s(buf + start, end - start);
    return fromString(s);
}

bool ChangeInfo::findNextRecordBounds(lChar8 * buf, int start, int end, int & recordStart, int & recordEnd) {
    int startTagPos = findBytes(buf, start, end, START_TAG_BYTES);
    if (startTagPos < 0)
        return false;
    int endTagPos = findBytes(buf, startTagPos, end, END_TAG_BYTES);
    if (endTagPos < 0)
        return false;
    recordStart = startTagPos;
    recordEnd = endTagPos + lStr_len(END_TAG_BYTES);
    return true;
}
