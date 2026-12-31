#include "windows.h"
#include "lithtech.h"
#include "../world/ltworld.h"
#include "../world/ltworldcollide.h"
#include "../world/ltcharactershadow.h"
#include "../shared/ltshadowcamera.h"
#include "../render/lt3d.h"
#include <cassert>
#include <cstdio>
using namespace LTCharacterShadow;

static void floorQuad(LTWorldModelHeader& M, float x0,float x1,float y,unsigned flags,
                      float ny=1.0f)
{
    LTWorldSurface sf{};
    sf.m_nFlags=flags; sf.m_nPlane=M.m_Planes.size();
    LTWorldPlane plane{};
    plane.m_Normal[1]=ny; plane.m_Dist=y*ny;
    M.m_Planes.push_back(plane);
    LTWorldPoly po{};
    po.m_nSurface=M.m_Surfaces.size();
    M.m_Surfaces.push_back(sf);
    const float points[][3]={{x0,y,-50},{x0,y,50},{x1,y,50},{x1,y,-50}};
    for(const auto& pos:points) {
        LTWorldPoint pt{}; LTWorldPolyVert v{};
        v.m_nPoint=M.m_Points.size();
        for(int k=0;k<3;++k) pt.m_Pos[k]=pos[k];
        M.m_Points.push_back(pt);
        po.m_Verts.push_back(v);
    }
    M.m_Polys.push_back(po);
}

