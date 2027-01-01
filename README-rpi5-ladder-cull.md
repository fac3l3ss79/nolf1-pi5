# Ladder backface culling

This rendering-only correction addresses missing ladder rungs when viewed
from the opposite side. Global world backface culling remains on by default.

The level's named Ladder container brushes bound the search for visual rungs
and alpha-tested cards, with a small allowance for the separation between
the trigger and visible ladder. Materials with ladder/fire-escape names also
qualify. Sky, invisible surfaces, mirror polygons, and the actual invisible
Ladder volumes are excluded. This is a conservative heuristic, not an
assertion about the original level's actual texture names.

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
