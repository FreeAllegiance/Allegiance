#ifndef _MARKERNAMES_H_
#define _MARKERNAMES_H_

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <vector>

// The names at the markers in space with the Modern style (DrawModernNames in src/WinTrek/radarimage.cpp).
// The rules take plain values and need only the standard library, so tests can call them.

const float c_nameEdgeAlpha = 0.8f;     // of the black edge around the letters, so that they can be read on a bright nebula

// How high a line is, in pixels: as the normal text of the new flying panels (font() in ../Artwork/flying/places.lua).
inline int GetMarkerNameHeight(float widthWindow, float heightWindow)
{
    const float scale = std::min(widthWindow / 1024.0f, heightWindow / 768.0f);
    return std::max((int)(scale * 13.0f * 1.2f + 0.5f), 17);
}

// Where something of this size has to start to stay between low and high. If it is too large, it starts at low.
inline float KeepBetween(float start, float size, float low, float high)
{
    return std::max(std::min(start, high - size), low);
}

// Something on the screen that names must not lie on
struct NameArea
{
    float xMin;
    float yMin;
    float xMax;
    float yMax;
};

// Adds what a panel drew, unless it lies inside of what is there already, such as a text in its box.
inline void AddNameArea(std::vector<NameArea>& areas, const NameArea& area)
{
    const auto isInside = [](const NameArea& a, const NameArea& b) {
        return a.xMin >= b.xMin && a.yMin >= b.yMin && a.xMax <= b.xMax && a.yMax <= b.yMax;
    };
    if (area.xMin >= area.xMax || area.yMin >= area.yMax)
        return;
    if (std::any_of(areas.rbegin(), areas.rend(), [&](const NameArea& other) { return isInside(area, other); }))
        return;
    areas.erase(std::remove_if(areas.begin(), areas.end(), [&](const NameArea& other) { return isInside(other, area); }), areas.end());
    areas.push_back(area);
}

// The block that all of these make together, with the gaps between them, such as those between lines of text. There has to be one.
inline NameArea GetAreaAround(const std::vector<NameArea>& areas)
{
    NameArea around = areas.front();
    for (const NameArea& area : areas)
    {
        around.xMin = std::min(around.xMin, area.xMin);
        around.yMin = std::min(around.yMin, area.yMin);
        around.xMax = std::max(around.xMax, area.xMax);
        around.yMax = std::max(around.yMax, area.yMax);
    }
    return around;
}

// Whether an area that a script fills keeps the names off. A clear one is only there for the mouse or for the size of something. But one
// that is clear and white says that the names keep off a whole block (keep_names_off in ../Artwork/menubase/livebase.lua).
inline bool KeepsNamesOff(float red, float green, float blue, float alpha)
{
    return alpha > 0.0f || (red == 1.0f && green == 1.0f && blue == 1.0f);
}

// From pixels of the window, down from its top left corner, to those of the names: up from the middle. It gets the gap on every side, and
// ends at whole pixels if the other values are whole.
inline NameArea GetAreaFromMiddle(const NameArea& area, float xMiddle, float yMiddle, float heightWindow, float gap)
{
    return {
        std::floor(area.xMin) - gap - xMiddle,
        heightWindow - std::ceil(area.yMax) - gap - yMiddle,
        std::ceil(area.xMax) + gap - xMiddle,
        heightWindow - std::floor(area.yMin) + gap - yMiddle,
    };
}

// What a name belongs to, from what matters least. The names of the last two are always drawn, so they move where they have no room.
enum MarkerNameRank
{
    nameOfAge,          // when a ship out of sight was seen there
    nameOfRock,
    nameOfOther,
    nameOfAleph,
    nameOfOurs,         // our side's
    nameOfMarked,       // of what carries a flag or an artifact, of an order that waits, or pointed out to the player
    nameOfOrder,        // of an order that the player accepted, or who shot at the player
    nameOfTarget,
};

struct MarkerNameBox
{
    float  xMin;
    float  yMin;
    float  xMax;
    float  yMax;
    int    rank;        // MarkerNameRank
    float  distance;    // from the camera
    size_t id;          // the same in every frame
    float  xMarker;     // the middle of what it belongs to
    float  yMarker;
};

inline bool IsOnArea(const MarkerNameBox& box, const std::vector<NameArea>& areas)
{
    return std::any_of(areas.begin(), areas.end(), [&box](const NameArea& area) {
        return box.xMin < area.xMax && area.xMin < box.xMax && box.yMin < area.yMax && area.yMin < box.yMax;
    });
}

// The name of what the mouse points at (ConsoleDataImpl::Render in src/WinTrek/console.cpp): right under the pointer, or right over it where
// a panel is under it. False if there is one on both sides: the pointer is on a panel or in the gap between two, and no name is drawn.
// The areas, the mouse and yTop are in pixels of the window, down from its top left corner.
inline bool PlacePointedName(float xMouse, float yMouse, float width, float height, const std::vector<NameArea>& areas, float gap, float& yTop)
{
    const float way = 8.0f;     // from the pointer's tip
    for (const float y : { yMouse + way, yMouse - way - height })
    {
        const MarkerNameBox box = { xMouse - width / 2 - gap, y - gap, xMouse + width / 2 + gap, y + height + gap, nameOfOther, 0.0f, 0 };
        if (y >= 0.0f && !IsOnArea(box, areas))
        {
            yTop = y;
            return true;
        }
    }
    return false;
}

