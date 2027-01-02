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

Launch normally, without LT_TWOSIDEDWORLD, to test this correction. Optional
diagnostic controls (restart the game after changing them):

- LT_LADDER_CULL_TRACE=1: list ladder volumes and nearby/named material
  decisions in the terminal at level load.
- LT_LADDER_CULL_TEXTURES=name.dtx,another.dtx: add specific material
  basenames to the exception list, for local testing.
- LT_LEGACY_LADDER_CULL=1: disable the new heuristic.
- LT_TWOSIDEDWORLD=1: existing global diagnostic; still works, but not
  required for the selective correction. Unset it for an isolated test.

Asset-free classifier test:

    c++ -std=c++17 engine/linux/test-ladder-cull.cpp -o /tmp/test-ladder-cull
    /tmp/test-ladder-cull

The actual game's geometry and V3D runtime need a separate in-game check.

## Crosshair diagnostic

If a material-name override does not restore a missing surface, enable the
known working two-sided mode and aim directly at the visible surface from
the side on which it previously disappeared:

    LT_TWOSIDEDWORLD=1 LT_WORLD_PICK_TRACE=1 ./run-rpi5.sh "/path/to/NOLF GOTY" 2>&1 | tee ~/nolf-world-pick.log

Hold the crosshair on a rung for several seconds. The shared software/GPU
probe reports the closest eight world polygon fan intersections (including
backfaces, before plane culling), their exact material, model and surface
indices, signed plane distance, selective-cull membership, PVS visibility
and cached triangle count. A texture containing transparent pixels can
intersect geometrically even at a transparent texel, so aim at a solid
visible portion. The probe does not test texture alpha or model meshes.

One can then test exact world-model-index:surface-index pairs from the log
using LT_LADDER_CULL_SURFACES (comma separated). This explicit diagnostic
takes precedence over the climbing-volume name/proximity heuristics, but
does not bypass normal surface eligibility or hidden-object handling.
Use only for the level where the indices were reported.

The default rendering path is otherwise unchanged; no picks are performed
unless the trace flag is set. Run the independent ray/fan test with:

    c++ -std=c++17 engine/linux/test-world-pick.cpp -o /tmp/test-world-pick
    /tmp/test-world-pick
