#pragma once
#include "ltplayerflash.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace LTBeamShaft
{
    // Inherits Stage 10 activation at the call sites. Comparison with
    // Stage 10 alone: LT_BEAMSHAFT=0. No other light uses this profile.
    inline bool Enabled()
    {
        static const bool enabled = [] {
            const char* p = std::getenv("LT_BEAMSHAFT");
            return !p || std::strcmp(p,"0") != 0;
        }();
        return enabled;
    }

    // Stage 10C is enabled within Stage 10B. Restore its hard cap for A/B.
    inline bool SoftCapEnabled()
    {
        static const bool enabled = [] {
            const char* p = std::getenv("LT_BEAMCAP");
            return !p || std::strcmp(p,"0") != 0;
        }();
        return enabled;
    }

    // Stage 10D: remote flashlights have a separate cubic profile.
    // The global cap rollback disables both; this switch only disables NPCs.
    inline bool NPCSoftCapEnabled()
    {
        static const bool enabled = [] {
            const char* p = std::getenv("LT_NPCBEAMCAP");
            return !p || std::strcmp(p,"0") != 0;
        }();
        return SoftCapEnabled() && enabled;
    }

    // Fade the last 35% of the projected shaft into the separate endpoint
    // light. Zero value AND first derivative at the cap: no additive step.
    // Screen-space t is deliberate: a world-space fade can collapse to
    // only a few pixels when the origin is near the eye.
    inline float CapWeight(float screenT)
    {
        if (!std::isfinite(screenT)) return 0.f;
        const float u=std::clamp((1.f-screenT)/.35f,0.f,1.f);
        return u*u*(3.f-2.f*u);
    }

    // New private op uses the otherwise unused additive vertex alpha as
    // axial coordinate (0 at emitter, 1 at hit). RGB retains authored alpha.
    constexpr int SoftCapColorOp = 4099;
    constexpr int NPCSoftCapColorOp = 4100;
    inline bool IsSoftCapOp(int op)
    {
        return op == SoftCapColorOp || op == NPCSoftCapColorOp;
    }

    // Match the footprint support diameter on a perpendicular receiver,
    // not just its bright central core. A miss has no receiving pool.
    inline float EndWidth(float oldWidth, float lens, float radius, float fill)
    {
        if (!std::isfinite(radius) || radius<=0.f ||
            !std::isfinite(lens) || !std::isfinite(fill)) return oldWidth;
        return std::max(std::max(0.f,lens),2.f*radius*std::clamp(fill,.65f,1.f));
    }

    // Keep an expanding apparent cone, not a constant-width foreground
    // column. The projected near half-width is at most 48% of the far
    // half-width. A close/behind-camera segment uses the existing clipping.
    inline float NearHalf(float oldHalf,float endHalf,float z0,float z1)
    {
        if (!std::isfinite(oldHalf) || !std::isfinite(endHalf) ||
            !std::isfinite(z0) || !std::isfinite(z1) ||
            oldHalf<=0.f || endHalf<=0.f || z0<=.001f || z1<=.001f)
            return oldHalf;
        return std::min(oldHalf,.48f*endHalf*std::min(1.f,z0/z1));
    }

    // Keep more of the distal shaft visible, while reducing the foreground
    // glare. The existing premultiplied authored alpha and tint still apply.
    inline float AxialGain(bool end) { return end ? .38f : .52f; }

    // Match the player point-light's squared radial falloff across the
    // shaft. Zero value AND first derivative at the edge; no hard outline.
    // 4098 is a private canvas op, mirrored in the GLES fragment shader.
    constexpr int ColorOp = 4098;
    inline float Weight(float halfWidth,float lateral)
    {
        if (!std::isfinite(halfWidth) || !std::isfinite(lateral) ||
            halfWidth<=.00001f) return 0.f;
        const float r=std::fabs(lateral)/halfWidth;
        if (r>=1.f) return 0.f;
        const float x=1.f-r*r;
        return x*x;
    }
}
