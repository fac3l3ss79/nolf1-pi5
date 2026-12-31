#include "ltbeamfidelity.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <cstdio>

int main(int argc,char** argv)
{
    using namespace LTBeamFidelity;
    if(argc>1) assert(Enabled()==(argv[1][0]=='1'));
    const float axis[3]={0,0,2};
    assert(!MakeImpact(false,axis).active);
    const auto hit=MakeImpact(true,axis);
    assert(hit.active && hit.axis[2]==1.f);
    const float zero[3]={};
    assert(!MakeImpact(true,zero).active);
    assert(PlayerRadius(75,36,500)==75);
    assert(PlayerRadius(75,140,500)==140);
    assert(PlayerRadius(600,150,500)==500);
    assert(PlayerEndWidth(150,200,.65f)==260);
    assert(PlayerEndWidth(100,0,.65f)==100);
    assert(PlayerNearHalf(10,80,10,200)<=2.61f);
    assert(PlayerNearHalf(10,80,-1,200)==10);
    for(float t=0;t<=1;t+=.05f)
    {
        const float h0=PlayerNearHalf(10,80,10,200);
        const float screenHalf=(h0+(80-h0)*t)/(10+190*t);
        assert(screenHalf>=h0/10-.0001f && screenHalf<=80.f/200+.0001f);
    }
    assert(SearchSetback(2)==1 && SearchSetback(20)==5 && SearchSetback(0)==0);
    const float light[3]={0,0,100};
    const float root[3]={50,0,100};
    const float lo[3]={5,-5,95},hi[3]={55,5,105};
    const LTFlashFootprint noMask;
    assert(Weight(root,light,40,false,noMask)==0);
    const float body=BodyWeight(root,light,40,false,noMask,lo,hi);
    assert(body>.6f && body<.65f);
    assert(BodyWeight(root,light,40,true,noMask,lo,hi)<body);
    assert(BodyWeight(root,light,40,false,noMask,nullptr,nullptr)==0);
    const float farlo[3]={100,0,100},farhi[3]={110,10,110};
    assert(BodyWeight(farlo,light,40,false,noMask,farlo,farhi)==0);
    const float origin[3]={0,0,0},end[3]={0,0,102};
    const auto mask=LTMakeFlashFootprint(origin,end,10,30,2);
    assert(mask.active());
    assert(BodyWeight(root,light,100,false,mask,lo,hi)>0);
    assert(BodyWeight(farlo,light,100,false,mask,farlo,farhi)==0);
    const float nan=std::numeric_limits<float>::quiet_NaN(), bad[3]={nan,0,0};
    assert(!MakeImpact(true,bad).active);
    assert(Weight(bad,light,40,false,noMask)==0);
    assert(BodyWeight(root,light,40,false,noMask,bad,hi)==0);
    puts("Beam fidelity: profile, impact, receiver and rollback checks passed");
}
