#include "../world/ltworldpick.h"
#include <cassert>
#include <cstdio>

int main()
{
    const float a[]={-2,-2,10},b[]={2,-2,10},c[]={2,2,10},d[]={-2,2,10};
    const float front[]={0,0,0},back[]={0,0,20},forward[]={0,0,1},reverse[]={0,0,-1};
    const float miss[]={3,0,0},along[]={1,0,0};
    float t=0;
    using namespace LTWorldPick;
    assert(RayTriangle(front,forward,a,b,c,20,t) && t==10);
    assert(RayTriangle(back,reverse,a,b,c,20,t) && t==10);
    assert(RayTriangle(front,forward,a,c,b,20,t) && t==10);
    assert(!RayTriangle(front,reverse,a,b,c,20,t));
    assert(!RayTriangle(miss,forward,a,b,c,20,t));
    assert(!RayTriangle(front,along,a,b,c,20,t));
    assert(!RayTriangle(front,forward,a,b,c,9,t));
    assert(!RayTriangle(front,forward,a,a,c,20,t));

    LTWorldModelHeader model{};
    LTWorldPoly poly{};
    model.m_Points.resize(4);
    const float* points[]={a,b,c,d};
    for (unsigned i=0;i<4;++i)
    {
        for(int k=0;k<3;++k) model.m_Points[i].m_Pos[k]=points[i][k];
        LTWorldPolyVert v{}; v.m_nPoint=i; poly.m_Verts.push_back(v);
    }
    const float secondTriangle[]={-1,1,0};
    assert(RayPoly(model,poly,secondTriangle,forward,20,t) && t==10);
    assert(RayPoly(model,poly,back,reverse,20,t) && t==10);
    poly.m_Verts[0].m_nPoint=99;
    assert(!RayPoly(model,poly,front,forward,20,t));
    poly.m_Verts.resize(2);
    assert(!RayPoly(model,poly,front,forward,20,t));
    puts("PASS: both-sided ray/triangle and fan intersections, misses, malformed and degenerate geometry");
}
