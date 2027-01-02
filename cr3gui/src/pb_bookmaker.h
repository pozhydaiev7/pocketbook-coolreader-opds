/*
 * The book made of a PDF or a DjVu (pb_pdfbook.h) is made by a process of its own: this program started once more with
 * "--make-book", before anything of the firmware is touched (pbMakeBookMain).
 *
 * The program did the work itself. A DjVu of a thousand pages took ten minutes, in which no tap, no key and no Home was
 * answered; the owner's program was gone when he had pressed Home in the middle of it, and a tester told of the same. Now the
 * program goes on living: it shows the first page of the file, pale, with the sign of the work, how far it is, the time left
 * and a cross. To stop the work is to kill the process, which takes 10 to 15 ms on InkPad 4 whatever it is doing; when memory
 * runs out, it is the one that goes. Nothing works behind the back of the reader: it is stopped by the cross, by Home, by
 * another book and by the end of the program, and what it has written is thrown away.
 *
 * A file that is ready within three seconds is opened as ever, without the window.
 */
#ifndef PB_BOOKMAKER_H_INCLUDED
#define PB_BOOKMAKER_H_INCLUDED

#include <crengine.h>
#include <crgui.h>

#define PB_MAKE_BOOK_ARG "--make-book"
/// The process that makes a book: main() of the program when its first argument is PB_MAKE_BOOK_ARG.
int pbMakeBookMain(int argc, char ** argv);

enum PbBookJobState {
    PB_JOB_NONE = 0,    ///< no work on that file
    PB_JOB_WORKS,
    PB_JOB_MADE,        ///< the book is there, under its name and with its ".src"
    PB_JOB_FAILED
};

/// Starts the work on the document `file`, which the reader knows as `path`; one before it is stopped. False: no process.
bool pbBookJobStart(const lString32 & path, const lString8 & file, const lString8 & book, bool djvu);
/// Waits for its end for so long, with the sign of a long work on the screen.
PbBookJobState pbBookJobWait(int ms);
PbBookJobState pbBookJobState(const lString32 & path);
/// Stops the work and throws away what it has written. why: for the log.
void pbBookJobStop(const char * why);

/// Who waits for the book, and what becomes of it (cr3pocketbook.cpp, pb_pageview.cpp).
enum PbBookWaitKind {
    PB_WAIT_OPEN = 0,   ///< the file was opened: nothing else is open until the book is there
    PB_WAIT_PAGES       ///< asked for over the pages of the file, which stay open under the window
};
/// The window over the first page of the file (PB_WAIT_OPEN) or over its pages.
void pbBookWaitShow(CRGUIWindowManager * wm, const lString32 & path, PbBookWaitKind kind);
bool pbBookWaitShown();
/// The window goes and the work is stopped; nobody is told.
void pbBookWaitDrop(const char * why);
/// The program has left the screen, and is back: the work is stopped, and begun anew for a file that was being opened.
void pbBookWaitLeft();
void pbBookWaitBack();

// What the window tells when the waiting is over; the window is gone by then (but for the cross over a file being opened, where
// it stays on the screen until the program has left it).
/// the book is there, or none could be made (made = false)
void pbBookWaitDone(const lString32 & path, PbBookWaitKind kind, bool made);
/// the cross
void pbBookWaitCancelled(const lString32 & path, PbBookWaitKind kind);

#endif // PB_BOOKMAKER_H_INCLUDED
