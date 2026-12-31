// Synthetic data only. No game assets needed.
#include "../engine/world/ltlightgridprobe.h"
#include <cassert>
#include <vector>

using namespace LTLightGridProbe;

static void WriteWord(uint8_t* p, uint32_t w)
{
    for (int i = 0; i < 4; ++i) p[i] = uint8_t(w >> (8*i));
}
static void WriteFloat(uint8_t* p, float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    WriteWord(p, bits);
}

int main()
{
    std::vector<uint8_t> v(48);
    for (int i = 0; i < 3; ++i)
    {
        WriteFloat(v.data()+4*i, -32.0f);
        WriteFloat(v.data()+12+4*i, 64.0f);
        WriteWord(v.data()+24+4*i, 2u);
    }
    GridHeader h;
    assert(Header(v.data(), v.size(), h));
    assert(h.cells == 8);
    assert(!Header(v.data(), 35, h));
    assert(Header(v.data(), v.size(), h));
    assert(ExactRaw(h, 60, 3));
    assert(!ExactRaw(h, 59, 3));
    // Four 2-pixel rows, each one compressed RGB run.
    const uint8_t runs[] = {129,1,2,3, 129,4,5,6, 129,7,8,9, 129,10,11,12};
    assert(MatchesRGBRuns(runs, sizeof runs, 8, 2));
    assert(!MatchesRGBRuns(runs, sizeof runs-1, 8, 2));
    assert(!MatchesRGBRuns(runs, sizeof runs, 4, 2));
    assert(!MatchesRGBRuns(runs, sizeof runs, 8, 1));
    const uint8_t literal[] = {1,1,2,3,4,5,6};
    assert(MatchesRGBRuns(literal, sizeof literal, 2, 2));
    assert(!MatchesRGBRuns(literal, sizeof literal, 2, 1));
    WriteWord(v.data()+24, 0xffffffffu);
    assert(!Header(v.data(), v.size(), h));
    WriteWord(v.data()+24, 2);
    WriteWord(v.data()+12, 0x7f800000u); // infinity
    assert(!Header(v.data(), v.size(), h));
    return 0;
}
