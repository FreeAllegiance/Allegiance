#ifndef _SCANSHADOW_H_
#define _SCANSHADOW_H_

#include "sectormarks.h"
#include <vector>

constexpr bool c_bGroundShadows = true;
constexpr int c_fogCells = 224;

struct ScanPoint { float x, y, z; };

struct ScanRock
{
    ScanPoint center;
    float radius;    // the full GetRadius()

    bool operator==(const ScanRock& other) const
    {
        return center.x == other.center.x && center.y == other.center.y && center.z == other.center.z && radius == other.radius;
    }
};

inline bool BlocksScan(ScanPoint eye, ScanPoint point, const ScanRock& rock)
{
    const double rx = double(rock.center.x) - eye.x, ry = double(rock.center.y) - eye.y, rz = double(rock.center.z) - eye.z;
    const double px = double(point.x) - eye.x, py = double(point.y) - eye.y, pz = double(point.z) - eye.z;
    const double rr = rx * rx + ry * ry + rz * rz, pp = px * px + py * py + pz * pz;
    const double core = 0.5 * rock.radius;
    if (!(core > 0 && core * core <= rr && rr < pp && rx * px + ry * py + rz * pz > 0))
        return false;

    // The point must be strictly inside the angle of the core.
    const double x = ry * pz - rz * py, y = rz * px - rx * pz, z = rx * py - ry * px;
    return x * x + y * y + z * z < core * core * pp;
}

inline bool ReachesScan(const RadarEye& eye, ScanPoint point)
{
    const double x = double(point.x) - eye.x, y = double(point.y) - eye.y, z = double(point.z) - eye.z;
    const double behind = std::max(0.0, x * eye.backX + y * eye.backY + z * eye.backZ);
    return eye.range > 0 && x * x + y * y + z * z + 15 * behind * behind <= double(eye.range) * eye.range;
}

inline bool ClearScan(const RadarEye& eye, const std::vector<ScanRock>& rocks, ScanPoint point, bool shadows)
{
    if (!ReachesScan(eye, point))
        return false;
    if (shadows)
        for (const ScanRock& rock : rocks)
            if (BlocksScan({ eye.x, eye.y, eye.z }, point, rock))
                return false;
    return true;
}

inline bool HasScan(const std::vector<RadarEye>& eyes, const std::vector<ScanRock>& rocks, ScanPoint point, bool shadows = true)
{
    for (const RadarEye& eye : eyes)
        if (ClearScan(eye, rocks, point, shadows))
            return true;
    return false;
}

inline std::vector<float> GetScanLights(const std::vector<RadarEye>& eyes, const std::vector<ScanRock>& rocks,
                                        float radius, float zGround, bool shadows, int cells, std::vector<float>& axis)
{
    if (eyes.empty() || !(radius > 0) || cells < 1 || cells >= 255)
        return {};

    const int cPoints = cells + 1;
    axis.resize(cPoints);
    std::vector<float> lights(cPoints * cPoints);
    for (int i = 0; i < cPoints; ++i)
        axis[i] = (2.0f * i / cells - 1.0f) * radius;

    std::vector<ScanRock> nearby;
    for (const RadarEye& eye : eyes)
    {
        const double range = eye.range;
        if (!(range > 0) || std::fabs(double(zGround) - eye.z) > range)
            continue;
        const auto first = [&](float pos) { return (int)(std::lower_bound(axis.begin(), axis.end(), pos - range) - axis.begin()); };
        const auto end = [&](float pos) { return (int)(std::upper_bound(axis.begin(), axis.end(), pos + range) - axis.begin()); };
        const int x0 = first(eye.x), x1 = end(eye.x), y0 = first(eye.y), y1 = end(eye.y);
        if (x0 == x1 || y0 == y1)
            continue;

        // A rock need only be nearer than the point, even behind the ship.
        nearby.clear();
        if (shadows)
        {
            for (const ScanRock& rock : rocks)
            {
                const double x = double(rock.center.x) - eye.x, y = double(rock.center.y) - eye.y, z = double(rock.center.z) - eye.z;
                if (x * x + y * y + z * z < range * range)
                    nearby.push_back(rock);
            }
        }
        for (int iy = y0; iy < y1; ++iy)
        {
            for (int ix = x0; ix < x1; ++ix)
            {
                float& light = lights[iy * cPoints + ix];
                if (light > 0.0f)
                    continue;
                const float x = axis[ix], y = axis[iy];
                const float toEdge = (radius - std::sqrt(x * x + y * y)) / c_radarLightEdge;
                if (toEdge > 0.0f && ClearScan(eye, nearby, { x, y, zGround }, shadows))
                    light = std::min(toEdge, 1.0f);
            }
        }
    }
    return lights;
}

inline RadarLightMesh MakeScanGround(const std::vector<RadarEye>& eyes, const std::vector<ScanRock>& rocks, float radius,
                                    float zGround, bool shadows = true, int cells = c_fogCells)
{
    RadarLightMesh mesh;
    std::vector<float> axis;
    const std::vector<float> lights = GetScanLights(eyes, rocks, radius, zGround, shadows, cells, axis);
    if (lights.empty())
        return mesh;

    const int cPoints = cells + 1;
    std::vector<int> used(lights.size(), -1);
    const auto add = [&](int ix, int iy) {
        int& i = used[iy * cPoints + ix];
        if (i == -1)
        {
            i = (int)mesh.points.size();
            mesh.points.push_back({ axis[ix], axis[iy], lights[iy * cPoints + ix] });
        }
        mesh.corners.push_back((unsigned short)i);
    };
    for (int iy = 0; iy < cells; ++iy)
    {
        for (int ix = 0; ix < cells; ++ix)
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
