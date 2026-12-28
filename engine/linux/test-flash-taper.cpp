// c++ -std=c++17 engine/linux/test-flash-taper.cpp -o /tmp/test-flash-taper
#include "../render/ltplayerflash.h"
#include <cassert>
#include <cstdio>

int main()
{
    assert(LTFlashBeamEndWidth(20,100,0.65f)==130);
    assert(LTFlashBeamEndWidth(40,0,0.65f)==40);
    assert(LTFlashBeamEndWidth(40,10,0.65f)==40);
    assert(LTFlashBeamFill(nullptr)==0.65f);
    assert(LTFlashBeamFill("0.8")==0.8f);
    assert(LTFlashBeamFill("nan")==0.65f);
    // Forward, side-on, approaching the camera, plus typical near-wall distances.
    const float depths[][2]={{12,50},{12,150},{12,500},{12,2000},{80,80},{300,100}};
    for (const auto& z: depths) {
        float a=LTFlashTaperStartHalfWidth(5,60,z[0],z[1]);
        float prev=a/z[0];
        assert(prev <= 0.18f*60/z[1]+1e-6f);
        for (int i=1;i<=100;++i) {
            float t=i/100.f;
            float w=((1-t)*a+t*60)/((1-t)*z[0]+t*z[1]);
            assert(w>=prev-1e-6f);
            prev=w;
        }
    }
    assert(LTFlashTaperStartHalfWidth(5,60,-1,150)==5);
    assert(LTFlashTaperStartHalfWidth(5,60,12,0)==5);
    puts("PASS: footprint width and monotonically expanding visible ribbon");
}
