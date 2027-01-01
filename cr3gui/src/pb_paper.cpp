/*
 * The background of the pages of a book. See pb_paper.h.
 */
#include "pb_paper.h"

#include <cri18n.h>
#include <lvimg.h>
#include <lvimagesource.h>
#include <lvimagedecodercallback.h>
#include <dirent.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <unistd.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <algorithm>

#include "cr3pocketbook.h"
#include "inkview.h"
#include "mainwnd.h"
#include "pb_busy.h"
#include "pb_fileutil.h"
#include "pb_uitext.h"

extern V3DocViewWin * main_win;

#define PB_PAPER_FOLDER USERDATA "/share/cr3/textures"
// The working copies and the sketches of the pictures of the reader, by a number made of the name, the size and the time.
#define PB_PAPER_WORK STATEPATH "/cr3/textures"
// Any picture may be chosen: a large one is read once, line by line, and made as small as the screen needs (the owner). What is
// left is what would take minutes, or what the libraries keep whole in the memory however it is read.
static const double PB_PAPER_PIXELS_MAX = 120e6;
static const double PB_PAPER_PIXELS_WHOLE = 12e6;
// from so many pixels or bytes on a picture gets a working copy; a smaller one is read from its own file every time
static const int PB_PAPER_PIXELS_SMALL = 3000000;
static const int PB_PAPER_BYTES_SMALL = 1024 * 1024;
// a sketch of the list: wide enough for a row of the largest screen
static const int PB_PAPER_SKETCH_W = 360, PB_PAPER_SKETCH_H = 120;
// (the least ground of the night: what is left of the light of the page, in parts of 255)
static const float PB_PAPER_NIGHT = 0.5f;
// at full strength: the ground of a light paper and the spread of its pattern, of 255
static const float PB_PAPER_GROUND = 165.0f, PB_PAPER_PATTERN = 38.0f;

