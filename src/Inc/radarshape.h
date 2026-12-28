#ifndef _RADARSHAPE_H_
#define _RADARSHAPE_H_

#include <algorithm>
#include <cmath>
#include <vector>
#include <xmmintrin.h>

#include "sectormarks.h"
#include "scanskin.h"

//////////////////////////////////////////////////////////////////////////////
//
// The space that a team's radar covers, as a body to look at: a ball around a base or a probe, and around a ship what InScannerRange in
// src/Igc/shipIGC.h says, half a ball ahead of it and a flat bowl behind, a quarter as deep. It isn't a cone, as the radar has none.
//
// Where bodies overlap they are one: what lies inside another one isn't drawn. A body looks like a soap bubble: a thin line where it ends for the eye,
// which fades toward its middle, so that what is in it stays clear. On the ground of the sector there is the cut through the bodies, lit, with
// a line around it. The two together say how high the bodies reach.
//
// src/WinTrek/sectorsight.cpp draws it. This needs only the standard library, and a processor that can count with four
// numbers at once, as all of them can. The tests are in src/UnitTests/radarshape_tests.cpp.
//
//////////////////////////////////////////////////////////////////////////////

// How strong the parts are, from 0 to 1
struct RadarLook
{
    float rim = 0.8f;           // the line where a body ends for the eye
    float rimInside = 0.16f;    // where that line stops. From there it fades to nothing
    float ground = 0.1f;
    float groundLine = 0.4f;
    float rimPixels = 2.0f;     // in a window of 1366 x 768
    float linePixels = 1.2f;
};

struct RadarSpot
{
    float x, y, z;
};

