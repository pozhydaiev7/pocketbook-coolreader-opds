// See pb_busy.h

#include <crengine.h>
#include "pb_busy.h"
#include "cr3pocketbook.h"
#include "pb_linepic.h"
#include <crlog.h>
#include <pthread.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <vector>

namespace {

// a frame is not shorter than this, milliseconds: an e-ink screen needs about 250 for one
const long long FRAME_MS = 600;

#define LOGO_LETTER_C " M9.3 9.1 Q8.4 8.2 7.2 8.2 Q4.7 8.2 4.7 11 Q4.7 13.8 7.2 13.8 Q8.4 13.8 9.3 12.9"
#define LOGO_LETTER_R " M15.2 13.8 L15.2 8.2 L17 8.2 Q18.8 8.2 18.8 9.8 Q18.8 11.4 17 11.4 L15.2 11.4 M17.1 11.4 L19.1 13.8"
// the page that turns: from the right, upright, to the left (a letter under it is not seen)
#define LOGO_PAGE_RIGHT " M12 7 Q13.6 2.6 19 1.4 L19 14.4 Q13.6 15.6 12 21"
#define LOGO_PAGE_UP " M12 7 Q12.4 3 13.6 0.9 L13.6 14.6 Q12.4 17 12 21"
#define LOGO_PAGE_LEFT " M12 7 Q10.4 2.6 5 1.4 L5 14.4 Q10.4 15.6 12 21"

const char * const FRAMES[] = {
    PIC_RECENT LOGO_LETTER_C LOGO_LETTER_R,
    PIC_RECENT LOGO_LETTER_C LOGO_PAGE_RIGHT,
    PIC_RECENT LOGO_LETTER_C LOGO_LETTER_R LOGO_PAGE_UP,
    PIC_RECENT LOGO_LETTER_R LOGO_PAGE_LEFT,
};
const int FRAME_COUNT = sizeof(FRAMES) / sizeof(FRAMES[0]);

volatile bool shown = false;
pthread_t owner;                    // the thread that showed it: the only one that draws
int frame = 0;
int shownPercent = -1;
long long frameAt = 0;
lvRect plate;                       // on the canvas of the program
LVDrawBuf * keptCanvas = NULL;      // the canvas the place was kept from
std::vector<lUInt8> kept;           // the rows of the plate as they were

long long nowMs()
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// the bytes of a row of the plate; its sides stand on whole bytes at any depth (multiples of 4 pixels)
int bytesOf(LVDrawBuf * canvas, int pixels)
{
    return pbCanvasBytes(canvas->GetBitsPerPixel(), pixels);
}

void keep(LVDrawBuf * canvas)
{
    const int from = bytesOf(canvas, plate.left), size = bytesOf(canvas, plate.width());
    kept.resize((size_t)size * plate.height());
    for (int y = 0; y < plate.height(); y++)
        memcpy(&kept[(size_t)y * size], canvas->GetScanLine(plate.top + y) + from, size);
    keptCanvas = canvas;
}

lvRect logoRect()
{
    // a little above the middle: the line of the progress is under it
    const int size = (plate.width() * 7 / 10) & ~3;
    const int left = (plate.left + (plate.width() - size) / 2) & ~3;
    const int top = plate.top + (plate.height() - size) / 2 - plate.height() / 24;
    return lvRect(left, top, left + size, top + size);
}

void drawLogo(LVDrawBuf * canvas)
{
    const bool night = pbNightMode();
    const lvRect rc = logoRect();
    canvas->FillRect(rc, 0xFFFFFF);
    picDraw(*canvas, rc, FRAMES[frame], rc.width(), 0x000000, 0xFFFFFF, rc.width() * 0.62f / 24);
    if (night)
        canvas->InvertRect(rc.left, rc.top, rc.right, rc.bottom);
}

// true when the line has changed
bool drawPercent(LVDrawBuf * canvas, int percent, lvRect & rc)
{
    if (percent < 0 || percent > 100 || percent == shownPercent)
        return false;
    shownPercent = percent;
    const lvRect logo = logoRect();
    const int height = std::max(3, plate.height() / 60);
    rc = lvRect(logo.left, logo.bottom + plate.height() / 24, logo.right, 0);
    rc.bottom = rc.top + height;
    const lUInt32 back = pbNightMode() ? 0x000000 : 0xFFFFFF;
    canvas->FillRect(rc, back);
    canvas->FillRect(rc.left, rc.top + height / 2, rc.right, rc.top + height / 2 + 1, back ^ 0xFFFFFF);
    canvas->FillRect(rc.left, rc.top, rc.left + rc.width() * percent / 100, rc.bottom, back ^ 0xFFFFFF);
    return true;
}

} // namespace

