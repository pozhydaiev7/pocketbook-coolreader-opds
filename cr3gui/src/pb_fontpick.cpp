/*
 * Choice of the font face, the font size and the font weight with a sample. See pb_fontpick.h.
 * The screen is a full-screen touch list of the OPDS catalog (opds/opdsmenu.h).
 */
#include "pb_fontpick.h"

#include <crengine.h>
#include <cri18n.h>
#include <stdlib.h>

#include "cr3pocketbook.h"
#include "mainwnd.h"
#include "settings.h"
#include "pb_uitext.h"

extern V3DocViewWin * main_win;

using namespace opdsui;

namespace {

DECL_DEF_CR_FONT_SIZES;

// the weights of the item "Font weight" of the settings menu (font_weights in settings.cpp)
const int fontWeights[] = { 300, 400, 425, 450, 475, 500, 525, 550, 600, 650, 700, 800, 900 };

lString32 weightLabel(int weight)
{
    if (weight == 400)
        return tr("Normal");
    if (weight == 700)
        return tr("Bold");
    return lString32::itoa(weight);
}

// The colors of the text, round the wheel. A colour screen of these readers (E Ink Kaleido) shows 4096 colors, sixteen levels of each
// part, so every part is one of the sixteen; it shows a color at half the sharpness of black and paler than it is, so they are dark
// and strong: none has less than 4.4 to 1 to a white page. (KOReader has eight colors for marks, light ones: no text is read in them.)
struct TextColor {
    lUInt32 color;
    const char * label;
};

int textColors(const TextColor *& list)
{
    static TextColor known[16];
    const TextColor now[] = {
        { 0x000000, _("Black") },
        { 0x444444, _("Dark gray") },
        { 0x777777, _("Gray") },
        { 0x442211, _("Chocolate") },
        { 0x774411, _("Brown") },
        { 0xBB5500, _("Dark orange") },
        { 0xBB1111, _("Red") },
        { 0x771122, _("Wine red") },
        { 0x882277, _("Plum") },
        { 0x552299, _("Violet") },
        { 0x112266, _("Dark blue") },
        { 0x1144BB, _("Blue") },
        { 0x006677, _("Sea green") },
        { 0x117733, _("Green") },
        { 0x114422, _("Dark green") },
        { 0x555500, _("Olive") },
    };
    const int count = (int)(sizeof(now) / sizeof(now[0]));
    for (int i = 0; i < count; i++)
        known[i] = now[i];
    list = known;
    return count;
}

lString32 colorText(lUInt32 color)
{
    char s[12];
    snprintf(s, sizeof(s), "#%06X", (unsigned)(color & 0xFFFFFF));
    return lString32(s);
}

// A color as it has to be drawn in a list, which is inverted whole at night: the page shows the turned one then.
lUInt32 listColor(lUInt32 color)
{
    return pbNightMode() ? 0xFFFFFF - LVDocView::turnedTextColor(color) : color;
}

// The height of the caption of the sample: the line above the panel, the line with the word
// "Sample" and the gaps around it.
int sampleCaptionHeight(LVFontRef cf)
{
    int h = cf->getHeight();
    int t = h / 16;
    if (t < 1)
        t = 1;
    return 3 * t + h / 4 + h + h / 4;
}

} // namespace

PbFontPick & PbFontPick::instance()
{
    static PbFontPick pick;
    return pick;
}

