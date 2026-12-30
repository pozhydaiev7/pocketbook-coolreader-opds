/*
 * What the file manager shows of a book. See pb_filemeta.h.
 */
#include "pb_filemeta.h"
#include "pb_fileutil.h"

#include <inkview.h>
#include <lvstreamutils.h>
#include <lvcontainer.h>
#include <lvcontaineriteminfo.h>
#include <lvtinydom.h>
#include <lvimg.h>
#include <lvxmlutils.h>
#include <epubfmt.h>
#include <crlog.h>

#include <dirent.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <map>
#include <set>
#include <vector>

extern "C" {
#include <jpeglib.h>
}

#define PB_META_CACHE_FILE STATEPATH "/cr3/books.cache"
#define PB_META_MARK_FILE  STATEPATH "/cr3/books.reading"
#define PB_THUMB_DIR       STATEPATH "/cr3/covers"
/// a book of a bigger size is not opened to read its title: an FB2 of 60 MB has pictures only
#define PB_META_MAX_FILE   (64LL * 1024 * 1024)
/// the head of an FB2 file that holds its description
#define PB_META_FB2_HEAD   (256 * 1024)

namespace {

struct CacheEntry {
    long long size;
    long long mtime;
    PbBookMeta meta;
};

std::map<std::string, CacheEntry> cache;
bool cacheLoaded = false;
bool cacheDirty = false;

std::string lower(const std::string & s)
{
    std::string r(s);
    for (size_t i = 0; i < r.size(); i++)
        if (r[i] >= 'A' && r[i] <= 'Z')
            r[i] = (char)(r[i] - 'A' + 'a');
    return r;
}

bool endsWith(const std::string & s, const char * tail)
{
    const size_t n = strlen(tail);
    return s.size() > n && s.compare(s.size() - n, n, tail) == 0;
}

/// a value of a line of the cache: no tabs and no line ends in it
std::string field(const lString32 & s)
{
    std::string r = UnicodeToUtf8(s).c_str();
    for (size_t i = 0; i < r.size(); i++)
        if (r[i] == '\t' || r[i] == '\n' || r[i] == '\r')
            r[i] = ' ';
    return r;
}

void split(const std::string & line, std::vector<std::string> & parts)
{
    parts.clear();
    size_t start = 0;
    for (size_t i = 0; i <= line.size(); i++)
        if (i == line.size() || line[i] == '\t') {
            parts.push_back(line.substr(start, i - start));
            start = i + 1;
        }
}

void readCacheFile()
{
    FILE * f = fopen(PB_META_CACHE_FILE, "rb");
    if (f == NULL)
        return;
    std::string text;
    char block[16384];
    size_t got;
    while ((got = fread(block, 1, sizeof(block), f)) > 0)
        text.append(block, got);
    fclose(f);
    std::vector<std::string> parts;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); i++) {
        if (i < text.size() && text[i] != '\n')
            continue;
        std::string line = text.substr(start, i - start);
        start = i + 1;
        split(line, parts);
        if (parts.size() < 9 || parts[0].empty())
            continue;
        CacheEntry e;
        e.size = atoll(parts[1].c_str());
        e.mtime = atoll(parts[2].c_str());
        e.meta.kind = parts[3];
        e.meta.title = Utf8ToUnicode(parts[4].c_str());
        e.meta.authors = Utf8ToUnicode(parts[5].c_str());
        e.meta.series = Utf8ToUnicode(parts[6].c_str());
        e.meta.seriesNumber = atoi(parts[7].c_str());
        e.meta.cover = parts[8] == "1";
        e.meta.read = true;
        cache[parts[0]] = e;
    }
    CRLog::info("file manager: %d books in the cache of the titles", (int)cache.size());
}

/// The mark a run left that ended while it read a book: what was read ("meta" or "cover"), how
/// many runs in a row ended there, the book.
std::string markStage, markPath;
int markTimes = 0;

