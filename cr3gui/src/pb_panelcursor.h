// CoolReader for PocketBook: the keys over a row of buttons drawn by the program (the panel of the search in a book and
// in a PDF, the one that sets the frame of a page, the one under a picture): the button they stand on, Left and Right,
// OK, the frame around it. A finger needs none of it.
#ifndef PB_PANELCURSOR_H
#define PB_PANELCURSOR_H

#include <crgui.h>
#include <vector>
#include "cr3pocketbook.h"

/// The button under a finger, -1: none.
inline int pbButtonAt(const std::vector<lvRect> & buttons, int x, int y)
{
    for (size_t i = 0; i < buttons.size(); i++)
        if (buttons[i].isPointInside(lvPoint(x, y)))
            return (int)i;
    return -1;
}

class PbPanelCursor
{
    int _at;
public:
    PbPanelCursor() : _at(0) { }
    /// the button the keys stand on, from 0
    int at() const { return _at; }
    void set(int at) { _at = at; }
    /// Left and Right go along the buttons, round the ends. False: the command is another one, or keys choose nothing here.
    bool move(int command, int count)
    {
        if (!CRMenu::hasCursor() || (command != PB_CMD_LEFT && command != PB_CMD_RIGHT))
            return false;
        _at = (_at + (command == PB_CMD_RIGHT ? 1 : count - 1)) % count;
        return true;
    }
    /// The command presses the button the keys stand on.
    static bool presses(int command) { return CRMenu::hasCursor() && command == MCMD_OK; }
    /// The frame of that button, drawn after what is in it.
    void draw(LVDrawBuf * canvas, const std::vector<lvRect> & buttons) const
    {
        if (!CRMenu::hasCursor() || _at < 0 || _at >= (int)buttons.size())
            return;
        const lvRect & rc = buttons[_at];
        const int t = rc.height() / 20 + 1;
        canvas->FillRect(rc.left, rc.top, rc.right, rc.top + t, 0x000000);
        canvas->FillRect(rc.left, rc.bottom - t, rc.right, rc.bottom, 0x000000);
        canvas->FillRect(rc.left, rc.top, rc.left + t, rc.bottom, 0x000000);
        canvas->FillRect(rc.right - t, rc.top, rc.right, rc.bottom, 0x000000);
    }
    /// The key table of a window with such a panel (keymaps.ini, [panel]); its own one where keys choose nothing.
    static CRGUIAcceleratorTableRef keysOf(CRGUIWindowManager * wm, CRGUIAcceleratorTableRef own)
    {
        CRGUIAcceleratorTableRef keys;
        if (CRMenu::hasCursor())
            keys = wm->getAccTables().get("panel");
        return keys.isNull() ? own : keys;
    }
};

#endif
