#ifndef _SOFTFOG_H_
#define _SOFTFOG_H_

#include "scanpicture.h"

constexpr bool c_bSoftFog = true;
constexpr int c_softFogReach = 3; // picture points to each side

inline FogPicture SoftenFog(const FogPicture& picture, int reach = c_softFogReach)
{
    const int size = picture.size;
    if (size < 2 || reach <= 0)
        return picture;

    // Repeat the last point at each edge. Keep the full sums until both passes are done.
    const auto sum = [=](const auto* point, int position, int step) {
        auto total = *point * (reach + 1);
        for (int d = 1; d <= reach; ++d) {
            const int left = d < position ? d : position;
            const int right = d < size - position ? d : size - position - 1;
            total += (point[-left * step] + point[right * step]) * (reach + 1 - d);
        }
        return total;
    };

    std::vector<long long> rows(picture.alpha.size());
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const int i = y * size + x;
            rows[i] = sum(picture.alpha.data() + i, x, 1);
        }

    const long long weight = (reach + 1LL) * (reach + 1LL);
    const long long divisor = weight * weight;
    FogPicture result = picture;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const int i = y * size + x;
            result.alpha[i] = (unsigned char)((sum(rows.data() + i, y, size) + divisor / 2) / divisor);
        }
    return result;
}

#endif
