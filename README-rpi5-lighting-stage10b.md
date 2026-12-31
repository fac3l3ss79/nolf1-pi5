# Lighting Stage 10B — wider first-person flashlight shaft

Apply **after** Lighting Stage 10 — Beam Fidelity (Stage 9 remains reverted).
No README.md edit, no server/gameplay modifications. Stage 10B follows
Stage 10 activation; after the separate default patch, both are on by default.

## What changes

The old analytic shaft covered only 65% of the diameter of the receiving
pool on many hits. Its cubic feather also made the effective visible width
narrow, and the .82 -> .16 longitudinal fade hid the broad far end.
The new first-person shaft spans 100% of the hit light's diameter (minimum
lens width retained), uses the same squared radial falloff as the soft
player endpoint light and changes the longitudinal gain to .52 -> .38.
The projected near width is capped at 48% of the end width. The shaft
widens toward the hit, with no extra mesh, draw pass, texture, world
illumination, ray cast, or shadow effect. The established source colour,
premultiplied FLBeamAlpha, additive blend, depth read, depth write off,
near-plane clipping and stable spatial rounding remain in place.
On a miss there is no new point light and the previous width calculation
is retained. NPC flashlights and searchlight geometry are untouched.
CPU and GLES share the squared formula; the old cubic mode is unchanged.

This is a targeted visual approximation, not a pixel match of the original
Windows D3D renderer. The original game-side configuration supplies a
textured additive ribbon ("fxtest42.dtx"), widths and alpha, with a spherical
light at the hit. No original Windows renderer source or matching capture
was available. A sphere intersecting an angled wall can produce an oblique
pool; a single camera-facing ribbon matches the pool's cross-section,
not its complete 2D silhouette. No volumetric scattering is introduced.

## Run

    LT_GLES=1 LT_WINDOW=1 LT_REALTIME=1 LT_FULLSCREEN=1 ./nolf1

Compare against Stage 10 (original narrow shaft, same receiving pool):

    LT_BEAMSHAFT=0 LT_GLES=1 LT_WINDOW=1 LT_REALTIME=1 LT_FULLSCREEN=1 ./nolf1

Optional width adjustment: LT_BEAMSHAFT_FILL=.90 (valid .65 to 1.0,
default 1.0). LT_PLAYERFLASH_BEAM_GAIN still scales shaft brightness.
LT_BEAMFIDELITY=0 disables Stage 10 and 10B/10C. Stage 10C softens the endpoint by default; LT_BEAMCAP=0 restores the previous cap for comparison.

## Verification

    g++ -std=c++17 -O2 -Iengine/render engine/linux/test-beam-shaft.cpp -o /tmp/test-beam-shaft
    LT_BEAMSHAFT=1 /tmp/test-beam-shaft 1
    LT_BEAMSHAFT=0 /tmp/test-beam-shaft 0
    ./engine/build_linux.sh clean -j 4

On Pi 5, compare the same save/pose looking at a flat wall, then at the
ground and an oblique wall. Confirm a broader, soft distal shaft while
the lit pool itself is unchanged. Check close walls for a hard cap,
depth clipping and foreground glare. Measure FPS with tracing off.
Enable LT_FLASHTRACE=1 for [BEAM10B-SHAFT] width/poolDiameter and
[FLASH-PROFILE] near/far half-width diagnostics. Do not compare FPS
with verbose tracing enabled.
