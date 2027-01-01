/*
 * A footnote over the page: its text in a window at the bottom of the screen, with a cross and "Go to".
 *
 * A tester: a long footnote does not fit at the bottom of the page, and a jump to the end of the book loses the
 * place. The window opens for links that lead to a note and for no others (pbNoteOf); every other link goes
 * where it did.
 */
#ifndef PB_NOTES_H_INCLUDED
#define PB_NOTES_H_INCLUDED

#include "viewdlg.h"

// Footnotes over the page (page settings): by a tap on the mark of a note, by a long tap only, or never
#define PROP_POCKETBOOK_NOTES_WINDOW "cr3.pocketbook.notes.window"
#define PB_NOTES_OFF 0
#define PB_NOTES_TAP 1
#define PB_NOTES_LONG_TAP 2

struct PbNote {
    lString32 link;     ///< "#id", as the book has it
    lString32 mark;     ///< what the link says: "1", "[3]", "*"
    lString8 body;      ///< the paragraphs of the note, FB2
};

/// True when the link leads to a note of the book, with its text.
bool pbNoteOf(LVDocView * view, ldomXRange * link, PbNote & note);
/// The note whose mark is under the finger, or not further from it than `reach` pixels; false when the nearest
/// link there is another one.
bool pbNoteAt(LVDocView * view, const lvPoint & pt, int reach, PbNote & note);

class PbNoteWindow : public CRViewDialog
{
public:
    static void open(CRGUIWindowManager * wm, LVDocView * book, const PbNote & note);

    virtual bool isPanel() { return true; }     // the page beside it is pale (CRGUIWindowManager::panelShown)
    virtual void setRect(const lvRect & rc);
    virtual void reconfigure(int flags);
    virtual bool onCommand(int command, int params = 0);
    virtual bool onTouch(int x, int y, CRGUITouchEventType evType);
    virtual bool placeOf(const lString32 & name, lvRect & rc, lString32 & names);
protected:
    virtual void draw();
    virtual bool darkAtNight() { return true; }
    virtual int scrollPages() { return 1; }     // (its bar is its own)
private:
    PbNote _note;
    int _head, _bar, _frame;    // the heights of the title and of the bar that turns the pages, the line around
    lvRect _goRc, _crossRc;
    lvPoint _down;
    bool _started;

    PbNoteWindow(CRGUIWindowManager * wm, LVDocView * book, const PbNote & note);
    void layout();
    bool turn(int delta);
    void close();
    void go();
};

/// To the place the link leads to, with the panel of the links that leads back (cr3pocketbook.cpp).
void pbFollowLink(const lString32 & link);

#endif // PB_NOTES_H_INCLUDED