void PbFontPick::loadValues()
{
    CRPropRef props = main_win->getProps();
    _values.clear();
    _labels.clear();
    _face = UnicodeToUtf8(props->getStringDef(PROP_FONT_FACE, "Arial"));
    _size = main_win->getDocView()->getFontSize();
    _weight = props->getIntDef(PROP_FONT_BASE_WEIGHT, 400);
    _color = props->getColorDef(PROP_FONT_COLOR, 0x000000) & 0xFFFFFF;
    _current = 0;
    switch (_kind) {
    case FACE: {
        lString32Collection list;
        fontMan->getFaceList(list);
        for (int i = 0; i < list.length(); i++) {
            _values.push_back(list[i]);
            _labels.push_back(list[i]);
            if (UnicodeToUtf8(list[i]) == _face)
                _current = i;
        }
        break;
    }
    case SIZE: {
        int count = (int)(sizeof(cr_font_sizes) / sizeof(cr_font_sizes[0]));
        for (int i = 0; i < count; i++) {
            _values.push_back(lString32::itoa(cr_font_sizes[i]));
            _labels.push_back(lString32::itoa(cr_font_sizes[i]));
            // the nearest size of the list
            if (abs(cr_font_sizes[i] - _size) < abs(cr_font_sizes[_current] - _size))
                _current = i;
        }
        break;
    }
    case COLOR: {
        const TextColor * list = NULL;
        const int count = textColors(list);
        _current = -1;
        for (int i = 0; i < count; i++) {
            _values.push_back(colorText(list[i].color));
            _labels.push_back(lString32(list[i].label));
            if (list[i].color == _color)
                _current = i;
        }
        if (_current < 0) {
            // one written into the settings by hand
            _current = count;
            _values.push_back(colorText(_color));
            _labels.push_back(colorText(_color));
        }
        break;
    }
    case WEIGHT: {
        int count = (int)(sizeof(fontWeights) / sizeof(fontWeights[0]));
        for (int i = 0; i < count; i++) {
            _values.push_back(lString32::itoa(fontWeights[i]));
            _labels.push_back(weightLabel(fontWeights[i]));
            if (abs(fontWeights[i] - _weight) < abs(fontWeights[_current] - _weight))
                _current = i;
        }
        break;
    }
    }
}

void PbFontPick::setTried(int index)
{
    if (index < 0 || index >= (int)_values.size())
        return;
    _tried = index;
    switch (_kind) {
    case FACE:
        _face = UnicodeToUtf8(_values[index]);
        break;
    case SIZE:
        _size = _values[index].atoi();
        break;
    case WEIGHT:
        _weight = _values[index].atoi();
        break;
    case COLOR:
        _color = (lUInt32)strtoul(UnicodeToUtf8(_values[index]).c_str() + 1, NULL, 16);
        break;
    }
}

void PbFontPick::open(CRGUIWindowManager * wm, Kind kind, bool fromSettings, int settingsItem)
{
    _kind = kind;
    _fromSettings = fromSettings;
    _settingsItem = settingsItem;
    loadValues();
    if (_values.empty())
        return;
    // The sample is a sentence with every letter of the alphabet, in the language of the
    // interface, as the font lists of text editors show. It was the text of the page being
    // read: a page without text (a cover, a page of a PDF shown as a picture) gave this
    // sentence instead, and what the sample would hold could not be told in advance.
    _sample = tr("The quick brown fox jumps over the lazy dog. 0123456789");
    setTried(_current);
    _screen = -1;
    _perScreen = 0;
    CRLog::info("Font choice %d opened: %d values, the book has \"%s\", size %d, weight %d",
                (int)kind, (int)_values.size(), _face.c_str(), _size, _weight);
    show(wm);
}

