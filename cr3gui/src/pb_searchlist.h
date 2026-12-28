// CoolReader for PocketBook: every place of a text in a book, for the list of the search.
//
// The search of the reader went from one place to the next and showed no more than that: where
// else the word stands, and how often, was not to be seen. The list shows the places with a piece
// of their text, the chapter and the page.
//
// After an idea of Dmitrij Derjugin's PocketBook fork (dderugin/pocketbook-coolreader, commit
// 4c052fe4); written anew: the places are taken in one pass of the engine over the whole book
// (ldomDocument::findText) instead of a pass for every page.
//
// Depends on the engine alone: the PC bench builds it without the reader.
#ifndef PB_SEARCHLIST_H
#define PB_SEARCHLIST_H

#include <lvdocview.h>
#include <vector>

/// The most places a list holds; a book may have thousands of a common word.
#define PB_SEARCHLIST_MAX 500

/// The commands of the list: it is left, a row of it is chosen (+ its number).
enum {
    PB_SEARCHLIST_CMD_CLOSE = 69000,
    PB_SEARCHLIST_CMD_ITEM = 69001,
    PB_SEARCHLIST_CMD_LAST = PB_SEARCHLIST_CMD_ITEM + PB_SEARCHLIST_MAX
};

struct PbFoundPlace {
    int page;           ///< from 0
    lString32 text;     ///< a piece of the paragraph around the place
    PbFoundPlace() : page(0) { }
};

/// The piece of a paragraph shown for a place: some words before the one found and more after it.
inline lString32 pbFoundExcerpt(const ldomWord & word)
{
    ldomNode * node = word.getNode();
    if (node == NULL || !node->isText())
        return lString32::empty_str;
    lString32 text = node->getText();
    const int length = text.length();
    int from = word.getStart() - 28, to = word.getEnd() + 90;
    if (from < 0)
        from = 0;
    if (to > length)
        to = length;
    // from the beginning of a word, to the end of one
    while (from > 0 && from < word.getStart() && text[from - 1] != ' ')
        from++;
    while (to < length && to > word.getEnd() && text[to] != ' ')
        to--;
    lString32 piece = text.substr(from, to - from);
    for (int i = 0; i < piece.length(); i++)
        if (piece[i] == '\n' || piece[i] == '\r' || piece[i] == '\t' || piece[i] == 0xA0)
            piece[i] = ' ';
    piece.trim();
    if (from > 0)
        piece = lString32(U"\x2026") + piece;
    if (to < length)
        piece = piece + U"\x2026";
    return piece;
}

/// All the places of the pattern in the book, in its order, the case of the letters aside, at
/// most PB_SEARCHLIST_MAX of them; more: the book has places beyond those.
inline void pbFindAllPlaces(LVDocView * view, const lString32 & pattern, std::vector<PbFoundPlace> & places, bool & more)
{
    places.clear();
    more = false;
    if (view == NULL || view->getDocument() == NULL || pattern.empty())
        return;
    LVArray<ldomWord> words;
    const int height = view->getDocument()->getFullHeight();
    if (!view->getDocument()->findText(pattern, true, false, 0, height, words, PB_SEARCHLIST_MAX + 1, height + 1))
        return;
    more = words.length() > PB_SEARCHLIST_MAX;
    const int count = more ? PB_SEARCHLIST_MAX : words.length();
    places.reserve(count);
    for (int i = 0; i < count; i++) {
        PbFoundPlace place;
        ldomXPointer start(words[i].getNode(), words[i].getStart());
        place.page = view->getBookmarkPage(start);
        if (place.page < 0)
            place.page = 0;
        place.text = pbFoundExcerpt(words[i]);
        places.push_back(place);
    }
}

#endif // PB_SEARCHLIST_H
