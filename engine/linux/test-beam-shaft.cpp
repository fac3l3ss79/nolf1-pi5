#include "ltbeamshaft.h"
#include "ltbeamfidelity.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

int main(int argc,char** argv)
{
    using namespace LTBeamShaft;
    if (argc>1) assert(Enabled()==(argv[1][0]=='1'));
    const float nan=std::numeric_limits<float>::quiet_NaN();
    assert(EndWidth(107.25f,10,82.5f,1.f)==165.f);
    assert(EndWidth(250.9f,10,193.f,1.f)==386.f);
    assert(EndWidth(100,10,0,1)==100); // no hit
    assert(EndWidth(100,10,nan,1)==100);
    assert(EndWidth(100,10,80,.65f)==104.f);
    assert(EndWidth(100,10,2,1)==10); // preserve minimum lens width
    for (float endDepth : {60.f,137.5f,177.5f,689.2f,1500.f})
    {
        const float radius=LTBeamFidelity::PlayerRadius(
            75.f+425.f*endDepth/10000.f,
            LTFlashProfileSpotRadius(endDepth,75,500,.28f),500);
        const float end=EndWidth(150.f,10.f,radius,1.f)/2.f;
        const float near=NearHalf(12.f*.52f,end,12.f,endDepth);
        assert(near>0 && near<=end);
        assert(near/12.f<=.48001f*end/endDepth);
        float previous=near/12.f;
        for (int i=1;i<=100;++i)
        {
            const float t=i/100.f;
            const float projected=(near+(end-near)*t)/(12.f+(endDepth-12.f)*t);
            assert(projected>=previous-1e-5f && projected<=end/endDepth+1e-5f);
            previous=projected;
        }
    }
    assert(NearHalf(6,80,-1,100)==6); // clip path unchanged
    assert(NearHalf(6,80,100,0)==6);
    assert(AxialGain(false)<.82f && AxialGain(true)>.16f);
    assert(Weight(1,0)==1 && Weight(1,1)==0 && Weight(1,-1)==0);
    assert(Weight(0,0)==0 && Weight(1,nan)==0);
    assert(Weight(100,50)==.5625f);
    assert(Weight(100,50)>LTFlashGradientWeight(100,50));
    assert(Weight(1,.999f)<.00001f);
    const float source[3]={0,0,0};
    const LTFlashFootprint noMask;
    for (int i=-100;i<=100;++i)
    {
        const float point[3]={(float)i,0,0};
        const float w=Weight(100,(float)i);
        // Same normalized cross-section as the actual soft endpoint light.
        assert(std::fabs(w-LTBeamFidelity::Weight(point,source,100,true,noMask))<1e-6f);
    }
    puts("PASS: footprint width, taper, axial fade, soft radial match, fallback");
}
