/*
 * The texts of the screens: a translation and a UTF-8 text as strings of the engine. One place for
 * all the screens: a text added to a string in another way (operator << of a char *) is not decoded
 * from UTF-8 (the "A" with a mark before the dot in the rows of the file manager of 0.0.9.0-alpha1).
 */
#ifndef PB_UITEXT_H_INCLUDED
#define PB_UITEXT_H_INCLUDED

#include <cri18n.h>
#include <lvstring.h>
#include <string>

inline lString32 tr(const char * s)
{
    return Utf8ToUnicode(lString8(_(s)));
}

inline lString32 u32(const std::string & s)
{
    return Utf8ToUnicode(lString8(s.c_str()));
}

#endif
