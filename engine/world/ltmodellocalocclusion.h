// Model-light visibility; bounded, enabled by default, no shadow maps.
#ifndef LT_MODEL_LOCAL_OCCLUSION_H
#define LT_MODEL_LOCAL_OCCLUSION_H
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace LTModelLocalOcclusion
{
    constexpr unsigned kMaxPerModel = 4;
    constexpr unsigned kMaxPerFrame = 96;
    constexpr float kMaxDistance = 4096.f;
    constexpr float kEndpointInset = 2.f;

    inline bool Enabled()
    {
        static const bool enabled = [] {
            const char* p = std::getenv("LT_MODELLOCAL_OCCLUSION");
            // Stage 7 is on when unset. Explicit 0 restores Stage 6B;
            // other non-empty invalid values retain the old fail-open behavior.
            return !p || !*p || std::strcmp(p, "1") == 0;
        }();
        return enabled;
    }
    inline bool Trace()
    {
        static const bool trace = [] {
            const char* p = std::getenv("LT_MODELLOCAL_OCCLUSION_TRACE");
            return p && std::strcmp(p, "1") == 0;
        }();
        return trace;
    }
    // ClipLight defaults true for Light/DirLight, but ObjectLight has no
    // such property and may deliberately illuminate through geometry.
    inline bool StaticClips(bool ordinaryOrSpot, const bool* authored)
    {
        return authored ? *authored : ordinaryOrSpot;
    }
    inline bool DynamicClips(bool castsShadows, bool soft, bool flashlight)
    {
        // Preserve unflagged dynamic effects and dedicated flashlight path.
        return castsShadows && !soft && !flashlight;
    }
    // Shorten the segment at both ends to avoid self-intersections at
    // surfaces containing the light or a model touching a wall.
    inline bool Segment(const float* sample, const float* light, float* from, float* to)
    {
        float d[3], d2 = 0.f;
        for (int k = 0; k < 3; ++k)
        {
            if (!std::isfinite(sample[k]) || !std::isfinite(light[k])) return false;
            d[k] = light[k] - sample[k];
            d2 += d[k] * d[k];
        }
        if (!(d2 > 4.f*kEndpointInset*kEndpointInset && d2 <= kMaxDistance*kMaxDistance))
            return false;
        const float frac = kEndpointInset / std::sqrt(d2);
        for (int k = 0; k < 3; ++k)
        {
            from[k] = sample[k] + d[k]*frac;
            to[k] = light[k] - d[k]*frac;
        }
        return true;
    }
    struct Budget
    {
        unsigned tested = 0, blocked = 0, skipped = 0;
        bool Take(unsigned& modelTested)
        {
            if (modelTested >= kMaxPerModel || tested >= kMaxPerFrame)
            { ++skipped; return false; }
            ++modelTested; ++tested;
            return true;
        }
    };
}
#endif
