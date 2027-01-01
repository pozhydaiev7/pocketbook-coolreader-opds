/***************************************************************************
 *   CoolReader engine                                                     *
 *   Copyright (C) 2007,2009-2012 Vadim Lopatin <coolreader.org@gmail.com> *
 *   Copyright (C) 2020 Konstantin Potapov <pkbo@users.sourceforge.net>    *
 *   Copyright (C) 2020 Aleksey Chernov <valexlin@gmail.com>               *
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
 * \file hist.h
 * \brief file history and bookmarks container
 */

#ifndef HIST_H_INCLUDED
#define HIST_H_INCLUDED

#include "lvptrvec.h"
#include "lvstring.h"
#include "lvstring32collection.h"
#include <time.h>

enum bmk_type {
    bmkt_lastpos,
    bmkt_pos,
    bmkt_comment,
    bmkt_correction
};

class CRBookmark {
private:
    lString32 _startpos;
    lString32 _endpos;
    int       _percent;
    int       _type;
	int       _shortcut;
    lString32 _postext;
    lString32 _titletext;
    lString32 _commenttext;
    time_t    _timestamp;
    int       _page;
public:
	static lString32 getChapterName( ldomXPointer p );

    // fake bookmark for range
    CRBookmark(lString32 startPos,lString32 endPos)
                : _startpos(startPos)
    , _endpos(endPos)
    , _percent(0)
    , _type(0)
        , _shortcut(0)
    , _postext(lString32::empty_str)
    , _titletext(lString32::empty_str)
    , _commenttext(lString32::empty_str)
    , _timestamp(time_t(0))
    ,_page(0)
    {
    }
    CRBookmark(const CRBookmark & v )
    : _startpos(v._startpos)
    , _endpos(v._endpos)
    , _percent(v._percent)
    , _type(v._type)
	, _shortcut(v._shortcut)
    , _postext(v._postext)
    , _titletext(v._titletext)
    , _commenttext(v._commenttext)
    , _timestamp(v._timestamp)
    , _page(v._page)
    {
    }
    CRBookmark & operator = (const CRBookmark & v )
    {
        _startpos = v._startpos;
        _endpos = v._endpos;
        _percent = v._percent;
        _type = v._type;
		_shortcut = v._shortcut;
        _postext = v._postext;
        _titletext = v._titletext;
        _commenttext = v._commenttext;
        _timestamp = v._timestamp;
        _page = v._page;
        return *this;
    }
    CRBookmark() : _percent(0), _type(0), _shortcut(0), _timestamp(0), _page(0) { }
    CRBookmark ( ldomXPointer ptr );
    lString32 getStartPos() { return _startpos; }
    lString32 getEndPos() { return _endpos; }
    lString32 getPosText() { return _postext; }
    lString32 getTitleText() { return _titletext; }
    lString32 getCommentText() { return _commenttext; }
    int getShortcut() { return _shortcut; }
    int getType() { return _type; }
    int getPercent() { return _percent; }
    bool isQuote() const { return _type == bmkt_comment || _type == bmkt_correction; }
    time_t getTimestamp() { return _timestamp; }
    void setStartPos(const lString32 & s ) { _startpos = s; }
    void setEndPos(const lString32 & s ) { _endpos = s; }
    void setPosText(const lString32 & s ) { _postext= s; }
    void setTitleText(const lString32 & s ) { _titletext = s; }
    void setCommentText(const lString32 & s ) { _commenttext = s; }
    void setType( int n ) { _type = n; }
    void setShortcut( int n ) { _shortcut = n; }
    void setPercent( int n ) { _percent = n; }
    void setTimestamp( time_t t ) { _timestamp = t; }
    void setBookmarkPage( int page ) { _page = page; }
    int getBookmarkPage() { return _page; }
    bool isValid() {
        if (_type < bmkt_lastpos || _type >bmkt_correction)
            return false;
        if (_startpos.empty())
            return false;
        if ((_type == bmkt_comment || _type == bmkt_correction) && _endpos.empty())
            return false;
        return true;
    }
};

/// bookmark/position change info for synchronization/replication
class ChangeInfo {
    CRBookmark * _bookmark;
    lString32 _fileName;
    bool _deleted;
    time_t _timestamp;

public:
    ChangeInfo() : _bookmark(NULL), _deleted(false), _timestamp(0) {
    }

    ChangeInfo(CRBookmark * bookmark, lString32 fileName, bool deleted);

    ~ChangeInfo() {
        if (_bookmark)
            delete _bookmark;
    }

    CRBookmark * getBookmark() { return _bookmark; }

    lString32 getFileName() { return _fileName; }

    bool isDeleted() { return _deleted; }

    time_t getTimestamp() { return _timestamp; }

