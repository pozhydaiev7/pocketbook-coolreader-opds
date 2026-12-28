//
// C++ Implementation: settings
//
// Description:
//
//
// Author: Vadim Lopatin <vadim.lopatin@coolreader.org>, (C) 2008
//
// Copyright: See COPYING file that comes with this distribution
//
//

/// define to show only battery
//#define NO_BATTERY_GAUGE 1

#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include <stdio.h>

#ifndef _WIN32
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#endif

#include "mainwnd.h"
#include "pb_textcolor.h"


#include <cri18n.h>
#include <cr3version.h>

#ifdef WITH_DICT
#include "dictdlg.h"
#endif
#include "numedit.h"
#include "linksdlg.h"
#include "tocdlg.h"
#include "bmkdlg.h"
#include "recentdlg.h"
#include "viewdlg.h"
#include "scrkbd.h"
#include "selnavig.h"

#include "citedlg.h"

#ifdef CR_POCKETBOOK
#include "cr3pocketbook.h"
#ifdef POCKETBOOK_PRO
#include "pb_kosync.h"
#endif
#include "pb_openwith.h"
#include <inkview.h>
#endif
#ifdef CR3_PAGEDOC
#include "pb_pageview.h"
#include "pb_pdfbook.h"
#endif


#define SECONDS_BEFORE_PROGRESS_BAR 2

// Layout of the open book (settings, font size, rotation): the wait icon is shown at once when
// the last layout of the book took LAYOUT_ICON_MIN_MS or, its time not known, the book has
// LAYOUT_ICON_MIN_PAGES pages; a shorter one would only add the time of drawing the icon.
// A layout that started without the icon gets it after LAYOUT_ICON_LATE_MS. Input made during
// a layout of LAYOUT_INPUT_STALE_MS or with the icon is reported as stale (onLayoutWaitEnd).
#define LAYOUT_ICON_MIN_MS 700
#define LAYOUT_ICON_MIN_PAGES 150
#define LAYOUT_ICON_LATE_MS 2000
#define LAYOUT_INPUT_STALE_MS 500

static long long layoutClockMs()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

// uncomment to trace document mem usage during load or format progress
//#define TRACE_DOC_MEM_STATS 1

DECL_DEF_CR_FONT_SIZES;

#define PROGRESS_ICON_FILE lString32("cr3_wait_icon.png")

/// Battery gauge icon for the page header; enlarged on high-density PocketBook screens.
static LVImageSourceRef batteryIcon( const char ** xpm )
{
    LVImageSourceRef img = LVCreateXPMImageSource( xpm );
#ifdef CR_POCKETBOOK
    int k = pbScaledSize(2); // 3 on high-density screens, 2 otherwise
    if ( k > 2 && !img.isNull() )
        img = LVCreateStretchFilledTransform( img, img->GetWidth() * k / 2, img->GetHeight() * k / 2,
                                              IMG_TRANSFORM_STRETCH, IMG_TRANSFORM_STRETCH );
#endif
    return img;
}

V3DocViewWin::V3DocViewWin( CRGUIWindowManager * wm, lString32 dataDir )
: CRViewDialog ( wm, lString32::empty_str, lString8::empty_str, lvRect(), false, false ), _dataDir(dataDir), _settingsSaveFailed(false), _historySaveFailed(false), _loadFileStart(0),
  _loadingFile(false), _layoutOfLoad(false), _layoutStart(0), _layoutWork(false), _layoutIcon(false), _lastLayoutMs(-1), _lastPageCount(0)
{
    CRLog::trace("V3DocViewWin()");
    LVArray<int> sizes( cr_font_sizes, sizeof(cr_font_sizes)/sizeof(int) );
	_fullscreen = true;
    _docview->setShowCover( true );
    _docview->setFontSizes( sizes, true );
    _docview->setCallback( this );
    _props = LVCreatePropsContainer();
    _newProps = _props;
    // TODO: move skin outside
    //lString32 skinfile = _dataDir;
    //LVAppendPathDelimiter( skinfile );
    //skinfile << U"skin";
    //lString8 s8 = UnicodeToLocal( skinfile );
    //CRLog::debug("Skin file is %s", s8.c_str() );
    //loadSkin( skinfile );

#define BATTERY_HEADER \
        "36 19 5 1", \
        "0 c #000000", \
        "X c #000000", \
        "o c #AAAAAA", \
        ". c #FFFFFF", \
        "  c None",


    LVRefVec<LVImageSource> icons;
    static const char * battery8[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        "....0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0000.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0000.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        "....0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        "   .0.XXXXXX.XXXXXX.XXXXXX.XXXXXX.0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery7[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        "....0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0000.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        ".0000.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        "....0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        "   .0.oooooo.XXXXXX.XXXXXX.XXXXXX.0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery6[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0........XXXXXX.XXXXXX.XXXXXX.0.",
        "....0........XXXXXX.XXXXXX.XXXXXX.0.",
        ".0000........XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0........XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0........XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0........XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0........XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0........XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0........XXXXXX.XXXXXX.XXXXXX.0.",
        ".0..0........XXXXXX.XXXXXX.XXXXXX.0.",
        ".0000........XXXXXX.XXXXXX.XXXXXX.0.",
        "....0........XXXXXX.XXXXXX.XXXXXX.0.",
        "   .0........XXXXXX.XXXXXX.XXXXXX.0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery5[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0........oooooo.XXXXXX.XXXXXX.0.",
        "....0........oooooo.XXXXXX.XXXXXX.0.",
        ".0000........oooooo.XXXXXX.XXXXXX.0.",
        ".0..0........oooooo.XXXXXX.XXXXXX.0.",
        ".0..0........oooooo.XXXXXX.XXXXXX.0.",
        ".0..0........oooooo.XXXXXX.XXXXXX.0.",
        ".0..0........oooooo.XXXXXX.XXXXXX.0.",
        ".0..0........oooooo.XXXXXX.XXXXXX.0.",
        ".0..0........oooooo.XXXXXX.XXXXXX.0.",
        ".0..0........oooooo.XXXXXX.XXXXXX.0.",
        ".0000........oooooo.XXXXXX.XXXXXX.0.",
        "....0........oooooo.XXXXXX.XXXXXX.0.",
        "   .0........oooooo.XXXXXX.XXXXXX.0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery4[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0...............XXXXXX.XXXXXX.0.",
        "....0...............XXXXXX.XXXXXX.0.",
        ".0000...............XXXXXX.XXXXXX.0.",
        ".0..0...............XXXXXX.XXXXXX.0.",
        ".0..0...............XXXXXX.XXXXXX.0.",
        ".0..0...............XXXXXX.XXXXXX.0.",
        ".0..0...............XXXXXX.XXXXXX.0.",
        ".0..0...............XXXXXX.XXXXXX.0.",
        ".0..0...............XXXXXX.XXXXXX.0.",
        ".0..0...............XXXXXX.XXXXXX.0.",
        ".0000...............XXXXXX.XXXXXX.0.",
        "....0...............XXXXXX.XXXXXX.0.",
        "   .0...............XXXXXX.XXXXXX.0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery3[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0...............oooooo.XXXXXX.0.",
        "....0...............oooooo.XXXXXX.0.",
        ".0000...............oooooo.XXXXXX.0.",
        ".0..0...............oooooo.XXXXXX.0.",
        ".0..0...............oooooo.XXXXXX.0.",
        ".0..0...............oooooo.XXXXXX.0.",
        ".0..0...............oooooo.XXXXXX.0.",
        ".0..0...............oooooo.XXXXXX.0.",
        ".0..0...............oooooo.XXXXXX.0.",
        ".0..0...............oooooo.XXXXXX.0.",
        ".0000...............oooooo.XXXXXX.0.",
        "....0...............oooooo.XXXXXX.0.",
        "   .0...............oooooo.XXXXXX.0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery2[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0......................XXXXXX.0.",
        "....0......................XXXXXX.0.",
        ".0000......................XXXXXX.0.",
        ".0..0......................XXXXXX.0.",
        ".0..0......................XXXXXX.0.",
        ".0..0......................XXXXXX.0.",
        ".0..0......................XXXXXX.0.",
        ".0..0......................XXXXXX.0.",
        ".0..0......................XXXXXX.0.",
        ".0..0......................XXXXXX.0.",
        ".0000......................XXXXXX.0.",
        "....0......................XXXXXX.0.",
        "   .0......................XXXXXX.0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery1[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0......................oooooo.0.",
        "....0......................oooooo.0.",
        ".0000......................oooooo.0.",
        ".0..0......................oooooo.0.",
        ".0..0......................oooooo.0.",
        ".0..0......................oooooo.0.",
        ".0..0......................oooooo.0.",
        ".0..0......................oooooo.0.",
        ".0..0......................oooooo.0.",
        ".0..0......................oooooo.0.",
        ".0000......................oooooo.0.",
        "....0......................oooooo.0.",
        "   .0......................oooooo.0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery0[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0.............................0.",
        "....0.............................0.",
        ".0000.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0000.............................0.",
        "....0.............................0.",
        "   .0.............................0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery_charge[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0.............................0.",
        "....0.............................0.",
        ".0000.............................0.",
        ".0..0................XX...........0.",
        ".0..0...............XXXXX.........0.",
        ".0..0..XXXX........XXXXXXXX.......0.",
        ".0..0....XXXXXX...XXXX...XXXXX....0.",
        ".0..0.......XXXXXXXXX.......XXXX..0.",
        ".0..0.........XXXXXX..............0.",
        ".0..0............XX...............0.",
        ".0000.............................0.",
        "....0.............................0.",
        "   .0.............................0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    static const char * battery_frame[] = {
        BATTERY_HEADER
        "   .................................",
        "   .0000000000000000000000000000000.",
        "   .0.............................0.",
        "   .0.............................0.",
        "....0.............................0.",
        ".0000.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0..0.............................0.",
        ".0000.............................0.",
        "....0.............................0.",
        "   .0.............................0.",
        "   .0.............................0.",
        "   .0000000000000000000000000000000.",
        "   .................................",
    };
    icons.add( batteryIcon( battery_charge ) );
//#ifdef NO_BATTERY_GAUGE
//    icons.add( batteryIcon( battery_frame ) );
//#else
    icons.add( batteryIcon( battery0 ) );
    icons.add( batteryIcon( battery1 ) );
    icons.add( batteryIcon( battery2 ) );
    icons.add( batteryIcon( battery3 ) );
    icons.add( batteryIcon( battery4 ) );
    icons.add( batteryIcon( battery5 ) );
    icons.add( batteryIcon( battery6 ) );
    icons.add( batteryIcon( battery7 ) );
    icons.add( batteryIcon( battery8 ) );
//#endif
    icons.add( batteryIcon( battery_frame ) );
    _docview->setBatteryIcons( icons );
    _wm->setBatteryIcons(icons);
    setAccelerators( _wm->getAccTables().get("main") );
}

