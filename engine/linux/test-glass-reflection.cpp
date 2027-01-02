#include "../world/ltglassreflection.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main(int argc,char** argv)
{
    using namespace LTGlass;
    if (argc==2)
    {
        assert(Enabled()==(std::string(argv[1])=="on"));
        puts("PASS: glass reflection runtime enable setting");
        return 0;
    }
    assert(IsGlass("Tex/Glass/Gl03/Gl0130.dtx"));
    assert(IsGlass("TEX\\GLASS\\Gl03\\GL0130.DTX"));
    assert(!IsGlass("Tex/Invisible.dtx") && !IsGlass("Tex/Nothing.dtx"));
    assert(!IsGlass("Tex/Water/Wa01/Wa0005.dtx"));
    assert(!IsGlass("Tex/Glass/alias.spr") && !IsGlass("Tex/Glassware/file.dtx"));
    assert(Strength(nullptr)==.25f && Strength("")==.25f);
    assert(Strength("bad")==.25f && Strength("nan")==.25f && Strength("inf")==.25f);
    assert(Strength("0.18")==.18f && Strength("0.30")==.30f);
    assert(Strength("0")==0 && Strength("1")==.5f && Strength("-1")==0);

    unsigned char rgba[]={230,40,20,0};
    LT3DTexture env,glass;
    env.m_pRGBA=rgba; env.m_Width=env.m_Height=1;
    env.m_bFullyTransparent=true; env.m_bAlphaTest=true;
    glass.m_bBlend=true; glass.m_bFullyTransparent=true;
    assert(Eligible("Tex/Glass/pane.dtx",&glass,&env));
    assert(!Eligible("Tex/Glass/pane.dtx",&glass,nullptr));
    assert(!Eligible("Tex/Water/pane.dtx",&glass,&env));
    glass.m_nBlendOp=1;
    assert(!Eligible("Tex/Glass/pane.dtx",&glass,&env));
    glass.m_nBlendOp=0; glass.m_bBlend=false;
    assert(!Eligible("Tex/Glass/pane.dtx",&glass,&env));
    glass.m_bBlend=true;

    const auto overlay=Overlay(env,Strength(nullptr),1);
    assert(overlay.m_fConstAlpha==.25f);
    assert(overlay.m_bBlend && !overlay.m_bAlphaTest && !overlay.m_bTexAlpha);
    assert(!overlay.m_bFullyTransparent && overlay.m_nBlendOp==0);
    assert(overlay.m_pRGBA==env.m_pRGBA && overlay.m_pPixelOwner==&env);
    assert(Overlay(env,.2f,.5f).m_fConstAlpha==.1f);
    assert(Overlay(env,.2f,0).m_fConstAlpha==0);
    assert(env.m_bAlphaTest && env.m_bFullyTransparent); // source unchanged

    // Real software rasterizer: default 25% reflective colour over a background,
    // with an opaque obstruction in half the image. No depth write.
    constexpr int n=64;
    std::vector<unsigned char> img(n*n*4);
    std::vector<float> depth(n*n);
    for (int y=0;y<n;++y) for (int x=0;x<n;++x)
    {
        const int i=y*n+x;
        img[i*4]=30; img[i*4+1]=130; img[i*4+2]=230; img[i*4+3]=255;
        depth[i]=x<n/2?2.0f:.5f;
    }
    const auto before=depth;
    LT3DTarget t;
    t.m_pRGBA=img.data(); t.m_pDepth=depth.data(); t.m_Width=t.m_Height=n;
    auto vertex=[](float x,float y) {
        LT3DVert v{};
        v.m_Clip[0]=x;v.m_Clip[1]=y;v.m_Clip[2]=.5f;v.m_Clip[3]=1;
        v.m_R=v.m_G=v.m_B=1;
        return v;
    };
    auto a=vertex(-1,-1),b=vertex(1,-1),c=vertex(1,1),d=vertex(-1,1);
    LT3D::DrawTriangle(t,&overlay,a,b,c,false);
    LT3D::DrawTriangle(t,&overlay,a,c,d,false);
    for (int y=0;y<n;++y) for (int x=0;x<n;++x)
    {
        const int i=y*n+x;
        const int expected[3]={x<n/2?30:80,x<n/2?130:108,x<n/2?230:178};
        for (int k=0;k<3;++k) assert(std::abs(int(img[i*4+k])-expected[k])<=1);
    }
    assert(depth==before);
    puts("PASS: glass material scope, authored link requirement, alpha fade, immutable map, real source-over rasterization and depth preservation");
}
