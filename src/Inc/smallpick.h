#ifndef _SMALLPICK_H_
#define _SMALLPICK_H_

constexpr bool c_bSmallPick = true;
enum class SectorAction { None, Recipient, Target, Order, Waypoint };

inline bool NearSectorMark(float dx, float dy, float radius, float bestSquared, bool visible, bool inside, bool on = c_bSmallPick)
{
    if (!on || !visible || !inside || radius < 0.0f)
        return false;
    const float reach = radius < 6.0f ? 6.0f : radius;
    const float distance = dx * dx + dy * dy;
    return distance <= reach * reach && distance <= bestSquared;
}

inline SectorAction SectorChoice(int button, bool hit, bool ship, bool ownSide, bool rock, bool legal, bool grid, bool on = c_bSmallPick)
{
    if (!on)
        return SectorAction::None;
    if (button == 0 && hit) {
        if (ship)
            return ownSide ? SectorAction::Recipient : SectorAction::Target;
        if (rock)
            return SectorAction::Target;
    }
    if (button == 1 && legal) {
        if (hit)
            return SectorAction::Order;
        if (grid)
            return SectorAction::Waypoint;
    }
    return SectorAction::None;
}

#endif
