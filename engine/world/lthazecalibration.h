#ifndef LT_HAZE_CALIBRATION_H
#define LT_HAZE_CALIBRATION_H

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace LTHaze
{
inline std::string Normalise(std::string s)
{
    for (char& c : s)
        c = c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

inline std::vector<std::string> Selectors(const char* list)
{
    std::vector<std::string> out;
    if (!list) return out;
    const std::string s(list);
    for (size_t start=0; start<s.size();)
    {
        const size_t end=s.find(',',start);
        std::string token=s.substr(start,end==std::string::npos ? end : end-start);
        const size_t first=token.find_first_not_of(" \t");
        if (first!=std::string::npos)
            out.push_back(Normalise(token.substr(first,token.find_last_not_of(" \t")-first+1)));
        if (end==std::string::npos) break;
        start=end+1;
    }
    return out;
}

inline bool Matches(const std::vector<std::string>& selectors,const std::string& path)
{
    if (selectors.empty()) return false;
    const std::string name=Normalise(path);
    for (const auto& selector:selectors)
        if (!selector.empty() && name.find(selector)!=std::string::npos) return true;
    return false;
}

inline float Setting(const char* text,float fallback,float low,float high)
{
    if (!text || !*text) return fallback;
    char* end=nullptr;
    const float value=std::strtof(text,&end);
    return end!=text && !*end && std::isfinite(value) ? std::clamp(value,low,high) : fallback;
}

// Exact case-insensitive, slash-normalised match without allocating
// temporary copies of paths on every PolyGrid draw.
inline bool PathEquals(std::string_view path,std::string_view normalised)
{
    if (path.size()!=normalised.size()) return false;
    for (size_t i=0;i<path.size();++i)
    {
        const char c=path[i]=='/'?'\\':static_cast<char>(std::tolower(static_cast<unsigned char>(path[i])));
        if (c!=normalised[i]) return false;
    }
    return true;
}

// The blue 9x9 training pool never receives room-smoke filtering.
inline bool TrainingWaterGrid(const std::string& world,const std::string& source,int blend)
{
    return blend==0 && PathEquals(world,"worlds\\t05s01") &&
           PathEquals(source,"spr\\spr0031.spr");
}

// Only the indoor smoke sprite; a shared water frame cannot qualify.
inline bool RoomGrid(const std::string& world,const std::string& source,int blend)
{
    return blend==0 && PathEquals(world,"worlds\\t05s01") &&
           PathEquals(source,"spr\\spr0033.spr");
}

// The logged white 8x8 indoor grid alone gets the dynamic room correction.
inline bool DynamicRoomSource(const std::string& source)
{
    return Normalise(source)=="spr\\spr0033.spr";
}

// Only an explicit zero disables the calibrated defaults.
inline bool DefaultRoomOn(const char* value)
{
    return !value || std::string(value)!="0";
}

inline bool RoomEnabled()
{
    static const bool enabled=DefaultRoomOn(std::getenv("LT_HAZE_ROOM"));
    return enabled;
}

inline bool DynamicRoomEnabled()
{
    static const bool enabled=DefaultRoomOn(std::getenv("LT_HAZE_ROOM_DYNAMIC"));
    return enabled;
}

inline float RoomContrast(const char* value)
{
    return Setting(value,1.80f,0.0f,3.0f);
}

inline bool RoomTraceEnabled()
{
    static const bool enabled=[] {
        const char* value=std::getenv("LT_HAZE_ROOM_TRACE");
        return value && std::string(value)=="1";
    }();
    return enabled;
}

// The Pi capture of S4 showed the opposite screen-space drift from the
// reference. Reverse the signed pan displacement, not the authored origin
// nor the mesh/UV scales; +1 is the original S4 direction for comparison.
inline int RoomDirection(const char* value)
{
    return value && std::string(value)=="1" ? 1 : -1;
}

// The client passes the same authored Pan values each update. Treat them
// as texels/second in this experimental room-only path. Keep the existing
// offset and wrap in texture space; no change to ordinary PolyGrid UVs.
inline float RoomPan(float authored,double seconds,int extent,float motion)
{
    if (!std::isfinite(authored)) return 0.0f;
    if (!std::isfinite(seconds) || extent<=0 || !std::isfinite(motion))
        return std::fmod(authored,1.0f);
    const double d=double(authored)*seconds*double(motion)/extent;
    if (!std::isfinite(d)) return std::fmod(authored,1.0f);
    return float(std::fmod(double(authored)+std::fmod(d,1.0),1.0));
}

// Gentle low-frequency deformation in grid-local coordinates: this makes
// the moving density patches change shape without moving the mesh or
// disrupting its perimeter feather. Only ~64 vertices in the indoor grid.
inline void RoomWarp(float u,float v,double seconds,float motion,float& du,float& dv)
{
    constexpr double tau=6.283185307179586;
    const float rate=std::isfinite(motion)?std::clamp(motion,0.0f,3.0f):0.0f;
    const double t=std::isfinite(seconds)?seconds*rate:0.0;
    const float strength=std::min(rate,1.0f);
    du=.035f*strength*float(std::sin(tau*(v+std::fmod(t*.025,1.0))));
    dv=.025f*strength*float(std::sin(tau*(u*.7-std::fmod(t*.018,1.0)+.21)));
}

// Use the otherwise unused negative lightmap coordinate range for
// geometry-local haze UVs. Ordinary no-lightmap vertices are (-1,-1).
// Unlike texture UVs, these coordinates do not pan or tile. Keep the
// decoding and feather width in sync with ltgles_shaders.h.
inline constexpr float kRoomUVBase=-2.0f;
inline constexpr float kRoomFeather=0.18f;
inline bool HasRoomUV(float u,float v)
{
    return u < -1.5f && v < -1.5f;
}
inline float RoomEdge(float u,float v)
{
    const float d=std::min(std::min(u,1.0f-u),std::min(v,1.0f-v));
    const float t=std::clamp(d/kRoomFeather,0.0f,1.0f);
    return t*t*(3.0f-2.0f*t);
}

// Retain at least eight coarse samples on the shortest axis of a sprite.
// A 32px puff must not become one opaque, square billboard.
inline int SafeLevel(int requested,int w,int h)
{
    int level=0;
    while (level<std::clamp(requested,0,6) && (std::min(w,h)>>(level+1))>=8) ++level;
    return level;
}

inline unsigned char Byte(float value)
{
    return static_cast<unsigned char>(std::clamp(value,0.0f,255.0f)+0.5f);
}

// Average coverage and premultiplied colours in blocks, then interpolate
// back to the ORIGINAL dimensions. Thus sprite extents and authored UVs do
// not change. Filtering in premultiplied space avoids dark borders from
// unused RGB in transparent texels. Output is ordinary straight-alpha RGBA.
inline std::vector<unsigned char> Filter(const unsigned char* src,int w,int h,
                                          int level,float opacity,bool periodic=false)
{
    if (!src || w<=0 || h<=0) return {};
    level=std::clamp(level,0,6);
    opacity=std::clamp(opacity,0.0f,1.0f);
    const size_t count=static_cast<size_t>(w)*h*4;
    if (!level)
    {
        std::vector<unsigned char> out(src,src+count);
        if (opacity!=1.0f)
            for (size_t i=3;i<count;i+=4) out[i]=Byte(out[i]*opacity);
        return out;
    }
    const int block=1<<level;
    const int cw=(w+block-1)/block, ch=(h+block-1)/block;
    struct Sample { float v[4]={}; };
    std::vector<Sample> coarse(static_cast<size_t>(cw)*ch);
    for (int by=0;by<ch;++by) for (int bx=0;bx<cw;++bx)
    {
        auto& dst=coarse[static_cast<size_t>(by)*cw+bx];
        const int x0=bx*block,y0=by*block,x1=std::min(w,x0+block),y1=std::min(h,y0+block);
        for (int y=y0;y<y1;++y) for (int x=x0;x<x1;++x)
        {
            const unsigned char* p=src+(static_cast<size_t>(y)*w+x)*4;
            const float a=p[3]/255.0f;
            for (int c=0;c<3;++c) dst.v[c]+=p[c]*a;
            dst.v[3]+=a;
        }
        const float inv=1.0f/((x1-x0)*(y1-y0));
        for (float& v:dst.v) v*=inv;
    }
    std::vector<unsigned char> out(count);
    for (int y=0;y<h;++y) for (int x=0;x<w;++x)
    {
        // A tiled PolyGrid crosses the 0/1 UV seam during panning.
        // Clamping coarse samples here would manufacture a discontinuity
        // even if the original texture tiled. Interpolate circularly.
        const float rawX=(x+0.5f)*cw/w-0.5f, rawY=(y+0.5f)*ch/h-0.5f;
        const float fx=periodic ? rawX : std::clamp((x+0.5f)/block-0.5f,0.0f,float(cw-1));
        const float fy=periodic ? rawY : std::clamp((y+0.5f)/block-0.5f,0.0f,float(ch-1));
        const int ix=int(std::floor(fx)),iy=int(std::floor(fy));
        const int x0=periodic ? (ix+cw)%cw : ix, y0=periodic ? (iy+ch)%ch : iy;
        const int x1=periodic ? (x0+1)%cw : std::min(x0+1,cw-1);
        const int y1=periodic ? (y0+1)%ch : std::min(y0+1,ch-1);
        const float u=fx-ix,v=fy-iy;
        const auto& a=coarse[static_cast<size_t>(y0)*cw+x0];
        const auto& b=coarse[static_cast<size_t>(y0)*cw+x1];
        const auto& c=coarse[static_cast<size_t>(y1)*cw+x0];
        const auto& d=coarse[static_cast<size_t>(y1)*cw+x1];
        float pix[4];
        for (int k=0;k<4;++k)
            pix[k]=(a.v[k]*(1-u)+b.v[k]*u)*(1-v)+(c.v[k]*(1-u)+d.v[k]*u)*v;
        auto* p=out.data()+(static_cast<size_t>(y)*w+x)*4;
        for (int k=0;k<3;++k) p[k]=pix[3]>0.0f ? Byte(pix[k]/pix[3]) : 0;
        p[3]=Byte(pix[3]*255.0f*opacity);
    }
    return out;
}

// Two periodic scales of the ORIGINAL frame, mixed as premultiplied colour
// and coverage. S3's coarse haze remains as the base, while the finer
// level restores moving cloud detail without the unfiltered water ripples.
// Contrast is applied around the mean alpha, before the opacity multiplier.
inline std::vector<unsigned char> RoomFilter(const unsigned char* src,int w,int h,
    int broad,int detail,float mix,float contrast,float opacity)
{
    mix=std::clamp(mix,0.0f,1.0f);
    contrast=std::clamp(contrast,0.0f,3.0f);
    opacity=std::clamp(opacity,0.0f,1.0f);
    if (mix==0.0f && contrast==1.0f)
        return Filter(src,w,h,broad,opacity,true);
    auto coarse=Filter(src,w,h,broad,1.0f,true);
    if (coarse.empty()) return coarse;
    const auto fine=Filter(src,w,h,detail,1.0f,true);
    if (fine.size()!=coarse.size()) return coarse;
    double sum=0.0;
    for (size_t q=3;q<coarse.size();q+=4)
        sum+=coarse[q]*(1.0f-mix)+fine[q]*mix;
    const float mean=float(sum/(coarse.size()/4));
    for (size_t q=0;q<coarse.size();q+=4)
    {
        const float ca=coarse[q+3]*(1.0f-mix),fa=fine[q+3]*mix;
        const float a=ca+fa;
        for (int c=0;c<3;++c)
            coarse[q+c]=a>0.0f?Byte((coarse[q+c]*ca+fine[q+c]*fa)/a):0;
        coarse[q+3]=Byte(std::clamp(mean+(a-mean)*contrast,0.0f,255.0f)*opacity);
    }
    return coarse;
}

}
#endif