/// on starting file loading
void V3DocViewWin::OnLoadFileStart( lString32 filename )
{
    _loadFileStart = time(NULL);
    _lastLayoutMs = -1;
    _lastPageCount = 0;
}

/// LVDocView::Render() is entered: the layout is checked and, when the settings changed, made again
void V3DocViewWin::OnRenderStart()
{
    _layoutStart = 0;
    _layoutOfLoad = _loadFileStart != 0;
    if ( _layoutOfLoad )
        return; // a book is being loaded: the loading progress covers its first layout
    _layoutStart = layoutClockMs();
    _layoutWork = false;
    _layoutIcon = false;
}

/// The engine found that the book has to be laid out again: the wait icon
void V3DocViewWin::layoutWorkStarted()
{
    if ( _layoutStart == 0 || _layoutWork )
        return;
    _layoutWork = true;
    if ( _lastLayoutMs >= LAYOUT_ICON_MIN_MS || ( _lastLayoutMs < 0 && _lastPageCount >= LAYOUT_ICON_MIN_PAGES ) ) {
        CRLog::info("layout: wait icon (last layout %d ms, %d pages)", _lastLayoutMs, _lastPageCount);
        _layoutIcon = true;
        _wm->showWaitIcon( PROGRESS_ICON_FILE );
    }
}

/// The engine reports the progress of a layout. One that started without the icon and takes
/// long gets it, once. No gauge: redrawn during the layout it made the e-ink screen blink.
void V3DocViewWin::layoutProgress()
{
    if ( _layoutStart == 0 )
        return;
    layoutWorkStarted();
    if ( _layoutIcon || layoutClockMs() - _layoutStart < LAYOUT_ICON_LATE_MS )
        return;
    _layoutIcon = true;
    _wm->showWaitIcon( PROGRESS_ICON_FILE );
}

/// LVDocView::Render() is done
void V3DocViewWin::OnRenderEnd()
{
    if ( _layoutOfLoad ) {
        _layoutOfLoad = false;
        // the first layout of a loaded book (not the preview of its first pages made while it is read)
        if ( !_loadingFile ) {
            _loadFileStart = 0;
            _lastPageCount = _docview->getPageCount();
        }
        return;
    }
    if ( _layoutStart == 0 )
        return;
    int ms = (int)(layoutClockMs() - _layoutStart);
    _layoutStart = 0;
    if ( !_layoutWork )
        return; // the layout was up to date
    _lastLayoutMs = ms;
    _lastPageCount = _docview->getPageCount();
    CRLog::info("layout: %d ms, %d pages%s", ms, _lastPageCount, _layoutIcon ? ", wait icon shown" : "");
    if ( _layoutIcon || ms >= LAYOUT_INPUT_STALE_MS ) {
        setDirty(); // the page is drawn over the icon
        onLayoutWaitEnd();
    }
    _layoutIcon = false;
}

/// node style update started: the first stage of a layout made again
void V3DocViewWin::OnNodeStylesUpdateStart()
{
    layoutWorkStarted();
}

/// node style update progress, called with values 0..100
void V3DocViewWin::OnNodeStylesUpdateProgress( int percent )
{
    CR_UNUSED(percent);
    layoutProgress();
}

/// format detection finished
void V3DocViewWin::OnLoadFileFormatDetected( doc_format_t fileFormat )
{
    CRLog::trace("OnLoadFileFormatDetected(%d)", (int)fileFormat);
    lString32 filename;

    lString32 dir = LVExtractPath(_fileName);

    int fb2Pos = _fileName.pos(lString32(U".fb2"));
    if (fb2Pos < 0)
        filename = dir + LVExtractFilenameWithoutExtension(_fileName);
    else
        filename = _fileName.substr(0, fb2Pos);
    filename += U".css";
    if (!loadCSS(filename)) {
        switch ( fileFormat ) {
        case doc_format_txt:
            filename = "txt.css";
            break;
        case doc_format_rtf:
            filename = "rtf.css";
            break;
        case doc_format_epub:
            filename = "epub.css";
            break;
        case doc_format_html:
            filename = "htm.css";
            break;
        case doc_format_chm:
            filename = "chm.css";
            break;
        case doc_format_doc:
            filename = "doc.css";
            break;
        default:
            filename = U"fb2.css"
            ;
        }

        CRLog::debug( "CSS file to load: %s", UnicodeToUtf8(filename).c_str() );
        if (LVFileExists(dir + filename)) {
            loadCSS( dir + filename );
        } else if (_cssDir.length() <= 0) {
            CRLog::debug("_cssDir is empty");
        } else if ( LVFileExists( _cssDir + filename ) ) {
            loadCSS( _cssDir + filename );
        } else if ( LVFileExists( _cssDir + "fb2.css" ) ) {
            loadCSS( _cssDir + "fb2.css" );
        }
    }
}

/// file loading is finished successfully - drawCoveTo() may be called there
void V3DocViewWin::OnLoadFileEnd()
{
}

/// file progress indicator, called with values 0..100
void V3DocViewWin::OnLoadFileProgress( int percent )
{
    CRLog::trace("OnLoadFileProgress(%d)", percent);
    time_t t = time(NULL);
    if ( t - _loadFileStart >= SECONDS_BEFORE_PROGRESS_BAR ) {
        showProgress(PROGRESS_ICON_FILE, 10+percent/2);
#ifdef TRACE_DOC_MEM_STATS
        _docview->getDocument()->dumpStatistics();
#endif
    }
}

/// document formatting started
// CREngine 3.2 reports every layout, not only the one of a book being loaded. _loadFileStart is
// set while a book is loaded and is 0 after its first layout: the layout of a rotation or of a
// settings change shows no loading progress, it has the wait icon of its own (layoutWorkStarted).
void V3DocViewWin::OnFormatStart()
{
    time_t t = time(NULL);
    if ( _loadFileStart != 0 && t - _loadFileStart >= SECONDS_BEFORE_PROGRESS_BAR )
        showProgress(PROGRESS_ICON_FILE, 60);
    layoutWorkStarted();
}

/// document formatting finished
void V3DocViewWin::OnFormatEnd()
{
    time_t t = time(NULL);
    if ( _loadFileStart != 0 && t - _loadFileStart >= SECONDS_BEFORE_PROGRESS_BAR )
        showProgress(PROGRESS_ICON_FILE, 100);
    _loadFileStart = 0;
    // Background cache file saving is disabled when _docview->updateCache(infinite) is called here.
    // To implement background cache file saving, schedule on Idle state following task:
    // in each idle cycle call _docview->updateCache(timeOut) while it returns CR_TIMEOUT
#ifndef BACKGROUND_CACHE_FILE_CREATION
    _docview->updateCache();
#endif
}

/// format progress, called with values 0..100
void V3DocViewWin::OnFormatProgress( int percent )
{
    CRLog::trace("OnFormatProgress(%d)", percent);
    time_t t = time(NULL);
    if ( _loadFileStart != 0 && t - _loadFileStart >= SECONDS_BEFORE_PROGRESS_BAR ) {
        showProgress(PROGRESS_ICON_FILE, 60+percent*4/10);
#ifdef TRACE_DOC_MEM_STATS
        _docview->getDocument()->dumpStatistics();
#endif
    }
    layoutProgress();
}

/// file load finiished with error
void V3DocViewWin::OnLoadFileError( lString32 message )
{
}

/// Override to handle external links
void V3DocViewWin::OnExternalLink( lString32 url, ldomNode * node )
{
}

bool V3DocViewWin::loadDefaultCover( lString32 filename )
{
    LVImageSourceRef cover = LVCreateFileCopyImageSource( filename.c_str() );
    if ( !cover.isNull() ) {
        _docview->setDefaultCover( cover );
        return true;
    } else {
        IMAGE_SOURCE_FROM_BYTES(defCover, cr3_def_cover_gif);
        _docview->setDefaultCover( defCover );
        return false;
    }
}

bool V3DocViewWin::loadCSS( lString32 filename )
{
    lString8 css;
    if ( LVLoadStylesheetFile( filename, css ) ) {
        if ( !css.empty() ) {
            CRLog::info( "Using style sheet from %s", UnicodeToUtf8(filename).c_str() );
            _cssDir = LVExtractPath(filename);
            LVAppendPathDelimiter(_cssDir);
            _docview->setStyleSheet( css );
            _css = css;
            //CRLog::debug("Stylesheet found:\n%s", css.c_str() );
            return true;
        }
    } else {
        //CRLog::debug("Stylesheet file not found %s", UnicodeToUtf8(filename).c_str() );
    }
    return false;
}

