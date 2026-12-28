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
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
    SDL_setenv("LT_ENV_REFLECTION_STRENGTH","0.5",1);
    SDL_setenv("LT_GPU_SCALE","1",1);SDL_setenv("LT_GPU_MAX_HEIGHT","0",1);
    SDL_setenv("LT_LM_HIGHLIGHT_CAP","1.0",1);
    assert(LTWindow_Open(W,H,"NOLF GLES smoke"));
    if(!LTMetal_Available()){fprintf(stderr,"GLES context unavailable: %s\n",LTMetal_LastError());return 2;}
    const unsigned red=tex(255,0,0),green=tex(0,255,0),blue=tex(0,0,255),transparent=tex(255,0,0,0),
                   white=tex(255,255,255),half=tex(255,255,255,128);
    // Actual raster coverage, not just the requested sample-count option.
    start();GLint samples=0;glGetIntegerv(GL_SAMPLES,&samples);
    if(const char* expected=getenv("LT_EXPECT_MSAA"))assert(std::max(1,samples)==atoi(expected));
    makeQuad(0.5f,-0.83f,-0.77f,0.89f,0.73f);
    LTMetal_DrawTris(I,red,quad,3,false,0.5f);
    glActiveTexture(GL_TEXTURE0);
    GLint sid=0,minFilter=0;glGetIntegerv(GL_SAMPLER_BINDING,&sid);
    assert(sid);glGetSamplerParameteriv((GLuint)sid,GL_TEXTURE_MIN_FILTER,&minFilter);
    const char* noTri=getenv("LT_NOTRILINEAR");
    assert(minFilter==(noTri&&*noTri&&strcmp(noTri,"0")?GL_LINEAR_MIPMAP_NEAREST:GL_LINEAR_MIPMAP_LINEAR));
    finish();
    int partial=0;
    for(size_t i=0;i<img.size();i+=4)if(img[i]>0&&img[i]<255)++partial;
    assert(samples>1?partial>0:partial==0);
    checkError("quality / resolve");
    printf("MSAA raster coverage: %d samples, %d partial pixels\n",std::max(1,samples),partial);
    // A real mipmapped texture takes the anisotropic sampler, unlike
    // single-level sprites/solid textures and environment lookup maps.
    unsigned char mip0[16]={255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255};
    unsigned char mip1[4]={255,0,0,255};
    const unsigned char* mipData[]={mip0,mip1};int dims[]={2,1};
    unsigned mip=LTMetal_CreateTexture(mipData,dims,dims,2);assert(mip);
    start();makeQuad(0.5f);LTMetal_DrawTris(I,mip,quad,6,false,0.5f);
    glActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_SAMPLER_BINDING,&sid);
    if(const char* exp=getenv("LT_EXPECT_ANISO")){
        GLfloat value=1;glGetSamplerParameterfv((GLuint)sid,0x84fe,&value);
        assert(fabs(value-atof(exp))<0.01);
    }
    finish();pixel(W/2,H/2,255,0,0);checkError("mipmapped sampler");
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
    // A bright lightmap x2 used to clip both a 75% face and 50% markings
    // to white. Keep their authored contrast without dimming a dark map.
    const unsigned face=tex(192,192,192), marks=tex(128,128,128), brightLM=tex(255,255,255);
    start();makeQuad(0.5f,-1,-1,0,1);for(auto& x:quad)x.m_LM[0]=x.m_LM[1]=0.5f;
    LTMetal_SetLightMap(brightLM,2);LTMetal_DrawTris(I,face,quad,6,false,0.5f);
    makeQuad(0.5f,0,-1,1,1);for(auto& x:quad)x.m_LM[0]=x.m_LM[1]=0.5f;
    LTMetal_DrawTris(I,marks,quad,6,false,0.5f);finish();
    pixel(W/4,H/2,192,192,192);pixel(W*3/4,H/2,128,128,128);
    const unsigned darkLM=tex(32,64,96);
    start();makeQuad(0.5f);for(auto& x:quad)x.m_LM[0]=x.m_LM[1]=0.5f;
    LTMetal_SetLightMap(darkLM,2);LTMetal_DrawTris(I,white,quad,6,false,0.5f);finish();
    pixel(W/2,H/2,64,128,192);
    // Reset geometry for the subsequent existing subregion test.
    makeQuad(0.5f);for(auto& x:quad)x.m_LM[0]=x.m_LM[1]=0.5f;
    unsigned char p[]={192,64,32,255};LTMetal_UpdateTextureRegion(lm,0,0,1,1,p,4);
    start();LTMetal_SetLightMap(lm,1);LTMetal_DrawTris(I,white,quad,6,false,0.5f);finish();
    pixel(W/2,H/2,192,64,32);
    // Fog, environment map and canvas pipeline.
    start();makeQuad(0.5f);const float fog[]={0,0,255};LTMetal_SetFog(true,0,1,fog);
    LTMetal_DrawTris(I,red,quad,6,false,0.5f);finish();pixel(W/2,H/2,0,0,255);
    start();LTMetalEnvVert ev[6];for(int i=0;i<6;i++)ev[i]={{quad[i].m_Pos[0],quad[i].m_Pos[1],quad[i].m_Pos[2]},{0,0},{1,1,1},{0,0},{-1,-1}};
    LTMetal_DrawEnvTris(I,red,blue,ev,6,false,0.5f,false);finish();pixel(W/2,H/2,128,0,128);
    start();LTMetal_DrawEnvTris(I,white,blue,ev,6,false,0.5f,false);finish();pixel(W/2,H/2,128,128,255);
    // Unsaturated world reflections preserve diffuse contrast; chrome keeps
    // the original alpha-based interpolation rather than the world blend.
    const unsigned envFace=tex(192,192,192),envMark=tex(128,128,128);
    start();LTMetal_DrawEnvTris(I,envFace,white,ev,6,false,0.5f,false);finish();pixel(W/2,H/2,224,224,224);
    start();LTMetal_DrawEnvTris(I,envMark,white,ev,6,false,0.5f,false);finish();pixel(W/2,H/2,192,192,192);
    start();LTMetal_DrawEnvTris(I,transparent,white,ev,6,false,0.5f,true);finish();pixel(W/2,H/2,255,0,0);
    start();LTMetal_DrawEnvTris(I,transparent,blue,ev,6,false,0.5f,true,true);finish();pixel(W/2,H/2,0,0,255);
    start();LTMetalCanvasVert cv[6];for(int i=0;i<6;i++)cv[i]={{quad[i].m_Pos[0],quad[i].m_Pos[1],quad[i].m_Pos[2]},{0,0},{0,1,0,1}};
    LTMetalCanvasState cs;cs.m_nColorOp=2;LTMetal_DrawCanvas(I,0,cv,6,cs);finish();pixel(W/2,H/2,0,255,0);
    // Authored height fog: with equal linear fog endpoints far away,
    // a low eye and receiver get more haze than a high receiver. Respect
    // fog-disable, and clear the state at a new camera pass.
    LTVerticalFog vf;vf.enabled=true;vf.minY=-1;vf.maxY=1;vf.low=1;vf.high=0;
    vf.densityDistance=1;vf.maxOpacity=1;
    start();makeQuad(0.5f);LTMetal_SetFog(true,100,200,fog);
    LTGLES_SetAtmosphere(vf,-1,I,0,nullptr,0);
    LTMetal_DrawTris(I,red,quad,6,false,0.5f);finish();
    assert(img[((size_t)(H*3/4)*W+W/2)*4+2]>img[((size_t)(H/4)*W+W/2)*4+2]+25);
    start();makeQuad(0.5f);LTGLES_SetAtmosphere(vf,-1,I,0,nullptr,0);
    LTMetal_DrawTris(I,red,quad,6,false,0.5f);finish();pixel(W/2,H/2,255,0,0);
    // Moving cloud texture, only on explicitly marked receivers; switching
    // pan does not modify the baked material or unmarked geometry.
    const unsigned char mask[]={0,0,0,255,255,255,255,255};
    const unsigned char* mp[]={mask};int mw[]={2},mh[]={1};
    unsigned cm=LTMetal_CreateTexture(mp,mw,mh,1);assert(cm);
    float pan[]={0.25f,0.5f,0,0};
    start();makeQuad(0.5f,-1,-1,0,1);for(auto& v:quad)v.m_Cloud=1;
    LTGLES_SetAtmosphere({},0,I,cm,pan,0.5f);
    LTMetal_DrawTris(I,white,quad,6,false,0.5f);
    makeQuad(0.5f,0,-1,1,1);LTMetal_DrawTris(I,white,quad,6,false,0.5f);
    finish();pixel(W/4,H/2,128,128,128);pixel(W*3/4,H/2,255,255,255);
    pan[0]=0.75f;start();makeQuad(0.5f);for(auto& v:quad)v.m_Cloud=1;
    LTGLES_SetAtmosphere({},0,I,cm,pan,0.5f);LTMetal_DrawTris(I,white,quad,6,false,0.5f);
    finish();pixel(W/2,H/2,255,255,255);
    start();makeQuad(0.5f);for(auto& v:quad)v.m_Cloud=1;
    LTMetal_DrawTris(I,white,quad,6,false,0.5f);finish();pixel(W/2,H/2,255,255,255);
    puts("PASS: height fog, fog disable, moving cloud mask, receiver and frame reset");
    // Mirror rendered into a separate FBO, sampled by screen position.
    start();assert(LTMetal_BeginReflection(0,W,H));makeQuad(0.5f);LTMetal_DrawTris(I,red,quad,6,false,0.5f);
    makeQuad(0.2f,-1,0,1,1);LTMetal_DrawTris(I,green,quad,6,false,0.5f);
    LTMetal_EndReflection();LTMetal_ResumeAfterReflections();makeQuad(0.5f);
    LTMetal_DrawTris(I,LTMetal_ReflectionTexture(0),quad,6,false,0.5f);finish();
    pixel(W/2,H/4,0,255,0);pixel(W/2,H*3/4,255,0,0);
    // Reflection crops must not change its projection or parent viewport.
    // Use a conservative crop around the upper-left patch of a mirror.
    start();const float bounds[]={-0.8f,0.2f,-0.2f,0.8f};
    LTGLES_SetReflectionBounds(bounds);
    assert(LTMetal_BeginReflection(1,W,H));
    GLint box[4],vp[4];glGetIntegerv(GL_SCISSOR_BOX,box);glGetIntegerv(GL_VIEWPORT,vp);
    if(!getenv("LT_GLES_LEGACY_REFLECTIONS")&&!getenv("LT_GLES_REFLECTION_NOSCISSOR"))
        assert(box[2]<vp[2] && box[3]<vp[3]);
    makeQuad(0.5f);LTMetal_DrawTris(I,red,quad,6,false,0.5f);
    makeQuad(0.2f,-1,0,0,1);LTMetal_DrawTris(I,green,quad,6,false,0.5f);
    LTMetal_EndReflection();LTMetal_ResumeAfterReflections();
    glGetIntegerv(GL_SCISSOR_BOX,box);assert(box[0]==0&&box[1]==0&&box[2]==W&&box[3]==H);
    makeQuad(0.7f);LTMetal_DrawTris(I,blue,quad,6,false,0.5f);
    makeQuad(0.3f,-0.8f,0.2f,-0.2f,0.8f);
    LTMetal_DrawTris(I,LTMetal_ReflectionTexture(1),quad,6,false,0.5f);
    finish();pixel(W/4,H/4,0,255,0);pixel(W*3/4,H/2,0,0,255);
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
        LTMetal_FreeSkinMesh(mesh);
        // Two weighted bones and an animated translation/normal. Deliberately
        // cross texture row boundaries for all mesh arrays and the palette.
        start();
        std::vector<LTMetalSkinVert> vs(130);
        std::vector<LTMetalSkinWeight> ws(260);
        std::vector<LTMetalSkinCorner> corners(258);
        const float xy2[3][2]={{-0.8f,-0.6f},{-0.2f,-0.6f},{-0.5f,0.6f}};
        for(int i=0;i<3;i++){
            int v=127+i;vs[v]={{xy2[i][0],xy2[i][1],0.3f},(unsigned)(2*v),{0,0,1},2};
            for(int j=0;j<2;j++){
                float bias=j?0.75f:0.25f;
                ws[v*2+j]={{xy2[i][0]*bias,xy2[i][1]*bias,0.3f*bias},bias,(unsigned)j,{0,0,0}};
            }
            corners[255+i]={(unsigned)v,0,0,0};
        }
        mesh=LTMetal_CreateSkinMesh(vs.data(),(int)vs.size(),ws.data(),(int)ws.size(),corners.data(),(int)corners.size());
        assert(mesh);
        // 252 vec4 words: next pose begins near the end of row zero and
        // forces palette growth. Both the old and new offsets must work.
        std::vector<float> pad(42*24);
        for(int j=0;j<42;j++)for(int k=0;k<24;k++)pad[j*24+k]=pal[k];
        int old=LTMetal_PushPalette(pad.data(),42);assert(old==0);
        float pose[48];for(int j=0;j<2;j++)for(int k=0;k<24;k++)pose[j*24+k]=pal[k];
        pose[3]=0.6f;pose[24+3]=1.0f;
        // The second node maps a +Z normal to +X.
        pose[24+12]=0;pose[24+14]=1;pose[24+20]=-1;pose[24+22]=0;
        int animated=LTMetal_PushPalette(pose,2);assert(animated==252);
        sd.m_nPaletteOfs=old;sd.m_nNodes=42;sd.m_nLights=1;
        for(float& x:sd.m_Ambient)x=0.2f;
        sd.m_Dir[0][0]=-1;sd.m_Color[0][1]=0.6f;
        LTMetal_DrawSkinned(I,white,mesh,255,3,sd,false,0.5f);
        sd.m_nPaletteOfs=animated;sd.m_nNodes=2;
        LTMetal_DrawSkinned(I,white,mesh,255,3,sd,false,0.5f);
        finish();
        pixel(W/4,H/2,51,51,51,4);
        pixel(W*7/10,H/2,51,196,51,4);
        pixel(W/2,H/2,0,0,0,4);
        // Bind pose: no palette fetch, despite vertices having weights.
        start();sd.m_nPaletteOfs=-1;sd.m_nNodes=0;
        LTMetal_DrawSkinned(I,white,mesh,255,3,sd,false,0.5f);finish();
        pixel(W/4,H/2,51,51,51,4);pixel(W*7/10,H/2,0,0,0,4);
        LTMetal_FreeSkinMesh(mesh);
        puts("PASS: GPU skinning (weighted animation, normal, row boundaries, palette growth, bind pose)");
    }else{
        const char* selection=getenv("LT_GLES_SKIN");
        if(selection && (!strcmp(selection,"texture")||!strcmp(selection,"ssbo")) &&
           !getenv("LT_GLES_CPU_SKIN")){
            fprintf(stderr,"Requested GPU skinning path unavailable\n");return 3;
        }
        puts("SKIP: GPU skinning disabled/unavailable (CPU fallback)");
    }
    checkError("end");LTWindow_Close();
    puts("PASS: GLES depth, orientation, blending, buffers, lightmaps, fog, env, canvas, reflections, GPU compositor");
}