void pbBusyLogo(LVDrawBuf & buf, const lvRect & rc, int number)
{
    buf.FillRect(rc, 0xFFFFFF);
    picDraw(buf, rc, FRAMES[number % FRAME_COUNT], rc.width(), 0x000000, 0xFFFFFF, rc.width() * 0.62f / 24);
}

void pbBusyShow(int percent)
{
    LVDrawBuf * canvas = pbScreenCanvas();
    if (canvas == NULL)
        return;
    if (shown) {
        pbBusyStep(percent);
        return;
    }
    const int W = canvas->GetWidth(), H = canvas->GetHeight();
    const int side = (std::min(W, H) / 6 + 3) & ~3;
    plate.left = ((W - side) / 2) & ~3;
    plate.top = (H - side) / 2;
    plate.right = plate.left + side;
    plate.bottom = plate.top + side;
    if (side < 40 || plate.left < 0 || plate.top < 0)
        return;
    keep(canvas);
    owner = pthread_self();     // before the flag: another thread asks for the flag first (pbBusyStep)
    shown = true;
    frame = 0;
    shownPercent = -1;
    // the corners of the page stay beside the round ones of the plate
    const bool night = pbNightMode();
    const lUInt32 back = night ? 0x000000 : 0xFFFFFF, line = back ^ 0xFFFFFF;
    const int radius = side / 7;
    canvas->FillRect(plate.left + radius, plate.top, plate.right - radius, plate.bottom, back);
    canvas->FillRect(plate.left, plate.top + radius, plate.right, plate.bottom - radius, back);
    for (int y = 0; y < radius; y++) {
        const float dy = radius - (y + 0.5f);
        const int in = radius - (int)sqrtf(radius * radius - dy * dy);
        canvas->FillRect(plate.left + in, plate.top + y, plate.right - in, plate.top + y + 1, back);
        canvas->FillRect(plate.left + in, plate.bottom - 1 - y, plate.right - in, plate.bottom - y, back);
    }
    picFrame(*canvas, plate, radius, std::max(2, side / 100), line, back);
    drawLogo(canvas);
    lvRect rc;
    drawPercent(canvas, percent, rc);
    pbScreenArea(plate, false);
    frameAt = nowMs();
}

void pbBusyStep(int percent)
{
    if (!shown || !pthread_equal(owner, pthread_self()) || nowMs() - frameAt < FRAME_MS)
        return;
    LVDrawBuf * canvas = pbScreenCanvas();
    if (canvas == NULL || canvas != keptCanvas)
        return;
    frame = (frame + 1) % FRAME_COUNT;
    drawLogo(canvas);
    lvRect area = logoRect(), rc;
    if (drawPercent(canvas, percent, rc))
        area.bottom = rc.bottom;
    // the fast update leaves a faint trace of the frame before; the book at rest goes by the usual one,
    // which takes the traces away
    pbScreenArea(area, frame != 0);
    frameAt = nowMs();
}

void pbBusyDrawnOver(const lvRect & rc)
{
    if (!shown || !pthread_equal(owner, pthread_self()) || rc.left > plate.left || rc.top > plate.top
            || rc.right < plate.right || rc.bottom < plate.bottom)
        return;
    shown = false;
    keptCanvas = NULL;
    pbScreenChanged(plate);
}

void pbBusyHide(bool send)
{
    if (!shown || !pthread_equal(owner, pthread_self()))
        return;
    shown = false;
    LVDrawBuf * canvas = pbScreenCanvas();
    // the screen was turned meanwhile: another canvas, and the windows are drawn on it anew
    if (canvas != NULL && canvas == keptCanvas) {
        const int from = bytesOf(canvas, plate.left), size = bytesOf(canvas, plate.width());
        for (int y = 0; y < plate.height(); y++)
            memcpy(canvas->GetScanLine(plate.top + y) + from, &kept[(size_t)y * size], size);
        if (send)
            pbScreenArea(plate, false);
        else
            pbScreenChanged(plate);
    }
    keptCanvas = NULL;
}