inline bool FindPlaceOffAreas(MarkerNameBox& box, const std::vector<NameArea>& areas, const NameArea& window, float xLast, float yLast,
                              float clear, float farthest, size_t& places)
{
    places = 0;
    if (!IsOnArea(box, areas))
        return true;
    const float width = box.xMax - box.xMin;
    const float height = box.yMax - box.yMin;
    const float wayLast = std::sqrt(xLast * xLast + yLast * yLast);

    // The nearest free place is at the side of an area, or as far across or up as the name is now.
    struct Side
    {
        float place;
        float way;
        size_t order;
    };
    std::vector<Side> xs, ys;
    xs.reserve(1 + 2 * areas.size());
    ys.reserve(1 + 2 * areas.size());
    const auto addX = [&](float x, size_t order) {
        if (x >= window.xMin && x + width <= window.xMax)
            xs.push_back({ x, x - box.xMin, order });
    };
    const auto addY = [&](float y, size_t order) {
        if (y >= window.yMin && y + height <= window.yMax)
            ys.push_back({ y, y - box.yMin, order });
    };
    addX(box.xMin, 0);
    addY(box.yMin, 0);
    size_t order = 1;
    for (const NameArea& area : areas)
    {
        addX(area.xMin - width, order);
        addX(area.xMax, order + 1);
        addY(area.yMin - height, order);
        addY(area.yMax, order + 1);
        order += 2;
    }
    const auto nearer = [](const Side& a, const Side& b) { return std::fabs(a.way) < std::fabs(b.way); };
    std::sort(xs.begin(), xs.end(), nearer);
    std::sort(ys.begin(), ys.end(), nearer);

    std::vector<const NameArea*> across;
    across.reserve(areas.size());
    bool bFound = false;
    float best = 0.0f;
    size_t bestX = 0, bestY = 0;
    MarkerNameBox boxFound = box;
    for (const Side& x : xs)
    {
        const float xWay = x.way;
        const float wayAcross = std::sqrt(xWay * xWay);
        if (wayAcross > farthest || (bFound && wayAcross > best))
            break;
        across.clear();
        for (const NameArea& area : areas)
            if (x.place < area.xMax && area.xMin < x.place + width)
                across.push_back(&area);

        for (const Side& y : ys)
        {
            places++;
            const float yWay = y.way;
            const float way = std::sqrt(xWay * xWay + yWay * yWay);
            if (way > farthest || (bFound && way > best))
                break;
            const bool bSameSide = xWay * xLast + yWay * yLast >= 0.7f * way * wayLast;     // also if it wasn't moved
            const float cost = way + (bSameSide ? 0.0f : clear);
            // At equal cost keep the first in the old lists, first x and then y.
            if (bFound && (cost > best || (cost == best && (x.order > bestX || (x.order == bestX && y.order >= bestY)))))
                continue;
            if (std::any_of(across.begin(), across.end(), [&](const NameArea* area) {
                return y.place < area->yMax && area->yMin < y.place + height;
            }))
                continue;
            bFound = true;
            best = cost;
            bestX = x.order;
            bestY = y.order;
            boxFound.xMin = x.place;
            boxFound.yMin = y.place;
            boxFound.xMax = x.place + width;
            boxFound.yMax = y.place + height;
        }
    }
    box = boxFound;
    return bFound;
}

// Moves it as little as possible to where it lies on none of the areas. False if there is no such place in the window: then it stays.
// xLast and yLast are how far it was moved in the last frame, or 0. It only changes to another side if that is nearer by more than clear,
// so that it doesn't jump back and forth. farthest is how far it may move.
inline bool MoveOffAreas(MarkerNameBox& box, const std::vector<NameArea>& areas, const NameArea& window, float xLast, float yLast, float clear,
                         float farthest = FLT_MAX)
{
    size_t places;
    return FindPlaceOffAreas(box, areas, window, xLast, yLast, clear, farthest, places);
}

// The box with clear around it
inline MarkerNameBox GetWider(const MarkerNameBox& box, float clear)
{
    MarkerNameBox wider = box;
    wider.xMin -= clear;
    wider.yMin -= clear;
    wider.xMax += clear;
    wider.yMax += clear;
    return wider;
}

// How far a name is from the middle of its marker
inline float GetWayToMarker(const MarkerNameBox& box)
{
    const float x = std::max(std::max(box.xMin - box.xMarker, box.xMarker - box.xMax), 0.0f);
    const float y = std::max(std::max(box.yMin - box.yMarker, box.yMarker - box.yMax), 0.0f);
    return std::sqrt(x * x + y * y);
}

// What the names need to know besides their boxes
struct MarkerNameRoom
{
    float gap;          // between two names on the same line
    float line;         // how high a line of text is
    float symbol;       // how large a marker is
    float seconds;      // since the last frame
    bool  bFlying;      // in the cockpit. There the names stay closer to their markers, and those of the rocks don't leave them.
};

