/*
 * The network servers of the file manager (pb_filemgr.h): FTP, WebDAV and SMB, the reader being
 * the client. Every kind gives the manager the same few actions (the idea of KOReader: one
 * set of actions, the manager does not know which kind it talks to): the list of a folder, a file
 * downloaded, a file uploaded, a file or a folder deleted, a folder made.
 *
 * FTP and WebDAV go through the libcurl of the firmware (web.h), with the certificates of
 * the firmware: the program keeps working without a new version of it (the owner's decision 8 of
 * the plan of 0.0.9.0). SMB goes through libsmb2 (thirdparty/libsmb2): libcurl knows only SMB1,
 * which Windows 10 and 11 and the network disks turn off.
 *
 * The servers are kept in the settings of the program, as the catalogs of OPDS are, their
 * passwords too.
 */
#ifndef PB_NETSRC_H_INCLUDED
#define PB_NETSRC_H_INCLUDED

#include <crgui.h>
#include <string>
#include <vector>

enum PbNetKind {
    PB_NET_FTP = 0,
    PB_NET_WEBDAV,
    PB_NET_SMB,
    PB_NET_KINDS
};

/// the servers in the settings: cr3.pocketbook.net.server.N.kind, .name, .url...; the list ends at a
/// number without a kind
#define PROP_NET_SERVER "cr3.pocketbook.net.server."
#define PB_NET_MAX_SERVERS 30

struct PbNetServer {
    int kind;
    std::string name;
    /// FTP: "ftp://host[:port]"; WebDAV: "https://host[:port]/path"; SMB: the name or the address of
    /// the computer ("smb://host/share/folder" is taken apart)
    std::string url;
    std::string user, password;
    /// the folder the server opens at; "/" or empty: its top
    std::string folder;
    std::string share, domain;          // SMB: the shared folder; the domain or the workgroup
    bool active;                        // FTP: the active mode (PORT) in place of the passive one
    /// no login (the owner: a switch in the card): FTP as "anonymous", WebDAV without one, SMB as a
    /// guest and then a null session; the login and the password of the card are kept, not sent
    bool anonymous;
    PbNetServer() : kind(PB_NET_FTP), active(false), anonymous(true) {}
};

/// "FTP", "WebDAV", "SMB"
const char * pbNetKindName(int kind);
/// The kind can work on this reader: the libcurl of the firmware has its protocol (FTP; HTTP and
/// HTTPS for WebDAV). SMB has its own library and is always there.
bool pbNetKindAvailable(int kind);
std::vector<PbNetServer> pbNetServers(CRPropRef props);
void pbNetServersSave(CRPropRef props, const std::vector<PbNetServer> & list);
/// "a" + "b" -> "a/b", "/" + "b" -> "/b"
std::string pbNetJoin(const std::string & folder, const std::string & name);
/// the folder of a path: "/a/b" -> "/a", "/a" -> "/"
std::string pbNetParent(const std::string & path);

struct PbNetEntry {
    std::string name;
    std::string path;   // from the folder the server opens at: "/a/b.fb2"
    bool dir;
    long long size;
    long long mtime;    // seconds since 1970, UTC; 0: not known
    PbNetEntry() : dir(false), size(0), mtime(0) {}
};

/// done and total bytes; false stops the transfer
typedef bool (*PbNetProgress)(double done, double total, void * data);

class PbNetSource
{
public:
    /// NULL for a kind the reader cannot use
    static PbNetSource * create(const PbNetServer & server);
    virtual ~PbNetSource() {}
    /// the paths are from the folder the server opens at: "/" is that folder
    virtual bool list(const std::string & path, std::vector<PbNetEntry> & entries) = 0;
    /// the file of the server written to localFile (the caller gives a ".part" name and renames it)
    virtual bool download(const std::string & path, const std::string & localFile, PbNetProgress progress,
                          void * data) = 0;
    /// localFile written to the folder of the server under the name: under a temporary one first, so that a
    /// transfer broken off leaves what the server has under this name. replace: a file of the name gives
    /// way; without it the name taken is a failure (nameTaken) and nothing of the server changes.
    bool upload(const std::string & localFile, const std::string & folder, const std::string & name, bool replace,
                PbNetProgress progress, void * data);
    virtual bool remove(const std::string & path, bool dir) = 0;
    virtual bool makeFolder(const std::string & folder, const std::string & name) = 0;
    /// the file or the folder becomes folder/name on the same server; nothing of that name is there
    virtual bool rename(const std::string & path, bool dir, const std::string & folder, const std::string & name) = 0;
    /// The place on the network, in one form for all the cards: two cards of one server (one of a
    /// folder inside the folder of the other) are told by it.
    virtual std::string where(const std::string & path) = 0;

    /// what went wrong, in words for the person (translated)
    std::string error;
    bool nameTaken;
    PbNetServer server;
protected:
    /// the bytes of localFile written to the server under this very name
    virtual bool put(const std::string & localFile, const std::string & folder, const std::string & name,
                     PbNetProgress progress, void * data) = 0;
    PbNetSource(const PbNetServer & s) : nameTaken(false), server(s) {}
};

#endif
