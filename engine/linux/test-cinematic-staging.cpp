// c++ -std=c++17 -I engine/shared engine/linux/test-cinematic-staging.cpp -o /tmp/test-cinematic-staging
#include "ltcinematicstage.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace LTCinematicStage;
    // Morocco shot entry: an inactive, completed one-shot is relocated
    // several thousand units before the first live camera sample.
    assert(ShouldArm(true, true, false, true, 4960.f*4960.f + 3392.f*3392.f));
    // Preserve the previous hold for the looping-actor entrance case.
    assert(ShouldArm(true, true, true, false, 300.f*300.f));
    // Ordinary gameplay, hidden actors, in-progress one-shots and tiny moves
    // must not be suppressed by this policy.
    assert(!ShouldArm(false, true, true, false, 300.f*300.f));
    assert(!ShouldArm(true, false, true, false, 300.f*300.f));
    assert(!ShouldArm(true, true, false, false, 300.f*300.f));
    assert(!ShouldArm(true, true, false, true, 11.f*11.f));
    assert(!ShouldArm(true, true, true, false, 256.f*256.f));

    float until = 102.5f;
    assert(Pending(until, 100.f));
    assert(!ShouldHide(until, 100.f, false)); // armed before camera
    assert(ShouldHide(until, 100.f, true));   // stale pose never shown
    assert(ShouldHide(until, 100.1f, true));  // interim idle still hidden
    until = 0.f; // scripted animation installed; release the stage
    assert(!Pending(until, 100.2f));
    assert(!ShouldHide(until, 100.2f, true));
    assert(!ShouldHide(102.5f, 102.5f, true)); // missing cue fails open
    puts("cinematic relocation staging: PASS");
}
