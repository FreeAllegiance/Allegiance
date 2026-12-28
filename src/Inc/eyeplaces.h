#ifndef _EYEPLACES_H_
#define _EYEPLACES_H_

#include "flighteye.h"

inline FlightBox GetPictureEyeBox(int roomX, int roomY, int left, int top,
                                  int width, int height, bool on = c_bFlightEye)
{
    if (!on || roomX <= 0 || roomY <= 0 || width <= 0 || height <= 0)
        return {};

    // Only the distance from the middle shrinks with the picture.
    FlightBox eye = GetEyeBox(roomX, roomY, on);
    auto place = [width](int room, int size, int offset) {
        int start = room / 2 + int(offset * width / 1920.0 + 0.5) - size / 2;
        if (start < room / 2 + 4)
            start = room / 2 + 4;
        return start + size > room ? room - size : start;
    };
    eye.x = left + place(width, eye.width, 56);
    eye.y = top + place(height, eye.height, 44);
    return eye;
}

inline bool EyeHasCockpit(bool modernGauges, bool statusBar)
{
    return modernGauges || statusBar;
}

inline bool ShowEyeHere(bool inSpace, bool seen, bool arranging, bool on = c_bFlightEye)
{
    return ShowFlightEye(inSpace, seen || arranging, on);
}

#endif
