#pragma once
#include <cmath>

namespace LTPlayerCamera
{
// Restrict the final eye (after head bob, duck, stair smoothing and shake)
// to the actual capsule, leaving clearance for the four-unit near plane.
// Shrinking the capsule radius leaves the corresponding clearance from its
// rounded caps as well as the sides.
inline bool Constrain(const float* centre, const float* dims, float* eye)
{
    for (int k=0;k<3;++k)
        if (!std::isfinite(centre[k]) || !std::isfinite(dims[k]) ||
            !std::isfinite(eye[k]) || dims[k]<4.f || dims[k]>1024.f) return false;
    const float r=dims[0]<dims[2]?dims[0]:dims[2];
    const float half=dims[1]>r?dims[1]-r:0.f;
    const float safeR=r>14.f?r-7.f:r*.5f;
    const float lo=centre[1]-half,hi=centre[1]+half;
    const float y=eye[1]<lo?lo:eye[1]>hi?hi:eye[1];
    const float d[3]={eye[0]-centre[0],eye[1]-y,eye[2]-centre[2]};
    const float len=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
    if (len<=safeR) return false;
    const float scale=safeR/len;
    eye[0]=centre[0]+d[0]*scale; eye[1]=y+d[1]*scale; eye[2]=centre[2]+d[2]*scale;
    return true;
}
}
