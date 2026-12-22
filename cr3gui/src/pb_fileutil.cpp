/*
 * Small helpers for files. See pb_fileutil.h.
 */
#include "pb_fileutil.h"

#include <string.h>
#include <time.h>
#include <unistd.h>

bool pbCommitFile(FILE * f, bool written, const std::string & temp, const std::string & path, bool toDisk)
{
    if (f == NULL)
        return false;
    bool ok = written && ferror(f) == 0 && fflush(f) == 0;
    if (ok && toDisk)
        ok = fsync(fileno(f)) == 0;
    if (fclose(f) != 0)
        ok = false;
    if (ok && rename(temp.c_str(), path.c_str()) == 0)
        return true;
    unlink(temp.c_str());
    return false;
}

std::string pbUtf8Head(const std::string & text, size_t max)
{
    if (text.size() <= max)
        return text;
    size_t end = max;
    // text[end] is the first byte left out: a byte inside a character means it is cut in two
    while (end > 0 && ((unsigned char)text[end] & 0xC0) == 0x80)
        end--;
    return text.substr(0, end);
}

std::string pbSafeFileName(const std::string & given)
{
    std::string name = given;
    const size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos)
        name = name.substr(slash + 1);
    std::string r;
    for (size_t i = 0; i < name.size(); i++) {
        const unsigned char c = (unsigned char)name[i];
        if (c < 32 || strchr("<>:\"|?*", c) != NULL)
            r += '_';
        else
            r += (char)c;
    }
    while (!r.empty() && (r[0] == '.' || r[0] == ' '))
        r.erase(0, 1);
    while (!r.empty() && (r[r.size() - 1] == '.' || r[r.size() - 1] == ' '))
        r.resize(r.size() - 1);
    if (r.size() > 200) {
        const size_t dot = r.rfind('.');
        const std::string ext = dot != std::string::npos && r.size() - dot <= 10 ? r.substr(dot) : std::string();
        r = pbUtf8Head(r, 200 - ext.size()) + ext;
    }
    return r.empty() ? std::string("file") : r;
}

long long pbMonotonicMs()
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return (long long)time(NULL) * 1000;
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
