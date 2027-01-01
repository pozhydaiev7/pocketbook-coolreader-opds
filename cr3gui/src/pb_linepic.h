/*
 * The pictures of the program drawn as thin lines with round ends and corners on a grid of 24 x 24, in the
 * hand of its icon (dev/tools/make_app_icon.py): nothing is filled, which an e-ink screen draws sharp and
 * leaves no shadow of. Several follow the icons of Lucide (thirdparty/lucide, ISC). The same pictures in
 * the skins are made by dev/tools/make_line_icons.py. Only the engine is used here.
 */
#ifndef PB_LINEPIC_H_INCLUDED
#define PB_LINEPIC_H_INCLUDED

#include <crgui.h>
#include <lvdrawbuf.h>
#include <lvstring.h>
#include <math.h>
#include <stdlib.h>
#include <map>
#include <string>
#include <utility>
#include <vector>

// The pictures: M and L with absolute points, Q with the corner and the end of a round corner.
#define PIC_FOLDER "M20 20 Q22 20 22 18 L22 8 Q22 6 20 6 L12.1 6 Q11 6 10.4 5.1 L9.6 3.9 Q9 3 7.9 3 L4 3 Q2 3 2 5 L2 18 Q2 20 4 20 L20 20"
#define PIC_FOLDER_PLUS PIC_FOLDER " M12 10 L12 16 M9 13 L15 13"
#define PIC_FOLDER_MOVE "M2 9 L2 5 Q2 3 4 3 L7.9 3 Q9 3 9.6 3.9 L10.4 5.1 Q11 6 12.1 6 L20 6 Q22 6 22 8 L22 18 Q22 20 20 20 L4 20 Q2 20 2 18 L2 17 M2 13 L12 13 M9 10 L12 13 L9 16"
#define PIC_BOOK "M4 19.5 L4 4.5 Q4 2 6.5 2 L19 2 Q20 2 20 3 L20 21 Q20 22 19 22 L6.5 22 Q4 22 4 19.5 Q4 17 6.5 17 L20 17"
#define PIC_FILE "M15 2 L6 2 Q4 2 4 4 L4 20 Q4 22 6 22 L18 22 Q20 22 20 20 L20 7 L15 2 M14 2 L14 6 Q14 8 16 8 L20 8"
#define PIC_HOME "M3 10.5 Q3 9.6 3.7 9 L10.7 3 Q12 2 13.3 3 L20.3 9 Q21 9.6 21 10.5 L21 19 Q21 21 19 21 L5 21 Q3 21 3 19 L3 10.5 M9 21 L9 14 Q9 13 10 13 L14 13 Q15 13 15 14 L15 21"
#define PIC_RECENT "M12 7 L12 21 M3 18 Q2 18 2 17 L2 4 Q2 3 3 3 L8 3 Q12 3 12 7 Q12 3 16 3 L21 3 Q22 3 22 4 L22 17 Q22 18 21 18 L15 18 Q12 18 12 21 Q12 18 9 18 L3 18"
#define PIC_STORAGE "M7 2 L17 2 Q19 2 19 4 L19 20 Q19 22 17 22 L7 22 Q5 22 5 20 L5 4 Q5 2 7 2 M11 18.5 L13 18.5 M8 5.5 L16 5.5 L16 15 L8 15 L8 5.5"
#define PIC_SERVER "M4 3 L20 3 Q22 3 22 5 L22 9 Q22 11 20 11 L4 11 Q2 11 2 9 L2 5 Q2 3 4 3 M4 13 L20 13 Q22 13 22 15 L22 19 Q22 21 20 21 L4 21 Q2 21 2 19 L2 15 Q2 13 4 13 M6 7 L6.1 7 M6 17 L6.1 17 M10 7 L16 7 M10 17 L16 17"
#define PIC_STAR "M12 2.8 L14.8 8.6 L21.2 9.5 L16.6 14 L17.7 20.3 L12 17.3 L6.3 20.3 L7.4 14 L2.8 9.5 L9.2 8.6 L12 2.8"
#define PIC_PLUS "M5 12 L19 12 M12 5 L12 19"
#define PIC_BOX "M5 3 L19 3 Q21 3 21 5 L21 19 Q21 21 19 21 L5 21 Q3 21 3 19 L3 5 Q3 3 5 3"
#define PIC_BOX_TICK PIC_BOX " M7.5 12.3 L10.7 15.5 L16.8 8.8"
#define PIC_NEXT "M9 5 L16 12 L9 19"
#define PIC_PREV "M15 5 L8 12 L15 19"
#define PIC_MINUS "M5 12 L19 12"
#define PIC_UP "M5 15 L12 8 L19 15"
#define PIC_DOWN "M5 9 L12 16 L19 9"
#define PIC_LIST "M3 5 L3.1 5 M3 12 L3.1 12 M3 19 L3.1 19 M8 5 L21 5 M8 12 L21 12 M8 19 L21 19"
#define PIC_CHECK "M4 12.5 L9.5 18 L20 6.5"
#define PIC_FIT "M8 3 L5 3 Q3 3 3 5 L3 8 M16 3 L19 3 Q21 3 21 5 L21 8 M8 21 L5 21 Q3 21 3 19 L3 16 M16 21 L19 21 Q21 21 21 19 L21 16"
#define PIC_TURN "M6 18 L4 18 Q2 18 2 16 L2 4 Q2 2 4 2 L10 2 Q12 2 12 4 L12 10 M8 13 L20.5 13 Q22.5 13 22.5 15 L22.5 20.5 Q22.5 22.5 20.5 22.5 L8 22.5 Q6 22.5 6 20.5 L6 15 Q6 13 8 13 M15.5 3 Q20 3 20 8.7 M17.2 6.2 L20 9 L22.8 6.2"
#define PIC_SEARCH "M19 11 Q19 14.3 16.7 16.7 Q14.3 19 11 19 Q7.7 19 5.3 16.7 Q3 14.3 3 11 Q3 7.7 5.3 5.3 Q7.7 3 11 3 Q14.3 3 16.7 5.3 Q19 7.7 19 11 M21 21 L16.8 16.8"
#define PIC_COPY "M10 8 L20 8 Q22 8 22 10 L22 20 Q22 22 20 22 L10 22 Q8 22 8 20 L8 10 Q8 8 10 8 M4 16 Q2 16 2 14 L2 4 Q2 2 4 2 L14 2 Q16 2 16 4"
#define PIC_DELETE "M3 6 L21 6 M19 6 L19 20 Q19 22 17 22 L7 22 Q5 22 5 20 L5 6 M8 6 L8 4 Q8 2 10 2 L14 2 Q16 2 16 4 L16 6 M10 11 L10 17 M14 11 L14 17"
#define PIC_ALL "M2 12.5 L6.5 17 L16 6.5 M12.5 16 L13.5 17 L22.5 7"
#define PIC_NONE "M6 6 L18 18 M18 6 L6 18"