void PbFontPick::show(CRGUIWindowManager * wm)
{
    lvRect rc = wm->getScreen()->getRect();
    lString32 caption = _kind == FACE ? tr("Default font face")
                      : _kind == SIZE ? tr("Default font size") : _kind == COLOR ? tr("Font color") : tr("Font weight");
    OpdsMenu * menu = new OpdsMenu(wm, caption, rc, true);
    // Rows of two lines, as high as the rows of the other lists of the program. With rows of
    // one line and a sample two fifths of the screen high the list looked squashed (a tester).
    menu->setPanel(false);  // a screen of the settings
    const int rows = menu->setupRows(true);
    _menu = menu;
    // The rows of the screen: the values, the sample. No row "Back to settings": the arrow at
    // the caption and the Back key leave the list, a row doing the same under that arrow was
    // reported as a duplicate (InkPad 4).
    // The sample takes two rows: its caption and two or three lines of a reading size. A font
    // higher than that (the largest sizes) gets the rows its caption and one line need.
    int th = menu->titleFont->getHeight();
    int rowHeight = th + 2 * (th / 3) + menu->subFont->getHeight(); // as OpdsMenu::setupRows
    int panelRows = 2;
    LVFontRef sf = fontMan->GetFont(_size, _weight, false, css_ff_serif, _face);
    if (!sf.isNull() && rowHeight > 0) {
        int need = sampleCaptionHeight(menu->subFont) + sf->getHeight();
        if (need > panelRows * rowHeight)
            panelRows = (need + rowHeight - 1) / rowHeight;
    }
    if (panelRows > rows - 2)
        panelRows = rows - 2;
    const int count = (int)_values.size();
    OpdsCut cut = menu->cut(count, _screen, panelRows, 0, _tried);
    if (cut.perScreen < 2) {
        // the bar has taken a row: two values stay beside the sample
        panelRows = cut.rows - 2;
        cut = menu->cut(count, _screen, panelRows, 0, _tried);
    }
    // another number of values on a screen: the screen with the value of the sample again
    if (cut.perScreen != _perScreen) {
        _perScreen = cut.perScreen;
        cut = menu->cut(count, -1, panelRows, 0, _tried);
    }
    _screen = cut.screen;
    menu->setCloseCommand(PB_FONTPICK_CMD_CLOSE);
    menu->setPageCommands(PB_FONTPICK_CMD_PREV, PB_FONTPICK_CMD_NEXT);

    int size = menu->titleFont->getSize();
    for (int i = cut.first; i < cut.first + cut.perScreen; i++) {
        if (i >= count) {
            // the last screen is filled up, so that the sample keeps its place
            menu->addItem(new OpdsItem(menu, PB_FONTPICK_CMD_MENU, lString32::empty_str, lString32::empty_str, OpdsItem::TEXT));
            continue;
        }
        OpdsItem * item = new OpdsItem(menu, PB_FONTPICK_CMD_VALUE + i, _labels[i], lString32::empty_str);
        // the triangle: the value of the sample; the note at the right: the value of the book
        item->mark = i == _tried;
        if (i == _current)
            item->aside = tr("in the book");
        if (_kind == FACE)
            item->font = fontMan->GetFont(size, 400, false, css_ff_sans_serif, UnicodeToUtf8(_values[i]));
        if (_kind == COLOR)
            item->picture = this;
        menu->addItem(item);
    }
    for (int n = 0; n < panelRows; n++) {
        OpdsItem * item = new OpdsItem(menu, PB_FONTPICK_CMD_MENU, lString32::empty_str, lString32::empty_str, OpdsItem::TEXT);
        if (n == panelRows - 1) {
            item->panel = this;
            item->panelRows = panelRows;
        }
        menu->addItem(item);
    }
    menu->keepRow();
    activate(wm, menu);
}

// The sample: a line with the word "Sample" and the font it is drawn with, then the sentence
// in that font, as many whole lines as the panel holds.
void PbFontPick::drawPanel(LVDrawBuf & buf, const lvRect & rc, lUInt32 textColor)
{
    if (_menu == NULL)
        return;
    LVFontRef cf = _menu->subFont;
    if (cf.isNull())
        return;
    int pad = cf->getHeight() / 2;
    lvRect r(rc.left + pad, rc.top, rc.right - pad, rc.bottom);
    // a line above the panel, in the text color
    int t = cf->getHeight() / 16;
    if (t < 1)
        t = 1;
    buf.FillRect(rc.left, rc.top + t, rc.right, rc.top + 2 * t, textColor);
    int y = rc.top + 3 * t + cf->getHeight() / 4;
    // the two numbers are named: bare, they tell nothing to a reader who has not set them
    lString32 font = Utf8ToUnicode(_face) + lString32(DOT) + tr("size") + U" " + lString32::itoa(_size)
            + lString32(DOT) + tr("weight") + U" " + lString32::itoa(_weight);
    lString32 label = tr("Sample");
    buf.SetTextColor(OPDSUI_LABEL_COLOR);
    cf->DrawTextString(&buf, r.left, y, label.c_str(), label.length(), U'?', NULL, false, 0);
    font = fitText(cf, font, r.width() - textWidth(cf, label) - cf->getHeight());
    cf->DrawTextString(&buf, r.right - textWidth(cf, font), y, font.c_str(), font.length(), U'?', NULL, false, 0);
    buf.SetTextColor(textColor);
    y = rc.top + sampleCaptionHeight(cf);

    LVFontRef sf = fontMan->GetFont(_size, _weight, false, css_ff_serif, _face);
    if (sf.isNull())
        return;
    // the line step of the book
    int interline = main_win->getProps()->getIntDef(PROP_INTERLINE_SPACE, 100);
    if (interline < 50 || interline > 200)
        interline = 100;
    int step = sf->getHeight() * interline / 100;
    if (step < 1)
        step = 1;
    if (_kind == COLOR)
        buf.SetTextColor(listColor(_color));
    std::vector<lString32> lines = wrapText(sf, _sample, r.width(), r.width());
    for (size_t i = 0; i < lines.size(); i++) {
        // whole lines only; the first line is drawn even when the panel is lower than the font
        if (i > 0 && y + sf->getHeight() > rc.bottom)
            break;
        lString32 line = fitText(sf, lines[i], r.width());
        sf->DrawTextString(&buf, r.left, y, line.c_str(), line.length(), U'?', NULL, false, 0);
        y += step;
    }
}

