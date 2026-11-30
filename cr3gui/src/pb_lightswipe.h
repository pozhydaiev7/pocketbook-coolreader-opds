// The front light set by a vertical drag of a finger ("Front Light Swipes" of the control
// settings): what the drag means and the value it gives. The window of a book and the window of
// the pages of a PDF or a DjVu count it here, so that the gesture is the same in both; the device
// is asked and set in cr3pocketbook.cpp (pbFrontLightSwipe). No inkview here: tested on the PC.
#ifndef PB_LIGHTSWIPE_H
#define PB_LIGHTSWIPE_H

#define PB_LIGHT_SWIPE_OFF 0
// the place of the finger on the screen names the value
#define PB_LIGHT_SWIPE_FIXED 1
// the way of the finger changes the value the light has
#define PB_LIGHT_SWIPE_DYNAMIC 2

// the part of the height of the screen that is the whole range of the light
#define PB_LIGHT_SWIPE_USABLE_HEIGHT 0.6 /* 60% */

// True when the finger has gone further down or up than to a side since the start: the drag is
// one of the front light, not the beginning of a page turn.
inline bool pbLightSwipeVertical(int startX, int startY, int x, int y)
{
    const int dx = startX > x ? startX - x : x - startX;
    const int dy = startY > y ? startY - y : y - startY;
    return dx < dy;
}

// The value of the light, in percent, for the finger at y. The limits 0 and 100 are those of
// the one who sets the light: a value below or above them is given as counted.
//   fixed:   the usable part of the screen begins half of itself below the top; its upper end
//            is 100, its lower end 0;
//   dynamic: the way from startY (the place of the step before) is taken from the current
//            value, the usable part being the whole range: up is more light.
inline int pbLightSwipeValue(int mode, int current, int startY, int y, int screenHeight)
{
    const double usable = screenHeight * PB_LIGHT_SWIPE_USABLE_HEIGHT;
    if (usable <= 0)
        return current;
    if (mode == PB_LIGHT_SWIPE_FIXED)
        return (int)(100 - (100 * (y - usable / 2) / usable));
    if (mode == PB_LIGHT_SWIPE_DYNAMIC)
        return (int)(current - (100 * (y - startY) / usable));
    return current;
}

#endif