bool V3DocViewWin::loadDictConfig( lString32 filename )
{
    LVStreamRef stream = LVOpenFileStream( filename.c_str(), LVOM_READ );
    if ( !stream.isNull() ) {
        _dictConfig = filename;
        return true;
    }
    return false;
}

bool V3DocViewWin::loadHistory( LVStreamRef stream )
{
    if ( stream.isNull() ) {
        return false;
    }
    if ( !_docview->getHistory()->loadFromStream( stream ) )
        return false;
    return true;
}

// The bytes of a memory stream the settings or the history were written to; false when they
// cannot be read (the file is then written without the comparison with the last write)
static bool streamContent( LVStreamRef stream, lString8 & content )
{
    content.clear();
    if ( stream.isNull() )
        return false;
    lvsize_t size = stream->GetSize();
    if ( size == 0 )
        return true;
    if ( size > 16 * 1024 * 1024 || stream->SetPos(0) != 0 )
        return false;
    content.append( (int)size, ' ' );
    lvsize_t got = 0;
    if ( stream->Read( content.modify(), size, &got ) != LVERR_OK || got != size ) {
        content.clear();
        return false;
    }
    return true;
}

// byte for byte, whatever the bytes are
static bool sameContent( const lString8 & a, const lString8 & b )
{
    return a.length() == b.length() && ( a.length() == 0 || memcmp( a.c_str(), b.c_str(), a.length() ) == 0 );
}

// The bytes of a file as it is on the disk now, for the comparison at the first save of a run
static void fileContent( const lString32 & filename, lString8 & content )
{
    content.clear();
    LVStreamRef stream = LVOpenFileStream( filename.c_str(), LVOM_READ );
    if ( !stream.isNull() && !streamContent( stream, content ) )
        content.clear();
}

bool V3DocViewWin::saveHistory( LVStreamRef stream )
{
    if ( stream.isNull() ) {
        CRLog::error("Cannot open history file for write" );
        return false;
    }
    _docview->getHistory()->limit( 32 );
    return _docview->getHistory()->saveToStream( stream.get() );
}

bool V3DocViewWin::loadHistory( lString32 filename )
{
	CRLog::trace("V3DocViewWin::loadHistory( %s )", UnicodeToUtf8(filename).c_str());
    _historyFileName = filename;
    LVStreamRef stream = LVOpenFileStream( filename.c_str(), LVOM_READ );
    bool read = loadHistory( stream );
    // what this copy of the program knows the file to hold (see saveHistory)
    fileContent( filename, _historySaved );
    _historySavedFile = filename;
    return read;
}

void V3DocViewWin::closing()
{
    if ( !_docview->getDocument() )
        return;
    //_docview->getDocument()->swapToCacheIfNecessary();
    //_docview->getDocument()->updateMap();


	CRLog::trace("V3DocViewWin::closing(), before docview->savePosition()");
	_dict = NULL;
    _docview->savePosition();
    CRLog::trace("after docview->savePosition()");
    _props->setInt(PROP_FONT_SIZE, _docview->getFontSize());
    saveSettings(lString32::empty_str);
    saveHistory( lString32::empty_str, _props->getBoolDef( PROP_AUTOSAVE_BOOKMARKS, true ) );
#if defined(CR_POCKETBOOK) && defined(POCKETBOOK_PRO)
    // the place on the sync server, after it is kept here (a server that is down holds nothing)
    PbKosync::instance().bookClosing();
#endif
}

#if defined(CR_POCKETBOOK) && defined(POCKETBOOK_PRO)
/// The fingerprint of a file of the card: the digest the position sync names a book by (parts of
/// the file, 12 KB read at the most). Empty for a book inside an archive and a file not found.
static lString32 pbFileFingerprint( const lString32 & pathname )
{
    if ( pathname.pos("@/") >= 0 )
        return lString32::empty_str;
    return Utf8ToUnicode( lString8( kosync::partialMd5( UnicodeToUtf8(pathname).c_str() ).c_str() ) );
}

static void pbHistoryBookRenamed( CRFileHist * hist, const lString32 & pathname )
{
    if ( hist == NULL )
        return;
    // The history knows a book by its name; the size it keeps is that of the book, which for a
    // book in an archive is not the size of the file, so the size is not compared here.
    const lString32 name = LVExtractFilename( pathname );
    bool any = false;
    LVPtrVector<CRFileHistRecord> & records = hist->getRecords();
    for ( int i = 0; i < records.length(); i++ ) {
        if ( records[i]->getFileName() == name )
            return;
        any = any || !records[i]->getFingerprint().empty();
    }
    // (nothing to compare with: the file is not read)
    if ( any )
        hist->renamedTo( pathname, pbFileFingerprint( pathname ) );
}

/// Every book of the history whose file is on the card gets its fingerprint, once: a book read
/// before this version is then known under another name too.
static void pbHistoryFingerprints( CRFileHist * hist )
{
    if ( hist == NULL )
        return;
    LVPtrVector<CRFileHistRecord> & records = hist->getRecords();
    int counted = 0;
    for ( int i = 0; i < records.length(); i++ ) {
        CRFileHistRecord * rec = records[i];
        if ( !rec->getFingerprint().empty() )
            continue;
        // A file of another size under the name of the record is another edition put in its
        // place, not the book that was read. (A book in an archive is kept with its own size,
        // not that of the archive: nothing to compare there.)
        const lString8 file = UnicodeToUtf8( rec->getFilePathName() );
        struct stat st;
        if ( stat( file.c_str(), &st ) != 0 )
            continue;
        if ( (lvpos_t)st.st_size != rec->getFileSize() ) {
            // an archive, whatever its name (the engine knows a ZIP by what it begins with)
            char sign[4] = { 0, 0, 0, 0 };
            FILE * f = fopen( file.c_str(), "rb" );
            const bool zip = f != NULL && fread( sign, 1, 4, f ) == 4 && memcmp( sign, "PK\x03\x04", 4 ) == 0;
            if ( f != NULL )
                fclose( f );
            if ( !zip )
                continue;
        }
        const lString32 print = pbFileFingerprint( rec->getFilePathName() );
        if ( !print.empty() ) {
            rec->setFingerprint( print );
            counted++;
        }
    }
    if ( counted > 0 )
        CRLog::info("history: fingerprints counted for %d books", counted);
}
#endif

bool V3DocViewWin::loadDocument( lString32 filename )
{
#if defined(CR_POCKETBOOK) && defined(POCKETBOOK_PRO)
    // the book read up to now sends its place before another one is opened
    if ( _docview->getDocument() && !_fileName.empty() )
        PbKosync::instance().bookClosing();
#endif
    _fileName = filename;
#if defined(CR_POCKETBOOK) && defined(POCKETBOOK_PRO)
    // A book read before under another name opens where it was left: the history knows a book by
    // its name and size, so a file that was renamed began anew. Asked before the book is loaded
    // (the record is looked for by the name then), and only for a file the history does not know.
    pbHistoryBookRenamed( _docview->getHistory(), filename );
#endif
    _loadingFile = true;
    bool loaded = _docview->LoadDocument( filename.c_str() );
    _loadingFile = false;
    if ( !loaded ) {
    	CRLog::error("V3DocViewWin::loadDocument( %s ) - failed!", UnicodeToUtf8(filename).c_str() );
        _loadFileStart = 0;
        return false;
    }
    //_docview->swapToCache();
    _docview->restorePosition();
    // laid out already, with the loading progress: what follows is a layout of an open book.
    // Otherwise the first layout is made for the first drawing (OnRenderEnd).
    if ( _docview->IsRendered() ) {
        _loadFileStart = 0;
        _lastPageCount = _docview->getPageCount();
    }
#if defined(CR_POCKETBOOK) && defined(POCKETBOOK_PRO)
    // the places kept are sent and the place on the sync server is asked for a moment later
    PbKosync::instance().bookOpened();
    // the books of the history get their fingerprints, once each (pbHistoryBookRenamed)
    pbHistoryFingerprints( _docview->getHistory() );
#endif
    return true;
}

bool V3DocViewWin::saveHistory( lString32 filename, bool exportBookmarks )
{
    crtrace log;
    if ( filename.empty() )
        filename = _historyFileName;
    if ( filename.empty() ) {
        CRLog::error("Cannot write history file - no file name specified");
        reportSaveResult(false, true);
        return false;
    }
    if (exportBookmarks) {
        CRLog::debug("Exporting bookmarks to %s", UnicodeToUtf8(_bookmarkDir).c_str());
        _docview->exportBookmarks(_bookmarkDir); //use default filename
    }
    _historyFileName = filename;
    // The file as it is now. The firmware keeps a copy of the program for every book opened and
    // left by the Home key, and every copy writes this file: the records of the other books are
    // taken from the file, this copy changes the record of its own book only
    // (CRFileHist::saveMergedToStream). A file that is not there or is not read is written from
    // the history kept here, as before.
    lString8 onDisk;
    CRFileHist file;
    bool fileRead = false;
    {
        LVStreamRef stream = LVOpenFileStream( filename.c_str(), LVOM_READ );
        if ( !stream.isNull() && streamContent( stream, onDisk ) && onDisk.length() > 0
                && stream->SetPos(0) == 0 )
            fileRead = file.loadFromStream( stream );
    }
    if ( fileRead && filename == _historySavedFile && !sameContent( onDisk, _historySaved ) )
        CRLog::info("history: another copy of the program has written the history file since this copy read or "
                    "wrote it: %d bytes then, %d now", _historySaved.length(), onDisk.length());
    LVStreamRef serialized = LVCreateMemoryStream(NULL, 0, false, LVOM_WRITE);
    bool made = fileRead
        ? _docview->getHistory()->saveMergedToStream( serialized.get(), file, _docview->getOpenFileHistRecord(), 32 )
        : saveHistory(serialized);
    lString8 content;
    bool known = made && streamContent(serialized, content);
    if ( fileRead ) {
        // the bytes the file has now
        _historySaved = onDisk;
        _historySavedFile = filename;
    } else if ( known && filename != _historySavedFile ) {
        // the first save of this run: what the file has now
        fileContent( filename, _historySaved );
        _historySavedFile = filename;
    }
    if ( known && sameContent( content, _historySaved ) ) {
        // the file has this very history already
        log << "V3DocViewWin::saveHistory(" << filename << "): not changed, not written";
        return true;
    }
    log << "V3DocViewWin::saveHistory(" << filename << ")";
    bool saved = made && LVWriteFileAtomic(filename, serialized);
    if (!saved) CRLog::error("Cannot save reading history to %s", LCSTR(filename));
    if ( saved && known ) {
        _historySaved = content;
        _historySavedFile = filename;
    } else {
        _historySaved.clear();
        _historySavedFile.clear();
    }
    reportSaveResult(saved, true);
    return saved;
}

