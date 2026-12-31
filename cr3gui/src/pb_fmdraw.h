/*
 * What the file manager (pb_filemgr.cpp) draws itself: the pictures of its rows, the box of a mark, the strip
 * of the other panel and the buttons of the marked rows, with the line pictures of the program
 * (pb_linepic.h). Only the engine is used here, so the look of the manager can be drawn on a PC.
 */
#ifndef PB_FMDRAW_H_INCLUDED
#define PB_FMDRAW_H_INCLUDED

#include <lvfntman.h>
#include "pb_linepic.h"

namespace opdsui {
int textWidth(LVFontRef font, const lString32 & text);
lString32 fitText(LVFontRef font, const lString32 & text, int maxWidth);
}

inline void fmDrawText(LVDrawBuf & buf, const lvRect & rc, LVFontRef font, const lString32 & text)
{
    const lString32 t = opdsui::fitText(font, text, rc.width());
    font->DrawTextString(&buf, rc.left + (rc.width() - opdsui::textWidth(font, t)) / 2,
                         rc.top + (rc.height() - font->getHeight()) / 2, t.c_str(), t.length(), U'?', NULL, false, 0);
}

/// A row without a cover: a file or a book as an outline, its kind ("FB2", "PDF") written on it when
/// there is room.
inline void fmDrawPlate(LVDrawBuf & buf, const lvRect & box, const lString32 & kind, bool book, LVFontRef font, lUInt32 color,
                        lUInt32 back)
{
    const int size = box.height() * 96 / 100 < box.width() * 13 / 10 ? box.height() * 96 / 100 : box.width() * 13 / 10;
    picDraw(buf, box, book ? PIC_BOOK : PIC_FILE, size, color, back);
    // (whole or not at all: "E..." says nothing, and the row names the kind too)
    if (kind.empty() || size < font->getHeight() * 2 || opdsui::textWidth(font, kind) > size * 15 / 24)
        return;
    const lString32 & k = kind;
    const int middle = box.top + box.height() / 2 + (book ? -size * 5 / 48 : size * 7 / 48);
    font->DrawTextString(&buf, box.left + (box.width() - opdsui::textWidth(font, k)) / 2, middle - font->getHeight() / 2,
                         k.c_str(), k.length(), U'?', NULL, false, 0);
}

/// the box of a mark: an outline, with a tick in it when the row is marked
inline void fmDrawMark(LVDrawBuf & buf, const lvRect & box, bool marked, lUInt32 color, lUInt32 back)
{
    picDraw(buf, box, marked ? PIC_BOX_TICK : PIC_BOX, box.width(), color, back);
}

/// The same on the corner of a cover: on a white ground of its own.
inline void fmDrawMarkOnCover(LVDrawBuf & buf, const lvRect & box)
{
    const int in = box.width() / 10;
    buf.FillRect(box.left + in, box.top + in, box.right - in, box.bottom - in, 0xFFFFFF);
    fmDrawMark(buf, box, true, 0x000000, 0xFFFFFF);
}

/// The strip of the other panel: its number and the way to it. folderTop, searchTop: where the buttons of a new
/// folder and of the search begin, 0: there is none; the search stands above the folder.
inline void fmDrawStrip(LVDrawBuf & buf, const lvRect & rc, int folderTop, LVFontRef font, const lString32 & number, bool right,
                        int searchTop = 0)
{
    const lUInt32 black = 0x000000, white = 0xFFFFFF;
    buf.FillRect(rc.left, rc.top, rc.right, rc.bottom, white);
    buf.FillRect(rc.left, rc.top, rc.left + 1, rc.bottom, black);
    buf.SetTextColor(black);
    const int size = rc.width() * 62 / 100, top = searchTop > 0 ? searchTop : folderTop;
    const int middle = (rc.top + (top > 0 ? top : rc.bottom)) / 2;
    fmDrawText(buf, lvRect(rc.left + 1, middle - size * 3 / 2, rc.right, middle - size / 4), font, number);
    picDraw(buf, lvRect(rc.left + 1, middle, rc.right, middle + size), right ? PIC_NEXT : PIC_PREV, size, black, white);
    if (searchTop > 0) {
        buf.FillRect(rc.left + rc.width() / 5, searchTop, rc.right - rc.width() / 5, searchTop + 1, black);
        picDraw(buf, lvRect(rc.left + 1, searchTop, rc.right, folderTop > 0 ? folderTop : rc.bottom), PIC_SEARCH, size,
                black, white);
    }
    if (folderTop <= 0)
        return;
    buf.FillRect(rc.left + rc.width() / 5, folderTop, rc.right - rc.width() / 5, folderTop + 1, black);
    picDraw(buf, lvRect(rc.left + 1, folderTop, rc.right, rc.bottom), PIC_FOLDER_PLUS, size, black, white);
}

/// The buttons of the marked rows: a picture over its label, one row under a thin line. rects gets the
/// place of each one.
inline void fmDrawBar(LVDrawBuf & buf, const lvRect & rc, LVFontRef font, const char * const * pictures,
                      const lString32 * labels, int count, lvRect * rects)
{
    const lUInt32 black = 0x000000, white = 0xFFFFFF;
    buf.FillRect(rc.left, rc.top, rc.right, rc.bottom, white);
    buf.FillRect(rc.left, rc.top, rc.right, rc.top + 1, black);
    buf.SetTextColor(black);
    const int text = font->getHeight(), size = (rc.height() - text) * 68 / 100;
    const int gap = (rc.height() - text - size) / 3;
    for (int i = 0; i < count; i++) {
        rects[i] = lvRect(rc.left + rc.width() * i / count, rc.top, rc.left + rc.width() * (i + 1) / count, rc.bottom);
        const lvRect & b = rects[i];
        picDraw(buf, lvRect(b.left, b.top + gap, b.right, b.top + gap + size), pictures[i], size, black, white);
        fmDrawText(buf, lvRect(b.left + 4, b.bottom - gap - text, b.right - 4, b.bottom - gap), font, labels[i]);
    }
}

#endif
