#include "../world/lthazecalibration.h"
#include "../render/lt3d.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace LTHaze;
    assert(Selectors(nullptr).empty());
    assert(!Matches(Selectors(" , "), "SFX\\Smoke\\gray.dtx"));
    const auto list=Selectors(" smoke , Tex/glow/roomfog.dtx ");
    assert(Matches(list,"SFX\\SMOKE\\gray.dtx"));
    assert(Matches(list,"TEX\\GLOW\\ROOMFOG.DTX"));
    assert(!Matches(list,"SFX\\Flares\\spark.dtx"));
    assert(Setting("bad",.65f,0,1)==.65f);
    assert(Setting("nan",.65f,0,1)==.65f);
    assert(Setting("3",.65f,0,1)==1.0f);
    assert(SafeLevel(6,256,256)==5);
    assert(SafeLevel(6,128,128)==4);
    assert(SafeLevel(6,32,32)==2);
    assert(SafeLevel(6,16,128)==1);
    assert(SafeLevel(6,8,8)==0);
    assert(SafeLevel(0,256,256)==0);
    assert(Matches(Selectors("Spr0031.spr"),"spr\\spr0031.spr"));
    assert(!Matches(Selectors("Spr0031.spr"),"Spr\\Spr0033.spr"));
    std::vector<unsigned char> flat(8*8*4);
    for (size_t j=0;j<flat.size();j+=4)
    { flat[j]=100; flat[j+1]=160; flat[j+2]=230; flat[j+3]=120; }
    assert(Filter(flat.data(),8,8,0,1)==flat);
    auto softened=Filter(flat.data(),8,8,3,.5f);
    assert(softened.size()==flat.size());
    for (size_t j=0;j<flat.size();j+=4)
    { assert(softened[j]==100 && softened[j+1]==160 && softened[j+2]==230); assert(softened[j+3]==60); }

    // Half-transparent checkerboard: hide the high-frequency variation
    // without injecting colours from zero-alpha pixels or adding coverage.
    std::vector<unsigned char> checker(8*8*4);
    for (size_t j=0;j<checker.size();j+=4)
    {
        if ((j/4)%2) { checker[j]=250; checker[j+1]=70; checker[j+2]=0; checker[j+3]=200; }
        else { checker[j]=0; checker[j+1]=0; checker[j+2]=255; checker[j+3]=0; }
    }
    softened=Filter(checker.data(),8,8,2,.65f);
    for (size_t j=0;j<softened.size();j+=4)
    { assert(softened[j]==250 && softened[j+1]==70 && softened[j+2]==0); assert(softened[j+3]==65); }
    auto hidden=Filter(checker.data(),8,8,2,0);
    for (size_t j=3;j<hidden.size();j+=4) assert(hidden[j]==0);
    // Odd dimensions and a tiny mip must not read beyond the source.
    std::vector<unsigned char> small(3*5*4,170);
    assert(Filter(small.data(),3,5,4,1)==small);
    assert(Filter(small.data(),1,1,4,1).size()==4);
    assert(Filter(nullptr,3,5,4,1).empty());
    // Final defaults are enabled even without launcher variables.
    assert(DefaultRoomOn(nullptr) && DefaultRoomOn("") && DefaultRoomOn("1"));
    assert(!DefaultRoomOn("0") && DefaultRoomOn("invalid"));
    assert(RoomContrast(nullptr)==1.80f && RoomContrast("")==1.80f);
    assert(RoomContrast("invalid")==1.80f && RoomContrast("nan")==1.80f);
    assert(RoomContrast("2.20")==2.20f && RoomContrast("4")==3.0f);
    assert(RoomContrast("-1")==0.0f);
    assert(TrainingWaterGrid("Worlds/t05s01","SPR/SPr0031.spr",0));
    assert(!TrainingWaterGrid("Worlds/t05s01","Spr/Spr0033.spr",0));
    assert(!RoomGrid("Worlds/t05s01","SPR/SPr0031.spr",0));
    assert(RoomGrid("Worlds/t05s01","Spr/Spr0033.spr",0));
    assert(RoomGrid("Worlds\\t05s01","Spr\\Spr0033.spr",0));
    assert(!RoomGrid("Worlds/t05s02","Spr/Spr0033.spr",0));
    assert(!RoomGrid("Worlds/t05s01","Tex/Water/Wa01/Wa0010.dtx",0));
    assert(!RoomGrid("Worlds/t05s01","Spr/Spr0033.spr",1));
    assert(!HasRoomUV(-1,-1) && !HasRoomUV(.5f,.5f) && HasRoomUV(-2,-3));
    assert(RoomEdge(0,.5f)==0 && RoomEdge(1,.5f)==0 && RoomEdge(.5f,.5f)==1);
    assert(std::fabs(RoomEdge(.09f,.5f)-.5f)<1e-5f);

    // Non-identical coarse texels must interpolate through the wrap seam.
    // The old clamp leaves the 0/1 seam as an abrupt 200-alpha change.
    std::vector<unsigned char> stripes(64*32*4,160);
    for (int y=0;y<32;++y) for (int x=0;x<64;++x)
        stripes[(y*64+x)*4+3]=x<32?30:230;
    const auto clamp=Filter(stripes.data(),64,32,4,1);
    const auto wrap=Filter(stripes.data(),64,32,4,1,true);
    assert(std::abs(int(clamp[3])-int(clamp[(63*4)+3]))==200);
    assert(std::abs(int(wrap[3])-int(wrap[(63*4)+3]))<=13);
    assert(wrap==Filter(stripes.data(),64,32,4,1,true));
    assert(Filter(small.data(),3,5,4,1,true)==small);

    // S4: keep other room grids and ordinary textures on their old path.
    assert(DynamicRoomSource("Spr/Spr0033.spr"));
    assert(!DynamicRoomSource("Spr/Spr0031.spr"));
    assert(!DynamicRoomSource("Tex/Water/Wa01/Wa0005.dtx"));
    // Authored 10 is a stationary offset in S3, while the S4 rate
    // produces 10 texels per game-clock second for the indoor grid.
    assert(RoomPan(10,0,256,1)==0);
    assert(std::fabs(RoomPan(10,2,256,1)-20.0f/256)<1e-6f);
    assert(std::fabs(RoomPan(-10,2,256,1)+20.0f/256)<1e-6f);
    assert(RoomPan(10,40,256,0)==0);
    assert(RoomPan(10,128,256,1)==0);
    // S4b: reverse the signed displacement (both axes), not the start
    // phase, authored repeat, rate magnitude, or warp amplitude.
    assert(RoomDirection(nullptr)==-1 && RoomDirection("-1")==-1);
    assert(RoomDirection("1")==1 && RoomDirection("invalid")==-1);
    assert(std::fabs(RoomPan(10,2,256,float(RoomDirection(nullptr)))-(1.0f-20.0f/256))<1e-6f);
    assert(std::fabs(RoomPan(.5f,10,256,-1)+RoomPan(.5f,10,256,1)-1.0f)<1e-6f);
    assert(RoomPan(10,128,256,-1)==0);

    float wu,wv,wu2,wv2;
    RoomWarp(.5f,.5f,3,0,wu,wv);
    assert(wu==0 && wv==0);
    RoomWarp(.5f,.5f,3,1,wu,wv);
    RoomWarp(.5f,.5f,9,1,wu2,wv2);
    assert(std::fabs(wu)<=.03501f && std::fabs(wv)<=.02501f);
    assert(std::fabs(wu-wu2)+std::fabs(wv-wv2)>.001f);

    // Repeating synthetic smoke coverage with detail erased by S3.
    // S4 must restore density variation, keep the mean approximately
    // unchanged and retain the circularly interpolated edge.
    std::vector<unsigned char> patches(64*64*4,180);
    for (int y=0;y<64;++y) for (int x=0;x<64;++x)
        patches[(y*64+x)*4+3]=((x/8+y/8)%2)?180:60;
    const auto smooth=Filter(patches.data(),64,64,5,.65f,true);
    const auto clouds=RoomFilter(patches.data(),64,64,5,2,.65f,1.35f,.65f);
    assert(RoomFilter(patches.data(),64,64,5,2,0,1,.65f)==smooth);
    auto stats=[](const std::vector<unsigned char>& pix) {
        double sum=0,sq=0;
        for (size_t q=3;q<pix.size();q+=4)
        { sum+=pix[q]; sq+=pix[q]*pix[q]; }
        const double mean=sum/(pix.size()/4);
        return std::pair<double,double>(mean,sq/(pix.size()/4)-mean*mean);
    };
    const auto oldStats=stats(smooth),newStats=stats(clouds);
    assert(std::fabs(oldStats.first-newStats.first)<1.0);
    assert(newStats.second>oldStats.second+100);
    // The new contrast raises peak density and lowers the thin patches
    // without materially increasing the average alpha.
    const auto dense=RoomFilter(patches.data(),64,64,5,2,.65f,2.20f,.65f);
    const auto denseStats=stats(dense);
    assert(std::fabs(denseStats.first-newStats.first)<1.0);
    assert(denseStats.second>newStats.second*1.7);
    auto maxAlpha=[](const std::vector<unsigned char>& pix) {
        unsigned peak=0;
        for (size_t q=3;q<pix.size();q+=4) peak=std::max(peak,unsigned(pix[q]));
        return peak;
    };
    assert(maxAlpha(dense)>maxAlpha(clouds));

    const auto calibrated=RoomFilter(patches.data(),64,64,5,2,.65f,RoomContrast(nullptr),.65f);
    assert(calibrated==RoomFilter(patches.data(),64,64,5,2,.65f,RoomContrast("1.80"),.65f));
    const auto calibratedStats=stats(calibrated);
    assert(std::fabs(calibratedStats.first-newStats.first)<1.0);
    assert(calibratedStats.second>newStats.second && calibratedStats.second<denseStats.second);
    assert(maxAlpha(calibrated)>maxAlpha(clouds) && maxAlpha(calibrated)<maxAlpha(dense));

    const auto wrapped=RoomFilter(stripes.data(),64,32,4,3,.65f,1.35f,1);
    assert(std::abs(int(wrapped[3])-int(wrapped[63*4+3]))<=35);
    const auto zero=RoomFilter(checker.data(),8,8,2,1,.65f,2.20f,0);
    for (size_t q=3;q<zero.size();q+=4) assert(zero[q]==0);

    // Exercise actual software blending on a two-triangle grid. A second
    // render with ordinary (-1,-1) LM coords must not have the edge fade.
    const int n=100;
    std::vector<unsigned char> image(n*n*4,0);
    unsigned char rgba[]={255,255,255,255};
    LT3DTexture tex;
    tex.m_pRGBA=rgba; tex.m_Width=tex.m_Height=1;
    tex.m_bBlend=true; tex.m_bTexAlpha=true; tex.m_fConstAlpha=.8f;
    LT3DTarget target;
    target.m_pRGBA=image.data(); target.m_Width=target.m_Height=n;
    auto vertex=[](float u,float v,bool room) {
        LT3DVert p{};
        p.m_Clip[0]=2*u-1; p.m_Clip[1]=2*v-1; p.m_Clip[2]=.5f; p.m_Clip[3]=1;
        p.m_R=p.m_G=p.m_B=1;
        p.m_LU=room?kRoomUVBase-u:-1;
        p.m_LV=room?kRoomUVBase-v:-1;
        return p;
    };
    for (const char* source : {"Spr/Spr0031.spr","Spr/Spr0033.spr"})
    {
        const bool room=RoomGrid("Worlds/t05s01",source,0);
        assert(room==DynamicRoomSource(source));
        std::fill(image.begin(),image.end(),0);
        const auto a=vertex(0,0,room),b=vertex(1,0,room),
                   c=vertex(1,1,room),d=vertex(0,1,room);
        LT3D::DrawTriangle(target,&tex,a,b,c,false);
        LT3D::DrawTriangle(target,&tex,a,c,d,false);
        for (int y=0;y<n;++y) for (int x=0;x<n;++x)
        {
            const float edge=room?RoomEdge((x+.5f)/n,(y+.5f)/n):1;
            assert(std::abs(int(image[(y*n+x)*4])-204*edge)<=1.1f);
        }
    }
    puts("PASS: water/haze scope, final room defaults (contrast 1.80), texture selection, periodic smoothing, dynamic haze detail, reversed drift and peak density, opacity, room-only edge mask, CPU rasterization");
}