    lString8 toString();

    static ChangeInfo * fromString(lString8 s);

    static ChangeInfo * fromBytes(lChar8 * buf, int start, int end);

    static bool findNextRecordBounds(lChar8 * buf, int start, int end, int & recordStart, int & recordEnd);
};

class ChangeInfoList : public LVPtrVector<ChangeInfo> {

};

class CRFileHistRecord {
private:
    lString32 _fname;
    lString32 _fpath;
    lString32 _title;
    lString32 _author;
    lString32 _series;
    lvpos_t   _size;
    int       _domVersion;
    // What the file holds, told by parts of it (the program gives it: on PocketBook the digest
    // the position sync names a book by). A book whose file was given another name is found by
    // it (CRFileHist::renamedTo). Empty when it was never asked for.
    lString32 _fingerprint;
    // the reader took the book out of the lists of the recent ones; until it is read again
    bool _unlisted;
    LVPtrVector<CRBookmark> _bookmarks;
    CRBookmark _lastpos;
public:
    /// returns first available placeholder for new bookmark, -1 if no more space
    int getLastShortcutBookmark();
    /// returns first available placeholder for new bookmark, -1 if no more space
    int getFirstFreeShortcutBookmark();
    CRBookmark * setShortcutBookmark( int shortcut, ldomXPointer ptr );
    CRBookmark * getShortcutBookmark( int shortcut );
    time_t getLastTime() { return _lastpos.getTimestamp(); }
    lString32 getLastTimeString( bool longFormat=false );
    void setLastTime( time_t t ) { _lastpos.setTimestamp(t); }
    LVPtrVector<CRBookmark>  & getBookmarks() { return _bookmarks; }
    /// The citations of the book: the comments and the corrections, not the bookmarks.
    int quoteCount() const;
    /// The book was taken out of the recent ones by the reader, its citations stay: the place of
    /// reading and the bookmarks go. Such a record is hidden (isHidden) until the book is read again.
    void forgetPlace();
    /// The citations of another record of the same book that are not here yet.
    void takeQuotes( CRFileHistRecord * from );
    bool isHidden() { return _lastpos.getTimestamp() == 0 && _lastpos.getStartPos().empty() && quoteCount() > 0; }
    CRBookmark * getLastPos() { return &_lastpos; }
    void setLastPos( CRBookmark * bmk );
    lString32 getTitle() { return _title; }
    lString32 getAuthor() { return _author; }
    lString32 getSeries() { return _series; }
    lString32 getFileName() { return _fname; }
    lString32 getFilePath() { return _fpath; }
    lString32 getFilePathName() { return _fpath + _fname; }
    lvpos_t   getFileSize() const { return _size; }
    int getDOMversion() const { return _domVersion; }
    lString32 getFingerprint() const { return _fingerprint; }
    void setFingerprint( const lString32 & s ) { _fingerprint = s; }
    /// Taken out of the recent books: its place, bookmarks and citations stay, the lists do not show it
    /// (CRFileHist::isRecent) until it is read again (savePosition, savePagesPlace).
    bool isUnlisted() const { return _unlisted; }
    void setUnlisted( bool value ) { _unlisted = value; }
    void setTitle( const lString32 & s ) { _title = s; }
    void setAuthor( const lString32 & s ) { _author = s; }
    void setSeries( const lString32 & s ) { _series = s; }
    void setFileName( const lString32 & s ) { _fname = s; }
    void setFilePath( const lString32 & s ) { _fpath = s; }
    void setFileSize( lvsize_t sz ) { _size = sz; }
    void setDOMversion( int v ) { _domVersion = v; }
    bool convertBookmarks(ldomDocument * doc, int newDOMversion);
    CRFileHistRecord()
        : _size(0), _domVersion(20171225), _unlisted(false)
    {
    }
    CRFileHistRecord( const CRFileHistRecord & v)
        : _fname(v._fname)
        , _fpath(v._fpath)
        , _title(v._title)
        , _author(v._author)
        , _series(v._series)
        , _size(v._size)
        , _fingerprint(v._fingerprint)
        , _unlisted(v._unlisted)
        , _bookmarks(v._bookmarks)
        , _lastpos(v._lastpos)
        , _domVersion(v._domVersion)
    {
    }
    ~CRFileHistRecord()
    {
    }
};


