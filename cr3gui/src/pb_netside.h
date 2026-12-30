/*
 * A network server (pb_netsrc.h) as a side of the file operations (pb_fileops.h). Used by the file
 * manager and by its checks on a PC (dev/tests/filemgr).
 */
#ifndef PB_NETSIDE_H_INCLUDED
#define PB_NETSIDE_H_INCLUDED

#include "pb_fileops.h"
#include "pb_netsrc.h"

class PbNetSide : public PbFileSide
{
    PbNetSource & _source;
    bool told(bool ok)
    {
        if (!ok)
            error = _source.error;
        return ok;
    }
public:
    PbNetSide(PbNetSource & source) : _source(source) {}
    virtual bool local() const { return false; }
    virtual bool list(const std::string & folder, std::vector<PbSideEntry> & entries)
    {
        std::vector<PbNetEntry> found;
        entries.clear();
        if (!told(_source.list(folder, found)))
            return false;
        for (size_t i = 0; i < found.size(); i++) {
            PbSideEntry e;
            e.name = found[i].name;
            e.path = found[i].path;
            e.dir = found[i].dir;
            e.size = found[i].size;
            e.mtime = found[i].mtime;
            entries.push_back(e);
        }
        return true;
    }
    virtual bool read(const std::string & path, const std::string & localFile, PbSideProgress progress, void * data)
    {
        return told(_source.download(path, localFile, progress, data));
    }
    virtual bool write(const std::string & localFile, const std::string & folder, const std::string & name, bool replace,
                       PbSideProgress progress, void * data)
    {
        const bool ok = told(_source.upload(localFile, folder, name, replace, progress, data));
        nameTaken = _source.nameTaken;
        return ok;
    }
    virtual bool remove(const std::string & path, bool dir) { return told(_source.remove(path, dir)); }
    virtual bool makeFolder(const std::string & folder, const std::string & name)
    {
        return told(_source.makeFolder(folder, name));
    }
    virtual bool rename(const std::string & path, bool dir, const std::string & folder, const std::string & name)
    {
        return told(_source.rename(path, dir, folder, name));
    }
};

#endif
