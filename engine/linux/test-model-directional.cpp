// CPU-only regression for Stage 2 model light redistribution.
// c++ -std=c++17 engine/linux/test-model-directional.cpp -o /tmp/test-model-directional
#include "../world/ltmodellightfill.h"
#include <cassert>
#include <cmath>

using namespace LTModelLightFill;
static bool near(float a, float b) { return std::fabs(a-b) < 1e-6f; }

int main(int argc, char** argv)
{
    if (argc == 2)
    {
        assert(near(DirectionalStrength(), std::strtof(argv[1], nullptr)));
        return 0;
    }
    const float legacy = .9f;
    const float strength = .30f;
    const float point = DirectionalAmbientFraction(legacy, strength, DirectionalSource::Point);
    const float spot = DirectionalAmbientFraction(legacy, strength, DirectionalSource::Spot);
    assert(near(point, .63f));
    assert(near(spot, .765f));
    assert(DirectionalAmbientFraction(legacy, strength, DirectionalSource::Legacy) == legacy);
    assert(DirectionalAmbientFraction(legacy, 0.f, DirectionalSource::Point) == legacy);
    assert(DirectionalAmbientFraction(legacy, 0.f, DirectionalSource::Spot) == legacy);
    assert(DirectionalAmbientFraction(0.f, 1.f, DirectionalSource::Point) == 0.f);
    assert(DirectionalAmbientFraction(legacy, 1.f, DirectionalSource::Point) == 0.f);
    // For normalized Lambert shading, changing the split cannot raise
    // the peak contribution or increase any shaded vertex's light.
    for (float a : {0.f, .25f, .9f, 1.f})
        for (float s : {0.f, .3f, .5f, 1.f})
            for (auto type : {DirectionalSource::Legacy, DirectionalSource::Point, DirectionalSource::Spot})
            {
                const float f = DirectionalAmbientFraction(a, s, type);
                assert(f >= 0.f && f <= a);
                for (float color : {0.f, .475f, 1.f, 2.f})
                {
                    assert(near(color * f + color * (1.f-f), color));
                    for (float lambert : {0.f, .25f, .5f, .9f, 1.f})
                    {
                        const float before = color*a + color*(1.f-a)*lambert;
                        const float after = color*f + color*(1.f-f)*lambert;
                        assert(after <= before + 1e-6f);
                    }
                }
            }

    // Reproduce the final Morocco trace's dynamic-light contribution.
    // The identical Stage 1 fill remains in the baseline; only dynamic
    // light redistribution changes. Fully facing RGB is preserved.
    const float oldAmbient[3] = {.911f, .956f, 1.024f};
    const float color = .475f;
    for (float old : oldAmbient)
    {
        const float now = old - color*(legacy-point);
        assert(near(now + color*(1.f-point), old + color*(1.f-legacy)));
        assert(now < old);
    }
    // A static spot must not cause the existing fill logic to compensate
    // for the decrease in converted ambient: use the old static budget.
    const float oldStatic[3] = {.4f, .4f, .4f};
    const float floor[3] = {.6f, .6f, .6f};
    float fill[3], shifted[3];
    FillDeficit(oldStatic, floor, 1.f, .8f, fill);
    for (int k = 0; k < 3; ++k)
        shifted[k] = oldStatic[k] - .2f*(legacy-spot);
    float wrongFill[3];
    FillDeficit(shifted, floor, 1.f, .8f, wrongFill);
    for (int k = 0; k < 3; ++k)
    {
        assert(near(fill[k], .08f));
        assert(wrongFill[k] > fill[k]); // this is the unwanted compensation
        assert(near(shifted[k] + fill[k] + .2f*(1.f-spot),
                    oldStatic[k] + fill[k] + .2f*(1.f-legacy)));
    }
    std::puts("Model directional-light regression passed");
}