/// The book the program was reading when it ended (ReadingMark). Once may be a reader switched off:
/// the book is read again. The second time it is kept as read, without its cover, and without its
/// title when that was being read, until its file changes.
void takeReadingMark()
{
    FILE * f = fopen(PB_META_MARK_FILE, "rb");
    if (f == NULL)
        return;
    char block[4096];
    const size_t got = fread(block, 1, sizeof(block), f);
    fclose(f);
    const std::string text(block, got);
    char stage[16];
    int times = 0;
    const size_t eol = text.find('\n');
    if (eol == std::string::npos || sscanf(text.c_str(), "%15s %d", stage, &times) != 2) {
        unlink(PB_META_MARK_FILE);
        return;
    }
    const std::string path = text.substr(eol + 1);
    markStage = stage;
    markPath = path;
    markTimes = times;
    CRLog::error("file manager: the program ended while it read %s (%s), %d time(s)", path.c_str(), stage, times);
    struct stat st;
    if (times >= 2 && stat(path.c_str(), &st) == 0) {
        // the cover was being read: the title is good
        PbBookMeta known;
        if (markStage == "cover")
            pbBookMeta(path, st.st_size, st.st_mtime, known, true);
        CacheEntry & e = cache[path];
        if (e.size != (long long)st.st_size || e.mtime != (long long)st.st_mtime)
            e.meta = PbBookMeta();
        e.size = st.st_size;
        e.mtime = st.st_mtime;
        const size_t slash = path.rfind('/');
        if (e.meta.kind.empty())
            e.meta.kind = pbBookKindOfName(slash == std::string::npos ? path : path.substr(slash + 1));
        e.meta.cover = false;
        e.meta.read = true;
        cacheDirty = true;
        CRLog::error("file manager: it is not read again until its file changes");
        // kept before the mark goes: another book may end the program in this run
        pbBookMetaSave();
    }
    unlink(PB_META_MARK_FILE);
}

void loadCache()
{
    if (cacheLoaded)
        return;
    cacheLoaded = true;
    readCacheFile();
    takeReadingMark();
}

/// a text of a book with its spaces made single and its ends trimmed (the authors of FB2 are put
/// together with a space for a middle name that is not there)
lString32 clean(const lString32 & s)
{
    lString32 r;
    bool space = false;
    for (int i = 0; i < s.length(); i++) {
        const lChar32 c = s[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0xA0) {
            space = !r.empty();
            continue;
        }
        if (space)
            r << U' ';
        space = false;
        r << c;
    }
    return r;
}

/// the stream of the book in a ZIP archive (the first file of a kind the manager reads), and its kind
LVStreamRef bookInArchive(LVStreamRef stream, std::string & kind)
{
    LVContainerRef arc = LVOpenArchieve(stream);
    if (arc.isNull())
        return LVStreamRef();
    for (int i = 0; i < arc->GetObjectCount(); i++) {
        const LVContainerItemInfo * item = arc->GetObjectInfo(i);
        if (item == NULL || item->IsContainer())
            continue;
        const std::string name = UnicodeToUtf8(lString32(item->GetName())).c_str();
        const std::string k = pbBookKindOfName(name);
        if (k.empty() || k == "ZIP")
            continue;
        kind = k;
        if (k != "FB2" && k != "EPUB")
            return LVStreamRef();
        return arc->OpenStream(item->GetName(), LVOM_READ);
    }
    return LVStreamRef();
}

/// the description of an FB2 book: its head up to the end of the description, parsed alone
void readFb2(LVStreamRef stream, PbBookMeta & meta)
{
    stream->SetPos(0);
    std::string head;
    head.reserve(64 * 1024);
    char block[16384];
    size_t endAt = std::string::npos;
    while (head.size() < PB_META_FB2_HEAD) {
        lvsize_t got = 0;
        if (stream->Read(block, sizeof(block), &got) != LVERR_OK || got == 0)
            break;
        head.append(block, (size_t)got);
        endAt = head.find("</description>");
        if (endAt == std::string::npos)
            endAt = head.find(":description>");
        if (endAt != std::string::npos)
            break;
    }
    if (endAt == std::string::npos)
        return;
    endAt = head.find('>', endAt);
    if (endAt == std::string::npos)
        return;
    head.resize(endAt + 1);
    head += "</FictionBook>";
    LVStreamRef mem = LVCreateMemoryStream((void *)head.data(), (int)head.size(), true);
    ldomDocument * doc = LVParseXMLStream(mem);
    if (doc == NULL)
        return;
    meta.title = clean(extractDocTitle(doc));
    meta.authors = clean(extractDocAuthors(doc, lString32(", "), false));
    ldomNode * sequence = doc->createXPointer(U"/FictionBook/description/title-info/sequence").getNode();
    if (sequence != NULL) {
        meta.series = clean(sequence->getAttributeValue(U"name"));
        meta.seriesNumber = lString32(sequence->getAttributeValue(U"number")).atoi();
    }
    // the cover is named in the description; its picture is at the end of the file
    meta.cover = doc->createXPointer(U"/FictionBook/description/title-info/coverpage").getNode() != NULL;
    delete doc;
}