namespace {

struct Known {
    const char * file;
    const char * label;
};

// The pictures of the package, those that disturb the reading least first. (The names are written out in calls of _(): the
// list of the strings to translate is made from them.)
const Known * knownPapers(int & count)
{
    static Known list[16];
    const Known now[] = {
        { "cr_crumpled.jpg", _("Crumpled paper") },
        { "cr_wrinkled.jpg", _("Paper with small wrinkles") },
        { "cr_fibres.jpg", _("Paper with fibres") },
        { "tx_paper.jpg", _("White paper") },
        { "tx_old_paper.jpg", _("Old paper") },
        { "tx_old_book.jpg", _("Old book") },
        { "bg_paper1.jpg", _("Yellow paper") },
        { "bg_paper2.jpg", _("Paper with a dark edge") },
        { "tx_fabric.jpg", _("Cloth") },
        { "tx_sand.jpg", _("Sand") },
        { "tx_gray_sand.jpg", _("Gray sand") },
        { "tx_green_wall.jpg", _("Green wall") },
        { "tx_wood.jpg", _("Wood") },
        { "tx_fabric_indigo_fibre.jpg", _("Blue fibre") },
        { "tx_stones.jpg", _("Stone") },
        { "cr_test.jpg", _("Test: the letter Q") },
    };
    count = (int)(sizeof(now) / sizeof(now[0]));
    for (int i = 0; i < count; i++)
        list[i] = now[i];
    return list;
}

bool isPicture(const char * name)
{
    const char * dot = strrchr(name, '.');
    return name[0] != '.' && dot != NULL
           && (strcasecmp(dot, ".jpg") == 0 || strcasecmp(dot, ".jpeg") == 0 || strcasecmp(dot, ".png") == 0
               || strcasecmp(dot, ".gif") == 0);
}

bool lessNoCase(const std::string & a, const std::string & b)
{
    return strcasecmp(a.c_str(), b.c_str()) < 0;
}

inline int lum(int r, int g, int b)
{
    return (r * 77 + g * 150 + b * 29 + 128) >> 8;
}

// a part of 255 of a part of 255
inline int part(int a, int b)
{
    const int v = a * b + 128;
    return (v + (v >> 8)) >> 8;
}

inline int level(float v)
{
    return v < 0 ? 0 : v > 255 ? 255 : (int)(v + 0.5f);
}

double nowMs()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

enum Fault { FINE, LARGE, DAMAGED };

// A picture read, no larger than asked for. fullWidth: the width it has in its file, which tells a tile.
struct Picture {
    int w, h, comps, fullWidth;
    std::vector<unsigned char> px;
    Picture() : w(0), h(0), comps(1), fullWidth(0) { }
};

// What is kept in the memory whole whatever is done: a JPEG sent in several passes, a PNG of the same kind, a GIF.
bool readWhole(const std::string & path)
{
    unsigned char head[32];
    bool whole = true;
    FILE * f = fopen(path.c_str(), "rb");
    if (f == NULL)
        return true;
    const size_t got = fread(head, 1, sizeof(head), f);
    if (got == sizeof(head) && head[0] == 0x89 && head[1] == 'P') {
        whole = head[28] != 0;
    } else if (got > 4 && head[0] == 0xFF && head[1] == 0xD8) {
        // from one part of the file to the next, to the one that tells how the picture is coded
        long at = 2;
        unsigned char part[4];
        while (fseek(f, at, SEEK_SET) == 0 && fread(part, 1, 4, f) == 4 && part[0] == 0xFF) {
            const int kind = part[1];
            if (kind == 0xFF) {
                at++;
                continue;
            }
            if (kind >= 0xC0 && kind <= 0xCF && kind != 0xC4 && kind != 0xC8 && kind != 0xCC) {
                whole = kind != 0xC0 && kind != 0xC1;
                break;
            }
            if (kind == 0xDA)
                break;
            at += 2 + (part[2] << 8) + part[3];
        }
    }
    fclose(f);
    return whole;
}

// Takes the lines of a picture as they are read and keeps their means: nothing of the size of the picture is in the memory.
// The middle of the picture is taken, as much as can be seen on the screen upright and turned.
class Reducer : public LVImageDecoderCallback
{
public:
    // shorter and longer: the sides of the screen
    Reducer(int iw, int ih, int shorter, int longer, int comps, Picture & out) : _out(out), _ih(ih), _row(-1), _rows(0)
    {
        const double k = std::max(1.0, std::min((double)std::min(iw, ih) / shorter, (double)std::max(iw, ih) / longer));
        _out.comps = comps;
        _out.fullWidth = iw;
        _out.w = std::min(longer, std::max(1, (int)(iw / k)));
        _out.h = std::min(longer, std::max(1, (int)(ih / k)));
        _k = k;
        _x0 = std::max(0, (int)((iw - _out.w * k) / 2));
        _y0 = std::max(0, (int)((ih - _out.h * k) / 2));
        _out.px.assign((size_t)_out.w * _out.h * comps, 255);
        _sum.assign((size_t)_out.w * comps, 0);
        _count.assign(_out.w, 0);
        // the place of every column of the picture
        _at.assign(iw, -1);
        for (int x = _x0; x < iw; x++) {
            const int to = (int)((x - _x0) / k);
            if (to < _out.w)
                _at[x] = to;
        }
    }
    virtual void OnStartDecode(LVImageSource *) { }
    virtual bool OnLineDecoded(LVImageSource *, int y, lUInt32 * data)
    {
        if ((y & 63) == 0)
            pbBusyStep();
        const int to = y < _y0 ? -1 : (int)((y - _y0) / _k);
        if (to != _row) {
            put();
            _row = to;
        }
        if (to < 0 || to >= _out.h)
            return true;
        for (size_t x = _x0; x < _at.size(); x++) {
            const int i = _at[x];
            if (i < 0)
                break;
            const lUInt32 px = data[x];
            const int clear = px >> 24;     // 0: nothing is seen through
            int c[3] = { (int)(px >> 16) & 0xFF, (int)(px >> 8) & 0xFF, (int)px & 0xFF };
            if (clear != 0)
                for (int k = 0; k < 3; k++)
                    c[k] = part(c[k], 255 - clear) + clear;
            if (_out.comps == 3) {
                _sum[i * 3] += c[0];
                _sum[i * 3 + 1] += c[1];
                _sum[i * 3 + 2] += c[2];
            } else {
                _sum[i] += lum(c[0], c[1], c[2]);
            }
            _count[i]++;
        }
        _rows++;
        return true;
    }
    virtual void OnEndDecode(LVImageSource *, bool) { put(); }
    /// whether the picture was read to its end, or nearly (a file cut off is shown as far as it goes)
    bool read() const { return _rows > 0; }

private:
    void put()
    {
        if (_row >= 0 && _row < _out.h && _count[0] > 0)
            for (int i = 0; i < _out.w; i++)
                for (int k = 0; k < _out.comps; k++)
                    _out.px[((size_t)_row * _out.w + i) * _out.comps + k] =
                        (unsigned char)((_sum[i * _out.comps + k] + _count[i] / 2) / std::max(1u, _count[i]));
        std::fill(_sum.begin(), _sum.end(), 0u);
        std::fill(_count.begin(), _count.end(), 0u);
    }

