#ifndef _SCANSKIN_H_
#define _SCANSKIN_H_

#include "scanshadow.h"
#include <map>
#include <vector>

constexpr bool c_bSkinShadows = true;
constexpr int c_skinCuts = 4;
constexpr int c_extraSkinPoints = 320;

struct ScanVertex { ScanPoint point; float strength; };
struct ScanSkin { std::vector<ScanVertex> vertices; std::vector<unsigned short> corners; };

// Points are in world coordinates on the skin made by source.
inline bool IsSkinBlind(const RadarEye& source, const std::vector<RadarEye>& eyes, const std::vector<ScanRock>& rocks,
                        ScanPoint point, bool enabled = c_bSkinShadows)
{
    if (enabled)
        for (const ScanRock& rock : rocks)
            if (BlocksScan({ source.x, source.y, source.z }, point, rock))
                return !HasScan(eyes, rocks, point);
    return false;
}

inline void ShadeScanSkin(ScanSkin& mesh, const RadarEye& source, const std::vector<RadarEye>& eyes,
                          const std::vector<ScanRock>& rocks, bool enabled = c_bSkinShadows)
{
    if (!enabled || rocks.empty() || mesh.vertices.empty() || mesh.corners.empty())
        return;

    const auto square = [](ScanPoint a, ScanPoint b) {
        const double x = double(a.x) - b.x, y = double(a.y) - b.y, z = double(a.z) - b.z;
        return x * x + y * y + z * z;
    };
    // Use the actual points, even where the rim rounded out a little.
    const ScanPoint place = { source.x, source.y, source.z };
    double farthest = 0;
    for (const ScanVertex& v : mesh.vertices)
        farthest = std::max(farthest, square(v.point, place));

    struct Cone
    {
        double x, y, z, sine, cosine;
        ScanRock rock;
    };
    std::vector<Cone> cones;
    for (const ScanRock& rock : rocks)
    {
        const double rr = square(rock.center, place), core = 0.5 * rock.radius;
        if (core > 0 && core * core <= rr && rr < farthest)
        {
            const double length = std::sqrt(rr);
            cones.push_back({ (double(rock.center.x) - place.x) / length, (double(rock.center.y) - place.y) / length,
                (double(rock.center.z) - place.z) / length, core / length, std::sqrt(rr - core * core) / length, rock });
        }
    }
    if (cones.empty())
        return;

    const auto blind = [&](ScanPoint point) {
        for (const Cone& cone : cones)
            if (BlocksScan(place, point, cone.rock))
                return !HasScan(eyes, rocks, point);
        return false;
    };
    // A sphere around the triangle must at least touch a forward cone.
    const auto nearCone = [&](ScanPoint center, double radius) {
        const double x = double(center.x) - place.x, y = double(center.y) - place.y, z = double(center.z) - place.z;
        const double length2 = x * x + y * y + z * z;
        for (const Cone& cone : cones)
        {
            const double along = x * cone.x + y * cone.y + z * cone.z;
            if (along < -radius)
                continue;
            const double across = std::sqrt(std::max(0.0, length2 - along * along));
            if (across * cone.cosine - along * cone.sine <= radius)
                return true;
        }
        return false;
    };

    typedef unsigned short Index;
    const size_t limit = std::min(size_t(65535), mesh.vertices.size() + c_extraSkinPoints);
    std::map<std::pair<Index, Index>, Index> edges;
    std::vector<bool> dark;
    for (const ScanVertex& v : mesh.vertices)
        dark.push_back(blind(v.point));

    const auto halfway = [](const ScanVertex& a, const ScanVertex& b) {
        return ScanVertex{ { (a.point.x + b.point.x) * 0.5f, (a.point.y + b.point.y) * 0.5f,
            (a.point.z + b.point.z) * 0.5f }, (a.strength + b.strength) * 0.5f };
    };
    const auto midpoint = [&](Index a, Index b, const ScanVertex& v, bool hit) {
        const auto edge = std::minmax(a, b);
        const auto made = edges.emplace(edge, (Index)mesh.vertices.size());
        if (made.second)
        {
            mesh.vertices.push_back(v);
            dark.push_back(hit);
        }
        return made.first->second;
    };

    std::vector<Index> corners;
    corners.reserve(mesh.corners.size());
    const auto split = [&](const auto& self, Index i, Index j, Index k, int cuts) -> void {
        if (cuts > 0 && mesh.vertices.size() < limit)
        {
            const ScanVertex& a = mesh.vertices[i], &b = mesh.vertices[j], &c = mesh.vertices[k];
            const ScanPoint center = { (a.point.x + b.point.x + c.point.x) / 3, (a.point.y + b.point.y + c.point.y) / 3,
                (a.point.z + b.point.z + c.point.z) / 3 };
            const double radius = std::sqrt(std::max({ square(center, a.point), square(center, b.point), square(center, c.point) }));
            if (nearCone(center, radius))
            {
                const ScanVertex ab = halfway(a, b), bc = halfway(b, c), ca = halfway(c, a);
                const bool d = blind(ab.point), e = blind(bc.point), f = blind(ca.point), middle = blind(center);
                const bool same = dark[i] == dark[j] && dark[i] == dark[k] && dark[i] == d && d == e && e == f;
                if (same && middle != d)
                {
                    // A small shadow can miss all three edges.
                    const Index m = (Index)mesh.vertices.size();
                    mesh.vertices.push_back({ center, (a.strength + b.strength + c.strength) / 3 });
                    dark.push_back(middle);
                    self(self, i, j, m, cuts - 1);
                    self(self, j, k, m, cuts - 1);
                    self(self, k, i, m, cuts - 1);
                    return;
                }
                if (!same && mesh.vertices.size() + 3 <= limit)
                {
                    const Index u = midpoint(i, j, ab, d), v = midpoint(j, k, bc, e), w = midpoint(k, i, ca, f);
                    self(self, i, u, w, cuts - 1);
                    self(self, u, j, v, cuts - 1);
                    self(self, w, v, k, cuts - 1);
                    self(self, u, v, w, cuts - 1);
                    return;
                }
            }
        }
        corners.insert(corners.end(), { i, j, k });
    };
    for (size_t i = 0; i + 2 < mesh.corners.size(); i += 3)
        split(split, mesh.corners[i], mesh.corners[i + 1], mesh.corners[i + 2], c_skinCuts);
    mesh.corners.swap(corners);

    // All the new strengths came from the unshaded skin.
    for (size_t i = 0; i < dark.size(); ++i)
        if (dark[i])
            mesh.vertices[i].strength = 0.0f;
}

#endif
