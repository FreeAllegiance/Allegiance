#ifndef _SCANPICTURE_H_
#define _SCANPICTURE_H_

#include "scanshadow.h"
#include <vector>

constexpr bool c_bFogPicture = true;

struct ScanLights
{
    int cells = 0;
    std::vector<float> lights; // cells + 1 points across, lowest y first
};

struct FogPicture
{
    int size = 0;
    std::vector<unsigned char> alpha; // highest y first
};

inline ScanLights ReadScanLights(const std::vector<RadarEye>& eyes, const std::vector<ScanRock>& rocks, float radius,
                                 float zGround, bool shadows = true, int cells = c_fogCells)
{
    ScanLights result;
    std::vector<float> axis;
    result.lights = GetScanLights(eyes, rocks, radius, zGround, shadows, cells, axis);
    if (!result.lights.empty())
        result.cells = cells;
    return result;
}

inline FogPicture MakeFogPicture(const ScanLights& scan)
{
    FogPicture picture;
    if (scan.cells < 1 || scan.cells >= 255)
        return picture;
    const int size = scan.cells + 1;
    if (scan.lights.size() != (size_t)(size * size))
        return picture;
    picture.size = size;
    picture.alpha.reserve(scan.lights.size());
    for (int y = size - 1; y >= 0; --y)
        for (int x = 0; x < size; ++x)
            picture.alpha.push_back((unsigned char)std::round(scan.lights[y * size + x] * 255.0f));
    return picture;
}

struct FogSpot { float u = 0, v = 0; };

inline FogSpot GetFogSpot(float x, float y, float radius, int cells)
{
    // The first and last points are at the centers of the outer pixels.
    const float size = float(cells + 1);
    return { (0.5f + (1 + x / radius) * cells * 0.5f) / size,
             (0.5f + (1 - y / radius) * cells * 0.5f) / size };
}

inline RadarLightMesh GetFogGround(float radius, int parts)
{
    RadarLightMesh mesh;
    if (!(radius > 0) || parts < 1 || parts >= 255)
        return mesh;

    const int width = parts + 1;
    mesh.points.reserve(width * width);
    mesh.corners.reserve(6 * parts * parts);
    for (int y = 0; y <= parts; ++y)
    {
        for (int x = 0; x <= parts; ++x)
        {
            mesh.points.push_back({ (2.0f * x / parts - 1) * radius, (2.0f * y / parts - 1) * radius, 1.0f });
            if (x && y)
            {
                const int i = y * width + x;
                mesh.corners.push_back((unsigned short)(i - width - 1));
                mesh.corners.push_back((unsigned short)(i - width));
                mesh.corners.push_back((unsigned short)i);
                mesh.corners.push_back((unsigned short)(i - width - 1));
                mesh.corners.push_back((unsigned short)i);
                mesh.corners.push_back((unsigned short)(i - 1));
            }
        }
    }
    return mesh;
}

#endif
