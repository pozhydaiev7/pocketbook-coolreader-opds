/*
 * Colour screens of PocketBook readers (Era Color, InkPad Color, Verse Pro Color, Color).
 *
 * On such a reader the buffers of the screen and the page buffers of the engine hold 32 bits of
 * colour instead of 2 to 8 bits of gray (CRPocketBookScreen in cr3pocketbook.cpp), so the cover,
 * the pictures of a book and the coloured pages of a PDF or a DjVu keep their colours. The way to
 * the screen follows KOReader (koreader-base, ffi/framebuffer_pocketbook.lua), which shows colour
 * on these readers:
 *  - an area that is going to the screen is looked through for coloured pixels;
 *  - for an area with colour the canvas is given the colour adjustment of the firmware
 *    (adjustAreaDefault: the saturation is raised, without it the colours of the panel are
 *    pale), the area is shown by the high quality update (FullUpdateHQ, PartialUpdateHQ), and
 *    the canvas is put back as it was drawn;
 *  - an area without colour is shown as on a gray reader, so a page of text is as fast as before;
 *  - the first gray page after a coloured one is shown by the high quality update too: it takes
 *    the coloured traces off the panel.
 * One thing differs from KOReader: a pixel counts as coloured when its channels differ by more
 * than PB_COLOR_SPREAD, and an area when it has PB_COLOR_MIN_PIXELS of them among the pixels
 * looked at. KOReader takes any pixel whose channels are not equal; a gray scan kept as a colour
 * JPEG would then get the slow update at every page.
 *
 * The functions here know nothing of the firmware and of the engine: the checks on the PC use
 * them as they are.
 *
 * "cr3.pocketbook.color" (Display settings, "Color on a color screen") turns all of it off: the
 * program then works as on a gray reader. Nothing of it has been seen on a colour reader by the
 * authors; it is written from the sources of KOReader and the header of the SDK 6.5.
 */
#ifndef PB_COLOR_H
#define PB_COLOR_H

/// the channels of a coloured pixel differ by more than this (of 255)
#define PB_COLOR_SPREAD 24
/// an area is coloured when this many of the pixels looked at are
#define PB_COLOR_MIN_PIXELS 64

/// Pixels of a 32-bit buffer of the engine (a 32-bit word 0x00RRGGBB each) as three bytes a
/// pixel for the firmware: R, G, B, or B, G, R when bgr is set. src is the first pixel of the
/// area, srcStride the bytes of a row of the buffer; dst gets h rows of dstStride bytes.
void pbColorPack(const unsigned char * src, int srcStride, int w, int h,
                 unsigned char * dst, int dstStride, bool bgr);

/// True when the area of a 32-bit buffer has colour in it. One pixel in four is looked at:
/// every second row, every second pixel of it, the rows starting at pixel 0 and 1 in turn (the
/// grid of KOReader: a coloured block of 2 x 2 pixels, a cell of the colour filter of the panel,
/// is always met).
bool pbColorFound(const unsigned char * src, int srcStride, int w, int h,
                  int spread = PB_COLOR_SPREAD, int minPixels = PB_COLOR_MIN_PIXELS);

/// The same for a picture of three bytes a pixel (a page of a PDF or a DjVu).
bool pbColorFoundRgb(const unsigned char * src, int srcStride, int w, int h,
                     int spread = PB_COLOR_SPREAD, int minPixels = PB_COLOR_MIN_PIXELS);

#endif