    Picture & _out;
    int _ih, _x0, _y0, _row, _rows;
    double _k;
    std::vector<unsigned> _sum, _count;
    std::vector<int> _at;
};

std::string sourcePath(const std::string & file)
{
    return std::string(PB_PAPER_FOLDER "/") + file;
}

// The name of a copy of this file: another file under the same name has another one. Empty: there is no such file.
std::string workPath(const std::string & file, const char * kind, int comps)
{
    struct stat st;
    if (stat(sourcePath(file).c_str(), &st) != 0)
        return std::string();
    lUInt32 hash = 2166136261u;
    for (size_t i = 0; i < file.size(); i++)
        hash = (hash ^ (unsigned char)file[i]) * 16777619u;
    char name[96];
    snprintf(name, sizeof(name), "/%08x-%llx-%llx.%s%d", hash, (unsigned long long)st.st_size, (unsigned long long)st.st_mtime, kind, comps);
    return std::string(PB_PAPER_WORK) + name;
}

bool loadCopy(const std::string & path, Picture & out)
{
    FILE * f = path.empty() ? NULL : fopen(path.c_str(), "rb");
    if (f == NULL)
        return false;
    int w = 0, h = 0, comps = 0, full = 0;
    bool fine = fscanf(f, "paper1 %d %d %d %d", &w, &h, &comps, &full) == 4 && fgetc(f) == '\n' && w > 0 && h > 0 && w <= 4096 && h <= 4096
                && (comps == 1 || comps == 3);
    if (fine) {
        out.w = w;
        out.h = h;
        out.comps = comps;
        out.fullWidth = full;
        out.px.resize((size_t)w * h * comps);
        fine = fread(&out.px[0], 1, out.px.size(), f) == out.px.size();
    }
    fclose(f);
    return fine;
}

// (no room on the storage: the picture is read from its own file the next time)
void saveCopy(const std::string & path, const Picture & picture)
{
    if (path.empty())
        return;
    mkdir(STATEPATH, 0777);
    mkdir(STATEPATH "/cr3", 0777);
    mkdir(PB_PAPER_WORK, 0777);
    const std::string temp = path + ".tmp";
    FILE * f = fopen(temp.c_str(), "wb");
    if (f == NULL)
        return;
    const bool written = fprintf(f, "paper1 %d %d %d %d\n", picture.w, picture.h, picture.comps, picture.fullWidth) > 0
                         && fwrite(&picture.px[0], 1, picture.px.size(), f) == picture.px.size();
    pbCommitFile(f, written, temp, path, false);
}

// The picture of a file, as large as a screen with these sides needs it: from its working copy, or read and, when it is a large
// one, kept as such a copy. why: what is told of a file that is refused.
Fault readPicture(const std::string & file, int shorter, int longer, int comps, Picture & out)
{
    const std::string path = sourcePath(file), copy = workPath(file, "work", comps);
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || st.st_size < 1)
        return DAMAGED;
    if (loadCopy(copy, out))
        return FINE;
    // (from the disk as it is read, not copied into the memory first)
    LVImageSourceRef img = LVCreateStreamImageSource(LVOpenFileStream(path.c_str(), LVOM_READ));
    if (img.isNull() || img->GetWidth() < 1 || img->GetHeight() < 1)
        return DAMAGED;
    const int iw = img->GetWidth(), ih = img->GetHeight();
    const double pixels = (double)iw * ih;
    if (pixels > PB_PAPER_PIXELS_MAX || (pixels > PB_PAPER_PIXELS_WHOLE && readWhole(path))) {
        CRLog::warn("page background: %s is too large, %d x %d", file.c_str(), iw, ih);
        return LARGE;
    }
    const bool large = pixels > PB_PAPER_PIXELS_SMALL || st.st_size > PB_PAPER_BYTES_SMALL;
    const double t0 = nowMs();
    Reducer reducer(iw, ih, shorter, longer, comps, out);
    const bool whole = img->Decode(&reducer);
    if (!reducer.read())
        return DAMAGED;
    CRLog::info("perf: page background %s read, %d x %d to %d x %d, in %.1f ms", file.c_str(), iw, ih, out.w, out.h, nowMs() - t0);
    // (one that broke off is shown as far as it goes, and read again the next time)
    if (large && whole)
        saveCopy(copy, out);
    return FINE;
}

} // namespace

