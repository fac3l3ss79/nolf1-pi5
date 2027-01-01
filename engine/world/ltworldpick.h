#ifndef LT_WORLD_PICK_H
#define LT_WORLD_PICK_H

#include "ltworld.h"
#include <cmath>

namespace LTWorldPick
{
    // Intersect exactly the triangle fan used by DrawModel, from either side.
    // The direction should be unit length; t is then the distance in world units.
    inline bool RayTriangle(const float* eye, const float* dir,
                            const float* a, const float* b, const float* c,
                            float maxDistance, float& distance)
    {
        double e1[3], e2[3], s[3];
        for (int k=0;k<3;++k)
        {
            e1[k]=double(b[k])-a[k]; e2[k]=double(c[k])-a[k];
            s[k]=double(eye[k])-a[k];
        }
        const double p[3]={dir[1]*e2[2]-dir[2]*e2[1],
                           dir[2]*e2[0]-dir[0]*e2[2],
                           dir[0]*e2[1]-dir[1]*e2[0]};
        const double det=e1[0]*p[0]+e1[1]*p[1]+e1[2]*p[2];
        if (!std::isfinite(det) || std::fabs(det)<1e-10) return false;
        const double u=(s[0]*p[0]+s[1]*p[1]+s[2]*p[2])/det;
        if (!(u>=-1e-7 && u<=1.0000001)) return false;
        const double q[3]={s[1]*e1[2]-s[2]*e1[1],
                           s[2]*e1[0]-s[0]*e1[2],
                           s[0]*e1[1]-s[1]*e1[0]};
        const double v=(dir[0]*q[0]+dir[1]*q[1]+dir[2]*q[2])/det;
        if (!(v>=-1e-7 && u+v<=1.0000001)) return false;
        const double t=(e2[0]*q[0]+e2[1]*q[1]+e2[2]*q[2])/det;
        if (!(t>=0.01 && t<=maxDistance)) return false;
        distance=static_cast<float>(t);
        return true;
    }

    inline bool RayPoly(const LTWorldModelHeader& model, const LTWorldPoly& poly,
                        const float* eye, const float* dir, float maxDistance, float& distance)
    {
        if (poly.m_Verts.size()<3) return false;
        const auto first=poly.m_Verts[0].m_nPoint;
        if (first>=model.m_Points.size()) return false;
        bool found=false;
        for (size_t j=1;j+1<poly.m_Verts.size();++j)
        {
            const auto b=poly.m_Verts[j].m_nPoint;
            const auto c=poly.m_Verts[j+1].m_nPoint;
            if (b>=model.m_Points.size() || c>=model.m_Points.size()) continue;
            float t;
            if (RayTriangle(eye,dir,model.m_Points[first].m_Pos,
                            model.m_Points[b].m_Pos,model.m_Points[c].m_Pos,maxDistance,t))
            {
                maxDistance=distance=t;
                found=true;
            }
        }
        return found;
    }
}
#endif
