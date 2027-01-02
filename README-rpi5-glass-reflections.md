# Glass reflections — Stage G1 (enabled by default on Linux)

The existing world environment mapping path attaches DTX EnvMap links only
to opaque texture variants, and the renderer disables that path for the
ordered transparent pass. G1 adds an additional view-dependent reflection
layer on ordinary alpha-blended world brush polygons whose DTX is in
Tex/Glass/ and whose original opaque cache entry has a loaded EnvMap link.
No external assets, full-scene reflection targets, shader changes, or
collision changes are required.

The base glass retains its original tint, texture, alpha, UVs and order.
The added layer reuses the linked environment texture, computes its UVs
with the existing world EnvCoords function (including moving-brush local
eye transforms), uses source-over blending, tests depth, and never writes
depth. It also honors the brush object alpha, the environment map graphics
option and LT_NOENVMAP. It uses a small independent coverage for transparent
glass, not the opaque environment pass's base-alpha reflectivity formula.
The layer is a view-dependent environment-map approximation, not a
true planar reflection. Ordinary sprites, water,
mirrors, non-glass textures and additive indicators are excluded.

The renderer does not supply reflection images for materials without
DTX EnvMap links.

## Test on Pi

Build as usual; G1 is enabled by default on Linux at strength 0.25
(confirmed visually on Raspberry Pi 5). No environment variables are
needed to enable it. Environment Map must remain enabled in the game.

Aim at the transparent portion of a display case, then move sideways and
check that reflections change with viewing angle without hiding the contents.

LT_GLASS_REFLECTION_STRENGTH is 0..0.5, default 0.25.
Set LT_GLASS_REFLECTIONS=0 for the previous appearance, or unset it
to restore the new default.
No prior smoke tuning or reflection defaults are modified.

Asset-free regression:

```bash
c++ -std=c++17 -O2 engine/linux/test-glass-reflection.cpp engine/render/lt3d.cpp -o /tmp/nolf-glass-reflection-test
/tmp/nolf-glass-reflection-test
```

On Linux, verify the default and override in separate processes:

```bash
env -u LT_GLASS_REFLECTIONS /tmp/nolf-glass-reflection-test on
LT_GLASS_REFLECTIONS=0 /tmp/nolf-glass-reflection-test off
LT_GLASS_REFLECTIONS=1 /tmp/nolf-glass-reflection-test on
```
