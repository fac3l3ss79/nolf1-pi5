// CPU regression for the Stage 3 spatial footprint (no game data needed).
// c++ -std=c++17 engine/linux/test-model-spatial-ambient.cpp -o /tmp/test-model-spatial-ambient
#include "../world/ltmodellightfill.h"
#include <cassert>
#include <limits>

using namespace LTModelLightFill;

static bool near(float a, float b) { return std::fabs(a-b) < 1e-6f; }

int main(int argc, char** argv)
{
    if (argc == 2)
    {
        assert(near(SpatialAmbientBlend(), std::strtof(argv[1], nullptr)));
        return 0;
    }
    const float from[] = {100.f, 44.f, 200.f};
    const float centre[] = {100.f, 0.f, 200.f};
    const float nan = std::numeric_limits<float>::quiet_NaN();

    // Synthetic first floor hit. Check the actual projected ray geometry.
    enum Mode { Flat, Gradient, Bright, Dark, One, HalfHeight, TooHigh,
                TooFar, BadHit, BadRGB, Extreme, Blocked };
    for (auto mode : {Flat, Gradient, Bright, Dark, One, HalfHeight, TooHigh,
                      TooFar, BadHit, BadRGB, Extreme, Blocked})
    {
        float rgb[] = {.2f, .3f, .4f};
        int calls = 0;
        const auto stats = SampleSpatialAmbient(from, centre, 16.f, .30f, rgb,
            [&](const float* a, const float* b, float* h, float* c) {
                for (int k = 0; k < 3; ++k) assert(a[k] == from[k]);
                assert(b[1] < centre[1] && b[1] >= a[1]-164.f);
                const int i = calls++;
                if (mode == Blocked || (mode == One && i != 0)) return false;
                const float y = mode == HalfHeight ? 6.f : mode == TooHigh ? 13.f : 0.f;
                const float t = (a[1]-y)/(a[1]-b[1]);
                for (int k = 0; k < 3; ++k) h[k] = a[k] + t*(b[k]-a[k]);
                if (y == 0.f)
                {
                    assert(near(h[1], 0.f));
                    assert(near(h[0]-centre[0], i == 0 ? 16.f : i == 1 ? -16.f : 0.f));
                    assert(near(h[2]-centre[2], i == 2 ? 16.f : i == 3 ? -16.f : 0.f));
                }
                if (mode == TooFar) h[0] += 100.f;
                if (mode == BadHit) h[1] = nan;
                for (int k = 0; k < 3; ++k)
                {
                    float base = .2f + .1f*k;
                    c[k] = mode == Gradient ? base + (i % 2 == 0 ? .1f : -.1f) :
                        mode == Flat ? base : mode == Dark ? base-.1f :
                        mode == Extreme ? 1.f : mode == BadRGB ? 1.1f : base+.2f;
                }
                return true;
            });
        assert(calls == 4 && stats.tested == 4 && stats.radius == 16.f);
        const bool rejected = mode == TooHigh || mode == TooFar || mode == BadHit ||
                              mode == BadRGB || mode == Blocked;
        assert(stats.accepted == (rejected ? 0u : mode == One ? 1u : 4u));
        assert(near(stats.weight, rejected ? 0.f : mode == One ? 1.f :
                    mode == HalfHeight ? 2.f : 4.f));
        const float delta = rejected || mode == Flat || mode == Gradient ? 0.f :
            mode == Dark ? -.03f : mode == One ? .015f :
            mode == HalfHeight ? .03f : mode == Extreme ? .075f : .06f;
        for (int k = 0; k < 3; ++k) assert(near(rgb[k], .2f+.1f*k+delta));
    }

    // Disabled, invalid grid, too near and beyond depth all preserve centre
    // and must not invoke even one neighbour ray.
    for (int i = 0; i < 6; ++i)
    {
        float rgb[] = {.2f, .3f, .4f};
        const float pos[] = {100.f, i == 3 ? 5.f : i == 4 ? 164.f : 44.f, 200.f};
        const auto stats = SampleSpatialAmbient(pos, centre,
            i == 1 ? 0.f : i == 2 ? nan : 16.f,
            i == 0 ? 0.f : i == 5 ? nan : .3f, rgb,
            [](const float*, const float*, float*, float*) { assert(false); return false; });
        assert(stats.tested == 0 && stats.accepted == 0);
        assert(rgb[0] == .2f && rgb[1] == .3f && rgb[2] == .4f);
    }

    // Limit both large-grid probe reach and strength. No sample can boost
    // the centre by more than .25, even at full strength.
    for (float base : {0.f, .1f, .9f, 1.f})
        for (float neighbour : {0.f, 1.f})
        {
            float rgb[] = {base, base, base};
            const auto stats = SampleSpatialAmbient(from, centre, 80.f, 2.f, rgb,
                [&](const float* a, const float* b, float* h, float* c) {
                    const float t = a[1]/(a[1]-b[1]);
                    for (int k = 0; k < 3; ++k)
                    {
                        h[k] = a[k] + t*(b[k]-a[k]);
                        c[k] = neighbour;
                    }
                    return true;
                });
            assert(stats.radius == 24.f && stats.accepted == 4);
            for (float v : rgb)
            {
                assert(v >= 0.f && v <= 1.f);
                assert(near(v, base+std::clamp(neighbour-base, -.25f, .25f)));
            }
        }
    std::puts("Model spatial-ambient regression passed");
}
