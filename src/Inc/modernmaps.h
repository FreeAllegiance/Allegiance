#ifndef _MODERNMAPS_H_
#define _MODERNMAPS_H_

#include <cstring>
#include <vector>

constexpr bool c_bModernMaps = true;

struct ModernSector { int x, y; };
struct ModernLink { int a, b; };
struct ModernMap
{
    std::vector<ModernSector> sectors;
    std::vector<ModernLink> links;
    unsigned seed = 0;
};

inline int ModernKind(const char* file)
{
    const char* const keys[] = {"mmhour", "mmnine", "mmcities", "mmriver", "mmroads"};
    if (file)
        for (int i = 0; i < 5; ++i)
            if (std::strcmp(file, keys[i]) == 0)
                return i;
    return -1;
}

inline bool ValidModernMap(int kind, const ModernMap& map)
{
    const unsigned counts[] = {7, 9, 18, 22, 30};
    const unsigned links[] = {8, 16, 32, 41, 49};
    if (kind < 0 || kind >= 5 || map.sectors.size() != counts[kind] ||
        map.links.size() != links[kind])
        return false;

    for (auto p : map.sectors)
        if (p.x < -160 || p.x > 160 || p.y < -160 || p.y > 160)
            return false;

    const int n = counts[kind];
    for (int i = 0; i < n; ++i)
    {
        auto p = map.sectors[i];
        auto opposite = map.sectors[n - 1 - i];
        if (p.x != -opposite.x || p.y != -opposite.y)
            return false;

        for (int j = 0; j < i; ++j)
        {
            int dx = p.x - map.sectors[j].x;
            int dy = p.y - map.sectors[j].y;
            if (dx * dx + dy * dy < 900)
                return false;
        }
    }

    bool joined[30][30] = {};
    int degree[30] = {};
    for (auto link : map.links)
    {
        int a = link.a, b = link.b;
        if (a < 0 || a >= n || b < 0 || b >= n || a == b || joined[a][b])
            return false;
        joined[a][b] = joined[b][a] = true;
        ++degree[a];
        ++degree[b];
    }
    for (auto link : map.links)
        if (!joined[n - 1 - link.a][n - 1 - link.b])
            return false;
    for (int i = 0; i < n; ++i)
        if (degree[i] < 2 || degree[i] > 5 || (i == n - 1 - i && degree[i] % 2))
            return false;

    // Walk one jump at a time from the first home.
    std::vector<int> distance(n, -1);
    int queue[30] = {0};
    int reached = 1;
    distance[0] = 0;
    for (int i = 0; i < reached; ++i)
    {
        int from = queue[i];
        for (int to = 0; to < n; ++to)
            if (joined[from][to] && distance[to] == -1)
            {
                distance[to] = distance[from] + 1;
                queue[reached++] = to;
            }
    }
    return reached == n && distance[n - 1] >= 3;
}

inline ModernMap MakeModernMap(int kind, unsigned seed)
{
    ModernMap map;
    map.seed = seed;

    // The drawings number sectors from 1 and list each pair on one side only.
    std::vector<ModernLink> pairs;
    switch (kind)
    {
        case 0:
            map.sectors = {{-143,0}, {-71,48}, {-71,-48}};
            pairs = {{1,2}, {1,3}, {2,4}, {3,4}};
            break;
        case 1:
            map.sectors = {{-146,0}, {-84,51}, {-84,-51}, {-55,0}};
            pairs = {{1,2}, {1,3}, {1,4}, {2,4}, {2,5}, {2,7}, {3,4}, {4,5}};
            break;
        case 2:
            map.sectors = {{-149,0}, {-120,45}, {-120,-45}, {-97,0}, {-75,54},
                           {-75,-54}, {-55,17}, {-55,-23}, {-19,37}};
            pairs = {{1,2}, {1,3}, {1,4}, {2,4}, {2,5}, {3,4}, {3,6}, {4,7},
                     {4,8}, {5,7}, {5,9}, {6,8}, {6,10}, {7,8}, {7,9}, {8,10}};
            break;
        case 3:
            map.sectors = {{-152,0}, {-130,43}, {-130,-43}, {-104,0}, {-97,57},
                           {-97,-57}, {-71,23}, {-71,-26}, {-52,60}, {-45,-60}, {-26,14}};
            pairs = {{1,2}, {1,3}, {1,4}, {2,4}, {2,5}, {3,4}, {3,6}, {4,7},
                     {4,8}, {5,7}, {5,9}, {6,8}, {6,10}, {7,9}, {7,11}, {8,10},
                     {8,11}, {8,12}, {9,11}, {9,13}, {11,12}};
            break;
        case 4:
            map.sectors.push_back({-144,0});
            for (int c = 0; c < 7; ++c)
                for (int r = 0; r < 4; ++r)
                {
                    int i = 1 + 4 * c + r;
                    map.sectors.push_back({36 * (c - 3), 54 - 36 * r});
                    if (c > 0)
                        map.links.push_back({i - 4, i});
                    if (r > 0)
                        map.links.push_back({i - 1, i});
                }
            map.sectors.push_back({144,0});
            map.links.insert(map.links.end(), {{0,2}, {0,3}, {26,29}, {27,29}});
            break;
        default:
            return {};
    }

    if (kind != 4)
    {
        const int n = 2 * (int)map.sectors.size() + (kind < 2 ? 1 : 0);
        map.sectors.resize(n, {0,0});
        for (auto pair : pairs)
        {
            map.links.push_back({pair.a - 1, pair.b - 1});
            if (pair.a + pair.b != n + 1)
                map.links.push_back({n - pair.b, n - pair.a});
        }
    }

    const int offset[] = {0, 1, 2, -2, -1};
    const int n = (int)map.sectors.size();
    for (int i = 0; i < n / 2; ++i)
    {
        ModernSector& p = map.sectors[i];
        if (i != 0)
        {
            p.y += offset[seed % 5];
            seed /= 5;
        }
        map.sectors[n - 1 - i] = {-p.x, -p.y};
    }
    if (!ValidModernMap(kind, map))
        return {};
    return map;
}

inline bool OfferMap(const char* file, int teams, bool enabled = c_bModernMaps)
{
    int kind = ModernKind(file);
    return kind < 0 || (enabled && teams == 2 && !MakeModernMap(kind, 0).sectors.empty());
}

inline int ModernDegrees(const ModernMap& map, int from, int to)
{
    const int last = (int)map.sectors.size() - 1;
    if (from < 0 || from > last || to < 0 || to > last || from == to)
        return -1;

    // At the centre, turn only the doors to the upper half.
    bool turn = from > last - from || (from == last - from && to > from);
    int source = turn ? last - from : from;
    int target = turn ? last - to : to;
    int degree = 0, rank = 0;
    bool found = false, partner = false;
    for (auto link : map.links)
    {
        if ((link.a == from && link.b == to) || (link.b == from && link.a == to))
            found = true;
        if (link.a != source && link.b != source)
            continue;
        int neighbour = link.a == source ? link.b : link.a;
        ++degree;
        if (neighbour < target)
            ++rank;
        if (neighbour == target)
            partner = true;
    }
    if (!found || !partner)
        return -1;
    return (map.seed % 360 + rank * 360 / degree + (turn ? 180 : 0)) % 360;
}

#endif