inline RadarSpot operator+(const RadarSpot& a, const RadarSpot& b)  { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline RadarSpot operator-(const RadarSpot& a, const RadarSpot& b)  { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline RadarSpot operator*(const RadarSpot& a, float by)            { return { a.x * by, a.y * by, a.z * by }; }
inline float     operator*(const RadarSpot& a, const RadarSpot& b)  { return a.x * b.x + a.y * b.y + a.z * b.z; }

struct RadarCamera
{
    RadarSpot   position;
    RadarSpot   back;                   // away from what it looks at, of length 1
    float       pixels = 1000.0f;       // how large something looks that is as large as it is far away
    float       nearest = 0.0f;         // only what is between these two is drawn
    float       farthest = 1.0e9f;
};

struct RadarPoint
{
    RadarSpot   spot;                   // as seen from the eye
    float       strength;
};

// Only the first cPoints and cCorners count. The rest is room that is already there for the next time.
struct RadarMesh
{
    std::vector<RadarPoint>     points;
    std::vector<unsigned short> corners;    // three for each triangle
    int                         cPoints = 0;
    int                         cCorners = 0;
};

// Below 0 inside of what the eye sees, and above 0 outside. Near its border it is about how far away the border is.
inline float GetRadarBorder(const RadarEye& eye, const RadarSpot& spot)
{
    const float x = spot.x - eye.x, y = spot.y - eye.y, z = spot.z - eye.z;
    const float behind = std::max(x * eye.backX + y * eye.backY + z * eye.backZ, 0.0f);
    return (x * x + y * y + z * z + 15.0f * behind * behind - eye.range * eye.range) / (2.0f * eye.range);
}

// The middle of the cut is where the ground lies deepest inside the body.
inline RadarSpot GetRadarGroundMiddle(const RadarEye& eye, float zGround, float flat)
{
    const float aside = 15.0f * std::max((zGround - eye.z) * eye.backZ, 0.0f) / (1.0f + 15.0f * flat);
    return { eye.x - aside * eye.backX, eye.y - aside * eye.backY, zGround };
}

// Works out one body
class RadarShapes
{
private:
    static const int c_cWays = 960;
    static const int c_cMostPieces = 96;                    // around a body
    static const int c_cMostPoints = c_cMostPieces * 3;
    static const int c_cMostEach = 8 * c_cMostPoints;       // points and corners that a body can add, with all its cuts
    static const int c_cMostCrossings = 128;

    // Where the way between two points of the body goes into another one
    struct Crossing
    {
        int iBody, iOut, iIn, iPoint;
    };

    // Other eyes, four in a row
    struct Four
    {
        float x[4], y[4], z[4], backX[4], backY[4], backZ[4], square[4], half[4];
        int iEyes[4];
    };

    std::vector<Four>       m_others;                   // that reach into the body that is being made, those that see farther first
    std::vector<RadarEye>   m_eyes;                     // without those that lie inside another one, the one that sees farthest first
    std::vector<int>        m_sources;                  // where each eye was in the list
    std::vector<int>        m_places;                   // and where those of the list are now, or -1
    std::vector<int>        m_containers;               // the one in the list that it lies inside of, or -1
    std::vector<float>      m_depths;                   // and how far it can go until it comes out
    float                   m_waySin[c_cWays];          // the way around
    float                   m_wayCos[c_cWays];

    // the body that is being made. In separate rows, so that four are worked out at once
    float                   m_x[c_cMostPoints + 4] = {}, m_y[c_cMostPoints + 4] = {}, m_z[c_cMostPoints + 4] = {};
    float                   m_strengths[c_cMostPoints];
    float                   m_borders[c_cMostPoints + 4];   // to the nearest other body: above 0 is outside
    int                     m_drawn[c_cMostPoints];     // where a point is in the mesh, or -1
    int                     m_cAllOthers = 0;
    int                     m_cLargerOthers = 0;        // how many of them see farther
    int                     m_cOthers = 0;              // those that take something away from what is being made now
    int                     m_iBody = 0;                // counts what was made
    Crossing                m_crossings[c_cMostCrossings] = {};  // the last ones. Two triangles meet at each
    RadarSpot               m_center = {};              // what its points are seen from

    // As many as a round line of this size needs to look round. c_cWays can be divided by all of these, and all of these by four.
    static int GetPieces(float radiusPixels, float perPixel)
    {
        const float wanted = perPixel * std::sqrt(std::max(radiusPixels, 1.0f));
        for (const int cPieces : { 12, 16, 20, 24, 32, 40, 48, 64, 80 })
        {
            if (wanted <= 1.1f * cPieces)
                return cPieces;
        }
        return c_cMostPieces;
    }

    RadarSpot GetSpot(int i) const
    {
        return { m_x[i], m_y[i], m_z[i] };
    }

    void SetPoint(int i, const RadarSpot& spot, float strength)
    {
        m_x[i] = spot.x;
        m_y[i] = spot.y;
        m_z[i] = spot.z;
        m_strengths[i] = strength;
    }

    void SetOthers(bool bOnlyLarger)
    {
        m_cOthers = bOnlyLarger ? m_cLargerOthers : m_cAllOthers;
        ++m_iBody;
    }

    void FindOthers(int iEye)
    {
        const RadarEye& eye = m_eyes[iEye];
        m_others.clear();
        m_cAllOthers = m_cLargerOthers = 0;
        for (int iOther = 0; iOther < (int)m_eyes.size(); ++iOther)
        {
            const RadarEye& other = m_eyes[iOther];
            const float reach = eye.range + other.range;
            if (iOther == iEye || GetSquare(eye, other) >= reach * reach)
                continue;
            const int j = m_cAllOthers++ % 4;
            if (j == 0)
                m_others.push_back(Four{ {}, {}, {}, {}, {}, {}, {}, {}, { -1, -1, -1, -1 } });
            Four& four = m_others.back();
            four.iEyes[j] = iOther;
            four.x[j] = other.x;
            four.y[j] = other.y;
            four.z[j] = other.z;
            four.backX[j] = other.backX;
            four.backY[j] = other.backY;
            four.backZ[j] = other.backZ;
            four.square[j] = other.range * other.range;
            four.half[j] = 0.5f / other.range;
            m_cLargerOthers += iOther < iEye;
        }
    }

    static float GetSquare(const RadarEye& a, const RadarEye& b)
    {
        const RadarSpot way = { a.x - b.x, a.y - b.y, a.z - b.z };
        return way * way;
    }

    // GetRadarBorder for four at once, already as seen from the eye
    static __m128 GetBorders(__m128 x, __m128 y, __m128 z, __m128 backX, __m128 backY, __m128 backZ, __m128 square, __m128 half)
    {
        const __m128 back = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, backX), _mm_mul_ps(y, backY)), _mm_mul_ps(z, backZ));
        const __m128 behind = _mm_max_ps(back, _mm_setzero_ps());
        const __m128 far2 = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z));
        return _mm_mul_ps(_mm_sub_ps(_mm_add_ps(far2, _mm_mul_ps(_mm_set1_ps(15.0f), _mm_mul_ps(behind, behind))), square), half);
    }

    void FindBorders(int cPoints)
    {
        std::fill_n(m_borders, cPoints, 1.0e9f);
        for (int iOther = 0; iOther < m_cOthers; ++iOther)
        {
            const RadarEye& eye = m_eyes[m_others[iOther / 4].iEyes[iOther % 4]];
            const __m128 eyeX = _mm_set1_ps(eye.x), eyeY = _mm_set1_ps(eye.y), eyeZ = _mm_set1_ps(eye.z);
            const __m128 backX = _mm_set1_ps(eye.backX), backY = _mm_set1_ps(eye.backY), backZ = _mm_set1_ps(eye.backZ);
            const __m128 square = _mm_set1_ps(eye.range * eye.range), half = _mm_set1_ps(0.5f / eye.range);
            for (int i = 0; i < cPoints; i += 4)    // the rows are long enough for the last ones
            {
                const __m128 x = _mm_sub_ps(_mm_loadu_ps(m_x + i), eyeX), y = _mm_sub_ps(_mm_loadu_ps(m_y + i), eyeY);
                const __m128 z = _mm_sub_ps(_mm_loadu_ps(m_z + i), eyeZ);
                const __m128 borders = GetBorders(x, y, z, backX, backY, backZ, square, half);
                _mm_storeu_ps(m_borders + i, _mm_min_ps(borders, _mm_loadu_ps(m_borders + i)));
            }
        }
    }

    // The other body that a spot lies in deepest, if it's deeper than that. Otherwise -1
    int GetDeepest(const RadarSpot& spot, float border) const
    {
        const __m128 spotX = _mm_set1_ps(spot.x), spotY = _mm_set1_ps(spot.y), spotZ = _mm_set1_ps(spot.z);
        int iDeepest = -1;
        for (int i = 0; i < m_cOthers; i += 4)
        {
            const Four& four = m_others[i / 4];
            const __m128 borders = GetBorders(
                _mm_sub_ps(spotX, _mm_loadu_ps(four.x)), _mm_sub_ps(spotY, _mm_loadu_ps(four.y)), _mm_sub_ps(spotZ, _mm_loadu_ps(four.z)),
                _mm_loadu_ps(four.backX), _mm_loadu_ps(four.backY), _mm_loadu_ps(four.backZ), _mm_loadu_ps(four.square), _mm_loadu_ps(four.half));
            if (!_mm_movemask_ps(_mm_cmplt_ps(borders, _mm_set1_ps(border))))
                continue;
            float each[4];
            _mm_storeu_ps(each, borders);
            for (int j = 0; j < 4; ++j)
            {
                if (each[j] < border && i + j < m_cOthers)
                {
                    border = each[j];
                    iDeepest = four.iEyes[j];
                }
            }
        }
        return iDeepest;
    }

    int AddPoint(RadarMesh& mesh, const RadarSpot& spot, float strength) const
    {
        mesh.points[mesh.cPoints] = { spot - m_center, strength };
        return mesh.cPoints++;
    }

    // How far to go from a point outside of an eye's body to one inside until it begins, from 0 to 1
    static float GetWayIn(const RadarEye& eye, const RadarSpot& out, const RadarSpot& way)
    {
        const RadarSpot from = { out.x - eye.x, out.y - eye.y, out.z - eye.z }, back = { eye.backX, eye.backY, eye.backZ };
        const float fromBack = from * back, wayBack = way * back;
        float a = way * way, b = from * way, c = from * from - eye.range * eye.range;
        float at = (-b - std::sqrt(std::max(b * b - a * c, 0.0f))) / a;
        if (c < 0.0f || fromBack + at * wayBack > 0.0f)     // it comes from behind the ship
        {
            a += 15.0f * wayBack * wayBack;
            b += 15.0f * fromBack * wayBack;
            c += 15.0f * fromBack * fromBack;
            at = (-b - std::sqrt(std::max(b * b - a * c, 0.0f))) / a;
        }
        return std::min(std::max(at, 0.0f), 1.0f);
    }

    int AddCrossing(RadarMesh& mesh, int iOut, int iIn)
    {
        Crossing& known = m_crossings[(iOut * 7 + iIn) % c_cMostCrossings];
        if (known.iBody == m_iBody && known.iOut == iOut && known.iIn == iIn)
            return known.iPoint;

        const RadarSpot out = GetSpot(iOut), way = GetSpot(iIn) - out;
        float at = 1.0f;
        for (int iTry = 0; iTry < 4; ++iTry)
        {
            // the body that this end lies in deepest, and then the one that lies before it
            const int iDeepest = GetDeepest(out + way * at, iTry ? -1.0f : 1.0e9f);
            if (iDeepest == -1)
                break;
            at *= GetWayIn(m_eyes[iDeepest], out, way * at);
        }
        known = { m_iBody, iOut, iIn, AddPoint(mesh, out + way * at, m_strengths[iOut] + (m_strengths[iIn] - m_strengths[iOut]) * at) };
        return known.iPoint;
    }

    static void AddTriangle(RadarMesh& mesh, int i1, int i2, int i3)
    {
        unsigned short* const pCorners = mesh.corners.data() + mesh.cCorners;
        pCorners[0] = (unsigned short)i1;
        pCorners[1] = (unsigned short)i2;
        pCorners[2] = (unsigned short)i3;
        mesh.cCorners += 3;
    }

    // The part of the triangle that lies outside of the others
    void AddCutTriangle(RadarMesh& mesh, int i1, int i2, int i3)
    {
        const int drawn1 = m_drawn[i1], drawn2 = m_drawn[i2], drawn3 = m_drawn[i3];
        if ((drawn1 & drawn2 & drawn3) < 0)     // all of it is inside: -1 has the sign, and only -1
            return;
        if ((drawn1 | drawn2 | drawn3) >= 0)
            return AddTriangle(mesh, drawn1, drawn2, drawn3);

        // so that the first one is alone on its side
        if ((drawn1 >= 0) == (drawn3 >= 0))
            return AddCutTriangle(mesh, i2, i3, i1);
        if ((drawn1 >= 0) == (drawn2 >= 0))
            return AddCutTriangle(mesh, i3, i1, i2);
        if (drawn1 >= 0)
        {
            const int i12 = AddCrossing(mesh, i1, i2), i13 = AddCrossing(mesh, i1, i3);
            AddTriangle(mesh, drawn1, i12, i13);
            return;
        }
        const int i21 = AddCrossing(mesh, i2, i1), i31 = AddCrossing(mesh, i3, i1);
        AddTriangle(mesh, i21, drawn2, drawn3);
        AddTriangle(mesh, i21, drawn3, i31);
    }

    void AddPoints(RadarMesh& mesh, int cPoints)
    {
        FindBorders(cPoints);
        for (int i = 0; i < cPoints; ++i)
            m_drawn[i] = m_borders[i] > 0.0f ? AddPoint(mesh, GetSpot(i), m_strengths[i]) : -1;
    }

    // Between two rings of points. The inner one has as many as the outer one, or half as many, or is only one point
    void AddBand(RadarMesh& mesh, int iOuter, int cOuter, int iInner, int cInner)
    {
        int i1 = iOuter + cOuter - 1, j1 = iInner + cInner - 1;
        for (int i = 0; i < cOuter; ++i)
        {
            const int i2 = iOuter + i;
            const int j2 = cInner == 1 || (cInner < cOuter && i % 2) ? j1 : cInner < cOuter ? iInner + i / 2 : iInner + i;
            // most of them are drawn whole or not at all
            const int drawnI1 = m_drawn[i1], drawnI2 = m_drawn[i2], drawnJ1 = m_drawn[j1], drawnJ2 = m_drawn[j2];
            if ((drawnI1 | drawnI2 | drawnJ1 | drawnJ2) >= 0)
            {
                AddTriangle(mesh, drawnI1, drawnI2, drawnJ1);
                if (j1 != j2)
                    AddTriangle(mesh, drawnI2, drawnJ2, drawnJ1);
            }
            else if ((drawnI1 & drawnI2 & drawnJ1 & drawnJ2) >= 0)
            {
                AddCutTriangle(mesh, i1, i2, j1);
                if (j1 != j2)
                    AddCutTriangle(mesh, i2, j2, j1);
            }
            i1 = i2;
            j1 = j2;
        }
    }

    // The side of a body that is turned to the camera. A body is a ball of size 1 that is pushed flat behind a ship, and all of this is
    // worked out on the ball, where the ways to the rim are circles. Nothing if the camera is inside.
    void AddSkin(RadarMesh& mesh, int iEye, const RadarCamera& camera, const RadarLook& look)
    {
        const RadarEye& eye = m_eyes[iEye];
        const RadarSpot center = { eye.x, eye.y, eye.z }, back = { eye.backX, eye.backY, eye.backZ };
        if (GetRadarBorder(eye, camera.position) < 0.001f * eye.range)
            return;

        const RadarSpot to = (camera.position - center) * (1.0f / eye.range);
        const float toBack = to * back;
        const bool bShip = back * back > 0.0f, bFromBehind = toBack > 0.0f;
        // where the camera is for a ball that isn't pushed flat: once for the half that it looks at, and once for the other one
        const RadarSpot toStretched = to + back * (3.0f * toBack);
        const RadarSpot toThis = bFromBehind ? toStretched : to, toOther = bFromBehind ? to : toStretched;
        const float distance = std::sqrt(toThis * toThis);
        const RadarSpot middle = toThis * (1.0f / distance);
        // two ways on the ball that stand on it
        const RadarSpot aside = std::fabs(middle.z) < 0.7f ? RadarSpot{ -middle.y, middle.x, 0.0f } : RadarSpot{ 0.0f, -middle.z, middle.y };
        const RadarSpot right = aside * (1.0f / std::sqrt(aside * aside));
        const RadarSpot up = { middle.y * right.z - middle.z * right.y, middle.z * right.x - middle.x * right.z, middle.x * right.y - middle.y * right.x };

        const float radiusPixels = camera.pixels / std::sqrt(to * to);
        const int cPieces = GetPieces(radiusPixels, bShip ? 3.2f : 2.6f);
        const int cStep = c_cWays / cPieces;

        // the rim: how far to go from the middle on each way, as cosine and sine
        RadarSpot ways[c_cMostPieces];
        float rimCos[c_cMostPieces], rimSin[c_cMostPieces];
        float mostCos = -1.0f;
        const float thisCos = 1.0f / distance, thisSin = std::sqrt(std::max(1.0f - thisCos * thisCos, 0.0f));
        const float middleBack = middle * back, middleOther = middle * toOther;
        for (int i = 0; i < cPieces; ++i)
        {
            const RadarSpot way = right * m_wayCos[i * cStep] + up * m_waySin[i * cStep];
            float cosine = thisCos, sine = thisSin;
            if (bShip && (cosine * middleBack + sine * (way * back) > 0.0f) != bFromBehind)
            {
                const float wayOther = way * toOther, square = middleOther * middleOther + wayOther * wayOther;
                const float rest = std::sqrt(std::max(square - 1.0f, 0.0f));
                cosine = (middleOther - wayOther * rest) / square;
                sine = (wayOther + middleOther * rest) / square;
            }
            ways[i] = way;
            rimCos[i] = cosine;
            rimSin[i] = sine;
            mostCos = std::max(mostCos, cosine);
        }

        // three rings, by how far they are from the rim on the ball
        const float least = std::acos(std::min(mostCos, 1.0f));
        const float line = std::min(std::sqrt(2.0f * look.rimPixels / std::max(radiusPixels, 1.0f)), 0.4f * least);
        const float fromRim[] = { 0.0f, line, std::min(line + 0.4f * least, 0.8f * least) };
        const float strengths[] = { look.rim, look.rimInside, 0.0f };
        for (int iRing = 0; iRing < 3; ++iRing)
        {
            const float cosine = std::cos(fromRim[iRing]), sine = std::sin(fromRim[iRing]);
            const int cEach = iRing == 2 ? 2 : 1;
            for (int i = 0; i < cPieces / cEach; ++i)
            {
                const int iWay = i * cEach;
                const float along = rimCos[iWay] * cosine + rimSin[iWay] * sine, across = rimSin[iWay] * cosine - rimCos[iWay] * sine;
                const RadarSpot on = middle * along + ways[iWay] * across;
                SetPoint(iRing * cPieces + i, center + (on - back * (0.75f * std::max(on * back, 0.0f))) * eye.range, strengths[iRing]);
            }
        }

        SetOthers(false);
        AddPoints(mesh, 2 * cPieces + cPieces / 2);
        AddBand(mesh, 0, cPieces, cPieces, cPieces);
        AddBand(mesh, cPieces, cPieces, 2 * cPieces, cPieces / 2);
    }

    // The cut through a body at the height of the ground, and the line around it
    void AddGround(RadarMesh& mesh, int iEye, float zGround, const RadarCamera& camera, const RadarLook& look)
    {
        const RadarEye& eye = m_eyes[iEye];
        const float height = zGround - eye.z;
        const float flat = eye.backX * eye.backX + eye.backY * eye.backY;
        const RadarSpot middle = GetRadarGroundMiddle(eye, zGround, flat);
        if (GetRadarBorder(eye, middle) >= 0.0f)
            return;

        const RadarSpot from = { middle.x - eye.x, middle.y - eye.y, height };
        const float fromBack = from.x * eye.backX + from.y * eye.backY + from.z * eye.backZ;
        const RadarSpot sight = middle - camera.position;
        const float pixels = camera.pixels / std::max(std::sqrt(sight * sight), 1.0f);
        const int cPieces = GetPieces(eye.range * pixels, flat > 0.0f ? 3.2f : 2.4f);
        const int cStep = c_cWays / cPieces;
        for (int i = 0; i < cPieces; ++i)
        {
            const float x = m_wayCos[i * cStep], y = m_waySin[i * cStep];
            const float back = x * eye.backX + y * eye.backY;
            const float along = from.x * x + from.y * y, square = from * from - eye.range * eye.range;
            float length = -along + std::sqrt(std::max(along * along - square, 0.0f));
            if (fromBack + length * back > 0.0f)
            {
                const float a = 1.0f + 15.0f * back * back, b = along + 15.0f * fromBack * back, c = square + 15.0f * fromBack * fromBack;
                length = (-b + std::sqrt(std::max(b * b - a * c, 0.0f))) / a;
            }
            const float inner = std::max(length - look.linePixels / pixels, 0.0f);
            SetPoint(i, { middle.x + length * x, middle.y + length * y, zGround }, look.groundLine);
            SetPoint(cPieces + i, { middle.x + inner * x, middle.y + inner * y, zGround }, look.groundLine);
        }
        SetOthers(false);
        AddPoints(mesh, 2 * cPieces);
        AddBand(mesh, 0, cPieces, cPieces, cPieces);

        // The ground of two that overlap belongs to the one that sees farther, which comes first. The ring halfway to the middle is there because
        // a triangle with its corners in three others can have a hole in it that is lit by none of them. If it meets no other, it ends under its
        // line all around, and half as many pieces are enough.
        SetOthers(true);
        const int cEach = m_cAllOthers ? 1 : 2, cOuter = cPieces / cEach, cHalf = m_cOthers ? cOuter / 2 : 0;
        for (int i = 0; i < cOuter; ++i)
            SetPoint(i, GetSpot(cEach * i), look.ground);
        for (int i = 0; i < cHalf; ++i)
            SetPoint(cOuter + i, (GetSpot(2 * i) + middle) * 0.5f, look.ground);
        SetPoint(cOuter + cHalf, middle, look.ground);
        AddPoints(mesh, cOuter + cHalf + 1);
        if (cHalf)
            AddBand(mesh, 0, cOuter, cOuter, cHalf);
        AddBand(mesh, cHalf ? cOuter : 0, cHalf ? cHalf : cOuter, cOuter + cHalf, 1);
    }

