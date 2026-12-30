/*
 * The copying, moving and deleting of the file manager. See pb_fileops.h.
 */
#include "pb_fileops.h"
#include "pb_fileutil.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <algorithm>

namespace {

std::string joined(const std::string & folder, const std::string & name)
{
    if (folder.empty() || folder[folder.size() - 1] == '/')
        return folder + name;
    return folder + "/" + name;
}

bool sameFile(const struct stat & a, const struct stat & b)
{
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

/// The file that came is as long as the list of the server said (0: it said nothing). The source of a move
/// is deleted after this.
bool whole(const std::string & file, long long size)
{
    struct stat st;
    return stat(file.c_str(), &st) == 0 && (size <= 0 || (long long)st.st_size == size);
}

bool byName(const PbSideEntry & a, const PbSideEntry & b)
{
    return a.name < b.name;
}

/// a step of one file inside a job
struct Relay {
    PbOpWatcher * watcher;
    int file, files;
    std::string name;
    bool stopped;
};

bool relayStep(double done, double total, void * data)
{
    Relay * r = (Relay *)data;
    if (r->watcher != NULL && !r->watcher->step(r->file, r->files, r->name, done, total))
        r->stopped = true;
    return !r->stopped;
}

} // namespace

// ------------------------------------------------------------ the files of the reader

bool PbLocalSide::list(const std::string & folder, std::vector<PbSideEntry> & entries)
{
    entries.clear();
    DIR * dir = opendir(folder.c_str());
    if (dir == NULL)
        return false;
    struct dirent * de;
    while ((de = readdir(dir)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
            continue;
        PbSideEntry e;
        e.name = de->d_name;
        e.path = joined(folder, e.name);
        struct stat st;
        // a link is taken for what it is, not followed: a link to a folder above would never end
        if (lstat(e.path.c_str(), &st) != 0)
            continue;
        e.dir = S_ISDIR(st.st_mode);
        e.size = e.dir ? 0 : (long long)st.st_size;
        e.mtime = (long long)st.st_mtime;
        entries.push_back(e);
    }
    closedir(dir);
    return true;
}

bool PbLocalSide::read(const std::string & path, const std::string & localFile, PbSideProgress progress, void * data)
{
    FILE * in = fopen(path.c_str(), "rb");
    if (in == NULL)
        return false;
    struct stat st;
    FILE * out = fstat(fileno(in), &st) == 0 ? fopen(localFile.c_str(), "wb") : NULL;
    if (out == NULL) {
        fclose(in);
        return false;
    }
    std::vector<char> buf(256 * 1024);
    long long done = 0;
    bool ok = true;
    for (;;) {
        const size_t n = fread(&buf[0], 1, buf.size(), in);
        if (n == 0)
            break;
        if (fwrite(&buf[0], 1, n, out) != n) {
            ok = false;
            break;
        }
        done += (long long)n;
        if (progress != NULL && !progress((double)done, (double)st.st_size, data)) {
            ok = false;
            break;
        }
    }
    if (ferror(in) != 0 || done != (long long)st.st_size)
        ok = false;
    fclose(in);
    if (ok)
        ok = fflush(out) == 0 && fsync(fileno(out)) == 0;
    if (fclose(out) != 0)
        ok = false;
    if (!ok) {
        unlink(localFile.c_str());
        return false;
    }
    // the date of the book stays: the list may be sorted by it
    struct utimbuf times;
    times.actime = st.st_atime;
    times.modtime = st.st_mtime;
    utime(localFile.c_str(), &times);
    return true;
}

bool PbLocalSide::write(const std::string & localFile, const std::string & folder, const std::string & name, bool replace,
                        PbSideProgress progress, void * data)
{
    const std::string target = joined(folder, name), part = target + PB_OP_PART;
    struct stat st;
    nameTaken = !replace && lstat(target.c_str(), &st) == 0;
    if (nameTaken || !read(localFile, part, progress, data))
        return false;
    if (::rename(part.c_str(), target.c_str()) == 0)
        return true;
    unlink(part.c_str());
    return false;
}

bool PbLocalSide::remove(const std::string & path, bool dir)
{
    return (dir ? rmdir(path.c_str()) : unlink(path.c_str())) == 0;
}

bool PbLocalSide::makeFolder(const std::string & folder, const std::string & name)
{
    return mkdir(joined(folder, name).c_str(), 0777) == 0;
}

bool PbLocalSide::rename(const std::string & path, bool, const std::string & folder, const std::string & name)
{
    return ::rename(path.c_str(), joined(folder, name).c_str()) == 0;
}

std::string PbLocalSide::safeName(const std::string & name)
{
    // a hidden file stays hidden: pbSafeFileName takes the dot away
    if (name.size() > 1 && name[0] == '.' && name[1] != '.')
        return "." + pbSafeFileName(name.substr(1));
    return pbSafeFileName(name);
}

long long PbLocalSide::freeSpace(const std::string & folder)
{
    struct statvfs v;
    if (statvfs(folder.c_str(), &v) != 0)
        return -1;
    return (long long)v.f_bavail * (long long)v.f_frsize;
}

long long PbLocalSide::largestFile(const std::string &)
{
    return 0xFFFFFFFFLL; // FAT32: 4 GB without a byte
}

// ------------------------------------------------------------ the job

PbFileJob::PbFileJob(Kind kind, PbFileSide & from, PbFileSide * to, bool sameServer, const std::string & tempDir)
    : done(0), skipped(0), failed(0), cancelled(false), failure(PB_OP_OK), _kind(kind), _from(from), _to(to), _sameServer(sameServer),
      _tempDir(tempDir), _conflicts(0), _bytes(0), _sameDisk(false)
{
}

void PbFileJob::add(const PbSideEntry & item)
{
    _items.push_back(item);
}

bool PbFileJob::fail(PbOpFailure why, const std::string & name, PbFileSide * side)
{
    // a job that is stopped is stopped, whatever failed before
    if (why == PB_OP_CANCELLED)
        cancelled = true;
    if (failure == PB_OP_OK) {
        failure = why;
        failedName = name;
        error = side != NULL ? side->error : std::string();
    }
    return false;
}

std::string PbFileJob::targetOf(const std::string & folder, const std::string & name) const
{
    return joined(folder, name);
}

bool PbFileJob::walk(const PbSideEntry & item, const std::string & toFolder, int parent, int depth,
                     const std::vector<PbSideEntry> * taken, PbOpWatcher * watcher)
{
    if (depth > PB_OP_MAX_DEPTH || (int)(_files.size() + _folders.size()) >= PB_OP_MAX_FILES)
        return fail(PB_OP_TOO_MANY, item.name, NULL);
    std::string name = _to != NULL ? _to->safeName(item.name) : item.name;
    bool conflict = false;
    if (_to != NULL) {
        // The case of the letters is not told, on a server too: whether it tells it is not known, and a
        // needless question or number is better than a file written over another one.
        // Two names of the source may be one name in the target ("a?.fb2" and "a*.fb2" of a server,
        // "A.fb2" and "a.fb2"): the second one gets a number, or it would take the place of the first.
        const std::string given = name;
        for (int n = 2; ; n++) {
            const std::string key = targetOf(toFolder, name);
            if (_targets.insert(pbFoldName(key)).second)
                break;
            const size_t dot = item.dir ? std::string::npos : given.rfind('.');
            char number[24];
            snprintf(number, sizeof(number), " (%d)", n);
            name = dot == std::string::npos || dot == 0 ? given + number
                                                        : given.substr(0, dot) + number + given.substr(dot);
        }
        // what the target has under this name
        bool dirThere = false;
        const PbSideEntry * found = NULL;
        for (size_t i = 0; taken != NULL && i < taken->size(); i++)
            // the very name goes before one in other letters
            if ((*taken)[i].name == name || (found == NULL && pbFoldName((*taken)[i].name) == pbFoldName(name)))
                found = &(*taken)[i];
        if (found != NULL) {
            conflict = true;
            dirThere = found->dir;
            name = found->name;
        }
        // (the storage knows more alphabets than pbFoldName)
        struct stat st;
        if (taken != NULL && !conflict && _to->local() && stat(targetOf(toFolder, name).c_str(), &st) == 0) {
            conflict = true;
            dirThere = S_ISDIR(st.st_mode);
        }
        if (conflict && dirThere != item.dir)
            return fail(PB_OP_NAME_TAKEN, item.name, NULL);
    }
    if (!item.dir) {
        File f;
        f.source = item;
        f.folder = toFolder;
        f.name = name;
        f.parent = parent;
        f.conflict = conflict;
        f.finished = false;
        _files.push_back(f);
        _bytes += item.size;
        if (f.conflict)
            _conflicts++;
        return true;
    }
    Folder d;
    d.source = item;
    d.folder = toFolder;
    d.name = name;
    d.parent = parent;
    d.exists = conflict;
    d.ready = d.exists;
    d.whole = true;
    const int index = (int)_folders.size();
    _folders.push_back(d);
    if (watcher != NULL && !watcher->step(0, 0, item.name, 0, 0))
        return fail(PB_OP_CANCELLED, item.name, NULL);
    std::vector<PbSideEntry> inside, insideTaken;
    if (!_from.list(item.path, inside))
        return fail(PB_OP_LIST, item.name, &_from);
    const std::string target = targetOf(toFolder, d.name);
    if (d.exists && !_to->list(target, insideTaken))
        return fail(PB_OP_LIST, item.name, _to);
    // by the names: a folder gives them in an order of its own
    std::sort(inside.begin(), inside.end(), byName);
    for (size_t i = 0; !_marker.empty() && i < inside.size(); i++)
        if (inside[i].name == _marker)
            return fail(PB_OP_INTO_ITSELF, item.name, NULL);
    for (size_t i = 0; i < inside.size(); i++)
        if (!walk(inside[i], target, index, depth + 1, d.exists ? &insideTaken : NULL, watcher))
            return false;
    return true;
}

bool PbFileJob::replaces(const std::string & path) const
{
    for (size_t i = 0; i < _files.size(); i++)
        if (_files[i].conflict && targetOf(_files[i].folder, _files[i].name) == path)
            return true;
    return false;
}

bool PbFileJob::plan(const std::string & fromFolder, const std::string & toFolder, PbOpWatcher * watcher)
{
    if (_kind == REMOVE || _from.local() || _to->local() || _sameServer)
        return look(fromFolder, toFolder, watcher);
    // Two connections may lead to one folder: an address and a name of one computer, two logins, FTP and
    // SMB of one disk. A move of a file onto itself would end with its deletion. The addresses do not
    // tell it, a folder made in the target for a moment does: it is seen in the source, or not.
    char name[64];
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    snprintf(name, sizeof(name), "cr3-check-%lx-%lx-%x", (long)now.tv_sec, (long)now.tv_nsec, (unsigned)getpid());
    _to->error.clear();
    if (!_to->makeFolder(toFolder, name))
        return fail(PB_OP_MAKE_FOLDER, std::string(), _to);
    std::vector<PbSideEntry> source;
    bool ok = true;
    if (!_from.list(fromFolder, source))
        ok = fail(PB_OP_LIST, std::string(), &_from);
    for (size_t i = 0; ok && i < source.size(); i++)
        if (source[i].name == name)
            ok = fail(PB_OP_SAME_FOLDER, std::string(), NULL);
    if (ok) {
        _marker = name;
        ok = look(fromFolder, toFolder, watcher);
        _marker.clear();
    }
    if (!_to->remove(targetOf(toFolder, name), true))
        leftover = targetOf(toFolder, name);
    return ok;
}

bool PbFileJob::look(const std::string & fromFolder, const std::string & toFolder, PbOpWatcher * watcher)
{
    std::vector<PbSideEntry> taken;
    if (_kind != REMOVE) {
        const bool bothLocal = _from.local() && _to->local();
        if (bothLocal || _sameServer) {
            struct stat a, b;
            if (fromFolder == toFolder || (bothLocal && stat(fromFolder.c_str(), &a) == 0
                                           && stat(toFolder.c_str(), &b) == 0 && sameFile(a, b)))
                return fail(PB_OP_SAME_FOLDER, std::string(), NULL);
            for (size_t i = 0; i < _items.size(); i++) {
                const std::string & p = _items[i].path;
                if (_items[i].dir && (toFolder == p || toFolder.compare(0, p.size() + 1, p + "/") == 0))
                    return fail(PB_OP_INTO_ITSELF, _items[i].name, NULL);
            }
            if (_sameServer) {
                _sameDisk = true;
            } else if (stat(fromFolder.c_str(), &a) == 0 && stat(toFolder.c_str(), &b) == 0) {
                _sameDisk = a.st_dev == b.st_dev;
            }
        }
        if (!_to->list(toFolder, taken))
            return fail(PB_OP_LIST, toFolder, _to);
    }
    for (size_t i = 0; i < _items.size(); i++)
        if (!walk(_items[i], toFolder, -1, 0, _kind == REMOVE ? NULL : &taken, watcher))
            return false;
    if (_kind == REMOVE || (_kind == MOVE && _sameDisk))
        return true;
    // the room: the whole of the job in the target, and the largest file where it waits
    long long largest = 0;
    const long long limit = _to->largestFile(toFolder);
    for (size_t i = 0; i < _files.size(); i++) {
        if (_files[i].source.size > largest)
            largest = _files[i].source.size;
        if (limit > 0 && _files[i].source.size > limit)
            return fail(PB_OP_TOO_LARGE, _files[i].source.name, NULL);
    }
    const long long room = _to->freeSpace(toFolder);
    if (room >= 0 && room < _bytes)
        return fail(PB_OP_NO_ROOM, std::string(), NULL);
    if (!_from.local() && !_to->local()) {
        PbLocalSide reader;
        const long long temp = reader.freeSpace(_tempDir);
        if (temp >= 0 && temp < largest)
            return fail(PB_OP_NO_ROOM, std::string(), NULL);
        if (largest > reader.largestFile(_tempDir))
            return fail(PB_OP_TOO_LARGE, std::string(), NULL);
    }
    return true;
}

void PbFileJob::notWhole(int folder)
{
    for (; folder >= 0; folder = _folders[folder].parent)
        _folders[folder].whole = false;
}

/// a folder the target does not have goes there by one rename, with all that is in it
bool PbFileJob::renameWhole(size_t folder)
{
    Folder & d = _folders[folder];
    if (!_to->rename(d.source.path, true, d.folder, d.name))
        return false;
    const std::string target = targetOf(d.folder, d.name);
    d.ready = true;
    // what is in it has moved with it
    std::vector<bool> inside(_folders.size(), false);
    inside[folder] = true;
    for (size_t i = folder + 1; i < _folders.size(); i++)
        if (_folders[i].parent >= 0 && inside[_folders[i].parent]) {
            inside[i] = true;
            _folders[i].ready = true;
        }
    for (size_t i = 0; i < _files.size(); i++) {
        File & f = _files[i];
        if (f.parent < 0 || !inside[f.parent])
            continue;
        f.finished = true;
        done++;
        if (_from.local()) {
            // the names inside stay as they were, whatever safeName would make of them
            placed.push_back(std::make_pair(f.source.path, target + f.source.path.substr(d.source.path.size())));
            gone.push_back(f.source);
        }
    }
    if (_from.local())
        placedFolders.push_back(std::make_pair(d.source.path, target));
    // nothing of it is left to be deleted
    for (size_t i = 0; i < _folders.size(); i++)
        if (inside[i])
            _folders[i].whole = false;
    return true;
}

bool PbFileJob::transfer(size_t index, bool replace, PbOpWatcher * watcher)
{
    File & f = _files[index];
    Relay relay;
    relay.watcher = watcher;
    relay.file = (int)index + 1;
    relay.files = (int)_files.size();
    relay.name = f.source.name;
    relay.stopped = false;
    if (!relayStep(0, (double)f.source.size, &relay))
        return fail(PB_OP_CANCELLED, f.source.name, NULL);
    _from.error.clear();
    if (_kind == REMOVE) {
        if (!_from.remove(f.source.path, false))
            return fail(PB_OP_REMOVE, f.source.name, &_from);
        if (_from.local())
            gone.push_back(f.source);
        done++;
        return true;
    }
    _to->error.clear();
    _to->nameTaken = false;
    if (f.conflict && !replace) {
        skipped++;
        notWhole(f.parent);
        return true;
    }
    const std::string target = targetOf(f.folder, f.name);
    if (f.conflict && _to->local()) {
        PbSideEntry old;
        old.name = f.name;
        old.path = target;
        struct stat st;
        if (stat(target.c_str(), &st) == 0) {
            old.size = (long long)st.st_size;
            old.mtime = (long long)st.st_mtime;
        }
        gone.push_back(old);
    }
    // a name taken after the plan (or by a file of this very job): nothing is written over it
    struct stat now;
    if (!f.conflict && _to->local() && stat(target.c_str(), &now) == 0)
        return fail(PB_OP_NAME_TAKEN, f.source.name, NULL);
    bool moved = false;
    if (_kind == MOVE && _sameDisk) {
        // a file of that name goes first: a server renames onto none (on the reader the rename
        // itself replaces it, and nothing is lost when it fails)
        if (f.conflict && !_to->local() && !_to->remove(target, false))
            return fail(PB_OP_WRITE, f.source.name, _to);
        errno = 0;
        moved = _to->rename(f.source.path, false, f.folder, f.name);
        // two mounted folders of one disk: the file is copied, as between two disks
        if (!moved && _from.local() && errno == EXDEV)
            _sameDisk = false;
        else if (!moved)
            return fail(PB_OP_WRITE, f.source.name, _to);
    }
    if (!moved) {
        bool ok;
        PbFileSide * at = _to;
        PbOpFailure why = PB_OP_WRITE;
        if (_from.local()) {
            ok = _to->write(f.source.path, f.folder, f.name, f.conflict, relayStep, &relay);
        } else if (_to->local()) {
            const std::string part = target + PB_OP_PART;
            at = &_from;
            why = PB_OP_READ;
            ok = _from.read(f.source.path, part, relayStep, &relay) && whole(part, f.source.size);
            if (ok && ::rename(part.c_str(), target.c_str()) != 0) {
                ok = false;
                at = _to;
                why = PB_OP_WRITE;
            }
            if (!ok)
                unlink(part.c_str());
        } else {
            // from a server to a server: through a file of the reader
            const std::string temp = joined(_tempDir, "transfer" PB_OP_PART);
            at = &_from;
            why = PB_OP_READ;
            ok = _from.read(f.source.path, temp, relayStep, &relay) && whole(temp, f.source.size);
            if (ok) {
                at = _to;
                why = PB_OP_WRITE;
                ok = _to->write(temp, f.folder, f.name, f.conflict, relayStep, &relay);
            }
            unlink(temp.c_str());
        }
        if (!ok && at == _to && _to->nameTaken)
            return fail(PB_OP_NAME_TAKEN, f.source.name, NULL);
        if (!ok)
            return relay.stopped ? fail(PB_OP_CANCELLED, f.source.name, NULL) : fail(why, f.source.name, at);
        if (_kind == MOVE && !_from.remove(f.source.path, false)) {
            // the copy is there and the source too
            done++;
            f.finished = true;
            return fail(PB_OP_REMOVE, f.source.name, &_from);
        }
    }
    done++;
    f.finished = true;
    if (_from.local() && _kind == MOVE)
        gone.push_back(f.source);
    if (_from.local() && _to->local())
        placed.push_back(std::make_pair(f.source.path, target));
    return true;
}

void PbFileJob::run(bool replace, PbOpWatcher * watcher)
{
    failure = PB_OP_OK;
    failedName.clear();
    error.clear();
    // the folder of the check that did not go at once
    if (!leftover.empty() && _to->remove(leftover, true))
        leftover.clear();
    if (_kind != REMOVE) {
        for (size_t i = 0; i < _folders.size(); i++) {
            Folder & d = _folders[i];
            if (d.ready)
                continue;
            if (d.parent >= 0 && !_folders[d.parent].ready) {
                notWhole((int)i);
                continue;
            }
            _to->error.clear();
            if (_kind == MOVE && _sameDisk && renameWhole(i))
                continue;
            _to->error.clear();
            if (_to->makeFolder(d.folder, d.name)) {
                d.ready = true;
            } else {
                notWhole((int)i);
                fail(PB_OP_MAKE_FOLDER, d.source.name, _to);
            }
        }
    }
    int inRow = 0;
    for (size_t i = 0; i < _files.size(); i++) {
        if (_files[i].finished)
            continue;
        if (_kind != REMOVE && _files[i].parent >= 0 && !_folders[_files[i].parent].ready) {
            // its folder could not be made: told already, and no sign of a server that is gone
            failed++;
            continue;
        }
        if (!transfer(i, replace, watcher)) {
            notWhole(_files[i].parent);
            if (!cancelled)
                failed++;
            // a server that is gone fails every file, each after its own wait
            if (cancelled || ++inRow >= 3) {
                // the files not reached yet stay where they are
                for (size_t k = i + 1; k < _files.size(); k++)
                    notWhole(_files[k].parent);
                break;
            }
        } else {
            inRow = 0;
        }
    }
    if (_kind == COPY)
        return;
    // the folders emptied, the innermost first
    for (size_t i = _folders.size(); i-- > 0;) {
        if (!_folders[i].whole)
            continue;
        _from.error.clear();
        if (!_from.remove(_folders[i].source.path, true)) {
            notWhole((int)i);
            fail(PB_OP_REMOVE, _folders[i].source.name, &_from);
        } else if (_from.local() && _kind == MOVE && _to->local()) {
            placedFolders.push_back(std::make_pair(_folders[i].source.path, targetOf(_folders[i].folder, _folders[i].name)));
        }
    }
}

bool pbRenameLocal(const std::string & path, const std::string & name, PbOpFailure & why)
{
    const size_t slash = path.rfind('/');
    const std::string target = joined(slash == std::string::npos ? std::string(".") : path.substr(0, slash + 1), name);
    struct stat a, b;
    why = PB_OP_READ;
    if (stat(path.c_str(), &a) != 0)
        return false;
    why = PB_OP_NAME_TAKEN;
    if (stat(target.c_str(), &b) == 0 && !sameFile(a, b))
        return false;
    why = PB_OP_WRITE;
    if (target == path) {
        why = PB_OP_OK;
        return true;
    }
    if (stat(target.c_str(), &b) != 0) {
        if (rename(path.c_str(), target.c_str()) != 0)
            return false;
        why = PB_OP_OK;
        return true;
    }
    // Only the case of the letters changes: on FAT both names are one file, and a rename from one to the
    // other does nothing and says it did. It goes over a third name, and the folder is asked what came of it.
    std::string between = target + PB_OP_PART;
    while (stat(between.c_str(), &b) == 0)
        between += "~";
    if (rename(path.c_str(), between.c_str()) != 0)
        return false;
    if (rename(between.c_str(), target.c_str()) != 0) {
        rename(between.c_str(), path.c_str());
        return false;
    }
    PbLocalSide side;
    std::vector<PbSideEntry> now;
    if (side.list(slash == std::string::npos ? std::string(".") : path.substr(0, slash), now))
        for (size_t i = 0; i < now.size(); i++)
            if (now[i].name == name) {
                why = PB_OP_OK;
                return true;
            }
    return false;
}

std::string pbFoldName(const std::string & name)
{
    std::string r;
    for (size_t i = 0; i < name.size(); i++) {
        const unsigned char c = (unsigned char)name[i];
        if (c >= 'A' && c <= 'Z') {
            r += (char)(c + 32);
            continue;
        }
        // the letters of the three alphabets take two bytes
        if ((c & 0xE0) != 0xC0 || i + 1 >= name.size()) {
            r += (char)c;
            continue;
        }
        unsigned u = (c & 0x1F) << 6 | ((unsigned char)name[++i] & 0x3F);
        if ((u >= 0xC0 && u <= 0xDE && u != 0xD7) || (u >= 0x391 && u <= 0x3AB) || (u >= 0x410 && u <= 0x42F))
            u += 32;
        else if (u >= 0x400 && u <= 0x40F)
            u += 80;
        else if ((u >= 0x100 && u <= 0x137) || (u >= 0x14A && u <= 0x177) || (u >= 0x460 && u <= 0x481) || (u >= 0x48A && u <= 0x4BF)
                 || (u >= 0x4D0 && u <= 0x52F))
            u |= 1;
        else if ((u >= 0x139 && u <= 0x148) || (u >= 0x179 && u <= 0x17E) || (u >= 0x4C1 && u <= 0x4CE))
            u += u & 1;
        r += (char)(0xC0 | u >> 6);
        r += (char)(0x80 | (u & 0x3F));
    }
    return r;
}
