#ifndef LT_GLASS_REFLECTION_H
#define LT_GLASS_REFLECTION_H

#include "../render/lt3d.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>

namespace LTGlass
{
inline std::string Normalise(std::string path)
{
    for (char& c:path)
        c=c=='/'?'\\':static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return path;
}

inline bool IsGlass(const std::string& path)
{
    const auto name=Normalise(path);
    return name.compare(0,10,"tex\\glass\\")==0 &&
           name.size()>14 && name.compare(name.size()-4,4,".dtx")==0;
}

inline bool Enabled()
{
#if defined(__linux__)
    static const bool enabled=[] {
        const char* text=std::getenv("LT_GLASS_REFLECTIONS");
        return !text || std::string(text)!="0";
    }();
    return enabled;
#else
    return false;
#endif
}

inline bool TraceEnabled()
{
    static const bool enabled=[] {
        const char* text=std::getenv("LT_GLASS_TRACE");
        return text && std::string(text)=="1";
    }();
    return enabled;
}

inline float Strength(const char* text)
{
    if (!text || !*text) return .25f;
    char* end=nullptr;
    const float f=std::strtof(text,&end);
    return end!=text && !*end && std::isfinite(f) ? std::clamp(f,0.0f,.5f) : .25f;
}

// Restrict reflections to an explicitly named glass DTX family, a linked
// environment map, and ordinary source-over world geometry. Do not infer
// reflectivity from an invisible brush, an additive indicator, or a sprite.
inline bool Eligible(const std::string& path,const LT3DTexture* base,
                     const LT3DTexture* env)
{
    return base && base->m_bBlend && base->m_nBlendOp==0 && IsGlass(path) &&
           env && env->m_pRGBA && env->m_Width>0 && env->m_Height>0;
}

// A lightweight source-over layer using the authored env texture, not
// a screen reflection or invented asset. Coverage is independent of the
// glass base alpha; the whole brush's optional object fade still applies.
inline LT3DTexture Overlay(const LT3DTexture& env,float strength,float objectAlpha)
{
    LT3DTexture t=env;
    t.m_pPixelOwner=&env;
    t.m_bBlend=true;
    t.m_bTexAlpha=false;
    t.m_bAlphaTest=false;
    t.m_bFullyTransparent=false;
    t.m_fConstAlpha=std::clamp(strength,0.0f,.5f)*std::clamp(objectAlpha,0.0f,1.0f);
    t.m_nBlendOp=0;
    t.m_pEnvMap=nullptr;
    return t;
}
}
#endif
