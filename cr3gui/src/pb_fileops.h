/*
 * The copying, moving and deleting of the file manager (pb_filemgr.h): files and whole folders,
 * between two places. A place is the memory of the reader (PbLocalSide) or a network server (the
 * manager wraps PbNetSource into a side of its own). No header of the firmware or of the engine:
 * the PC checks build this file with pb_fileutil.cpp alone.
 *
 * A folder goes with everything in it, whatever the list of the manager shows of it: books, other
 * files, hidden ones. A file is written under the name "name.cr3part" and gets its own name when it is
 * whole; the source of a move is deleted after that, and a folder of it only when nothing is left
 * in it.
 */
#ifndef PB_FILEOPS_H_INCLUDED
#define PB_FILEOPS_H_INCLUDED

#include <set>
#include <string>
#include <utility>
#include <vector>

struct PbSideEntry {
    std::string name;
    std::string path;
    bool dir;
    long long size;
    long long mtime;    // seconds since 1970, 0: not known
    PbSideEntry() : dir(false), size(0), mtime(0) {}
};

/// done and total bytes; false stops the transfer (the same as PbNetProgress)
typedef bool (*PbSideProgress)(double done, double total, void * data);

class PbFileSide
{
public:
    virtual ~PbFileSide() {}
    /// the memory of the reader: its files are read and written in place
    virtual bool local() const = 0;
    /// everything in the folder, hidden files too, without "." and ".."
    virtual bool list(const std::string & folder, std::vector<PbSideEntry> & entries) = 0;
    /// the file written to localFile
    virtual bool read(const std::string & path, const std::string & localFile, PbSideProgress progress, void * data) = 0;
    /// localFile written as folder/name. replace: a file of that name gives way; without it the name
    /// taken is a failure (nameTaken), and that file stays
    virtual bool write(const std::string & localFile, const std::string & folder, const std::string & name, bool replace,
                       PbSideProgress progress, void * data) = 0;
    /// a file, or an empty folder
    virtual bool remove(const std::string & path, bool dir) = 0;
    virtual bool makeFolder(const std::string & folder, const std::string & name) = 0;
    /// the file or the folder becomes folder/name; nothing of that name is there
    virtual bool rename(const std::string & path, bool dir, const std::string & folder, const std::string & name) = 0;
    /// the name as this side can keep it
    virtual std::string safeName(const std::string & name) { return name; }
    /// free bytes at the folder; -1: not known
    virtual long long freeSpace(const std::string &) { return -1; }
    /// the largest file it keeps; 0: no limit known
    virtual long long largestFile(const std::string &) { return 0; }
    /// what went wrong, in words for the person; empty: the kind of the failure says it
    std::string error;
    bool nameTaken;     // write() or rename() failed because of it
    PbFileSide() : nameTaken(false) {}
};

/// the files of the reader
class PbLocalSide : public PbFileSide
{
public:
    virtual bool local() const { return true; }
    virtual bool list(const std::string & folder, std::vector<PbSideEntry> & entries);
    virtual bool read(const std::string & path, const std::string & localFile, PbSideProgress progress, void * data);
    virtual bool write(const std::string & localFile, const std::string & folder, const std::string & name, bool replace,
                       PbSideProgress progress, void * data);
    virtual bool remove(const std::string & path, bool dir);
    virtual bool makeFolder(const std::string & folder, const std::string & name);
    virtual bool rename(const std::string & path, bool dir, const std::string & folder, const std::string & name);
    virtual std::string safeName(const std::string & name);
    virtual long long freeSpace(const std::string & folder);
    virtual long long largestFile(const std::string & folder);
};

enum PbOpFailure {
    PB_OP_OK = 0,
    PB_OP_CANCELLED,
    PB_OP_SAME_FOLDER,      // the source and the target are one folder
    PB_OP_INTO_ITSELF,      // a folder into itself or into a folder of it
    PB_OP_TOO_MANY,         // more files or deeper folders than PB_OP_MAX_FILES, PB_OP_MAX_DEPTH
    PB_OP_LIST,             // a folder cannot be read
    PB_OP_NO_ROOM,
    PB_OP_TOO_LARGE,        // a file larger than the storage can keep
    PB_OP_READ,
    PB_OP_WRITE,
    PB_OP_MAKE_FOLDER,
    PB_OP_NAME_TAKEN,       // a file where a folder must be, or a folder where a file must be
    PB_OP_REMOVE            // copied, but the source is not deleted
};