void V3DocViewWin::flush()
{
    // override to update battery
    int charge = 0;
    bool charging = false;
    if ( _wm->getBatteryStatus( charge, charging ) ) {
        _docview->setBatteryState(
            charging ? CR_BATTERY_STATE_CHARGING : CR_BATTERY_STATE_DISCHARGING,
            charging ? CR_BATTERY_CHARGER_USB : CR_BATTERY_CHARGER_NO, charge);
    }
    CRDocViewWindow::flush();
}

bool V3DocViewWin::loadSettings( lString32 filename )
{
	CRLog::debug("loading settings from %s", LCSTR(filename));
    _settingsFileName = filename;
    LVStreamRef stream = LVOpenFileStream( filename.c_str(), LVOM_READ );
    if ( stream.isNull() ) {
		CRLog::debug("settings file not found: %s", LCSTR(filename));
        setDeviceDefaults();
        _docview->propsUpdateDefaults( _props );
        _docview->propsApply( _props );
        initTapDefaultActions(_props);
        _wm->getScreen()->setFullUpdateInterval(_props->getIntDef(PROP_DISPLAY_FULL_UPDATE_INTERVAL, 1));
        _wm->getScreen()->setTurboUpdateEnabled(_props->getIntDef(PROP_DISPLAY_TURBO_UPDATE_MODE, 0));
        //setAccelerators( _wm->getAccTables().get(lString32("main"), _props) );
        return false;
    }
    if ( _props->loadFromStream( stream.get() ) ) {
        convertFontWeight();
#ifdef CR_POCKETBOOK
        // a text of the color of the page, saved by the inverse of the versions before (pb_textcolor.h)
        {
            const lUInt32 back = (lUInt32)_props->getColorDef( PROP_BACKGROUND_COLOR, 0xFFFFFF );
            const lUInt32 text = (lUInt32)_props->getColorDef( PROP_FONT_COLOR, 0x000000 );
            const lUInt32 readable = pbReadableTextColor( text, back );
            if ( readable != ( text & 0xFFFFFF ) ) {
                CRLog::warn( "settings: the color of the text %06x is the color of the page, set to %06x",
                             (unsigned)( text & 0xFFFFFF ), (unsigned)readable );
                _props->setColor( PROP_FONT_COLOR, readable );
            }
        }
#endif
        _props->setIntDef(PROP_FILE_PROPS_FONT_SIZE, 26);
        setDeviceDefaults();
        _docview->propsUpdateDefaults( _props );
        initTapDefaultActions(_props);
        _docview->propsApply( _props );
        _wm->getScreen()->setFullUpdateInterval(_props->getIntDef(PROP_DISPLAY_FULL_UPDATE_INTERVAL, 1));
        _wm->getScreen()->setTurboUpdateEnabled(_props->getIntDef(PROP_DISPLAY_TURBO_UPDATE_MODE, 0));
        setAccelerators( _wm->getAccTables().get(lString32("main"), _props) );
        return true;
    }
    setDeviceDefaults();
    _docview->propsUpdateDefaults( _props );
    initTapDefaultActions(_props);
    _docview->propsApply( _props );
    _wm->getScreen()->setFullUpdateInterval(_props->getIntDef(PROP_DISPLAY_FULL_UPDATE_INTERVAL, 1));
    _wm->getScreen()->setTurboUpdateEnabled(_props->getIntDef(PROP_DISPLAY_TURBO_UPDATE_MODE, 0));
    //setAccelerators( _wm->getAccTables().get(lString32("main"), _props) );
    return false;
}

// Values for the settings that are not saved yet (the first start), by the device.
// PocketBook: the engine would take the font size at 2/3 of the list of sizes, 125 for the list
// 16..300, and two pages in the landscape orientation. The text size is 1/28 of the shorter side
// of the screen (38 for 1072 x 1448, 50 for 1404 x 1872), one page in the landscape orientation.
void V3DocViewWin::setDeviceDefaults()
{
#ifdef CR_POCKETBOOK
    lvRect rc = _wm->getScreen()->getRect();
    int side = rc.width() < rc.height() ? rc.width() : rc.height();
    int size = side / 28;
    if ( size < 16 )
        size = 16;
    _props->setIntDef( PROP_FONT_SIZE, size );
    _props->setIntDef( PROP_LANDSCAPE_PAGES, 1 );
    // The text of "Book info" (cr3.file.props.font.size, no menu item): by the screen too. It
    // was 26 px on every device, and its table is drawn at 80 % of it: 21 px, hardly readable
    // on a 300 dpi screen (reported from a PocketBook 632). The former defaults 22 and 26 are
    // saved in the settings files of the earlier versions, so they count as not set; a size
    // set by hand in cr3.ini is kept.
    int infoSize = side / 24;
    if ( infoSize < 26 )
        infoSize = 26;
    int savedInfoSize = _props->getIntDef( PROP_FILE_PROPS_FONT_SIZE, 0 );
    if ( savedInfoSize == 0 || savedInfoSize == 22 || savedInfoSize == 26 )
        _props->setInt( PROP_FILE_PROPS_FONT_SIZE, infoSize );
#endif
}

// CREngine 3.2 has one setting for the weight of the text, the base font weight (400 regular,
// 700 bold). The builds with the old engine had two: Normal/Bold and the font embolding, a
// stroke widening in 1/8 of a pixel. Settings saved by them are converted once:
// Bold gives 700; an embolding of e/8 px at the font size s gives 400 + e*800/s, because the
// engine widens a stroke by s*(weight - 400)/6400 px.
void V3DocViewWin::convertFontWeight()
{
    if ( _props->hasProperty( PROP_FONT_BASE_WEIGHT ) )
        return;
    int weight = 400;
    if ( _props->getBoolDef( PROP_FONT_WEIGHT_EMBOLDEN, false ) ) {
        weight = 700;
    } else {
        int embolding = _props->getIntDef( PROP_FONT_EMBOLDING, 0 );
        int size = _props->getIntDef( PROP_FONT_SIZE, 0 );
        if ( embolding != 0 && size > 0 )
            weight = 400 + embolding * 800 / size;
    }
    // the nearest weight of the Font weight menu
    static const int weights[] = { 300, 400, 425, 450, 475, 500, 525, 550, 600, 650, 700, 800, 900 };
    int best = 400;
    for ( unsigned i = 0; i < sizeof(weights)/sizeof(weights[0]); i++ ) {
        if ( abs( weights[i] - weight ) < abs( best - weight ) )
            best = weights[i];
    }
    CRLog::info("font weight %d from the saved settings (bold %d, embolding %d, font size %d)", best,
                _props->getBoolDef( PROP_FONT_WEIGHT_EMBOLDEN, false ) ? 1 : 0,
                _props->getIntDef( PROP_FONT_EMBOLDING, 0 ), _props->getIntDef( PROP_FONT_SIZE, 0 ));
    _props->setInt( PROP_FONT_BASE_WEIGHT, best );
}

void V3DocViewWin::reportSaveResult(bool saved, bool history)
{
    bool &failed = history ? _historySaveFailed : _settingsSaveFailed;
    if (!saved && !failed) {
#if CR_POCKETBOOK == 1
        // Show one warning per failure episode, including background/exit saves.
        // A successful retry permits a warning for a later, independent failure.
        Message(ICON_WARNING, const_cast<char *>("CoolReader"),
            history ? _("Could not save reading position and bookmarks. Changes may be lost.")
                    : _("Could not save settings. Changes may be lost when CoolReader closes."),
            4000);
#endif
    }
    failed = !saved;
}

bool V3DocViewWin::saveSettings( lString32 filename )
{
    crtrace log;
    if ( filename.empty() )
        filename = _settingsFileName;
    if ( filename.empty() ) {
        reportSaveResult(false, false);
        return false;
    }
    _settingsFileName = filename;
    LVStreamRef serialized = LVCreateMemoryStream(NULL, 0, false, LVOM_WRITE);
    bool made = _props->saveToStream(serialized.get());
    lString8 content;
    bool known = made && streamContent(serialized, content);
    if ( known && filename != _settingsSavedFile ) {
        // the first save of this run: what the file has now
        fileContent( filename, _settingsSaved );
        _settingsSavedFile = filename;
    }
    if ( known && sameContent( content, _settingsSaved ) ) {
        // the file has these very settings already
        log << "V3DocViewWin::saveSettings(" << filename << "): not changed, not written";
        return true;
    }
    log << "V3DocViewWin::saveSettings(" << filename << ")";
    bool saved = made && LVWriteFileAtomic(filename, serialized);
    if (!saved)
        CRLog::error("Cannot save settings to %s", LCSTR(filename));
    if ( saved && known ) {
        _settingsSaved = content;
        _settingsSavedFile = filename;
    } else {
        _settingsSaved.clear();
        _settingsSavedFile.clear();
    }
    reportSaveResult(saved, false);
    return saved;
}

