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

    // Actual reported surface flags; asset-free positive and negative checks.
    const std::string w = "Worlds\\m06s01";
    const std::string m = "TranslucentWorldModel28";
    const std::string tex = "Tex\\Trans\\TransMt01\\TrMt0049.dtx";
    const unsigned trans = 0x1089;
    assert(ConfirmedRungCard(w,m,1,tex,trans));
    assert(ConfirmedRungCard("WORLDS/M06S01.DAT","TRANSLUCENTWORLDMODEL28",
                             1,"TEX/TRANS/TRANSMT01/TRMT0049.DTX",trans));
    assert(!ConfirmedRungCard("Worlds/m06s02",m,1,tex,trans));
    assert(!ConfirmedRungCard(w,"TranslucentWorldModel29",1,tex,trans));
    assert(!ConfirmedRungCard(w,m,0,tex,trans));
    assert(!ConfirmedRungCard(w,m,1,"Tex/Metal/Mt0110.dtx",trans));
    assert(!ConfirmedRungCard(w,m,1,"Tex/Other/TrMt0049.dtx",trans));
    assert(!ConfirmedRungCard(w,m,1,tex,0x1081));
    assert(!ConfirmedRungCard(w,m,1,tex,trans | (1u<<2)));
    assert(!ConfirmedRungCard(w,m,1,tex,trans | (1u<<4)));

    // Berlin courtyard lattice: the trace session entered both stages.
    // Match the tested pair, not all boards, fences or doors with this DTX.
    const std::string cover = "Tex/Trans/TransWd01/TrWd0017.dtx";
    for (const std::string level : {"Worlds/m06s02", "Worlds/m06s03"})
        for (const std::string brush : {"TranslucentWorldModel14", "TranslucentWorldModel15"})
            assert(ConfirmedCoverCard(level,brush,0,cover,trans));
    assert(ConfirmedCoverCard("WORLDS/M06S02.DAT","TRANSLUCENTWORLDMODEL14",0,
                              "TEX/TRANS/TRANSWD01/TRWD0017.DTX",trans));
    assert(!ConfirmedCoverCard(w,"TranslucentWorldModel14",0,cover,trans));
    assert(!ConfirmedCoverCard("Worlds/m05s05","TranslucentWorldModel15",0,cover,trans));
    assert(!ConfirmedCoverCard("Worlds/m06s02","Door8",2,cover,trans));
    assert(!ConfirmedCoverCard("Worlds/m06s02","Door8",0,cover,trans));
    assert(!ConfirmedCoverCard("Worlds/m06s02","TranslucentWorldModel13",0,cover,trans));
    assert(!ConfirmedCoverCard("Worlds/m06s02","TranslucentWorldModel14",1,cover,trans));
    assert(!ConfirmedCoverCard("Worlds/m06s02","TranslucentWorldModel14",0,tex,trans));
    assert(!ConfirmedCoverCard("Worlds/m06s02","TranslucentWorldModel14",0,
                               "Tex/Other/TrWd0017.dtx",trans));
    assert(!ConfirmedCoverCard("Worlds/m06s02","TranslucentWorldModel14",0,cover,0x1081));
    assert(!ConfirmedCoverCard("Worlds/m06s02","TranslucentWorldModel14",0,cover,trans|(1u<<2)));
    assert(!ConfirmedCoverCard("Worlds/m06s02","TranslucentWorldModel14",0,cover,trans|(1u<<4)));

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
    puts("PASS: named ladder materials, confirmed translucent rung and lattice cover cards, spatial containment, narrow rungs, exclusions and malformed polygons");
}
