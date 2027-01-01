#include "windows.h"
#include "lithtech.h"
#include "ltworld.h"
#include "ltworldcollide.h"
#include "ltplayerresize.h"
#include "ltplayercamera.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

// Construct real static collision polygons and moving-brush triangles, with
// no game assets or runtime dependency.
static void quad(LTWorldModelHeader& m, const float (&p)[4][3])
{
    LTWorldSurface surf{};
    surf.m_nFlags = 1; // solid
    LTWorldPoly poly{};
    poly.m_nSurface = m.m_Surfaces.size();
    m.m_Surfaces.push_back(surf);
    for (auto& xyz : p)
    {
        LTWorldPoint pt{};
        std::memcpy(pt.m_Pos, xyz, sizeof(xyz));
        LTWorldPolyVert v{};
        v.m_nPoint = m.m_Points.size();
        m.m_Points.push_back(pt);
        poly.m_Verts.push_back(v);
    }
    m.m_Polys.push_back(poly);
}
static bool approx(float a, float b) { return std::fabs(a-b)<.08f; }
static void copy(float* a,const float* b) { std::memcpy(a,b,3*sizeof(float)); }
static void stairProbe(float rise, float run, float gap, float speed, bool standing, bool dynamic)
{
    CLTWorld w;
    auto& models=const_cast<std::vector<LTWorldModelHeader>&>(w.GetModels());
    LTWorldModelHeader m{}; m.m_sName="PhysicsBSP";m.m_bBodyParsed=true;
    quad(m, {{-200,0,-100},{-200,0,100},{300,0,100},{300,0,-100}});
    for(int i=0;i<8;++i) {
        float x=i*run,y=(i+1)*rise, end=x+run-gap;
        quad(m,{{x,y,-60},{x,y,60},{end,y,60},{end,y,-60}});
        quad(m,{{x,y-3,-60},{x,y,-60},{x,y,60},{x,y-3,60}});
        quad(m,{{x,y-3,-60},{end,y-3,-60},{end,y-3,60},{x,y-3,60}});
    }
    std::vector<float> triangles;
    if(dynamic)
    {
        // Keep the ground static and submit the treads as moving brushes.
        for(size_t i=1;i<m.m_Polys.size();++i)
        {
            const auto& v=m.m_Polys[i].m_Verts;
            for(int idx : {0,1,2,0,2,3})
            {
                const auto& pt=m.m_Points[v[idx].m_nPoint].m_Pos;
                triangles.insert(triangles.end(),pt,pt+3);
            }
        }
        m.m_Polys.resize(1);
    }
    models.push_back(m); CLTWorldCollide c; c.Build(w);
    if(dynamic) c.SetDynamic(triangles);
    float d[]={24,standing?53.f:24.f,24},p[]={-40,d[1]+.01f,0};bool g=true;
    int i=0;
    for(;i<300 && p[0]<7*run+4;++i) {
        float prev=p[0],delta[]={speed,g?0.f:-1.f,0};
        LTPlayerResize::Move(c,p,delta,d,g,32,&g);
        assert(g);
        assert((p[0]-prev)/speed>=.90f);
        if(!c.CapsuleGrounded(p,24.f,d[1]-24.f))
        {
            float n[3],point[3]; unsigned int poly=0;
            assert(c.CapsuleStepSupport(p,24.f,d[1]-24.f,n,point,&poly));
            assert(n[1]>=.707f && point[1]<p[1]-(d[1]-24.f));
        }
        assert(!c.OverlapsCapsule(p,23.98f,d[1]-24.f));
    }
    assert(p[0]>=7*run+4);
    assert(p[1]>d[1]+7*rise);
}
int main()
{
    // Real frame-sized moves over a flight of discrete, open-backed treads.
    // Avoid the previous false airborne frames and sub-10% forward motion.
    for(float rise : {12.f,18.f,20.f,24.f})
        for(float run : {16.f,20.f,32.f})
            for(float speed : {2.f,5.f,12.f})
                for(bool standing : {false,true})
                    for(bool dynamic : {false,true})
                        stairProbe(rise,run,5.f,speed,standing,dynamic);
    puts("PASS: 144 open-backed stair flights, grounded and >=90% forward progress at every step");
    CLTWorld w;
    auto& models=const_cast<std::vector<LTWorldModelHeader>&>(w.GetModels());
    LTWorldModelHeader m{};
    m.m_sName="PhysicsBSP"; m.m_bBodyParsed=true;
    quad(m, {{-200,0,-200},{-200,0,200},{200,0,200},{200,0,-200}});
    quad(m, {{100,0,-200},{100,120,-200},{100,120,200},{100,0,200}});
    // A low overhead slab, clear for crouching but not standing.
    quad(m, {{-180,65,-60},{-180,65,60},{-60,65,60},{-60,65,-60}});
    models.push_back(m);
    CLTWorldCollide c; c.Build(w);
    const float stand[]={24,53,24}, duck[]={24,24,24}, shortDuck[]={24,18,24};
    float pos[]={0,53.01f,0}, out[3];
    for(int i=0;i<100;++i)
    {
        assert(LTPlayerResize::TryResize(pos,stand,duck,false,&c,out));
        assert(approx(out[1],24.01f)); copy(pos,out);
        float fall[]={0,-40,0}; bool ground=false;
        c.MoveSphere(pos,fall,24,&ground);
        assert(ground&&approx(pos[1],24.01f));
        assert(LTPlayerResize::TryResize(pos,duck,stand,false,&c,out));
        assert(approx(out[1],53.01f)); copy(pos,out);
    }
    // A crouching mover remains blocked by a solid wall even on a long frame.
    assert(LTPlayerResize::TryResize(pos,stand,duck,false,&c,out));
    float right[]={160,0,0};bool ground=false;
    c.MoveSphere(out,right,24,&ground);
    assert(out[0]<76.1f&&out[0]>75.8f&&ground);
    // Standing is blocked by static overhead geometry, old position is not
    // mutated and the output is left untouched on failure.
    float under[]={-120,24.01f,0};float untouched[]={7,8,9};
    assert(!LTPlayerResize::TryResize(under,duck,stand,false,&c,untouched));
    assert(approx(under[1],24.01f)&&untouched[0]==7&&untouched[1]==8);
    // Moving world-model ceiling uses the same collision set.
    c.SetDynamic({-40,65,-40, -40,65,40, 40,65,40, -40,65,-40, 40,65,40, 40,65,-40});
    float duckPos[]={0,24.01f,0};
    assert(!LTPlayerResize::TryResize(duckPos,duck,stand,false,&c,out));
    c.SetDynamic({});
    assert(LTPlayerResize::TryResize(duckPos,duck,stand,false,&c,out));
    assert(approx(out[1],53.01f));
    // When authored height is below horizontal radius, preserve the
    // mover's real sphere bottom rather than inventing a downward offset.
    assert(LTPlayerResize::TryResize(duckPos,duck,shortDuck,false,&c,out));
    assert(approx(out[1],24.01f));
    // Centre-sphere compatibility mode has no height-dependent floor offset.
    assert(LTPlayerResize::TryResize(duckPos,stand,duck,true,&c,out));
    assert(approx(out[1],24.01f));
    float tiny[]={1,1,1},invalid[]={24,NAN,24};
    assert(!LTPlayerResize::Valid(tiny)&&!LTPlayerResize::Valid(invalid));
    assert(!LTPlayerResize::TryResize(duckPos,duck,tiny,false,&c,out));
    assert(!LTPlayerResize::TryResize(duckPos,duck,invalid,false,&c,out));
    // Airborne resize preserves the collider bottom (does not snap to floor).
    float air[]={0,153,0};
    assert(LTPlayerResize::TryResize(air,stand,duck,false,&c,out));
    assert(approx(out[1],124));
    // Full-body translation: a narrow obstacle that the lower and upper
    // spheres of a tall capsule can miss at its midsection.
    CLTWorld narrow;
    auto& nm=const_cast<std::vector<LTWorldModelHeader>&>(narrow.GetModels());
    LTWorldModelHeader n{}; n.m_sName="PhysicsBSP"; n.m_bBodyParsed=true;
    quad(n, {{-200,0,-200},{-200,0,200},{200,0,200},{200,0,-200}});
    quad(n, {{0,51,-30},{0,55,-30},{0,55,30},{0,51,30}});
    nm.push_back(n);
    CLTWorldCollide nc; nc.Build(narrow);
    float body[]={-80,53.01f,0}, across[]={160,0,0};
    LTPlayerResize::Move(nc,body,across,stand,true,0,&ground);
    assert(body[0]<-23.9f && ground);
    assert(!nc.OverlapsCapsule(body,23.98f,29.f));
    // Low overhead lip: can enter while crouched, but cannot rise through
    // its underside or lift/step into it. Test both static and dynamic faces.
    float underRoof[]={-120,24.01f,0}, up[]={0,150,0};
    LTPlayerResize::Move(c,underRoof,up,duck,true,22,&ground);
    assert(underRoof[1]<41.1f);
    assert(!c.OverlapsCapsule(underRoof,23.98f,0.f));
    c.SetDynamic({-40,65,-40,-40,65,40,40,65,40,-40,65,-40,40,65,40,40,65,-40});
    float dynamicUnder[]={0,24.01f,0};
    LTPlayerResize::Move(c,dynamicUnder,up,duck,true,22,&ground);
    assert(dynamicUnder[1]<41.1f);
    c.SetDynamic({});
    // Actual crouch-walk, release under the overhang, walk out, then stand.
    float walkUnder[]={-30,24.01f,0}, inward[]={-90,0,0};
    LTPlayerResize::Move(c,walkUnder,inward,duck,true,22,&ground);
    assert(approx(walkUnder[0],-120.f)&&ground);
    assert(!LTPlayerResize::TryResize(walkUnder,duck,stand,false,&c,out));
    float outward[]={120,0,0};
    LTPlayerResize::Move(c,walkUnder,outward,duck,true,22,&ground);
    assert(ground&&LTPlayerResize::TryResize(walkUnder,duck,stand,false,&c,out));
    // The full height must stop at a low horizontal lip from the side;
    // a crouched mover can pass directly underneath it.
    float walkStanding[]={-30,53.01f,0};
    LTPlayerResize::Move(c,walkStanding,inward,stand,true,22,&ground);
    assert(walkStanding[0]>-37.f && !c.OverlapsCapsule(walkStanding,23.98f,29.f));
    // Slide along an ordinary wall instead of sticking or crossing it.
    float slide[]={65,53.01f,-80}, diagonal[]={60,-.1f,70};
    LTPlayerResize::Move(c,slide,diagonal,stand,true,22,&ground);
    assert(slide[0]<76.1f&&slide[2]>-20.f&&ground);
    // Long falls onto a single thin polygon, including a runaway delta.
    float high[]={0,2000,0}, longFall[]={0,-100000,0};
    LTPlayerResize::Move(c,high,longFall,duck,false,22,&ground);
    assert(ground&&approx(high[1],24.01f));
    // Stair tread, riser and ceiling: ordinary step remains traversable,
    // but no lift is allowed into a low overhead obstruction.
    CLTWorld stairs;
    auto& sm=const_cast<std::vector<LTWorldModelHeader>&>(stairs.GetModels());
    LTWorldModelHeader st{}; st.m_sName="PhysicsBSP";st.m_bBodyParsed=true;
    quad(st, {{-200,0,-200},{-200,0,200},{200,0,200},{200,0,-200}});
    quad(st, {{0,0,-80},{0,12,-80},{0,12,80},{0,0,80}});
    quad(st, {{0,12,-80},{0,12,80},{100,12,80},{100,12,-80}});
    sm.push_back(st);
    CLTWorldCollide sc;sc.Build(stairs);
    float stairPos[]={-40,24.01f,0}, stepAhead[]={65,-.1f,0};
    LTPlayerResize::Move(sc,stairPos,stepAhead,duck,true,22,&ground);
    assert(stairPos[0]>15&&ground&&approx(stairPos[1],36.01f));
    sc.SetDynamic({-80,55,-80,-80,55,80,100,55,80,-80,55,-80,100,55,80,100,55,-80});
    float blockedStep[]={-40,24.01f,0};
    LTPlayerResize::Move(sc,blockedStep,stepAhead,duck,true,22,&ground);
    assert(blockedStep[0]<0 && !sc.OverlapsCapsule(blockedStep,23.98f,0.f));
    // No false support from a wall, from below a tread, or across a gap.
    float besideWall[]={76.01f,100.f,0};
    assert(!c.CapsuleStepSupport(besideWall,24.f,29.f));
    float underside[]={-120,40.5f,0};
    assert(!c.CapsuleStepSupport(underside,24.f,0.f));
    float unsupported[]={0,150.f,0};
    assert(!c.CapsuleStepSupport(unsupported,24.f,29.f));
    float jumping[]={-30,53.01f,0},jump[]={5,12,0};
    LTPlayerResize::Move(c,jumping,jump,stand,true,32,&ground);
    assert(!ground && approx(jumping[1],65.01f));
    // Eye height must stay inside the ACTUAL crouch shape even when the
    // game requests the standing eye, with enough near-plane clearance.
    float eye[]={0,65.01f,0};
    assert(LTPlayerCamera::Constrain(duckPos,duck,eye) && approx(eye[1],41.01f));
    float standPos[]={0,53.01f,0}, standingEye[]={0,94.01f,0};
    assert(!LTPlayerCamera::Constrain(standPos,stand,standingEye));
    float offsetEye[]={15,70,10};
    assert(LTPlayerCamera::Constrain(duckPos,duck,offsetEye));
    float dx=offsetEye[0]-duckPos[0],dy=offsetEye[1]-duckPos[1],dz=offsetEye[2]-duckPos[2];
    assert(dx*dx+dy*dy+dz*dz<17.01f*17.01f);
    puts("PASS: unified capsule, middle obstruction, static/dynamic ceilings, thin floor, stair clearance, and collider-bound camera");
    puts("PASS: atomic stance resize, 100 transitions, floor, wall, static/dynamic ceilings, invalid bounds and airborne resize");
}