void V3DocViewWin::applySettings()
{
    //showWaitIcon();
#ifdef CR_POCKETBOOK
    // the items of the main menu the settings menu filled its rows with, left as they were
    _newProps = mainMenuItemsChanged( _wm, _newProps );
#endif
    CRPropRef delta = _props ^ _newProps;
    CRLog::trace( "applySettings() - %d options changed", delta->getCount() );
#ifdef CR_POCKETBOOK
    if (delta->hasProperty(PROP_POCKETBOOK_ORIENTATION)) {
        CRLog::trace("PB orientation have changed");
        _wm->postCommand(mm_Orientation, 1525);
    }
#endif
    _docview->propsApply( delta );
    _props = _newProps; // | _props;
#ifdef CR_POCKETBOOK
    // "Open with CoolReader" is kept in the list of the firmware, not in cr3.ini
    bool openWithChanged = false;
    for (int g = 0; g < PB_OPEN_GROUP_COUNT; g++)
        if (delta->hasProperty(pbOpenWithProp(g))) {
            pbOpenWithSet(g, _props->getIntDef(pbOpenWithProp(g), 0));
            openWithChanged = true;
        }
    // the firmware reads its list again without a restart of the reader
    if (openWithChanged)
        pbOpenWithNotify();
#endif
    // A settings-only change must repaint the reader after the menu closes.
    setDirty();
    _wm->getScreen()->setFullUpdateInterval(_props->getIntDef(PROP_DISPLAY_FULL_UPDATE_INTERVAL, 1));
    setAccelerators( _wm->getAccTables().get(lString32("main"), _props) );
}

CRPropRef V3DocViewWin::propsWithView()
{
    // The owner: the address of the sync server, set on its screen, went back to the one of the
    // start when the settings menu was opened and closed again. The settings of the program are
    // those of the settings alone: the copy of the view gives none of them, a changed one or one
    // that the settings have no more (the items of the main menu left as the keymaps have them).
    CRPropRef view = _docview->propsGetCurrent();
    CRPropRef ofView = LVCreatePropsContainer();
    for ( int i = 0; i < view->getCount(); i++ )
        if ( strncmp( view->getName( i ), "cr3.pocketbook.", 15 ) != 0 )
            ofView->setString( view->getName( i ), view->getValue( i ) );
    return ofView | _props;
}

void V3DocViewWin::applySetting( const char * name, const lString32 & value, bool save )
{
    // as the settings menu does: the settings of the view, one of them changed
    _props = propsWithView();
    _newProps = LVClonePropsContainer( _props );
    _newProps->setString( name, value );
    applySettings();
    if ( save )
        saveSettings( lString32::empty_str );
}

void V3DocViewWin::showSettingsMenu( int showItem )
{
    LVFontRef menuFont( fontMan->GetFont( MENU_FONT_SIZE, 600, true, css_ff_sans_serif, lString8("Arial")) );
    //_props->set( _docview->propsGetCurrent() );
    _props = propsWithView();
    _newProps = LVClonePropsContainer( _props );
    lvRect rc = _wm->getScreen()->getRect();
    CRMenu * mainMenu = new CRSettingsMenu( _wm, _newProps, MCMD_SETTINGS_APPLY, menuFont,
                                           getMenuAccelerators(), rc );
    _wm->activateWindow( mainMenu );
    // back from a screen opened by an item of the menu: the page of that item
    // (1 is not an item: the parameter of a long press on "Settings" in the main menu).
    // An item of a submenu (the font items of "Font settings"): that submenu is opened over
    // the menu, at the item; Back there leads to the menu, at the item of the submenu.
    if ( showItem > 1 ) {
        CRMenu * owner = mainMenu->findMenuOfItem( showItem );
        if ( owner != NULL && owner != mainMenu ) {
            mainMenu->showItem( owner->getId() );
            _wm->activateWindow( owner );
            owner->showItem( showItem );
        } else {
            mainMenu->showItem( showItem );
        }
    }
}

#ifdef POCKETBOOK_PRO
void V3DocViewWin::showTocTouchMenu(tocentry *tocItems, int length, int currentPage)
{
    _props = propsWithView();
    _newProps = LVClonePropsContainer( _props );
    lvRect rc = _wm->getScreen()->getRect();
    CRMenu * mainMenu = new CRTocMenu( _wm, _newProps, MCMD_TOC_TOUCH,
                                      getMenuAccelerators(), rc, tocItems,
                                      length, currentPage );
    // CRTOCDialog * mainMenu = new CRTOCDialog( _wm,
            // lString32( _("Table of contents") ),
            // MCMD_GO_PAGE_APPLY,  _docview->getPageCount(), _docview );
    _wm->activateWindow( mainMenu );
}
#endif

void V3DocViewWin::showFontSizeMenu()
{
    _props = propsWithView();
    _newProps = LVClonePropsContainer( _props );

    CRMenu * menu = CRSettingsMenu::createFontSizeMenu(_wm, NULL, cr_font_sizes, sizeof(cr_font_sizes)/sizeof(int),
                                                       "cr3_option_font_size", _newProps, PROP_FONT_SIZE);
    _wm->activateWindow( menu );
}

#if CR_INTERNAL_PAGE_ORIENTATION==1
void V3DocViewWin::showOrientationMenu()
{
    _props = propsWithView();
    _newProps = LVClonePropsContainer( _props );

    CRMenu * menu = CRSettingsMenu::createOrientationMenu( _wm, NULL, _newProps );
    _wm->activateWindow( menu );
}
#endif

void V3DocViewWin::refreshHistory()
{
    if ( _historyFileName.empty() )
        return;
    LVStreamRef stream = LVOpenFileStream( _historyFileName.c_str(), LVOM_READ );
    CRFileHist file;
    if ( stream.isNull() || stream->GetSize() == 0 || !file.loadFromStream( stream ) )
        return;
    _docview->getHistory()->takeOthersFrom( file, _docview->getOpenFileHistRecord() );
}

void V3DocViewWin::showRecentBooksMenu()
{
    // the other books as the history file has them now: another copy of the program may have
    // been reading one of them
    _docview->savePosition();
    refreshHistory();
    lvRect rc = _wm->getScreen()->getRect();
    CRRecentBooksMenu * menu_win = new CRRecentBooksMenu(_wm, _docview, 8, rc);
    menu_win->reconfigure(0);
    _wm->activateWindow( menu_win );
}


bool V3DocViewWin::setHelpFile( lString32 filename )
{
	if ( LVFileExists( filename ) ) {
		_helpFile = filename;
		return true;
	}
	return false;
}

lString32 V3DocViewWin::getHelpFile( )
{
	return _helpFile;
}

void V3DocViewWin::openRecentBook( int index )
{
    _docview->savePosition();
    LVPtrVector<CRFileHistRecord> & files = _docview->getHistory()->getRecords();
    if ( index >= 1 && index < files.length() ) {
        CRFileHistRecord * file = files.get( index );
        lString32 fn = file->getFilePathName();
        // TODO: check error
        if ( LVFileExists(fn) ) {
            //showWaitIcon();
            loadDocument( fn );
        }
        //_docview->swapToCache();
    }
}

void V3DocViewWin::showHelpDialog()
{
	LVStreamRef stream = LVOpenFileStream( _helpFile.c_str(), LVOM_READ );
	lString8 help;
    if ( stream.isNull() ) {
        // show warning
        lString8 body;
        body << "<title><p>" << _("No manual currently available for this language, sorry!") << "</p></title>";
        help = CRViewDialog::makeFb2Xml( body );
    } else {
        int len = stream->GetSize();
        if ( len>100 && len <1000000 ) {
            help.append( len, ' ' );
            stream->Read( help.modify(), len, NULL );
        }
    }
	//lString8 help = UnicodeToUtf8( LVReadTextFile( _helpFile ) );
	if ( !help.empty() ) {
		// the caption names the document shown: the user manual (it was "Help")
		CRViewDialog * dlg = new CRViewDialog( _wm, lString32(_("User manual")), help, lvRect(), true, true );
                int fs = _props->getIntDef( PROP_FONT_SIZE, 22 );
                dlg->getDocView()->setFontSize(fs);
		applyBookLook( dlg->getDocView() );
		_wm->activateWindow( dlg );
	}
}