// Where the pixels of a line of the result come from: two places of the line of the picture and the share of the second of them,
// in parts of 256, when it is as large or larger; from..to of the places when it is made smaller. around: a tile goes on at its
// edges.
struct Along {
    std::vector<int> a, b, share;
};

static bool alongOf(int count, int length, double start, double step, bool around, Along & out)
{
    const bool smaller = step > 1.5;
    out.a.resize(count);
    out.b.resize(count);
    out.share.assign(count, 0);
    for (int i = 0; i < count; i++) {
        const double at = start + i * step;
        if (smaller) {
            out.a[i] = std::min(length - 1, std::max(0, (int)at));
            out.b[i] = std::min(length, std::max(out.a[i] + 1, (int)(at + step)));
            continue;
        }
        const double middle = at + step / 2 - 0.5;
        const int first = (int)floor(middle);
        out.share[i] = (int)((middle - first) * 256);
        out.a[i] = around ? (first + length) % length : std::max(0, std::min(length - 1, first));
        out.b[i] = around ? (first + 1 + length) % length : std::max(0, std::min(length - 1, first + 1));
    }
    return smaller;
}

// The picture for an area: tiles, each twice as large as in the file (twice), or the picture over the whole area, its edges cut.
static void layPicture(const Picture & p, int width, int height, bool tile, bool twice, Picture & out)
{
    out.comps = p.comps;
    out.fullWidth = p.fullWidth;
    double step, x0 = 0, y0 = 0;
    if (tile) {
        step = twice ? 0.5 : 1;
        out.w = twice ? p.w * 2 : p.w;
        out.h = twice ? p.h * 2 : p.h;
    } else {
        step = std::min((double)p.w / width, (double)p.h / height);
        out.w = width;
        out.h = height;
        x0 = (p.w - width * step) / 2;
        y0 = (p.h - height * step) / 2;
    }
    // (one step for both sides: a figure of the picture keeps its shape)
    Along across, down;
    alongOf(out.w, p.w, x0, step, tile, across);
    const bool smaller = alongOf(out.h, p.h, y0, step, tile, down);
    const int comps = p.comps;
    out.px.resize((size_t)out.w * out.h * comps);
    for (int y = 0; y < out.h; y++) {
        unsigned char * to = &out.px[(size_t)y * out.w * comps];
        if (smaller) {
            for (int x = 0; x < out.w; x++)
                for (int k = 0; k < comps; k++) {
                    unsigned sum = 0, n = 0;
                    for (int j = down.a[y]; j < down.b[y]; j++)
                        for (int i = across.a[x]; i < across.b[x]; i++, n++)
                            sum += p.px[((size_t)j * p.w + i) * comps + k];
                    *to++ = (unsigned char)((sum + n / 2) / n);
                }
            continue;
        }
        const unsigned char * upper = &p.px[(size_t)down.a[y] * p.w * comps], * lower = &p.px[(size_t)down.b[y] * p.w * comps];
        const int v = down.share[y];
        for (int x = 0; x < out.w; x++) {
            const int a = across.a[x] * comps, b = across.b[x] * comps, h = across.share[x];
            for (int k = 0; k < comps; k++)
                *to++ = (unsigned char)(((upper[a + k] * (256 - h) + upper[b + k] * h) * (256 - v)
                                         + (lower[a + k] * (256 - h) + lower[b + k] * h) * v + 32768) >> 16);
        }
    }
}

