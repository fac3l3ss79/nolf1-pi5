#pragma once
#include "ltflashfootprint.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace LTBeamFidelity
{
    // Stage 10/10B/10C are on by default. Keep the explicit rollback switch.
    inline bool Enabled()
    {
        static const bool enabled = [] {
            const char* p = std::getenv("LT_BEAMFIDELITY");
            return !p || std::strcmp(p, "1") == 0;
        }();
        return enabled;
    }

    struct Impact
    {
        float axis[3] = {};
        bool active = false;
    };

    inline Impact MakeImpact(bool hit, const float* dir)
    {
        Impact p;
        if (!hit || !dir) return p;
        const float d2 = dir[0]*dir[0]+dir[1]*dir[1]+dir[2]*dir[2];
        if (!std::isfinite(d2) || d2 < 0.000001f) return p;
        const float n = std::sqrt(d2);
        for (int k=0;k<3;++k) p.axis[k]=dir[k]/n;
        p.active=true;
        return p;
    }

    // Do not shrink the receiving spot below the game's authored point
    // radius. Retain the port's angular spread where it is wider.
    inline float PlayerRadius(float authored, float angular, float maxRadius)
    {
        if (!std::isfinite(authored) || !std::isfinite(angular) ||
            !std::isfinite(maxRadius) || maxRadius<=0) return 0.f;
        return std::clamp(std::max(authored, angular),0.f,maxRadius);
    }

    // Keep the existing analytic feathering, but remove the old 150-unit
    // shaft cap when the illuminated pool is wider; still bound by that pool.
    inline float PlayerEndWidth(float legacy, float spotRadius, float fill)
    {
        if (!std::isfinite(legacy) || !std::isfinite(spotRadius) ||
            !std::isfinite(fill) || spotRadius<=0) return legacy;
        return std::max(legacy, 2.f*spotRadius*std::clamp(fill,0.f,1.f));
    }

    // Maintain a widening apparent beam as well as a widening world ribbon.
    // Never divide by a near/behind-eye depth; keep the existing clip path.
    inline float PlayerNearHalf(float oldHalf, float endHalf, float z0, float z1)
    {
        if (!std::isfinite(oldHalf) || !std::isfinite(endHalf) ||
            !std::isfinite(z0) || !std::isfinite(z1) ||
            oldHalf<=0 || endHalf<=0 || z0<=.001f || z1<=.001f) return oldHalf;
        return std::min(oldHalf,.65f*endHalf*z0/z1);
    }

    // Match the existing world point-light falloff (before dynSat/dynScale).
    // For aligned guard footprints use the same receiver mask as the world.
    inline float Weight(const float* sample, const float* light, float radius,
                        bool soft, const LTFlashFootprint& f)
    {
        if (!sample || !light || !std::isfinite(radius) || radius<=0.f) return 0.f;
        const float dx=sample[0]-light[0], dy=sample[1]-light[1], dz=sample[2]-light[2];
        const float d2=dx*dx+dy*dy+dz*dz;
        if (!std::isfinite(d2) || d2>=radius*radius) return 0.f;
        float w=1.f-d2/(radius*radius);
        if (soft) w*=w;
        return w*LTFlashFootprintWeight(f,dx,dy,dz);
    }

    // One inexpensive representative surface sample per tagged light.
    // A hit on an actor can be close to the skin but far from its origin.
    // The animated AABB is conservative, not the actual mesh: blend in
    // only part of its increase, rather than treating an empty corner as
    // a fully illuminated character. No vertex loop or new light pass.
    inline float BodyWeight(const float* root,const float* light,float radius,
                            bool soft,const LTFlashFootprint& f,
                            const float* lo,const float* hi)
    {
        const float base=Weight(root,light,radius,soft,f);
        if (!lo || !hi) return base;
        float p[3];
        for (int k=0;k<3;++k)
        {
            if (!std::isfinite(lo[k]) || !std::isfinite(hi[k]) || lo[k]>hi[k] ||
                !std::isfinite(light[k])) return base;
            p[k]=std::clamp(light[k],lo[k],hi[k]);
        }
        const float nearWeight=Weight(p,light,radius,soft,f);
        return base+.65f*std::max(0.f,nearWeight-base);
    }

    inline float SearchSetback(float distance)
    {
        return std::isfinite(distance) && distance>.001f
            ? std::min(5.f,.5f*distance) : 0.f;
    }
}

// Private host hook; no SDK virtual table, game protocol or object flags.
void LTScene_SetBeamImpact(void* light, const LTBeamFidelity::Impact& impact);