const float c_secondsNameFade = 0.2f;
const float c_secondsNameGlide = 0.15f;

// How a name is drawn now
struct MarkerNameLook
{
    bool  bPlace;       // it has a place. One without fades out where it was.
    float x;            // from its box in the list to where it is now, in whole pixels
    float y;
    float alpha;        // 0 if it isn't drawn
    float line;         // the strength of the line to its marker, or 0 if it's near enough
};

// On the map the ordinary names stay visible. Keep their motion away from
// one another separate from the glide around panels and aleph plates.
struct MapNameShift
{
    float x = 0, y = 0;
    size_t turn = size_t(-1);
    float ahead = 0, alpha = 0;
    size_t passed = size_t(-1);
    float left = 0, bottom = 0;
};

struct MapName
{
    MarkerNameBox box;      // whole row at this frame's position, including bars and text edge
    MapNameShift* shift;
    size_t index;
    bool pointed;
    MarkerNameLook look;
    bool keep = false;
};

inline NameArea MapIconArea(float x, float y, float symbol)
{
    const float half = 0.4f * symbol;
    return { x - half, y - half, x + half, y + half };
}

// If the way home leads through another name, slide to the nearer end first.
inline float MapNameEnd(float start, float size, float low, float high, float left, float right)
{
    if (high + size > right || (low - size >= left && start + size - low <= high - start))
        return low - size;
    return high;
}

inline void SeparateMapNames(std::vector<MapName>& names, std::vector<NameArea>& taken, size_t firstName,
                             const NameArea& window, const MarkerNameRoom& room, const std::vector<NameArea>& plateIcons = {})
{
    const auto priority = [](const MapName& name) {
        return name.pointed && name.box.rank < nameOfTarget ? 2 * nameOfOrder + 1 : 2 * name.box.rank;
    };
    std::stable_sort(names.begin(), names.end(), [&](const MapName& a, const MapName& b) {
        if (priority(a) != priority(b))
            return priority(a) > priority(b);
        return a.shift->turn != b.shift->turn ? a.shift->turn < b.shift->turn : a.box.distance < b.box.distance;
    });

    const float maxStep = 3.0f;
    const float step = std::min(maxStep, room.line * room.seconds / c_secondsNameGlide);
    for (size_t i = 0; i < names.size(); ++i)
    {
        MapNameShift& shift = *names[i].shift;
        const MarkerNameBox home = names[i].box;
        MarkerNameBox& place = names[i].box;
        const auto touches = [&](const NameArea& area) {
            return home.xMin < area.xMax && area.xMin < home.xMax && home.yMin < area.yMax && area.yMin < home.yMax;
        };
        const size_t firstIcon = taken.size();
        const float limit = 4 * room.line;
        const MarkerNameBox nearHome = GetWider(home, limit);
        const auto addIcon = [&](const NameArea& icon) {
            if (icon.xMax <= nearHome.xMin || icon.xMin >= nearHome.xMax || icon.yMax <= nearHome.yMin || icon.yMin >= nearHome.yMax)
                return;
            // The rows are drawn at whole pixels.
            taken.push_back({ std::floor(icon.xMin), std::floor(icon.yMin), std::ceil(icon.xMax), std::ceil(icon.yMax) });
        };
        if (!room.bFlying)
        {
            for (const NameArea& icon : plateIcons)
                addIcon(icon);
            for (const MapName& other : names)
            {
                if (!other.keep)
                    continue;
                const NameArea icon = MapIconArea(other.box.xMarker, other.box.yMarker, room.symbol);
                if (&other != &names[i] || !touches(icon))
                    addIcon(icon);
            }
        }
        // Panels and plates constrain a move, but don't start one here.
        const bool blocked = std::any_of(taken.begin() + firstName, taken.end(), touches);
        const bool hasIcons = taken.size() > firstIcon;
        if (blocked && !hasIcons)
            MoveOffAreas(place, taken, window, shift.x, shift.y, 2 * room.gap);
        else if (blocked && !MoveOffAreas(place, taken, window, shift.x, shift.y, 2 * room.gap, limit))
        {
            // Stay close even if that means covering an icon.
            taken.resize(firstIcon);
            MoveOffAreas(place, taken, window, 0, 0, 0);
        }

        if (shift.turn != size_t(-1) && (blocked || shift.x != 0 || shift.y != 0))
        {
            // Slide along the occupied edge. The next step, not just the
            // destination, must be clear when two markers come together.
            const float width = home.xMax - home.xMin, height = home.yMax - home.yMin;
            const auto glide = [step](float want, float last) {
                return KeepBetween(want, 0, last - step, last + step);
            };
            float x = place.xMin, y = place.yMin;
            const float lastX = home.xMin + shift.x, lastY = home.yMin + shift.y;
            for (const NameArea& area : taken)
            {
                if (lastX + width < area.xMin || lastX > area.xMax || lastY + height < area.yMin || lastY > area.yMax)
                    continue;
                if ((lastY < area.yMin && y >= area.yMax) || (lastY + height > area.yMax && y + height <= area.yMin))
                    x = MapNameEnd(lastX, width, area.xMin, area.xMax, window.xMin, window.xMax);
                else if ((lastX < area.xMin && x >= area.xMax) || (lastX + width > area.xMax && x + width <= area.xMin))
                    y = MapNameEnd(lastY, height, area.yMin, area.yMax, window.yMin, window.yMax);
            }
            const float dx = glide(x - home.xMin, shift.x);
            const float dy = glide(y - home.yMin, shift.y);
            MarkerNameBox next = home;
            next.xMin = KeepBetween(std::floor(home.xMin + dx + 0.5f), width, window.xMin, window.xMax);
            next.yMin = KeepBetween(std::floor(home.yMin + dy + 0.5f), height, window.yMin, window.yMax);
            next.xMax = next.xMin + width;
            next.yMax = next.yMin + height;
            // Stay on the old edge until the next one is within a step.
            const float fromX = home.xMin + std::floor(shift.x + 0.5f);
            const float fromY = home.yMin + std::floor(shift.y + 0.5f);
            const NameArea reach = {
                std::max(window.xMin, fromX - maxStep), std::max(window.yMin, fromY - maxStep),
                std::min(window.xMax, fromX + width + maxStep), std::min(window.yMax, fromY + height + maxStep)
            };
            if (MoveOffAreas(next, taken, reach, 0, 0, 0))
                place = next;
            else if (hasIcons)
            {
                // A marker can arrive under a row. Glide clear without jumping.
                taken.resize(firstIcon);
                MoveOffAreas(next, taken, reach, 0, 0, 0);
                place = next;
            }
            else if (MoveOffAreas(next, taken, window, 0, 0, 0))
                place = next;
            // Keep fractions of a pixel at high frame rates.
            shift.x = place.xMin == std::floor(home.xMin + dx + 0.5f) ? dx : place.xMin - home.xMin;
            shift.y = place.yMin == std::floor(home.yMin + dy + 0.5f) ? dy : place.yMin - home.yMin;
        }
        else
        {
            shift.x = place.xMin - home.xMin;
            shift.y = place.yMin - home.yMin;
        }
        shift.turn = i;
        const float dx = place.xMin - home.xMin, dy = place.yMin - home.yMin;
        MarkerNameLook& look = names[i].look;
        look.x += dx;
        look.y += dy;
        look.line = std::max(look.line, std::min(1.0f, std::sqrt(dx * dx + dy * dy) / room.line));
        taken.resize(firstIcon);
        taken.push_back({ place.xMin - room.gap, place.yMin, place.xMax + room.gap, place.yMax });
    }
}

