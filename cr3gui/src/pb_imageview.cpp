// CoolReader for PocketBook: a picture of a book on the whole screen (pb_imageview.h).
#include "pb_imageview.h"
#include <inkview.h>
#include <crengine.h>
#include <cri18n.h>
#include <math.h>
#include <algorithm>
#include <string.h>
#include <sys/time.h>
#include "cr3pocketbook.h"
#include "mainwnd.h"
#include "pb_pagedoc.h"
#include "pb_panel.h"
#include "pb_uitext.h"

namespace {

double nowMs()
{
    // gettimeofday: clock_gettime is in librt in the C library of the SDK, which the program does not link
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

enum { BTN_OUT = 0, BTN_IN, BTN_FIT, BTN_TURN, BTN_CLOSE, BTN_COUNT };

const float ZOOM_STEP = 1.4f;
const float ZOOM_MAX = 8.0f;    // times the fitted size

// The pixels kept: a gray screen needs a byte a pixel, a colour screen three. More than the
// screen can show at the largest zoom is of no use, and a reader has little memory.
const long long MAX_PIXELS_GRAY = 12000000;
const long long MAX_PIXELS_COLOUR = 6000000;

/// Gray bytes (255 is white) of the picture part of the window, to a gray canvas.
void grayToCanvas(LVDrawBuf * canvas, const lvRect & rc, std::vector<unsigned char> & gray)
{
    const int W = rc.width(), H = rc.height();
    const int bpp = canvas->GetBitsPerPixel();
    if (bpp == 2) {
        // four pixels to a byte, the first one in the high bits
        const int row = (W + 3) >> 2;
        std::vector<lUInt8> packed((size_t)row * H, 0);
        const lUInt8 * src = &gray[0];
        for (int y = 0; y < H; y++) {
            lUInt8 * dst = &packed[(size_t)y * row];
            for (int x = 0; x < W; x++) {
#if (GRAY_INVERSE == 1)
                const lUInt8 v = (lUInt8)~*src++;
#else
                const lUInt8 v = *src++;
#endif
                dst[x >> 2] |= (lUInt8)((v >> 6) << (6 - ((x & 3) << 1)));
            }
        }
        LVGrayDrawBuf image(W, H, 2, &packed[0]);
        image.DrawTo(canvas, rc.left, rc.top, 0, NULL);
        return;
    }
    // 3 and 4 bits are a byte a pixel with the low bits clear, as the engine keeps them
    const lUInt8 keep = bpp == 4 ? 0xF0 : bpp == 3 ? 0xE0 : 0xFF;
    for (size_t i = 0; i < gray.size(); i++) {
#if (GRAY_INVERSE == 1)
        gray[i] = (lUInt8)(~gray[i] & keep);
#else
        gray[i] = (lUInt8)(gray[i] & keep);
#endif
    }
    LVGrayDrawBuf image(W, H, bpp == 32 ? 8 : bpp, &gray[0]);
    image.DrawTo(canvas, rc.left, rc.top, 0, NULL);
}

/// R, G, B bytes of the picture part of the window, to a canvas of 32 bits.
void colourToCanvas(LVDrawBuf * canvas, const lvRect & rc, const std::vector<unsigned char> & rgb)
{
    const int W = rc.width(), H = rc.height();
    for (int y = 0; y < H; y++) {
        const int cy = rc.top + y;
        if (cy < 0 || cy >= canvas->GetHeight())
            continue;
        const lUInt8 * from = &rgb[(size_t)y * W * 3];
        lUInt32 * to = (lUInt32 *)canvas->GetScanLine(cy);
        for (int x = 0; x < W; x++, from += 3) {
            const int cx = rc.left + x;
            if (cx >= 0 && cx < canvas->GetWidth())
                to[cx] = ((lUInt32)from[0] << 16) | ((lUInt32)from[1] << 8) | from[2];
        }
    }
}

} // namespace

bool PbImageWindow::worthShowing(LVImageSourceRef image, int screenWidth)
{
    if (image.isNull() || image->GetWidth() < 1 || image->GetHeight() < 1)
        return false;
    const int small = screenWidth / 12;
    return image->GetWidth() >= small || image->GetHeight() >= small;
}

bool PbImageWindow::open(CRGUIWindowManager * wm, LVImageSourceRef image)
{
    PbImageWindow * window = new PbImageWindow(wm);
    if (!window->decode(image)) {
        delete window;
        return false;
    }
    wm->activateWindow(window);
    return true;
}

PbImageWindow::PbImageWindow(CRGUIWindowManager * wm)
    : CRGUIWindowBase(wm), _w(0), _h(0), _comps(1), _zoom(0), _cx(0), _cy(0), _turn(0), _touchStarted(false),
      _pinching(false), _pinchStart(0), _pinchNow(0)
{
    _key = BTN_IN;
    _fullscreen = true;
    CRGUIAcceleratorTableRef acc;
    if (CRMenu::keysOnly())
        acc = _wm->getAccTables().get("panel");
    setAccelerators(acc.isNull() ? main_win->getAccelerators() : acc);
}

bool PbImageWindow::decode(LVImageSourceRef image)
{
    if (image.isNull())
        return false;
    int w = image->GetWidth(), h = image->GetHeight();
    if (w < 1 || h < 1)
        return false;
    const bool colour = _wm->getScreen()->getCanvas()->GetBitsPerPixel() == 32;
    const long long limit = colour ? MAX_PIXELS_COLOUR : MAX_PIXELS_GRAY;
    if ((long long)w * h > limit) {
        const float k = sqrtf((float)limit / ((float)w * (float)h));
        w = (int)(w * k);
        h = (int)(h * k);
        if (w < 1) w = 1;
        if (h < 1) h = 1;
    }
    const double t0 = nowMs();
    _comps = colour ? 3 : 1;
    _pixels.assign((size_t)w * h * _comps, 0xFF);
    if (!colour) {
        // (a picture with transparent parts lies on white)
        LVGrayDrawBuf buf(w, h, 8, &_pixels[0]);
        buf.Clear(0xFFFFFF);
        buf.Draw(image, 0, 0, w, h, false);
#if (GRAY_INVERSE == 1)
        for (size_t i = 0; i < _pixels.size(); i++)
            _pixels[i] = (unsigned char)~_pixels[i];
#endif
    } else {
        LVColorDrawBuf buf(w, h, 32);
        buf.Clear(0xFFFFFF);
        buf.Draw(image, 0, 0, w, h, false);
        bool any = false;
        for (int y = 0; y < h; y++) {
            const lUInt32 * from = (const lUInt32 *)buf.GetScanLine(y);
            unsigned char * to = &_pixels[(size_t)y * w * 3];
            for (int x = 0; x < w; x++, to += 3) {
                const lUInt32 p = from[x];
                to[0] = (unsigned char)(p >> 16);
                to[1] = (unsigned char)(p >> 8);
                to[2] = (unsigned char)p;
                any = any || to[0] != to[1] || to[1] != to[2];
            }
        }
        (void)any;
    }
    _w = w;
    _h = h;
    _zoom = 0;
    _cx = w * 0.5f;
    _cy = h * 0.5f;
    CRLog::info("perf: picture window: %d x %d of the file kept as %d x %d, %d bytes a pixel, decoded in %.1f ms",
                image->GetWidth(), image->GetHeight(), w, h, _comps, nowMs() - t0);
    return true;
}

void PbImageWindow::layout(lvRect & picture, std::vector<lvRect> & buttons) const
{
    const int bh = _rect.height() / 14;
    picture = _rect;
    picture.bottom -= bh;
    buttons.clear();
    for (int i = 0; i < BTN_COUNT; i++) {
        lvRect rc;
        rc.left = _rect.left + _rect.width() * i / BTN_COUNT;
        rc.right = _rect.left + _rect.width() * (i + 1) / BTN_COUNT;
        rc.top = picture.bottom;
        rc.bottom = _rect.bottom;
        buttons.push_back(rc);
    }
}

float PbImageWindow::fitZoom(int width, int height) const
{
    const int w = (_turn & 1) ? _h : _w, h = (_turn & 1) ? _w : _h;
    const float zx = (float)width / w, zy = (float)height / h;
    return zx < zy ? zx : zy;
}

void PbImageWindow::clampView(int width, int height)
{
    const float fit = fitZoom(width, height);
    if (_zoom < fit * 1.001f)
        _zoom = fit;
    if (_zoom > fit * ZOOM_MAX)
        _zoom = fit * ZOOM_MAX;
    // half of what the screen shows, in pixels of the picture, along its own sides
    const float halfX = ((_turn & 1) ? height : width) * 0.5f / _zoom;
    const float halfY = ((_turn & 1) ? width : height) * 0.5f / _zoom;
    if (halfX * 2 >= _w)
        _cx = _w * 0.5f;
    else if (_cx < halfX)
        _cx = halfX;
    else if (_cx > _w - halfX)
        _cx = _w - halfX;
    if (halfY * 2 >= _h)
        _cy = _h * 0.5f;
    else if (_cy < halfY)
        _cy = halfY;
    else if (_cy > _h - halfY)
        _cy = _h - halfY;
}

void PbImageWindow::zoomBy(float factor)
{
    lvRect picture;
    std::vector<lvRect> buttons;
    layout(picture, buttons);
    if (_zoom <= 0)
        _zoom = fitZoom(picture.width(), picture.height());
    // the middle of the screen stays where it is: what is looked at comes nearer
    _zoom *= factor;
    clampView(picture.width(), picture.height());
}

void PbImageWindow::moveBy(float dx, float dy)
{
    if (_zoom <= 0)
        return;
    // a step on the screen, to the picture: back through its turn
    static const int COS[4] = { 1, 0, -1, 0 }, SIN[4] = { 0, 1, 0, -1 };
    const float c = (float)COS[_turn & 3], s = (float)SIN[_turn & 3];
    _cx += (c * dx + s * dy) / _zoom;
    _cy += (-s * dx + c * dy) / _zoom;
}

bool PbImageWindow::redraw()
{
    // a touch posts no event by itself, and the window manager draws after an event it has handled
    setDirty();
    _wm->postEvent(new CRGUIUpdateEvent(false));
    return true;
}

void PbImageWindow::draw()
{
    lvRect picture;
    std::vector<lvRect> buttons;
    layout(picture, buttons);
    const int W = picture.width(), H = picture.height();
    if (W < 1 || H < 1 || _w < 1)
        return;
    const double t0 = nowMs();
    LVDrawBuf * canvas = _wm->getScreen()->getCanvas().get();
    if (_zoom <= 0)
        _zoom = fitZoom(W, H);
    clampView(W, H);
    // a pixel of the screen (x, y) takes the picture at c + R(-turn) * ((x, y) - middle) / zoom
    static const int COS[4] = { 1, 0, -1, 0 }, SIN[4] = { 0, 1, 0, -1 };
    const float c = (float)COS[_turn & 3] / _zoom, s = (float)SIN[_turn & 3] / _zoom;
    const float ax = c, ay = -s, bx = s, by = c;
    const float ox = _cx - 0.5f + ax * (0.5f - W * 0.5f) + bx * (0.5f - H * 0.5f);
    const float oy = _cy - 0.5f + ay * (0.5f - W * 0.5f) + by * (0.5f - H * 0.5f);
    const bool colour = _comps == 3 && canvas->GetBitsPerPixel() == 32;
    std::vector<unsigned char> frame((size_t)W * H * (colour ? 3 : 1));
    if (_comps == 1)
        pbBlitGray(&_pixels[0], _w, _h, _w, ox, oy, ax, ay, bx, by, &frame[0], W, H, W, true);
    else
        pbBlitColor(&_pixels[0], _w, _h, _w * 3, 3, ox, oy, ax, ay, bx, by, &frame[0], W, H, W * (colour ? 3 : 1),
                    colour ? 3 : 1, true);
    if (colour)
        colourToCanvas(canvas, picture, frame);
    else
        grayToCanvas(canvas, picture, frame);
    // the panel
    for (int i = 0; i < BTN_COUNT; i++) {
        const lvRect & rc = buttons[i];
        pbPanelFrame(canvas, rc);
        switch (i) {
        case BTN_OUT: pbPanelPicture(canvas, rc, PIC_MINUS); break;
        case BTN_IN: pbPanelPicture(canvas, rc, PIC_PLUS); break;
        case BTN_FIT: pbPanelPicture(canvas, rc, PIC_FIT); break;
        case BTN_TURN: pbPanelPicture(canvas, rc, PIC_TURN); break;
        default: pbPanelPicture(canvas, rc, PIC_NONE); break;
        }
    }
    pbPanelKey(canvas, buttons[_key]);
    // the night mode: the picture stays as it is, the panel is the one of a dark page
    if (pbNightMode()) {
        canvas->InvertRect(_rect.left, picture.bottom, _rect.right, _rect.bottom);
        // and what is beside the picture is dark: its corners on the screen, the turns are of 90 degrees
        const float x0 = -_cx, y0 = -_cy, x1 = _w - _cx, y1 = _h - _cy;
        const float C = COS[_turn & 3] * _zoom, S = SIN[_turn & 3] * _zoom;
        const float sx0 = C * x0 - S * y0, sx1 = C * x1 - S * y1, sy0 = S * x0 + C * y0, sy1 = S * x1 + C * y1;
        const int left = picture.left + std::max(0, std::min(W, (int)(W * 0.5f + std::min(sx0, sx1) + 0.5f)));
        const int right = picture.left + std::max(0, std::min(W, (int)(W * 0.5f + std::max(sx0, sx1) + 0.5f)));
        const int top = picture.top + std::max(0, std::min(H, (int)(H * 0.5f + std::min(sy0, sy1) + 0.5f)));
        const int bottom = picture.top + std::max(0, std::min(H, (int)(H * 0.5f + std::max(sy0, sy1) + 0.5f)));
        canvas->FillRect(picture.left, picture.top, picture.right, top, 0x000000);
        canvas->FillRect(picture.left, bottom, picture.right, picture.bottom, 0x000000);
        canvas->FillRect(picture.left, top, left, bottom, 0x000000);
        canvas->FillRect(right, top, picture.right, bottom, 0x000000);
    }
    if (CRLog::isInfoEnabled())
        CRLog::info("perf: picture window: frame %d x %d at %.2f of the picture (%.1f times the fitted size), "
                    "turn %d, drawn in %.1f ms", W, H, _zoom, _zoom / fitZoom(W, H), (_turn & 3) * 90,
                    nowMs() - t0);
}

bool PbImageWindow::onTouch(int x, int y, CRGUITouchEventType evType)
{
    if (evType == CRTOUCH_DOWN) {
        _touchStart = lvPoint(x, y);
        _touchStarted = true;
        _pinching = false;
        return true;
    }
    if (evType == CRTOUCH_MULTI_TOUCH) {
        // two fingers: the picture is enlarged or reduced by as much as they moved apart, when
        // they are lifted (the screen of a reader does not follow the fingers)
        int x1, y1, x2, y2;
        if (_touchStarted && pbTwoFingersAt(x1, y1, x2, y2)) {
            const float d = sqrtf((float)(x2 - x1) * (x2 - x1) + (float)(y2 - y1) * (y2 - y1));
            if (d >= 5) {
                if (!_pinching) {
                    _pinching = true;
                    _pinchStart = d;
                }
                _pinchNow = d;
            }
        }
        return true;
    }
    if (evType != CRTOUCH_UP || !_touchStarted)
        return true;
    _touchStarted = false;
    if (_pinching) {
        _pinching = false;
        if (_pinchStart >= 5 && _pinchNow >= 5) {
            float factor = _pinchNow / _pinchStart;
            if (factor > 1.08f || factor < 0.92f) {
                zoomBy(factor);
                return redraw();
            }
        }
        return true;
    }
    lvRect picture;
    std::vector<lvRect> buttons;
    layout(picture, buttons);
    const int dx = x - _touchStart.x, dy = y - _touchStart.y;
    const int moved = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    if (moved >= _rect.width() / 40) {
        // a drag moves the picture under the finger
        if (picture.isPointInside(_touchStart)) {
            moveBy((float)-dx, (float)-dy);
            return redraw();
        }
        return true;
    }
    for (int i = 0; i < BTN_COUNT; i++) {
        if (buttons[i].isPointInside(lvPoint(x, y)))
            return press(i);
    }
    return true;
}

bool PbImageWindow::press(int button)
{
        switch (button) {
        case BTN_OUT: zoomBy(1.0f / ZOOM_STEP); break;
        case BTN_IN: zoomBy(ZOOM_STEP); break;
        case BTN_FIT:
            _zoom = 0;
            _cx = _w * 0.5f;
            _cy = _h * 0.5f;
            break;
        case BTN_TURN:
            // the picture fitted anew: a wide one takes the screen when it is turned
            _turn = (_turn + 1) & 3;
            _zoom = 0;
            _cx = _w * 0.5f;
            _cy = _h * 0.5f;
            break;
        default: {
            // (closing deletes this window; a touch posts no event, so the page under it is asked for)
            CRGUIWindowManager * wm = _wm;
            wm->closeWindow(this);
            wm->postEvent(new CRGUIUpdateEvent(true));
            return true;
        }
        }
        return redraw();
}

bool PbImageWindow::onCommand(int command, int params)
{
    (void)params;
    lvRect picture;
    std::vector<lvRect> buttons;
    layout(picture, buttons);
    if (CRMenu::keysOnly()) {
        // Left and Right choose a button, OK presses it, Up and Down move the picture (below), the keys of the page
        // turn move it sideways
        switch (command) {
        case PB_CMD_LEFT:
        case PB_CMD_RIGHT:
            _key = (_key + (command == PB_CMD_RIGHT ? 1 : BTN_COUNT - 1)) % BTN_COUNT;
            setDirty();
            return true;
        case MCMD_OK:
            return press(_key);
        case DCMD_PAGEDOWN:
        case DCMD_PAGEUP:
            moveBy(command == DCMD_PAGEDOWN ? picture.width() / 3.0f : -picture.width() / 3.0f, 0);
            setDirty();
            return true;
        default:
            break;
        }
    }
    switch (command) {
    // the keys of the page turn enlarge and reduce: a reader without a touch screen has them
    case DCMD_PAGEDOWN:
        zoomBy(ZOOM_STEP);
        setDirty();
        return true;
    case DCMD_PAGEUP:
        zoomBy(1.0f / ZOOM_STEP);
        setDirty();
        return true;
    // the keys Up and Down move the picture by a third of the screen
    case DCMD_LINEDOWN:
    case MCMD_SCROLL_FORWARD:
    case MCMD_NEXT_ITEM:
        moveBy(0, picture.height() / 3.0f);
        setDirty();
        return true;
    case DCMD_LINEUP:
    case MCMD_SCROLL_BACK:
    case MCMD_PREV_ITEM:
        moveBy(0, -picture.height() / 3.0f);
        setDirty();
        return true;
    case MCMD_CANCEL:
    case MCMD_QUIT:
    case MCMD_OK:
    case MCMD_MAIN_MENU:
    case PB_CMD_MAIN_MENU:
    case PB_QUICK_MENU:
        _wm->closeWindow(this);
        return true;
    default:
        // nothing of the book is done from here
        return true;
    }
}
