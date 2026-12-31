// Shared lighting calibration policy for GLES, software world and model fill.
// Stage 11 is default-on; LT_LIGHTCAL=0 restores the previous path.
#ifndef LT_LIGHT_CALIBRATION_H
#define LT_LIGHT_CALIBRATION_H
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace LTLightCalibration
{
    inline bool Enabled()
    {
        static const bool enabled = [] {
            const char* p = std::getenv("LT_LIGHTCAL");
            return !p || std::strcmp(p, "1") == 0;
        }();
        return enabled;
    }

    inline bool Trace()
    {
        static const bool trace = [] {
            const char* p = std::getenv("LT_LIGHTCAL_TRACE");
            return p && std::strcmp(p, "1") == 0;
        }();
        return trace;
    }

    inline bool ReadFloat(const char* p, float& value)
    {
        if (!p) return false;
        char* end = nullptr;
        const float v = std::strtof(p, &end);
        if (p == end || !std::isfinite(v)) return false;
        while (std::isspace(static_cast<unsigned char>(*end))) ++end;
        if (*end) return false;
        value = v;
        return true;
    }

    inline bool ReadRGB(const char* p, float* value)
    {
        if (!p) return false;
        float rgb[3];
        for (int k = 0; k < 3; ++k)
        {
            if (k && !std::isspace(static_cast<unsigned char>(*p))) return false;
            char* end = nullptr;
            rgb[k] = std::strtof(p, &end);
            if (p == end || !std::isfinite(rgb[k])) return false;
            p = end;
        }
        while (std::isspace(static_cast<unsigned char>(*p))) ++p;
        if (*p) return false;
        for (int k = 0; k < 3; ++k) value[k] = rgb[k];
        return true;
    }

    // Keep the existing GLES cap semantics exactly: zero disables, [1,2]
    // sets the peak after modulation, anything else uses 1.
    inline float ParseHighlightCap(const char* p, bool* valid = nullptr)
    {
        if (valid) *valid = true;
        if (!p) return 1.0f;
        char* end = nullptr;
        const float v = std::strtof(p, &end);
        if (p != end && *end == '\0' && std::isfinite(v) &&
            (v == 0.0f || (v >= 1.0f && v <= 2.0f))) return v;
        if (valid) *valid = false;
        return 1.0f;
    }

    inline float HighlightInvCap()
    {
        static const float invCap = [] {
            bool valid;
            const float cap = ParseHighlightCap(std::getenv("LT_LM_HIGHLIGHT_CAP"), &valid);
            if (!valid)
                std::fprintf(stderr, "[GLES] invalid LT_LM_HIGHLIGHT_CAP; using 1.0\n");
            if (cap == 0.0f) std::printf("[GLES] lightmap highlight protection disabled\n");
            else std::printf("[GLES] lightmap highlight cap=%.2f\n", cap);
            std::fflush(stdout);
            return cap > 0.0f ? 1.0f / cap : 0.0f;
        }();
        return invCap;
    }

    // Equivalent to worldFS's baked / max(1, peak * lmHighlightInvCap).
    // Only the effective multiplier changes; RGB ratios remain the same.
    // Called with finite, nonnegative sampled lightmap RGB and scale.
    inline float EffectiveBakedScale(const float* rgb, float scale, float invCap)
    {
        if (!(invCap > 0.0f)) return scale;
        const float peak = std::max(rgb[0], std::max(rgb[1], rgb[2])) * scale;
        return scale / std::max(1.0f, peak * invCap);
    }
}
#endif