inline void SeparateFlightNames(std::vector<MapName>& names, std::vector<NameArea>& taken,
                                const NameArea& window, const MarkerNameRoom& room)
{
    std::stable_sort(names.begin(), names.end(), [](const MapName& a, const MapName& b) {
        if (a.box.rank != b.box.rank)
            return a.box.rank > b.box.rank;
        return a.shift->turn != b.shift->turn ? a.shift->turn < b.shift->turn : a.box.distance < b.box.distance;
    });
    // A nearer name has to stay ahead of the same neighbour for half a second.
    for (size_t i = 0; i < names.size(); ++i)
    {
        MapNameShift& shift = *names[i].shift;
        const MarkerNameBox box = names[i].box;
        size_t j = i;
        while (j && names[j - 1].box.rank == box.rank && names[j - 1].box.distance > box.distance)
            --j;
        if (j == i)
            shift.ahead = 0;
        else
        {
            if (shift.passed != names[j].box.id)
                shift.ahead = 0;
            shift.passed = names[j].box.id;
            shift.ahead += room.seconds;
            if (shift.ahead >= 0.5f)
            {
                std::rotate(names.begin() + j, names.begin() + i, names.begin() + i + 1);
                shift.ahead = 0;
            }
        }
    }

    const size_t panels = taken.size();
    const float step = std::min(6.0f, 360.0f * room.seconds);
    const float fade = room.seconds / c_secondsNameFade;
    for (size_t i = 0; i < names.size(); ++i)
    {
        MapName& name = names[i];
        MapNameShift& shift = *name.shift;
        MarkerNameLook& look = name.look;
        const MarkerNameBox home = name.box;
        MarkerNameBox place = home;
        const float reach = 2 * (home.yMax - home.yMin);   // twice its own height
        // Try sliding parallel to the closest edge before moving inwards.
        NameArea strip = window;
        const float side = std::min(home.xMin - window.xMin, window.xMax - home.xMax);
        const float end = std::min(home.yMin - window.yMin, window.yMax - home.yMax);
        // In a corner its marker says which edge it belongs to.
        if (side < end || (side == end && std::min(home.xMarker - window.xMin, window.xMax - home.xMarker) <
                                          std::min(home.yMarker - window.yMin, window.yMax - home.yMarker)))
        {
            strip.xMin = home.xMin;
            strip.xMax = home.xMax;
        }
        else
        {
            strip.yMin = home.yMin;
            strip.yMax = home.yMax;
        }
        look.bPlace = MoveOffAreas(place, taken, strip, shift.x, shift.y, room.gap, reach) ||
                      MoveOffAreas(place, taken, window, shift.x, shift.y, room.gap, reach);
        if (look.bPlace)
        {
            taken.push_back({ place.xMin - room.gap, place.yMin, place.xMax + room.gap, place.yMax });
            float x = place.xMin - home.xMin, y = place.yMin - home.yMin;
            const float dx = x - shift.x, dy = y - shift.y;
            const float way = std::sqrt(dx * dx + dy * dy);
            if (way > step)    // a new name glides too, unseen while it still lies on another
            {
                x = shift.x + dx * step / way;
                y = shift.y + dy * step / way;
            }
            // Rounding both coordinates can turn a six pixel step into seven.
            const float lastX = std::trunc(shift.x), lastY = std::trunc(shift.y);
            const float moveX = std::trunc(x) - lastX, moveY = std::trunc(y) - lastY;
            if (moveX * moveX + moveY * moveY > 36.0f)
            {
                const float scale = 6.0f / std::sqrt(moveX * moveX + moveY * moveY);
                x = lastX + std::trunc(moveX * scale);
                y = lastY + std::trunc(moveY * scale);
            }
            shift.x = x;
            shift.y = y;
            x = std::trunc(x);
            y = std::trunc(y);
            shift.left = home.xMin + x;
            shift.bottom = home.yMin + y;
            shift.alpha = shift.turn == size_t(-1) ? look.alpha : std::min(look.alpha, shift.alpha + fade);
        }
        else
            shift.alpha = std::max(0.0f, shift.alpha - fade);
        shift.turn = i;
        look.alpha = shift.alpha;
        if (look.alpha > 0)
        {
            const float x = shift.left - home.xMin, y = shift.bottom - home.yMin;
            look.x += x;
            look.y += y;
            look.line = std::max(look.line, std::min(1.0f, std::sqrt(x * x + y * y) / room.line));
            name.box.xMin += x;
            name.box.xMax += x;
            name.box.yMin += y;
            name.box.yMax += y;
        }
    }

    // Reserve the pixels actually drawn. Let a row finish fading in its old
    // place before another appears there, even during a glide.
    taken.resize(panels);
    for (bool placed : { false, true })
        for (MapName& name : names)
        {
            if (name.look.bPlace != placed || name.look.alpha <= 0)
                continue;
            const MarkerNameBox& box = name.box;
            const auto first = taken.begin() + (placed ? 0 : panels);
            const bool covered = std::any_of(first, taken.end(), [&](const NameArea& area) {
                return box.xMin < area.xMax && area.xMin < box.xMax && box.yMin < area.yMax && area.yMin < box.yMax;
            });
            if (covered || box.xMin < window.xMin || box.xMax > window.xMax ||
                box.yMin < window.yMin || box.yMax > window.yMax)
                name.look.alpha = name.shift->alpha = 0;
            else
                taken.push_back({ box.xMin - room.gap, box.yMin, box.xMax + room.gap, box.yMax });
        }
}

