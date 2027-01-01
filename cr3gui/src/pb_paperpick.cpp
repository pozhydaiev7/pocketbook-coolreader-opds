/*
 * The choice of the background of the pages. See pb_paperpick.h.
 */
#include "pb_paperpick.h"

#include <crengine.h>
#include <cri18n.h>
#include <algorithm>

#include "cr3pocketbook.h"
#include "inkview.h"
#include "mainwnd.h"
#include "settings.h"
#include "pb_busy.h"
#include "pb_linepic.h"
#include "pb_uitext.h"

extern V3DocViewWin * main_win;

using namespace opdsui;

PbPaperPick & PbPaperPick::instance()
{
    static PbPaperPick pick;
    return pick;
}

void PbPaperPick::open(CRGUIWindowManager * wm, int settingsItem)
{
    _settingsItem = settingsItem;
    CRPropRef props = main_win->getProps();
    const lString8 file = UnicodeToUtf8(props->getStringDef(PROP_BACKGROUND_IMAGE, ""));
    std::vector<std::string> files;
    pbPaperFiles(files);
    _files.assign(1, std::string());
    _files.insert(_files.end(), files.begin(), files.end());
    _current = 0;
    for (size_t i = 1; i < _files.size(); i++)
        if (_files[i] == file.c_str())
            _current = (int)i;
    _tried = _current;
    _strength = _strengthWas = props->getIntDef(PROP_POCKETBOOK_PAPER_STRENGTH, PB_PAPER_STRENGTH_USUAL);
    _screen = -1;
    _perScreen = 0;
    _pieces.clear();
    _sheetOf.clear();
    _usable.clear();
    _refused = false;
    _comps = wm->getScreen()->getCanvas()->GetBitsPerPixel() == 32 ? 3 : 1;
    pbPaperForget(files);
    CRLog::info("Page background: %d pictures, the book has \"%s\", strength %d", (int)files.size(), file.c_str(), _strength);
    show(wm);
}

// The sketches of the rows that will be shown, made before the list is drawn: a large picture of the reader takes some seconds the
// first time, with the sign of a long work.
void PbPaperPick::makeSketches(CRGUIWindowManager * wm, int first, int last)
{
    const int w = wm->getScreen()->getWidth(), h = wm->getScreen()->getHeight();
    bool shown = false;
    for (int i = std::max(1, first); i < last && i < (int)_files.size(); i++) {
        if (_usable.find(_files[i]) != _usable.end())
            continue;
        if (!pbPaperSketchReady(_files[i], _comps) && !shown) {
            shown = true;
            pbBusyShow();
        }
        _usable[_files[i]] = pbPaperSketch(_files[i], std::min(w, h), std::max(w, h), _comps);
    }
    // (the next drawing of the windows takes the sign off)
}

void PbPaperPick::show(CRGUIWindowManager * wm)
{
    lvRect rc = wm->getScreen()->getRect();
    OpdsMenu * menu = new OpdsMenu(wm, tr("Page background"), rc, true);
    menu->setPanel(false);  // a screen of the settings
    const int rows = menu->setupRows(true);
    _menu = menu;
    // the rows of the screen: the pictures, the strength, the sample (three rows, fewer on a small screen)
    const int count = (int)_files.size();
    int panelRows = rows >= 9 ? 3 : 2;
    OpdsCut cut = menu->cut(count, _screen, panelRows + 1, 0, _tried);
    if (cut.perScreen < 2 && panelRows > 1) {
        panelRows--;
        cut = menu->cut(count, _screen, panelRows + 1, 0, _tried);
    }
    // another number of pictures on a screen: the screen with the one of the sample again
    if (cut.perScreen != _perScreen) {
        _perScreen = cut.perScreen;
        cut = menu->cut(count, -1, panelRows + 1, 0, _tried);
    }
    _screen = cut.screen;
    makeSketches(wm, cut.first, cut.first + cut.perScreen);
    menu->setCloseCommand(PB_PAPERPICK_CMD_CLOSE);
    menu->setPageCommands(PB_PAPERPICK_CMD_PREV, PB_PAPERPICK_CMD_NEXT);
    for (int i = cut.first; i < cut.first + cut.perScreen; i++) {
        if (i >= count) {
            // the last screen is filled up, so that the sample keeps its place
            menu->addItem(new OpdsItem(menu, PB_PAPERPICK_CMD_MENU, lString32::empty_str, lString32::empty_str, OpdsItem::TEXT));
            continue;
        }
        OpdsItem * item = new OpdsItem(menu, PB_PAPERPICK_CMD_VALUE + i, pbPaperLabel(Utf8ToUnicode(_files[i].c_str())),
                                       lString32::empty_str);
        item->mark = i == _tried;
        item->picture = this;
        if (i == _current)
            item->aside = tr("in the book");
        else if (i > 0 && !_usable[_files[i]])
            item->aside = tr("unsuitable");
        menu->addItem(item);
    }
    // the scale: a tap on a number sets it, a key goes to the next one
    _scale.item = new OpdsItem(menu, PB_PAPERPICK_CMD_STRENGTH_NEXT, lString32::empty_str, lString32::empty_str);
    _scale.item->panel = &_scale;
    _scale.item->panelRows = 1;
    _scale.item->toggleCommand = PB_PAPERPICK_CMD_STRENGTH;
    _scale.item->toggleSteps = PB_PAPER_STRENGTH_MAX + 1;
    menu->addItem(_scale.item);
    for (int n = 0; n < panelRows; n++) {
        OpdsItem * item = new OpdsItem(menu, PB_PAPERPICK_CMD_MENU, lString32::empty_str, lString32::empty_str, OpdsItem::TEXT);
        if (n == panelRows - 1) {
            item->panel = this;
            item->panelRows = panelRows;
        }
        menu->addItem(item);
    }
    menu->keepRow();
    activate(wm, menu);
}

