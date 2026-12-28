#pragma once

// How far the mouse may move between the two presses of a double click, in pixels. The mouse is seldom quite still.
const float c_pixelsInDoubleClick = 6.0f;

// Whether the mouse is too far from where the left button was pressed for the next press to be the second one of a double click
inline bool IsAwayFromClick(float dx, float dy)
{
    return dx > c_pixelsInDoubleClick || dx < -c_pixelsInDoubleClick || dy > c_pixelsInDoubleClick || dy < -c_pixelsInDoubleClick;
}