// Decides where the names are drawn, so that none lies on a panel or on another name. What matters more has its place first: the higher rank,
// and then the nearer one. A name without room goes to the best free place near its marker and keeps that while it's free, so that nothing
// jumps while the view turns or zooms. Only if there is none it goes away, and then it fades.
class MarkerNameArranger
{
private:
    struct Name
    {
        size_t id;
        size_t turn;        // in the order of the last frame
        bool   bPlace;
        bool   bOwnPlace;   // it's where its box in the list is
        float  x;           // where it goes to, from the middle of its marker
        float  y;
        float  xWay;        // the same from its own place
        float  yWay;
        float  xGlide;      // how far it still is from there
        float  yGlide;
        float  glide;       // the seconds that are left for that
        float  alpha;
        float  wait;        // the seconds until it looks for a better place
        float  rest;        // the seconds until it may move again. Until then another name may touch it.
    };

    struct Entry
    {
        size_t index;       // in boxes
        bool   bNew;
        Name   name;
    };

    struct Near
    {
        NameArea area;
        bool     bSoft;     // it may be covered if there is no other place: the name of something that matters less, or a marker
        bool     bMarker;   // another one's
    };

    // This runs in every frame, so all of them keep their memory.
    std::vector<Name>           m_last;     // in the order of id
    std::vector<Name>           m_next;
    std::vector<Entry>          m_order;
    std::vector<NameArea>       m_taken;    // the panels and the names that have their places already
    std::vector<MarkerNameBox>  m_now;      // where the names of m_order are, or were in the last frame
    std::vector<MarkerNameLook> m_looks;
    std::vector<Near>           m_near;
    std::vector<float>          m_xs;
    std::vector<float>          m_ys;
    int                         m_cMoves = 0;       // searches in this frame, for names that have to leave their place
    int                         m_cSearches = 0;    // and for the others

    static bool IsBefore(const Name& a, const Name& b)
    {
        return a.id < b.id;
    }

    static bool IsTouching(const MarkerNameBox& box, const NameArea& area)
    {
        return box.xMin < area.xMax && area.xMin < box.xMax && box.yMin < area.yMax && area.yMin < box.yMax;
    }

