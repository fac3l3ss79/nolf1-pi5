# Lighting Stage 11 — final calibration (default-on)

This stage follows the lighting stages, not the unrelated native launcher
roadmap. The integrated version includes Stage 10/10B/10C and Stage 10D
(NPC/cinematic shaft end). Stage 11 does not modify flashlight, searchlight,
shaft geometry or window/reflection paths directly.

## What changes

* GLES already applies a hue-preserving peak cap to scaled baked lightmaps.
  Stage 11 shares the cap settings with the software rasterizer and the
  character deficit fill. The software cap is applied before texture
  modulation, just as in the GLES shader. The character ambient target is
  still limited to 1 (even with a world cap >1), but its RGB ratios are
  preserved instead of individually clipping channels. Existing ambient
  samples, direct lights, dynamic lights and sun-visibility tests stay intact.
* Existing console controls LightSaturate, Saturate and ModelAdd can now
  update at RenderCamera time, including in cinematics. Invalid or missing
  live values retain the last settings. The existing clamp on ModelAdd,
  legacy saturated/unsaturated lightmap factors and LT_LMSCALE override remain.
* No additional lighting samples/rays or render passes. No changes to
  gamma, postprocess, engine simulation, AI or visibility rules.
* The supplied original d3d.ren supports the existing Saturate and
  LightSaturate calculations (registered defaults 0 and 1.0; the shipped
  game configuration uses 1 and 0.5). Its Gamma variable defaults to 100;
  that alone does not establish a display transfer function. ModelSaturation
  is used in a conditional renderer path, not a basis for a global boost.
  Therefore no guessed gamma correction or general colour grading is added.

The baseline from earlier stages has been tuned for Raspberry Pi. This is
a consistency correction, not proof of pixel-identical Windows graphics.
Matched Windows/Pi gameplay screenshots were not available to establish
an exact gamma or global ambient/direct balance. The ambient grid is an
approximation; existing sunlight transitions are intentionally unchanged
until measured. Stage 9 remains reverted.

## Test

Run your usual command; Stage 11 is enabled by default. Set
LT_LIGHTCAL_TRACE=1 to log calibration controls. LT_LIGHTCAL=0 disables
Stage 11's CPU, model-fill and live-control changes, retaining the already
published GLES highlight protection. LT_LM_HIGHLIGHT_CAP keeps the existing
meaning (1 by default, 0 disables protection, 1..2 permits a higher world
peak). The Stage 10 defaults require no activation variables. The Pi 5
gameplay and Windows comparison still need visual verification.

Inspect M01 Morocco (sunlit versus shaded actors and viewmodel), Berlin
night street and nightclub (warm/cool pools, faces), flooded ship and wet
alley (flashlight), Chile embassy cinematic (NPC flashlight and faces).
Compare the same camera pose, time, game gamma, FOV, graphics settings
and lighting state. Keep HUD/letterboxing and moving objects out of
measurement regions. In particular check that the Stage 10D seam fix
still works. For transitions, inspect adjacent frames as well as stills.
Check FPS on the Pi in the same scene.

For matched captures with the same aspect ratio, the included optional
Python script (Pillow required, e.g. Debian python3-pil) measures region
RGB/luminance, 10th/90th percentile luminance, saturation and dark/bright
pixel fractions. Coordinates are normalized to the whole screenshot;
choose equivalent regions for the actual view.

    python3 engine/linux/lighting-calibrate.py windows.png pi.png \
        --region wall:0.15,0.3,0.2,0.2 --region actor:0.55,0.35,0.1,0.2

The metrics are display-referred, not linear scene radiance. They cannot
recover a hardware gamma ramp or distinguish lighting from surface changes
without matched content. The script does not change any game settings.

## Regression tests

    c++ -std=c++17 -O2 -Iengine/render -Iengine/world \
        engine/linux/test-light-calibration.cpp engine/render/lt3d.cpp -o /tmp/lightcal
    env -u LT_LIGHTCAL /tmp/lightcal 1 1
    LT_LIGHTCAL=0 /tmp/lightcal 0 1
    LT_LIGHTCAL=1 /tmp/lightcal 1 1
    LT_LIGHTCAL=1 LT_LM_HIGHLIGHT_CAP=0 /tmp/lightcal 1 0
    LT_LIGHTCAL=1 LT_LM_HIGHLIGHT_CAP=2 /tmp/lightcal 1 .5

The tests use synthetic lightmaps and the actual software triangle
rasterizer. They cover old and new RGB maths, cap handling, deficit
semantics and live-input parsers. Full visual and performance verification
on Pi 5 and comparison to Windows require real gameplay captures.