void readEpub(LVStreamRef stream, PbBookMeta & meta)
{
    stream->SetPos(0);
    LVContainerRef arc = LVOpenArchieve(stream);
    if (arc.isNull())
        return;
    lString32 opfPath = EpubGetRootFilePath(arc);
    if (opfPath.empty())
        return;
    LVStreamRef opf = arc->OpenStream(opfPath.c_str(), LVOM_READ);
    if (opf.isNull())
        return;
    ldomDocument * doc = LVParseXMLStream(opf);
    if (doc == NULL)
        return;
    meta.title = clean(doc->textFromXPath(cs32("package/metadata/title")));
    lString32 authors;
    for (int i = 1; i <= 16; i++) {
        ldomNode * item = doc->nodeFromXPath(lString32("package/metadata/creator[") << fmt::decimal(i) << "]");
        if (item == NULL)
            break;
        lString32 author = clean(item->getText());
        if (author.empty())
            continue;
        if (!authors.empty())
            authors << ", ";
        authors << author;
    }
    meta.authors = authors;
    for (int i = 1; i <= 64; i++) {
        ldomNode * item = doc->nodeFromXPath(lString32("package/metadata/meta[") << fmt::decimal(i) << "]");
        if (item == NULL)
            break;
        lString32 name = item->getAttributeValue(U"name");
        if (name == "calibre:series")
            meta.series = clean(item->getAttributeValue(U"content"));
        else if (name == "calibre:series_index")
            meta.seriesNumber = lString32(item->getAttributeValue(U"content")).atoi();
        else if (name == "cover")
            meta.cover = true;
    }
    delete doc;
    if (!meta.cover)
        meta.cover = !GetEpubCoverpage(arc).isNull();
}

/// the stream of the cover picture of a book
LVStreamRef coverStream(const std::string & path, const std::string & kind)
{
    LVStreamRef stream = LVOpenFileStream(path.c_str(), LVOM_READ);
    if (stream.isNull())
        return LVStreamRef();
    std::string inner = kind;
    if (endsWith(lower(path), ".zip") && !endsWith(lower(path), ".epub")) {
        stream = bookInArchive(stream, inner);
        if (stream.isNull())
            return LVStreamRef();
    }
    if (inner == "FB2")
        return GetFB2Coverpage(stream);
    if (inner == "EPUB") {
        LVContainerRef arc = LVOpenArchieve(stream);
        if (!arc.isNull())
            return GetEpubCoverpage(arc);
    }
    return LVStreamRef();
}

// A JPEG cover decoded by libjpeg at the smallest of the scales 1/1, 1/2, 1/4 and 1/8 that is not
// smaller than the picture: a cover of 1500 x 2400 for a picture of 100 x 150 was decoded whole by
// the engine, 20 to 45 ms on the PC of the bench, 30 to 50 times more on a reader.
struct ThumbJpegError {
    struct jpeg_error_mgr pub;
    jmp_buf jump;
};

void thumbJpegExit(j_common_ptr cinfo)
{
    longjmp(((ThumbJpegError *)cinfo->err)->jump, 1);
}

void thumbJpegQuiet(j_common_ptr cinfo)
{
    (void)cinfo;
}

