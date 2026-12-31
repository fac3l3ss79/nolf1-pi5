// CPU-only regression for the character ambient sampler.
// c++ -std=c++17 engine/linux/test-live-lightmap-ambient.cpp -o /tmp/test-live-lightmap-ambient
#include "../world/ltmodellightfill.h"
#include <cassert>
#include <limits>
#include <vector>

using namespace LTModelLightFill;

int main(int argc, char** argv)
{
    if (argc == 2)
    {
        assert(std::fabs(LiveAmbientBlend() - std::strtof(argv[1], nullptr)) < 1e-6f);
        return 0;
    }
    const unsigned short base[] = {0, 0x7c00, 0x03e0, 0x001f, 0x1234, 0x7fff};
    const unsigned int aw = 9, ah = 7, ax = 3, ay = 2, w = 3, h = 2;
    std::vector<unsigned char> atlas(aw*ah*4, 255);
    for (unsigned int y = 0; y < h; ++y)
        for (unsigned int x = 0; x < w; ++x)
            for (int k = 0; k < 3; ++k)
            {
                const unsigned u = (base[y*w+x] >> (10 - 5*k)) & 31;
                atlas[((ay+y)*aw+ax+x)*4+k] = (u<<3)|(u>>2);
            }
    float b[3], l[3];
    for (float x : {-10.f, 0.f, 0.25f, 1.5f, 2.f, 10.f})
        for (float y : {-2.f, 0.f, .33f, 1.f, 5.f})
        {
            assert(SampleRGB555(base, 6, w, h, x, y, b));
            assert(SampleAtlasRGBA(atlas.data(), atlas.size(), aw, ah, ax, ay, w, h, x, y, l));
            for (int k = 0; k < 3; ++k) assert(b[k] == l[k]);
            BlendLiveAmbient(b, l, .35f);
            for (int k = 0; k < 3; ++k) assert(b[k] == l[k]);
        }
    // A changed composited texel can increase or decrease illumination.
    atlas[(ay*aw+ax)*4] = 255;
    assert(SampleAtlasRGBA(atlas.data(), atlas.size(), aw, ah, ax, ay, 1, 1, 5.f, -5.f, l));
    assert(l[0] == 1.f && l[1] == 0.f);
    float old[3] = {0.f, .8f, .5f};
    BlendLiveAmbient(old, l, 0.f);
    assert(old[0] == 0.f && old[1] == .8f && old[2] == .5f);
    BlendLiveAmbient(old, l, .35f);
    assert(std::fabs(old[0] - .35f) < 1e-6f);
    assert(std::fabs(old[1] - .52f) < 1e-6f);
    BlendLiveAmbient(old, l, 1.f);
    for (int k = 0; k < 3; ++k) assert(std::fabs(old[k] - l[k]) < 1e-6f);

    const float nan = std::numeric_limits<float>::quiet_NaN();
    assert(!SampleAtlasRGBA(nullptr, atlas.size(), aw, ah, ax, ay, w, h, 0, 0, l));
    assert(!SampleAtlasRGBA(atlas.data(), atlas.size()-1, aw, ah, ax, ay, w, h, 0, 0, l));
    assert(!SampleAtlasRGBA(atlas.data(), atlas.size(), aw, ah, aw, ay, w, h, 0, 0, l));
    assert(!SampleAtlasRGBA(atlas.data(), atlas.size(), aw, ah, ax, ah-1, w, h, 0, 0, l));
    assert(!SampleAtlasRGBA(atlas.data(), atlas.size(), aw, ah, ax, ay, 0, h, 0, 0, l));
    assert(!SampleAtlasRGBA(atlas.data(), atlas.size(), aw, ah, ax, ay, w, h, nan, 0, l));

    // The existing static fill remains deficit-only and scales the new
    // input through the same bounded target.
    const float current[3] = {.1f, .9f, .1f};
    const float effective[3] = {.5f, 1.f, 0.f};
    float added[3];
    FillDeficit(current, effective, 1.f, .8f, added);
    assert(std::fabs(added[0] - .3f) < 1e-6f && added[1] == 0.f && added[2] == 0.f);
    std::puts("Live lightmap ambient regression passed");
}
