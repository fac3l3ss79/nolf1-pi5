#ifndef LT_WATER_POLYGRID_H
#define LT_WATER_POLYGRID_H

#include "lthazecalibration.h"

namespace LTWater
{
// Pi gameplay-validated W2 settings: permanent, no per-process overrides.
inline constexpr float kGain=1.90f;
inline constexpr float kCoverageFloor=0.55f;
inline constexpr float kRepeat=3.0f;
inline constexpr float kMotion=1.0f;
inline float Alpha(float object,float gain)
{
    if (!std::isfinite(object) || object<=0) return 0;
    return std::clamp(object*gain,0.0f,.85f);
}
// A water sheet covers the whole rectangle; its texture alpha modulates
// coverage rather than cutting holes. Retain the source RGB and alpha
// variations. No changes to the common sprite or haze texture cache.
inline std::vector<unsigned char> Coverage(const unsigned char* pixels,int w,int h,float floor)
{
    if (!pixels || w<=0 || h<=0) return {};
    std::vector<unsigned char> result(pixels,pixels+size_t(w)*h*4);
    for (size_t q=3;q<result.size();q+=4)
        result[q]=static_cast<unsigned char>(std::lround(255*floor+(1-floor)*result[q]));
    return result;
}
struct UV
{
    float u0,v0,repeatU,repeatV;
};
// Use the authored texture aspect and grid aspect to avoid stretching
// a single 256px ripple pattern across the entire long pool.
inline UV Coordinates(float panU,float panV,float scaleU,float scaleV,
                      float width,float length,int tw,int th,
                      double clock,float repeat,float motion)
{
    const float aspect=(width>0 && length>0 && tw>0 && th>0)
        ? std::clamp(length/width*float(tw)/float(th),.25f,4.0f) : 1.0f;
    const double t=std::isfinite(clock)?clock*motion:0.0;
    return {float(std::fmod(double(panU)+std::fmod(t*.055,1.0),1.0)),
            float(std::fmod(double(panV)-std::fmod(t*.033,1.0),1.0)),
            scaleU*repeat,scaleV*repeat*aspect};
}
// Low-cost per-vertex deformation on the existing mesh. No shader,
// tessellation, extra draw, render target, or per-frame texture upload.
inline void Warp(float u,float v,double clock,float motion,float& du,float& dv)
{
    constexpr double tau=6.283185307179586;
    const double t=std::isfinite(clock)?clock*motion:0.0;
    const float amp=std::min(motion,1.0f);
    du=.042f*amp*float(std::sin(tau*(v*1.35+std::fmod(t*.09,1.0))));
    dv=.035f*amp*float(std::sin(tau*(u*1.15-std::fmod(t*.065,1.0)+.17)));
}
}
#endif
