/*
 * The battery of the status line and of the titles, in the line pictures of the program (pb_linepic.h):
 * four thin bars in an outline, a sign when it is nearly empty, a flash while it is charged, and the
 * outline alone for the number (the setting of the percents). Drawn in the size it is shown in.
 */
#ifndef PB_BATTERYPIC_H_INCLUDED
#define PB_BATTERYPIC_H_INCLUDED

#include <lvimg.h>
#include <list>
#include "pb_linepic.h"

#define PIC_BATTERY "M4 6.9 L17.6 6.9 Q20.6 6.9 20.6 9.9 L20.6 14.1 Q20.6 17.1 17.6 17.1 L4 17.1 Q1 17.1 1 14.1 L1 9.9 Q1 6.9 4 6.9 M22.8 10.6 L22.8 13.4"
#define PIC_BATTERY_BAR1 " M4.8 9.9 L4.8 14.1"
#define PIC_BATTERY_BAR2 PIC_BATTERY_BAR1 " M8.8 9.9 L8.8 14.1"
#define PIC_BATTERY_BAR3 PIC_BATTERY_BAR2 " M12.8 9.9 L12.8 14.1"
#define PIC_BATTERY_BAR4 PIC_BATTERY_BAR3 " M16.8 9.9 L16.8 14.1"
#define PIC_BATTERY_LOW " M10.8 9.4 L10.8 12.2 M10.8 14.6 L10.85 14.6"
#define PIC_BATTERY_FLASH_RIGHT " M17.8 9.4 L15.6 12.3 L18.4 11.7 L16.2 14.6"
#define PIC_BATTERY_FLASH " M11.9 8.8 L9 12.4 L12.6 11.6 L9.7 15.2"

/// The outline with what stands in it ("" for nothing), width x height pixels: the lines black, white inside of
/// the outline, nothing beside it. What is inside has lines a pixel thicker: as thin as the outline the bars were
/// lost on the screen of a reader (the owner).
inline LVImageSourceRef pbBatteryPicture(const char * inside, int width, int height)
{
    // the rows of an XPM picture; it keeps the pointers it is given
    static std::list<std::vector<std::string> > kept;
    static std::list<std::vector<const char *> > lists;
    const float stroke = width / 27.0f < 1.4f ? 1.4f : width / 27.0f;
    std::vector<unsigned char> cover = picCover(PIC_BATTERY, width, stroke);
    const std::vector<unsigned char> & inner = picCover(inside, width, stroke + 1);
    for (size_t i = 0; i < cover.size(); i++)
        if (inner[i] > cover[i])
            cover[i] = inner[i];
    kept.push_back(std::vector<std::string>());
    std::vector<std::string> & rows = kept.back();
    char line[64];
    snprintf(line, sizeof(line), "%d %d 17 1", width, height);
    rows.push_back(line);
    rows.push_back("  c None");
    for (int level = 0; level < 16; level++) {
        const int v = 255 - level * 17;
        snprintf(line, sizeof(line), "%c c #%02X%02X%02X", 'a' + level, v, v, v);
        rows.push_back(line);
    }
    const int skip = (width - height) / 2;
    for (int y = 0; y < height; y++) {
        std::string row(width, ' ');
        // the inside is between the first and the last line of the outline (the pole at the right is a line
        // of its own)
        const unsigned char * from = &cover[(size_t)(y + skip) * width];
        int first = -1, last = -1;
        const int body = width * 215 / 240;
        for (int x = 0; x < body; x++)
            if (from[x] > 16) {
                if (first < 0)
                    first = x;
                last = x;
            }
        for (int x = 0; x < width; x++) {
            const int level = from[x] >> 4;
            if (level > 0 || (x > first && x < last && first >= 0))
                row[x] = (char)('a' + level);
        }
        rows.push_back(row);
    }
    lists.push_back(std::vector<const char *>());
    for (size_t i = 0; i < rows.size(); i++)
        lists.back().push_back(rows[i].c_str());
    return LVCreateXPMImageSource(&lists.back()[0]);
}

#endif
