#ifndef _MARKERCOLORS_H_
#define _MARKERCOLORS_H_

// Which color the radar gives the marker of a ship, a base or anything else in space (RenderBlips in src/WinTrek/radarimage.cpp).
// The rule takes plain values and needs no other header, so tests can call it.

enum class MarkerColor
{
    Flash,      // the red of something that just hit us, while it flashes
    Team,       // the color of its side
    Friend,
    Enemy,
    Neutral     // it has no side; cash has its own color among these
};

// bFriendAndEnemy is the player's choice "Marker colors: Friend and enemy". bAlly is only about other sides than ours.
inline MarkerColor GetMarkerColor(bool bFriendAndEnemy, bool bHasSide, bool bOurSide, bool bAlly, bool bFlash)
{
    if (!bHasSide)
        return MarkerColor::Neutral;    // these don't flash either
    if (bFlash)
        return MarkerColor::Flash;
    if (!bFriendAndEnemy)
        return MarkerColor::Team;
    return (bOurSide || bAlly) ? MarkerColor::Friend : MarkerColor::Enemy;
}

#endif
