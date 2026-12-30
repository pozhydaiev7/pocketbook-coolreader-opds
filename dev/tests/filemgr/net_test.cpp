// The network folders under the file operations: PbNetSide over the FTP and WebDAV code of the program
// against the small servers of servers.py.   net_test <ftp port> <dav port> <folder of the servers> <work folder>
#include "pb_netside.h"
#include <crengine.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

using std::string;
static int bad = 0;
static string part;
#define CK(what, cond) do { const bool ok_ = (cond); if (!ok_) bad++; printf("%s %s: %s\n", ok_ ? "ok  " : "FAIL", part.c_str(), what); } while (0)

static string run(const string & command)
{
    FILE * f = popen(command.c_str(), "r");
    string out;
    char b[4096];
    size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0)
        out.append(b, n);
    pclose(f);
    return out;
}
static string tree(const string & dir) { return run("cd '" + dir + "' && find . -type f -exec md5sum {} + | sort -k2; cd '" + dir + "' && find . -type d | sort"); }

static bool job(PbFileJob::Kind kind, PbFileSide & from, const string & fromDir, PbFileSide * to, const string & toDir, bool same,
                const string & temp, bool replace, PbFileJob *& result, PbOpWatcher * watcher = NULL)
{
    delete result;
    result = new PbFileJob(kind, from, to, same, temp);
    std::vector<PbSideEntry> items;
    if (!from.list(fromDir, items))
        return false;
    for (size_t i = 0; i < items.size(); i++)
        if (items[i].name != "keep")
            result->add(items[i]);
    const bool planned = result->plan(fromDir, toDir, NULL);
    if (planned)
        result->run(replace, watcher);
    if (result->failure != PB_OP_OK)
        printf("     %s, failure %d at %s: %s\n", planned ? "run" : "plan", result->failure, result->failedName.c_str(), result->error.c_str());
    if (!planned)
        return false;
    return result->failure == PB_OP_OK;
}

struct StopAt : PbOpWatcher
{
    virtual bool step(int, int, const string &, double done, double) { return done < 100000; }
};

