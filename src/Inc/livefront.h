#ifndef _LIVEFRONT_H_
#define _LIVEFRONT_H_

#include "shipviews.h"

constexpr bool c_bLiveFront = true;

inline bool RaiseLiveShip(bool looking, int view, bool ready, const ViewArea& picture, bool on = c_bLiveFront)
{
    return on && looking && view == shipViewWindow && ready && !picture.IsEmpty();
}

inline bool LiveShipPress(const ViewArea& picture, float x, float y, bool raised, bool pointer, bool on = c_bLiveFront)
{
    return on && raised && pointer && x >= picture.left && x < picture.right
        && y >= picture.top && y < picture.bottom;
}

#endif
