// Asset-free checks for signed UV rates, valid records, and time-based wrapping.
#include "../world/ltsurfacepan.h"
#include <cassert>
#include <cstdio>

int main()
{
    LTSurfacePan pan;
    assert(!pan.Active(1.0));
    assert(!pan.Read("mirror", "8 12"));
    assert(pan.Read("PAN", " 1.5 -0.5 "));
    assert(pan.Active(1.0) && !pan.Active(0.0));
    assert(!pan.Read("pan", "2"));
    assert(!pan.Read("pan", "1+2"));
    assert(!pan.Read("pan", "2 NaN"));
    assert(!pan.Read("pan", "inf 2"));
    assert(!pan.Read("pan", "2 3 extra"));
    assert(pan.u == 1.5 && pan.v == -0.5);
    float u=0,v=0;
    auto check=[&](double time, double scale, bool mirror, double wantU, double wantV) {
        pan.Offset(time,scale,mirror,1,1,u,v);
        assert(std::fabs(u-wantU)<1e-5 && std::fabs(v-wantV)<1e-5);
    };
    check(0,1,true,0,0);
    check(.5,1,true,-.75,.25);
    check(.5,1,false,.75,.25);
    check(1.5,1,true,-.25,.75);
    check(2,1,true,0,0);
    check(2.5,1,true,-.75,.25);
    check(2000000.5,1,true,-.75,.25);
    check(.5,0,true,0,0);
    check(.5,-1,true,.75,-.25);
    check(1,0.5,true,-.75,.25);
    double time30=0,time60=0;
    for(int i=0;i<15;++i) time30+=1.0/30;
    for(int i=0;i<30;++i) time60+=1.0/60;
    check(time30,1,true,-.75,.25);
    check(time60,1,true,-.75,.25);
    // Representative slow rates on 128x256 editor textures: after half a
    // second, the surface has moved only four/six texels, not four/six tiles.
    assert(pan.Read("pan","8 -12"));
    auto checkTexels=[&](double time, double scale, bool mirror,
                         unsigned w,unsigned h, double wantU,double wantV,
                         bool legacy=false) {
        pan.Offset(time,scale,mirror,w,h,u,v,legacy);
        assert(std::fabs(u-wantU)<1e-5 && std::fabs(v-wantV)<1e-5);
    };
    checkTexels(.5,1,true,128,256,-4.0/128,6.0/256);
    checkTexels(.5,1,false,128,256,4.0/128,6.0/256);
    checkTexels(.5,1,true,256,128,-4.0/256,6.0/128);
    // Nominal 512x256 DTX with editor mip shift 1: use 256x128, not
    // the uploaded GPU texture's physical or selected mip dimensions.
    checkTexels(.5,1,true,512>>1,256>>1,-4.0/256,6.0/128);
    checkTexels(16.5,1,true,128,256,-4.0/128,198.0/256);
    checkTexels(.5,0,true,128,256,0,0);
    checkTexels(.5,2,true,128,256,-8.0/128,12.0/256);
    checkTexels(.5,1,true,0,256,0,0);
    checkTexels(.5,1,true,128,0,0,0);
    checkTexels(time30,1,true,128,256,-4.0/128,6.0/256);
    checkTexels(time60,1,true,128,256,-4.0/128,6.0/256);
    checkTexels(.0625,1,true,128,256,.5,-.75,true);
    // Compare the new default against the previous formula using the
    // user-confirmed scale=-1. Negative scale remains an explicit reversal.
    for (bool mirror : {false,true})
        for (double t : {.016,.5,9.25,1000.125})
        {
            const double oldX = -t * pan.u / 128.0;
            const double oldY = -t * pan.v / 256.0;
            const double expectedU = std::fmod(mirror ? oldX : -oldX,1.0);
            const double expectedV = std::fmod(oldY,1.0);
            checkTexels(t,1,mirror,128,256,expectedU,expectedV);
            checkTexels(t,-1,mirror,128,256,-expectedU,-expectedV);
        }
    // High authored rates still provide motion (e.g. a moving roadway).
    assert(pan.Read("pan","320 0"));
    checkTexels(.25,1,true,128,256,-.625,0);
    checkTexels(.75,1,true,128,256,-.875,0);
    assert(LTSurfacePan::Scale(nullptr)==1);
    assert(LTSurfacePan::Scale("nonsense")==1);
    assert(LTSurfacePan::Scale("nan")==1);
    assert(LTSurfacePan::Scale("1 garbage")==1);
    assert(LTSurfacePan::Scale("0")==0);
    assert(LTSurfacePan::Scale(" -0.25 ")==-0.25);
    assert(pan.Read("pan","0 0") && !pan.Active(1));
    puts("PASS: surface pan parsing, editor texel normalization, authored direction, signed speeds, UV wrapping, frame-rate independence, scale and legacy comparison");
}