static void server(PbNetSource & source, PbNetSource & second, const string & root, const string & work)
{
    PbNetSide net(source), other(second);
    PbLocalSide reader;
    PbFileJob * j = NULL;
    const string a = work + "/a", b = work + "/b", tmp = work + "/tmp";
    run("rm -rf '" + root + "'/* '" + a + "' '" + b + "' '" + tmp + "'; mkdir -p '" + a + "/Папка с книгами/пустая' '" + b + "' '" + tmp + "'");
    run("cd '" + a + "' && echo book > 'Папка с книгами/Книга #1 (50%).fb2' && head -c 3000000 /dev/urandom > 'Папка с книгами/big.pdf' && echo h > 'Папка с книгами/.hidden' && echo t > 'a b+c.txt' && : > empty.txt");
    const string whole = tree(a);
    CK("copied to the server", job(PbFileJob::COPY, reader, a, &net, "/", false, tmp, false, j) && j->done == 5);
    CK("byte for byte, all folders", tree(root) == whole);
    CK("copied back", job(PbFileJob::COPY, net, "/", &reader, b, false, tmp, false, j) && tree(b) == whole);
    CK("names taken are seen", !job(PbFileJob::COPY, net, "/", &reader, b, false, tmp, false, j) || (j->conflicts() == 5 && j->skipped == 5));
    run("echo new > '" + a + "/a b+c.txt'");
    CK("replaced on the server", job(PbFileJob::COPY, reader, a, &net, "/", false, tmp, true, j) && tree(root) == tree(a));
    // on the server itself: a rename
    CK("a folder made", net.makeFolder("/", "keep"));
    CK("moved inside the server", job(PbFileJob::MOVE, net, "/", &net, "/keep", true, tmp, false, j) && tree(root + "/keep") == tree(a));
    CK("one name there again: refused", !net.rename("/keep/empty.txt", false, "/keep", "a b+c.txt"));
    // two cards of one folder, and of a folder inside: told by a look, not by the address
    CK("one folder under two cards: refused", !job(PbFileJob::MOVE, net, "/keep", &other, "/keep", false, tmp, true, j) && j->failure == PB_OP_SAME_FOLDER);
    CK("nothing of it is changed", tree(root + "/keep") == tree(a));
    // a name taken after the plan is not written over
    run("echo mine > '" + root + "/late.txt'; echo other > '" + b + "/late.txt'");
    CK("without leave a file stays", !source.upload(b + "/late.txt", "/", "late.txt", false, NULL, NULL) && source.nameTaken && run("cat '" + root + "/late.txt'; ls '" + root + "' | grep -c cr3part") == "mine\n0\n");
    CK("with leave it is replaced", source.upload(b + "/late.txt", "/", "late.txt", true, NULL, NULL) && run("cat '" + root + "/late.txt'") == "other\n");
    source.remove("/late.txt", false);
    // to another connection, through a file of the reader
    run("mkdir -p '" + root + "/second'");
    CK("from one server to another", job(PbFileJob::MOVE, net, "/keep", &other, "/second", false, tmp, false, j) && tree(root + "/second") == tree(a));
    CK("the source is empty, nothing waits here", tree(root + "/keep") == ".\n" && tree(tmp) == ".\n");
    CK("moved to the reader", (run("rm -rf '" + b + "'; mkdir '" + b + "'"), job(PbFileJob::MOVE, net, "/second", &reader, b, false, tmp, false, j)) && tree(b) == tree(a) && tree(root + "/second") == ".\n");
    // stopped inside the large file
    run("rm -rf '" + root + "'/*; echo old > '" + root + "/big.pdf'");
    StopAt stop;
    PbFileJob one(PbFileJob::MOVE, reader, &net, false, tmp);
    PbSideEntry e;
    e.name = "big.pdf"; e.path = b + "/Папка с книгами/big.pdf"; e.size = 3000000;
    one.add(e);
    one.plan(b + "/Папка с книгами", "/", NULL);
    one.run(true, &stop);
    CK("stopped: the file of the server is as it was", one.cancelled && run("cat '" + root + "/big.pdf'") == "old\n");
    CK("stopped: the source is here, no part is left", access(e.path.c_str(), F_OK) == 0 && run("ls '" + root + "'") == "big.pdf\n");
    job(PbFileJob::COPY, reader, a, &net, "/", false, tmp, true, j);
    CK("deleted with all its folders", job(PbFileJob::REMOVE, net, "/", NULL, "", false, tmp, false, j) && tree(root) == ".\n");
    PbNetSource * none = NULL;
    PbNetServer dead = source.server;
    dead.url = dead.kind == PB_NET_FTP ? "ftp://127.0.0.1:9" : "http://127.0.0.1:9";
    none = PbNetSource::create(dead);
    PbNetSide gone(*none);
    CK("a server that is off: refused, nothing lost", !job(PbFileJob::MOVE, reader, a, &gone, "/", false, tmp, false, j) && !j->error.empty() && access((a + "/a b+c.txt").c_str(), F_OK) == 0);
    CK("one server is known by two cards", source.where("/x") == second.where("/x"));
    delete none;
    delete j;
}

int main(int argc, char ** argv)
{
    if (argc < 5)
        return 2;
    setvbuf(stdout, NULL, _IOLBF, 0);
    InitFontManager(lString8()); // the XML reader of the engine wants one
    for (int kind = 0; kind < 2; kind++) {
        PbNetServer s;
        s.kind = kind == 0 ? PB_NET_FTP : PB_NET_WEBDAV;
        s.url = (kind == 0 ? "ftp://127.0.0.1:" : "http://127.0.0.1:") + string(argv[1 + kind]);
        part = pbNetKindName(s.kind);
        PbNetSource * one = PbNetSource::create(s), * two = PbNetSource::create(s);
        server(*one, *two, argv[3], argv[4]);
        delete one;
        delete two;
    }
    printf("network: %d failed\n", bad);
    return bad != 0;
}