bool PbPaperSheet::make(const std::string & file, int width, int height, int dpi, int strength, bool night, int comps)
{
    clear();
    if (file.empty() || file.find('/') != std::string::npos || width < 1 || height < 1)
        return false;
    Picture read, laid;
    if (readPicture(file, std::min(width, height), std::max(width, height), comps == 3 ? 3 : 1, read) != FINE)
        return false;
    // (a fine pattern is twice as large on a dense screen)
    _tile = read.fullWidth < std::min(width, height) / 2;
    layPicture(read, width, height, _tile, dpi > 200, laid);
    _w = laid.w;
    _h = laid.h;
    _comps = laid.comps;
    _px.swap(laid.px);
    return tone(strength, night);
}

// The sketch of a picture: the one that is kept, or made anew, when there is none or it cannot be read (and given back even when
// there is no room to keep it).
static bool sketchOf(const std::string & file, int shorter, int longer, int comps, Picture & sketch)
{
    const std::string path = workPath(file, "sketch", comps);
    if (loadCopy(path, sketch))
        return true;
    Picture read;
    if (readPicture(file, shorter, longer, comps, read) != FINE)
        return false;
    // tiles as they are in the file, so that more of the pattern is in the sketch
    const bool tile = read.fullWidth < shorter / 2;
    layPicture(read, PB_PAPER_SKETCH_W, PB_PAPER_SKETCH_H, tile, false, sketch);
    if (tile) {
        const Picture tiles = sketch;
        sketch.w = PB_PAPER_SKETCH_W;
        sketch.h = PB_PAPER_SKETCH_H;
        sketch.px.resize((size_t)sketch.w * sketch.h * sketch.comps);
        for (int y = 0; y < sketch.h; y++)
            for (int x = 0; x < sketch.w; x++)
                memcpy(&sketch.px[((size_t)y * sketch.w + x) * sketch.comps],
                       &tiles.px[((size_t)(y % tiles.h) * tiles.w + x % tiles.w) * tiles.comps], sketch.comps);
    }
    saveCopy(path, sketch);
    return true;
}

bool PbPaperSheet::makeSketch(const std::string & file, int width, int height, int shorter, int longer, bool night, int comps)
{
    clear();
    Picture sketch, laid;
    if (!sketchOf(file, shorter, longer, comps == 3 ? 3 : 1, sketch))
        return false;
    layPicture(sketch, width, height, false, false, laid);
    _tile = false;
    _w = laid.w;
    _h = laid.h;
    _comps = laid.comps;
    _px.swap(laid.px);
    return tone(PB_PAPER_STRENGTH_MAX, night);
}