public:
    RadarShapes()
    {
        for (int i = 0; i < c_cWays; ++i)
        {
            const float angle = 6.2831853f * i / c_cWays;
            m_waySin[i] = std::sin(angle);
            m_wayCos[i] = std::cos(angle);
        }
    }

    void SetEyes(const std::vector<RadarEye>& eyes)
    {
        m_sources.resize(eyes.size());
        for (size_t i = 0; i < eyes.size(); ++i)
            m_sources[i] = (int)i;
        m_places.assign(eyes.size(), -1);
        m_containers.assign(eyes.size(), -1);
        m_depths.assign(eyes.size(), 0.0f);
        std::stable_sort(m_sources.begin(), m_sources.end(), [&eyes](int a, int b) { return eyes[a].range > eyes[b].range; });
        m_eyes.clear();

        // one that lies inside another one adds nothing. Two at the same place are one
        size_t cKept = 0;
        for (size_t iEye = 0; iEye < eyes.size(); ++iEye)
        {
            const RadarEye& eye = eyes[m_sources[iEye]];
            bool bInside = !(eye.range > 0.0f);
            for (size_t i = 0; i < cKept && !bInside; ++i)
            {
                const RadarEye& other = m_eyes[i];
                const bool bBall = other.backX == 0.0f && other.backY == 0.0f && other.backZ == 0.0f;
                const float room = (bBall ? other.range : other.range / 4.0f) - eye.range, away = GetSquare(eye, other);
                bInside = other == eye || (room >= 0.0f && away <= room * room);
                if (bInside)
                {
                    m_containers[m_sources[iEye]] = m_sources[i];
                    m_depths[m_sources[iEye]] = std::max(room - std::sqrt(away), 0.0f);
                }
            }
            if (bInside)
                continue;
            m_eyes.push_back(eye);
            m_places[m_sources[iEye]] = (int)cKept;
            m_sources[cKept++] = m_sources[iEye];
        }
    }

    // Those that show, without the ones inside others
    const std::vector<RadarEye>& GetEyes() const { return m_eyes; }

    // Whether the body that was made last reaches into others
    bool HasOthers() const { return m_cAllOthers > 0; }

    // For one of the list: what it lies inside of, or -1, and how far it can go until it comes out
    int GetContainer(int iEye) const    { return m_containers[iEye]; }
    float GetDepth(int iEye) const      { return m_depths[iEye]; }

    // The skin of one of the list, or its cut at the height of the ground. For that, the camera only decides how wide the line around it is.
    // Nothing if it lies inside another one.
    void Make(RadarMesh& mesh, int iEye, bool bGround, const RadarCamera& camera, float zGround, const RadarLook& look)
    {
        mesh.cPoints = mesh.cCorners = 0;
        mesh.points.resize(c_cMostEach);
        mesh.corners.resize(c_cMostEach);
        const int i = m_places[iEye];
        if (i == -1)
            return;
        m_center = { m_eyes[i].x, m_eyes[i].y, bGround ? zGround : m_eyes[i].z };
        FindOthers(i);
        if (bGround)
            AddGround(mesh, i, zGround, camera, look);
        else
            AddSkin(mesh, i, camera, look);
    }
};

