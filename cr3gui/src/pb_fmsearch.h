/*
 * The words a book is searched by in the file manager (pb_filemgr.cpp): every word typed must stand somewhere
 * in the title, the authors, the series or the name of the file, in any order and in any letter case. Only the
 * strings of the engine are used here, so the tests build it on a PC.
 */
#ifndef PB_FMSEARCH_H_INCLUDED
#define PB_FMSEARCH_H_INCLUDED

#include <lvstring.h>
#include <vector>

/// lower case, with the letters people type one for another made one: "yo" is "ye"; "_" of a file name is a space
inline lString32 pbSearchFold(const lString32 & text)
{
    lString32 s(text);
    s.lowercase();
    for (int i = 0; i < s.length(); i++) {
        if (s[i] == 0x0451)
            s[i] = 0x0435;
        else if (s[i] == '_' || s[i] == 0xA0)
            s[i] = ' ';
        else if (s[i] == 0x2019)
            s[i] = '\'';
    }
    return s;
}

class PbSearchWords
{
    std::vector<lString32> _words;
public:
    explicit PbSearchWords(const lString32 & query)
    {
        const lString32 s = pbSearchFold(query);
        for (int from = 0; from < s.length();) {
            int to = from;
            while (to < s.length() && s[to] != ' ')
                to++;
            if (to > from)
                _words.push_back(s.substr(from, to - from));
            from = to + 1;
        }
    }
    bool empty() const { return _words.empty(); }
    /// the texts of a book, joined by a line break: a word is never found across two of them
    bool match(const lString32 & texts) const
    {
        const lString32 s = pbSearchFold(texts);
        for (size_t i = 0; i < _words.size(); i++)
            if (s.pos(_words[i]) < 0)
                return false;
        return !_words.empty();
    }
};

#endif
