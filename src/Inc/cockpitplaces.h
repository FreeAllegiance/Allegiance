#ifndef _COCKPITPLACES_H_
#define _COCKPITPLACES_H_

#include "flightinvest.h"
#include "flightteam.h"
#include "flightstatus.h"

inline float GetLargeFactor(int roomX, int roomY)
{
    const float across = roomX / 1920.0f;
    const float down = roomY / 1080.0f;
    const float factor = across < down ? across : down;
    return factor > 1 ? factor : 1;
}

inline int GetCockpitSideWidth(int roomX, float factor)
{
    const int width = int(580 * factor + 0.5f);
    const int limit = int(roomX * 0.46 + 0.5);
    return width < limit ? width : limit;
}

inline FlightBox GetCockpitInvestBox(int roomX, int roomY, bool on = c_bFlightInvest)
{
    if (!on || roomX <= 0 || roomY <= 0)
        return {};
    FlightBox box = GetInvestBox(roomX, roomY, on);
    const float factor = GetLargeFactor(roomX, roomY);
    box.width = GetCockpitSideWidth(roomX, factor);
    box.height = GetSideHeight(box.height, int(368 * factor + 0.5f), roomY - box.y);
    return box;
}

inline FlightBox GetCockpitTeamBox(int roomX, int roomY, bool on = c_bFlightTeam)
{
    const float factor = GetLargeFactor(roomX, roomY);
    return FitTeamBox(roomX, roomY, GetCockpitSideWidth(roomX, factor), int(368 * factor + 0.5f), on);
}

inline FlightBox GetCockpitShortTeamBox(int roomX, int roomY, bool on = c_bFlightTeam)
{
    const float factor = GetLargeFactor(roomX, roomY);
    return FitTeamBox(roomX, roomY, int(344 * factor + 0.5f), int(278 * factor + 0.5f), on);
}

inline FlightBox GetCockpitStatusBox(int roomX, int roomY, bool on = c_bFlightStatus)
{
    FlightBox box = GetStatusBox(roomX, roomY, on);
    const float factor = GetLargeFactor(roomX, roomY);
    if (factor > 1 && on) {
        box.width = int(box.width * factor + 0.5f);
        box.height = int(box.height * factor + 0.5f);
        box.x = (roomX - box.width + 1) / 2;
    }
    return box;
}

inline float GetCockpitTop(float first, float above, float gap, float bar)
{
    const float below = above + gap + bar;
    return above > 0 && below > first ? below : first;
}

#endif
