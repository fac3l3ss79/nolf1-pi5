// Asset-free world-rendering regression: a SkyPointer can target a sprite,
// and the later slot overlays the earlier one independently of camera XYZ.
#include "windows.h"
#include "lithtech.h"
#include "ltworldrender.h"
#include "ltfilemgr.h"
#include "ltwindow.h"
#include "../../NOLF/ClientShellDLL/SmokeEmission.h"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

using Bytes=std::vector<unsigned char>;
static void u16(Bytes& b, unsigned v){ b.push_back(v&255); b.push_back((v>>8)&255); }
static void u32(Bytes& b, unsigned v){ u16(b,v); u16(b,v>>16); }
static void f32(Bytes& b, float v){ uint32_t i; memcpy(&i,&v,4); u32(b,i); }
static void str(Bytes& b,const std::string& s){ u16(b,s.size()); b.insert(b.end(),s.begin(),s.end()); }
static void prop(Bytes& b,const char* name,int type,const Bytes& data){
    str(b,name); b.push_back(type); u32(b,0); u16(b,data.size()); b.insert(b.end(),data.begin(),data.end());
}
static Bytes string(const char* x){Bytes b; str(b,x); return b;}
static Bytes scalar(float x){Bytes b; f32(b,x); return b;}
static Bytes vector(float x,float y,float z){Bytes b; f32(b,x); f32(b,y); f32(b,z); return b;}
static void obj(Bytes& b,const char* cls,unsigned n,const Bytes& p){
    Bytes o;str(o,cls);u32(o,n);o.insert(o.end(),p.begin(),p.end());u16(b,o.size());b.insert(b.end(),o.begin(),o.end());
}
static void pointer(Bytes& b,const char* target,int index){
    Bytes p;prop(p,"SkyObjectName",0,string(target));prop(p,"Index",6,scalar(index));obj(b,"SkyPointer",2,p);
}
static void sprite(Bytes& b,const char* name,const char* filename,float z){
    Bytes p;prop(p,"Name",0,string(name));prop(p,"Filename",0,string(filename));prop(p,"Pos",1,vector(0,0,z));
    prop(p,"ScaleX",3,scalar(2));prop(p,"ScaleY",3,scalar(2));prop(p,"Glow",5,{0});
    prop(p,"ZBias",5,{0});prop(p,"Additive",5,{0});obj(b,"ScaleSprite",8,p);
}
static void write(const std::string& path,const Bytes& b){
    std::ofstream f(path,std::ios::binary);f.write((const char*)b.data(),b.size());assert(f.good());
}
static void image(const std::string& dir,const char* stem,unsigned char r,unsigned char g,unsigned char a){
    Bytes tex;u32(tex,0);u32(tex,(uint32_t)-5);u16(tex,16);u16(tex,16);u16(tex,1);u16(tex,0);tex.resize(164,0);
    for(int i=0;i<16*16;i++){tex.push_back(0);tex.push_back(g);tex.push_back(r);tex.push_back(a);}
    std::string file=std::string(stem)+".dtx";write(dir+"/"+file,tex);
    Bytes spr;u32(spr,1);u32(spr,1);u32(spr,0);u32(spr,0);u32(spr,0);str(spr,file);write(dir+"/"+stem+".spr",spr);
}
// Two flat colour halves make half a texture repeat unmistakable.
static void panTexture(const std::string& dir)
{
    Bytes tex;u32(tex,0);u32(tex,(uint32_t)-5);u16(tex,16);u16(tex,16);u16(tex,1);u16(tex,0);tex.resize(164,0);
    for(int y=0;y<16;++y) for(int x=0;x<16;++x)
    {
        tex.push_back(0);tex.push_back(x<8?0:255);
        tex.push_back(x<8?255:0);tex.push_back(255);
    }
    write(dir+"/pan_test.dtx",tex);
}
static void check(const Bytes& pixels,int w,int h){
    const auto* p=&pixels[(h/2*w+w/2)*4]; // 50% green on top of red
    if(abs(p[0]-127)>4 || abs(p[1]-128)>4 || p[2]>4){
        fprintf(stderr,"unexpected sky pixel: %u,%u,%u\n",p[0],p[1],p[2]);abort();
    }
}
// Build minimal in-memory brush geometry after the original parser/slot
// fixture has loaded. No shipped levels or textures are required.
static LTWorldModelHeader quad(const char* name,const char* tex,float z,float x,float y,float half)
{
    LTWorldModelHeader m{};
    m.m_sName=name;m.m_nInfoFlags=2;m.m_bBodyParsed=true;
    m.m_Textures.push_back(tex);
    m.m_Min[0]=x-half;m.m_Max[0]=x+half;
    m.m_Min[1]=y-half;m.m_Max[1]=y+half;
    m.m_Min[2]=m.m_Max[2]=z;
    LTWorldSurface surf{};surf.m_P[0]=1;surf.m_Q[1]=1;surf.m_nFlags=(1<<3)|(1<<5);
    m.m_Surfaces.push_back(surf);
    LTWorldPlane plane{};plane.m_Normal[2]=-1;plane.m_Dist=-z;m.m_Planes.push_back(plane);
    LTWorldPoly poly{};poly.m_nLMTexel=-1;
    for (int i=0;i<4;i++)
    {
        LTWorldPoint pt{};pt.m_Pos[0]=x+((i==0||i==3)?-half:half);
        pt.m_Pos[1]=y+(i<2?-half:half);pt.m_Pos[2]=z;m.m_Points.push_back(pt);
        LTWorldPolyVert v{};v.m_nPoint=i;v.m_RGB[0]=v.m_RGB[1]=v.m_RGB[2]=255;poly.m_Verts.push_back(v);
    }
    m.m_Polys.push_back(poly);m.m_nPolies=1;m.m_nSurfaces=1;m.m_nPoints=4;m.m_nVerts=4;m.m_nPlanes=1;
    return m;
}
struct LobbyTransforms: ILTWorldModelXform
{
    bool GetModelTransform(const std::string&, float* m) const override
    {
        for (int i=0;i<16;++i) m[i] = i%5==0 ? 1.0f : 0.0f;
        return true;
    }
};
struct SkyFlags: ILTWorldModelXform
{
    bool GetModelTransform(const std::string&, float*) const override { return false; }
    bool IsModelFogDisabled(const std::string& name) const override { return name == "SyntheticMoon"; }
};
struct SmokeBehindGlass: ILTWorldDynamicObjects
{
    LTDynamicParticle part{{1000,0,70},12,{255,255,255},1};
    unsigned Count() const override { return 0; }
    bool Get(unsigned,LTDynamicModel&) const override {return false;}
    unsigned ParticleSystemCount() const override { return 1; }
    bool GetParticleSystem(unsigned i,LTDynamicParticles& ps) const override
    {
        if(i) return false;
        ps.m_sTexture="layer_a.dtx";ps.m_Colour[0]=ps.m_Colour[1]=ps.m_Colour[2]=1;
        ps.m_pParts=&part;ps.m_nParts=1;ps.m_bNoFog=true;
        return true;
    }
};
struct InterleavedEmitters: ILTWorldDynamicObjects
{
    mutable LTDynamicParticle scratch[2];
    bool withSprite=false, noZ=false;
    unsigned SpriteCount() const override { return withSprite?1:0; }
    bool GetSprite(unsigned i,LTDynamicSprite& sp) const override
    {
        if(i||!withSprite)return false;
        sp.m_Pos[0]=1000;sp.m_Pos[1]=0;sp.m_Pos[2]=30;
        sp.m_Draw.m_sSprite="layer_b.spr";sp.m_Draw.m_bNoFog=true;
        sp.m_Draw.m_fScaleX=sp.m_Draw.m_fScaleY=2;sp.m_bNoZ=noZ;
        return true;
    }
    unsigned Count() const override { return 0; }
    bool Get(unsigned,LTDynamicModel&) const override {return false;}
    unsigned ParticleSystemCount() const override { return 2; }
    bool GetParticleSystem(unsigned i,LTDynamicParticles& ps) const override
    {
        if(i>1)return false;
        ps.m_Colour[0]=ps.m_Colour[1]=ps.m_Colour[2]=1;
        ps.m_pParts=scratch;ps.m_bNoFog=true;
        if(i==0)
        {
            ps.m_sTexture="layer_a.dtx";ps.m_nParts=2;
            scratch[0]={{1000,0,90},20,{255,255,255},1};
            scratch[1]={{1000,0,20},12,{255,255,255},0.5f};
        }
        else
        {
            ps.m_sTexture="layer_b.dtx";ps.m_nParts=1;
            scratch[0]={{1000,0,60},20,{255,255,255},1};
            scratch[1]={}; // prove earlier emitter did not borrow this memory
        }
        return true;
    }
};
static void checkRGB(const Bytes& pixels,int w,int h,int r,int g,int b)
{
    const auto* p=&pixels[(h/2*w+w/2)*4];
    if(abs(p[0]-r)>5||abs(p[1]-g)>5||abs(p[2]-b)>5)
    {fprintf(stderr,"expected %d,%d,%d; got %u,%u,%u\n",r,g,b,p[0],p[1],p[2]);abort();}
}
// Different frame rates must produce the same number of timed bursts, and
// a multi-second stall must not create a burst storm.
static void testSmokeTiming()
{
    auto count = [](int fps) {
        float last = -0.07f;
        int n = 0;
        for (int i=0;i<=fps*10;++i)
            n += NolfSmokeBursts(float(i)/fps,0.07f,last);
        return n;
    };
    assert(count(21)==count(60));
    assert(count(21)==143);
    float last=0;
    assert(NolfSmokeBursts(10.0f,0.01f,last)==16);
    assert(NolfSmokeBursts(10.0f,0.01f,last)==0);
}
int main(int argc,char** argv){
    assert(argc==2);
    testSmokeTiming();
    std::string dir=argv[1];
    image(dir,"layer_a",255,0,255);image(dir,"layer_b",0,255,128);image(dir,"faint",0,255,32);image(dir,"red_faint",255,0,128);
    Bytes dat;u32(dat,66);u32(dat,48);u32(dat,0);dat.resize(48,0);u32(dat,4);
    // Reverse the pointer traversal order to prove numeric slot order.
    pointer(dat,"SECOND",2);pointer(dat,"First",1);sprite(dat,"First","layer_a.spr",100);sprite(dat,"Second","layer_b.spr",120);
    write(dir+"/sky.dat",dat);
    panTexture(dir);
    CLTFileMgr fm;assert(fm.AddTree(dir.c_str()));
    CLTWorldScene scene;assert(scene.Load(&fm,"sky.dat"));
    LTSpriteDraw sd;assert(!scene.ResolveObjectSprite(2,sd));assert(!scene.ResolveObjectSprite(3,sd));
    assert(scene.ResolveObjectSprite(2,sd,true));assert(scene.ResolveObjectSprite(3,sd,true));
    const int w=96,h=64; Bytes pixels(w*h*4);std::vector<float> depth(w*h);
    const float eye[]={1000,0,0},at[]={1000,0,1};
    scene.Render(pixels.data(),depth.data(),w,h,eye,at,1.1f);check(pixels,w,h);
    setenv("LT_WINDOW","1",1);setenv("LT_GLES","1",1);setenv("LT_FULLSCREEN","0",1);
    assert(LTWindow_Open(w,h,"Sky sprites regression"));
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,eye,at,1.1f));check(pixels,w,h);
    // Add a faint world-model sky layer. Alpha 32 was wrongly classified as
    // "fully transparent" by the old alpha-test threshold.
    auto& models=const_cast<std::vector<LTWorldModelHeader>&>(scene.GetWorld().GetModels());
    models.reserve(2);
    models.push_back(quad("SyntheticMoon","faint.dtx",140,0,0,40));
    models.push_back(quad("ShowerGlass","layer_b.dtx",40,1000,0,30));
    SkyDef def;def.m_Min.Init(-200,-200,-200);def.m_Max.Init(200,200,200);
    def.m_ViewMin.Init();def.m_ViewMax.Init();
    assert(scene.SetSkyDefinition(def));
    SkyDef actual;assert(scene.GetSkyDefinition(actual));assert(actual.m_Max.z==200);
    assert(scene.RegisterSkyObject("SyntheticMoon",3));
    // Check faint green on the two original layers, viewed away from glass.
    const float skyEye[]={0,0,0},skyAt[]={0,0,1};
    scene.Render(pixels.data(),depth.data(),w,h,skyEye,skyAt,1.1f);checkRGB(pixels,w,h,111,144,0);
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,skyEye,skyAt,1.1f));checkRGB(pixels,w,h,111,144,0);
    // A fully fogged sky should still show an explicitly fog-disabled
    // moon. Its alpha must remain intact on CPU and GLES.
    LTFogState worldFog, skyFog;
    skyFog.m_bOn=true; skyFog.m_fNear=0; skyFog.m_fFar=1; skyFog.m_RGB[2]=255;
    scene.SetFog(worldFog,skyFog);
    SkyFlags flags;
    scene.Render(pixels.data(),depth.data(),w,h,skyEye,skyAt,1.1f,&flags);checkRGB(pixels,w,h,0,32,223);
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,skyEye,skyAt,1.1f,&flags));checkRGB(pixels,w,h,0,32,223);
    // Without FLAG_FOGDISABLE, the exact same layer obeys sky fog.
    scene.Render(pixels.data(),depth.data(),w,h,skyEye,skyAt,1.1f);checkRGB(pixels,w,h,0,0,255);
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,skyEye,skyAt,1.1f));checkRGB(pixels,w,h,0,0,255);
    setenv("LT_NOSKYFOG","1",1);
    scene.Render(pixels.data(),depth.data(),w,h,skyEye,skyAt,1.1f);checkRGB(pixels,w,h,111,144,0);
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,skyEye,skyAt,1.1f));checkRGB(pixels,w,h,111,144,0);
    unsetenv("LT_NOSKYFOG");
    scene.SetFog(worldFog,worldFog);
    // Steam is red, glass is green/50%. Glass must be composited AFTER
    // steam, not hidden by it. Test the actual shared alpha queue.
    SmokeBehindGlass smoke;
    scene.Render(pixels.data(),depth.data(),w,h,eye,at,1.1f,nullptr,&smoke);checkRGB(pixels,w,h,127,128,0);
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,eye,at,1.1f,nullptr,&smoke));checkRGB(pixels,w,h,127,128,0);
    // From far to near: opaque-red particle, 50% green particle, 50%
    // green glass, 50% red particle. Whole-system ordering gives 127/128
    // because both red particles land behind the glass. The scratch array
    // above also catches dangling pointers from GetParticleSystem.
    InterleavedEmitters overlap;
    setenv("LT_PARTICLE_SORT","1",1);unsetenv("LT_LEGACY_ALPHA_ORDER");
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,eye,at,1.1f,nullptr,&overlap));
    checkRGB(pixels,w,h,159,96,0);
    setenv("LT_PARTICLE_SORT","0",1);
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,eye,at,1.1f,nullptr,&overlap));
    checkRGB(pixels,w,h,127,128,0);
    unsetenv("LT_PARTICLE_SORT");
    overlap.withSprite=true;
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,eye,at,1.1f,nullptr,&overlap));
    checkRGB(pixels,w,h,143,112,0);
    setenv("LT_PARTICLE_SORT_SPRITES","0",1);
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,eye,at,1.1f,nullptr,&overlap));
    checkRGB(pixels,w,h,79,176,0);
    unsetenv("LT_PARTICLE_SORT_SPRITES");
    overlap.noZ=true;
    assert(scene.RenderMetalOffscreen(pixels.data(),w,h,eye,at,1.1f,nullptr,&overlap));
    checkRGB(pixels,w,h,79,176,0);
    puts("PASS: cross-emitter individual depth sorting, glass, sprites, NOZ, and scratch lifetime");
    // The lobby compatibility rule must be limited to the two signs.
    // Exercise both the cached opaque world and blended polygon passes.
    Bytes lobbyDat;u32(lobbyDat,66);u32(lobbyDat,48);u32(lobbyDat,0);
    lobbyDat.resize(48,0);u32(lobbyDat,0);write(dir+"/t01s02.dat",lobbyDat);
    CLTWorldScene lobby;assert(lobby.Load(&fm,"t01s02.dat"));
    auto& brushes=const_cast<std::vector<LTWorldModelHeader>&>(lobby.GetWorld().GetModels());
    brushes.push_back(quad("RotatingWorldModel0","layer_a.dtx",40,0,0,20));
    brushes.back().m_Surfaces[0].m_nFlags &= ~(1<<3);
    brushes.push_back(quad("RotatingWorldModel1","red_faint.dtx",40,1000,0,20));
    brushes.push_back(quad("OrdinaryBrush","layer_a.dtx",40,2000,0,20));
    brushes.back().m_Surfaces[0].m_nFlags &= ~(1<<3);
    // Match the polygon winding to its plane normal for the cached GPU pass.
    for (auto& brush : brushes)
        std::reverse(brush.m_Polys[0].m_Verts.begin(),brush.m_Polys[0].m_Verts.end());
    LobbyTransforms moving;
    for (int pass=0;pass<2;++pass)
    for (int i=0;i<3;++i)
    {
        const ILTWorldModelXform* xf=pass ? &moving : nullptr;
        const float x=1000.0f*i;
        const float front[]={x,0,0},frontAt[]={x,0,1};
        const float back[]={x,0,80},backAt[]={x,0,79};
        const int r=i==1 ? 135 : 255,g=i==1 ? 8 : 0,b=i==1 ? 11 : 0;
        lobby.Render(pixels.data(),depth.data(),w,h,front,frontAt,1.1f,xf);
        checkRGB(pixels,w,h,r,g,b);
        assert(lobby.RenderMetalOffscreen(pixels.data(),w,h,front,frontAt,1.1f,xf));
        checkRGB(pixels,w,h,r,g,b);
        lobby.Render(pixels.data(),depth.data(),w,h,back,backAt,1.1f,xf);
        if (i<2) checkRGB(pixels,w,h,r,g,b);
        else assert(pixels[(h/2*w+w/2)*4]<200);
        assert(lobby.RenderMetalOffscreen(pixels.data(),w,h,back,backAt,1.1f,xf));
        if (i<2) checkRGB(pixels,w,h,r,g,b);
        else assert(pixels[(h/2*w+w/2)*4]<200);
    }
    // Two brushes share a texture, but only one has a pan record. Repeated
    // renders must update the first UVs even with the static GPU cache on.
    // 16 texels/second on a 16x16 texture is one repeat per second.
    CLTWorldScene panScene;assert(panScene.Load(&fm,"t01s02.dat"));
    auto& panBrushes=const_cast<std::vector<LTWorldModelHeader>&>(panScene.GetWorld().GetModels());
    for(int i=0;i<2;++i)
    {
        const float x=1000.0f*i;
        panBrushes.push_back(quad(i==0?"PanBrush":"StillBrush","pan_test.dtx",40,x,0,20));
        auto& brush=panBrushes.back();
        auto& surface=brush.m_Surfaces[0];
        surface.m_nFlags &= ~(1<<3);
        surface.m_O[0]=x-2.0f;
        if(i==0) assert(surface.m_Pan.Read("pan","16 0"));
        std::reverse(brush.m_Polys[0].m_Verts.begin(),brush.m_Polys[0].m_Verts.end());
    }
    // Start at 1/8 of a repeat, then move a quarter. Only the correct
    // origin-motion sign crosses the colour boundary (a half turn would
    // change colour in either direction). At 1s the pattern repeats.
    const double panTimes[]={0.0,0.25,1.0};
    for(int step=0;step<3;++step)
    {
        LTWorldSetSpriteClock(panTimes[step]);
        for(int i=0;i<2;++i)
        {
            const float x=1000.0f*i;
            const float front[]={x,0,0},frontAt[]={x,0,1};
            const bool red=LTWorldMirror() != (i==0 && step==1);
            panScene.Render(pixels.data(),depth.data(),w,h,front,frontAt,1.1f);
            checkRGB(pixels,w,h,red?255:0,red?0:255,0);
            assert(panScene.RenderMetalOffscreen(pixels.data(),w,h,front,frontAt,1.1f));
            checkRGB(pixels,w,h,red?255:0,red?0:255,0);
        }
    }
    puts("PASS: surface panning updates only marked BSP UVs, on CPU and GLES");
    // The new world pan effect must not scroll the sky's panoramic texture.
    // Test both the primary skybox and an additional sky layer. A half-repeat
    // would flip the red/green test texture if either receives the pan.
    for(int slots=1;slots<=2;++slots)
    {
        CLTWorldScene skyPanScene;assert(skyPanScene.Load(&fm,"t01s02.dat"));
        auto& skyBrushes=const_cast<std::vector<LTWorldModelHeader>&>(skyPanScene.GetWorld().GetModels());
        skyBrushes.reserve(slots);
        for(int i=0;i<slots;++i)
        {
            skyBrushes.push_back(quad(i==0?"PanSkyBase":"PanSkyOverlay","pan_test.dtx",40.0f*(i+1),0,0,40.0f*(i+1)));
            auto& brush=skyBrushes.back();
            auto& surface=brush.m_Surfaces[0];
            surface.m_nFlags &= ~(1<<3);
            surface.m_O[0]=-4.0f;
            assert(surface.m_Pan.Read("pan","16 0"));
            std::reverse(brush.m_Polys[0].m_Verts.begin(),brush.m_Polys[0].m_Verts.end());
            assert(skyPanScene.RegisterSkyObject(brush.m_sName.c_str(),i));
        }
        SkyDef skyDef;skyDef.m_Min.Init(-200,-200,-200);skyDef.m_Max.Init(200,200,200);
        skyDef.m_ViewMin.Init();skyDef.m_ViewMax.Init();
        assert(skyPanScene.SetSkyDefinition(skyDef));
        const float front[]={0,0,0},frontAt[]={0,0,1};
        const bool red=LTWorldMirror();
        for(int step=0;step<3;++step)
        {
            LTWorldSetSpriteClock(step*0.5);
            skyPanScene.Render(pixels.data(),depth.data(),w,h,front,frontAt,1.1f);
            checkRGB(pixels,w,h,red?255:0,red?0:255,0);
            assert(skyPanScene.RenderMetalOffscreen(pixels.data(),w,h,front,frontAt,1.1f));
            checkRGB(pixels,w,h,red?255:0,red?0:255,0);
        }
    }
    puts("PASS: primary and secondary sky BSPs remain stable with world pan enabled");
    LTWindow_Close();
    puts("PASS: sky slots, faint BSP alpha, runtime sky definition, per-object sky fog, particles behind glass, selective two-sided brushes, and smoke timing (CPU and GLES)");
}