LVColorDrawBuf * decodeJpeg(const unsigned char * data, size_t size, int width, int height)
{
    if (size < 4 || data[0] != 0xFF || data[1] != 0xD8)
        return NULL;
    struct jpeg_decompress_struct cinfo;
    ThumbJpegError jerr;
    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = thumbJpegExit;
    jerr.pub.output_message = thumbJpegQuiet;
    // released after a jump back from libjpeg: kept where the jump does not lose them
    LVColorDrawBuf * volatile out = NULL;
    unsigned char * volatile row = NULL;
    if (setjmp(jerr.jump)) {
        jpeg_destroy_decompress(&cinfo);
        delete out;
        free(row);
        return NULL;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, (unsigned char *)data, (unsigned long)size);
    jpeg_read_header(&cinfo, TRUE);
    cinfo.out_color_space = JCS_RGB;
    unsigned denom = 8;
    while (denom > 1 && ((int)(cinfo.image_width / denom) < width || (int)(cinfo.image_height / denom) < height))
        denom /= 2;
    cinfo.scale_num = 1;
    cinfo.scale_denom = denom;
    jpeg_start_decompress(&cinfo);
    out = new LVColorDrawBuf(cinfo.output_width, cinfo.output_height, 32);
    row = (unsigned char *)malloc((size_t)cinfo.output_width * 3);
    while (cinfo.output_scanline < cinfo.output_height) {
        JSAMPROW r = row;
        jpeg_read_scanlines(&cinfo, &r, 1);
        lUInt32 * dst = (lUInt32 *)out->GetScanLine(cinfo.output_scanline - 1);
        for (unsigned x = 0; x < cinfo.output_width; x++)
            dst[x] = ((lUInt32)row[x * 3] << 16) | ((lUInt32)row[x * 3 + 1] << 8) | row[x * 3 + 2];
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    free(row);
    return out;
}

std::string thumbFile(const std::string & path, long long size, long long mtime, int width, int height, bool gray)
{
    const lUInt32 hash = Utf8ToUnicode(path.c_str()).getHash();
    char name[160];
    snprintf(name, sizeof(name), PB_THUMB_DIR "/%08x-%llx-%llx-%dx%d%s.thumb", (unsigned)hash,
             (unsigned long long)size, (unsigned long long)mtime, width, height, gray ? "g" : "c");
    return name;
}

LVColorDrawBuf * readThumb(const std::string & file, int width, int height, bool gray)
{
    FILE * f = fopen(file.c_str(), "rb");
    if (f == NULL)
        return NULL;
    const int bytes = gray ? 1 : 3;
    std::vector<unsigned char> data((size_t)width * height * bytes);
    const bool ok = fread(&data[0], 1, data.size(), f) == data.size();
    fclose(f);
    if (!ok)
        return NULL;
    LVColorDrawBuf * buf = new LVColorDrawBuf(width, height, 32);
    const unsigned char * p = &data[0];
    for (int y = 0; y < height; y++) {
        lUInt32 * row = (lUInt32 *)buf->GetScanLine(y);
        for (int x = 0; x < width; x++, p += bytes)
            row[x] = gray ? ((lUInt32)p[0] << 16) | ((lUInt32)p[0] << 8) | p[0]
                          : ((lUInt32)p[0] << 16) | ((lUInt32)p[1] << 8) | p[2];
    }
    return buf;
}

void writeThumb(const std::string & file, LVColorDrawBuf * buf, bool gray)
{
    mkdir(STATEPATH, 0777);
    mkdir(STATEPATH "/cr3", 0777);
    mkdir(PB_THUMB_DIR, 0777);
    const int width = buf->GetWidth(), height = buf->GetHeight();
    std::vector<unsigned char> data;
    data.reserve((size_t)width * height * (gray ? 1 : 3));
    for (int y = 0; y < height; y++) {
        const lUInt32 * row = (const lUInt32 *)buf->GetScanLine(y);
        for (int x = 0; x < width; x++) {
            const lUInt32 c = row[x];
            const unsigned char r = (unsigned char)(c >> 16), g = (unsigned char)(c >> 8), b = (unsigned char)c;
            if (gray) {
                data.push_back((unsigned char)((r * 30 + g * 59 + b * 11) / 100));
            } else {
                data.push_back(r);
                data.push_back(g);
                data.push_back(b);
            }
        }
    }
    const std::string temp = file + ".new";
    FILE * f = fopen(temp.c_str(), "wb");
    if (f == NULL)
        return;
    const bool ok = fwrite(&data[0], 1, data.size(), f) == data.size();
    if (fclose(f) != 0 || !ok || rename(temp.c_str(), file.c_str()) != 0)
        unlink(temp.c_str());
}

} // namespace