void PbFontPick::drawPicture(LVDrawBuf & buf, const lvRect & rc, int id)
{
    const int index = id - PB_FONTPICK_CMD_VALUE;
    if (index < 0 || index >= (int)_values.size() || rc.isEmpty())
        return;
    const int inset = rc.height() / 6;
    const lUInt32 color = (lUInt32)strtoul(UnicodeToUtf8(_values[index]).c_str() + 1, NULL, 16);
    buf.FillRect(rc.left, rc.top + inset, rc.right, rc.bottom - inset, listColor(color));
}

lString32 PbFontPick::colorLabel(CRPropRef props)
{
    const lUInt32 color = props->getColorDef(PROP_FONT_COLOR, 0x000000) & 0xFFFFFF;
    const TextColor * list = NULL;
    const int count = textColors(list);
    for (int i = 0; i < count; i++)
        if (list[i].color == color)
            return lString32(list[i].label);
    return colorText(color);
}

void PbFontPick::close(CRGUIWindowManager * wm)
{
    _sample.clear();
    _menu = NULL;
    // opened from the settings menu: back to that menu, at its item
    if (_fromSettings) {
        _fromSettings = false;
        wm->postCommand(MCMD_SETTINGS, _settingsItem);
    }
}

bool PbFontPick::onCommand(CRGUIWindowManager * wm, int command, int params)
{
    (void)params;
    if (_values.empty())
        return true;
    if (command >= PB_FONTPICK_CMD_VALUE) {
        setTried(command - PB_FONTPICK_CMD_VALUE);
        show(wm);
        return true;
    }
    switch (command) {
    case PB_FONTPICK_CMD_CLOSE:
        // Leaving the list sets the value chosen in it, as leaving the settings menu applies
        // what was changed there: no button to press. The value of the book, tapped again
        // before leaving, leaves the book as it is.
        if (_tried != _current) {
            const char * name = _kind == FACE ? PROP_FONT_FACE : _kind == SIZE ? PROP_FONT_SIZE
                              : _kind == COLOR ? PROP_FONT_COLOR : PROP_FONT_BASE_WEIGHT;
            CRLog::info("Font choice %d: \"%s\" applied", (int)_kind, UnicodeToUtf8(_values[_tried]).c_str());
            // opened from the settings menu: that menu comes back now and saves the settings
            // when it is closed; one write of the file instead of two (up to 0.2 s each)
            main_win->applySetting(name, _values[_tried], !_fromSettings);
        }
        close(wm);
        return true;
    case PB_FONTPICK_CMD_PREV:
        if (_screen > 0)
            _screen--;
        show(wm);
        return true;
    case PB_FONTPICK_CMD_NEXT:
        _screen++;
        show(wm);
        return true;
    default:
        // the screen again: a tap on the sample or on an empty row
        show(wm);
        return true;
    }
}
