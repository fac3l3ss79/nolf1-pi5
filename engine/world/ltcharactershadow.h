#ifndef LT_CHARACTER_SHADOW_H
#define LT_CHARACTER_SHADOW_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

// Portable circular contact shadow geometry. No mesh re-skinning or shadow
// maps: the footprint is clipped to actual receiving floor triangles.
namespace LTCharacterShadow
{
    constexpr unsigned MaxCasters = 32;
    constexpr unsigned MaxReceiverTris = 128;
    constexpr float MaxGap = 48.0f;
    constexpr float FadeNear = 1200.0f, FadeFar = 2000.0f;
    constexpr int AlphaSteps = 16;

    // Shared by startup configuration recovery and live camera rendering.
    // Match Stage 7's default-on convention: unset/empty/"1" enables,
    // explicit "0" (or invalid non-empty input) disables.
    inline bool EnabledValue(const char* p) {
        return !p || !*p || std::strcmp(p, "1") == 0;
    }
    inline bool Enabled() {
        static const bool enabled = EnabledValue(std::getenv("LT_CHARACTER_SHADOWS"));
        return enabled;
    }

    struct Settings {
        bool enabled = false; // unconfigured/offline scene; game camera samples Enabled()
        bool draw = true;
        float maxModelShadows = 1.0f;
        bool projected = false; // circular fallback for this stage
        float alpha = 230.0f;   // original console variable, byte units
        float offset = 0.05f;   // original console default, world units
        bool Active() const {
            return enabled && draw && std::isfinite(maxModelShadows) &&
                   maxModelShadows >= 1.0f && std::isfinite(alpha) && alpha > 0;
        }
    };
    struct Caster {
        float pos[3]{}, half[3]{};
    };
    struct Footprint {
        float centre[3]{}, normal[3]{};
        float radius = 0, strength = 0, bias = 0;
    };
    struct Vertex {
        float pos[3]{};
        float u = 0, v = 0;
    };

    inline float Clamp01(float x) { return std::clamp(x, 0.0f, 1.0f); }
    inline bool Finite3(const float* v) {
        return v && std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
    }
    inline float Distance2(const float* a, const float* b) {
        const float x=a[0]-b[0], y=a[1]-b[1], z=a[2]-b[2];
        return x*x+y*y+z*z;
    }
    inline bool ValidCaster(const Caster& c) {
        return Finite3(c.pos) && Finite3(c.half) &&
               c.half[0]>0 && c.half[1]>0 && c.half[2]>0 &&
               c.half[0]<=256 && c.half[1]<=256 && c.half[2]<=256;
    }
    inline float Radius(const Caster& c) {
        return std::clamp(1.40f*std::max(c.half[0],c.half[2]), 5.0f, 64.0f);
    }

    inline bool BuildFootprint(const Settings& s, const Caster& c, const float* hit,
                              const float* normal, const float* eye, Footprint& f) {
        if (!s.Active() || !ValidCaster(c) || !Finite3(hit) || !Finite3(normal) ||
            !Finite3(eye)) return false;
        const float length=std::sqrt(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
        if (!(length>0.001f) || normal[1]/length < 0.45f) return false;
        const float gap=std::max(0.0f,c.pos[1]-c.half[1]-hit[1]);
        if (gap>=MaxGap || hit[1]>c.pos[1]+1.0f) return false;
        const float dist=std::sqrt(Distance2(c.pos,eye));
        const float fade=Clamp01((FadeFar-dist)/(FadeFar-FadeNear));
        f.strength=Clamp01(s.alpha/255.0f)*(1.0f-gap/MaxGap)*fade;
        if (!(f.strength>0)) return false;
        f.radius=Radius(c)*(1.0f+0.20f*gap/MaxGap);
        f.bias=std::isfinite(s.offset)?std::clamp(s.offset,0.01f,0.25f):0.05f;
        for(int k=0;k<3;++k) { f.centre[k]=hit[k]; f.normal[k]=normal[k]/length; }
        return true;
    }

    inline unsigned AlphaBucket(float strength) {
        return (unsigned)std::lround(Clamp01(strength)*AlphaSteps);
    }
    // A newly generated smooth mask, not a game asset. The peak is kept
    // moderate so the original alpha control does not black out the floor.
    inline float Mask(float u,float v) {
        const float dx=2.0f*u-1.0f, dz=2.0f*v-1.0f;
        const float q=std::sqrt(dx*dx+dz*dz);
        const float t=Clamp01((1.0f-q)/0.82f);
        return 0.68f*t*t*(3.0f-2.0f*t);
    }

    // Sutherland-Hodgman in UV space. Interpolated positions stay on their
    // source triangle; no new geometry can bridge an edge or a hole.
    // The footprint's transparent border is required for wrapping samplers.
    inline std::vector<Vertex> ClipTriangle(const Footprint& f, const float* tri) {
        std::vector<Vertex> poly;
        if (!tri || !(f.radius>0)) return poly;
        for(int i=0;i<3;++i) {
            const float* p=tri+i*3;
            if (!Finite3(p)) return {};
            float plane=0;
            for(int k=0;k<3;++k) plane+=(p[k]-f.centre[k])*f.normal[k];
            if(std::fabs(plane)>0.15f) return {};
            Vertex a;
            a.u=0.5f+(p[0]-f.centre[0])/(2*f.radius);
            a.v=0.5f+(p[2]-f.centre[2])/(2*f.radius);
            for(int k=0;k<3;++k) a.pos[k]=p[k]+f.normal[k]*f.bias;
            poly.push_back(a);
        }
        for(int edge=0;edge<4 && !poly.empty();++edge) {
            auto dist=[edge](const Vertex& a) {
                switch(edge) { case 0:return a.u; case 1:return 1-a.u;
                               case 2:return a.v; default:return 1-a.v; }
            };
            std::vector<Vertex> next;
            Vertex prev=poly.back();
            float pd=dist(prev);
            for(const auto& cur:poly) {
                const float cd=dist(cur);
                if((pd>=0)!=(cd>=0)) {
                    const float t=pd/(pd-cd);
                    Vertex a;
                    for(int k=0;k<3;++k) a.pos[k]=prev.pos[k]+t*(cur.pos[k]-prev.pos[k]);
                    a.u=prev.u+t*(cur.u-prev.u); a.v=prev.v+t*(cur.v-prev.v);
                    next.push_back(a);
                }
                if(cd>=0) next.push_back(cur);
                prev=cur; pd=cd;
            }
            poly.swap(next);
        }
        return poly;
    }
}
#endif
