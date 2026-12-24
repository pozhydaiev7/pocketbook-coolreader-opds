#ifndef BOOKNOTES_H
#define BOOKNOTES_H

#include "../include/lvtinydom.h"

/// Finds the notes of a parsed book by the links to them and marks them for the bottom of the page
/// (attributes NoteBody and NotePart, see booknotes.cpp). Returns the number of the notes; the styles
/// are to be made anew then (forceReinitStyles).
int markNotesOfBook( ldomDocument * doc );

#endif // BOOKNOTES_H
