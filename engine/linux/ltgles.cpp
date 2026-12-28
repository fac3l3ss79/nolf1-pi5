// Raspberry Pi / Linux OpenGL ES 3.1 implementation of the upstream GPU API.
// The scene traversal remains engine/world/ltworldmetal.cpp. Only draw
// submission, shaders, framebuffer objects and presentation are platform code.
#include <GLES3/gl31.h>
#include <SDL.h>
#include "ltgles.h"
#include "ltgles_shaders.h"
#include "ltmetal.h"
#include "lt3d.h"
#include "ltcomp.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {
bool ready=false, drawing=false, skinOK=false, walkPending=false;
enum SkinPath { SkinCPU, SkinSSBO, SkinTexture };
SkinPath skinPath=SkinCPU;
constexpr size_t dataWidth=256, wordBytes=16;
GLint64 maxSSBO=0;
GLuint paletteTex=0,dataSampler=0;
const char* skinName(){return skinPath==SkinTexture?"texture-fetch":skinPath==SkinSSBO?"SSBO":"CPU";}
std::string error="GLES 3.1 context not initialized";
unsigned triangles=0;
int maxTexture=0, attachW=640, attachH=480, sceneSamples=1;
enum Frame { None, Scene, Offscreen, Walk, Reflection };
Frame frame=None, parentFrame=None;
struct Rect { int x,y,w,h; }; // top-down coordinates
struct Target {
    GLuint fbo=0,tex=0,depth=0,resolveFbo=0,msColor=0;
    int w=0,h=0,samples=1,requested=1;
    GLuint readFbo() const { return resolveFbo?resolveFbo:fbo; }
    void destroy() {
        if(fbo) glDeleteFramebuffers(1,&fbo);
        if(resolveFbo) glDeleteFramebuffers(1,&resolveFbo);
        if(tex) glDeleteTextures(1,&tex);
        if(depth) glDeleteRenderbuffers(1,&depth);
        if(msColor) glDeleteRenderbuffers(1,&msColor);
        *this={};
    }
    bool allocate(int W,int H,bool z,int n) {
        glGenTextures(1,&tex); glBindTexture(GL_TEXTURE_2D,tex);
        glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,W,H);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1,&fbo); glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
        if(n>1){
            if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return false;
            resolveFbo=fbo;fbo=0;
            glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);
            glGenRenderbuffers(1,&msColor);glBindRenderbuffer(GL_RENDERBUFFER,msColor);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER,n,GL_RGBA8,W,H);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,msColor);
        }
        if(z) {
            glGenRenderbuffers(1,&depth); glBindRenderbuffer(GL_RENDERBUFFER,depth);
            if(n>1)glRenderbufferStorageMultisample(GL_RENDERBUFFER,n,GL_DEPTH_COMPONENT24,W,H);
            else glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,W,H);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth);
        }
        const bool complete=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        const bool ok=glGetError()==GL_NO_ERROR;
        if(!complete||!ok)return false;
        w=W;h=H;samples=n;return true;
    }
    bool ensure(int W,int H,bool z=true,int n=1) {
        if(W<=0 || H<=0 || W>maxTexture || H>maxTexture) return false;
        if(fbo && W==w && H==h && requested==n) return true;
        destroy();
        if(!allocate(W,H,z,n)){
            destroy();while(glGetError()!=GL_NO_ERROR){}
            if(n>1){
                fprintf(stderr,"[GLES-QUALITY] %dx%d MSAA allocation failed; trying single-sample\n",W,H);
                if(allocate(W,H,z,1)){requested=n;return true;}
            }
            error="GLES framebuffer allocation failed";destroy();return false;
        }
        requested=n;
        if(n>1)printf("[GLES-QUALITY] %dx%d target: %dx MSAA\n",W,H,n);
        return true;
    }
    void resolve() const {
        if(!resolveFbo)return;
        // Never clip the resolve to the last camera's letterbox/scissor.
        glDisable(GL_SCISSOR_TEST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,resolveFbo);
        glBlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    }
};
Target scene, off, walk, readback;
std::map<int,Target> reflections;
Target* target=nullptr;
Target* parent=nullptr;
Rect viewport{},parentVP{};
float nextReflectionBounds[4]={-1,-1,1,1};
void resetReflectionBounds(){
    nextReflectionBounds[0]=nextReflectionBounds[1]=-1;
    nextReflectionBounds[2]=nextReflectionBounds[3]=1;
}
std::set<GLuint> textures,buffers,mipTextures;
struct SkinMesh { GLuint corners=0,verts=0,weights=0; int count=0; };
std::map<unsigned,SkinMesh> meshes;
unsigned nextMesh=1;
GLuint vao=0,stream=0,palette=0,white=0,black=0;
std::vector<float> paletteData;
size_t paletteCap=0;
GLuint layer[2]={}, layerW=0,layerH=0;
GLuint sLinear=0,sAniso=0,sNearest=0,sClamp=0,sCanvas=0;
int cull=0, depthMode=0;
GLuint lightMap=0;
float lightScale=1.0f;
struct Fog {bool on=false;float nearZ=0,farZ=1,kx=0,ky=0,rgb[3]={};} fog;
struct Atmosphere {
    LTVerticalFog vertical;
    float heightRow[4]={},eyeY=0,pan[4]={},strength=0;
    GLuint cloud=0;
} atmosphere;
// Invert only once per camera. The Y row of inverse VP maps each vertex's
// original homogeneous clip position back into world height, including
// skinning and moving brush matrices. Use pivoting in double precision.
bool inverseHeight(const float* m,float* row){
    double a[4][8]={};
    for(int r=0;r<4;++r){for(int c=0;c<4;++c)a[r][c]=m[r*4+c];a[r][4+r]=1;}
    for(int c=0;c<4;++c){
        int pivot=c;
        for(int r=c+1;r<4;++r)if(fabs(a[r][c])>fabs(a[pivot][c]))pivot=r;
        if(!std::isfinite(a[pivot][c])||fabs(a[pivot][c])<1e-12)return false;
        for(int k=0;k<8;++k)std::swap(a[c][k],a[pivot][k]);
        double d=a[c][c];for(int k=0;k<8;++k)a[c][k]/=d;
        for(int r=0;r<4;++r)if(r!=c){double f=a[r][c];for(int k=0;k<8;++k)a[r][k]-=f*a[c][k];}
    }
    for(int k=0;k<4;++k){row[k]=(float)a[1][k+4];if(!std::isfinite(row[k]))return false;}
    return true;
}
int dynCount=0;
float dynSat=1,dynScale=1,dynEye[3]={},dynPos[32][4]={},dynColor[32][4]={};
// The marker is packed in dynColor.w: 0/1 ordinary, 2 aligned flashlight.
bool dynHasFlash=false;
float dynFlashAxis[32][4]={},dynFlashShape[32][4]={};
unsigned dynSerial=1;
float brushRGB[3]={1,1,1};
bool brushGlow=false;
unsigned brushRGBSerial=1;

struct Program {
    GLuint id=0;
    std::map<std::string,GLint> u;
    unsigned dynBound=0;
    unsigned brushRGBBound=0;
    GLint loc(const char* n) {
        auto i=u.find(n); if(i!=u.end()) return i->second;
        return u.emplace(n,glGetUniformLocation(id,n)).first->second;
    }
    void i(const char* n,int v) { glUniform1i(loc(n),v); }
    void f(const char* n,float v) { glUniform1f(loc(n),v); }
    void f2(const char* n,float x,float y) { glUniform2f(loc(n),x,y); }
    void f3(const char* n,const float* p) { glUniform3fv(loc(n),1,p); }
    void f4(const char* n,float a,float b,float c,float d) { glUniform4f(loc(n),a,b,c,d); }
    void mat(const float* m) {
        float col[16];
        for(int r=0;r<4;++r) for(int c=0;c<4;++c) col[c*4+r]=m[r*4+c];
        glUniformMatrix4fv(loc("mvp"),1,GL_FALSE,col);
    }
    void destroy() { if(id) glDeleteProgram(id); *this={}; }
};
Program world,skin,canvas,comp,scaleProgram;