std::string pbBookKindOfName(const std::string & name)
{
    static const char * const kinds[] = {
        "fb2", "fb3", "epub", "mobi", "prc", "azw", "azw3", "pdb", "doc", "docx", "odt", "rtf", "txt", "tcr",
        "pml", "html", "htm", "xhtml", "shtml", "mht", "chm",
#ifdef CR3_PAGEDOC
        "pdf", "djvu", "djv",
#endif
        NULL
    };
    std::string n = lower(name);
    if (endsWith(n, ".zip")) {
        const std::string inner = pbBookKindOfName(n.substr(0, n.size() - 4));
        return inner.empty() ? std::string("ZIP") : inner;
    }
    const size_t dot = n.rfind('.');
    if (dot == std::string::npos || dot == 0)
        return std::string();
    const std::string ext = n.substr(dot + 1);
    for (int i = 0; kinds[i] != NULL; i++)
        if (ext == kinds[i]) {
            std::string kind = ext;
            for (size_t k = 0; k < kind.size(); k++)
                if (kind[k] >= 'a' && kind[k] <= 'z')
                    kind[k] = (char)(kind[k] - 'a' + 'A');
            if (kind == "DJV")
                kind = "DJVU";
            if (kind == "HTM" || kind == "XHTML" || kind == "SHTML")
                kind = "HTML";
            return kind;
        }
    return std::string();
}

// The book being read is named in a file until it is read. A book that ends the program (a damaged
// one) is found there at the next start (takeReadingMark): the file manager, opened where it was
// left, would end the program at every start.
class ReadingMark
{
public:
    ReadingMark(const char * stage, const std::string & path)
    {
        FILE * f = fopen(PB_META_MARK_FILE, "wb");
        if (f != NULL) {
            fprintf(f, "%s %d\n%s", stage, markPath == path && markStage == stage ? markTimes + 1 : 1, path.c_str());
            fclose(f);
        }
    }
    ~ReadingMark() { unlink(PB_META_MARK_FILE); }
};

bool pbBookMeta(const std::string & path, long long size, long long mtime, PbBookMeta & meta, bool fromFile)
{
    loadCache();
    std::map<std::string, CacheEntry>::iterator it = cache.find(path);
    if (it != cache.end() && it->second.size == size && it->second.mtime == mtime) {
        meta = it->second.meta;
        return true;
    }
    meta = PbBookMeta();
    const size_t slash = path.rfind('/');
    meta.kind = pbBookKindOfName(slash == std::string::npos ? path : path.substr(slash + 1));
    if (!fromFile)
        return false;
    if (size <= PB_META_MAX_FILE && (meta.kind == "FB2" || meta.kind == "EPUB" || meta.kind == "ZIP")) {
        ReadingMark mark("meta", path);
        LVStreamRef stream = LVOpenFileStream(path.c_str(), LVOM_READ);
        if (!stream.isNull()) {
            std::string kind = meta.kind;
            if (endsWith(lower(path), ".zip")) {
                stream = bookInArchive(stream, kind);
                meta.kind = kind;
            }
            if (!stream.isNull()) {
                if (kind == "FB2")
                    readFb2(stream, meta);
                else if (kind == "EPUB")
                    readEpub(stream, meta);
            }
        }
    }
    meta.read = true;
    CacheEntry e;
    e.size = size;
    e.mtime = mtime;
    e.meta = meta;
    cache[path] = e;
    cacheDirty = true;
    return true;
}

