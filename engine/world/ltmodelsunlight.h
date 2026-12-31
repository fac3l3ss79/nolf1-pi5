// Authored directional model lighting (daylight or nighttime sky light). No game-specific
// scene names, global brightening, edits to world lightmaps or physics.
#ifndef LT_MODEL_SUN_LIGHT_H
#define LT_MODEL_SUN_LIGHT_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace LTModelSunLight
{
    constexpr float kDefaultStrength = 0.60f;
    constexpr float kAmbientFraction = 0.65f;
    constexpr size_t kMaxSkyTriangles = 8192;
    constexpr size_t kMaxSources = 4;
    constexpr float kMaxTraceDistance = 250000.f;

    inline bool Enabled()
    {
        static const bool enabled = []() {
            const char* p = std::getenv("LT_MODELSUN");
            // Stage 6 is on by default. Explicit 0 restores the previous path.
            return !p || std::strcmp(p, "0") != 0;
        }();
        return enabled;
    }
    // Stage 6B follows Stage 6 by default (both on with no environment flags).
    // LT_MODELVIEWLIGHT=0 disables only the first-person extension.
    // LT_MODELVIEWLIGHT=1 allows baked ambient even with LT_MODELSUN=0.
    inline bool ViewEnabled()
    {
        static const bool enabled = []() {
            const char* p = std::getenv("LT_MODELVIEWLIGHT");
            if (p && std::strcmp(p, "0") == 0) return false;
            if (p && std::strcmp(p, "1") == 0) return true;
            return Enabled();
        }();
        return enabled;
    }
    inline float Strength()
    {
        static const float strength = []() {
            const char* p = std::getenv("LT_MODELSUN_STRENGTH");
            if (!p || !*p) return kDefaultStrength;
            char* end = nullptr;
            const float v = std::strtof(p, &end);
            return end != p && !*end && std::isfinite(v) ?
                std::clamp(v, 0.f, 1.f) : kDefaultStrength;
        }();
        return strength;
    }
    inline bool Finite(const float* p)
    {
        return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]);
    }
    // Only opaque, lit, textured camera-space models explicitly requesting
    // dynamic directional lighting. Ordinary HUD/scale FX are never eligible.
    inline bool ViewEligible(bool reallyClose, bool dynamicDirLight, bool textured,
                             bool noLight, bool translucent, const float* eye)
    {
        return reallyClose && dynamicDirLight && textured && !noLight &&
               !translucent && eye && Finite(eye);
    }
    // A conservative fraction of the existing spatial baked-ambient strength.
    constexpr float kViewFillScale = 0.75f;

    inline float Dot(const float* a, const float* b)
    {
        return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
    }
    inline void Cross(const float* a, const float* b, float* out)
    {
        out[0]=a[1]*b[2]-a[2]*b[1];
        out[1]=a[2]*b[0]-a[0]*b[2];
        out[2]=a[0]*b[1]-a[1]*b[0];
    }
    struct Source
    {
        float dir[3] = {}; // incoming light (same convention as model shading)
        float rgb[3] = {}; // normalized, authored colour * brightness
    };
    inline bool Configure(Source& s, const float* euler, const float* color, float bright)
    {
        if (!Finite(euler) || !Finite(color) || !std::isfinite(bright) || bright <= 0.f)
            return false;
        // Forward (+Z) from the renderer's pitch/yaw convention.
        // Rays from the character toward the source travel opposite it.
        const float cp=std::cos(euler[0]);
        s.dir[0]=std::sin(euler[1])*cp;
        s.dir[1]=-std::sin(euler[0]);
        s.dir[2]=std::cos(euler[1])*cp;
        // Refuse upward-facing sunlight rather than silently flipping it.
        if (s.dir[1] > 0.0001f) return false;
        float sum=0.f;
        for (int k=0;k<3;++k)
        {
            s.rgb[k]=std::clamp(color[k]*bright/255.f,0.f,1.f);
            sum+=s.rgb[k];
        }
        return sum > 0.f;
    }
    using Triangle = std::array<float,9>;

    // Two-sided portal intersection. A collision miss alone is not proof
    // of sunlight: the ray must reach an actual sky surface first.
    inline float SkyDistance(const std::vector<Triangle>& sky, const float* origin,
                             const float* toward)
    {
        if (!Finite(origin) || !Finite(toward)) return 0.f;
        float nearest=kMaxTraceDistance;
        bool found=false;
        for (const auto& t:sky)
        {
            const float* a=t.data();
            float e1[3],e2[3],v[3],p[3],q[3];
            for (int k=0;k<3;++k)
            {
                e1[k]=a[3+k]-a[k]; e2[k]=a[6+k]-a[k]; v[k]=origin[k]-a[k];
            }
            Cross(toward,e2,p);
            const float det=Dot(e1,p);
            if (!std::isfinite(det) || std::fabs(det)<1e-5f) continue;
            const float inv=1.f/det, u=Dot(v,p)*inv;
            if (!(u>=-1e-5f && u<=1.00001f)) continue;
            Cross(v,e1,q);
            const float w=Dot(toward,q)*inv;
            if (!(w>=-1e-5f && u+w<=1.00001f)) continue;
            const float d=Dot(e2,q)*inv;
            if (d>0.01f && d<nearest)
            {
                nearest=d;
                found=true;
            }
        }
        return found ? nearest : 0.f;
    }
    enum class Visibility { NoSky, Blocked, Exposed };
    template<class Occluded>
    inline Visibility Exposure(const std::vector<Triangle>& sky, const Source& source,
                               const float* origin, Occluded blocked, float& distance)
    {
        const float toward[3]={-source.dir[0],-source.dir[1],-source.dir[2]};
        distance=SkyDistance(sky,origin,toward);
        if (!(distance>0.f)) return Visibility::NoSky;
        float to[3];
        for (int k=0;k<3;++k) to[k]=origin[k]+toward[k]*distance;
        return blocked(origin,to) ? Visibility::Blocked : Visibility::Exposed;
    }
}
#endif