// All bodies, from one frame to the next. Making them all in every frame would take too long, and nobody would see the difference. So a body
// flies and turns along with its ship, and is made again when it would look wrong otherwise: where it meets others, because one of them moved, or
// at its rim, because the camera sees it from another side. What looks most wrong comes first, and only a few are made at once.
class RadarBodies
{
private:
    static const int c_cMostMade = 5;           // skins and grounds
    static const int c_cMostMadeFast = 10;      // while a lot changes, as when the camera turns quickly
    static constexpr float c_secondsMade = 1.0f / 60.0f;
    static constexpr float c_errorFast = 4000.0f;   // in pixels that are wrong
    static constexpr float c_errorMost = 1.0e9f;
    static constexpr float c_never = 1.0e30f;

    // The skin of a body, or its ground
    struct Part
    {
        std::vector<RadarPoint>     points;
        std::vector<unsigned short> corners;
        RadarEye                    eye;        // as it was when this was made
        RadarSpot                   toCamera;   // of length 1
        float                       distance;
        bool                        bAround;    // whether the camera was inside
        bool                        bCut;       // whether the ground cut the body, even inside another one
        bool                        bMeets;     // whether it reaches into others
        float                       rockGap;    // how far to go before a rock can shade this skin
        float                       path;       // m_paths of its own eye
        std::vector<float>          limits;     // what m_paths of the others can come to before it matters here
    };

