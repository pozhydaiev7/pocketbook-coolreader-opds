/*
 * Colour screens of PocketBook readers. See pb_color.h.
 */
#include "pb_color.h"
#include <string.h>

namespace {

typedef unsigned int pb_u32;    // 32 bits on the readers and on the PC

inline pb_u32 wordAt(const unsigned char * p)
{
    // (a buffer of the engine is an array of 32-bit words; a part of a row may start anywhere)
    pb_u32 v;
    memcpy(&v, p, sizeof(v));
    return v;
}

inline bool coloured(int r, int g, int b, int spread)
{
    int lo = r < g ? r : g, hi = r < g ? g : r;
    if (b < lo)
        lo = b;
    if (b > hi)
        hi = b;
    return hi - lo > spread;
}

}

void pbColorPack(const unsigned char * src, int srcStride, int w, int h,
                 unsigned char * dst, int dstStride, bool bgr)
{
    const int first = bgr ? 0 : 16, last = bgr ? 16 : 0;
    for (int y = 0; y < h; y++) {
        const unsigned char * s = src + (long)y * srcStride;
        unsigned char * d = dst + (long)y * dstStride;
        for (int x = 0; x < w; x++, s += 4, d += 3) {
            const pb_u32 v = wordAt(s);
            d[0] = (unsigned char)(v >> first);
            d[1] = (unsigned char)(v >> 8);
            d[2] = (unsigned char)(v >> last);
        }
    }
}

bool pbColorFound(const unsigned char * src, int srcStride, int w, int h, int spread, int minPixels)
{
    int found = 0;
    for (int y = 0; y < h; y += 2) {
        const unsigned char * row = src + (long)y * srcStride;
        for (int x = (y >> 1) & 1; x < w; x += 2) {
            const pb_u32 v = wordAt(row + x * 4);
            // (a page of text is gray: three equal channels are told at once)
            if (((v ^ (v >> 8)) & 0xFFFF) == 0)
                continue;
            if (coloured((int)((v >> 16) & 0xFF), (int)((v >> 8) & 0xFF), (int)(v & 0xFF), spread)
                    && ++found >= minPixels)
                return true;
        }
    }
    return false;
}

bool pbColorFoundRgb(const unsigned char * src, int srcStride, int w, int h, int spread, int minPixels)
{
    int found = 0;
    for (int y = 0; y < h; y += 2) {
        const unsigned char * row = src + (long)y * srcStride;
        for (int x = (y >> 1) & 1; x < w; x += 2) {
            const unsigned char * p = row + x * 3;
            if (coloured(p[0], p[1], p[2], spread) && ++found >= minPixels)
                return true;
        }
    }
    return false;
}
