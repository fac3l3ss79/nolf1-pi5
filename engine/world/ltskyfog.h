#pragma once

#include <cmath>
#include <cstring>
#include <strings.h>
#include <cstdlib>

// Compatibility for a layered sky whose authored signed fog range ends
// before an entire cloud brush can be seen (e.g. t01s01: -200..100, clouds
// 128 units above the sky camera). Stretch both endpoints, retaining the
// original fog colour, near/far ratio and distant fade. Never alter other
// sky layers, the normal world, or conventional fog ranges.
inline bool LTAdjustCloudSkyFog(const char* name, bool overlay, bool moved,
                               float eyeY, float minY, float maxY,
                               float scale, float& nearZ, float& farZ)
{
    if (!name || strncasecmp(name, "cloud", 5) != 0 || !overlay || moved ||
        !std::isfinite(eyeY) || !std::isfinite(minY) || !std::isfinite(maxY) ||
        !std::isfinite(nearZ) || !std::isfinite(farZ) ||
        !std::isfinite(scale) || scale <= 1.0f || scale > 64.0f ||
        !(nearZ < 0.0f && farZ > 0.0f) || maxY < minY)
        return false;
    // With range fog, even the nearest point of this brush is fully fogged.
    const float gap = eyeY < minY ? minY-eyeY : eyeY > maxY ? eyeY-maxY : 0.0f;
    if (!(gap >= farZ)) return false;
    const float n = nearZ*scale, f = farZ*scale;
    if (!std::isfinite(n) || !std::isfinite(f)) return false;
    nearZ=n; farZ=f;
    return true;
}

inline float LTCloudSkyFogScale(const char* text)
{
    if (text) {
        char* end=nullptr;
        const float v=std::strtof(text,&end);
        if (end!=text && *end=='\0' && std::isfinite(v) && v>=1.0f && v<=64.0f)
            return v;
    }
    return 16.0f;
}
