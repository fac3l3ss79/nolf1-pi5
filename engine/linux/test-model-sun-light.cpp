// CPU-only test of authored directional sun and sky visibility.
#include "../world/ltmodelsunlight.h"
#include "../world/ltmodellightfill.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace LTModelSunLight;
static bool near(float a,float b) { return std::fabs(a-b)<0.001f; }
int main(int argc,char** argv)
{
    if (argc==4) {
        assert(Enabled()==(std::strcmp(argv[1],"1")==0));
        assert(ViewEnabled()==(std::strcmp(argv[2],"1")==0));
        assert(near(Strength(),std::strtof(argv[3],nullptr)));
        return 0;
    }
    if (argc==3) {
        assert(Enabled()==(std::strcmp(argv[1],"1")==0));
        assert(near(Strength(),std::strtof(argv[2],nullptr)));
        return 0;
    }
    if (argc==2) {
        assert(ViewEnabled()==(std::strcmp(argv[1],"1")==0));
        return 0;
    }
    const float color[]={255,200,125}, pitch[]={1.570796327f,0,0};
    Source sun;
    assert(Configure(sun,pitch,color,1.f));
    assert(near(sun.dir[0],0) && near(sun.dir[1],-1) && near(sun.dir[2],0));
    assert(near(sun.rgb[0],1) && near(sun.rgb[1],200.f/255.f));
    // Nighttime authored blue light is not replaced by a daylight colour.
    const float night[]={0,48,96};
    Source moon;
    assert(Configure(moon,pitch,night,1.f));
    assert(near(moon.rgb[0],0) && near(moon.rgb[1],48.f/255.f) &&
           near(moon.rgb[2],96.f/255.f));
    assert(near(moon.rgb[2]*kDefaultStrength*(1.f-kAmbientFraction),
                (96.f/255.f)*.60f*.35f));
    const float up[]={-1.570796327f,0,0};
    assert(!Configure(sun,up,color,1.f));
    const float nan=std::numeric_limits<float>::quiet_NaN(), bad[]={nan,0,0}, dark[]={0,0,0};
    assert(!Configure(sun,bad,color,1.f));
    assert(!Configure(sun,pitch,color,nan));
    assert(!Configure(sun,pitch,dark,1.f));
    assert(Configure(sun,pitch,color,1.f));
    const float origin[]={0,0,0}, outside[]={100,0,0};
    assert(ViewEligible(true,true,true,false,false,origin));
    assert(!ViewEligible(false,true,true,false,false,origin));
    assert(!ViewEligible(true,false,true,false,false,origin));
    assert(!ViewEligible(true,true,false,false,false,origin));
    assert(!ViewEligible(true,true,true,true,false,origin));
    assert(!ViewEligible(true,true,true,false,true,origin));
    assert(!ViewEligible(true,true,true,false,false,nullptr));
    assert(!ViewEligible(true,true,true,false,false,bad));
    // No constant brightness: dark baked surfaces cannot lift the ambient.
    float cur[]={0.2f,0.2f,0.2f}, darkBaked[]={0.05f,0.05f,0.05f};
    float fillView[3];
    LTModelLightFill::FillDeficit(cur,darkBaked,2.f,.8f*kViewFillScale,fillView);
    for (float v : fillView) assert(near(v,0.f));
    float brightBaked[]={0.5f,0.5f,0.5f};
    LTModelLightFill::FillDeficit(cur,brightBaked,2.f,.8f*kViewFillScale,fillView);
    for (float v : fillView) assert(near(v,.4f));
    std::vector<Triangle> sky={{-5,10,-5, 5,10,-5, 0,10,5},
                               {-5,20,-5, 0,20,5, 5,20,-5}};
    int calls=0;
    float dist=0;
    auto clear=[&](const float* a,const float* b) {
        ++calls;
        assert(near(a[1],0) && near(b[1],10));
        return false;
    };
    assert(Exposure(sky,sun,origin,clear,dist)==Visibility::Exposed);
    assert(near(dist,10) && calls==1);
    auto blocked=[&](const float*,const float*) { ++calls; return true; };
    assert(Exposure(sky,sun,origin,blocked,dist)==Visibility::Blocked);
    assert(calls==2);
    assert(Exposure(sky,sun,outside,clear,dist)==Visibility::NoSky);
    assert(dist==0 && calls==2);
    std::reverse(sky.begin(),sky.end());
    assert(Exposure(sky,sun,origin,clear,dist)==Visibility::Exposed);
    assert(near(dist,10));
    // Oblique direction must hit an actual sky opening.
    const float oblique[]={0.785398163f,0,0};
    assert(Configure(sun,oblique,color,1.f));
    assert(Exposure(sky,sun,origin,clear,dist)==Visibility::NoSky);
    // Floor compensation only fills the remaining static ambient deficit.
    float base[]={0.1f,0.2f,0.3f}, old[]={0.1f,0.2f,0.3f}, baked[]={0.4f,0.4f,0.4f};
    float fill[3], newFill[3];
    for(int k=0;k<3;++k) base[k]+=sun.rgb[k]*kDefaultStrength*kAmbientFraction;
    LTModelLightFill::FillDeficit(old,baked,2.f,.8f,fill);
    LTModelLightFill::FillDeficit(base,baked,2.f,.8f,newFill);
    for(int k=0;k<3;++k) {
        assert(newFill[k]<=fill[k]);
        assert(near(base[k]+newFill[k],old[k]+fill[k]));
    }
    std::puts("Model sunlight and sky visibility tests passed");
}
