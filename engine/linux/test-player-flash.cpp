// c++ -std=c++17 engine/linux/test-player-flash.cpp -o /tmp/test-player-flash
#include "../render/ltplayerflash.h"
#include <cassert>
#include <cstdio>

int main()
{
    const float s=LTPlayerFlashSpread(nullptr);
    assert(LTPlayerFlashRadius(20,75,500,s)==75);
    assert(LTPlayerFlashRadius(500,96,500,s)==160);
    assert(LTPlayerFlashRadius(1000,117,500,s)==320);
    assert(LTPlayerFlashRadius(3000,202,500,s)==500);
    assert(LTPlayerFlashRadius(500,96,500,0)==96);
    assert(LTPlayerFlashSpread("0.4")==0.4f);
    assert(LTPlayerFlashSpread("nan")==s && LTPlayerFlashSpread("garbage")==s);
    float x,y;
    // Lens offset below the eye, aiming at screen centre.
    LTPlayerFlashRibbonNormal(0,-10,12,0,0,500,x,y);
    assert(std::fabs(x-1)<0.001f && std::fabs(y)<0.001f);
    // Offset in both axes; normal is perpendicular in projected coordinates.
    LTPlayerFlashRibbonNormal(2,-10,12,5,4,500,x,y);
    const float dx=5.f/500-2.f/12, dy=4.f/500+10.f/12;
    assert(std::fabs(x*dx+y*dy)<0.00001f);
    // Eye-plane and degenerate cases must remain finite.
    LTPlayerFlashRibbonNormal(0,-10,0,0,0,500,x,y);
    assert(std::fabs(x-1)<0.001f && std::fabs(y)<0.001f);
    LTPlayerFlashRibbonNormal(0,0,12,0,0,500,x,y);
    assert(std::fabs(x-1)<0.001f && std::fabs(y)<0.001f);
    assert(LTNPCFlashRange(nullptr)==600);
    assert(LTNPCFlashRange("200")==200 && LTNPCFlashRange("1000")==1000);
    assert(LTNPCFlashRange("nan")==600 && LTNPCFlashRange("99999")==600);
    puts("PASS: distance-scaled radius and screen-centred beam basis");
}
