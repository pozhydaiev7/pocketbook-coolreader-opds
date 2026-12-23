/*
 * The library of the PocketBook firmware (system/explorer-3/explorer-3.db): the time a book was
 * opened at and its page, written without the scanner of the firmware.
 *
 * libbookstate sends them to scanner.app (REQ_BOOKSTATE), which answers nothing while it scans the
 * library: after the reader is turned on, after it is taken off the USB cable, after a download.
 * The home screen (bookshelf.app, read in firmware 6.11) asks this database for the last opened
 * books when it comes to the screen and when a scan has ended, and shows what it has got then.
 */

#ifndef PB_FWLIBRARY_H
#define PB_FWLIBRARY_H

#include <string>

#define PB_FWLIBRARY_DB "/mnt/ext1/system/explorer-3/explorer-3.db"

/// What came of the writing.
enum PbFwLibraryResult {
    PB_FWLIB_WRITTEN,       ///< the row of the book is written
    PB_FWLIB_NO_BOOK,       ///< the library does not have the book (yet)
    PB_FWLIB_NOT_THERE,     ///< no database of this kind on the reader, or no SQLite
    PB_FWLIB_ERROR          ///< the database refused: what tells why
};

/// Writes the opening time (seconds) and the page (from 1) of a book. profile: the name of the
/// profile of the firmware, empty: "default". Makes no tables, no database and no books: one row of
/// books_settings, in one statement. Called by one thread at a time.
PbFwLibraryResult pbFwLibraryBookOpened(const char * db, const std::string & file, const std::string & profile,
                                        long long openTime, int page, int pages, std::string & what);

#endif
