// c++ -std=c++17 -O2 -Iengine/render -Iengine/world \
//   engine/linux/test-light-calibration.cpp engine/render/lt3d.cpp -o /tmp/lightcal
#include "../render/ltlightcalibration.h"
#include "../world/ltmodellightfill.h"
#include "../render/lt3d.h"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace LTLightCalibration;
static bool near(float a, float b) { return std::fabs(a-b)<1e-5f; }

int main(int argc, char** argv)
{
    if (argc > 1) assert(Enabled() == (argv[1][0] == '1'));
    if (argc > 2) assert(near(HighlightInvCap(), std::strtof(argv[2], nullptr)));
    bool valid = false;
    assert(ParseHighlightCap(nullptr,&valid)==1 && valid);
    assert(ParseHighlightCap("0",&valid)==0 && valid);
    assert(ParseHighlightCap("2",&valid)==2 && valid);
    assert(ParseHighlightCap("1.5",&valid)==1.5f && valid);
    for (auto s: {"", "garbage", "nan", "inf", "0.5", "2.1", "1x"})
        assert(ParseHighlightCap(s,&valid)==1 && !valid);
    float v=.5f;
    assert(ReadFloat(" 1.25  ",v) && v==1.25f);
    assert(!ReadFloat("nan",v) && v==1.25f);
    assert(!ReadFloat("1oops",v) && v==1.25f);
    float add[3]={50,50,50};
    assert(ReadRGB("30 40 60",add) && add[0]==30 && add[1]==40 && add[2]==60);
    for (auto s: {"10 20 nan", "1 2", "1-2 3", "1 2 3 4", "1 2 3x"})
        assert(!ReadRGB(s,add) && add[0]==30 && add[1]==40 && add[2]==60);

    const float bright[3]={.9f,.45f,.2f}, dark[3]={.25f,.2f,.1f};
    const float zero[3]={0,0,0}, lit[3]={.7f,.5f,.3f};
    float fill[3];
    assert(near(EffectiveBakedScale(bright,2,1),1/.9f));
    assert(near(EffectiveBakedScale(bright,2,0),2));
    assert(near(EffectiveBakedScale(bright,2,.5f),2));
    assert(near(EffectiveBakedScale(dark,2,1),2));
    LTModelLightFill::FillDeficit(zero,bright,2,.8f,fill);
    assert(near(fill[0],.8f) && near(fill[1],.72f) && near(fill[2],.32f));
    LTModelLightFill::FillDeficit(zero,bright,2,.8f,fill,1);
    assert(near(fill[0],.8f) && near(fill[1],.4f) && near(fill[2],.8f*.2f/.9f));
    LTModelLightFill::FillDeficit(zero,bright,2,.8f,fill,.5f);
    assert(near(fill[0],.8f) && near(fill[1],.4f));
    LTModelLightFill::FillDeficit(lit,bright,2,.8f,fill,1);
    assert(near(fill[0],.1f) && fill[1]==0 && fill[2]==0);
    LTModelLightFill::FillDeficit(zero,dark,2,.8f,fill,1);
    assert(near(fill[0],.4f) && near(fill[1],.32f) && near(fill[2],.16f));

    // Real CPU rasterizer: constant textured triangle with a one-texel
    // lightmap. Verify cap before albedo and unchanged uncapped path.
    const int n=32;
    std::vector<unsigned char> image(n*n*4);
    unsigned char albedo[]={128,128,128,255}, lm[]={230,115,51,255};
    LT3DTexture tex, lightmap;
    tex.m_pRGBA=albedo; tex.m_Width=tex.m_Height=1;
    lightmap.m_pRGBA=lm; lightmap.m_Width=lightmap.m_Height=1;
    LT3DTarget target;
    target.m_pRGBA=image.data(); target.m_Width=target.m_Height=n;
    target.m_pLightMap=&lightmap; target.m_fLightMapScale=2;
    auto vertex=[](float x,float y) {
        LT3DVert v{}; v.m_Clip[0]=x; v.m_Clip[1]=y;
        v.m_Clip[2]=.5f; v.m_Clip[3]=1;
        v.m_R=v.m_G=v.m_B=1; v.m_U=v.m_V=v.m_LU=v.m_LV=.5f;
        return v;
    };
    assert(LT3D::DrawTriangle(target,&tex,vertex(-.9f,-.9f),
        vertex(.9f,-.9f),vertex(0,.9f),false)>0);
    const auto* pixel=&image[(n/2*n+n/2)*4];
    // Independent expected shader equation, including final framebuffer clamp.
    const float peak=230.f/255.f*2;
    const float denom=Enabled()?std::max(1.f,peak*HighlightInvCap()):1.f;
    for (int k=0;k<3;++k)
    {
        const float expected=std::min(255.f,128.f*lm[k]/255.f*2/denom);
        assert(std::fabs(pixel[k]-expected)<2.f);
    }
    std::printf("PASS: lighting calibration, legacy/capped CPU world and model fill; pixel %u %u %u\n",
               pixel[0],pixel[1],pixel[2]);
}
