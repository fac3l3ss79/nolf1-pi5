// CPU-only tests against the actual collision grid and moving brush path.
#include "windows.h"
#include "lithtech.h"
#include "../world/ltworld.h"
#include "../world/ltworldcollide.h"
#include "../world/ltmodellocalocclusion.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace LTModelLocalOcclusion;

static void face(LTWorldModelHeader& M, float x, unsigned flags)
{
    LTWorldSurface sf{};
    sf.m_nFlags = flags;
    LTWorldPoly po{};
    po.m_nSurface = M.m_Surfaces.size();
    M.m_Surfaces.push_back(sf);
    const float points[][3] = {{x,-20,-20}, {x,20,-20}, {x,0,20}};
    for (const auto& pos : points)
    {
        LTWorldPolyVert v{};
        v.m_nPoint = M.m_Points.size();
        LTWorldPoint pt{};
        for (int k=0;k<3;++k) pt.m_Pos[k] = pos[k];
        M.m_Points.push_back(pt);
        po.m_Verts.push_back(v);
    }
    M.m_Polys.push_back(po);
}
int main(int argc, char** argv)
{
    if (argc==2) { assert(Enabled()==(std::strcmp(argv[1],"1")==0)); return 0; }
    bool yes = true, no = false;
    assert(StaticClips(true,nullptr) && !StaticClips(false,nullptr));
    assert(!StaticClips(true,&no) && StaticClips(false,&yes));
    assert(DynamicClips(true,false,false));
    assert(!DynamicClips(false,false,false) && !DynamicClips(true,true,false) &&
           !DynamicClips(true,false,true));
    Budget budget;
    unsigned per = 0;
    for (unsigned i=0;i<kMaxPerModel;++i) assert(budget.Take(per));
    assert(!budget.Take(per) && budget.skipped==1);
    for (unsigned i=kMaxPerModel;i<kMaxPerFrame;++i) { per=0; assert(budget.Take(per)); }
    per=0;
    assert(!budget.Take(per) && budget.tested==kMaxPerFrame && budget.skipped==2);

    const float eye[]={0,0,0}, lamp[]={100,0,0};
    float a[3], b[3];
    assert(Segment(eye,lamp,a,b) && a[0]==2.f && b[0]==98.f);
    const float nearPos[]={2,0,0}, farPos[]={5000,0,0}, badPos[]={NAN,0,0};
    assert(!Segment(eye,nearPos,a,b) && !Segment(eye,farPos,a,b) && !Segment(eye,badPos,a,b));
    float hit[3], normal[3], t;
    CLTWorld world;
    // The test owns this non-const world, so populate synthetic parsed
    // models through its read-only accessor (no external level required).
    auto& models=const_cast<std::vector<LTWorldModelHeader>&>(world.GetModels());
    LTWorldModelHeader main{};
    main.m_sName="PhysicsBSP"; main.m_bBodyParsed=true;
    face(main,20,1 | (1<<2));   // invisible but solid
    face(main,30,1 | (1<<3));   // transparent but solid
    face(main,40,1 | (1<<4));   // sky
    face(main,60,1);            // opaque wall behind those
    models.push_back(main);
    LTWorldModelHeader door{};
    door.m_sName="DoorTest"; door.m_bBodyParsed=true;
    face(door,50,1); face(door,45,1 | (1<<2));
    models.push_back(door);
    CLTWorldCollide col;
    col.SetExcluded({"DoorTest"});
    col.Build(world);
    const float noWall[]={55,0,0};
    assert(Segment(eye,noWall,a,b));
    assert(col.RaySegment(a,b,hit,normal,&t)); // gameplay still sees the clip brush
    assert(!col.RayLightBlocked(world,a,b));
    assert(Segment(eye,lamp,a,b));
    assert(col.RayLightBlocked(world,a,b));  // wall behind non-opaque surfaces
    assert(col.RayLightBlocked(world,b,a));  // both directions
    col.SetModelOff(0,true);
    assert(!col.RayLightBlocked(world,a,b));
    col.SetModelOff(0,false);
    // Dynamic brush metadata selects only known opaque solid polygons.
    const std::vector<float> doorTris={50,-20,-20,50,20,-20,50,0,20};
    const std::vector<void*> owners={nullptr};
    col.SetDynamic(doorTris);
    col.SetDynamicOwners(owners,{LTWorldPolyId(1,0)});
    assert(Segment(eye,noWall,a,b));
    assert(col.RayLightBlocked(world,a,b));
    assert(col.RayLightBlocked(world,b,a));
    // An invisible door/blocker is not an optical shadow.
    col.SetDynamicOwners(owners,{LTWorldPolyId(1,1)});
    assert(!col.RayLightBlocked(world,a,b));
    col.SetDynamicOwners(owners,{0});
    assert(!col.RayLightBlocked(world,a,b)); // unknown geometry: fail open
    col.SetDynamic(doorTris);
    col.SetDynamicOwners(owners,{LTWorldPolyId(1,0)});
    col.SetDynamic({}); // moved out of the ray (opened)
    assert(!col.RayLightBlocked(world,a,b));
    puts("local occlusion tests passed (actual static grid and live brush)");
}
