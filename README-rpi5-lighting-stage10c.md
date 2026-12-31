# Lighting Stage 10C — soft shaft-to-spot transition

Apply after Lighting Stage 10 and Stage 10B, with Stage 9 reverted.
Stages 10, 10B and 10C are enabled by default after the separate default
patch is applied. No beam-related environment variables are necessary.

Stage 10B's wide ribbon had zero intensity at its lateral edges, but a
nonzero intensity at its terminal edge. It abruptly added light to one
side of the endpoint pool and not the other, producing a straight line
at the crosshair, particularly on oblique walls and floors.

Stage 10C smoothly feathers that additive contribution over the last
35% of the projected shaft length. The smoothstep response is one before
the transition and approaches zero with zero slope at the end. Working
in projected space prevents a near-camera emitter from compressing a
world-space fade into a barely visible handful of pixels. The private
canvas operation carries the axial coordinate in the otherwise unused
vertex alpha; preweighting by clip.w before clipping cancels perspective
interpolation for that coordinate. The existing premultiplied RGB,
squared lateral gradient, full width, dithering and depth read remain.
The existing ONE,ONE blend preserves destination alpha.
There is no new draw call, depth texture, raycast or shader pass.

The actual endpoint light (world and character illumination) is unchanged.
Only the first-person analytic Stage 10B shaft uses this cap. NPC
flashlights, searchlights, old cubic/legacy ribbons and all gameplay
remain unchanged. The beam is still depth tested: an object cutting
across the shaft before its final section can produce its own silhouette.
This is not a volumetric renderer or a verified D3D pixel match.

## Compare

    LT_GLES=1 LT_WINDOW=1 LT_REALTIME=1 LT_FULLSCREEN=1 ./nolf1

    LT_BEAMCAP=0 LT_GLES=1 LT_WINDOW=1 LT_REALTIME=1 LT_FULLSCREEN=1 ./nolf1

The second command restores the Stage 10B straight terminal edge
without changing width or light placement. LT_BEAMSHAFT=0 disables
Stages 10B/10C, preserving Stage 10. LT_BEAMFIDELITY=0 disables all three.
Test close walls, oblique walls, floors and corners from the same
camera pose. The rollback switches remain available.

## Tests

    g++ -std=c++17 -O2 -Iengine/render -Iengine/compat -Iengine/kernel/tex -Iengine/kernel/res -Iengine/shared -ILT2/sdk/inc engine/linux/test-beam-cap.cpp engine/render/lt3d.cpp -o /tmp/test-beam-cap
    LT_BEAMCAP=1 /tmp/test-beam-cap 1
    LT_BEAMCAP=0 /tmp/test-beam-cap 0
    python3 engine/linux/test-beam-cap-gles.py
    ./engine/build_linux.sh clean -j 4

The optional Python test requires a working surfaceless Mesa EGL/GLES3.1+
driver; it does not require game assets. The CPU test runs without GLES.
