// CoolReader for PocketBook: what the panels of buttons drawn by the program share (the window of a
// picture, the panel of the search): the font, a framed button with its label, the cross.
#ifndef PB_PANEL_H
#define PB_PANEL_H

#include <crgui.h>
#include "mainwnd.h"

/// The font of the labels: the face of the books, upright.
inline LVFontRef pbPanelFont(int size)
{
    lString8 face = UnicodeToUtf8(main_win->getProps()->getStringDef(PROP_FONT_FACE, "Liberation Sans"));
    return fontMan->GetFont(size, 400, false, css_ff_sans_serif, face);
}

/// A white button with a black frame.
inline void pbPanelFrame(LVDrawBuf * canvas, const lvRect & rc)
{
    canvas->FillRect(rc.left, rc.top, rc.right, rc.bottom, 0x000000);
    canvas->FillRect(rc.left + 2, rc.top + 2, rc.right - 2, rc.bottom - 2, 0xFFFFFF);
}

/// A label in the middle of a button.
inline void pbPanelLabel(LVDrawBuf * canvas, const lvRect & rc, LVFontRef font, const lString32 & text)
{
    if (font.isNull())
        return;
    canvas->SetTextColor(0x000000);
    const int tw = font->getTextWidth(text.c_str(), text.length());
    font->DrawTextString(canvas, rc.left + (rc.width() - tw) / 2, rc.top + (rc.height() - font->getHeight()) / 2,
                         text.c_str(), text.length(), '?', NULL, false);
}

/// A triangle in the middle of a button, pointing left (direction < 0) or right.
inline void pbPanelArrow(LVDrawBuf * canvas, const lvRect & rc, int direction)
{
    const int half = rc.height() / 5 > 4 ? rc.height() / 5 : 4;   // half of the base
    const int len = half * 3 / 2;                                  // from the base to the point
    const int cx = (rc.left + rc.right) / 2, cy = (rc.top + rc.bottom) / 2;
    for (int d = -half; d <= half; d++) {
        const int l = len * (half + 1 - (d < 0 ? -d : d)) / (half + 1);
        if (l <= 0)
            continue;
        if (direction < 0)
            canvas->FillRect(cx + len / 2 - l, cy + d, cx + len / 2, cy + d + 1, 0x000000);
        else
            canvas->FillRect(cx - len / 2, cy + d, cx - len / 2 + l, cy + d + 1, 0x000000);
    }
}

/// The cross of "close" in the middle of a button: two diagonals three pixels thick.
inline void pbPanelCross(LVDrawBuf * canvas, const lvRect & rc)
{
    const int half = rc.height() / 5 > 5 ? rc.height() / 5 : 5;
    const int cx = (rc.left + rc.right) / 2, cy = (rc.top + rc.bottom) / 2;
    for (int d = -half; d <= half; d++) {
        canvas->FillRect(cx + d - 1, cy + d - 1, cx + d + 2, cy + d + 2, 0x000000);
        canvas->FillRect(cx + d - 1, cy - d - 1, cx + d + 2, cy - d + 2, 0x000000);
    }
}

#endif