class CRFileHist {
private:
    LVPtrVector<CRFileHistRecord> _records;
    // the records taken out of the history for good by this copy of the program (drop, dropped):
    // the name and the size of each, not taken back from the file
    lString32Collection _dropped;
    bool isDropped( CRFileHistRecord * rec );
    /// the history kept here has a record of this very file: the name, the size and the folder
    bool hasRecordOfFile( CRFileHistRecord * rec ) const;
    /// the record of `file` gives way to `mine`, the one of the book open here
    bool givesWay( CRFileHistRecord * rec, const CRFileHist & file, CRFileHistRecord * mine ) const;
    int findEntry( const lString32 & fname, const lString32 & fpath, lvsize_t sz ) const;
    void makeTop( int index );
public:
    /// The oldest books go when there are more than maxItems+1, but for those with citations: with the
    /// record of a book its citations were lost.
    void limit( int maxItems )
    {
        for ( int i=_records.length()-1; i>maxItems; i-- ) {
            if ( _records[i]->quoteCount() == 0 )
                _records.erase( i, 1 );
        }
    }
    /// The books of the lists of the recent ones: not those kept for their citations alone, which are
    /// hidden or stand beyond the limit, and not those the reader took out of the lists.
    bool isRecent( int index ) { return index >= 0 && index < _records.length() && index <= 32 && !_records[index]->isHidden() && !_records[index]->isUnlisted(); }
    /// The book read before the one that is open (the first record); 0 when there is none.
    int previousBook()
    {
        for ( int i=1; i<_records.length(); i++ )
            if ( isRecent( i ) )
                return i;
        return 0;
    }
    LVPtrVector<CRFileHistRecord> & getRecords() { return _records; }
    CRFileHistRecord* getRecord(const lString32 & fileName, size_t fileSize );
    bool loadFromStream( LVStreamRef stream );
    /// The firmware keeps a copy of the program for every book that was opened and left by the
    /// Home key, each with the history as it was when that copy started; every copy writes the
    /// whole file. A copy written last took back what the others had written: the position of a
    /// book just read was lost when an older copy ended after it (all of them end when the reader
    /// is turned off). So a copy is trusted with the record of the book it has open only (`mine`,
    /// NULL when it has none): that record goes first, the records of the other books are taken
    /// from `file`, the history file as it is now. At most maxItems+1 records, as limit() leaves.
    bool saveMergedToStream( LVStream * stream, CRFileHist & file, CRFileHistRecord * mine, int maxItems );
    /// The same for the list kept in memory: `mine` stays, the records of the other books are
    /// those of `file`, which is left empty. The records of the other books kept before are
    /// deleted: nothing may point to them when this is called.
    void takeOthersFrom( CRFileHist & file, CRFileHistRecord * mine );
    /// The record is taken out of the history for good (the reader deleted it in the list of the
    /// recent books): it is not taken back from the file.
    void drop( int index );
    /// A record of this name and size was taken out of the history by other means.
    void dropped( const lString32 & name, lvpos_t size );
    /// A book of the history under another name: the history has no record of the name given,
    /// and has one of that fingerprint whose own file is gone (a file
    /// that is still there is a copy, with a place of its own). The record takes the new name and
    /// path, its old name is not taken back from the history file. True when a record was found.
    /// After an idea of Dmitrij Derjugin's PocketBook fork (dderugin/pocketbook-coolreader), where
    /// a book is known by the CRC of its whole file; here by the digest of 12 parts of it.
    /// The size of the file is not asked for: a book in an archive is kept with the name of the
    /// archive and the size of the book unpacked.
    bool renamedTo( const lString32 & fpathname, const lString32 & fingerprint );
    /// The file manager has moved, renamed or copied a book: its record takes the new path, or the
    /// copy gets a record of its own with the same place and bookmarks, next to that of the book (at
    /// the end of a full history it would be cut off at once; the oldest record goes instead). A book of an archive (path + "@/" + name)
    /// goes with the archive. A record of the file that was at the new path goes. Returns the
    /// number of the records changed or added.
    int placed( const lString32 & from, const lString32 & to, bool copy );
    bool saveToStream( LVStream * stream );
    CRFileHistRecord * savePosition( lString32 fpathname, size_t sz, 
        const lString32 & title,
        const lString32 & author,
        const lString32 & series,
        ldomXPointer ptr );
    /// A file read as its pages (a PDF or a DjVu), which no document of the engine stands for: its record goes first, with
    /// what was read of it. The place inside the file is kept by the window of the pages, not here.
    CRFileHistRecord * savePagesPlace( const lString32 & fpathname, lvsize_t sz, int page, int percent );
    /// The last position of the file. lostPercent gets -1, or, when the history has the file and the
    /// pointer of its position is not one of this document (a null pointer is returned), the percent
    /// kept with the pointer, 0..10000.
    ldomXPointer restorePosition(  ldomDocument * doc, lString32 fpathname, size_t sz, int * lostPercent = NULL );
    CRFileHist()
    {
    }
    ~CRFileHist()
    {
        clear();
    }
    void clear();
};

#endif //HIST_H_INCLUDED