int main()
{
    // Lifecycle regression: repeated cinematic updates, an extra cleanup
    // at level exit, entering/leaving after a pause menu, and explicit None.
    LTShadowCamera::State camera;
    int restored = 99;
    assert(!camera.Restore(restored) && restored == 99);
    assert(camera.Suppress(1));
    for (int i=0;i<500;++i) assert(!camera.Suppress(0));
    assert(camera.Restore(restored) && restored == 1);
    assert(!camera.Restore(restored) && restored == 1);
    assert(camera.Suppress(3));
    assert(camera.Suppress(2)); // if changed during cinematic, still suppress
    assert(camera.Restore(restored) && restored == 3);
    assert(camera.Suppress(restored));
    assert(camera.Restore(restored) && restored == 3);
    assert(!camera.Suppress(0));
    assert(camera.Restore(restored) && restored == 0);
    assert(LTShadowCamera::RecoverStaleZero(1,0));
    assert(!LTShadowCamera::RecoverStaleZero(0,0));
    assert(!LTShadowCamera::RecoverStaleZero(1,2));
    assert(!LTShadowCamera::RecoverStaleZero(0,1));

    // Both startup recovery and render use this default-on switch.
    assert(EnabledValue(nullptr));
    assert(EnabledValue(""));
    assert(EnabledValue("1"));
    assert(!EnabledValue("0"));
    assert(!EnabledValue("invalid"));

    Settings s;
    assert(!s.Active()); // unconfigured scene
    s.enabled=EnabledValue(nullptr); assert(s.Active());
    s.enabled=EnabledValue("0"); assert(!s.Active());
    s.enabled=true; assert(s.Active());
    s.draw=false; assert(!s.Active()); s.draw=true;
    s.maxModelShadows=0; assert(!s.Active()); s.maxModelShadows=1;
    s.alpha=0; assert(!s.Active()); s.alpha=230;
    Caster c{{0,40,0},{12,40,12}};
    const float hit[]={0,0,0}, up[]={0,1,0}, eye[]={0,40,100};
    Footprint f;
    assert(BuildFootprint(s,c,hit,up,eye,f));
    const float nearAlpha=f.strength;
    assert(f.radius>16 && f.radius<17 && f.normal[1]==1 && nearAlpha>0.89f);
    const float wall[]={1,0,0}, below[]={0,-48,0}, farEye[]={0,0,2500};
    assert(!BuildFootprint(s,c,hit,wall,eye,f));
    assert(!BuildFootprint(s,c,below,up,eye,f));
    assert(!BuildFootprint(s,c,hit,up,farEye,f));
    const float air[]={0,-20,0};
    assert(BuildFootprint(s,c,air,up,eye,f) && f.strength<nearAlpha);
    assert(BuildFootprint(s,c,hit,up,eye,f));
    assert(AlphaBucket(0)==0 && AlphaBucket(1)==AlphaSteps);
    assert(Mask(0,0.5f)==0 && Mask(0.5f,1)==0 && Mask(0.5f,0.5f)>0.6f);
    assert(std::fabs(Mask(0.25f,0.5f)-Mask(0.75f,0.5f))<1e-6f);
    const float large[]={-100,0,-100,100,0,-100,0,0,100};
    const auto clipped=ClipTriangle(f,large);
    assert(clipped.size()>=3);
    for(const auto& v:clipped) {
        assert(v.u>=-1e-5f && v.u<=1.00001f && v.v>=-1e-5f && v.v<=1.00001f);
        assert(std::fabs(v.pos[1]-f.bias)<1e-5f);
    }
    const float differentLevel[]={-10,-20,-10,10,-20,-10,0,-20,10};
    assert(ClipTriangle(f,differentLevel).empty());
    const float slopedNormal[]={-0.4472136f,0.8944272f,0};
    const float slope[]={-20,-10,-20,20,10,-20,0,0,20};
    assert(BuildFootprint(s,c,hit,slopedNormal,eye,f));
    assert(ClipTriangle(f,slope).size()>=3);

    // Actual world collision-grid receiver filtering. The two main floor
    // quads share an edge; the other coplanar faces must not be included.
    CLTWorld world;
    auto& models=const_cast<std::vector<LTWorldModelHeader>&>(world.GetModels());
    LTWorldModelHeader main{};
    main.m_sName="PhysicsBSP"; main.m_bBodyParsed=true; main.m_nInfoFlags=(1u<<2);
    floorQuad(main,-50,0,0,1);
    floorQuad(main,0,50,0,1);
    floorQuad(main,-50,50,-10,1);
    floorQuad(main,-50,50,0,1|(1<<2));
    floorQuad(main,-50,50,0,1|(1<<3));
    floorQuad(main,-50,50,0,1|(1<<5));
    floorQuad(main,-50,50,0,1,-1.0f);
    models.push_back(main);
    LTWorldModelHeader brush{};
    brush.m_sName="MovingFloor"; brush.m_bBodyParsed=true; brush.m_nInfoFlags=(1u<<1);
    floorQuad(brush,-50,50,0,1); models.push_back(brush);
    CLTWorldCollide collide; collide.Build(world);
    std::vector<float> tris;
    collide.GatherShadowReceivers(world,LTWorldPolyId(0,0),hit,up,17,tris);
    assert(tris.size()==36); // four triangles, exactly once each
    for(size_t i=0;i<tris.size();i+=9) {
        assert(BuildFootprint(s,c,hit,up,eye,f));
        assert(ClipTriangle(f,&tris[i]).size()>=3);
    }
    for(unsigned q=3;q<=6;++q) {
        collide.GatherShadowReceivers(world,LTWorldPolyId(0,q),hit,up,17,tris);
        assert(tris.empty());
    }
    collide.GatherShadowReceivers(world,LTWorldPolyId(1,0),hit,up,17,tris);
    assert(tris.empty());
    float point[3],normal[3],frac; unsigned id=0;
    const float from[]={-3,40,0},to[]={-3,-20,0};
    assert(collide.RaySegment(from,to,point,normal,&frac,&id));
    assert(id==LTWorldPolyId(0,0) && std::fabs(point[1])<1e-4f && normal[1]>0.99f);
    LTWorldCollide_BuildFor(&world);
    assert(LTWorldCollide_ReadyFor(&world));
    CLTWorld other;
    assert(!LTWorldCollide_ReadyFor(&other));
    LTWorldCollide_Reset();

    // Blended triangles must darken an opaque receiver without taking
    // ownership of its depth, and must fail behind nearer geometry.
    constexpr int N=32;
    std::vector<unsigned char> rgba(N*N*4,200);
    std::vector<float> depth(N*N,0.4f);
    LT3DTarget target;
    target.m_pRGBA=rgba.data(); target.m_pDepth=depth.data();
    target.m_Width=N; target.m_Height=N;
    unsigned char black[]={0,0,0,128};
    LT3DTexture tex;
    tex.m_pRGBA=black; tex.m_Width=tex.m_Height=1;
    tex.m_bBlend=true; tex.m_bTexAlpha=true;
    LT3DVert v[3]{};
    const float xy[3][2]={{-0.9f,-0.9f},{0.9f,-0.9f},{0.0f,0.9f}};
    for(int k=0;k<3;++k) {
        v[k].m_Clip[0]=xy[k][0];v[k].m_Clip[1]=xy[k][1];
        v[k].m_Clip[2]=0.5f;v[k].m_Clip[3]=1;
        v[k].m_R=v[k].m_G=v[k].m_B=1;
    }
    assert(LT3D::DrawTriangle(target,&tex,v[0],v[1],v[2],false)>0);
    const size_t mid=(N/2)*N+N/2;
    assert(rgba[mid*4]>90 && rgba[mid*4]<110 && depth[mid]==0.4f);
    std::fill(depth.begin(),depth.end(),2.0f);
    assert(LT3D::DrawTriangle(target,&tex,v[0],v[1],v[2],false)==0);
    puts("character shadow tests passed (cinematic cvar lifecycle, footprint, slope, clipping, static collision grid, depth/blend)");
}
