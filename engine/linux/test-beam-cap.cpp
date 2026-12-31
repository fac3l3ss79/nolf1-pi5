#include "lt3d.h"
#include "ltbeamshaft.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include <limits>

// Test the actual software canvas path, not only the falloff formula.
// Use projected coordinates with a large depth ratio as in the game.
static LT3DCanvasVert vertex(float x,float y,float w,float t,float side,float clipZ)
{
    LT3DCanvasVert v{};
    v.m_Clip[0]=x*w; v.m_Clip[1]=y*w;
    v.m_Clip[2]=clipZ*w; v.m_Clip[3]=w;
    v.m_U=.30f*w; v.m_V=side*v.m_U;
    v.m_RGBA[0]=v.m_RGBA[1]=v.m_RGBA[2]=.25f;
    v.m_RGBA[3]=t;
    return v;
}

int main(int argc,char** argv)
{
    using namespace LTBeamShaft;
    if(argc>1) assert(SoftCapEnabled()==(argv[1][0]=='1'));
    if(argc>2) assert(NPCSoftCapEnabled()==(argv[2][0]=='1'));
    assert(CapWeight(0.f)==1.f && CapWeight(.64f)==1.f);
    assert(CapWeight(1.f)==0.f && CapWeight(1.1f)==0.f);
    assert(CapWeight(std::numeric_limits<float>::quiet_NaN())==0.f);
    assert(std::fabs(CapWeight(.825f)-.5f)<.00001f);
    assert(CapWeight(.999f)<.00003f);
    float prev=1.f;
    for(int i=0;i<=1000;++i)
    {
        const float q=CapWeight(i/1000.f);
        assert(q<=prev+1e-6f && q>=0.f);
        prev=q;
    }

    constexpr int n=257;
    // Sample just off the shared triangle edge to isolate the shading profile.
    constexpr int sampleX=n/2+1;
    const float r=(2.f*(sampleX+.5f)/n-1.f)/.30f;
    std::vector<unsigned char> rgba(n*n*4);
    std::vector<float> depth(n*n,0.f);
    LT3DTarget target;
    target.m_Width=target.m_Height=n;
    target.m_pRGBA=rgba.data(); target.m_pDepth=depth.data();
    LT3DCanvasState state;
    state.m_bBlend=true;state.m_nSrc=2;state.m_nDst=2;
    state.m_bZRead=true;state.m_bZWrite=false;
    // Aligned NPC spotlight's two axial planes: preserve the hit and
    // old central profile, eliminate the discontinuity at either end.
    const float from[3]={0,0,0}, hit[3]={0,0,100};
    auto legacy=LTMakeFlashFootprint(from,hit,10,60,2);
    auto npc=legacy; npc.softAxial=true;
    const auto sample=[](const LTFlashFootprint& f,float t,float lateral) {
        return LTFlashFootprintWeight(f,lateral,0.f,t-f.range+f.setback);
    };
    assert(sample(legacy,0.001f,0.f)>.99f);
    assert(sample(npc,0.001f,0.f)<.00001f);
    assert(sample(legacy,129.999f,0.f)>.99f);
    assert(sample(npc,129.999f,0.f)<.00001f);
    assert(sample(npc,130.f,0.f)==0.f && sample(npc,130.001f,0.f)==0.f);
    assert(sample(npc,0.f,0.f)==0.f);
    for(float t : {5.f,50.f,100.f,115.f})
        for(float r : {0.f,1.f,10.f,20.f})
            assert(sample(npc,t,r)==sample(legacy,t,r));
    assert(std::fabs(sample(npc,123.25f,0.f)-.5f)<.00001f);
    assert(LTFlashFootprintWeight(LTFlashFootprint{},0,0,0)==1.f);

    for(float farW : {12.f,177.5f,689.2f,1500.f})
    {
        for(int op : {kLTFlashGradientColorOp,ColorOp,SoftCapColorOp,NPCSoftCapColorOp})
        {
            for(bool clip : {false,true})
            {
                if(clip && !IsSoftCapOp(op)) continue;
                std::fill(rgba.begin(),rgba.end(),0);
                std::fill(depth.begin(),depth.end(),0.f);
                // One occluding internal row, never overwritten by the shaft.
                for(int x=0;x<n;++x) depth[150*n+x]=1.f;
                const auto a=vertex(-.30f,-.8f,12.f,0.f,-1.f,clip?-2.f:.5f);
                const auto b=vertex( .30f,-.8f,12.f,0.f, 1.f,clip?-2.f:.5f);
                const auto c=vertex( .30f, .8f,farW,1.f,1.f,.5f);
                const auto d=vertex(-.30f, .8f,farW,1.f,-1.f,.5f);
                state.m_nColorOp=op;
                assert(LT3D::DrawCanvasTriangle(target,state,a,b,c)>0);
                assert(LT3D::DrawCanvasTriangle(target,state,a,c,d)>0);
                for(int y=0;y<n;++y)
                {
                    const float projected=2.f*(y+.5f)/n-1.f;
                    const float t=(projected+.8f)/1.6f;
                    if(t<0.f || t>1.f) continue;
                    // If near vertices were clipped, test only pixels on
                    // the visible side of the generated clip boundary.
                    // World interpolation at clip: near distance = -12,
                    // far distance = 1.5*farW. Screen fraction is w_far*t_world/w_clip.
                    const float tw=12.f/(12.f+1.5f*farW);
                    const float ts=farW*tw/(12.f*(1.f-tw)+farW*tw);
                    if(clip && t<ts+.01f) continue;
                    const float expected=y==150 ? 0.f :
                        255.f*.25f*(op==kLTFlashGradientColorOp || op==NPCSoftCapColorOp ?
                            LTFlashGradientWeight(1.f,r) : Weight(1.f,r))*
                        (IsSoftCapOp(op) ? CapWeight(t) : 1.f);
                    const int observed=rgba[(y*n+sampleX)*4];
                    if(std::fabs(observed-expected)>1.05f) { fprintf(stderr,"w=%g op=%d clip=%d y=%d t=%g got=%d want=%g\n",farW,op,(int)clip,y,t,observed,expected); assert(false); }
                    assert(depth[y*n+n/2]==(y==150?1.f:0.f));
                }
                // Outside the volume, no additive RGB or depth writes.
                assert(rgba[(255*n+sampleX)*4]==0);
            }
        }
    }
    puts("PASS: screen-space end feather, real CPU canvas, near clipping, depth, NPC footprint and old profiles");
}
