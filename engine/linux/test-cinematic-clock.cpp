#include "../shared/ltframeclock.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <cstdio>

int main()
{
    double last = 100.0;
    auto step = [&](double t) {
        return LTFrameClock::Clamp(LTFrameClock::WallDelta(t, last));
    };
    auto near = [](float a, float b) { return std::fabs(a-b) < 0.00001f; };
    assert(near(step(100.016), .016f));
    // A three-second level load is capped, never paid back later.
    assert(near(step(103.016), .1f));
    assert(near(step(103.032), .016f));
    assert(near(step(103.065), .033f));
    assert(near(step(103.065), 0.0f));
    assert(near(step(102.0), 0.0f));
    assert(near(step(103.081), .016f));
    assert(near(step(std::numeric_limits<double>::quiet_NaN()), 0.0f));
    assert(near(step(103.097), .016f));
    // Consecutive genuinely slow frames stay capped.
    assert(near(step(103.397), .1f));
    assert(near(step(103.597), .1f));
    assert(near(step(103.617), .020f));
    puts("cinematic clock: passed");
}