// The piece of the list tells one picture from another: it has the full strength and no doubled pixels, so that
// more of the picture is in it (the owner: the small pale squares showed nothing). What the page will look like is in the
// sample.
// The list is drawn as by day and inverted whole at night, so the picture goes under what is drawn black on white; the one
// of the night is made for that (PbPaperSheet).
void PbPaperPick::drawPicture(LVDrawBuf & buf, const lvRect & rc, int id)
{
    const int index = id - PB_PAPERPICK_CMD_VALUE;
    if (index < 0 || index >= (int)_files.size() || rc.isEmpty())
        return;
    buf.FillRect(rc, 0xFFFFFF);
    const int w = main_win->getWindowManager()->getScreen()->getWidth(), h = main_win->getWindowManager()->getScreen()->getHeight();
    if (index > 0) {
        std::map<std::string, PbPaperSheet>::iterator it = _pieces.find(_files[index]);
        if (it == _pieces.end()) {
            it = _pieces.insert(std::make_pair(_files[index], PbPaperSheet())).first;
            it->second.makeSketch(_files[index], rc.width(), rc.height(), std::min(w, h), std::max(w, h), pbNightMode(), _comps);
        }
        it->second.apply(buf, rc, false);
    }
    picFrame(buf, rc, 0, std::max(1, rc.height() / 40), 0x000000, 0xFFFFFF);
}

void PbPaperPick::Scale::drawPanel(LVDrawBuf & buf, const lvRect & rc, lUInt32 textColor)
{
    PbPaperPick & pick = instance();
    if (pick._menu == NULL || item == NULL)
        return;
    LVFontRef font = pick._menu->subFont;
    const int line = std::max(1, font->getHeight() / 16), pad = font->getHeight() / 2;
    buf.SetTextColor(OPDSUI_LABEL_COLOR);
    const lString32 name = fitText(font, tr("Strength of the background"), rc.width() - 2 * pad);
    font->DrawTextString(&buf, rc.left + pad, rc.top + 3 * line, name.c_str(), name.length(), U'?', NULL, false, 0);
    buf.SetTextColor(textColor);
    const int top = rc.top + 3 * line + font->getHeight(), steps = item->toggleSteps;
    // (the whole height of the row is the place for the finger)
    item->toggleRect = lvRect(rc.left + pad, rc.top, rc.right - pad, rc.bottom);
    for (int i = 0; i < steps; i++) {
        const lvRect cell(item->toggleRect.left + item->toggleRect.width() * i / steps, top,
                          item->toggleRect.left + item->toggleRect.width() * (i + 1) / steps, rc.bottom - 2 * line);
        const lString32 number = lString32::itoa(i);
        if (i == pick._strength)
            picFrame(buf, cell, picRadius(cell.height()), std::max(2, font->getHeight() / 14), 0x000000, 0xFFFFFF);
        font->DrawTextString(&buf, cell.left + (cell.width() - textWidth(font, number)) / 2,
                             cell.top + (cell.height() - font->getHeight()) / 2, number.c_str(), number.length(), U'?', NULL, false, 0);
    }
}