/// How much of every pixel of a size x size box the lines of a picture cover, 0..255. Kept: a list has
/// the same few pictures in all its rows.
inline const std::vector<unsigned char> & picCover(const char * path, int size, float stroke)
{
    static std::map<std::pair<std::string, int>, std::vector<unsigned char> > kept;
    const std::pair<std::string, int> key(path, size * 100 + (int)(stroke * 10));
    std::map<std::pair<std::string, int>, std::vector<unsigned char> >::iterator it = kept.find(key);
    if (it != kept.end())
        return it->second;
    if (kept.size() > 60)
        kept.clear();
    std::vector<unsigned char> & cover = kept[key];
    cover.assign(size * size, 0);
    struct Point { float x, y; };
    const float k = size / 24.0f, half = stroke / 2;
    struct Pen {
        std::vector<unsigned char> & cover;
        int size;
        float half;
        void line(Point a, Point b)
        {
            const float dx = b.x - a.x, dy = b.y - a.y, len = dx * dx + dy * dy, r = half + 1;
            int x0 = (int)floorf((a.x < b.x ? a.x : b.x) - r), x1 = (int)ceilf((a.x > b.x ? a.x : b.x) + r);
            int y0 = (int)floorf((a.y < b.y ? a.y : b.y) - r), y1 = (int)ceilf((a.y > b.y ? a.y : b.y) + r);
            if (x0 < 0) x0 = 0;
            if (y0 < 0) y0 = 0;
            if (x1 > size) x1 = size;
            if (y1 > size) y1 = size;
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++) {
                    // the distance from the middle of the pixel to the line: its ends are round
                    const float px = x + 0.5f - a.x, py = y + 0.5f - a.y;
                    float t = len > 0 ? (px * dx + py * dy) / len : 0;
                    t = t < 0 ? 0 : (t > 1 ? 1 : t);
                    const float ex = px - t * dx, ey = py - t * dy;
                    float c = half + 0.5f - sqrtf(ex * ex + ey * ey);
                    c = c < 0 ? 0 : (c > 1 ? 1 : c);
                    const unsigned char v = (unsigned char)(c * 255);
                    unsigned char & now = cover[y * size + x];
                    if (v > now)
                        now = v;
                }
        }
    } pen = { cover, size, half };
    Point at = { 0, 0 };
    const char * s = path;
    while (*s) {
        while (*s == ' ')
            s++;
        const char kind = *s;
        if (kind == 0)
            break;
        s++;
        float n[4] = { 0, 0, 0, 0 };
        const int count = kind == 'Q' ? 4 : 2;
        for (int i = 0; i < count; i++) {
            char * end = NULL;
            n[i] = (float)strtod(s, &end) * k;
            if (end == s)
                return cover;
            s = end;
        }
        const Point to = { n[count - 2], n[count - 1] };
        if (kind == 'L') {
            pen.line(at, to);
        } else if (kind == 'Q') {
            Point last = at;
            for (int i = 1; i <= 6; i++) {
                const float t = i / 6.0f, u = 1 - t;
                const Point p = { u * u * at.x + 2 * u * t * n[0] + t * t * to.x,
                                  u * u * at.y + 2 * u * t * n[1] + t * t * to.y };
                pen.line(last, p);
                last = p;
            }
        }
        at = to;
    }
    return cover;
}

