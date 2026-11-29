/*
 * The color of the text read from the settings file, when it cannot be seen on the page.
 *
 * Up to 0.0.8.3-opds-alpha2 the inverse of the display wrote the color of the page (white) as the
 * color of the text into the settings (LVDocView::propsApply, toggleInvertDisplay), and with the
 * inverse off the text was white on a white page: the owner had an empty screen twice, the files
 * of the readers keep that color. The text gets the color that stands out on the page: black on a
 * light one, white on a dark one.
 *
 * No engine here: the rule is checked on a PC.
 */
#ifndef PB_TEXTCOLOR_H_INCLUDED
#define PB_TEXTCOLOR_H_INCLUDED

/// The color of the text for a page of the color back: text when it differs from back, otherwise
/// black on a light page and white on a dark one. Colors as 0xRRGGBB (a byte above is left out).
inline unsigned int pbReadableTextColor(unsigned int text, unsigned int back)
{
    text &= 0xFFFFFF;
    back &= 0xFFFFFF;
    if (text != back)
        return text;
    const unsigned int level = ((back >> 16) & 0xFF) + ((back >> 8) & 0xFF) + (back & 0xFF);
    return level >= 3 * 128 ? 0x000000 : 0xFFFFFF;
}

#endif // PB_TEXTCOLOR_H_INCLUDED