    // How a body has turned since then: where the three directions point now
    struct Turn
    {
        RadarSpot x, y, z;
        bool bTurned;
        bool bFailed;
    };

    RadarShapes             m_shapes;
    RadarMesh               m_mesh;
    std::vector<ScanRock>   m_scanRocks;
    std::vector<RadarEye>   m_eyes;
    RadarCamera             m_camera;
    float                   m_pixels = 0.0f;    // the camera's, when everything was made. They differ a little in every frame
    RadarLook               m_look;
    float                   m_zGround = 0.0f;
    std::vector<Part>       m_parts;            // the grounds, and then the skins
    std::vector<float>      m_paths;            // how far each eye has come, with how far its turns move its rim. Its length can be divided by four
    std::vector<std::pair<float, int>> m_errors;
    float                   m_seconds = 0.0f;   // since parts were made
    bool                    m_bAll = true;
    int                     m_cMade = 0;

    static RadarSpot GetPlace(const RadarEye& eye)  { return { eye.x, eye.y, eye.z }; }
    static RadarSpot GetBack(const RadarEye& eye)   { return { eye.backX, eye.backY, eye.backZ }; }

    // Whether each is still the one of the same ship, base or probe. If one goes and another comes at once, there are as many as before.
    bool AreSameEyes(const std::vector<RadarEye>& eyes) const
    {
        if (eyes.size() != m_eyes.size())
            return false;
        for (size_t i = 0; i < eyes.size(); ++i)
        {
            const RadarSpot way = GetPlace(eyes[i]) - GetPlace(m_eyes[i]);
            if (eyes[i].range != m_eyes[i].range || way * way > 300.0f * 300.0f)
                return false;
        }
        return true;
    }