#define PB_OP_MAX_FILES 20000
#define PB_OP_MAX_DEPTH 30

/// what the person is shown of a job, and the way to stop it
class PbOpWatcher
{
public:
    virtual ~PbOpWatcher() {}
    /// file: from 1; done and total: bytes of this file; false stops the job
    virtual bool step(int file, int files, const std::string & name, double done, double total) = 0;
};

class PbFileJob
{
public:
    enum Kind { COPY, MOVE, REMOVE };

    /// to: NULL for REMOVE. sameServer: both sides are one server, a move there is a rename
    /// (two local sides are told by themselves). tempDir: where a file between two servers waits.
    PbFileJob(Kind kind, PbFileSide & from, PbFileSide * to, bool sameServer, const std::string & tempDir);

    /// a file or a folder chosen in the list
    void add(const PbSideEntry & item);
    /// The folders are read through, the names taken in the target are found, the room is checked.
    /// fromFolder: the folder of the items. False: failure and error say why; nothing is changed.
    bool plan(const std::string & fromFolder, const std::string & toFolder, PbOpWatcher * watcher);
    /// The work. replace: the files whose names are taken are replaced, or else left out.
    void run(bool replace, PbOpWatcher * watcher);

    // after plan()
    int files() const { return (int)_files.size(); }
    int folders() const { return (int)_folders.size(); }
    /// the files whose names are taken in the target
    int conflicts() const { return _conflicts; }
    /// this file of the target is one of them
    bool replaces(const std::string & path) const;
    long long bytes() const { return _bytes; }

    // after run()
    int done;           // the files copied, moved or deleted
    int skipped;        // left out: their names were taken
    int failed;
    bool cancelled;         // stopped by the person: the files not reached stay where they were
    PbOpFailure failure;    // of plan(), or the first one of run()
    std::string failedName;
    std::string error;      // the words of the side, when it has some
    /// the empty folder of the check of two servers (see plan) that could not be deleted; mostly empty
    std::string leftover;
    /// the files of the reader that are now somewhere else on the reader: the old and the new path
    std::vector<std::pair<std::string, std::string> > placed;
    /// the folders that are now somewhere else on the reader whole (a move)
    std::vector<std::pair<std::string, std::string> > placedFolders;
    /// the files deleted (REMOVE), moved or replaced on the reader: what is kept of them goes
    std::vector<PbSideEntry> gone;

private:
    struct File {
        PbSideEntry source;
        std::string folder, name;   // of the target
        int parent;                 // the index in _folders, -1: chosen itself
        bool conflict;
        bool finished;
    };
    struct Folder {
        PbSideEntry source;
        std::string folder, name;
        int parent;
        bool exists;    // in the target already
        bool ready;     // in the target now
        bool whole;     // everything in it was moved or deleted
    };
    Kind _kind;
    PbFileSide & _from;
    PbFileSide * _to;
    bool _sameServer;
    std::string _tempDir;
    std::vector<PbSideEntry> _items;
    std::vector<File> _files;
    std::vector<Folder> _folders;
    int _conflicts;
    long long _bytes;
    std::set<std::string> _targets; // the paths this job writes
    bool _sameDisk;     // a move is a rename
    std::string _marker;    // the name of a folder made in the target for the time of the plan

    bool fail(PbOpFailure why, const std::string & name, PbFileSide * side);
    bool look(const std::string & fromFolder, const std::string & toFolder, PbOpWatcher * watcher);
    bool walk(const PbSideEntry & item, const std::string & toFolder, int parent, int depth,
              const std::vector<PbSideEntry> * taken, PbOpWatcher * watcher);
    bool transfer(size_t index, bool replace, PbOpWatcher * watcher);
    std::string targetOf(const std::string & folder, const std::string & name) const;
    void notWhole(int folder);
    bool renameWhole(size_t folder);
};

/// the end of the name of a file that is not whole yet
#define PB_OP_PART ".cr3part"

/// The name as a storage that does not tell the case of the letters compares it (FAT32, Windows): small
/// letters of the Latin, Greek and Cyrillic alphabets, UTF-8.
std::string pbFoldName(const std::string & name);

/// A file or a folder of the reader renamed in its folder: false, when the name is taken by another
/// one. Only the case of the letters may change.
bool pbRenameLocal(const std::string & path, const std::string & name, PbOpFailure & why);

#endif