// From the colours of the picture to what white becomes: by the strength, by day or at night.
//
// The scale is not a share of the picture as it is in its file. The textures are made for screens that shine: their paper is
// nearly white and its pattern a few values of 255, which is one level of the sixteen of an e-ink screen, or none (the owner at
// strength 10: "as if it were 1"). At full strength every picture has a ground no lighter than PB_PAPER_GROUND and a pattern
// no weaker than PB_PAPER_PATTERN about it; the numbers below go evenly down to white.
bool PbPaperSheet::tone(int strength, bool night)
{
    _night = night;
    const float share = (strength < 0 ? 0 : strength > PB_PAPER_STRENGTH_MAX ? PB_PAPER_STRENGTH_MAX : strength) / (float)PB_PAPER_STRENGTH_MAX;
    const size_t count = (size_t)_w * _h;
    double sum = 0, squares = 0;
    for (size_t i = 0; i < count; i++) {
        const unsigned char * p = &_px[i * _comps];
        const int l = _comps == 3 ? lum(p[0], p[1], p[2]) : p[0];
        sum += l;
        squares += l * l;
    }
    // the light of the picture in its file and how far its pattern goes from it
    const float mean = (float)(sum / count), spread = std::max(0.5f, (float)sqrt(std::max(0.0, squares / count - (sum / count) * (sum / count))));
    // what they become (a plain picture is not blown up to the noise of its file)
    const float light = 255 - (255 - std::min(mean, PB_PAPER_GROUND)) * share;
    const float gain = std::min(std::max(spread, PB_PAPER_PATTERN) / spread, 8.0f) * share;
    // the ground at night; that of a dark picture is no lighter than white text can stand on
    const float ground = std::min((255 - light) * PB_PAPER_NIGHT + 8 * share, 56.0f);
    // every light of the picture has one answer
    float answer[256];
    for (int v = 0; v < 256; v++) {
        const float deep = (v - mean) * gain;
        answer[v] = night ? std::max(0.0f, std::min(255.0f, ground + deep * 0.5f)) : std::max(0.0f, std::min(255.0f, light + deep));
    }
    for (size_t i = 0; i < count; i++) {
        unsigned char * p = &_px[i * _comps];
        if (_comps == 1) {
            p[0] = (unsigned char)level(night ? 255 - answer[p[0]] : answer[p[0]]);
            continue;
        }
        // in the tint of the picture, as much of it as of its pattern
        const int l = lum(p[0], p[1], p[2]);
        for (int k = 0; k < 3; k++) {
            const float tint = l < 1 ? 1.0f : 1.0f + ((float)p[k] / l - 1.0f) * share, c = answer[l] * tint;
            p[k] = (unsigned char)level(night ? 255 - c : c);
        }
    }
    return true;
}