bool on(const char* name) {const char* p=getenv(name);return p&&*p&&strcmp(p,"0");}
void fail(const char* why) {error=why;fprintf(stderr,"[GLES] %s\n",why);}
bool checkGL(const char* stage) {
    GLenum e=glGetError();
    if(e==GL_NO_ERROR)return true;
    static unsigned reports=0;
    for(int i=0;i<8 && e!=GL_NO_ERROR;++i) {
        if(reports<20 || on("LT_GLES_TRACE"))
            fprintf(stderr,"[GLES] GL error 0x%04x at %s\n",(unsigned)e,stage);
        ++reports;
        e=glGetError();
    }
    return false;
}

GLuint shader(GLenum type,const char* src) {
    GLuint s=glCreateShader(type);
    glShaderSource(s,1,&src,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[4096]={};glGetShaderInfoLog(s,sizeof(log),nullptr,log);
        fprintf(stderr,"[GLES] shader: %s\n",log);glDeleteShader(s);return 0;}
    return s;
}
bool build(Program& p,const char* vs,const char* fs) {
    GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);
    if(!v||!f){if(v)glDeleteShader(v);if(f)glDeleteShader(f);return false;}
    p.id=glCreateProgram();glAttachShader(p.id,v);glAttachShader(p.id,f);glLinkProgram(p.id);
    glDeleteShader(v);glDeleteShader(f);
    GLint ok=0;glGetProgramiv(p.id,GL_LINK_STATUS,&ok);
    if(!ok){char log[4096]={};glGetProgramInfoLog(p.id,sizeof(log),nullptr,log);
        fprintf(stderr,"[GLES] link: %s\n",log);p.destroy();return false;}
    // Set this once per shader link, not once per draw. It is independent of
    // the game's Saturate and LightSaturate controls (which stay in effect).
    const GLint capLoc=glGetUniformLocation(p.id,"lmHighlightInvCap");
    if(capLoc>=0){
        static const float invCap=[](){
            float cap=1.0f;
            if(const char* str=getenv("LT_LM_HIGHLIGHT_CAP")){
                char* end=nullptr;
                const float v=strtof(str,&end);
                if(end!=str && *end=='\0' && std::isfinite(v) &&
                   (v==0.0f || (v>=1.0f && v<=2.0f))) cap=v;
                else fprintf(stderr,"[GLES] invalid LT_LM_HIGHLIGHT_CAP; using 1.0\n");
            }
            if(cap==0.0f) printf("[GLES] lightmap highlight protection disabled\n");
            else printf("[GLES] lightmap highlight cap=%.2f\n",cap);
            fflush(stdout);
            return cap>0.0f?1.0f/cap:0.0f;
        }();
        GLint last=0;
        glGetIntegerv(GL_CURRENT_PROGRAM,&last);
        glUseProgram(p.id);glUniform1f(capLoc,invCap);
        glUseProgram((GLuint)last);
    }
    return true;
}
void bindTex(int unit,GLuint tex,GLuint sampler) {
    glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,tex);
    glBindSampler(unit,sampler);
}
GLuint solid(unsigned char r,unsigned char g,unsigned char b,unsigned char a) {
    GLuint x=0;glGenTextures(1,&x);glBindTexture(GL_TEXTURE_2D,x);
    unsigned char px[4]={r,g,b,a};
    glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,1,1);
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,px);
    return x;
}
GLuint sampler(GLint min,GLint mag,GLint wrap) {
    GLuint s;glGenSamplers(1,&s);
    glSamplerParameteri(s,GL_TEXTURE_MIN_FILTER,min);glSamplerParameteri(s,GL_TEXTURE_MAG_FILTER,mag);
    glSamplerParameteri(s,GL_TEXTURE_WRAP_S,wrap);glSamplerParameteri(s,GL_TEXTURE_WRAP_T,wrap);
    return s;
}
// Query renderbuffer format support rather than assuming GL_MAX_SAMPLES
// applies to both attachments (e.g. V3D may only expose 4x).
int supportedSamples(int requested){
    if(requested<=1)return 1;
    auto counts=[](GLenum format){
        GLint n=0;glGetInternalformativ(GL_RENDERBUFFER,format,GL_NUM_SAMPLE_COUNTS,1,&n);
        std::vector<GLint> out(std::max(0,n));
        if(n>0)glGetInternalformativ(GL_RENDERBUFFER,format,GL_SAMPLES,n,out.data());
        return out;
    };
    auto color=counts(GL_RGBA8),depth=counts(GL_DEPTH_COMPONENT24);
    if(!checkGL("MSAA capability query"))return 1;
    int best=1;
    for(int n:color)if(n>best&&n<=requested&&std::find(depth.begin(),depth.end(),n)!=depth.end())best=n;
    return best;
}
void configureQuality(){
    constexpr GLenum maxAniso=0x84ff, textureAniso=0x84fe; // EXT/ARB constants
    float requested=1;
    if(const char* p=getenv("LT_ANISO")){
        float v=(float)atof(p);if(std::isfinite(v))requested=std::clamp(v,1.0f,16.0f);
    }
    float actual=1;
    if(requested>1){
        GLint count=0;glGetIntegerv(GL_NUM_EXTENSIONS,&count);
        bool has=false;
        for(int i=0;i<count;++i){
            const auto* ext=(const char*)glGetStringi(GL_EXTENSIONS,i);
            if(ext&&(!strcmp(ext,"GL_EXT_texture_filter_anisotropic")||!strcmp(ext,"GL_ARB_texture_filter_anisotropic")))has=true;
        }
        if(has){
            GLfloat limit=1;glGetFloatv(maxAniso,&limit);
            float want=std::min(requested,std::max(1.0f,limit));
            glSamplerParameterf(sAniso,textureAniso,want);
            if(checkGL("anisotropic filtering"))actual=want;
        }
    }
    int wanted=getenv("LT_MSAA")?std::clamp(atoi(getenv("LT_MSAA")),1,8):1;
    sceneSamples=supportedSamples(wanted);
    printf("[GLES-QUALITY] anisotropy %.1fx (requested %.1fx), %s, MSAA %dx (requested %dx)\n",
           actual,requested,on("LT_NOTRILINEAR")?"bilinear mipmaps":"trilinear mipmaps",sceneSamples,wanted);
    fflush(stdout);
}
void resetDraw() {
    glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glBindVertexArray(vao);
}
void bindTarget(Target& t,Rect r,bool clearColor,bool clearDepth,float R=0.055f,float G=0.067f,float B=0.086f) {
    target=&t;viewport=r;
    glBindFramebuffer(GL_FRAMEBUFFER,t.fbo);
    resetDraw();glDisable(GL_SCISSOR_TEST);
    if(clearColor){glClearColor(R,G,B,1);glClear(GL_COLOR_BUFFER_BIT);}
    if(clearDepth){glClearDepthf(1.0f);glClear(GL_DEPTH_BUFFER_BIT);}
    glViewport(r.x,t.h-r.y-r.h,r.w,r.h);
    glScissor(r.x,t.h-r.y-r.h,r.w,r.h);glEnable(GL_SCISSOR_TEST);
    drawing=true;
}
void restoreParent() {
    if(parent){frame=parentFrame;bindTarget(*parent,parentVP,false,false);}
    parent=nullptr;parentFrame=None;
}
void begin(Frame f) {
    frame=f; parent=nullptr; parentFrame=None; triangles=0;cull=0;depthMode=0;
    fog={};atmosphere={};lightMap=0;lightScale=1;dynCount=0;++dynSerial;
    resetReflectionBounds();
    // Keep storage across frames but orphan it before the next palette writes.
    paletteData.clear();
    if(skinPath==SkinSSBO && paletteCap){glBindBuffer(GL_SHADER_STORAGE_BUFFER,palette);
        glBufferData(GL_SHADER_STORAGE_BUFFER,paletteCap,nullptr,GL_STREAM_DRAW);}
}
bool reflection(GLuint tex) {
    for(const auto& r:reflections) if(r.second.tex==tex) return true;
    return false;
}
bool validTex(GLuint tex) {return tex && (textures.count(tex) || reflection(tex));}
void blend(bool enabled,int op) {
    glDepthMask(enabled?GL_FALSE:GL_TRUE);
    if(!enabled){glDisable(GL_BLEND);return;}
    glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);
    if(op==1) glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE,GL_ZERO,GL_ONE);
    else if(op==2) glBlendFuncSeparate(GL_DST_COLOR,GL_ZERO,GL_ZERO,GL_ONE);
    else glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
}
void applyCull() {
    if(cull){glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(cull==1?GL_CW:GL_CCW);}
    else glDisable(GL_CULL_FACE);
}
void setupWorld(Program& p,const float* m,GLuint tex,bool alpha,float ref,bool b,float ca,bool ta,int op,
                GLuint env=0,int envMode=0) {
    glUseProgram(p.id);glEnable(GL_DEPTH_TEST);
    glDepthFunc(depthMode==2?GL_ALWAYS:depthMode==1?GL_LEQUAL:GL_LESS);
    blend(b,op);applyCull();
    p.mat(m);p.f2("fogK",fog.kx,fog.ky);p.i("fogOn",fog.on);p.i("rangeFog",fog.kx!=0||fog.ky!=0);
    p.f("fogNear",fog.nearZ);p.f("fogFar",fog.farZ);
    float fc[3];for(int i=0;i<3;i++)fc[i]=b&&op==1?0.0f:b&&op==2?1.0f:fog.rgb[i]/255.0f;
    p.f3("fogRGB",fc);
    const auto& av=atmosphere.vertical;
    p.i("verticalFog",av.enabled && fog.on);
    p.f4("heightRow",atmosphere.heightRow[0],atmosphere.heightRow[1],atmosphere.heightRow[2],atmosphere.heightRow[3]);
    if(av.enabled && fog.on){
        p.f4("fogHeight",av.minY,av.maxY,av.low,av.high);
        p.f4("fogHeightParams",atmosphere.eyeY,av.densityDistance,av.maxOpacity,0);
    }
    const bool cloud=atmosphere.strength>0 && validTex(atmosphere.cloud);
    p.i("cloudTex",7); p.f("cloudStrength",cloud?atmosphere.strength:0);
    if(cloud){
        p.f4("cloudPan",atmosphere.pan[0],atmosphere.pan[1],atmosphere.pan[2],atmosphere.pan[3]);
        bindTex(7,atmosphere.cloud,sLinear);
    }
    p.i("alphaTest",alpha);p.f("alphaRef",ref>0&&ref<=1?ref:0.5f);
    p.i("blendMode",b?(ta?1:2):0);p.f("constAlpha",ca>=0&&ca<=1?ca:1.0f);
    bool screen=reflection(tex);
    p.i("screenTex",screen);p.i("envMode",env?envMode:0);
    p.i("baseTex",0);p.i("envTex",1);p.i("lmTex",2);
    bindTex(0,tex,screen?sClamp:alpha?sNearest:mipTextures.count(tex)?sAniso:sLinear);
    bindTex(1,env?env:white,sLinear);
    bindTex(2,validTex(lightMap)?lightMap:white,sClamp);
    p.f("lmScale",validTex(lightMap)?lightScale:1.0f);
    if(p.brushRGBBound!=brushRGBSerial){
        p.f3("brushRGB",brushRGB); p.i("brushGlow",brushGlow); p.brushRGBBound=brushRGBSerial;
    }
    if(p.dynBound!=dynSerial){
        p.i("dynCount",dynCount);p.f("dynSat",dynSat);p.f("dynScale",dynScale);p.f3("dynEye",dynEye);
        if(dynCount){glUniform4fv(p.loc("dynPos[0]"),dynCount,&dynPos[0][0]);
            glUniform4fv(p.loc("dynColor[0]"),dynCount,&dynColor[0][0]);
            if(dynHasFlash){
                glUniform4fv(p.loc("dynFlashAxis[0]"),dynCount,&dynFlashAxis[0][0]);
                glUniform4fv(p.loc("dynFlashShape[0]"),dynCount,&dynFlashShape[0][0]);
            }}
        p.dynBound=dynSerial;
    }
}
void attr(int index,int n,GLsizei stride,size_t offset) {
    glEnableVertexAttribArray(index);
    glVertexAttribPointer(index,n,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<const void*>(offset));
}
void worldLayout(GLuint vb,bool env) {
    glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vb);
    if(env){
        attr(0,3,sizeof(LTMetalEnvVert),offsetof(LTMetalEnvVert,m_Pos));
        attr(1,2,sizeof(LTMetalEnvVert),offsetof(LTMetalEnvVert,m_UV));
        attr(2,3,sizeof(LTMetalEnvVert),offsetof(LTMetalEnvVert,m_RGB));
        attr(3,2,sizeof(LTMetalEnvVert),offsetof(LTMetalEnvVert,m_LM));
        attr(4,2,sizeof(LTMetalEnvVert),offsetof(LTMetalEnvVert,m_UV2));
        attr(5,1,sizeof(LTMetalEnvVert),offsetof(LTMetalEnvVert,m_Cloud));
    }else{
        attr(0,3,sizeof(LTMetalVert),offsetof(LTMetalVert,m_Pos));
        attr(1,2,sizeof(LTMetalVert),offsetof(LTMetalVert,m_UV));
        attr(2,3,sizeof(LTMetalVert),offsetof(LTMetalVert,m_RGB));
        attr(3,2,sizeof(LTMetalVert),offsetof(LTMetalVert,m_LM));
        glDisableVertexAttribArray(4);glVertexAttrib2f(4,0,0);
        attr(5,1,sizeof(LTMetalVert),offsetof(LTMetalVert,m_Cloud));
    }
}
void upload(const void* p,size_t bytes) {
    // Orphan dynamic storage; the driver's queued draw keeps its old bytes.
    glBindBuffer(GL_ARRAY_BUFFER,stream);glBufferData(GL_ARRAY_BUFFER,bytes,p,GL_STREAM_DRAW);
}
GLuint makeBuffer(GLenum type,const void* p,size_t bytes) {
    if(!p||!bytes)return 0;
    GLuint b;glGenBuffers(1,&b);glBindBuffer(type,b);glBufferData(type,bytes,p,GL_STATIC_DRAW);
    if(glGetError()!=GL_NO_ERROR){glDeleteBuffers(1,&b);return 0;}
    buffers.insert(b);return b;
}
// Packed data textures have no mips, filtering, normalization or color
// conversion. Split at row boundaries so that no upload reads padded bytes.
bool uploadWords(GLuint t,size_t first,size_t count,const void* bytes,bool floats){
    if(!t||!count||!bytes)return false;
    glBindTexture(GL_TEXTURE_2D,t);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    auto* p=static_cast<const unsigned char*>(bytes);
    const GLenum fmt=floats?GL_RGBA:GL_RGBA_INTEGER,type=floats?GL_FLOAT:GL_UNSIGNED_INT;
    while(count){
        size_t x=first%dataWidth, y=first/dataWidth;
        if(!x && count>=dataWidth){
            size_t rows=count/dataWidth;
            glTexSubImage2D(GL_TEXTURE_2D,0,0,(GLint)y,(GLsizei)dataWidth,(GLsizei)rows,fmt,type,p);
            size_t n=rows*dataWidth;first+=n;count-=n;p+=n*wordBytes;
        }else{
            size_t n=std::min(count,dataWidth-x);
            glTexSubImage2D(GL_TEXTURE_2D,0,(GLint)x,(GLint)y,(GLsizei)n,1,fmt,type,p);
            first+=n;count-=n;p+=n*wordBytes;
        }
    }
    return checkGL("skinning data upload");
}
GLuint dataTexture(size_t words,bool floats,const void* p=nullptr){
    if(!words||words>dataWidth*(size_t)maxTexture||maxTexture<(int)dataWidth)return 0;
    GLuint t=0;glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);
    glTexStorage2D(GL_TEXTURE_2D,1,floats?GL_RGBA32F:GL_RGBA32UI,
                   (GLsizei)dataWidth,(GLsizei)((words+dataWidth-1)/dataWidth));
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    if(!checkGL("skinning data allocation") || (p&&!uploadWords(t,0,words,p,floats))){
        glDeleteTextures(1,&t);return 0;
    }
    return t;
}
void freeBuffer(GLuint b){if(buffers.erase(b))glDeleteBuffers(1,&b);}
bool read(Target& t,unsigned char* rgba,int w,int h) {
    if(!rgba||t.w!=w||t.h!=h)return false;
    glBindFramebuffer(GL_FRAMEBUFFER,t.readFbo());glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    if(glGetError()!=GL_NO_ERROR)return false;
    // Match engine's top-down surface. GPU-to-GPU paths never read pixels.
    std::vector<unsigned char> row((size_t)w*4);
    for(int y=0;y<h/2;++y){
        auto* a=rgba+(size_t)y*w*4;auto* b=rgba+(size_t)(h-1-y)*w*4;
        memcpy(row.data(),a,row.size());memcpy(a,b,row.size());memcpy(b,row.data(),row.size());
    }
    return true;
}
void fullTriangle() {glBindVertexArray(vao);glDrawArrays(GL_TRIANGLES,0,3);}
void prepComposite(int w,int h,GLuint fbo) {
    glBindFramebuffer(GL_FRAMEBUFFER,fbo);glViewport(0,0,w,h);glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
}
bool layers(const unsigned char* a,const unsigned char* g,int w,int h) {
    if(!a||!g||w<=0||h<=0||w>maxTexture||h>maxTexture)return false;
    if((int)layerW!=w||(int)layerH!=h||!layer[0]){
        glDeleteTextures(2,layer);glGenTextures(2,layer);layerW=w;layerH=h;
        for(auto t:layer){glBindTexture(GL_TEXTURE_2D,t);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,w,h);}
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glBindTexture(GL_TEXTURE_2D,layer[0]);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,a);
    glBindTexture(GL_TEXTURE_2D,layer[1]);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,g);
    return checkGL("UI texture upload / preceding scene");
}
void swap(){if(auto* w=SDL_GL_GetCurrentWindow())SDL_GL_SwapWindow(w);}
} // namespace

