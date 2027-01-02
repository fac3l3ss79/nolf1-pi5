#include "../world/ltwaterpolygrid.h"
#include "../render/lt3d.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace LTWater;
    static_assert(kGain==1.90f && kCoverageFloor==.55f && kRepeat==3.0f && kMotion==1.0f);
    assert(!LTHaze::TrainingWaterGrid("Worlds/t05s01","Tex/Water/Wa01/Wa0010.dtx",0));
    assert(!LTHaze::TrainingWaterGrid("Worlds/t05s01","Spr/Spr0031.spr.extra",0));
    assert(LTHaze::TrainingWaterGrid("WORLDS\\T05S01","SPR\\SPR0031.SPR",0));
    assert(!LTHaze::RoomGrid("Worlds/t05s01","Spr/Spr0031.spr",0));
    const unsigned char loggedRange[]={0,0,0,84, 0,0,0,186};
    const auto loggedCoverage=Coverage(loggedRange,2,1,kCoverageFloor);
    assert(loggedCoverage[3]==178 && loggedCoverage[7]==224);
    assert(std::lround(255*Alpha(.4f,kGain))==194);
    assert(LTHaze::TrainingWaterGrid("Worlds/t05s01","SPR/SPr0031.spr",0));
    assert(!LTHaze::TrainingWaterGrid("Worlds/t05s01","Spr/Spr0033.spr",0));
    assert(!LTHaze::TrainingWaterGrid("Worlds/t05s02","Spr/Spr0031.spr",0));
    assert(!LTHaze::TrainingWaterGrid("Worlds/t05s01","Spr/Spr0031.spr",1));
    assert(LTHaze::RoomGrid("Worlds/t05s01","Spr/Spr0033.spr",0));
    assert(Alpha(0,kGain)==0 && Alpha(1,kGain)==.85f);
    assert(std::fabs(Alpha(.4f,kGain)-.76f)<1e-6f);
    const unsigned char pix[]={20,80,150,0, 40,100,170,128, 80,130,200,255, 40,100,170,64};
    const auto remap=Coverage(pix,2,2,kCoverageFloor);
    assert(remap.size()==sizeof(pix));
    for (size_t q=0;q<remap.size();++q)
        if (q%4!=3) assert(remap[q]==pix[q]);
    assert(remap[3]==140 && remap[7]==198 && remap[11]==255);
    assert(pix[3]==0 && pix[7]==128);
    assert(Coverage(pix,2,2,0)==std::vector<unsigned char>(pix,pix+sizeof(pix)));
    assert(Coverage(nullptr,2,2,kCoverageFloor).empty());
    const auto a=Coordinates(1,1,1,1,1600,672,256,256,0,kRepeat,kMotion);
    const auto b=Coordinates(1,1,1,1,1600,672,256,256,2,kRepeat,kMotion);
    const auto frozen=Coordinates(1,1,1,1,1600,672,256,256,2,kRepeat,0);
    assert(a.repeatU==3 && std::fabs(a.repeatV-1.26f)<1e-5f);
    assert(std::fabs(b.u0-.11f)<1e-5f && std::fabs(b.v0-.934f)<1e-5f);
    assert(frozen.u0==a.u0 && frozen.v0==a.v0);
    assert(a.repeatU==b.repeatU && a.repeatV==b.repeatV);
    float du,dv,du2,dv2;
    Warp(.25f,.5f,3,0,du,dv);
    assert(du==0 && dv==0);
    Warp(.25f,.5f,3,kMotion,du,dv);
    Warp(.25f,.5f,6,kMotion,du2,dv2);
    assert(std::fabs(du)<=.04201f && std::fabs(dv)<=.03501f);
    assert(std::fabs(du-du2)+std::fabs(dv-dv2)>.001f);

    // Check an ordinary source-over sheet, both windings, no haze edge
    // fade, and the original depth test without a depth write.
    constexpr int n=32;
    std::vector<unsigned char> image(n*n*4);
    std::vector<float> depth(n*n);
    const unsigned char rgba[]={60,120,200,128};
    const auto covered=Coverage(rgba,1,1,kCoverageFloor);
    LT3DTexture tex;
    tex.m_pRGBA=covered.data();tex.m_Width=tex.m_Height=1;
    tex.m_bBlend=true;tex.m_bTexAlpha=true;tex.m_fConstAlpha=Alpha(.4f,kGain);
    LT3DTarget target;
    target.m_pRGBA=image.data();target.m_pDepth=depth.data();
    target.m_Width=target.m_Height=n;
    auto vertex=[](float u,float v) {
        LT3DVert p{};
        p.m_Clip[0]=2*u-1;p.m_Clip[1]=2*v-1;p.m_Clip[2]=.5f;p.m_Clip[3]=1;
        p.m_R=p.m_G=p.m_B=1;
        p.m_LU=p.m_LV=-1;
        return p;
    };
    const auto va=vertex(0,0),vb=vertex(1,0),vc=vertex(1,1),vd=vertex(0,1);
    for (bool reverse : {false,true})
    {
        LT3D::ClearColor(target,0x646464);
        std::fill(depth.begin(),depth.end(),.5f);
        depth[0]=2; // opaque geometry in front of the sheet
        if (reverse) {
            LT3D::DrawTriangle(target,&tex,vc,vb,va,false);
            LT3D::DrawTriangle(target,&tex,vd,vc,va,false);
        } else {
            LT3D::DrawTriangle(target,&tex,va,vb,vc,false);
            LT3D::DrawTriangle(target,&tex,va,vc,vd,false);
        }
        const float alpha=tex.m_fConstAlpha*covered[3]/255.0f;
        for (int q=0;q<n*n;++q)
        {
            assert(depth[q]==(q==0?2.0f:.5f));
            for (int c=0;c<3;++c) {
                const float expected=q==0?100:100*(1-alpha)+rgba[c]*alpha;
                assert(std::fabs(image[q*4+c]-expected)<=1.2f);
            }
        }
    }
    puts("PASS: water-only selection, preserved source RGB/alpha variation, animated UVs, both CPU windings, source-over and depth");
}