/// The manual is an FB2 book and is shown as one: the stylesheet fb2.css of the books with the
/// style settings, the page margins, the font and the line spacing of the reading settings. The
/// window of the manual had the stylesheet and the margins of the text windows (the key functions,
/// the book information), and on PB Era a tester saw the letters under the frame of the screen.
/// The colors stay those of the window skin.
void V3DocViewWin::applyBookLook( LVDocView * view )
{
    lString8 css;
    if ( !_cssDir.empty() && LVLoadStylesheetFile( _cssDir + "fb2.css", css ) && !css.empty() ) {
        // The style settings (styles.*) fill the macros of fb2.css. They are put into the props of
        // the window directly: propsApply would also set the hyphenation, which is shared with the
        // book, from the props of the window.
        CRPropRef viewProps = view->propsGetCurrent();
        for ( int i = 0; i < _props->getCount(); i++ ) {
            lString8 name( _props->getName(i) );
            if ( name.startsWith( cs8("styles.") ) )
                viewProps->setString( name.c_str(), _props->getValue(i) );
        }
        view->setStyleSheet( css );
    }
    // the page margins of the book, limited as LVDocView::updatePageMargins limits them
    lvRect screen = _wm->getScreen()->getRect();
    int maxH = screen.width() / 5;
    int maxV = screen.height() / 5;
    lvRect margins( _props->getIntDef( PROP_PAGE_MARGIN_LEFT, 8 ), _props->getIntDef( PROP_PAGE_MARGIN_TOP, 8 ),
                    _props->getIntDef( PROP_PAGE_MARGIN_RIGHT, 8 ), _props->getIntDef( PROP_PAGE_MARGIN_BOTTOM, 8 ) );
    if ( margins.left > maxH ) margins.left = maxH;
    if ( margins.right > maxH ) margins.right = maxH;
    if ( margins.top > maxV ) margins.top = maxV;
    if ( margins.bottom > maxV ) margins.bottom = maxV;
    view->setPageMargins( margins );
    lString32 face = _props->getStringDef( PROP_FONT_FACE, "" );
    if ( !face.empty() )
        view->setDefaultFontFace( UnicodeToUtf8( face ) );
    view->setDefaultInterlineSpace( _props->getIntDef( PROP_INTERLINE_SPACE, 100 ) );
}

void V3DocViewWin::showBookmarksMenu( bool goMode )
{
    lvRect rc = _wm->getScreen()->getRect();
    CRBookmarkMenu * menu_win = new CRBookmarkMenu(_wm, _docview, 8, rc, goMode);
    menu_win->reconfigure(0);
    _wm->activateWindow( menu_win );
}

void V3DocViewWin::showCitesMenu()
{
    lvRect rc = _wm->getScreen()->getRect();
    CRCitesMenu * menu_win = new CRCitesMenu(_wm, _docview, 8, rc);
    menu_win->reconfigure(0);
    _wm->activateWindow( menu_win );
}

#if defined(CR_POCKETBOOK) && defined(CR3_PAGEDOC)
// A row of the main menu that has nothing to act on over the pages of a PDF or a DjVu (the picture
// mode): shown in gray in its place. A tap on it does nothing and the menu stays (the owner: gray
// tells that the row cannot be tapped, no message is needed). Such rows were left out, and a
// tester took the shorter menu for another menu: "leave them as inactive, the menu would not
// change".
class CRInactiveMenuItem : public CRMenuItem
{
public:
    CRInactiveMenuItem( CRMenu * menu, int id, const char * label )
        : CRMenuItem( menu, id, label, LVImageSourceRef(), LVFontRef() ) { }
    /// chosen: nothing is done (CRMenu::onItemSelect)
    virtual int onSelect() { return 1; }
    /// As CRMenuItem::Draw, the text in gray
    virtual void Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected )
    {
        (void)selected;
        const lUInt32 gray = 0x888888;
        _itemDirty = false;
        lvRect itemBorders = skin->getBorderWidths();
        skin->draw( buf, rc );
        lvRect textRect = rc;
        textRect.left += DrawIcon( buf, rc, itemBorders );
        lString32 s1, s2;
        if ( !_label.split2( cs32("\t"), s1, s2 ) )
            s1 = _label;
        // The text goes inside the padding of the skin, as CRRectSkin::drawText puts it for an
        // active row: the call with a color is the one of CRSkinnedItem, which draws from the edge
        // of the rectangle given, and the gray rows began some letters left of the others.
        skin->drawText( buf, skin->getClientRect( textRect ), s1, getFont(), gray, skin->getBackgroundColor(),
                        skin->getTextAlign() );
        if ( !s2.empty() )
            valueSkin->drawText( buf, valueSkin->getClientRect( textRect ), s2, LVFontRef(), gray,
                                 valueSkin->getBackgroundColor(), valueSkin->getTextAlign() );
    }
};
#endif

void V3DocViewWin::showMainMenu()
{
    lvRect fullRc = _wm->getScreen()->getRect();
    CRFullScreenMenu * menu_win = new CRFullScreenMenu(
            _wm, 0, lString32(_("Main Menu")), 8, fullRc );
/*
VIEWER_MENU_GOTOFIRSTPAGE=Go to first page
VIEWER_MENU_GOTOENDPAGE=Go to last page
VIEWER_MENU_GOTOPAGE=Go to page...
VIEWER_MENU_GOTOINDEX=Go to index
VIEWER_MENU_5ABOUT=About...
VIEWER_MENU_4ABOUT=About...
*/
    menu_win->setSkinName(lString32("#main"));
#if defined(CR_POCKETBOOK) && defined(CR3_PAGEDOC)
    // A book made of a PDF or a DjVu: the way back to the pages of the file as they are is the
    // first item of the menu of the book. (It was an item of the settings menu, on its second
    // page, beside nothing it had to do with.) The other way is "View as a book" in the menu of
    // the picture mode. The book window keeps the book under the pages shown over it: the menu
    // over the pages offers only the way to the book (the owner saw both items there).
    PbPageWindow * pages = PbPageWindow::instance;
    // true when the menu has the way to the other view as its first item: the same action chosen
    // for the menu in the settings ("PDF and DjVu: book or original") is not shown a second time
    // (a tester had both rows in the menu over the pages)
    bool viewSwitchShown = false;
    if ( pages == NULL && pbPdfBookIsOpen() ) {
        menu_win->addItem( new CRMenuItem( menu_win, PB_CMD_PDF_PAGES, _("View as the original"),
                                           LVImageSourceRef(), LVFontRef() ) );
        viewSwitchShown = true;
    }
    // Over the pages the menu is this one too, its first item the way to the book (a tester:
    // the list of the view of a page came in its place). The items the window of the pages has
    // nothing to act on with are shown as inactive below (CRInactiveMenuItem).
    if ( pages != NULL && pages->canBeBook() ) {
        menu_win->addItem( new CRMenuItem( menu_win, PB_CMD_PDF_PAGES, _("View as a book"),
                                           LVImageSourceRef(), LVFontRef() ) );
        viewSwitchShown = true;
    }
#endif
	CRGUIAcceleratorTableRef menuItems = _wm->getAccTables().get(lString32("mainMenuItems"));
    // (a menu of the keymaps needs two items; one chosen in the settings is a menu)
    int fewest = 2;
#ifdef CR_POCKETBOOK
    // the items chosen in the settings (Control settings, Main menu), when they are set there;
    // the key of an entry is its number, it is not looked up
    if ( mainMenuItemsSet( _props ) ) {
        fewest = 1;
        menuItems = CRGUIAcceleratorTableRef( new CRGUIAcceleratorTable() );
        for ( int n = 1; n <= MAIN_MENU_ITEM_COUNT; n++ ) {
            int cmd = 0, param = 0;
            lString32 action = _props->getStringDef( lString8(PROP_MAIN_MENU_ITEM).appendDecimal(n).c_str(), "NONE" );
            if ( commandOfAction( action, cmd, param ) && cmd != 0 )
                menuItems->add( 0x10000 + n, 0, cmd, param );
        }
    }
#endif
	if ( !menuItems.isNull() && menuItems->length() >= fewest ) {
		// get menu from file
#ifdef CR_POCKETBOOK
        // The list of citations has the row of a new citation, so a menu that has the list does
        // not show the window of a new citation as a second item. Done here, not in the keymap
        // files: every device and skin has its own [mainMenuItems], users have theirs.
        bool hasCitesList = false;
        for (int i=0; i < menuItems->length(); i++)
            if ( menuItems->get( i )->commandId == MCMD_CITES_LIST )
                hasCitesList = true;
#endif
        for (int i=0; i < menuItems->length(); i++) {
			const CRGUIAccelerator * acc = menuItems->get( i );
			int cmd = acc->commandId;
			int param = acc->commandParam;
#ifdef CR_POCKETBOOK
            if ( cmd == MCMD_CITE && hasCitesList )
                continue;
#endif
#if defined(CR_POCKETBOOK) && defined(CR3_PAGEDOC)
            if ( cmd == PB_CMD_PDF_PAGES && viewSwitchShown )
                continue;
#endif
			const char * name = getCommandName( cmd, param );
			int key = 0;
			int keyFlags = 0;
			lString8 label( name );
			if ( _acceleratorTable->findCommandKey( cmd, param, key, keyFlags ) ) {
				const char * keyname = getKeyName( key, keyFlags );
				if ( keyname && keyname[0] )
					label << "\t" << keyname;
			}
#if defined(CR_POCKETBOOK) && defined(CR3_PAGEDOC)
            // over the pages: what has nothing to act on there stays in its place, inactive
            if ( pages != NULL && PbPageWindow::leavesOut( cmd ) ) {
                menu_win->addItem( new CRInactiveMenuItem( menu_win, cmd, label.c_str() ) );
                continue;
            }
#endif
			menu_win->addItem( new CRMenuItem( menu_win, cmd,
				label.c_str(),
				LVImageSourceRef(),
				LVFontRef() ) );
		}
	} else {
		// default menu
		menu_win->addItem( new CRMenuItem( menu_win, MCMD_ABOUT,
					_("About"),
					LVImageSourceRef(),
					LVFontRef() ) );
	#if 0
		menu_win->addItem( new CRMenuItem( menu_win, DCMD_BEGIN,
					_wm->translateString("VIEWER_MENU_GOTOFIRSTPAGE", "Go to first page"),
					LVImageSourceRef(),
					LVFontRef() ) );
	#endif
		menu_win->addItem( new CRMenuItem( menu_win, MCMD_GO_PAGE,
					_("Go to page"),
					LVImageSourceRef(),
					LVFontRef() ) );
	#if 0
		menu_win->addItem( new CRMenuItem( menu_win, DCMD_END,
					_wm->translateString("VIEWER_MENU_GOTOENDPAGE", "Go to last page"),
					LVImageSourceRef(),
					LVFontRef() ) );
	#endif

		menu_win->addItem( new CRMenuItem( menu_win, MCMD_RECENT_BOOK_LIST,
					_("Open recent book"),
					LVImageSourceRef(),
					LVFontRef() ) );

	#ifdef WITH_DICT
		menu_win->addItem( new CRMenuItem( menu_win, MCMD_DICT,
					_("Dictionary"),
					LVImageSourceRef(),
					LVFontRef() ) );
	#endif
		menu_win->addItem( new CRMenuItem( menu_win, MCMD_CITE,
					_("Cite"),
					LVImageSourceRef(),
					LVFontRef() ) );
		menu_win->addItem( new CRMenuItem( menu_win, MCMD_BOOKMARK_LIST,
					_("Bookmarks"),
					LVImageSourceRef(),
					LVFontRef() ) );
		menu_win->addItem( new CRMenuItem( menu_win, MCMD_SEARCH,
					_("Search"),
					LVImageSourceRef(),
					LVFontRef() ) );
		menu_win->addItem( new CRMenuItem( menu_win, MCMD_SETTINGS,
					_("Settings"),
					LVImageSourceRef(),
					LVFontRef() ) );
		if ( !_helpFile.empty() )
			menu_win->addItem( new CRMenuItem( menu_win, MCMD_HELP,
					_("User manual"),
					LVImageSourceRef(),
					LVFontRef() ) );
		menu_win->addItem( new CRMenuItem( menu_win, MCMD_HELP_KEYS,
					_("Keyboard layout"),
					LVImageSourceRef(),
					LVFontRef() ) );
	}

    menu_win->setAccelerators( getMenuAccelerators() );

    lString32 s(_("$1 - choose command\n$2, $3 - close"));
#ifdef CR_POCKETBOOK
	s.replaceParam(1, menu_win->getCommandKeyName( MCMD_SELECT ));
#else
    s.replaceParam(1, menu_win->getItemNumberKeysName());
#endif
    s.replaceParam(2, menu_win->getCommandKeyName(MCMD_OK));
    s.replaceParam(3, menu_win->getCommandKeyName(MCMD_CANCEL) );
    menu_win->setStatusText( s );
    menu_win->setFullscreen( true );

    menu_win->reconfigure(0);
    _wm->activateWindow( menu_win );
}

