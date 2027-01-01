#pragma once

// Player stance changes for the port's vertical sphere approximation. All
// dimension values are half-extents, positions are box centres.
#include <algorithm>
#include <cmath>
#include "ltworldcollide.h"

namespace LTPlayerResize
{
inline bool Valid(const float* d)
{
    if (!d) return false;
    for (int i = 0; i < 3; ++i)
        if (!std::isfinite(d[i]) || d[i] < 4.f || d[i] > 1024.f) return false;
    return true;
}
inline float Radius(const float* d) { return std::min(d[0], d[2]); }
inline float Extent(const float* d, bool centreSphere)
{
    const float r = Radius(d);
    return centreSphere ? r : std::max(r, d[1]);
}

// Test the entire new vertical shape, rather than only the endpoints.
// The ground and head spheres agree with LTScene_MoveWithCollision.
// Additional overlapping samples catch intervening thin ledges and beams.
// Small tolerance permits the mover's resting skin at a floor or wall.
inline bool TryResize(const float* pos, const float* oldDims, const float* newDims,
                      bool centreSphere, const CLTWorldCollide* col, float* out)
{
    if (!pos || !out || !Valid(oldDims) || !Valid(newDims)) return false;
    for (int i = 0; i < 3; ++i) if (!std::isfinite(pos[i])) return false;
    const float r = Radius(newDims);
    const float newExtent = Extent(newDims, centreSphere);
    const float bottom = pos[1] - Extent(oldDims, centreSphere);
    const float newY = bottom + newExtent;
    if (col)
    {
        // Use the identical shape as the actual movement solver; no gaps
        // between sampled spheres that might admit a narrow stair edge.
        const float p[3] = {pos[0], newY, pos[2]};
        if (col->OverlapsCapsule(p, r - .02f, newExtent-r)) return false;
    }
    out[0] = pos[0]; out[1] = newY; out[2] = pos[2];
    return true;
}

// Travel vertically without horizontal push-out, stopping at the first
// collision rather than testing only the end of the lift/drop.
inline float VerticalTravel(const CLTWorldCollide& col, const float* pos,
                           float distance, float r, float half)
{
    const int steps=std::max(1,(int)std::ceil(std::fabs(distance)/(r*.25f)));
    float previous=0.f;
    float probe[3]={pos[0],pos[1],pos[2]};
    for (int i=1;i<=steps;++i)
    {
        const float next=distance*float(i)/steps;
        probe[1]=pos[1]+next;
        if (col.OverlapsCapsule(probe,r,half))
        {
            float lo=previous,hi=next;
            for (int j=0;j<12;++j)
            {
                const float mid=(lo+hi)*.5f;
                probe[1]=pos[1]+mid;
                if (col.OverlapsCapsule(probe,r,half)) hi=mid; else lo=mid;
            }
            return lo;
        }
        previous=next;
    }
    return distance;
}

inline void Move(const CLTWorldCollide& col, float* pos, const float* delta,
                 const float* dims, bool wasGround, float stair, bool* ground)
{
    const float r=Radius(dims), half=Extent(dims,false)-r;
    float start[3]={pos[0],pos[1],pos[2]};
    col.MoveCapsule(pos,delta,r,half,ground);
    const float flat=std::fabs(delta[0])+std::fabs(delta[2]);
    // Only try stairs from the ground, never on a jump or falling move.
    stair=std::min(stair,r*.9f);
    if (!wasGround || delta[1]>.5f || stair<=0.f || flat<=.01f ||
        col.OverlapsCapsule(start,r-.02f,half)) return;
    const auto progress=[&](const float* p) {
        return ((p[0]-start[0])*delta[0]+(p[2]-start[2])*delta[2]) /
               (delta[0]*delta[0]+delta[2]*delta[2]);
    };
    // Preserve wall sliding unless a step actually gains forward progress.
    if (progress(pos)>=.95f)
    {
        // A rounded foot sliding upward onto a narrow tread can already
        // have made enough progress, yet fail the usual 45-degree contact
        // normal test. Keep its actual walkable-face support while ascending.
        if (ground && !*ground && pos[1]>start[1]+.02f &&
            col.CapsuleStepSupport(pos,r,half)) *ground=true;
        return;
    }
    const float lift=VerticalTravel(col,start,stair,r,half);
    if (lift<stair-.02f) return; // the head/body hits an overhead obstacle
    float raised[3]={start[0],start[1]+lift,start[2]};
    const float forward[3]={delta[0],0.f,delta[2]};
    col.MoveCapsule(raised,forward,r,half,nullptr);
    if (progress(raised)<=progress(pos)+.001f ||
        col.OverlapsCapsule(raised,r,half)) return;
    raised[1]+=VerticalTravel(col,raised,-(lift+1.f),r,half);
    // Don't use step assistance to hop over gaps or land on a wall edge.
    // The drop may stop at the very front of an open-backed tread; its
    // radial contact normal can be steep even though the tread is flat.
    // Accept that support only for an ascending, collision-free path.
    if ((!col.CapsuleGrounded(raised,r,half) &&
         !(raised[1]>start[1]+.02f && col.CapsuleStepSupport(raised,r,half))) ||
        col.OverlapsCapsule(raised,r-.02f,half)) return;
    for (int k=0;k<3;++k) pos[k]=raised[k];
    if (ground) *ground=true;
}
} // namespace LTPlayerResize
