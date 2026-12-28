#ifndef _SECTORMARKS_H_
#define _SECTORMARKS_H_

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// What the command view and the live hangar show of what a team knows: the marks of ships that slipped out of sight, how the part of a
// sector that its radar covers is lit, and what a sector without radar says. src/WinTrek/sectorsight.cpp calls these, and the server decides what
// there is to show (sectorlook.h). They need only the standard library. The tests are in src/UnitTests/sectormarks_tests.cpp.

// A mark has its side's color in full, as a darker one can't be seen from a couch. The broken ring, the age and the missing name say that the
// ship isn't there any more. The age is as light as the names of rocks, whatever side the ship was on.
const float c_markStrength = 1.0f;
const float c_markAgeGray = 0.75f;
const float c_secondsProbeAsked = 10.0f;    // how long the button for a probe says that it worked. As long as the server takes no other one

// "12 s ago", "3 min ago", "1 h 5 min ago"
inline std::string GetMarkAgeText(float seconds)
{
    const int cSeconds = seconds > 0.0f ? (int)seconds : 0;
    if (cSeconds < 60)
        return std::to_string(cSeconds) + " s ago";
    const int cMinutes = cSeconds / 60;
    if (cMinutes < 60)
        return std::to_string(cMinutes) + " min ago";
    return std::to_string(cMinutes / 60) + " h " + std::to_string(cMinutes % 60) + " min ago";
}

struct SectorSightFacts
{
    bool bSetting = false;      // "Other sectors in F3", and a server that tells us
    bool bKnown = false;        // the server has told us what our team sees
    bool bShows = false;        // the sector is on the screen, and not only asked for
    bool bOurs = false;         // our ship or our base is in it
    bool bRadar = false;
    bool bVisited = false;
};

// Why a sector is dark, or empty
inline std::string GetNoRadarLine(const SectorSightFacts& facts)
{
    if (!facts.bSetting || !facts.bKnown || !facts.bShows || facts.bOurs || facts.bRadar)
        return "";
    return facts.bVisited ? "No radar here. You see what your team has found before." : "Nobody has been here yet";
}

// The question mark on the map
inline bool HasQuestionMark(const SectorSightFacts& facts)
{
    return facts.bSetting && facts.bKnown && !facts.bOurs && !facts.bRadar && !facts.bVisited;
}

//////////////////////////////////////////////////////////////////////////////
//
// The light: what the radar of a ship, a base or a probe covers, drawn on the ground of the sector as seen from above. A ship sees a quarter as far
// behind itself (InScannerRange in src/Igc/shipIGC.h). It's how far something with a signature of 100% shows, without the shadows of rocks.
//
//////////////////////////////////////////////////////////////////////////////

struct RadarEye
{
    float x, y;
    float range;
    float backX, backY; // the way back from a ship, 0 for what sees as far all around
    float z = 0.0f;     // only for the bodies in radarshape.h: the light on the ground is as seen from above
    float backZ = 0.0f;

    bool operator==(const RadarEye& other) const
    {
        return x == other.x && y == other.y && range == other.range && backX == other.backX && backY == other.backY && z == other.z
            && backZ == other.backZ;
    }
};

const float c_radarLightEdge = 450.0f;  // over so far it goes dark

// From 0 for dark to 1. Where two overlap it isn't brighter.
inline float GetRadarLight(const std::vector<RadarEye>& eyes, float x, float y)
{
    float light = 0.0f;
    for (const RadarEye& eye : eyes)
    {
        const float toX = x - eye.x, toY = y - eye.y;
        const float behind = std::max(toX * eye.backX + toY * eye.backY, 0.0f);
        const float distance = std::sqrt(toX * toX + toY * toY + 15.0f * behind * behind);
        light = std::max(light, std::min((eye.range - distance) / c_radarLightEdge, 1.0f));
        if (light >= 1.0f)
            break;
    }
    return light * light * (3.0f - 2.0f * light);
}

struct LightPoint
{
    float x, y;
    float light;
};

// The lit part of a round ground, as triangles. Only a drawing is made of it, so it knows nothing of colors.
struct RadarLightMesh
{
    std::vector<LightPoint>     points;
    std::vector<unsigned short> corners;    // three for each triangle
};

// cCells is how many squares the ground is wide. 50 take 2,601 points at most.
inline RadarLightMesh MakeRadarLight(const std::vector<RadarEye>& eyes, float radius, int cCells)
{
    RadarLightMesh mesh;
    if (eyes.empty() || cCells < 1)
        return mesh;
    const int cPoints = cCells + 1;
    std::vector<float> lights(cPoints * cPoints);
    const auto at = [&](int i) { return (2.0f * i / cCells - 1.0f) * radius; };
    for (int iy = 0; iy < cPoints; ++iy)
    {
        for (int ix = 0; ix < cPoints; ++ix)
        {
            const float x = at(ix), y = at(iy);
            const float toEdge = (radius - std::sqrt(x * x + y * y)) / c_radarLightEdge;
            if (toEdge > 0.0f)
                lights[iy * cPoints + ix] = std::min(toEdge, 1.0f) * GetRadarLight(eyes, x, y);
        }
    }

    std::vector<int> used(lights.size(), -1);
    const auto add = [&](int ix, int iy) {
        int& i = used[iy * cPoints + ix];
        if (i == -1)
        {
            i = (int)mesh.points.size();
            mesh.points.push_back({ at(ix), at(iy), lights[iy * cPoints + ix] });
        }
        mesh.corners.push_back((unsigned short)i);
    };
    for (int iy = 0; iy < cCells; ++iy)
    {
        for (int ix = 0; ix < cCells; ++ix)
        {
            const float* pLower = &lights[iy * cPoints + ix];
            const float* pUpper = pLower + cPoints;
            if (pLower[0] + pLower[1] + pUpper[0] + pUpper[1] <= 0.0f)
                continue;
            add(ix, iy);
            add(ix + 1, iy);
            add(ix + 1, iy + 1);
            add(ix, iy);
            add(ix + 1, iy + 1);
            add(ix, iy + 1);
        }
    }
    return mesh;
}

#endif
