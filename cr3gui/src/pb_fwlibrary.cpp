#include "pb_fwlibrary.h"

#include <dlfcn.h>
#include <stddef.h>
#include <unistd.h>

namespace {

// The SQLite of the firmware, looked up at run time: a reader without it starts the program too.
// The numbers are those of sqlite3.h.
struct sqlite3;
struct sqlite3_stmt;
enum { SQL_OK = 0, SQL_ROW = 100, SQL_DONE = 101, SQL_OPEN_READONLY = 1, SQL_OPEN_READWRITE = 2 };
#define SQL_TRANSIENT ((void (*)(void *))-1)
// how long another program of the firmware is waited for when it writes
enum { SQL_BUSY_MS = 2000, SQL_BUSY_READ_MS = 500 };

struct Sqlite {
    int (*open_v2)(const char *, sqlite3 **, int, const char *);
    int (*close)(sqlite3 *);
    int (*busy_timeout)(sqlite3 *, int);
    int (*prepare_v2)(sqlite3 *, const char *, int, sqlite3_stmt **, const char **);
    int (*bind_int64)(sqlite3_stmt *, int, long long);
    int (*bind_text)(sqlite3_stmt *, int, const char *, int, void (*)(void *));
    int (*step)(sqlite3_stmt *);
    long long (*column_int64)(sqlite3_stmt *, int);
    const unsigned char * (*column_text)(sqlite3_stmt *, int);
    int (*finalize)(sqlite3_stmt *);
    int (*changes)(sqlite3 *);
    const char * (*errmsg)(sqlite3 *);
    bool ok;

    template <class F> void take(void * lib, const char * name, F & f)
    {
        *(void **)(&f) = dlsym(lib, name);
        if (f == NULL)
            ok = false;
    }

    Sqlite() : ok(false)
    {
        void * lib = dlopen("libsqlite3.so.0", RTLD_LAZY);
        if (lib == NULL)
            return;
        ok = true;
        take(lib, "sqlite3_open_v2", open_v2);
        take(lib, "sqlite3_close", close);
        take(lib, "sqlite3_busy_timeout", busy_timeout);
        take(lib, "sqlite3_prepare_v2", prepare_v2);
        take(lib, "sqlite3_bind_int64", bind_int64);
        take(lib, "sqlite3_bind_text", bind_text);
        take(lib, "sqlite3_step", step);
        take(lib, "sqlite3_column_int64", column_int64);
        take(lib, "sqlite3_column_text", column_text);
        take(lib, "sqlite3_finalize", finalize);
        take(lib, "sqlite3_changes", changes);
        take(lib, "sqlite3_errmsg", errmsg);
    }
};

const Sqlite & sql()
{
    static Sqlite s;
    return s;
}

// One statement of the open database.
class Query {
    sqlite3_stmt * _st;
    int _n;
    bool _ok;
public:
    Query(sqlite3 * db, const char * text) : _st(NULL), _n(0)
    {
        _ok = sql().prepare_v2(db, text, -1, &_st, NULL) == SQL_OK && _st != NULL;
    }
    ~Query()
    {
        if (_st != NULL)
            sql().finalize(_st);
    }
    Query & add(long long v)
    {
        _ok = _ok && sql().bind_int64(_st, ++_n, v) == SQL_OK;
        return *this;
    }
    Query & add(const std::string & v)
    {
        _ok = _ok && sql().bind_text(_st, ++_n, v.c_str(), (int)v.length(), SQL_TRANSIENT) == SQL_OK;
        return *this;
    }
    // SQL_ROW, SQL_DONE or an error
    int step() { return _ok ? sql().step(_st) : -1; }
    long long number(int column) { return sql().column_int64(_st, column); }
    std::string text(int column)
    {
        const unsigned char * s = sql().column_text(_st, column);
        return s != NULL ? std::string((const char *)s) : std::string();
    }
};

PbFwLibraryResult write(sqlite3 * db, const std::string & folder, const std::string & name,
                        const std::string & profile, long long openTime, int page, int pages, std::string & what)
{
    long long profileId = 0, book = 0;
    {
        Query q(db, "SELECT id FROM profiles WHERE name = ?");
        const int rc = q.add(profile).step();
        if (rc != SQL_ROW) {
            what = rc == SQL_DONE ? "no profile " + profile : std::string(sql().errmsg(db));
            return PB_FWLIB_ERROR;
        }
        profileId = q.number(0);
    }
    {
        Query q(db, "SELECT f.book_id FROM files f JOIN folders d ON d.id = f.folder_id"
                    " WHERE d.name = ? AND f.filename = ? AND f.book_id IS NOT NULL LIMIT 1");
        const int rc = q.add(folder).add(name).step();
        if (rc == SQL_DONE)
            return PB_FWLIB_NO_BOOK;
        if (rc != SQL_ROW) {
            what = sql().errmsg(db);
            return PB_FWLIB_ERROR;
        }
        book = q.number(0);
    }
    {
        Query q(db, "UPDATE books_settings SET opentime = ?, cpage = ?, npage = ? WHERE bookid = ? AND profileid = ?");
        if (q.add(openTime).add((long long)page).add((long long)pages).add(book).add(profileId).step() != SQL_DONE) {
            what = sql().errmsg(db);
            return PB_FWLIB_ERROR;
        }
    }
    if (sql().changes(db) > 0)
        return PB_FWLIB_WRITTEN;
    // never opened before: the row the way the firmware makes it
    Query q(db, "INSERT OR IGNORE INTO books_settings (bookid, profileid, position, position_ts, cpage, npage, opentime,"
                " completed, favorite, favorite_ts, custom) VALUES (?, ?, '', 0, ?, ?, ?, 0, 0, 0, '')");
    if (q.add(book).add(profileId).add((long long)page).add((long long)pages).add(openTime).step() != SQL_DONE) {
        what = sql().errmsg(db);
        return PB_FWLIB_ERROR;
    }
    return PB_FWLIB_WRITTEN;
}

} // namespace

