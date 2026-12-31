/*
 * Contents of the book as a plain touch list: the "old" contents mode of CoolReader on PocketBook.
 * It replaces the firmware contents window (OpenContents), which crashes on firmware 6.11.
 * Works with every skin: the screens are the touch lists of opdsmenu.h.
 */
#ifndef PB_TOCLIST_H_INCLUDED
#define PB_TOCLIST_H_INCLUDED

#include <crgui.h>
#include <inkview.h>
#include <vector>
#include "pb_toctree.h"

// Command ids of the list screens: below the OPDS commands (70000), above the PocketBook ones.
// A chapter row posts PB_TOC_SAFE_CMD_RANGE + page, as the new touch contents does.
enum PbTocListCommands {
    PB_TOC_LIST_CMD_FIRST = 65000,
    PB_TOC_LIST_CMD_CLOSE = PB_TOC_LIST_CMD_FIRST,
    PB_TOC_LIST_CMD_PREV,
    PB_TOC_LIST_CMD_NEXT,
    PB_TOC_LIST_CMD_FILLER, // empty row: the same screen again
    PB_TOC_LIST_CMD_TOGGLE, // the mark of a branch: opens or closes the entry given as the parameter
    // The search of a chapter by a part of its name (the row "Find a chapter" of both contents
    // windows, in a contents of more than PB_TOC_FIND_FROM entries): the keyboard, what it gave
    // (the parameter is 1 when a text was typed), and back to the whole contents. After an idea
    // of Dmitrij Derjugin's PocketBook fork (dderugin/pocketbook-coolreader, commit 52908e38).
    PB_TOC_LIST_CMD_FIND,
    PB_TOC_LIST_CMD_FIND_APPLY,
    PB_TOC_LIST_CMD_FIND_ALL,
    PB_TOC_LIST_CMD_LAST = 65009
};

class PbTocList
{
public:
    static PbTocList & instance();
    static bool isTocListCommand(int command)
    {
        return command >= PB_TOC_LIST_CMD_FIRST && command <= PB_TOC_LIST_CMD_LAST;
    }
    /// shows the contents on the screen with the chapter of the current page (1-based)
    void open(CRGUIWindowManager * wm, const tocentry * toc, int length, int currentPage);
    /// The contents kept without a list shown: the touch contents window shows them itself, and
    /// its row "Find a chapter" gives the chapters found as this list.
    /// touch: the contents are shown by the touch contents window; the chapters found are then
    /// shown by that window too, in its font and with its look (the owner: the plain list of the
    /// chapters found was another, smaller contents).
    void keep(const tocentry * toc, int length, int currentPage, bool touch = false);
    /// handles PB_TOC_LIST_CMD_FIRST..PB_TOC_LIST_CMD_LAST; true when consumed
    bool onCommand(CRGUIWindowManager * wm, int command, int params);
private:
    struct Entry {
        int level;
        int page;
        int position;
        lString32 text;
    };
    bool _touch;        // the contents are those of the touch contents window
    int _currentPage;   // the page read, as it was given
    /// the touch contents window again: the chapters found, or the whole contents
    void showTouch(bool found);
    std::vector<Entry> _entries;
    PbTocTree _tree;
    std::vector<int> _rows;  // the entries seen
    int _current;  // entry of the current page
    bool _toggled;  // a branch was opened or closed: the same screen again
    int _screen;
    int _perScreen;
    lString32 _filter;  // the part of a name looked for, lower case; empty: the whole contents
    PbTocList() : _touch(false), _currentPage(0), _current(0), _toggled(false), _screen(0), _perScreen(1) {}
    void findRows();
    void show(CRGUIWindowManager * wm);
};

#endif // PB_TOCLIST_H_INCLUDED