    static bool IsInside(const MarkerNameBox& box, const NameArea& window)
    {
        return box.xMin >= window.xMin && box.yMin >= window.yMin && box.xMax <= window.xMax && box.yMax <= window.yMax;
    }

    static MarkerNameBox GetMoved(const MarkerNameBox& box, float x, float y)
    {
        MarkerNameBox moved = box;
        moved.xMax += x - box.xMin;
        moved.yMax += y - box.yMin;
        moved.xMin = x;
        moved.yMin = y;
        return moved;
    }

    static NameArea GetTaken(const MarkerNameBox& box, float gap)
    {
        return { box.xMin - gap, box.yMin, box.xMax + gap, box.yMax };
    }

    // How much farther than its own place a name may be from its marker. A name that seems to belong to something else is worse than none.
    static float GetReach(int rank, const MarkerNameRoom& room)
    {
        if (rank == nameOfRock && room.bFlying)
            return 0.0f;
        return (rank <= nameOfRock || room.bFlying ? 3.0f : 5.0f) * room.line;
    }

    void SortNames(const std::vector<MarkerNameBox>& boxes)
    {
        m_order.clear();
        for (size_t i = 0; i < boxes.size(); i++)
        {
            Name name = {};
            name.id = boxes[i].id;
            name.turn = boxes.size() + m_last.size();
            const auto it = std::lower_bound(m_last.begin(), m_last.end(), name, IsBefore);
            const bool bNew = it == m_last.end() || it->id != name.id;
            m_order.push_back({ i, bNew, bNew ? name : *it });
        }
        std::stable_sort(m_order.begin(), m_order.end(), [&](const Entry& a, const Entry& b) {
            const MarkerNameBox& boxA = boxes[a.index];
            const MarkerNameBox& boxB = boxes[b.index];
            if (boxA.rank != boxB.rank)
                return boxA.rank > boxB.rank;
            return a.name.turn != b.name.turn ? a.name.turn < b.name.turn : boxA.distance < boxB.distance;
        });
        // The order of the last frame stays until another one is clearly nearer, or else two would take turns.
        for (size_t i = 1; i < m_order.size(); i++)
        {
            for (size_t j = i; j > 0; j--)
            {
                const MarkerNameBox& box = boxes[m_order[j].index];
                const MarkerNameBox& boxBefore = boxes[m_order[j - 1].index];
                if (box.rank != boxBefore.rank || box.distance >= 0.8f * boxBefore.distance)
                    break;
                std::swap(m_order[j], m_order[j - 1]);
            }
        }
    }

    // Collects what a name near this marker could touch. The names after this one in the order are where they were in the last frame.
    void FindNear(size_t turn, const MarkerNameBox& own, float farthest, const MarkerNameRoom& room)
    {
        const float x = farthest + own.xMax - own.xMin + 2.0f * room.gap;
        const float y = farthest + own.yMax - own.yMin + 2.0f * room.gap;
        MarkerNameBox around = own;
        around.xMin = own.xMarker - x;
        around.yMin = own.yMarker - y;
        around.xMax = own.xMarker + x;
        around.yMax = own.yMarker + y;

        m_near.clear();
        for (const NameArea& area : m_taken)
            if (IsTouching(around, area))
                m_near.push_back({ area, false, false });
        for (size_t i = turn + 1; i < m_order.size(); i++)
        {
            if (!m_order[i].name.bPlace)
                continue;
            const NameArea area = GetTaken(m_now[i], room.gap);
            if (IsTouching(around, area))
                m_near.push_back({ area, m_now[i].rank < own.rank, false });
        }
        const float half = 0.5f * room.symbol;
        for (size_t i = 0; i < m_order.size(); i++)
        {
            const NameArea area = { m_now[i].xMarker - half, m_now[i].yMarker - half, m_now[i].xMarker + half, m_now[i].yMarker + half };
            if (i == turn || IsTouching(around, area))
                m_near.push_back({ area, i != turn, i != turn });
        }
    }

    bool IsFree(const MarkerNameBox& box, bool bSoftToo) const
    {
        return std::none_of(m_near.begin(), m_near.end(), [&](const Near& other) { return (bSoftToo || !other.bSoft) && IsTouching(box, other.area); });
    }

    // Whether a name can be at its own place, beside its marker. Another marker may be under it.
    bool IsOwnFree(size_t turn, const MarkerNameBox& box, float gap) const
    {
        if (IsOnArea(box, m_taken))
            return false;
        for (size_t i = turn + 1; i < m_order.size(); i++)
            if (m_order[i].name.bPlace && IsTouching(box, GetTaken(m_now[i], gap)))
                return false;
        return true;
    }

    // Only the ones that are nearest to where the name wants to be, so that a crowd doesn't take long.
    static void KeepNearest(std::vector<float>& places, float own, float low, float high)
    {
        places.erase(std::remove_if(places.begin(), places.end(), [=](float place) { return place < low || place > high; }), places.end());
        std::sort(places.begin(), places.end(), [=](float a, float b) {
            const float wayA = std::fabs(a - own), wayB = std::fabs(b - own);
            return wayA != wayB ? wayA < wayB : a < b;
        });
        places.erase(std::unique(places.begin(), places.end()), places.end());
        if (places.size() > 16)
            places.resize(16);
    }