LVColorDrawBuf * pbBookThumb(const std::string & path, long long size, long long mtime, int width, int height,
                             bool gray)
{
    if (width < 8 || height < 8)
        return NULL;
    PbBookMeta meta;
    pbBookMeta(path, size, mtime, meta, true);
    if (!meta.cover)
        return NULL;
    const std::string file = thumbFile(path, size, mtime, width, height, gray);
    LVColorDrawBuf * buf = readThumb(file, width, height, gray);
    if (buf != NULL)
        return buf;
    ReadingMark mark("cover", path);
    LVStreamRef stream = coverStream(path, meta.kind);
    LVImageSourceRef img;
    if (!stream.isNull()) {
        // the picture in memory: a JPEG is decoded at a scale near the size of the picture,
        // any other one (PNG, GIF) by the engine
        std::vector<unsigned char> data((size_t)stream->GetSize());
        lvsize_t got = 0;
        stream->SetPos(0);
        if (!data.empty() && stream->Read(&data[0], data.size(), &got) == LVERR_OK && got == data.size()) {
            LVColorDrawBuf * small = decodeJpeg(&data[0], data.size(), width, height);
            if (small != NULL)
                img = LVCreateDrawBufImageSource(small, true);
            else
                img = LVCreateStreamImageSource(LVCreateMemoryStream(&data[0], (int)data.size(), true));
        }
    }
    if (img.isNull() || img->GetWidth() <= 0 || img->GetHeight() <= 0) {
        // the description names a cover the book does not have: not looked for again
        loadCache();
        std::map<std::string, CacheEntry>::iterator it = cache.find(path);
        if (it != cache.end()) {
            it->second.meta.cover = false;
            cacheDirty = true;
        }
        return NULL;
    }
    // the cover in the middle of the picture, with its proportions; white around it
    int w = width, h = img->GetHeight() * width / img->GetWidth();
    if (h > height) {
        h = height;
        w = img->GetWidth() * height / img->GetHeight();
    }
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    buf = new LVColorDrawBuf(width, height, 32);
    buf->FillRect(0, 0, width, height, 0xFFFFFF);
    buf->Draw(img, (width - w) / 2, (height - h) / 2, w, h, false);
    writeThumb(file, buf, gray);
    return buf;
}

void pbBookMetaForget(const std::vector<PbBookFile> & files)
{
    if (files.empty())
        return;
    loadCache();
    // the pictures of the cover, of every size: their names begin with the hash, the size and the time
    std::set<std::string> prefixes;
    for (size_t i = 0; i < files.size(); i++) {
        if (cache.erase(files[i].path) > 0)
            cacheDirty = true;
        char prefix[96];
        snprintf(prefix, sizeof(prefix), "%08x-%llx-%llx-", (unsigned)Utf8ToUnicode(files[i].path.c_str()).getHash(),
                 (unsigned long long)files[i].size, (unsigned long long)files[i].mtime);
        prefixes.insert(prefix);
    }
    DIR * dir = opendir(PB_THUMB_DIR);
    if (dir == NULL)
        return;
    std::vector<std::string> pictures;
    struct dirent * de;
    while ((de = readdir(dir)) != NULL) {
        // up to the third dash
        const char * end = de->d_name;
        for (int dashes = 0; *end != 0 && dashes < 3; end++)
            if (*end == '-')
                dashes++;
        if (prefixes.count(std::string(de->d_name, end - de->d_name)) != 0)
            pictures.push_back(std::string(PB_THUMB_DIR "/") + de->d_name);
    }
    closedir(dir);
    for (size_t i = 0; i < pictures.size(); i++)
        unlink(pictures[i].c_str());
}

void pbBookMetaSave()
{
    if (!cacheDirty)
        return;
    mkdir(STATEPATH, 0777);
    mkdir(STATEPATH "/cr3", 0777);
    const std::string temp = std::string(PB_META_CACHE_FILE) + ".new";
    FILE * f = fopen(temp.c_str(), "wb");
    if (f == NULL) {
        CRLog::error("file manager: cannot write %s", temp.c_str());
        return;
    }
    bool ok = true;
    for (std::map<std::string, CacheEntry>::const_iterator it = cache.begin(); it != cache.end(); ++it) {
        const PbBookMeta & m = it->second.meta;
        ok = fprintf(f, "%s\t%lld\t%lld\t%s\t%s\t%s\t%s\t%d\t%d\n", it->first.c_str(), it->second.size,
                     it->second.mtime, m.kind.c_str(), field(m.title).c_str(), field(m.authors).c_str(),
                     field(m.series).c_str(), m.seriesNumber, m.cover ? 1 : 0) > 0 && ok;
    }
    if (!pbCommitFile(f, ok, temp, PB_META_CACHE_FILE, false)) {
        CRLog::error("file manager: the cache of the titles is not written");
        return;
    }
    cacheDirty = false;
    CRLog::info("file manager: the cache of the titles is written, %d books", (int)cache.size());
}
