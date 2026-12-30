// The files of the manager on a FAT32 storage, as the reader has: fat_test <folder on it>
#include "pb_fileops.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
static int bad = 0;
#define CK(what, cond) do { const bool ok_ = (cond); if (!ok_) bad++; printf("%s %s\n", ok_ ? "ok  " : "FAIL", what); } while (0)
static std::string root;
static void put(const std::string & name, const char * text) { FILE * f = fopen((root + name).c_str(), "wb"); if (f) { fputs(text, f); fclose(f); } }
static std::string get(const std::string & name) { char b[100] = ""; FILE * f = fopen((root + name).c_str(), "rb"); if (!f) return "none"; if (!fgets(b, 99, f)) b[0] = 0; fclose(f); return b; }
static bool has(const std::string & folder, const std::string & name)
{
    PbLocalSide side; std::vector<PbSideEntry> e;
    side.list(root + folder, e);
    for (size_t i = 0; i < e.size(); i++) if (e[i].name == name) return true;
    return false;
}
int main(int, char ** v)
{
    root = std::string(v[1]) + "/";
    PbOpFailure why;
    put("book.fb2", "a"); put("other.fb2", "b");
    CK("only the case changes: the folder has the new name", pbRenameLocal(root + "book.fb2", "Book.fb2", why) && has("", "Book.fb2") && !has("", "book.fb2") && get("Book.fb2") == "a");
    put("BOOK.fb2.cr3part", "kept");
    CK("the third name is a free one", pbRenameLocal(root + "Book.fb2", "BOOK.fb2", why) && pbRenameLocal(root + "BOOK.fb2", "Book.fb2", why) && get("BOOK.fb2.cr3part") == "kept" && has("", "Book.fb2"));
    CK("another file is not written over", !pbRenameLocal(root + "Book.fb2", "OTHER.FB2", why) && why == PB_OP_NAME_TAKEN && get("other.fb2") == "b");
    CK("a name of FAT", pbRenameLocal(root + "Book.fb2", "Книга № 1, часть 2.fb2", why) && has("", "Книга № 1, часть 2.fb2"));
    mkdir((root + "s").c_str(), 0777); mkdir((root + "s/Папка").c_str(), 0777); mkdir((root + "d").c_str(), 0777);
    put("s/Папка/A.fb2", "1"); put("s/Папка/b.epub", "2"); put("d/a.FB2", "old");
    PbLocalSide side;
    PbSideEntry e; e.name = "Папка"; e.path = root + "s/Папка"; e.dir = true;
    PbFileJob move(PbFileJob::MOVE, side, &side, false, root);
    move.add(e);
    CK("a folder moved", move.plan(root + "s", root + "d", NULL) && (move.run(false, NULL), move.done == 2) && has("d/Папка", "A.fb2") && !has("s", "Папка"));
    PbSideEntry a; a.name = "A.fb2"; a.path = root + "d/Папка/A.fb2"; a.size = 1;
    PbFileJob copy(PbFileJob::COPY, side, &side, false, root);
    copy.add(a);
    CK("a name in other letters is taken", copy.plan(root + "d/Папка", root + "d", NULL) && copy.conflicts() == 1);
    copy.run(true, NULL);
    CK("and replaced when it may be", copy.failure == PB_OP_OK && get("d/a.fb2") == "1");
    printf("%d failed\n", bad);
    return bad != 0;
}
