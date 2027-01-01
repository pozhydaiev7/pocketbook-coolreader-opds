// The sign of a bookmark on the page: a ribbon that hangs from the top of the page at its right side, drawn as an
// outline (an e-ink screen leaves no trace of it). Over a book and over the pages of a PDF or a DjVu.
// A tester: a bookmark set by a tap zone changed nothing on the screen.
#ifndef PB_RIBBON_H_INCLUDED
#define PB_RIBBON_H_INCLUDED

#include <lvdrawbuf.h>

/// The ribbon at the right of `page` (the part of the screen under the status line), for a screen of `dpi`.
inline lvRect pbRibbonRect(const lvRect & page, int dpi)
{
    const int w = (int)(dpi * 3.4f / 25.4f + 0.5f), h = w * 21 / 10, side = w / 2;
    return lvRect(page.right - side - w, page.top, page.right - side, page.top + h);
}

inline void pbDrawRibbon(LVDrawBuf & buf, const lvRect & rc, lUInt32 color, lUInt32 back)
{
    const int w = rc.width(), h = rc.height(), t = w / 10 + 1, notch = w / 2;
    // the shape in the colour of the text, then the same shape inside it in that of the page
    for (int pass = 0; pass < 2; pass++) {
        const int in = pass * t, left = rc.left + in, right = rc.right - in, half = (right - left) / 2;
        const int bottom = rc.bottom - pass * (t * 5 / 2), tail = bottom - (notch - in);
        const lUInt32 c = pass ? back : color;
        buf.FillRect(left, rc.top, right, tail, c);
        for (int y = tail; y < bottom; y++) {
            const int part = half * (bottom - y) / (bottom - tail);
            buf.FillRect(left, y, left + part, y + 1, c);
            buf.FillRect(right - part, y, right, y + 1, c);
        }
    }
}

#endif // PB_RIBBON_H_INCLUDED