// the order the values between two of the sixteen levels are spread in (a canvas of 4 bits: a byte a pixel, the level in its
// high bits)
static const unsigned char spread16[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

static inline lUInt8 of16(int value, int x, int y)
{
    const int l = (value + spread16[y & 3][x & 3]) / 17;
    return (lUInt8)((l > 15 ? 15 : l) << 4);
}

// What an empty place of the page becomes, for the whole area, in the bytes of the canvas: most of a page is empty, and there the
// paper is copied. (Pixel by pixel a page took 160 ms on a PB743G, three times the page turn itself.)
void PbPaperSheet::spreadOut(int width, int height, int bpp)
{
    _flatW = width;
    _flatBpp = bpp;
    _flat.clear();
    if (empty() || _comps != 1 || (bpp != 4 && bpp != 8))
        return;
    _flat.resize((size_t)width * height);
    for (int y = 0; y < height; y++) {
        const unsigned char * row = &_px[(size_t)(_tile ? y % _h : std::min(y, _h - 1)) * _w];
        unsigned char * to = &_flat[(size_t)y * width];
        for (int x = 0, sx = 0; x < width; x++) {
            const int t = _night ? 255 - row[sx] : row[sx];
            to[x] = bpp == 4 ? of16(t, x, y) : (unsigned char)t;
            if (++sx == _w)
                sx = _tile ? 0 : _w - 1;
        }
    }
}

// The pixels from..to of a line of the canvas; x0 and y: where the area begins, and the line in it.
void PbPaperSheet::line(lUInt8 * canvas, int from, int to, int x0, int y, int bpp, bool inverted) const
{
    const unsigned char * row = &_px[(size_t)(_tile ? y % _h : std::min(y, _h - 1)) * _w * _comps];
    const int ground = inverted ? 0 : bpp == 4 ? 0xF0 : 0xFF;
    const bool flat = !_flat.empty() && _flatBpp == bpp && x0 == 0 && to <= _flatW && (size_t)(y + 1) * _flatW <= _flat.size()
                      && inverted == _night;
    const unsigned char * ready = flat ? &_flat[(size_t)y * _flatW] : NULL;
    int x = from;
    while (x < to) {
        if (flat) {
            // four pixels at a time where nothing is drawn
            const lUInt32 four = ground * 0x01010101u;
            lUInt32 now;
            while (x + 4 <= to && (memcpy(&now, canvas + x, 4), now == four)) {
                memcpy(canvas + x, ready + x, 4);
                x += 4;
            }
            if (x >= to)
                break;
        }
        const int end = flat ? std::min(to, x + 4) : to;
        int sx = x - x0;
        sx = _tile ? sx % _w : std::min(sx, _w - 1);
        for (; x < end; x++) {
            const unsigned char * t = row + sx * _comps;
            if (bpp == 8) {
                const int v = canvas[x];
                canvas[x] = (lUInt8)(inverted ? 255 - part(255 - v, t[0]) : part(v, t[0]));
            } else if (bpp == 4) {
                const int v = (canvas[x] >> 4) * 17;
                // (black stays black, at night white stays white: nothing to count)
                if (v != (inverted ? 255 : 0))
                    canvas[x] = of16(inverted ? 255 - part(255 - v, t[0]) : part(v, t[0]), x, y);
            } else if (bpp == 32) {
                lUInt32 & px = ((lUInt32 *)canvas)[x];
                const lUInt32 colour = px & 0xFFFFFF, r = t[0], g = _comps == 3 ? t[1] : r, b = _comps == 3 ? t[2] : r;
                if (colour == (inverted ? 0xFFFFFFu : 0u)) {
                    // black text, or white at night
                } else if (colour == (inverted ? 0u : 0xFFFFFFu)) {
                    const lUInt32 paper = (r << 16) | (g << 8) | b;
                    px = (px & 0xFF000000) | (inverted ? 0xFFFFFF - paper : paper);
                } else {
                    const int c[3] = { (int)(px >> 16) & 0xFF, (int)(px >> 8) & 0xFF, (int)px & 0xFF }, s[3] = { (int)r, (int)g, (int)b };
                    lUInt32 mixed = 0;
                    for (int k = 0; k < 3; k++)
                        mixed = (mixed << 8) | (lUInt32)(inverted ? 255 - part(255 - c[k], s[k]) : part(c[k], s[k]));
                    px = (px & 0xFF000000) | mixed;
                }
            }
            if (++sx == _w)
                sx = _tile ? 0 : _w - 1;
        }
    }
}

void PbPaperSheet::apply(LVDrawBuf & canvas, const lvRect & area, bool inverted, const std::vector<lvRect> * but) const
{
    if (empty())
        return;
    lvRect rc = area, clip;
    canvas.GetClipRect(&clip);
    if (!rc.intersect(clip) || !rc.intersect(lvRect(0, 0, canvas.GetWidth(), canvas.GetHeight())))
        return;
    const int bpp = canvas.GetBitsPerPixel();
    for (int y = rc.top; y < rc.bottom; y++) {
        lUInt8 * bytes = canvas.GetScanLine(y);
        int x = rc.left;
        while (x < rc.right) {
            // up to the nearest piece that is left as it is, then from its end on
            int from = rc.right, to = rc.right;
            for (size_t i = 0; but != NULL && i < but->size(); i++) {
                const lvRect & piece = (*but)[i];
                if (y >= piece.top && y < piece.bottom && piece.right > x && piece.left < from) {
                    from = piece.left;
                    to = piece.right;
                }
            }
            if (from > x)
                line(bytes, x, from, area.left, y - area.top, bpp, inverted);
            x = std::max(x + 1, std::min(to, rc.right));
        }
    }
}

lString32 pbPaperLabel(const lString32 & file)
{
    if (file.empty())
        return lString32(_("None"));
    const lString8 name = UnicodeToUtf8(file);
    int count = 0;
    const Known * list = knownPapers(count);
    for (int i = 0; i < count; i++)
        if (name == list[i].file)
            return lString32(list[i].label);
    return LVExtractFilenameWithoutExtension(file);
}

bool pbPaperSketchReady(const std::string & file, int comps)
{
    const std::string path = workPath(file, "sketch", comps == 3 ? 3 : 1);
    return !path.empty() && access(path.c_str(), R_OK) == 0;
}

bool pbPaperSketch(const std::string & file, int shorter, int longer, int comps)
{
    Picture sketch;
    return pbPaperSketchReady(file, comps) || sketchOf(file, shorter, longer, comps == 3 ? 3 : 1, sketch);
}

void pbPaperForget(const std::vector<std::string> & files)
{
    DIR * dir = opendir(PB_PAPER_WORK);
    if (dir == NULL)
        return;
    std::vector<std::string> kept;
    for (size_t i = 0; i < files.size(); i++) {
        const std::string path = workPath(files[i], "", 0);
        if (!path.empty())
            kept.push_back(path.substr(strlen(PB_PAPER_WORK "/"), path.rfind('.') - strlen(PB_PAPER_WORK "/")));
    }
    std::vector<std::string> gone;
    while (struct dirent * entry = readdir(dir)) {
        const std::string name = entry->d_name;
        if (name[0] != '.' && std::find(kept.begin(), kept.end(), name.substr(0, name.find('.'))) == kept.end())
            gone.push_back(name);
    }
    closedir(dir);
    for (size_t i = 0; i < gone.size(); i++)
        unlink((std::string(PB_PAPER_WORK "/") + gone[i]).c_str());
}

void pbPaperFiles(std::vector<std::string> & files)
{
    files.clear();
    std::vector<std::string> own;
    DIR * dir = opendir(PB_PAPER_FOLDER);
    if (dir != NULL) {
        while (struct dirent * entry = readdir(dir))
            if (isPicture(entry->d_name))
                own.push_back(entry->d_name);
        closedir(dir);
    }
    std::sort(own.begin(), own.end(), lessNoCase);
    int count = 0;
    const Known * list = knownPapers(count);
    for (int i = 0; i < count; i++) {
        std::vector<std::string>::iterator it = std::find(own.begin(), own.end(), list[i].file);
        if (it != own.end()) {
            files.push_back(*it);
            own.erase(it);
        }
    }
    files.insert(files.end(), own.begin(), own.end());
    if (files.size() > 600)     // (the numbers of the commands of the list, pb_paperpick.h)
        files.resize(600);
}

static bool paperLaid = false;

bool pbPaperLaid()
{
    const bool laid = paperLaid;
    paperLaid = false;
    return laid;
}

void pbPaperUnder(LVDrawBuf & canvas, LVDocView * view, LVDrawBuf * page)
{
    // the picture of the book, kept as it was made; what it was made of
    static PbPaperSheet sheet;
    static std::string made;
    if (main_win == NULL || view != main_win->getDocView())
        return;
    CRPropRef props = main_win->getProps();
    const lString8 file = UnicodeToUtf8(props->getStringDef(PROP_BACKGROUND_IMAGE, ""));
    const int bpp = canvas.GetBitsPerPixel();
    // (on a canvas of four levels of gray a light paper would be spots)
    const int strength = props->getIntDef(PROP_POCKETBOOK_PAPER_STRENGTH, PB_PAPER_STRENGTH_USUAL);
    if (file.empty() || strength < 1 || (bpp != 4 && bpp != 8 && bpp != 32)) {
        sheet.clear();
        made.clear();
        return;
    }
    const int at = view->getCurPage();
    LVRendPageList * pages = view->getPageList();
    if (at >= 0 && at < pages->length() && ((*pages)[at]->flags & RN_PAGE_TYPE_COVER) != 0)
        return;
    const int width = canvas.GetWidth(), height = canvas.GetHeight();
    const bool night = pbNightMode();
    char of[96];
    snprintf(of, sizeof(of), "|%d|%d|%d|%d|%d", width, height, strength, night ? 1 : 0, bpp);
    const std::string wanted = std::string(file.c_str()) + of;
    const double t0 = nowMs();
    if (wanted != made) {
        // (a file that cannot be read is not tried again at every page)
        made = wanted;
        sheet.make(file.c_str(), width, height, get_screen_dpi(), strength, night, bpp == 32 ? 3 : 1);
        sheet.spreadOut(width, height, bpp);
        CRLog::info("perf: page background %s made ready in %.1f ms%s", file.c_str(), nowMs() - t0, sheet.empty() ? ", none" : "");
    }
    const double t1 = nowMs();
    std::vector<lvRect> pictures;
    const LVArray<lvRect> * drawn = page != NULL ? page->getDrawnImageRects() : NULL;
    for (int i = 0; drawn != NULL && i < drawn->length(); i++)
        if ((*drawn)[i].height() > view->getFontSize() * 5 / 2)
            pictures.push_back((*drawn)[i]);
    sheet.apply(canvas, lvRect(0, 0, width, height), night, &pictures);
    paperLaid = !sheet.empty();
    if (CRLog::isInfoEnabled())
        CRLog::info("perf: page background in %.1f ms", nowMs() - t1);
}
