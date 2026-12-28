// Local baked ambient fallback for underlit world-space characters.
// This approximates the missing v66 ambient table using nearby static
// lightmap data. It does not modify the world lightmaps or game logic.
#ifndef __LT_MODEL_LIGHT_FILL_H__
#define __LT_MODEL_LIGHT_FILL_H__

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>

namespace LTModelLightFill
{
    // 0 disables the fallback altogether. The default 0.65 leaves room for
    // directional and dynamic lighting. Treat invalid input as the default.
    inline float Strength()
    {
        static const float value = []() {
            const char* p = std::getenv("LT_MODELBAKEDAMBIENT");
            if (!p || !*p) return 0.65f;
            char* end = nullptr;
            const float v = std::strtof(p, &end);
            if (end == p || *end != '\0' || !std::isfinite(v)) return 0.65f;
            const float f = std::clamp(v, 0.0f, 1.0f);
            std::printf("[MODELLIGHT] LT_MODELBAKEDAMBIENT=%.2f\n", f);
            std::fflush(stdout);
            return f;
        }();
        return value;
    }

    // Same X1R5G5B5 values and texel centres as the world's lightmap atlas.
    // Fractional coordinates interpolate; edges clamp to the polygon's map.
    inline bool SampleRGB555(const unsigned short* data, std::size_t count,
                             unsigned int w, unsigned int h, float x, float y, float* rgb)
    {
        if (!data || !rgb || !w || !h || w > count / h ||
            !std::isfinite(x) || !std::isfinite(y)) return false;
        x = std::clamp(x, 0.0f, (float)(w - 1));
        y = std::clamp(y, 0.0f, (float)(h - 1));
        const auto x0 = (unsigned int)x, y0 = (unsigned int)y;
        const auto x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
        const float fx = x - x0, fy = y - y0;
        const unsigned short samples[4] = {
            data[(std::size_t)y0 * w + x0], data[(std::size_t)y0 * w + x1],
            data[(std::size_t)y1 * w + x0], data[(std::size_t)y1 * w + x1]};
        for (int k = 0; k < 3; ++k)
        {
            float s[4];
            for (int j = 0; j < 4; ++j)
            {
                const unsigned int u = (samples[j] >> (10 - 5*k)) & 31;
                s[j] = (float)((u << 3) | (u >> 2)) / 255.0f;
            }
            const float top = s[0] + (s[1] - s[0]) * fx;
            const float bottom = s[2] + (s[3] - s[2]) * fx;
            rgb[k] = top + (bottom - top) * fy;
        }
        return true;
    }

    inline void FillDeficit(const float* current, const float* baked,
                            float lightmapScale, float strength, float* added)
    {
        const float scale = std::isfinite(lightmapScale) ?
                            std::max(0.0f, lightmapScale) : 1.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float target = strength * std::clamp(baked[k] * scale, 0.0f, 1.0f);
            added[k] = std::max(0.0f, target - current[k]);
        }
    }
}

#endif