    // What a place is worth, less is better: as near to the marker as the name's own place, and then near that one
    static float GetCost(const MarkerNameBox& box, const MarkerNameBox& own)
    {
        const float x = box.xMin - own.xMin;
        const float y = box.yMin - own.yMin;
        return std::max(GetWayToMarker(box), GetWayToMarker(own)) + 0.2f * std::sqrt(x * x + y * y);
    }

    // The best free place near the marker, with clear around it. FindNear comes first. pnow is where the name is now: it only goes to another side
    // if that is better by more than a little.
    bool FindPlace(MarkerNameBox& place, const MarkerNameBox& own, const MarkerNameBox* pnow, const NameArea& window, float farthest, float clear,
                   const MarkerNameRoom& room)
    {
        const float width = own.xMax - own.xMin;
        const float height = own.yMax - own.yMin;
        m_xs.assign({ own.xMin, own.xMarker - std::floor(0.5f * width) });
        m_ys.assign({ own.yMin, own.yMarker - std::floor(0.5f * height) });
        for (const Near& other : m_near)
        {
            if (other.bMarker)
                continue;
            m_xs.push_back(std::floor(other.area.xMin - clear - width));
            m_xs.push_back(std::ceil(other.area.xMax + clear));
            m_ys.push_back(std::floor(other.area.yMin - clear - height));
            m_ys.push_back(std::ceil(other.area.yMax + clear));
        }
        KeepNearest(m_xs, own.xMin, std::max(window.xMin, own.xMarker - farthest - width), std::min(window.xMax - width, own.xMarker + farthest));
        KeepNearest(m_ys, own.yMin, std::max(window.yMin, own.yMarker - farthest - height), std::min(window.yMax - height, own.yMarker + farthest));

        for (const bool bSoftToo : { true, false })
        {
            bool bFound = false;
            float best = 0.0f;
            for (const float x : m_xs)
            {
                for (const float y : m_ys)
                {
                    const MarkerNameBox box = GetMoved(own, x, y);
                    float cost = GetCost(box, own);
                    if (pnow && std::fabs(x - pnow->xMin) + std::fabs(y - pnow->yMin) > room.line)
                        cost += 0.5f * room.line;
                    if ((bFound && cost >= best) || GetWayToMarker(box) > farthest || !IsFree(GetWider(box, clear), bSoftToo))
                        continue;
                    bFound = true;
                    best = cost;
                    place = box;
                }
            }
            if (bFound)
                return true;
        }
        return false;
    }