bool pbFwLibraryTitles(const char * path, std::map<std::string, PbFwTitle> & titles, std::string & what)
{
    if (access(path, R_OK) != 0 || !sql().ok) {
        what = "not there";
        return false;
    }
    sqlite3 * db = NULL;
    bool ok = false;
    if (sql().open_v2(path, &db, SQL_OPEN_READONLY, NULL) == SQL_OK) {
        // a reader who waits for the search: the names of the files do without the library
        sql().busy_timeout(db, SQL_BUSY_READ_MS);
        Query q(db, "SELECT d.name, f.filename, b.title, b.author FROM files f JOIN folders d ON d.id = f.folder_id"
                    " JOIN books_impl b ON b.id = f.book_id");
        int rc;
        while ((rc = q.step()) == SQL_ROW) {
            PbFwTitle & t = titles[q.text(0) + "/" + q.text(1)];
            t.title = q.text(2);
            t.author = q.text(3);
        }
        ok = rc == SQL_DONE;
    }
    if (!ok)
        what = db != NULL ? sql().errmsg(db) : "not opened";
    if (db != NULL)
        sql().close(db);
    return ok;
}

PbFwLibraryResult pbFwLibraryBookOpened(const char * path, const std::string & file, const std::string & profile,
                                        long long openTime, int page, int pages, std::string & what)
{
    const size_t slash = file.rfind('/');
    if (slash == std::string::npos || slash == 0 || access(path, R_OK | W_OK) != 0 || !sql().ok)
        return PB_FWLIB_NOT_THERE;
    sqlite3 * db = NULL;
    PbFwLibraryResult res = PB_FWLIB_ERROR;
    if (sql().open_v2(path, &db, SQL_OPEN_READWRITE, NULL) == SQL_OK) {
        sql().busy_timeout(db, SQL_BUSY_MS);
        res = write(db, file.substr(0, slash), file.substr(slash + 1), profile.empty() ? "default" : profile, openTime,
                    page, pages, what);
    } else
        what = db != NULL ? sql().errmsg(db) : "not opened";
    if (db != NULL)
        sql().close(db);
    return res;
}
