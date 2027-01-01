// Standalone synthetic policy tests, no proprietary game data needed.
#include "ltcinematicentrance.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

using namespace LTCinematicEntrance;
int main()
{
    using LTCinematicCue::Vec3;
    // Large offstage relocation of a completed non-looping clip.
    Vec3 old{-5000,0,0}, placed{0,0,150}, camera{0,0,0}, forward{0,0,1};
    assert(FirstShotCandidate(old, placed, camera, forward, 106, false, 1200, 900000));
    assert(!FirstShotCandidate(old, placed, camera, forward, 106, true, 1200, 900000));
    assert(!FirstShotCandidate(old, placed, camera, forward, 106, false, 1200, 1299));
    assert(!FirstShotCandidate(old, placed, camera, forward, 106, false, -1, 900000));
    assert(!FirstShotCandidate({0,0,120}, placed, camera, forward, 106, false, 1200, 900000));
    assert(!FirstShotCandidate(old, {0,0,-150}, camera, forward, 106, false, 1200, 900000));
    assert(!FirstShotCandidate(old, {0,0,900}, camera, forward, 106, false, 1200, 900000));
    assert(!FirstShotCandidate(old, {150,0,1}, camera, forward, 106, false, 1200, 900000));

    assert(StalePose(106,49.37,151.12));
    assert(!StalePose(106,45,151));
    assert(!StalePose(106,49,60));
    assert(!StalePose(106,std::numeric_limits<double>::quiet_NaN(),151));

    // The delay measured in the trace fits the bounded window;
    // suppressing a fade needs an actual withheld presentation.
    Gate g;
    g.Arm(10.0,20.0);
    assert(!g.CanDiscardStale(true,true,true,10.156,20.156));
    assert(g.Hold(true,true,10.01,20.01));
    assert(g.Hold(true,true,10.1,20.1));
    assert(g.CanDiscardStale(true,true,true,10.156,20.156));
    assert(!g.CanDiscardStale(false,true,true,10.156,20.156));
    assert(!g.CanDiscardStale(true,false,true,10.156,20.156));
    assert(!g.CanDiscardStale(true,true,false,10.156,20.156));
    assert(!g.CanDiscardStale(true,true,true,10.241,20.156));
    assert(!g.CanDiscardStale(true,true,true,10.156,20.241));
    assert(!g.Hold(true,true,10.241,20.1) && !g.active);
    g.Arm(10,20); assert(!g.Hold(false,true,10.01,20.01));
    g.Arm(10,20); assert(!g.Hold(true,false,10.01,20.01));
    g.Arm(10,20); assert(g.Hold(true,true,10.01,20.01));
    g.Clear(); assert(!g.CanDiscardStale(true,true,true,10.02,20.02));

    // A3: cap extension and action fraction; reject small origins or implausibly
    // large offsets. Ease endpoints and don't exceed original peak fade rate.
    const float d=LargeOriginFade(.2f,106,49.37f,151.12f,3.0f);
    assert(d > .2f && d <= .40001f && d >= .3f);
    assert(LargeOriginFade(.2f,106,49.37f,151.12f,.4f)==.2f);
    assert(LargeOriginFade(.2f,106,12,151,3)==.2f);
    assert(LargeOriginFade(.2f,106,110,151,3)==.2f);
    assert(LargeOriginFade(.2f,106,50,220,3)==.2f);
    assert(LargeOriginFade(.6f,106,50,150,3)==.6f);
    assert(Ease(0)==0 && Ease(1)==1 && Ease(.5f)==.5f);
    float previous=0;
    for (int i=1;i<=100;++i)
    {
        float w=Ease(i/100.0f);
        assert(w>=previous && (w-previous)*100.0f/d <= 1.0f/.2f + .001f);
        previous=w;
    }
    std::cout << "A4b/A3: gate, timeout, scope, stale pose, bounds and easing passed\n";
}
