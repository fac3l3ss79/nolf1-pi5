// Asset-free regression for the cloud-only fog compatibility rule.
// c++ -std=c++17 engine/linux/test-cloud-sky-fog.cpp -o /tmp/test-sky-fog && /tmp/test-sky-fog
#include "../world/ltskyfog.h"
#include <algorithm>
#include <cassert>
#include <cstdio>

static float opacity(float z,float n,float f){return std::clamp((z-n)/(f-n),0.0f,1.0f);}
int main()
{
    float n=-200,f=100;
    assert(opacity(128,n,f)==1.0f);
    assert(LTAdjustCloudSkyFog("Clouds1",true,false,-4608,-4480,-4416,LTCloudSkyFogScale(nullptr),n,f));
    assert(n==-3200 && f==1600);
    assert(opacity(128,n,f)<0.70f);
    assert(opacity(500,n,f)<0.78f && opacity(500,n,f)>0.76f);
    assert(opacity(1600,n,f)==1.0f);
    // Other layers, animated brush bounds, valid ranges and legacy mode are untouched.
    for (const char* name : {"SkyBox","Moon","MoonFlare","Other"}){
        n=-200;f=100;
        assert(!LTAdjustCloudSkyFog(name,true,false,0,128,192,16,n,f));
        assert(n==-200 && f==100);
    }
    n=-200;f=100;
    assert(!LTAdjustCloudSkyFog("clouds",false,false,0,128,192,16,n,f));
    assert(!LTAdjustCloudSkyFog("clouds",true,true,0,128,192,16,n,f));
    assert(!LTAdjustCloudSkyFog("clouds",true,false,0,128,192,1,n,f));
    assert(n==-200 && f==100);
    n=-200;f=500;
    assert(!LTAdjustCloudSkyFog("clouds",true,false,0,128,192,16,n,f));
    assert(n==-200 && f==500);
    n=0;f=100;
    assert(!LTAdjustCloudSkyFog("clouds",true,false,0,128,192,16,n,f));
    assert(n==0 && f==100);
    assert(LTCloudSkyFogScale("1")==1 && LTCloudSkyFogScale("24")==24);
    assert(LTCloudSkyFogScale("nan")==16 && LTCloudSkyFogScale("0")==16 && LTCloudSkyFogScale("garbage")==16);
    puts("PASS: cloud-only fog stretch, distance fade, preserved layers and validated controls");
}