// A sentence in the font of the book on the picture chosen, as many whole lines as the panel holds.
void PbPaperPick::drawPanel(LVDrawBuf & buf, const lvRect & rc, lUInt32 textColor)
{
    if (_menu == NULL || _tried < 0 || _tried >= (int)_files.size())
        return;
    LVFontRef cf = _menu->subFont;
    LVDocView * view = main_win->getDocView();
    CRPropRef props = main_win->getProps();
    LVFontRef sf = fontMan->GetFont(view->getFontSize(), props->getIntDef(PROP_FONT_BASE_WEIGHT, 400), false, css_ff_serif,
                                    UnicodeToUtf8(props->getStringDef(PROP_FONT_FACE, "Arial")));
    if (cf.isNull() || sf.isNull())
        return;
    const int line = std::max(1, cf->getHeight() / 16), pad = cf->getHeight() / 2;
    lvRect sheet = rc;
    if (!_menu->rowsParted()) {
        buf.FillRect(rc.left, rc.top, rc.right, rc.top + line, textColor);
        sheet.top += line;
    }
    // the sheet of the whole page, of which the sample is the upper part: what is seen here is what the page will have
    char of[64];
    snprintf(of, sizeof(of), "|%d|%d", _strength, pbNightMode() ? 1 : 0);
    if (_sheetOf != _files[_tried] + of) {
        _sheetOf = _files[_tried] + of;
        _sheet.clear();
        if (_tried > 0 && _strength > 0)
            _sheet.make(_files[_tried], main_win->getWindowManager()->getScreen()->getWidth(),
                        main_win->getWindowManager()->getScreen()->getHeight(), get_screen_dpi(), _strength, pbNightMode(), _comps);
    }
    buf.SetTextColor(textColor);
    const lString32 text = _refused ? tr("This file cannot be a background: it is damaged, no picture, or hundreds of megapixels large.")
                               : tr("The quick brown fox jumps over the lazy dog. 0123456789");
    const int width = sheet.width() - 2 * pad;
    std::vector<lString32> lines = wrapText(sf, text, width, width);
    int y = sheet.top + pad / 2;
    for (size_t i = 0; i < lines.size(); i++) {
        if (i > 0 && y + sf->getHeight() > sheet.bottom)
            break;
        lString32 part = fitText(sf, lines[i], width);
        sf->DrawTextString(&buf, sheet.left + pad, y, part.c_str(), part.length(), U'?', NULL, false, 0);
        y += sf->getHeight();
    }
    if (!_refused)
        _sheet.apply(buf, sheet, false);
}

void PbPaperPick::close(CRGUIWindowManager * wm)
{
    _menu = NULL;
    _scale.item = NULL;
    _pieces.clear();
    _sheet.clear();
    _sheetOf.clear();
    if (_settingsItem != 0) {
        const int item = _settingsItem;
        _settingsItem = 0;
        wm->postCommand(MCMD_SETTINGS, item);
    }
}

bool PbPaperPick::onCommand(CRGUIWindowManager * wm, int command, int params)
{
    if (_files.empty())
        return true;
    if (command >= PB_PAPERPICK_CMD_VALUE) {
        const int index = command - PB_PAPERPICK_CMD_VALUE;
        _refused = false;
        if (index < (int)_files.size()) {
            // one that cannot be chosen: the sample tells why, the choice stays where it was
            if (index == 0 || _usable[_files[index]])
                _tried = index;
            else
                _refused = true;
        }
        show(wm);
        return true;
    }
    _refused = false;
    switch (command) {
    case PB_PAPERPICK_CMD_CLOSE: {
        const bool save = _settingsItem == 0;   // (the settings menu saves when it is closed)
        if (_tried != _current) {
            CRLog::info("Page background: \"%s\" chosen", _files[_tried].c_str());
            main_win->applySetting(PROP_BACKGROUND_IMAGE, Utf8ToUnicode(_files[_tried].c_str()), save);
        }
        if (_strength != _strengthWas)
            main_win->applySetting(PROP_POCKETBOOK_PAPER_STRENGTH, lString32::itoa(_strength), save);
        close(wm);
        return true;
    }
    case PB_PAPERPICK_CMD_STRENGTH:
    case PB_PAPERPICK_CMD_STRENGTH_NEXT:
        _strength = command == PB_PAPERPICK_CMD_STRENGTH ? params : _strength + 1;
        if (_strength < 0 || _strength > PB_PAPER_STRENGTH_MAX)
            _strength = 0;
        show(wm);
        return true;
    case PB_PAPERPICK_CMD_PREV:
        if (_screen > 0)
            _screen--;
        show(wm);
        return true;
    case PB_PAPERPICK_CMD_NEXT:
        _screen++;
        show(wm);
        return true;
    default:
        show(wm);
        return true;
    }
}