    // From one direction to another one
    static Turn GetTurn(const RadarSpot& a, const RadarSpot& b, bool bFlat)
    {
        Turn turn = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, false, false };
        if (a.x == b.x && a.y == b.y && a.z == b.z)
            return turn;
        if (bFlat)
        {
            const float cosine = a.x * b.x + a.y * b.y, sine = a.x * b.y - a.y * b.x, length = std::sqrt(cosine * cosine + sine * sine);
            if (length < 0.05f)
            {
                turn.bFailed = true;
                return turn;
            }
            turn.x = { cosine / length, sine / length, 0.0f };
            turn.y = { -sine / length, cosine / length, 0.0f };
        }
        else
        {
            const RadarSpot v = { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
            const float cosine = a * b;
            if (cosine < -0.9f)
            {
                turn.bFailed = true;
                return turn;
            }
            const float by = 1.0f / (1.0f + cosine);
            turn.x = { cosine + by * v.x * v.x, by * v.x * v.y + v.z, by * v.x * v.z - v.y };
            turn.y = { by * v.x * v.y - v.z, cosine + by * v.y * v.y, by * v.y * v.z + v.x };
            turn.z = { by * v.x * v.z + v.y, by * v.y * v.z - v.x, cosine + by * v.z * v.z };
        }
        turn.bTurned = true;
        return turn;
    }

    // A ball looks the same from all sides, so its skin goes on facing the camera, and its rim stays exact. A ship's turns with the ship. The ground
    // lies flat and only turns around.
    static Turn GetTurn(const Part& part, const RadarEye& eye, const RadarSpot& toCamera, bool bGround)
    {
        const bool bBall = eye.backX == 0.0f && eye.backY == 0.0f && eye.backZ == 0.0f;
        if (bBall && !bGround)
            return GetTurn(part.toCamera, toCamera, false);
        return GetTurn(GetBack(part.eye), GetBack(eye), bGround);
    }

    bool IsAround(const RadarEye& eye) const
    {
        return GetRadarBorder(eye, m_camera.position) < 0.001f * eye.range;
    }

    bool CutsGround(const RadarEye& eye) const
    {
        const float height = m_zGround - eye.z;
        if (std::fabs(height) >= eye.range)
            return false;
        if (height * eye.backZ <= 0.0f)
            return true;
        const float flat = eye.backX * eye.backX + eye.backY * eye.backY;
        return GetRadarBorder(eye, GetRadarGroundMiddle(eye, m_zGround, flat)) < 0.0f;
    }

    void MakePart(int iPart)
    {
        const int cEyes = (int)m_eyes.size(), iEye = iPart % cEyes;
        const bool bGround = iPart < cEyes;
        const RadarEye& eye = m_eyes[iEye];
        Part& part = m_parts[iPart];
        m_shapes.Make(m_mesh, iEye, bGround, m_camera, m_zGround, m_look);
        part.points.assign(m_mesh.points.begin(), m_mesh.points.begin() + m_mesh.cPoints);
        part.corners.assign(m_mesh.corners.begin(), m_mesh.corners.begin() + m_mesh.cCorners);
        part.rockGap = c_never;
        if (!bGround && !m_scanRocks.empty() && !part.points.empty())
        {
            const RadarSpot place = GetPlace(eye);
            for (const ScanRock& rock : m_scanRocks)
            {
                const RadarSpot center = { rock.center.x, rock.center.y, rock.center.z };
                const RadarSpot way = center - place;
                part.rockGap = std::min(part.rockGap, std::max(0.0f, std::sqrt(way * way) - eye.range));
            }

            ScanSkin skin;
            skin.vertices.reserve(part.points.size());
            for (const RadarPoint& point : part.points)
            {
                const RadarSpot at = place + point.spot;
                skin.vertices.push_back({ { at.x, at.y, at.z }, point.strength });
            }
            skin.corners.swap(part.corners);
            ShadeScanSkin(skin, eye, m_eyes, m_scanRocks);
            part.corners.swap(skin.corners);
            const size_t original = part.points.size();
            part.points.resize(skin.vertices.size());
            for (size_t i = 0; i < skin.vertices.size(); ++i)
            {
                const ScanVertex& v = skin.vertices[i];
                if (i >= original)
                    part.points[i].spot = RadarSpot{ v.point.x, v.point.y, v.point.z } - place;
                part.points[i].strength = v.strength;
            }
        }
        part.eye = eye;
        const RadarSpot to = m_camera.position - GetPlace(eye);
        part.distance = std::max(std::sqrt(to * to), 1.0f);
        part.toCamera = to * (1.0f / part.distance);
        part.bAround = IsAround(eye);
        part.bCut = bGround && CutsGround(eye);
        part.path = m_paths[iEye];
        part.bMeets = m_shapes.GetContainer(iEye) == -1 && m_shapes.HasOthers();
        ++m_cMade;

        part.limits.assign(m_paths.size(), c_never);
        const int iContainer = m_shapes.GetContainer(iEye);
        if (iContainer != -1)
        {
            part.limits[iContainer] = m_paths[iContainer] + m_shapes.GetDepth(iEye);
            return;
        }
        for (int i = 0; i < cEyes; ++i)
        {
            if (i == iEye)
                continue;
            const RadarSpot way = GetPlace(m_eyes[i]) - GetPlace(eye);
            const float away = std::sqrt(way * way);
            // Even an eye inside another can light a hole in its skin.
            const float depth = part.rockGap == 0.0f ? 0.0f : m_shapes.GetDepth(i);
            part.limits[i] = m_paths[i] + std::max(std::max(away - eye.range - m_eyes[i].range, depth), 0.0f);
        }
    }