bool LTGLES_Wanted() {
    // Preserve the upstream software and legacy GPU switches.
    if(getenv("LT_SOFTWARE"))return false;
    if(const char* p=getenv("LT_GLES"))return *p&&strcmp(p,"0");
    if(const char* p=getenv("LT_METAL"))return *p&&strcmp(p,"0");
    return true;
}
bool LTGLES_Init() {
    if(ready)return true;
    if(!SDL_GL_GetCurrentContext()){fail("No SDL GLES context");return false;}
    (void)glGetError();
    GLint major=0,minor=0;glGetIntegerv(GL_MAJOR_VERSION,&major);glGetIntegerv(GL_MINOR_VERSION,&minor);
    const char* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
    if(!version||!strstr(version,"OpenGL ES")||major<3||(major==3&&minor<1)){
        fail("OpenGL ES 3.1 or later required");return false;
    }
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTexture);
    printf("[GLES] %s | %s | %s\n",version,glGetString(GL_VENDOR),glGetString(GL_RENDERER));fflush(stdout);
    if(!build(world,kWorldV,kWorldF)||!build(canvas,kCanvasV,kCanvasF)||
       !build(comp,kFullV,kCompositeF)||!build(scaleProgram,kFullV,kScaleF)){
        fail("Required GLES shader failed");LTMetal_Shutdown();return false;
    }
    // Only the world program draws environment-mapped surfaces. Set once
    // per program initialization, not per draw. -1 restores legacy additive.
    float envStrength=0.5f;
    if(const char* p=getenv("LT_ENV_REFLECTION_STRENGTH")){
        char* end=nullptr;const float v=strtof(p,&end);
        if(end!=p && *end=='\0' && std::isfinite(v) &&
           (v==-1.0f || (v>=0.0f && v<=1.0f))) envStrength=v;
        else fprintf(stderr,"[GLES] invalid LT_ENV_REFLECTION_STRENGTH; using 0.5\n");
    }
    GLint lastProgram=0;glGetIntegerv(GL_CURRENT_PROGRAM,&lastProgram);
    glUseProgram(world.id);world.f("envReflectionStrength",envStrength);
    glUseProgram((GLuint)lastProgram);
    printf("[GLES] world environment reflection strength=%.2f (%s)\n",
           envStrength,envStrength<0.0f?"legacy additive":"contrast protected");fflush(stdout);
    glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGenBuffers(1,&stream);
    white=solid(255,255,255,255);black=solid(0,0,0,255);
    sLinear=sampler(on("LT_NOTRILINEAR")?GL_LINEAR_MIPMAP_NEAREST:GL_LINEAR_MIPMAP_LINEAR,GL_LINEAR,GL_REPEAT);
    sAniso=sampler(on("LT_NOTRILINEAR")?GL_LINEAR_MIPMAP_NEAREST:GL_LINEAR_MIPMAP_LINEAR,GL_LINEAR,GL_REPEAT);
    sNearest=sampler(GL_NEAREST_MIPMAP_NEAREST,GL_NEAREST,GL_REPEAT);
    sClamp=sampler(GL_LINEAR,GL_LINEAR,GL_CLAMP_TO_EDGE);
    sCanvas=sampler(GL_LINEAR,GL_LINEAR,GL_REPEAT);
    configureQuality();
    GLint blocks=0,vertUnits=0,combinedUnits=0;
    glGetIntegerv(GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS,&blocks);
    glGetIntegerv(GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS,&vertUnits);
    glGetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS,&combinedUnits);
    glGetInteger64v(GL_MAX_SHADER_STORAGE_BLOCK_SIZE,&maxSSBO);
    auto initSkin=[&](SkinPath mode){
        if(mode==SkinSSBO && (blocks<4 || maxSSBO<16))return false;
        if(mode==SkinTexture && (vertUnits<4 || combinedUnits<8 || maxTexture<(int)dataWidth))return false;
        std::string source=kSkinV;
        if(mode==SkinTexture)source.insert(source.find('\n')+1,"#define LT_SKIN_TEXTURES 1\n");
        if(!build(skin,source.c_str(),kWorldF))return false;
        if(mode==SkinSSBO){
            glGenBuffers(1,&palette);glBindBuffer(GL_SHADER_STORAGE_BUFFER,palette);
            glBufferData(GL_SHADER_STORAGE_BUFFER,16,nullptr,GL_STREAM_DRAW);paletteCap=16;
        }else{
            paletteTex=dataTexture(dataWidth,true);paletteCap=dataWidth*wordBytes;
            dataSampler=sampler(GL_NEAREST,GL_NEAREST,GL_CLAMP_TO_EDGE);
        }
        bool ok=checkGL("optional GPU skinning initialization")
            && (mode==SkinSSBO?palette!=0:paletteTex!=0&&dataSampler!=0);
        if(ok){skinPath=mode;skinOK=true;return true;}
        skin.destroy();glDeleteBuffers(1,&palette);palette=0;
        glDeleteTextures(1,&paletteTex);paletteTex=0;glDeleteSamplers(1,&dataSampler);dataSampler=0;
        paletteCap=0;return false;
    };
    const char* selected=getenv("LT_GLES_SKIN");
    std::string request=selected&&*selected?selected:"auto";
    const char* renderer=(const char*)glGetString(GL_RENDERER);
    bool v3d=renderer&&(strstr(renderer,"V3D")||strstr(renderer,"VC4")||strstr(renderer,"v3d"));
    if(!on("LT_GLES_CPU_SKIN") && request!="cpu"){
        if(request=="ssbo")initSkin(SkinSSBO);
        else if(request=="texture")initSkin(SkinTexture);
        else{
            if(request!="auto")fprintf(stderr,"[GLES] Unknown LT_GLES_SKIN '%s'; using auto\n",request.c_str());
            // Prefer the portable texture path on Broadcom. Other drivers
            // keep their existing SSBO path where available.
            if(v3d){if(!initSkin(SkinTexture))initSkin(SkinSSBO);}
            else if(!initSkin(SkinSSBO))initSkin(SkinTexture);
        }
    }
    printf("[GLES] skinning backend: %s (vertex SSBO blocks=%d, vertex texture units=%d, request=%s)\n",
           skinName(),blocks,vertUnits,request.c_str());
    if(!checkGL("initialization")){fail("GLES resource initialization failed");LTMetal_Shutdown();return false;}
    ready=true;error.clear();
    printf("[GLES] shaders ready; %s skinning; GPU scene compositor enabled when requested\n",skinOK?"GPU":"CPU");fflush(stdout);
    return true;
}
bool LTGLES_OutputSize(int* w,int* h) {
    auto* window=SDL_GL_GetCurrentWindow();if(!window)return false;
    int x=0,y=0;SDL_GL_GetDrawableSize(window,&x,&y);
    if(w)*w=x;if(h)*h=y;return x>0&&y>0;
}
bool LTMetal_Available(){return ready;}
bool LTMetal_Attach(int w,int h){attachW=w;attachH=h;return ready;}
const char* LTMetal_LastError(){return error.empty()?"":error.c_str();}
bool LTMetal_SelfTest(char* pErr,int n){
    if(ready)return true;
    if(pErr&&n>0)snprintf(pErr,n,"%s",LTMetal_LastError());return false;
}
void LTMetal_Shutdown(){
    if(!SDL_GL_GetCurrentContext()){ready=false;return;}
    drawing=false;ready=false;skinOK=false;frame=None;target=parent=nullptr;walkPending=false;
    scene.destroy();off.destroy();walk.destroy();readback.destroy();
    for(auto& x:reflections)x.second.destroy();reflections.clear();
    for(auto x:textures)glDeleteTextures(1,&x);textures.clear();mipTextures.clear();
    for(auto x:buffers)glDeleteBuffers(1,&x);buffers.clear();
    if(skinPath==SkinTexture)for(const auto& item:meshes){
        const auto& m=item.second;
        GLuint ids[]={m.verts,m.weights,m.corners};glDeleteTextures(3,ids);
    }
    meshes.clear();
    glDeleteTextures(1,&paletteTex);paletteTex=0;
    glDeleteSamplers(1,&dataSampler);dataSampler=0;skinPath=SkinCPU;
    glDeleteTextures(2,layer);layer[0]=layer[1]=0;layerW=layerH=0;
    glDeleteTextures(1,&white);glDeleteTextures(1,&black);white=black=0;
    glDeleteSamplers(1,&sAniso);glDeleteSamplers(1,&sLinear);glDeleteSamplers(1,&sNearest);glDeleteSamplers(1,&sClamp);glDeleteSamplers(1,&sCanvas);
    sAniso=sLinear=sNearest=sClamp=sCanvas=0;
    glDeleteBuffers(1,&stream);glDeleteBuffers(1,&palette);stream=palette=0;
    paletteCap=0;paletteData.clear();glDeleteVertexArrays(1,&vao);vao=0;
    world.destroy();skin.destroy();canvas.destroy();comp.destroy();scaleProgram.destroy();
}
bool LTMetal_BeginFrame(float R,float G,float B){
    if(!ready||!walk.ensure(attachW,attachH,true,sceneSamples))return false;
    begin(Walk);bindTarget(walk,{0,0,walk.w,walk.h},true,true,R,G,B);return true;
}
bool LTMetal_BeginOffscreen(int w,int h,float R,float G,float B){
    if(!ready||!off.ensure(w,h,true,sceneSamples))return false;
    begin(Offscreen);bindTarget(off,{0,0,w,h},true,true,R,G,B);return true;
}
void LTMetal_EndFrame(){if(target)target->resolve();if(frame==Walk)walkPending=true;drawing=false;frame=None;target=nullptr;glBindFramebuffer(GL_FRAMEBUFFER,0);}
bool LTMetal_ReadPixels(unsigned char* p,int w,int h){return ready&&read(off,p,w,h);}
void LTMetal_ClearDepth(){
    if(!drawing)return;glDepthMask(GL_TRUE);glClearDepthf(1.0f);glClear(GL_DEPTH_BUFFER_BIT);
}
void LTGLES_SetReflectionBounds(const float* ndc){
    resetReflectionBounds();
    if(ndc && std::isfinite(ndc[0]) && std::isfinite(ndc[1]) &&
       std::isfinite(ndc[2]) && std::isfinite(ndc[3]) && ndc[0]<ndc[2] && ndc[1]<ndc[3])
        for(int i=0;i<4;i++)nextReflectionBounds[i]=std::clamp(ndc[i],-1.0f,1.0f);
}
bool LTMetal_BeginReflection(int slot,int w,int h){
    float bounds[4];memcpy(bounds,nextReflectionBounds,sizeof(bounds));resetReflectionBounds();
    if(!ready||!drawing||!target||slot<0||frame==Reflection||w<=0||h<=0)return false;
    Target* old=target;Rect vp=viewport;Frame f=frame;
    auto& t=reflections[slot];
    const bool legacy=on("LT_GLES_LEGACY_REFLECTIONS");
    // Match the internal 3D viewport, not the desktop/window resolution.
    // Keep the original aspect: screen-position reflection lookup must
    // retain the same projection even when the target is downsampled.
    if(!legacy){
        float quality=0.75f;
        if(const char* p=getenv("LT_GPU_REFLECTION_SCALE")){
            float q=(float)atof(p);if(std::isfinite(q)&&q>=0.25f&&q<=1.0f)quality=q;
        }
        float k=quality*std::min(1.0f,std::min((float)vp.w/w,(float)vp.h/h));
        w=std::max(1,(int)lround(w*k));h=std::max(1,(int)lround(h*k));
    }
    int cap=getenv("LT_GPU_REFLECTION_MAX")?atoi(getenv("LT_GPU_REFLECTION_MAX")):1024;
    if(cap>0&&std::max(w,h)>cap){float k=(float)cap/std::max(w,h);w=std::max(1,(int)lround(w*k));h=std::max(1,(int)lround(h*k));}
    if(!t.ensure(w,h)){bindTarget(*old,vp,false,false);return false;}
    parent=old;parentVP=vp;parentFrame=f;frame=Reflection;
    bindTarget(t,{0,0,w,h},true,true);
    int sx=0,sy=0,ex=w,ey=h;
    if(!legacy&&!on("LT_GLES_REFLECTION_NOSCISSOR")){
        // Crop rasterization only: the full viewport and screen UVs are
        // unchanged. A guard band covers rounding, bilinear filtering and
        // numerical differences in the main view's depth nudges.
        constexpr int guard=8;
        sx=std::max(0,(int)floor((bounds[0]*0.5f+0.5f)*w)-guard);
        sy=std::max(0,(int)floor((bounds[1]*0.5f+0.5f)*h)-guard);
        ex=std::min(w,(int)ceil((bounds[2]*0.5f+0.5f)*w)+guard);
        ey=std::min(h,(int)ceil((bounds[3]*0.5f+0.5f)*h)+guard);
        if(ex<=sx||ey<=sy){sx=sy=0;ex=w;ey=h;}
        glScissor(sx,sy,ex-sx,ey-sy);
    }
    if(on("LT_GLES_REFLECTION_TRACE")){
        static unsigned passes=0;
        if(passes++%120==0){
            printf("[GLES-REFLECTION] slot %d target %dx%d (parent %dx%d) raster %dx%d at %d,%d [%.0f%%]\n",
                   slot,w,h,vp.w,vp.h,ex-sx,ey-sy,sx,sy,100.0*(ex-sx)*(ey-sy)/(double(w)*h));
            fflush(stdout);
        }
    }
    return true;
}
void LTMetal_EndReflection(){restoreParent();}
void LTMetal_ResumeAfterReflections(){restoreParent();LTMetal_ClearDepth();}
unsigned LTMetal_ReflectionTexture(int slot){auto i=reflections.find(slot);return i==reflections.end()?0:i->second.tex;}
unsigned LTMetal_CreateTexture(const unsigned char* const* levels,const int* w,const int* h,int n,bool cutout,float ref){
    // Use nearest cutout sampling (the software/reference rule). No MSAA
    // alpha-to-coverage or RGB dilation in this first GLES implementation.
    (void)cutout;(void)ref;
    if(!ready||!levels||!w||!h||n<1||w[0]<1||h[0]<1||w[0]>maxTexture||h[0]>maxTexture)return 0;
    int count=1;
    while(count<n&&levels[count]&&w[count]==std::max(1,w[count-1]/2)&&h[count]==std::max(1,h[count-1]/2)
          &&(w[count-1]>1||h[count-1]>1))++count;
    if(!levels[0])return 0;
    GLuint t;glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);
    glTexStorage2D(GL_TEXTURE_2D,count,GL_RGBA8,w[0],h[0]);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,count-1);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    for(int i=0;i<count;i++)glTexSubImage2D(GL_TEXTURE_2D,i,0,0,w[i],h[i],GL_RGBA,GL_UNSIGNED_BYTE,levels[i]);
    if(!checkGL("texture upload")){glDeleteTextures(1,&t);return 0;}
    textures.insert(t);if(count>1)mipTextures.insert(t);return t;
}
void LTMetal_UpdateTextureRegion(unsigned t,int x,int y,int w,int h,const unsigned char* p,int stride){
    if(!ready||!textures.count(t)||!p||w<=0||h<=0||stride<w*4||stride%4)return;
    glBindTexture(GL_TEXTURE_2D,t);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH,stride/4);
    glTexSubImage2D(GL_TEXTURE_2D,0,x,y,w,h,GL_RGBA,GL_UNSIGNED_BYTE,p);
    glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
}
void LTMetal_SetLightMap(unsigned t,float scale){lightMap=t;lightScale=scale;}
void LTMetal_SetDynLights(const LT3DDynLights* p){
    ++dynSerial;dynHasFlash=false;dynCount=p?std::clamp(p->m_n,0,32):0;if(!dynCount)return;
    dynSat=p->m_fSat;dynScale=p->m_fScale;memcpy(dynEye,p->m_Eye,sizeof(dynEye));
    for(int i=0;i<dynCount;i++){
        memcpy(dynPos[i],p->m_Pos[i],3*sizeof(float));memcpy(dynColor[i],p->m_Col[i],3*sizeof(float));
        // Negative inverse radius encodes the optional soft falloff without
        // allocating another shader uniform array.
        dynPos[i][3]=p->m_bSoftFalloff[i]?-p->m_InvR2[i]:p->m_InvR2[i];
        dynColor[i][3]=p->m_bBackCull[i]?1.0f:0.0f;
        const LTFlashFootprint& f=p->m_Flash[i];
        if(f.active()){
            dynHasFlash=true;dynColor[i][3]=2.0f;
            memcpy(dynFlashAxis[i],f.axis,3*sizeof(float));dynFlashAxis[i][3]=f.setback;
            dynFlashShape[i][0]=f.range;dynFlashShape[i][1]=f.startRadius;
            dynFlashShape[i][2]=f.endRadius;dynFlashShape[i][3]=0;
        }
    }
}
void LTGLES_SetAtmosphere(const LTVerticalFog& fog,float eyeY,const float* vp,
                          unsigned cloudTexture,const float* pan,float strength){
    atmosphere={};
    if(!vp)return;
    if(fog.enabled && std::isfinite(eyeY) && std::isfinite(fog.minY) &&
       std::isfinite(fog.maxY) && fog.maxY>fog.minY+0.001f &&
       std::isfinite(fog.low) && std::isfinite(fog.high) &&
       std::isfinite(fog.densityDistance) && fog.densityDistance>0 &&
       std::isfinite(fog.maxOpacity) && inverseHeight(vp,atmosphere.heightRow)){
        atmosphere.vertical=fog;
        atmosphere.vertical.low=std::clamp(fog.low,0.0f,1.0f);
        atmosphere.vertical.high=std::clamp(fog.high,0.0f,1.0f);
        atmosphere.vertical.maxOpacity=std::clamp(fog.maxOpacity,0.0f,1.0f);
        atmosphere.eyeY=eyeY;
    }
    if(pan&&validTex(cloudTexture)&&std::isfinite(strength)&&
       std::all_of(pan,pan+4,[](float x){return std::isfinite(x);})){
        atmosphere.cloud=cloudTexture;atmosphere.strength=std::clamp(strength,0.0f,1.0f);
        memcpy(atmosphere.pan,pan,4*sizeof(float));
    }
}
void LTMetal_SetFog(bool b,float n,float f,const float* rgb){fog.on=b;fog.nearZ=n;fog.farZ=f;if(rgb)memcpy(fog.rgb,rgb,sizeof(fog.rgb));}
void LTMetal_SetFogRange(float x,float y){fog.kx=x;fog.ky=y;}
void LTGLES_SetDepthMode(int mode){depthMode=mode;}
void LTGLES_SetBrushRGB(const float* rgb,bool glow){
    static const float whiteRGB[3]={1,1,1};
    const float* c=rgb?rgb:whiteRGB;
    if(!rgb) glow=false;
    if(memcmp(c,brushRGB,sizeof(brushRGB))==0 && brushGlow==glow)return;
    memcpy(brushRGB,c,sizeof(brushRGB)); brushGlow=glow; ++brushRGBSerial;
}
void LTMetal_SetWorldCull(int mode){cull=mode==1||mode==2?mode:0;if(drawing)applyCull();}
void LTMetal_DrawTris(const float* m,unsigned t,const LTMetalVert* p,int n,bool a,float ref,bool b,float ca,bool ta,int op){
    if(!drawing||!m||!p||n<3||!validTex(t))return;
    upload(p,(size_t)n*sizeof(*p));worldLayout(stream,false);
    setupWorld(world,m,t,a,ref,b,ca,ta,op);glDrawArrays(GL_TRIANGLES,0,n);triangles+=n/3;
}
void LTMetal_DrawEnvTris(const float* m,unsigned t,unsigned e,const LTMetalEnvVert* p,int n,bool a,float ref,bool base,bool chrome){
    if(!drawing||!m||!p||n<3||!validTex(t))return;
    upload(p,(size_t)n*sizeof(*p));worldLayout(stream,true);
    setupWorld(world,m,t,a,ref,false,1,true,0,validTex(e)?e:0,4|(base?1:0)|(chrome?2:0));
    glDrawArrays(GL_TRIANGLES,0,n);triangles+=n/3;
}
unsigned LTMetal_CreateBuffer(const LTMetalVert* p,int n){return ready&&n>0?makeBuffer(GL_ARRAY_BUFFER,p,(size_t)n*sizeof(*p)):0;}
unsigned LTMetal_CreateIndexBuffer(const unsigned* p,int n){return ready&&n>0?makeBuffer(GL_ELEMENT_ARRAY_BUFFER,p,(size_t)n*sizeof(*p)):0;}
void LTMetal_FreeBuffer(unsigned b){if(ready)freeBuffer(b);}
void LTMetal_DrawTrisFrom(const float* m,unsigned t,unsigned v,int first,int n,bool a,float ref,bool b,float ca,bool ta,int op){
    if(!drawing||!m||n<3||first<0||!validTex(t)||!buffers.count(v))return;
    worldLayout(v,false);setupWorld(world,m,t,a,ref,b,ca,ta,op);glDrawArrays(GL_TRIANGLES,first,n);triangles+=n/3;
}
void LTMetal_DrawTrisFromIndexed(const float* m,unsigned t,unsigned v,unsigned ib,int first,int n,bool a,float ref,bool b,float ca,bool ta,int op){
    if(!ib){LTMetal_DrawTrisFrom(m,t,v,first,n,a,ref,b,ca,ta,op);return;}
    if(!drawing||!m||n<3||first<0||!validTex(t)||!buffers.count(v)||!buffers.count(ib))return;
    worldLayout(v,false);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ib);setupWorld(world,m,t,a,ref,b,ca,ta,op);
    glDrawElements(GL_TRIANGLES,n,GL_UNSIGNED_INT,reinterpret_cast<void*>((size_t)first*sizeof(unsigned)));triangles+=n/3;
}
bool LTMetal_SkinningAvailable(){return ready&&skinOK;}
unsigned LTMetal_CreateSkinMesh(const LTMetalSkinVert* v,int nv,const LTMetalSkinWeight* w,int nw,const LTMetalSkinCorner* c,int nc){
    static_assert(sizeof(LTMetalSkinVert)==32&&sizeof(LTMetalSkinWeight)==32&&sizeof(LTMetalSkinCorner)==16,"SSBO layout");
    if(!skinOK||nv<1||nc<1||nw<0||!v||!c||(nw&&!w))return 0;
    LTMetalSkinWeight dummy{};
    SkinMesh m;
    const auto* wp=nw?w:&dummy;
    size_t nwSafe=(size_t)std::max(1,nw);
    if(skinPath==SkinTexture){
        m.verts=dataTexture((size_t)nv*2,false,v);
        m.weights=dataTexture(nwSafe*2,false,wp);
        m.corners=dataTexture((size_t)nc,false,c);
    }else{
        if((size_t)nv*sizeof(*v)>(size_t)maxSSBO||nwSafe*sizeof(*w)>(size_t)maxSSBO||
           (size_t)nc*sizeof(*c)>(size_t)maxSSBO)return 0;
        m.verts=makeBuffer(GL_SHADER_STORAGE_BUFFER,v,(size_t)nv*sizeof(*v));
        m.weights=makeBuffer(GL_SHADER_STORAGE_BUFFER,wp,nwSafe*sizeof(*w));
        m.corners=makeBuffer(GL_SHADER_STORAGE_BUFFER,c,(size_t)nc*sizeof(*c));
    }
    m.count=nc;
    if(!m.verts||!m.weights||!m.corners){
        if(skinPath==SkinTexture){GLuint ids[]={m.verts,m.weights,m.corners};glDeleteTextures(3,ids);}
        else{freeBuffer(m.verts);freeBuffer(m.weights);freeBuffer(m.corners);}
        return 0;
    }
    unsigned id=nextMesh++;meshes.emplace(id,m);return id;
}
void LTMetal_FreeSkinMesh(unsigned id){if(!ready)return;auto i=meshes.find(id);if(i==meshes.end())return;
    if(skinPath==SkinTexture){GLuint ids[]={i->second.verts,i->second.weights,i->second.corners};glDeleteTextures(3,ids);}
    else{freeBuffer(i->second.verts);freeBuffer(i->second.weights);freeBuffer(i->second.corners);}
    meshes.erase(i);
}
int LTMetal_PushPalette(const float* p,int nodes){
    if(!skinOK||!p||nodes<1)return -1;
    const size_t old=paletteData.size(),len=(size_t)nodes*24;
    const size_t limit=std::min(size_t(16u*1024u*1024u)*sizeof(float),
             skinPath==SkinTexture?dataWidth*(size_t)maxTexture*wordBytes:(size_t)maxSSBO);
    const size_t size=(old+len)*sizeof(float);
    if(size>limit)return -1;
    paletteData.insert(paletteData.end(),p,p+len);
    bool ok=true;
    if(skinPath==SkinTexture){
        if(size>paletteCap){
            // Grow in full rows. Preserve all prior offsets when a mesh
            // needs a larger palette halfway through a render pass.
            const size_t row=dataWidth*wordBytes;
            const size_t cap=std::min(limit,((std::max(size*2,size_t(65536))+row-1)/row)*row);
            GLuint t=dataTexture(cap/wordBytes,true);
            if(t && uploadWords(t,0,paletteData.size()/4,paletteData.data(),true)){
                glDeleteTextures(1,&paletteTex);paletteTex=t;paletteCap=cap;
            }else{if(t)glDeleteTextures(1,&t);ok=false;}
        }else ok=uploadWords(paletteTex,old/4,len/4,p,true);
    }else{
        glBindBuffer(GL_SHADER_STORAGE_BUFFER,palette);
        if(size>paletteCap){
            size_t cap=std::min(limit,std::max(size*2,(size_t)65536));
            glBufferData(GL_SHADER_STORAGE_BUFFER,cap,nullptr,GL_STREAM_DRAW);
            if(checkGL("skin SSBO growth")){
                paletteCap=cap;glBufferSubData(GL_SHADER_STORAGE_BUFFER,0,size,paletteData.data());
            }else ok=false;
        }else glBufferSubData(GL_SHADER_STORAGE_BUFFER,old*sizeof(float),len*sizeof(float),p);
        if(!checkGL("skin palette upload"))ok=false;
    }
    if(!ok){paletteData.resize(old);return -1;}
    return (int)(old/4);
}
void LTMetal_DrawSkinned(const float* m,unsigned t,unsigned mesh,int first,int n,const LTMetalSkinDraw& sd,
                         bool a,float ref,bool b,float ca,bool ta,int op){
    auto i=meshes.find(mesh);
    if(!drawing||!skinOK||i==meshes.end()||!m||first<0||n<3||first>i->second.count-n||!validTex(t))return;
    // No vertex attributes are consumed by the pulling shader.
    glBindVertexArray(vao);for(int j=0;j<5;j++)glDisableVertexAttribArray(j);
    setupWorld(skin,m,t,a,ref,b,ca,ta,op);
    const auto& s=i->second;
    if(skinPath==SkinTexture){
        skin.i("cornerTex",3);skin.i("vertTex",4);skin.i("weightTex",5);skin.i("paletteTex",6);
        bindTex(3,s.corners,dataSampler);bindTex(4,s.verts,dataSampler);
        bindTex(5,s.weights,dataSampler);bindTex(6,paletteTex,dataSampler);
    }else{
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,s.corners);glBindBufferBase(GL_SHADER_STORAGE_BUFFER,1,s.verts);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER,2,s.weights);glBindBufferBase(GL_SHADER_STORAGE_BUFFER,3,palette);
    }
    glUniform3fv(skin.loc("normalRows[0]"),3,sd.m_Normal);
    skin.i("poseOfs",sd.m_nPaletteOfs);skin.i("nodes",sd.m_nNodes);skin.i("mirrorX",sd.m_bMirror);
    skin.i("mirrorU",sd.m_bMirrorU);skin.i("lit",sd.m_bLit);skin.i("skinNormal",sd.m_bSkinNormal);
    skin.i("biasNorm",sd.m_bBiasNorm);int nl=std::clamp(sd.m_nLights,0,8);skin.i("lightCount",nl);
    skin.f3("ambient",sd.m_Ambient);
    if(nl){glUniform3fv(skin.loc("lightDir[0]"),nl,&sd.m_Dir[0][0]);glUniform3fv(skin.loc("lightColor[0]"),nl,&sd.m_Color[0][0]);}
    glDrawArrays(GL_TRIANGLES,first,n);triangles+=n/3;
}
static GLenum canvasBlend(int x){switch(x){case 1:return GL_ZERO;case 2:return GL_ONE;case 3:return GL_SRC_COLOR;
    case 4:return GL_ONE_MINUS_SRC_COLOR;case 6:return GL_ONE_MINUS_SRC_ALPHA;default:return GL_SRC_ALPHA;}}
