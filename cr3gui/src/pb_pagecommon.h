/*
 * Scale and leafing of the picture mode: one for every PDF and DjVu file (pb_pageview.h).
 *
 * They were kept for each file, and the settings group "PDF and DjVu" held what a file opened for
 * the first time started with. A tester set "As a ribbon" in the settings while the list of the
 * file said "By frames", the pages went by frames, and it took long to see why. The owner: one
 * leafing and one scale for all files. The list of a file and the settings group show and change
 * the same two values (PROP_POCKETBOOK_PAGES_SCALE, PROP_POCKETBOOK_PAGES_LEAFING).
 *
 * What stays with a file is its own frame (a point of the page, a zoom and a turn set by the
 * reader): a file whose reader has chosen it is shown with it whatever the common scale is, until
 * a scale is chosen in the list of the file or in the settings.
 *
 * No window and no engine here: the rules are checked on a PC.
 */
#ifndef PB_PAGECOMMON_H_INCLUDED
#define PB_PAGECOMMON_H_INCLUDED

#include "pb_pagedoc.h"
#include <math.h>
#include <vector>

/// The common scale as the settings may hold it: a scale of the list, never the own frame.
inline int pbPageCommonScale(int value)
{
    return value < 0 || value >= PB_PAGE_SCALE_COUNT || value == PB_PAGE_SCALE_OWN ? PB_PAGE_SCALE_AUTO : value;
}

/// The common leafing as the settings may hold it.
inline int pbPageCommonLeafing(int value)
{
    return value == PB_PAGE_LEAF_FRAMES || value == PB_PAGE_LEAF_RIBBON ? value : PB_PAGE_LEAF_PAGE;
}

/// The scale a file is opened with. kept: the scale its state names (-1 for none); ownSet: the
/// reader has set a frame for the file; common: the scale of the settings.
inline int pbPageScaleOfFile(int kept, bool ownSet, int common)
{
    return kept == PB_PAGE_SCALE_OWN && ownSet ? PB_PAGE_SCALE_OWN : pbPageCommonScale(common);
}

/// The scale of the open file when the settings may have been changed. shown: its scale now;
/// before: the scale of the settings as the window saw it last; now: as it is. The own frame of
/// the file stays until the scale of the settings is changed.
inline int pbPageScaleAfterSettings(int shown, int before, int now)
{
    now = pbPageCommonScale(now);
    return shown == PB_PAGE_SCALE_OWN && now == pbPageCommonScale(before) ? shown : now;
}

/// True when the place inside a page kept with a file (a frame, a row of the ribbon) is good for
/// the scale and the leafing the file is shown with: it was counted with the same ones.
inline bool pbPageFrameKept(int keptScale, int keptLeafing, int scale, int leafing)
{
    return keptScale == scale && keptLeafing == leafing;
}

/// The frame of a page after the page part of the window got another size: frame of the
/// frames frames of the page before, now that it has newFrames. The frame whose share of the
/// page holds the middle of the one read (the same frame when the count is the same).
inline int pbPageFrameAfterResize(int frame, int frames, int newFrames)
{
    if (frame <= 0 || frames < 1 || newFrames < 1)
        return 0;
    if (frame >= frames)
        frame = frames - 1;
    const int now = (2 * frame + 1) * newFrames / (2 * frames);
    return now >= newFrames ? newFrames - 1 : now;
}

// The own frame of a file: one for all pages, or one for the odd and one for the even pages (a scan whose
// margins are not alike on them). Both are always kept; one for all pages is two frames alike, so the
// state of a file needs no word on it. [0] is of the pages 1, 3, 5... of the file.

/// The frames and the turns as a state holds them. A file whose reader had set one of the two has it for
/// all pages: the other one was kept as "not set", and its pages were shown by the common scale.
inline void pbPageFramesRead(PbPageOwnFrame own[2], float angle[2])
{
    for (int i = 0; i < 2; i++)
        if (own[i].set && !own[i ^ 1].set) {
            own[i ^ 1] = own[i];
            angle[i ^ 1] = angle[i];
        }
}

/// One frame for all pages. Compared as the state keeps them (saveState writes two and five digits).
inline bool pbPageFramesAlike(const PbPageOwnFrame own[2], const float angle[2])
{
    const float dx = own[0].cx - own[1].cx, dy = own[0].cy - own[1].cy, dz = own[0].zoom - own[1].zoom,
                da = angle[0] - angle[1];
    return dx * dx < 0.0004f && dy * dy < 0.0004f && dz * dz < 1e-9f && da * da < 0.0004f;
}

/// The page to show while the frame of the pages of a parity is set: the page read when it is one of
/// them, else the next one, at the end of the file the one before; -1 when the file has none.
inline int pbPageOfParity(int page, int parity, int count)
{
    if ((page & 1) == parity)
        return page;
    return page + 1 < count ? page + 1 : page > 0 ? page - 1 : -1;
}

/// The row of the screen where the screen before ended, after a turn forward inside a page: frame of the
/// frames of the page ("by frames"), a window of height pixels; 0 when the frame continues nothing.
/// The frames go left to right, then down: what is above belongs to the row of frames before.
inline int pbPageRowSeen(const std::vector<PbPageView> & frames, int frame, int height)
{
    if (frame <= 0 || frame >= (int)frames.size())
        return 0;
    const float a = frames[frame].angle * 3.14159265f / 180.0f, c = cosf(a), s = sinf(a), zoom = frames[frame].zoom;
    const float y = frames[frame].cx * s + frames[frame].cy * c;
    for (int g = frame - 1; g >= 0; g--) {
        const float before = frames[g].cx * s + frames[g].cy * c;
        const float moved = (y - before) * zoom;
        if (moved > 1.0f)
            return moved < height ? height - (int)(moved + 0.5f) : 0;
    }
    return 0;
}

// The zoom of the pages while a file is open: a factor over the scale chosen for them. It changes neither that
// scale, which is one for every file, nor the frame the reader has set for the odd and the even pages.
// Under 1 the page is smaller than the screen: air around it, and more of its height where it is as wide as the screen.
#define PB_PAGE_ZOOM_MIN 0.5f
#define PB_PAGE_ZOOM_MAX 5.0f

/// The next step from this zoom: dir 1 larger, -1 smaller.
inline float pbPageZoomStep(float zoom, int dir)
{
    static const float steps[] = { PB_PAGE_ZOOM_MIN, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.25f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, PB_PAGE_ZOOM_MAX };
    const int count = sizeof(steps) / sizeof(steps[0]);
    if (dir > 0) {
        for (int i = 0; i < count; i++)
            if (steps[i] > zoom * 1.02f)
                return steps[i];
        return PB_PAGE_ZOOM_MAX;
    }
    for (int i = count - 1; i >= 0; i--)
        if (steps[i] < zoom * 0.98f)
            return steps[i];
    return PB_PAGE_ZOOM_MIN;
}

/// The frame whose middle is nearest to a point of the page.
inline int pbPageFrameNearest(const std::vector<PbPageView> & frames, float cx, float cy)
{
    int best = 0;
    float least = 0;
    for (size_t i = 0; i < frames.size(); i++) {
        const float dx = frames[i].cx - cx, dy = frames[i].cy - cy, d = dx * dx + dy * dy;
        if (i == 0 || d < least) {
            least = d;
            best = (int)i;
        }
    }
    return best;
}

#endif // PB_PAGECOMMON_H_INCLUDED