    // About how many pixels would be wrong now if it only moved and turned along. 0 if nobody would see it
    float GetError(int iPart) const
    {
        const int cEyes = (int)m_eyes.size(), iEye = iPart % cEyes;
        const bool bGround = iPart < cEyes;
        const RadarEye& eye = m_eyes[iEye];
        const Part& part = m_parts[iPart];
        if (bGround)
        {
            if (CutsGround(eye) != part.bCut)
                return c_errorMost;
            if (!part.bCut)
                return 0.0f;
            if (!part.points.empty() && GetTurn(GetBack(part.eye), GetBack(eye), true).bFailed)
                return c_errorMost;
        }

        // Where it meets others. How far they and it have come is at most how far the seam has moved, and mostly it's much less
        __m128 most = _mm_set1_ps(-c_never);
        for (size_t i = 0; i < m_paths.size(); i += 4)
            most = _mm_max_ps(most, _mm_sub_ps(_mm_loadu_ps(m_paths.data() + i), _mm_loadu_ps(part.limits.data() + i)));
        float each[4];
        _mm_storeu_ps(each, most);
        float moved = std::max(std::max(std::max(each[0], each[1]), std::max(each[2], each[3])) + m_paths[iEye] - part.path, 0.0f);

        if (part.rockGap < c_never)
            moved = std::max(moved, m_paths[iEye] - part.path - part.rockGap);

        const RadarSpot to = m_camera.position - GetPlace(eye);
        const float distance = std::max(std::sqrt(to * to), 1.0f);
        const float perUnit = m_camera.pixels / std::max(distance, 0.3f * eye.range);
        const bool bAround = IsAround(eye), bEmpty = m_shapes.GetContainer(iEye) != -1 && part.points.empty();
        if (!bGround && !bEmpty && (bAround || part.bAround))
            return bAround == part.bAround ? 0.0f : c_errorMost;

        float off = 0.0f;       // its line, in pixels
        const float radiusPixels = bGround || bEmpty ? eye.range * perUnit
            : m_camera.pixels * eye.range / std::sqrt(std::max(distance * distance - eye.range * eye.range, 0.01f * eye.range * eye.range));
        if (!bEmpty)
        {
            // lines get wider when the camera comes nearer
            off = (bGround ? m_look.linePixels : m_look.rimPixels) * std::fabs(distance / part.distance - 1.0f);
            if (bGround)
            {
                const float height = std::fabs(m_zGround - eye.z), wide = std::sqrt(std::max(eye.range * eye.range - height * height, 0.0f));
                const float up = std::fabs(eye.z - part.eye.z) * height / std::max(wide, 0.1f * eye.range);
                off += 0.5f * (up + std::fabs(eye.backZ - part.eye.backZ) * eye.range) * perUnit;
            }
            else
            {
                const RadarSpot toCamera = to * (1.0f / distance);
                const bool bBall = eye.backX == 0.0f && eye.backY == 0.0f && eye.backZ == 0.0f;
                if (bBall)
                {
                    const RadarSpot aside = toCamera - part.toCamera;
                    if (part.bMeets || part.rockGap == 0.0f)
                        moved += std::sqrt(aside * aside) * eye.range;
                }
                else
                {
                    // seen from another side, the line around it is wider at one end and thinner at the other
                    const Turn turn = GetTurn(part, eye, toCamera, false);
                    if (turn.bFailed)
                        return c_errorMost;
                    const RadarSpot aside = toCamera - (turn.x * part.toCamera.x + turn.y * part.toCamera.y + turn.z * part.toCamera.z);
                    off += std::sqrt(aside * aside * 2.0f * m_look.rimPixels * radiusPixels);
                }
            }
        }
        const float movedPixels = moved * perUnit;
        if (movedPixels < 3.0f && off < 0.4f)
            return 0.0f;
        // The line goes all around, and at a seam only its ends are wrong, and a little of the light inside. But ends that stick out far are seen
        return off * 3.0f * radiusPixels + movedPixels * (4.0f + 0.05f * radiusPixels) * (1.0f + movedPixels / 8.0f);
    }

public:
    // The points of all parts for DrawTriangles, up to iFirstSkin the grounds
    int cPoints = 0, cCorners = 0, iFirstSkin = 0;

    // Everything is made again the next time
    void Forget() { m_bAll = true; }

    void SetScanRocks(const std::vector<ScanRock>& rocks)
    {
        if (rocks != m_scanRocks)
        {
            m_scanRocks = rocks;
            Forget();
        }
    }

    // How many showed when something was made last, without the ones inside others
    size_t GetEyeCount() const { return m_shapes.GetEyes().size(); }

    // How many skins and grounds were made so far
    int GetMade() const { return m_cMade; }

    void Update(const std::vector<RadarEye>& eyes, const RadarCamera& camera, float zGround, const RadarLook& look, float seconds)
    {
        const bool bAll = m_bAll || zGround != m_zGround || look.rimPixels != m_look.rimPixels || look.linePixels != m_look.linePixels
            || std::fabs(camera.pixels - m_pixels) > 0.02f * m_pixels || !AreSameEyes(eyes);
        m_bAll = false;
        m_camera = camera;
        m_look = look;
        m_zGround = zGround;
        m_seconds += seconds;
        const int cParts = 2 * (int)eyes.size();
        if (bAll)
        {
            m_eyes = eyes;
            m_pixels = camera.pixels;
            m_paths.assign((eyes.size() + 3) / 4 * 4, 0.0f);
            m_parts.resize(cParts);
            m_shapes.SetEyes(m_eyes);
            for (int iPart = 0; iPart < cParts; ++iPart)
                MakePart(iPart);
            m_seconds = 0.0f;
            return;
        }

        float longest = 0.0f;
        for (size_t i = 0; i < eyes.size(); ++i)
        {
            const RadarSpot way = GetPlace(eyes[i]) - GetPlace(m_eyes[i]), turned = GetBack(eyes[i]) - GetBack(m_eyes[i]);
            const float square = way * way, turnedSquare = turned * turned;
            if (square + turnedSquare > 0.0f)
                m_paths[i] += std::sqrt(square) + std::sqrt(turnedSquare) * eyes[i].range;
            longest = std::max(longest, m_paths[i]);
        }
        m_eyes = eyes;
        if (longest > 1.0e5f)       // so that they stay exact in a long match
        {
            for (int iPart = 0; iPart < cParts; ++iPart)
            {
                Part& part = m_parts[iPart];
                part.path -= m_paths[iPart % (cParts / 2)];
                for (size_t i = 0; i < m_paths.size(); ++i)
                    part.limits[i] -= m_paths[i];
            }
            std::fill(m_paths.begin(), m_paths.end(), 0.0f);
        }

        if (m_seconds < 0.97f * c_secondsMade)
            return;
        m_seconds = std::min(m_seconds - c_secondsMade, c_secondsMade);
        m_errors.clear();
        for (int iPart = 0; iPart < cParts; ++iPart)
        {
            const float error = GetError(iPart);
            if (error > 0.0f)
                m_errors.push_back({ -error, iPart });
        }
        if (m_errors.empty())
            return;
        size_t cMake = c_cMostMade;
        if (m_errors.size() > cMake)
        {
            const size_t cMost = std::min(m_errors.size(), (size_t)c_cMostMadeFast);
            std::partial_sort(m_errors.begin(), m_errors.begin() + cMost, m_errors.end());
            while (cMake < cMost && -m_errors[cMake].first > c_errorFast)
                ++cMake;
        }
        m_shapes.SetEyes(m_eyes);
        for (size_t i = 0; i < m_errors.size() && i < cMake; ++i)
            MakePart(m_errors[i].second);
    }