/// the width of the lines of a picture of this size: two units of the grid at a small one, thinner at a large one
inline float picStroke(int size)
{
    const float w = size * 1.6f / 24.0f;
    return w < 1.6f ? 1.6f : (w > 4.0f ? 4.0f : w);
}

/// A picture in the middle of the box, over a light background.
inline void picDraw(LVDrawBuf & buf, const lvRect & box, const char * path, int size, lUInt32 color, lUInt32 back,
                    float stroke = 0)
{
    if (size < 6)
        return;
    const std::vector<unsigned char> & cover = picCover(path, size, stroke > 0 ? stroke : picStroke(size));
    const int left = box.left + (box.width() - size) / 2, top = box.top + (box.height() - size) / 2;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size;) {
            // the 16 grays of the screen; pixels alike go together
            const int level = cover[y * size + x] >> 4;
            int end = x + 1;
            while (end < size && (cover[y * size + end] >> 4) == level)
                end++;
            if (level > 0) {
                lUInt32 c = 0;
                for (int shift = 0; shift < 24; shift += 8) {
                    const int a = (back >> shift) & 0xFF, b = (color >> shift) & 0xFF;
                    c |= (lUInt32)(a + (b - a) * level / 15) << shift;
                }
                buf.FillRect(left + x, top + y, left + end, top + y + 1, c);
            }
            x = end;
        }
}

/// the largest picture that fits into the box, a little air around it
inline int picSize(const lvRect & box)
{
    const int side = box.width() < box.height() ? box.width() : box.height();
    return side * 92 / 100;
}

/// The pixels of two millimetres on this screen, set at the start (300 dpi until then).
inline int & picControlSize()
{
    static int size = 24;
    return size;
}

/// The radius of the corners of a button, a field, a key: two millimetres, and no more than a third of its height, or a low
/// button would be an oval (the owner chose it beside the corners of the windows, CRGUIWindowManager::windowRadius).
inline int picRadius(int height)
{
    return picControlSize() < height / 3 ? picControlSize() : height / 3;
}

/// A frame with round corners, t pixels thick, over a light background.
inline void picFrame(LVDrawBuf & buf, const lvRect & rc, int radius, int t, lUInt32 color, lUInt32 back)
{
    int r = radius;
    if (r > rc.width() / 2) r = rc.width() / 2;
    if (r > rc.height() / 2) r = rc.height() / 2;
    if (r < 3 || t < 1) {
        buf.DrawFrame(rc, color, t < 1 ? 1 : t);
        return;
    }
    buf.FillRect(rc.left + r, rc.top, rc.right - r, rc.top + t, color);
    buf.FillRect(rc.left + r, rc.bottom - t, rc.right - r, rc.bottom, color);
    buf.FillRect(rc.left, rc.top + r, rc.left + t, rc.bottom - r, color);
    buf.FillRect(rc.right - t, rc.top + r, rc.right, rc.bottom - r, color);
    // a quarter of a ring in each corner
    for (int y = 0; y < r; y++)
        for (int x = 0; x < r; x++) {
            int level, outside;
            crRoundCorner(x, y, r, t, level, outside);
            if (level == 0)
                continue;
            lUInt32 v = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                const int a = (back >> shift) & 0xFF, b = (color >> shift) & 0xFF;
                v |= (lUInt32)(a + (b - a) * level / 15) << shift;
            }
            const int x0 = rc.left + x, x1 = rc.right - 1 - x, y0 = rc.top + y, y1 = rc.bottom - 1 - y;
            buf.FillRect(x0, y0, x0 + 1, y0 + 1, v);
            buf.FillRect(x1, y0, x1 + 1, y0 + 1, v);
            buf.FillRect(x0, y1, x0 + 1, y1 + 1, v);
            buf.FillRect(x1, y1, x1 + 1, y1 + 1, v);
        }
}

#endif
