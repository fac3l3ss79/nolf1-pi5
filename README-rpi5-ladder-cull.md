# Ladder backface culling

This rendering-only correction addresses missing ladder rungs when viewed
from the opposite side. Global world backface culling remains on by default.

The level's named Ladder container brushes bound the search for visual rungs
and alpha-tested cards, with a small allowance for the separation between
the trigger and visible ladder. Materials with ladder/fire-escape names also
qualify. Sky, invisible surfaces, mirror polygons, and the actual invisible
Ladder volumes are excluded. This is a conservative heuristic, not an
assertion about the original level's actual texture names.

The confirmed fire-escape rung card in Worlds\\m06s01 is also selected by
default. The in-game WORLD-PICK trace identified model
TranslucentWorldModel28, surface 1, with material
Tex\\Trans\\TransMt01\\TrMt0049.dtx and the transparent surface flag.
The isolated 129:1 override restored the rungs from both sides in gameplay.
The default exception checks the level, named model, surface, full material
path and transparency flag, rather than relying on model ordinal 129.
Other transparent materials and levels do not receive this exception.

Two Berlin courtyard lattice covers also render from either side by default.
WORLD-PICK identified TranslucentWorldModel14 and TranslucentWorldModel15,
surface 0, with material Tex/Trans/TransWd01/TrWd0017.dtx and the transparent
surface flag. The isolated 111:0,112:0 override restored the underside in
gameplay. The trace session included m06s03 and m06s02, so the default checks
either of those levels and the exact named brush, surface and full texture
path. Door8 uses the same material but is not selected by this exception.
No other surfaces shared by that material are selected by this rule.

The CPU world draw bypasses its plane test for selected polygons. The cached
opaque GPU draw records an additional opposite-winding triangle only while
hardware backface culling is enabled. Both share the original polygon ID
and lighting/UVs. Dynamic world draws and transparent passes do not submit
duplicates. No collision, movement, or animation code is changed.

Launch normally, without LT_TWOSIDEDWORLD, to test this correction.
LT_LEGACY_LADDER_CULL=1 restores the old culling behaviour; the default
uses the selective correction.

Asset-free classifier test:

    c++ -std=c++17 engine/linux/test-ladder-cull.cpp -o /tmp/test-ladder-cull
    /tmp/test-ladder-cull

The actual game's geometry and V3D runtime need a separate in-game check.
