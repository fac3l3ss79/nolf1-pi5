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
DTX EnvMap links. A trace can diagnose whether a material has such a link.

## Test on Pi

Build as usual; G1 is enabled by default on Linux at strength 0.25
(confirmed visually on Raspberry Pi 5). No environment variables are
needed to enable it. Environment Map must remain enabled in the game.

For an optional diagnostic run:

```bash
env -u LT_NOENVMAP LT_GLASS_REFLECTIONS=1 \
  LT_GLASS_REFLECTION_STRENGTH=0.25 LT_GLASS_TRACE=1 \
  LT_ENVTRACE=1 LT_WORLD_PICK_TRACE=1 \
  ./run-rpi5.sh "$HOME/Jogos/No One Lives Forever" 2>&1 | tee "$HOME/nolf-glass-g1.log"
```

Ensure Environment Map is enabled in the game's advanced display options.
Aim the crosshair at the transparent portion of the affected display case
(not its frame or warning stripe), pause briefly, then move sideways and
look at the pane from another angle. Repeat on another glass pane if
possible. The existing world-pick diagnostic is sampled every 0.75 seconds.
It lists geometrical hits, not alpha-aware pixel hits.

```bash
grep -E 'client entering|\[GLASS-REFLECT\]|\[GLASS-PICK\]|\[ENV\]' "$HOME/nolf-glass-g1.log" | sort -u
```

* linked-env=1, applied=1: the additional layer has a loaded texture.
* linked-env=0: no loaded authored link was found; do not assume a material
  is reflective simply because it has a glass filename.
* env-enabled=0: enable Environment Map and unset LT_NOENVMAP.
* glass-path=0: G1 has not selected this material.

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
