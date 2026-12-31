// CPU-only regression of the optional runtime table. No game assets needed.
#include "../world/ltmodelambientgrid.h"
#include "../world/ltmodellightfill.h"
#include <cassert>
#include <limits>
#include <cstdio>
using namespace LTModelAmbientGrid;
static bool near(float a, float b) { return std::fabs(a-b) < .001f; }
static void check(Grid& grid, const float* p, float r, float g, float b)
{
    float rgb[3];
    assert(grid.Sample(p,rgb));
    assert(near(rgb[0],r) && near(rgb[1],g) && near(rgb[2],b));
}
int main(int argc, char** argv)
{
    if (argc == 3 && std::strcmp(argv[1], "enabled") == 0)
    {
        assert(Enabled() == (std::strcmp(argv[2], "1") == 0));
        return 0;
    }
    if (argc == 2)
    {
        assert(AllowLocalFill(false));
        assert(AllowLocalFill(true) == (std::strcmp(argv[1], "1") == 0));
        return 0;
    }
    // A weak grid alone should not suppress the live local ambient floor.
    // A stronger grid channel already meets that floor: never add twice.
    // Dynamic lighting is added independently of the static deficit check.
    const float weak[] = {0.24f, 0.26f, 0.32f};
    const float closed[] = {0.225f, 0.25f, 0.315f};
    const float opened[] = {0.305f, 0.33f, 0.375f};
    const float dynamic = 0.3f;
    float fill[3], liveFill[3];
    LTModelLightFill::FillDeficit(weak, closed, 2.f, .8f, fill);
    LTModelLightFill::FillDeficit(weak, opened, 2.f, .8f, liveFill);
    for (int k = 0; k < 3; ++k)
    {
        assert(near(weak[k] + fill[k], closed[k] * 1.6f));
        assert(near(weak[k] + liveFill[k] + dynamic, opened[k] * 1.6f + dynamic));
        assert(liveFill[k] > fill[k]);
    }
    const float strong[] = {.7f, .8f, .9f};
    LTModelLightFill::FillDeficit(strong, opened, 2.f, .8f, fill);
    for (float v : fill) assert(v == 0.f);
    const float dark[] = {0.f, 0.f, 0.f};
    LTModelLightFill::FillDeficit(weak, dark, 2.f, .8f, fill);
    for (float v : fill) assert(v == 0.f);
    LTModelLightFill::FillDeficit(weak, opened, 2.f, 0.f, fill);
    for (float v : fill) assert(v == 0.f);

    assert(Spacing(nullptr) == 250.f);
    assert(Spacing("AmbientLight 43 43 53;LightTableRes 500;") == 500.f);
    assert(Spacing("LightTableRes nan") == 0.f && Spacing("LightTableRes -1") == 0.f);
    const float min[] = {0,0,0}, max[] = {500,500,500}, ambient[] = {20,30,40};
    const float middle[] = {250,250,250}, edge[] = {500,250,250};
    const float half[] = {375,250,250}, outside[] = {99999,250,250};
    const float color[] = {100,200,40};
    Grid grid;
    assert(!grid.Valid());
    assert(grid.Init(min,max,250,ambient));
    assert(grid.Count() == 27);
    check(grid,middle,20,30,40);
    assert(grid.Add(middle,500,color));
    check(grid,middle,120,230,80);
    check(grid,edge,45,80,50);
    check(grid,half,82.5f,155,65);
    check(grid,outside,45,80,50);
    assert(grid.Add(middle,500,color));
    check(grid,middle,220,255,120);
    const float subtract[] = {-500,0,-500};
    assert(grid.Add(middle,500,subtract));
    check(grid,middle,0,255,0);
    // Exact radius contributes nothing.
    assert(grid.Init(min,max,250,ambient));
    assert(grid.Add(middle,250,color));
    check(grid,edge,20,30,40);
    // 8 equal weights; only one corner receives light.
    assert(grid.Init(min,max,250,ambient));
    assert(grid.Add(min,100,color));
    const float eighth[] = {125,125,125};
    check(grid,eighth,32.5f,55,45);
    // Degenerate axes are legal (and must not read beyond the vector).
    assert(grid.Init(min,min,250,ambient));
    assert(grid.Count()==1);
    check(grid,outside,20,30,40);
    const float nan = std::numeric_limits<float>::quiet_NaN(), bad[] = {nan,0,0};
    float out[3];
    assert(!grid.Sample(bad,out));
    assert(!grid.Add(middle,0,color));
    assert(!grid.Add(bad,250,color));
    assert(!grid.Init(min,max,0,ambient) && !grid.Valid());
    assert(!grid.Init(min,max,.0001f,ambient) && !grid.Valid());
    assert(!grid.Init(max,min,250,ambient) && !grid.Valid());
    // Dimensions of the supplied map reports, not scene-specific logic.
    const float m3lo[] = {-2832,-704,-4352}, m3hi[] = {7104,1920,5184};
    assert(grid.Init(m3lo,m3hi,250,ambient));
    assert(grid.Count()==40u*11u*39u);
    const float m1lo[] = {-1808,-384,-2176}, m1hi[] = {4832,1216,3072};
    assert(grid.Init(m1lo,m1hi,250,ambient));
    assert(grid.Count()==27u*7u*21u);
    grid.Clear();
    assert(!grid.Sample(middle,out));
    std::puts("Model ambient grid tests passed");
}
