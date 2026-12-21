// Asset-free real GPU API test (Mesa llvmpipe is fine for CI; Pi uses V3D).
#include <SDL.h>
#include <GLES3/gl31.h>
#include "ltgles.h"
#include "ltmetal.h"
#include "lt3d.h"
#include "ltcomp.h"
#include "ltwindow.h"
#include "ltinput.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>

void LTInput_Push(const LTInputEvent&) {}
namespace {
constexpr int W=96,H=64;
float I[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
std::vector<unsigned char> img((size_t)W*H*4);
LTMetalVert quad[6];
void makeQuad(float z,float left=-1,float bottom=-1,float right=1,float top=1){
    const float xy[6][2]={{left,bottom},{right,bottom},{right,top},{left,bottom},{right,top},{left,top}};
    for(int i=0;i<6;i++){
        auto& v=quad[i]; v={{xy[i][0],xy[i][1],z},{(xy[i][0]-left)/(right-left),(top-xy[i][1])/(top-bottom)},{1,1,1},{-1,-1}};
    }
}
unsigned tex(unsigned char r,unsigned char g,unsigned char b,unsigned char a=255){
    unsigned char px[4]={r,g,b,a};const unsigned char* p[]={px};int d[]={1};
    unsigned id=LTMetal_CreateTexture(p,d,d,1);assert(id);return id;
}
void start(){assert(LTMetal_BeginOffscreen(W,H,0,0,0));}
void finish(){LTMetal_EndFrame();assert(LTMetal_ReadPixels(img.data(),W,H));}
void pixel(int x,int y,int r,int g,int b,int tol=3){
    const unsigned char* p=&img[((size_t)y*W+x)*4];
    if(abs(p[0]-r)>tol||abs(p[1]-g)>tol||abs(p[2]-b)>tol){
        fprintf(stderr,"pixel %d,%d = %u %u %u; wanted %d %d %d\n",x,y,p[0],p[1],p[2],r,g,b);
        abort();
    }
}
void checkError(const char* stage){GLenum e=glGetError();if(e!=GL_NO_ERROR){fprintf(stderr,"GL error %x at %s\n",e,stage);abort();}}
}
int main(){
    SDL_setenv("LT_WINDOW","1",1);SDL_setenv("LT_GLES","1",1);SDL_setenv("LT_FULLSCREEN","0",1);
    SDL_setenv("LT_GPU_SCALE","1",1);SDL_setenv("LT_GPU_MAX_HEIGHT","0",1);
    assert(LTWindow_Open(W,H,"NOLF GLES smoke"));
    if(!LTMetal_Available()){fprintf(stderr,"GLES context unavailable: %s\n",LTMetal_LastError());return 2;}
    const unsigned red=tex(255,0,0),green=tex(0,255,0),blue=tex(0,0,255),transparent=tex(255,0,0,0),
                   white=tex(255,255,255),half=tex(255,255,255,128);
    // Metal-space Z [0,1], with a top-down readback. Depth and alpha discard.
    start();makeQuad(0.7f);LTMetal_DrawTris(I,red,quad,6,false,0.5f);
    makeQuad(0.3f,-1,0,1,1);LTMetal_DrawTris(I,green,quad,6,false,0.5f);
    makeQuad(0.1f);LTMetal_DrawTris(I,transparent,quad,6,true,0.5f);
    makeQuad(0.8f);LTMetal_DrawTris(I,blue,quad,6,false,0.5f);finish();
    pixel(W/2,H/4,0,255,0);pixel(W/2,H*3/4,255,0,0);
    // The shared Metal contract's clockwise world front faces correspond
    // to GL_CW after converting the Metal clip matrix.
    start();makeQuad(0.5f);LTMetal_SetWorldCull(1);
    LTMetal_DrawTris(I,red,quad,6,false,0.5f); // CCW: culled
    LTMetal_SetWorldCull(2);LTMetal_DrawTris(I,green,quad,6,false,0.5f);
    finish();pixel(W/2,H/2,0,255,0);
    // Blended fragments must not write depth.
    start();makeQuad(0.7f);LTMetal_DrawTris(I,blue,quad,6,false,0.5f);
    makeQuad(0.2f);LTMetal_DrawTris(I,half,quad,6,false,0.5f,true);
    makeQuad(0.5f,-1,-1,0,1);LTMetal_DrawTris(I,green,quad,6,false,0.5f);finish();
    pixel(W/4,H/2,0,255,0);pixel(W*3/4,H/2,128,128,255);
    // Reflection glass may be exactly coplanar; NOZ flares bypass depth
    // without replacing the opaque depth buffer. Normal depth is restored.
    start();makeQuad(0.3f);LTMetal_DrawTris(I,blue,quad,6,false,0.5f);
    LTGLES_SetDepthMode(1);LTMetal_DrawTris(I,half,quad,6,false,0.5f,true);
    LTGLES_SetDepthMode(2);makeQuad(0.8f,-1,-1,0,1);
    LTMetal_DrawTris(I,red,quad,6,false,0.5f,true,0.5f,false,1);
    LTGLES_SetDepthMode(0);makeQuad(0.8f);LTMetal_DrawTris(I,green,quad,6,false,0.5f);finish();
    pixel(W/4,H/2,255,128,255);pixel(W*3/4,H/2,128,128,255);
    // Persistent static vertex and index buffers.
    start();makeQuad(0.5f);unsigned v=LTMetal_CreateBuffer(quad,6);unsigned idx[]={0,1,2,3,4,5};
    unsigned ib=LTMetal_CreateIndexBuffer(idx,6);assert(v&&ib);
    LTMetal_DrawTrisFromIndexed(I,red,v,ib,0,6,false,0.5f);finish();pixel(W/2,H/2,255,0,0);
    LTMetal_FreeBuffer(v);LTMetal_FreeBuffer(ib);
    // Lightmap and its dynamic subregion update.
    unsigned lm=tex(64,128,192);
    start();makeQuad(0.5f);for(auto& x:quad)x.m_LM[0]=x.m_LM[1]=0.5f;
    LTMetal_SetLightMap(lm,1);LTMetal_DrawTris(I,white,quad,6,false,0.5f);finish();
    pixel(W/2,H/2,64,128,192);
    unsigned char p[]={192,64,32,255};LTMetal_UpdateTextureRegion(lm,0,0,1,1,p,4);
    start();LTMetal_SetLightMap(lm,1);LTMetal_DrawTris(I,white,quad,6,false,0.5f);finish();
    pixel(W/2,H/2,192,64,32);
    // Fog, environment map and canvas pipeline.
    start();makeQuad(0.5f);const float fog[]={0,0,255};LTMetal_SetFog(true,0,1,fog);
    LTMetal_DrawTris(I,red,quad,6,false,0.5f);finish();pixel(W/2,H/2,0,0,255);
    start();LTMetalEnvVert ev[6];for(int i=0;i<6;i++)ev[i]={{quad[i].m_Pos[0],quad[i].m_Pos[1],quad[i].m_Pos[2]},{0,0},{1,1,1},{0,0},{-1,-1}};
    LTMetal_DrawEnvTris(I,red,blue,ev,6,false,0.5f,false);finish();pixel(W/2,H/2,255,0,255);
    start();LTMetalCanvasVert cv[6];for(int i=0;i<6;i++)cv[i]={{quad[i].m_Pos[0],quad[i].m_Pos[1],quad[i].m_Pos[2]},{0,0},{0,1,0,1}};
    LTMetalCanvasState cs;cs.m_nColorOp=2;LTMetal_DrawCanvas(I,0,cv,6,cs);finish();pixel(W/2,H/2,0,255,0);
    // Mirror rendered into a separate FBO, sampled by screen position.
    start();assert(LTMetal_BeginReflection(0,W,H));makeQuad(0.5f);LTMetal_DrawTris(I,red,quad,6,false,0.5f);
    makeQuad(0.2f,-1,0,1,1);LTMetal_DrawTris(I,green,quad,6,false,0.5f);
    LTMetal_EndReflection();LTMetal_ResumeAfterReflections();makeQuad(0.5f);
    LTMetal_DrawTris(I,LTMetal_ReflectionTexture(0),quad,6,false,0.5f);finish();
    pixel(W/2,H/4,0,255,0);pixel(W/2,H*3/4,255,0,0);
    // Native scene plus affine two-layer compositor, no 3D CPU readback.
    assert(LTMetal_BeginScene(W,H,0,0,W,H,true));
    makeQuad(0.5f);LTMetal_DrawTris(I,blue,quad,6,false,0.5f);
    const float scale[]={1,1,0.5f},add[]={0.25f,0,0};LTMetal_SceneLightScale(scale,add);LTMetal_EndScene();
    std::vector<unsigned char> A((size_t)W*H*4,0),G((size_t)W*H*4,128);
    LTCompMap map{};map.m_DstW=W;map.m_DstH=H;map.m_SrcW=W;map.m_SrcH=H;map.m_bScene=true;
    assert(LTMetal_Composite(A.data(),G.data(),W,H,map,W,H,false,img.data()));
    pixel(W/2,H/2,64,0,128);
    // Lower GPU scene resolution independently from the 2D layer/output.
    SDL_setenv("LT_GPU_SCALE","0.5",1);
    assert(LTMetal_BeginScene(W,H,0,0,W,H,true));
    makeQuad(0.5f);LTMetal_DrawTris(I,green,quad,6,false,0.5f);LTMetal_EndScene();
    assert(LTMetal_Composite(A.data(),G.data(),W,H,map,W,H,false,img.data()));
    pixel(W/2,H/2,0,255,0);
    // HUD affine blend over the GPU scene and widescreen side extension.
    map.m_DstX=16;map.m_DstW=64;
    for(size_t j=0;j<A.size();j+=4){A[j]=128;A[j+1]=A[j+2]=0;
        G[j]=192;G[j+1]=G[j+2]=64;}
    assert(LTMetal_Composite(A.data(),G.data(),W,H,map,W,H,false,img.data()));
    pixel(W/2,H/2,128,128,0);pixel(2,H/2,128,128,0);
    // Exercise the real SDL drawable and swap as well as readback.
    assert(LTMetal_Composite(A.data(),G.data(),W,H,map,W,H,true,nullptr));
    LTWindow_Present(img.data(),W,H);
    // Dynamic lighting: a red light over a dark, white textured surface.
    start();makeQuad(0.5f);
    for(auto& q:quad)q.m_RGB[0]=q.m_RGB[1]=q.m_RGB[2]=0.1f;
    LT3DDynLights dl{};dl.m_n=1;dl.m_fScale=1;dl.m_fSat=1;dl.m_Pos[0][2]=0.5f;
    dl.m_InvR2[0]=0.001f;dl.m_Col[0][0]=0.5f;
    LTMetal_SetDynLights(&dl);LTMetal_DrawTris(I,white,quad,6,false,0.5f);finish();
    pixel(W/2,H/2,153,26,26,4);
    // GPU model skinning, including palette and packed mesh layouts.
    if(LTMetal_SkinningAvailable()){
        start();LTMetalSkinVert sv[3]={};LTMetalSkinWeight sw[3]={};LTMetalSkinCorner sc[3]={};
        const float xy[3][2]={{-1,-1},{1,-1},{0,1}};
        for(int i=0;i<3;i++){sv[i]={{xy[i][0],xy[i][1],0.5f},(unsigned)i,{0,0,1},1};
            sw[i]={{xy[i][0],xy[i][1],0.5f},1,0,{0,0,0}};sc[i]={(unsigned)i,0,0,0};}
        unsigned mesh=LTMetal_CreateSkinMesh(sv,3,sw,3,sc,3);assert(mesh);
        float pal[24]={1,0,0,0,0,1,0,0,0,0,1,0,1,0,0,0,0,1,0,0,0,0,1,0};
        LTMetalSkinDraw sd{};sd.m_Normal[0]=sd.m_Normal[4]=sd.m_Normal[8]=1;
        sd.m_nPaletteOfs=LTMetal_PushPalette(pal,1);assert(sd.m_nPaletteOfs>=0);
        sd.m_nNodes=1;sd.m_bLit=true;sd.m_bSkinNormal=true;sd.m_bBiasNorm=true;
        sd.m_Ambient[0]=sd.m_Ambient[1]=sd.m_Ambient[2]=1;
        LTMetal_DrawSkinned(I,red,mesh,0,3,sd,false,0.5f);finish();pixel(W/2,H/2,255,0,0);
        LTMetal_FreeSkinMesh(mesh);puts("PASS: GPU SSBO skinning and palette");
    }else puts("SKIP: no vertex SSBO support (CPU skinning fallback)");
    checkError("end");LTWindow_Close();
    puts("PASS: GLES depth, orientation, blending, buffers, lightmaps, fog, env, canvas, reflections, GPU compositor");
}
