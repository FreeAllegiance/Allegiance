#ifndef _SMALLMOVE_H_
#define _SMALLMOVE_H_

#include "viewclick.h"
#include "sectorviews.h"

constexpr bool c_bSmallMove = true;
enum class SectorPress { Pass, Block, Take, Slide, Turn, Zoom };

inline SectorPress SectorDown(int view, const ViewArea& picture, float x, float y, int button, bool pointer, bool owns, bool busy, bool on = c_bSmallMove)
{
    if (!on || view != shipViewSwapped || !pointer || picture.IsEmpty()
        || x < picture.left || x >= picture.right || y < picture.top || y >= picture.bottom
        || (button != 0 && button != 1 && button != 8 && button != 9))
        return SectorPress::Pass;
    if (busy)
        return SectorPress::Block;
    if (button == 8 || button == 9)
        return SectorPress::Zoom;
    if (!owns)
        return button == 0 ? SectorPress::Take : SectorPress::Block;
    return button == 0 ? SectorPress::Slide : SectorPress::Turn;
}

inline bool SectorClick(int down, int up, bool dragged, bool same, bool inside, bool on = c_bSmallMove)
{
    return on && (down == 0 || down == 1) && down == up && !dragged && same && inside;
}

inline float SectorTurnScale(float screenHeight, float pictureHeight, bool on = c_bSmallMove)
{
    return on && screenHeight > 0 && pictureHeight > 0 ? screenHeight / pictureHeight : 1.0f;
}

#endif
