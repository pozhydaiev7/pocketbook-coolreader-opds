// CoolReader for PocketBook: what the panels of buttons drawn by the program share (the window of a
// picture, the panel of the search): the font, a framed button with its label, the cross.
#ifndef PB_PANEL_H
#define PB_PANEL_H

#include <crgui.h>
#include "mainwnd.h"
#include "pb_linepic.h"

/// The font of the labels: the face of the books, upright.
inline LVFontRef pbPanelFont(int size)
{
    lString8 face = UnicodeToUtf8(main_win->getProps()->getStringDef(PROP_FONT_FACE, "Liberation Sans"));
    return fontMan->GetFont(size, 400, false, css_ff_sans_serif, face);
}

/// A button of a panel: white, the panel is told from the page by a thin line above and below, its
/// buttons by a short thin line between them.
inline void pbPanelFrame(LVDrawBuf * canvas, const lvRect & rc)
{
    canvas->FillRect(rc.left, rc.top, rc.right, rc.bottom, 0xFFFFFF);
    canvas->FillRect(rc.left, rc.top, rc.right, rc.top + 1, 0x000000);
    canvas->FillRect(rc.left, rc.bottom - 1, rc.right, rc.bottom, 0x000000);
    if (rc.left > 0)
        canvas->FillRect(rc.left, rc.top + rc.height() / 4, rc.left + 1, rc.bottom - rc.height() / 4, 0x000000);
}

/// A reader without a touch screen: the frame of the button the keys stand on, drawn after what is in it.
inline void pbPanelKey(LVDrawBuf * canvas, const lvRect & rc)
{
    if (!CRMenu::keysOnly())
        return;
    const int t = rc.height() / 20 + 1;
    canvas->FillRect(rc.left, rc.top, rc.right, rc.top + t, 0x000000);
    canvas->FillRect(rc.left, rc.bottom - t, rc.right, rc.bottom, 0x000000);
    canvas->FillRect(rc.left, rc.top, rc.left + t, rc.bottom, 0x000000);
    canvas->FillRect(rc.right - t, rc.top, rc.right, rc.bottom, 0x000000);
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

/// A picture (pb_linepic.h) in the middle of a button.
inline void pbPanelPicture(LVDrawBuf * canvas, const lvRect & rc, const char * picture)
{
    const int side = rc.width() < rc.height() ? rc.width() : rc.height();
    picDraw(*canvas, rc, picture, side * 48 / 100, 0x000000, 0xFFFFFF);
}

/// What is looked for, in a round field with a magnifier.
inline void pbPanelField(LVDrawBuf * canvas, const lvRect & rc, LVFontRef font, const lString32 & text)
{
    const int pad = rc.height() / 7;
    const lvRect field(rc.left + pad, rc.top + pad, rc.right - pad, rc.bottom - pad);
    picFrame(*canvas, field, field.height() / 3, rc.height() > 90 ? 2 : 1, 0x000000, 0xFFFFFF);
    const int size = field.height() / 2;
    lvRect glass = field;
    glass.left += pad;
    glass.right = glass.left + size;
    picDraw(*canvas, glass, PIC_SEARCH, size, 0x000000, 0xFFFFFF);
    if (font.isNull())
        return;
    const int x = glass.right + pad, room = field.right - pad - x;
    lString32 shown = text;
    while (shown.length() > 1 && font->getTextWidth(shown.c_str(), shown.length()) > room)
        shown = shown.substr(0, shown.length() - 1);
    canvas->SetTextColor(0x000000);
    font->DrawTextString(canvas, x, rc.top + (rc.height() - font->getHeight()) / 2, shown.c_str(), shown.length(), '?', NULL, false);
}

/// The word of the list of the places found, with its picture when there is room for both.
inline void pbPanelList(LVDrawBuf * canvas, const lvRect & rc, LVFontRef font, const lString32 & word)
{
    const int size = rc.height() * 2 / 5, gap = size / 3, w = font.isNull() ? 0 : font->getTextWidth(word.c_str(), word.length());
    if (size + gap + w > rc.width() - gap) {
        pbPanelPicture(canvas, rc, PIC_LIST);
        return;
    }
    lvRect p = rc;
    p.left += (rc.width() - size - gap - w) / 2;
    p.right = p.left + size;
    picDraw(*canvas, p, PIC_LIST, size, 0x000000, 0xFFFFFF);
    pbPanelLabel(canvas, lvRect(p.right + gap, rc.top, p.right + gap + w, rc.bottom), font, word);
}

#endif
