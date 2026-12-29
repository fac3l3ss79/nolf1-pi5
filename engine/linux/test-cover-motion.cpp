// Standalone corner motion/hit detection math regression test:
// c++ -std=c++17 -fsanitize=address,undefined -I NOLF/ObjectDLL engine/linux/test-cover-motion.cpp -o /tmp/test-cover-motion
#include "AICoverMath.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

static bool Near(float a, float b)
{
    return std::fabs(a-b) < 0.0001f;
}

int main()
{
    using namespace AICoverMath;
    const float curve[] = {0, 3, 10, 26, 40, 50};
    constexpr unsigned count = sizeof(curve)/sizeof(curve[0]) - 1;
    const float nan = std::numeric_limits<float>::quiet_NaN();

    assert(Near(Sample(curve, count, 0), 0));
    assert(Near(Sample(curve, count, 0.5f), 18));
    assert(Near(Sample(curve, count, 1), 50));
    assert(Near(Sample(curve, count, 2), 50));
    assert(Near(Sample(curve, count, -1), 0));
    assert(Near(Delta(curve, count, 1, 1), 0));
    assert(Near(Delta(curve, count, 1, 0), 0));
    assert(Near(Delta(curve, count, 0, nan), 0));
    assert(Near(Progress(0.5f, 50, 0), 0.5f));
    assert(Near(Progress(0.5f, 10, 100), 0.5f));
    assert(Near(Progress(0.5f, 200, 100), 1.0f));
    assert(Near(Progress(0.5f, 60, 100), 0.6f));

    // Variable frame times and a last frame beyond the animation endpoint.
    unsigned times[] = {17, 83, 242, 412, 400, 725, 972, 1040, 1050};
    float prev = 0, total = 0;
    for (unsigned ms : times)
    {
        float now = Progress(prev, ms, 1000);
        const float delta = Delta(curve, count, prev, now);
        assert(delta >= 0 && delta <= 50);
        total += delta;
        prev = now;
    }
    assert(Near(total, 50));

    // The usual box extends to +/-20, but a posed limb at 25 must be included.
    float lo = -20, hi = 20;
    IncludeSphere(25, 4, lo, hi);
    assert(Near(lo, -20) && Near(hi, 29));
    IncludeSphere(-30, 5, lo, hi);
    assert(Near(lo, -35) && Near(hi, 29));

    float entry = -1;
    assert(SphereEntry(20, 0, 5, 100, entry) && Near(entry, 15));
    assert(SphereEntry(20, 9, 5, 100, entry) && Near(entry, 16));
    assert(!SphereEntry(20, 25, 5, 100, entry)); // tangent (legacy strict radius)
    assert(!SphereEntry(20, 0, 5, 14, entry));  // wall or range ends before node
    assert(!SphereEntry(-20, 0, 5, 100, entry)); // behind shooter
    assert(SphereEntry(0, 1, 5, 100, entry) && Near(entry, 0));
    assert(!SphereEntry(nan, 0, 5, 100, entry));

    std::puts("Cover movement, bounds and finite-ray tests passed");
}
