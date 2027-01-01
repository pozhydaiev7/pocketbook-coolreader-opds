// The menu of a long tap: what can be done with a row of a list, with a link. It is a window of the program over the page or
// the list, as the settings are: in the middle of the screen, closed by its cross or by a tap beside it, with the font of the
// menus the reader has chosen and its night mode. The menu of the firmware (OpenMenu), which it takes the place of, had none
// of this: put at the row, it was pushed to the bottom edge, and a tap beside it did not close it on firmware 6.8.
#ifndef PB_POPUP_H
#define PB_POPUP_H

#include <crgui.h>
#include "inkview.h"

/// items: rows as OpenMenu takes them (ITEM_ACTIVE, ITEM_INACTIVE, ITEM_SUBMENU), the last one of type 0; copied. first: the
/// index of the usual action, its row is put at the top. chosen: called with the index of the row, or with -1 when the menu
/// is left without a choice, after the menu is closed.
void pbPopup(CRGUIWindowManager * wm, const imenu * items, int first, const lString32 & caption, void (*chosen)(int));

#endif