void addPropLine( lString8 & buf, const char * description, const lString32 & value )
{
    if ( !value.empty() ) {
        buf << "<tr><td class=\"name\">" << description << "</td><td>" << UnicodeToUtf8(value).c_str() << "</td></tr>\n";
    }
}

lString32 getDocText( ldomDocument * doc, const char * path, const char * delim )
{
    lString32 res;
    for ( int i=0; i<100; i++ ) {
        lString8 p = lString8(path) + "[" + lString8::itoa(i+1) + "]";
        //CRLog::trace("checking doc path %s", p.c_str() );
        lString32 p16 = Utf8ToUnicode(p);
        ldomXPointer ptr = doc->createXPointer( p16 );
        if ( ptr.isNull() )
            break;
        lString32 s = ptr.getText( U' ' );
        if ( s.empty() )
            continue;
        if ( !res.empty() && delim!=NULL )
            res << Utf8ToUnicode( lString8( delim ) );
        res << s;
    }
    return res;
}

lString32 getDocAuthors( ldomDocument * doc, const char * path, const char * delim )
{
    lString32 res;
    for ( int i=0; i<100; i++ ) {
        lString8 p = lString8(path) + "[" + lString8::itoa(i+1) + "]";
        //CRLog::trace("checking doc path %s", p.c_str() );
        lString32 firstName = getDocText( doc, (p + "/first-name").c_str(), " " );
        lString32 lastName = getDocText( doc, (p + "/last-name").c_str(), " " );
        lString32 middleName = getDocText( doc, (p + "/middle-name").c_str(), " " );
        lString32 nickName = getDocText( doc, (p + "/nickname").c_str(), " " );
        lString32 homePage = getDocText( doc, (p + "/homepage").c_str(), " " );
        lString32 email = getDocText( doc, (p + "/email").c_str(), " " );
        lString32 s = firstName;
        if ( !middleName.empty() )
            s << " " << middleName;
        if ( !lastName.empty() ) {
            if ( !s.empty() )
                s << " ";
            s << lastName;
        }
        if ( !nickName.empty() ) {
            if ( !s.empty() )
                s << " ";
            s << nickName;
        }
        if ( !homePage.empty() ) {
            if ( !s.empty() )
                s << " ";
            s << homePage;
        }
        if ( !email.empty() ) {
            if ( !s.empty() )
                s << " ";
            s << email;
        }
        if ( s.empty() )
            continue;
        if ( !res.empty() && delim!=NULL )
            res << Utf8ToUnicode( lString8( delim ) );
        res << s;
    }
    return res;
}

void addInfoSection( lString8 & buf, lString8 data, const char * caption )
{
    if ( !data.empty() )
        buf << "<tr><td colspan=\"2\" class=\"section\">" << caption << "</td></tr>" << data;
}

lString32 V3DocViewWin::getBookLanguage() {
    return _docview->getDocProps()->getStringDef(DOC_PROP_LANGUAGE);
}

/// The sections "About program" and "Debug information" of "Book info": of a book, and of a PDF
/// or a DjVu shown as its pages (PbPageWindow::showInfo), which had neither (a tester).
void V3DocViewWin::addProgramInfo( lString8 & txt )
{
#if defined(CR_PB_VERSION) && defined(CR_PB_BUILD_DATE)
    lString8 progInfo;
    addPropLine( progInfo, _("CoolReader for PocketBook"), Utf8ToUnicode(lString8(CR_PB_VERSION)));
    addPropLine( progInfo, _("Build date"), Utf8ToUnicode(lString8(CR_PB_BUILD_DATE)));
    addPropLine( progInfo, _("Build type"), Utf8ToUnicode(lString8(CR_PB_SDK)));
    addInfoSection( txt, progInfo, _("About program") );

    lString8 debugInfo;
    addPropLine( debugInfo, _("Hardware type"), Utf8ToUnicode(lString8(GetHardwareType())));
    addPropLine( debugInfo, _("Firmware version"), Utf8ToUnicode(lString8(GetSoftwareVersion())));
    addPropLine( debugInfo, _("Keyboard type"), lString32::itoa(getPB_keyboardType()));
    addPropLine( debugInfo, _("Screen type"), lString32::itoa((getPB_screenType())));
    addPropLine( debugInfo, _("Config file"), _settingsFileName);
    addPropLine( debugInfo, _("Keymap file"), _wm->getKeymapFilePath());
    addPropLine( debugInfo, _("Skin file"), _wm->getSkinFilePath());
    addInfoSection( txt, debugInfo, _("Debug information") );
#endif
}