    // For the names that don't have to be drawn. place is where it was, and then where it goes to.
    bool PlaceName(size_t turn, MarkerNameBox& place, const MarkerNameBox& own, bool bNew, const std::vector<NameArea>& panels, const NameArea& window,
                   const MarkerNameRoom& room)
    {
        Name& name = m_order[turn].name;
        const float clear = 2.0f * room.gap;
        const float farthest = GetWayToMarker(own) + GetReach(own.rank, room);
        const bool bMayMove = GetReach(own.rank, room) > 0.0f && std::none_of(panels.begin(), panels.end(), [&](const NameArea& panel) {
            return own.xMarker > panel.xMin && own.xMarker < panel.xMax && own.yMarker > panel.yMin && own.yMarker < panel.yMax;
        });

        name.wait -= room.seconds;
        name.rest -= room.seconds;
        // It needs the gap to get a place, but not to keep it.
        MarkerNameBox narrower = place;
        narrower.xMin += room.gap;
        narrower.xMax -= room.gap;
        const bool bKeeps = name.bPlace && (!IsOnArea(narrower, m_taken) || (name.rest > 0.0f && !IsOnArea(narrower, panels)))
            && (name.bOwnPlace || (bMayMove && IsInside(place, window) && GetWayToMarker(place) <= farthest + room.line));
        if (bKeeps && (name.bOwnPlace || name.wait > 0.0f))
            return true;
        if (!name.bPlace && !bNew && name.wait > 0.0f)
            return false;

        // Not all of those that wait look in the same frame. One that was gone needs more room to come back.
        const float waitMore = 0.01f * (turn % 8);
        const float waitHidden = (name.bPlace ? 0.5f : 0.2f) + waitMore;
        const float clearHidden = name.bPlace || bNew ? 0.0f : clear;
        if (!bMayMove)
        {
            name.wait = waitHidden;
            place = own;
            return !IsOnArea(GetWider(own, clearHidden), m_taken);
        }

        if (IsOwnFree(turn, GetWider(own, bKeeps ? clear : clearHidden), room.gap))
        {
            place = own;
            name.wait = 0.0f;
            return true;
        }
        // A search takes long, so a frame has only some, for what matters most first. The others stay as they are until the next frame.
        const bool bSearch = !bKeeps || GetWayToMarker(place) > GetWayToMarker(own) + 0.5f * room.line;
        if (bSearch)
        {
            const bool bMoves = name.bPlace && !bKeeps;
            int& cSearches = bMoves ? m_cMoves : m_cSearches;
            if (cSearches >= (bMoves ? 10 : 4))
                return bKeeps || (name.bPlace && !IsOnArea(place, panels));
            cSearches++;
            FindNear(turn, own, farthest + clear, room);
        }
        const MarkerNameBox before = place;
        if (bKeeps)
        {
            // It's away from its own place, and that isn't free yet. Another place that is clearly nearer to its marker is worth a move too.
            name.wait = 0.3f + waitMore;
            MarkerNameBox nearer = own;
            if (bSearch && FindPlace(nearer, own, nullptr, window, farthest, room.gap, room) && GetCost(nearer, own) < GetCost(place, own) - room.line)
                place = nearer;
            return true;
        }
        const bool bPlace = FindPlace(place, own, name.bPlace ? &before : nullptr, window, farthest, std::max(clearHidden, std::floor(0.5f * room.gap)), room);
        name.wait = bPlace ? 0.6f : waitHidden;
        name.rest = 0.05f;
        return bPlace;
    }

public:
    // How each of the names is drawn. Their boxes come back at the place that they have or go to.
    const std::vector<MarkerNameLook>& Arrange(std::vector<MarkerNameBox>& boxes, const std::vector<NameArea>& panels, const NameArea& window,
                                               const MarkerNameRoom& room)
    {
        SortNames(boxes);
        m_now.clear();
        for (const Entry& entry : m_order)
        {
            const MarkerNameBox& own = boxes[entry.index];
            m_now.push_back(entry.name.bPlace && !entry.name.bOwnPlace
                            ? GetMoved(own, std::floor(own.xMarker + entry.name.x + 0.5f), std::floor(own.yMarker + entry.name.y + 0.5f)) : own);
        }

        m_taken = panels;
        m_next.clear();
        m_looks.resize(boxes.size());
        m_cMoves = m_cSearches = 0;
        for (size_t turn = 0; turn < m_order.size(); turn++)
        {
            Name& name = m_order[turn].name;
            const MarkerNameBox own = boxes[m_order[turn].index];
            MarkerNameBox& place = m_now[turn];
            const bool bHadPlace = name.bPlace;
            const MarkerNameBox before = place;
            if (own.rank >= nameOfOrder)
            {
                place = own;
                if (!MoveOffAreas(place, m_taken, window, name.xWay, name.yWay, 2.0f * room.gap))
                    MoveOffAreas(place, panels, window, name.xWay, name.yWay, 2.0f * room.gap);
                name.bPlace = true;
            }
            else
                name.bPlace = PlaceName(turn, place, own, m_order[turn].bNew, panels, window, room);
            name.turn = turn;

            if (name.bPlace)
            {
                m_taken.push_back(GetTaken(place, room.gap));
                name.xWay = place.xMin - own.xMin;
                name.yWay = place.yMin - own.yMin;
                name.bOwnPlace = name.xWay == 0.0f && name.yWay == 0.0f;
                // The place is in whole pixels and the marker isn't. Where the name stays, a new difference would let it fall behind.
                const bool bStays = bHadPlace && !name.bOwnPlace && place.xMin == before.xMin && place.yMin == before.yMin;
                const float x = bStays ? name.x : place.xMin - own.xMarker;
                const float y = bStays ? name.y : place.yMin - own.yMarker;
                if (name.alpha <= 0.0f)
                    name.glide = name.xGlide = name.yGlide = 0.0f;
                else if (std::fabs(x - name.x) + std::fabs(y - name.y) > 0.5f * room.line)
                {
                    // It starts from where it's seen now.
                    name.xGlide += name.x - x;
                    name.yGlide += name.y - y;
                    name.glide = c_secondsNameGlide;
                }
                name.x = x;
                name.y = y;
            }
            const float left = name.glide > room.seconds ? 1.0f - room.seconds / name.glide : 0.0f;
            name.xGlide *= left;
            name.yGlide *= left;
            name.glide = std::max(name.glide - room.seconds, 0.0f);
            const float fade = room.seconds / c_secondsNameFade;
            name.alpha = name.bPlace ? std::min(name.alpha + fade, 1.0f) : std::max(name.alpha - fade, 0.0f);

            MarkerNameLook& look = m_looks[m_order[turn].index];
            look.bPlace = name.bPlace;
            look.x = std::floor(own.xMarker + name.x + name.xGlide - own.xMin + 0.5f);
            look.y = std::floor(own.yMarker + name.y + name.yGlide - own.yMin + 0.5f);
            look.alpha = name.alpha;
            const float farther = GetWayToMarker(GetMoved(own, own.xMin + look.x, own.yMin + look.y)) - GetWayToMarker(own);
            look.line = name.alpha * std::max(std::min((farther - room.line) / (0.5f * room.line), 1.0f), 0.0f);
            m_next.push_back(name);
        }
        for (size_t turn = 0; turn < m_order.size(); turn++)
            boxes[m_order[turn].index] = m_now[turn];
        std::stable_sort(m_next.begin(), m_next.end(), IsBefore);
        m_last.swap(m_next);
        return m_looks;
    }
};

#endif
