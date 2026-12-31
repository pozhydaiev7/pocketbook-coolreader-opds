// CoolReader for PocketBook: a picture of a book on the whole screen, enlarged and moved.
//
// A long tap on a picture of a book opens it (CRPocketBookDocView::onClientTouch). The picture is
// fitted into the screen; the panel at the bottom enlarges it (1.4 times a step, up to 8 times
// the fitted size), fits it again, turns it by a quarter (a wide map takes the screen when it is
// turned) and closes the window. A drag moves the picture, a pinch enlarges and reduces it.
//
// After an idea of Dmitrij Derjugin's PocketBook fork (dderugin/pocketbook-coolreader, commit
// b9fe3b9b, CRPocketBookIllustrationWindow); written anew for this program: the picture is
// decoded once and kept while the window is open, the frames are scaled by pbBlitGray and
// pbBlitColor of pb_pagedoc.h (so the window is built with the PDF and DjVu part only), a colour
// screen gets colour, and the picture is not inverted in the night mode.
#ifndef PB_IMAGEVIEW_H
#define PB_IMAGEVIEW_H

#include <crgui.h>
#include <vector>

class PbImageWindow : public CRGUIWindowBase
{
public:
    /// Shows the picture; false when it cannot be decoded (nothing is shown then).
    static bool open(CRGUIWindowManager * wm, LVImageSourceRef image);
    /// A picture worth a window: not a letter or an ornament drawn as a picture (both sides
    /// under a twelfth of the width of the screen).
    static bool worthShowing(LVImageSourceRef image, int screenWidth);

    virtual void draw();
    virtual bool onCommand(int command, int params = 0);
    virtual bool onTouch(int x, int y, CRGUITouchEventType evType);

private:
    PbImageWindow(CRGUIWindowManager * wm);
    bool decode(LVImageSourceRef image);
    void layout(lvRect & picture, std::vector<lvRect> & buttons) const;
    /// the zoom at which the whole picture is in the screen, for the turn it has
    float fitZoom(int width, int height) const;
    /// the zoom and the middle kept inside what makes sense for the picture part of the window
    void clampView(int width, int height);
    void zoomBy(float factor);
    void moveBy(float dx, float dy);
    bool redraw();
    bool press(int button);
    int _key;           // the button the keys stand on

    std::vector<unsigned char> _pixels;     // the picture decoded: gray or R, G, B
    int _w, _h, _comps;
    float _zoom;        // pixels of the screen for a pixel of the picture; 0: fitted
    float _cx, _cy;     // the point of the picture in the middle of the screen
    int _turn;          // quarter turns clockwise
    lvPoint _touchStart;
    bool _touchStarted;
    bool _pinching;
    float _pinchStart, _pinchNow;
};

#endif
