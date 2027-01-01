/*
 * The background of the pages of a book: a picture of paper, cloth, wood under the text, as CoolReader for Android has it.
 *
 * The pictures lie in one folder, share/cr3/textures: those of the package and the ones the reader puts there (an update of
 * the program keeps them, install.sh). A picture narrower than half of the screen is repeated as tiles, a larger one fills
 * the screen, its edges cut.
 *
 * The engine can draw a picture under the text (LVDocView::setBackgroundImage), but it then prepares no page ahead, and the
 * clock of the status line drawn anew leaves a plain stripe. So the page is laid over the picture when it goes to the canvas:
 * white becomes the paper, black stays black. The images of the pages the engine keeps are plain.
 * In the night mode the same picture is made dark: its relief and its tint on a dark ground.
 */
#ifndef PB_PAPER_H
#define PB_PAPER_H

#include <crengine.h>
#include <string>
#include <vector>

// How much of the picture is seen, from 0 (a white page) to 10 (strong on an e-ink screen, whatever the picture is): the setting
// PROP_POCKETBOOK_PAPER_STRENGTH (the owner: three values are few, a scale).
#define PB_PAPER_STRENGTH_MAX 10
#define PB_PAPER_STRENGTH_USUAL 5

/// A picture made ready for an area of the canvas, for the day or for the night.
class PbPaperSheet
{
public:
    PbPaperSheet() : _w(0), _h(0), _comps(1), _tile(false), _night(false), _flatW(0), _flatBpp(0) { }
    /// Makes the sheet of a file (a name in the folder) for an area of width x height, the screen; comps: 1 gray, 3 colour.
    /// False, and the reason in the log, when the file cannot be used.
    bool make(const std::string & file, int width, int height, int dpi, int strength, bool night, int comps);
    /// The same from the sketch of the file, for a row of the list, at full strength. shorter and
    /// longer: the sides of the screen.
    bool makeSketch(const std::string & file, int width, int height, int shorter, int longer, bool night, int comps);
    bool empty() const { return _w < 1 || _h < 1 || _px.empty(); }
    void clear() { _px.clear(); _flat.clear(); _w = _h = 0; }
    /// Makes the empty page with this sheet ready, for a gray canvas of this size: laying a page on it then is mostly copying.
    void spreadOut(int width, int height, int bpp);
    /// Lays what is drawn in the area over the picture; the picture begins at the corner of the area.
    /// inverted: the area is drawn dark already (a page at night), else black on white.
    /// but: what is left as it is drawn.
    void apply(LVDrawBuf & canvas, const lvRect & area, bool inverted, const std::vector<lvRect> * but = NULL) const;

private:
    bool tone(int strength, bool night);
    void line(lUInt8 * canvas, int from, int to, int x0, int y, int bpp, bool inverted) const;
    /// Three bytes a pixel, or one: what white becomes; at night, what white becomes before the area is inverted.
    std::vector<unsigned char> _px;
    int _w, _h, _comps;
    bool _tile, _night;
    std::vector<unsigned char> _flat;   // spreadOut()
    int _flatW, _flatBpp;
};

/// The name of a picture for the lists: the translated one of a picture of the package, else the name of the file.
lString32 pbPaperLabel(const lString32 & file);
// Any picture may be chosen. A large one is read once, line by line, and made as small as the screen needs: its working copy in
// the folder of the states is what the program uses from then on, its own file stays as it is. For the list every picture has a
// sketch there, made once too, so that no large file is read for a row of a list (the owner).
/// Makes the sketch of a file, and its working copy, when they are not there; false: the file is no picture that can be used.
bool pbPaperSketch(const std::string & file, int shorter, int longer, int comps);
/// True when nothing has to be made.
bool pbPaperSketchReady(const std::string & file, int comps);
/// Takes the copies away whose files are gone or have been replaced.
void pbPaperForget(const std::vector<std::string> & files);
/// The files of the folder: those of the package first, in an order of their own, then the ones of the reader by name.
void pbPaperFiles(std::vector<std::string> & files);
/// The page of the book of this view is on the canvas: the picture chosen in the settings goes under it. Nothing for
/// another view, for the cover of the book, and without a picture. page: the image of the page the engine has made; the
/// pictures of the book on it are left as they are (the owner: nothing is laid over them), but for those as low as a line
/// or two of text, which are signs and formulas of the text.
void pbPaperUnder(LVDrawBuf & canvas, LVDocView * view, LVDrawBuf * page);
/// True once after a page was laid on a picture: a light paper is no gray for the screen (CRPocketBookScreen::flush), and the
/// update for black and white would leave it out on a page that has no other grays.
bool pbPaperLaid();

#endif // PB_PAPER_H
