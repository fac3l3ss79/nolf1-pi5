#include "../world/ltladdercull.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace LTLadderCull;
    assert(NamedMaterial("Tex\\Berlin\\LADDER01.DTX"));
    assert(NamedMaterial("Tex/Building/Fire_Escape.dtx"));
    assert(!NamedMaterial("Tex/ladder_materials/wood.dtx"));
    assert(!NamedMaterial("Tex/Trans/chainlink.dtx"));
    assert(!NamedMaterial("Tex/wall.dtx"));
    assert(ListedMaterial("Tex/Trans/MT123.DTX", "other.dtx, mt123.dtx "));
    assert(!ListedMaterial("Tex/Trans/MT123.DTX", "mt12.dtx,123.dtx"));
    assert(!ListedMaterial("Tex/Trans/MT123.DTX", nullptr));

    const Box volume = {{-24,0,-12},{24,160,12}};
    const Box rung = {{-20,48,16},{20,54,18}};
    const Box card = {{-20,0,16},{20,160,16}};
    const Box wall = {{-200,0,16},{200,160,16}};
    const Box floor = {{-20,0,-20},{20,0,20}};
    const Box otherLadder = {{100,48,16},{140,54,18}};
    assert(FitsVolume(rung,volume) && NarrowRung(rung));
    assert(FitsVolume(card,volume) && !NarrowRung(card));
    assert(!FitsVolume(wall,volume));
    assert(FitsVolume(floor,volume) && !NarrowRung(floor));
    assert(!FitsVolume(otherLadder,volume));
    assert(!Valid({{0,0,0},{-1,1,1}}));
    assert(!SurfaceEligible(1u<<2));
    assert(!SurfaceEligible(1u<<4));
    assert(SurfaceEligible(1u<<0));
    assert(SurfaceEligible(1u<<3));

    LTWorldModelHeader model{};
    LTWorldPoly poly{};
    model.m_Points.resize(4);
    const float points[][3] = {{-20,48,16},{20,48,16},{20,54,16},{-20,54,16}};
    for (unsigned i=0;i<4;++i)
    {
        for(int k=0;k<3;++k) model.m_Points[i].m_Pos[k]=points[i][k];
        LTWorldPolyVert v{}; v.m_nPoint=i; poly.m_Verts.push_back(v);
    }
    Box b{};
    assert(PolyBox(model,poly,b) && FitsVolume(b,volume) && NarrowRung(b));
    poly.m_Verts.back().m_nPoint=4;
    assert(!PolyBox(model,poly,b));
    poly.m_Verts.resize(2);
    assert(!PolyBox(model,poly,b));
    puts("PASS: named ladder materials, spatial containment, narrow rungs, exclusions and malformed polygons");
}
