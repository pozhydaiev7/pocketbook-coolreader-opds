/*
 * The sign of a long work: the open book of the program's icon on a plate in the middle of the screen,
 * a page of it turning while the work goes on. It stands where the program showed the hourglass of the
 * firmware and the one of the skins; the firmware still shows its own while a program starts or ends.
 *
 * Nothing runs beside the work: the frames are changed by the work itself, which calls pbBusyStep() from
 * its callbacks (the network, the layout of a book, the reading of a list). Only the picture goes to the
 * screen, by the fast black-and-white update, which does not flash.
 */
#ifndef PB_BUSY_H_INCLUDED
#define PB_BUSY_H_INCLUDED

#include <lvtypes.h>

/// Shows the sign at once. percent: 0..100 draws a line of progress under the book, -1 none.
void pbBusyShow(int percent = -1);
/// The next frame, when the sign is shown and its time has come. Called from another thread it does nothing.
void pbBusyStep(int percent = -1);
/// Takes the sign off. send: the place under it goes to the screen now, or else with the next drawing of
/// the windows (which calls this itself, CRPocketBookWindowManager::beforeDrawing).
void pbBusyHide(bool send = true);
/// A window has been drawn: when it covers the sign (shown inside of its drawing, by the layout of the
/// book), nothing is put back under it.
void pbBusyDrawnOver(const lvRect & rc);
class LVDrawBuf;
/// The book of the sign by itself, in the colours of the day: for a window of its own (pb_bookmaker.h). frame: counts on.
void pbBusyLogo(LVDrawBuf & buf, const lvRect & rc, int frame);

#endif