void V3DocViewWin::showAboutDialog()
{
	_docview->savePosition();
	CRFileHistRecord * hist = _docview->getCurrentFileHistRecord();
    lString32 title("Cool Reader ");
#ifndef PACKAGE_VERSION
#define PACKAGE_VERSION CR_ENGINE_VERSION
#endif
    title << Utf8ToUnicode(lString8(PACKAGE_VERSION));

    lString8 txt;
    //=========================================================
    txt << "<table><col width=\"34%\"/><col width=\"66%\"/>\n";
    CRPropRef props = _docview->getDocProps();

    lString8 statusInfo;
	addPropLine( statusInfo, _("Current page"), lString32::itoa(_docview->getCurPage()+1) );
	addPropLine( statusInfo, _("Total pages"), lString32::itoa(_docview->getPageCount()) );
    // The charge of the reader, from the firmware as in the status line. getBatteryState() of
    // CREngine 3.2 is the state (-3 discharging, -1 charging), not the percent it was in the old
    // engine: a tester saw "-3%" with the battery at 84%.
    int charge = 0;
    bool charging = false;
    if ( _wm->getBatteryStatus( charge, charging ) )
        addPropLine( statusInfo, _("Battery state"), charging ? lString32(_("charging...")) : lString32::itoa(charge) + "%" );
	addPropLine( statusInfo, _("Current Time"), _docview->getTimeString() );
	// TODO:
	if ( hist ) {
		CRBookmark * lastpos = hist->getLastPos();
		if ( lastpos ) {
			addPropLine( statusInfo, _("Current chapter"), lastpos->getTitleText() );
		}
	}
    addInfoSection( txt, statusInfo, _("Status") );

    lString8 fileInfo;
    addPropLine( fileInfo, _("Archive name"), props->getStringDef(DOC_PROP_ARC_NAME) );
    addPropLine( fileInfo, _("Archive path"), props->getStringDef(DOC_PROP_ARC_PATH) );
    addPropLine( fileInfo, _("Archive size"), props->getStringDef(DOC_PROP_ARC_SIZE) );
    addPropLine( fileInfo, _("File name"), props->getStringDef(DOC_PROP_FILE_NAME) );
    addPropLine( fileInfo, _("File path"), props->getStringDef(DOC_PROP_FILE_PATH) );
    addPropLine( fileInfo, _("File size"), props->getStringDef(DOC_PROP_FILE_SIZE) );
    addPropLine( fileInfo, _("File format"), props->getStringDef(DOC_PROP_FILE_FORMAT) );
    addInfoSection( txt, fileInfo, _("File info") );

    lString8 bookInfo;
    addPropLine( bookInfo, C_("Book", "Title"), props->getStringDef(DOC_PROP_TITLE) );
    addPropLine( bookInfo, _("Author(s)"), props->getStringDef(DOC_PROP_AUTHORS) );
    addPropLine( bookInfo, _("Series name"), props->getStringDef(DOC_PROP_SERIES_NAME) );
    addPropLine( bookInfo, _("Series number"), props->getStringDef(DOC_PROP_SERIES_NUMBER) );
    addPropLine( bookInfo, _("Date"), getDocText( getDocView()->getDocument(), "/FictionBook/description/title-info/date", ", " ) );
    addPropLine( bookInfo, _("Genres"), getDocText( getDocView()->getDocument(), "/FictionBook/description/title-info/genre", ", " ) );
    addPropLine( bookInfo, _("Language"), props->getStringDef(DOC_PROP_LANGUAGE) );
    addPropLine( bookInfo, _("Translator"), getDocText( getDocView()->getDocument(), "/FictionBook/description/title-info/translator", ", " ) );
    addPropLine( bookInfo, _("Source language"), getDocText( getDocView()->getDocument(), "/FictionBook/description/title-info/src-lang", ", " ) );
    addInfoSection( txt, bookInfo, _("Book info") );

    lString8 docInfo;
    addPropLine( docInfo, _("Document author"), getDocAuthors( getDocView()->getDocument(), "/FictionBook/description/document-info/author", " " ) );
    addPropLine( docInfo, _("Document date"), getDocText( getDocView()->getDocument(), "/FictionBook/description/document-info/date", " " ) );
    addPropLine( docInfo, _("Document source URL"), getDocText( getDocView()->getDocument(), "/FictionBook/description/document-info/src-url", " " ) );
    addPropLine( docInfo, _("OCR by"), getDocText( getDocView()->getDocument(), "/FictionBook/description/document-info/src-ocr", " " ) );
    addPropLine( docInfo, _("Document version"), getDocText( getDocView()->getDocument(), "/FictionBook/description/document-info/version", " " ) );
    addPropLine( docInfo, _("Change history"), getDocText( getDocView()->getDocument(), "/FictionBook/description/document-info/history", " " ) );
    addPropLine( docInfo, _("ID"), getDocText( getDocView()->getDocument(), "/FictionBook/description/document-info/id", " " ) );
    addPropLine( docInfo, _("Program used"), getDocText( getDocView()->getDocument(), "/FictionBook/description/document-info/program-used", " " ) );
    addInfoSection( txt, docInfo, _("Document info") );

    lString8 pubInfo;
    addPropLine( pubInfo, _("Publication name"), getDocText( getDocView()->getDocument(), "/FictionBook/description/publish-info/book-name", " " ) );
    addPropLine( pubInfo, _("Publisher"), getDocText( getDocView()->getDocument(), "/FictionBook/description/publish-info/publisher", " " ) );
    addPropLine( pubInfo, _("Publisher city"), getDocText( getDocView()->getDocument(), "/FictionBook/description/publish-info/city", " " ) );
    addPropLine( pubInfo, _("Publication year"), getDocText( getDocView()->getDocument(), "/FictionBook/description/publish-info/year", " " ) );
    addPropLine( pubInfo, _("ISBN"), getDocText( getDocView()->getDocument(), "/FictionBook/description/publish-info/isbn", " " ) );
    addInfoSection( txt, pubInfo, _("Publication info") );

    addPropLine( txt, _("Custom info"), getDocText( getDocView()->getDocument(), "/FictionBook/description/custom-info", " " ) );

    addProgramInfo( txt );
    txt << "</table>\n";

    //CRLog::trace(txt.c_str());
    //=========================================================
    txt = CRViewDialog::makeFb2Xml(txt);
    CRViewDialog * dlg = new CRViewDialog( _wm, title, txt, lvRect(), true, true );
    dlg->getDocView()->setVisiblePageCount(1);
    int fs = _props->getIntDef( PROP_FILE_PROPS_FONT_SIZE, 22 );
    dlg->getDocView()->setFontSize(fs);
    _wm->activateWindow( dlg );
}

/// returns true if command is processed
bool V3DocViewWin::onCommand( int command, int params )
{
    CRLog::info("V3DocViewWin::onCommand(%d [%s], %d)", command, getCommandName(command, params), params );
    switch ( command ) {
    case MCMD_QUIT:
        getWindowManager()->closeAllWindows();
        return true;
    case MCMD_MAIN_MENU:
        showMainMenu();
        return true;
    case MCMD_SETTINGS_FONTSIZE:
        showFontSizeMenu();
        return true;
#if CR_INTERNAL_PAGE_ORIENTATION==1
    case MCMD_SETTINGS_ORIENTATION:
        showOrientationMenu();
        return true;
#endif
    case MCMD_SETTINGS:
        showSettingsMenu( params );
        return true;
    case MCMD_RECENT_BOOK_LIST:
        showRecentBooksMenu();
        return true;
    case MCMD_OPEN_RECENT_BOOK:
        _docview->swapToCache();
        _docview->updateCache();
        _docview->getDocument()->updateMap();
        openRecentBook( params );
        return true;
    case MCMD_SWITCH_TO_RECENT_BOOK:
        _docview->swapToCache();
        _docview->updateCache();
        _docview->getDocument()->updateMap();
        openRecentBook( 1 );
        return true;
    case MCMD_ABOUT:
        showAboutDialog();
        return true;
    case MCMD_CITE:
        // params: a new citation, or the citation of the list to edit (see citedlg.h)
        activate_cite( _wm, this, params);
        return true;
    case MCMD_GO_PAGE_APPLY:
        _docview->doCommand( DCMD_GO_PAGE, params-1 );
        return true;
    case MCMD_GO_PERCENT_APPLY:
        _docview->doCommand( DCMD_GO_POS, params * _docview->GetFullHeight() / 100 );
        return true;
    case MCMD_SETTINGS_APPLY:
#if CR_INTERNAL_PAGE_ORIENTATION==1
    case mm_Orientation:
#endif
    case mm_FontSize:
        applySettings();
        saveSettings(lString32::empty_str);
        _wm->getSkin()->gc();
        return true;
    case mm_Skin:
        if (_wm->setSkin(_newProps->getStringDef(PROP_SKIN_FILE))) {
            applySettings();
            saveSettings(lString32::empty_str);
        } else {
            // restore previous value
            _newProps->setString(PROP_SKIN_FILE, _props->getStringDef(PROP_SKIN_FILE));
        }
        return true;
    case DCMD_SAVE_HISTORY:
        saveHistory(lString32::empty_str);
        saveSettings(lString32::empty_str);
        return true;
    case DCMD_SAVE_TO_CACHE:
        _docview->swapToCache();
        _docview->updateCache();
        _docview->getDocument()->updateMap();
        return true;
    case MCMD_CITES_LIST:
        showCitesMenu();
        return true;
    case MCMD_BOOKMARK_LIST:
        showBookmarksMenu(false);
        return true;
    case MCMD_BOOKMARK_LIST_GO_MODE:
        showBookmarksMenu(true);
        return true;
    case DCMD_ZOOM_IN:
    case DCMD_ZOOM_OUT:
        showWaitIcon();
		CRViewDialog::onCommand( command, params );
        _props->setInt( PROP_FONT_SIZE, _docview->getFontSize() );
        saveSettings(lString32::empty_str);
        return true;
    case MCMD_HELP:
        showHelpDialog();
        return true;
    case DCMD_BOOKMARK_SAVE_N:
        _docview->doCommand( DCMD_BOOKMARK_SAVE_N, params );
        if ( _props->getBoolDef( PROP_AUTOSAVE_BOOKMARKS, true ) )
            saveHistory(lString32::empty_str);
        return true;
    default:
        #ifdef POCKETBOOK_PRO

        // Treat TOC page change
        if( command > PB_TOC_SAFE_CMD_RANGE ) {
            CRLog::trace("V3DocViewWin::onCommand(): %d > %d", command, PB_TOC_SAFE_CMD_RANGE);
            int page = command - PB_TOC_SAFE_CMD_RANGE;
            CRLog::trace("V3DocViewWin::onCommand(): page = %d", page);
            if (page <= 0)
                page = 1;
            if (page > main_win->getDocView()->getPageCount())
                page = main_win->getDocView()->getPageCount();
            CRLog::trace("V3DocViewWin::onCommand(): page = %d", page);
            if (main_win->onCommand( MCMD_GO_PAGE_APPLY, page )) {
                // CRPocketBookWindowManager::instance->update(true);
                _wm->update(true);
                CRLog::trace("V3DocViewWin::onCommand(): screen update");
                return true;
            }
            return true;
        }
        
        #endif
        ;
    }
    return CRViewDialog::onCommand( command, params );
}

#define DISABLE_FIRST_PAGE_RENDER 1
/// first page is loaded from file an can be formatted for preview
void V3DocViewWin::OnLoadFileFirstPagesReady()
{
    if ( DISABLE_FIRST_PAGE_RENDER || !_props->getBoolDef( PROP_PROGRESS_SHOW_FIRST_PAGE, 1 ) ) {
        CRLog::info( "OnLoadFileFirstPagesReady() - don't paint first page because " PROP_PROGRESS_SHOW_FIRST_PAGE " setting is 0" );
        return;
    }
    CRLog::info( "OnLoadFileFirstPagesReady() - painting first page" );
    _docview->setPageHeaderOverride(lString32(_("Loading: please wait...")));
    //update();
    _wm->update(true);
    CRLog::info( "OnLoadFileFirstPagesReady() - painting done" );
    _docview->setPageHeaderOverride(lString32::empty_str);
    _docview->requestRender();
    // TODO: remove debug sleep
    //sleep(5);
}

void V3DocViewWin::showProgress(lString32 filename, int progressPercent)
{
    _wm->showProgress(filename, progressPercent);
}