    // Room is made with copies of the vertex, and of each only the place and how strong it is are written. So it has the color.
    template<class Vertex, class Index> void GetPoints(std::vector<Vertex>& vertices, std::vector<Index>& corners, const Vertex& vertex, bool skinsOnly = false)
    {
        const int cEyes = (int)m_eyes.size();
        const int first = skinsOnly ? cEyes : 0;
        size_t cAllPoints = 0, cAllCorners = 0;
        for (int iPart = first; iPart < (int)m_parts.size(); ++iPart)
        {
            const Part& part = m_parts[iPart];
            cAllPoints += part.points.size();
            cAllCorners += part.corners.size();
        }
        if (vertices.size() < cAllPoints)
            vertices.resize(cAllPoints + cAllPoints / 4, vertex);
        if (corners.size() < cAllCorners)
            corners.resize(cAllCorners + cAllCorners / 4);

        cPoints = cCorners = iFirstSkin = 0;
        for (int iPart = first; iPart < (int)m_parts.size(); ++iPart)
        {
            if (iPart == cEyes)
                iFirstSkin = cPoints;
            const Part& part = m_parts[iPart];
            const int cPart = (int)part.points.size(), cPartCorners = (int)part.corners.size();
            if (cPart == 0 || cPoints + cPart > 65535)      // a corner can't count farther
                continue;
            const bool bGround = iPart < cEyes;
            const RadarEye& eye = m_eyes[bGround ? iPart : iPart - cEyes];
            const RadarSpot place = { eye.x, eye.y, bGround ? m_zGround : eye.z };
            const __m128 at = _mm_setr_ps(place.x, place.y, place.z, 0.0f);
            Vertex* pvertex = vertices.data() + cPoints;
            const auto write = [&pvertex](__m128 point) {
                _mm_store_ss(&pvertex->x, point);
                _mm_store_ss(&pvertex->y, _mm_shuffle_ps(point, point, _MM_SHUFFLE(1, 1, 1, 1)));
                _mm_store_ss(&pvertex->z, _mm_movehl_ps(point, point));
                _mm_store_ss(&pvertex->a, _mm_shuffle_ps(point, point, _MM_SHUFFLE(3, 3, 3, 3)));
                ++pvertex;
            };
            const RadarSpot to = m_camera.position - GetPlace(eye);
            const Turn turn = GetTurn(part, eye, to * (1.0f / std::max(std::sqrt(to * to), 1.0f)), bGround);
            if (turn.bTurned)
            {
                const __m128 x = _mm_setr_ps(turn.x.x, turn.x.y, turn.x.z, 0.0f), y = _mm_setr_ps(turn.y.x, turn.y.y, turn.y.z, 0.0f);
                const __m128 z = _mm_setr_ps(turn.z.x, turn.z.y, turn.z.z, 0.0f), strength = _mm_setr_ps(0.0f, 0.0f, 0.0f, 1.0f);
                for (const RadarPoint& point : part.points)
                {
                    const __m128 xy = _mm_add_ps(_mm_mul_ps(x, _mm_set1_ps(point.spot.x)), _mm_mul_ps(y, _mm_set1_ps(point.spot.y)));
                    const __m128 rest = _mm_add_ps(_mm_mul_ps(z, _mm_set1_ps(point.spot.z)), _mm_mul_ps(strength, _mm_set1_ps(point.strength)));
                    write(_mm_add_ps(_mm_add_ps(xy, rest), at));
                }
            }
            else
            {
                for (const RadarPoint& point : part.points)
                    write(_mm_add_ps(_mm_loadu_ps(&point.spot.x), at));
            }

            // What is nearer or farther than everything else in the sector would be cut off. It moves on its line of sight, so it looks the same.
            const float middle = (m_camera.position - place) * m_camera.back, nearest = 1.01f * m_camera.nearest, farthest = 0.99f * m_camera.farthest;
            if (middle - eye.range < nearest || middle + eye.range > farthest)
            {
                for (Vertex* p = vertices.data() + cPoints; p != pvertex; ++p)
                {
                    const RadarSpot sight = RadarSpot{ p->x, p->y, p->z } - m_camera.position;
                    const float depth = -(sight * m_camera.back), seen = std::max(std::min(depth, farthest), nearest);
                    if (depth <= 0.0f || seen == depth)
                        continue;
                    const RadarSpot drawn = m_camera.position + sight * (seen / depth);
                    p->x = drawn.x;
                    p->y = drawn.y;
                    p->z = drawn.z;
                }
            }

            const unsigned short* pfrom = part.corners.data();
            Index* pto = corners.data() + cCorners;
            for (int i = 0; i < cPartCorners; ++i)
                pto[i] = (Index)(pfrom[i] + cPoints);
            cPoints += cPart;
            cCorners += cPartCorners;
        }
        if (cEyes == 0)
            iFirstSkin = 0;
    }
};

#endif