void LTMetal_DrawCanvas(const float* m,unsigned t,const LTMetalCanvasVert* v,int n,const LTMetalCanvasState& s){
    if(!drawing||!m||!v||n<3)return;
    glUseProgram(canvas.id);canvas.mat(m);canvas.i("baseTex",0);canvas.i("colorOp",s.m_nColorOp);canvas.i("alphaOp",s.m_nAlphaOp);
    glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);glDepthFunc(s.m_bZRead?GL_LESS:GL_ALWAYS);glDepthMask(s.m_bZWrite);
    if(s.m_bBlend){glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFuncSeparate(canvasBlend(s.m_nSrc),canvasBlend(s.m_nDst),GL_ZERO,GL_ONE);}
    else glDisable(GL_BLEND);
    bindTex(0,validTex(t)?t:white,s.m_bClamp?sClamp:sCanvas);
    upload(v,(size_t)n*sizeof(*v));glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,stream);
    attr(0,3,sizeof(*v),offsetof(LTMetalCanvasVert,m_Pos));attr(1,2,sizeof(*v),offsetof(LTMetalCanvasVert,m_UV));
    attr(2,4,sizeof(*v),offsetof(LTMetalCanvasVert,m_RGBA));glDisableVertexAttribArray(3);glDisableVertexAttribArray(4);
    glDrawArrays(GL_TRIANGLES,0,n);triangles+=n/3;
}
bool LTMetal_CompAttach(){return ready&&SDL_GL_GetCurrentWindow();}
bool LTMetal_CompOutputSize(int* w,int* h){return ready&&LTGLES_OutputSize(w,h);}
bool LTMetal_BeginScene(int ow,int oh,int vx,int vy,int vw,int vh,bool clear){
    if(!ready||ow<=0||oh<=0||vw<=0||vh<=0)return false;
    float k=1.0f;
    if(const char* p=getenv("LT_GPU_SCALE")){float v=(float)atof(p);if(std::isfinite(v)&&v>=0.25f&&v<=1.0f)k=v;}
    int cap=getenv("LT_GPU_MAX_HEIGHT")?atoi(getenv("LT_GPU_MAX_HEIGHT")):1080;
    if(cap>0&&oh*k>cap)k=(float)cap/oh;
    const int w=std::max(1,(int)lround(ow*k)),h=std::max(1,(int)lround(oh*k));
    bool changed=scene.w!=w||scene.h!=h;
    if(!scene.ensure(w,h,true,sceneSamples))return false;
    if(changed){printf("[GLES] 3D framebuffer %dx%d -> display %dx%d\n",w,h,ow,oh);fflush(stdout);}
    const int x0=std::clamp((int)lround((double)vx*w/ow),0,w);
    const int y0=std::clamp((int)lround((double)vy*h/oh),0,h);
    const int x1=std::clamp((int)lround(((double)vx+vw)*w/ow),0,w);
    const int y1=std::clamp((int)lround(((double)vy+vh)*h/oh),0,h);
    if(x1<=x0||y1<=y0)return false;
    begin(Scene);bindTarget(scene,{x0,y0,x1-x0,y1-y0},clear||changed,true);return true;
}
void LTMetal_SceneLightScale(const float* s,const float* a){
    if(!drawing||frame!=Scene||!s||!a)return;
    if(fabsf(s[0]-1)<0.001f&&fabsf(s[1]-1)<0.001f&&fabsf(s[2]-1)<0.001f&&a[0]<0.001f&&a[1]<0.001f&&a[2]<0.001f)return;
    glUseProgram(scaleProgram.id);scaleProgram.f3("lightAdd",a);
    glDisable(GL_CULL_FACE);glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);glBlendColor(s[0],s[1],s[2],1.0f);
    glBlendFuncSeparate(GL_ONE,GL_CONSTANT_COLOR,GL_ZERO,GL_ONE);fullTriangle();
}
void LTMetal_EndScene(){if(target)target->resolve();drawing=false;frame=None;target=nullptr;glBindFramebuffer(GL_FRAMEBUFFER,0);}
bool LTMetal_Composite(const unsigned char* a,const unsigned char* g,int lw,int lh,const LTCompMap& map,
                      int ow,int oh,bool present,unsigned char* out){
    if(!ready||ow<=0||oh<=0||map.m_DstW<=0||map.m_DstH<=0||!layers(a,g,lw,lh))return false;
    if(!present&&!readback.ensure(ow,oh,false))return false;
    prepComposite(ow,oh,present?0:readback.fbo);
    glUseProgram(comp.id);
    comp.i("sceneTex",0);comp.i("layerB",1);comp.i("layerG",2);
    comp.i("sceneMode",scene.tex?(map.m_bScene?1:map.m_bMenuScene?2:0):0);
    comp.f4("dst",map.m_DstX,map.m_DstY,map.m_DstW,map.m_DstH);
    comp.f4("src",map.m_SrcX,map.m_SrcY,map.m_SrcW,map.m_SrcH);
    comp.f2("layerSize",lw,lh);comp.f2("outSize",ow,oh);
    bindTex(0,scene.tex?scene.tex:black,sClamp);bindTex(1,layer[0],sClamp);bindTex(2,layer[1],sClamp);
    fullTriangle();
    if(!checkGL("composite draw"))return false;
    if(present){swap();return true;}
    return !out||read(readback,out,ow,oh);
}
void LTGLES_PresentRGBA(const unsigned char* rgba,int w,int h,int x,int y,int dw,int dh){
    int ow,oh;if(!ready||!LTGLES_OutputSize(&ow,&oh))return;
    if(walkPending){
        prepComposite(ow,oh,0);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,walk.readFbo());
        glBlitFramebuffer(0,0,walk.w,walk.h,x,oh-y-dh,x+dw,oh-y,GL_COLOR_BUFFER_BIT,GL_LINEAR);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,0);walkPending=false;swap();return;
    }
    LTCompMap map{};map.m_DstX=x;map.m_DstY=y;map.m_DstW=dw;map.m_DstH=dh;
    map.m_SrcW=w;map.m_SrcH=h;LTMetal_Composite(rgba,rgba,w,h,map,ow,oh,true,nullptr);
}
void LTMetal_CompFrameEnd() {}
void LTMetal_CompShutdown() {} // SDL owns the current context until LTWindow_Close.
bool LTMetal_TakeGpuTime(double*,int*,int*) {return false;}
unsigned LTMetal_FrameTriangles(){return triangles;}
