/*
 * What the file manager shows of a book (pb_filemgr.h): its title, authors and series, read
 * from the file without laying the book out, and a small picture of its cover. Both are kept on
 * the storage of the reader, so that a folder seen once is shown at once the next time.
 *
 * Read from the file: FB2 (also inside a ZIP archive) and EPUB, the kinds of books that name
 * their title and authors in a form the engine reads without the text. Every other kind of file
 * is shown by its name.
 *
 * The cache of the titles is a text file of lines "path, size, time, kind, title, authors,
 * series, number, has a cover" (PB_META_CACHE_FILE): a line whose size or time is not that of
 * the file is read again. The pictures of the covers are files of their own in
 * PB_THUMB_DIR, named by the path, the size and the time of the book and by the size of the
 * picture, so that a book changed or a size changed in the settings is drawn anew.
 */
#ifndef PB_FILEMETA_H_INCLUDED
#define PB_FILEMETA_H_INCLUDED

#include <lvstring.h>
#include <lvstream.h>
#include <lvcolordrawbuf.h>
#include <string>
#include <vector>

/// what is known of a book file
struct PbBookMeta {
    lString32 title;     ///< empty: the book names none (the file name is shown)
    lString32 authors;   ///< several authors are separated by ", "
    lString32 series;
    int seriesNumber;    ///< 0: none
    std::string kind;    ///< "FB2", "EPUB", "PDF"...: from the name, for a ZIP the book in it
    bool cover;          ///< the book has a cover picture
    bool read;           ///< the file was read (or its line of the cache was found)
    PbBookMeta() : seriesNumber(0), cover(false), read(false) {}
};

/// The kind of a book by the name of its file, upper case ("FB2", "FB2.ZIP" is "FB2", "DJVU"...);
/// empty: not a file the program opens.
std::string pbBookKindOfName(const std::string & name);

/// What is known of the book file: from the cache, or read from the file (and put in the cache).
/// size and mtime: those of the file (stat). fromFile: false gives only what the cache has (and
/// the kind): the list is drawn at once and the files are read afterwards.
bool pbBookMeta(const std::string & path, long long size, long long mtime, PbBookMeta & meta, bool fromFile);

/// The picture of the cover of the book, width x height, the cover in the middle of it with the
/// proportions it has; NULL when the book has none. The picture is read from its file, or made
/// from the book and written there. The caller owns it.
LVColorDrawBuf * pbBookThumb(const std::string & path, long long size, long long mtime, int width, int height,
                             bool gray);

/// The cache of the titles is written when it has changed (the manager is closed, a folder is
/// read through).
void pbBookMetaSave();

struct PbBookFile {
    std::string path;
    long long size;
    long long mtime;
};

/// Book files that were deleted, moved or replaced: their lines of the cache and the pictures of
/// their covers go.
void pbBookMetaForget(const std::vector<PbBookFile> & files);

#endif
