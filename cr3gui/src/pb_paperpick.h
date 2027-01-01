/*
 * The choice of the background of the pages (pb_paper.h): a list of the pictures with a small piece of each, and under it a
 * sentence on the picture tapped, in the font of the book. The way of pb_fontpick.h: a tap tries a picture, leaving the list
 * sets it. Between them is the scale of the strength, 0 to 10.
 *
 * Opened by "Page background" of the display settings (PB_CMD_PAPER).
 */
#ifndef PB_PAPERPICK_H
#define PB_PAPERPICK_H

#include <crgui.h>
#include <map>
#include <string>
#include <vector>
#include "opdsmenu.h"
#include "pb_paper.h"

// Command ids posted by the screen: between the sync of the position (65200..65219) and the update (66000). Not from 90000 on:
// those are the pages of the contents (PB_TOC_SAFE_CMD_RANGE), and a chapter tapped came here.
enum PbPaperPickCommands {
    PB_PAPERPICK_CMD_FIRST = 65300,
    PB_PAPERPICK_CMD_MENU = PB_PAPERPICK_CMD_FIRST, // the screen again
    PB_PAPERPICK_CMD_CLOSE,                         // leaves the list and sets what was chosen
    PB_PAPERPICK_CMD_PREV,
    PB_PAPERPICK_CMD_NEXT,
    PB_PAPERPICK_CMD_STRENGTH,                      // params: the number of the scale
    PB_PAPERPICK_CMD_STRENGTH_NEXT,
    PB_PAPERPICK_CMD_VALUE = 65310, // + index of the picture, 0: none
    PB_PAPERPICK_CMD_LAST = 65999
};

class PbPaperPick : public opdsui::OpdsPanel
{
public:
    static PbPaperPick & instance();
    static bool isPaperPickCommand(int command) { return command >= PB_PAPERPICK_CMD_FIRST && command <= PB_PAPERPICK_CMD_LAST; }

    /// settingsItem: the item of the settings menu the list was opened by, 0: not from there
    void open(CRGUIWindowManager * wm, int settingsItem);
    bool onCommand(CRGUIWindowManager * wm, int command, int params);

    /// the sample
    virtual void drawPanel(LVDrawBuf & buf, const lvRect & rc, lUInt32 textColor);
    /// the piece of a picture in its row
    virtual void drawPicture(LVDrawBuf & buf, const lvRect & rc, int id);

private:
    /// the scale of the strength
    struct Scale : public opdsui::OpdsPanel
    {
        Scale() : item(NULL) { }
        opdsui::OpdsItem * item;
        virtual void drawPanel(LVDrawBuf & buf, const lvRect & rc, lUInt32 textColor);
    };
    Scale _scale;

    PbPaperPick() : _settingsItem(0), _current(0), _tried(0), _strength(0), _strengthWas(0), _screen(-1), _perScreen(0), _menu(NULL), _refused(false), _comps(1) {}
    void show(CRGUIWindowManager * wm);
    void close(CRGUIWindowManager * wm);

    int _settingsItem;
    std::vector<std::string> _files; // [0] is empty: no picture
    int _current, _tried;            // the picture of the book, that of the sample
    int _strength, _strengthWas;
    int _screen, _perScreen;
    opdsui::OpdsMenu * _menu;
    PbPaperSheet _sheet;                         // that of the sample, and what it was made of
    std::string _sheetOf;
    bool _refused;                               // the picture tapped last cannot be chosen: the sample tells it
    int _comps;                                  // 1 on a gray screen, 3 on one with colours
    std::map<std::string, bool> _usable;         // by the file: it has a sketch
    void makeSketches(CRGUIWindowManager * wm, int first, int last);
    std::map<std::string, PbPaperSheet> _pieces; // by the file, for the mode of now
};

#endif // PB_PAPERPICK_H
