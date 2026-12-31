# Stage 10D — NPC/cinematic flashlight junction

Requires the Stage 10, 10B and 10C patches. Compatible with the separate
Stage 10/10B/10C default-activation patch, before or after it is applied.

Stage 10C only selected its feathered cap for a wide first-person shaft.
Remote flashlight ribbons still used color operation 4097, so their axial
end retained nonzero additive RGB. The aligned guard's receiving footprint
also had hard near/far axial cutoffs, potentially visible on oblique surfaces.

Stage 10D adds private canvas op 4100 for analytic additive NPC flashlights:
the existing cubic cross-section, widths, tint and gain are preserved; the
last 35% of the projected shaft gets the same smoothstep end fade as Stage
10C. The aligned NPC footprint uses additional smoothstep fades at its
near plane (up to 25% of the ray length, bounded by the lens radius) and the
last 45% of its existing post-hit reach. The hit and central portion of the
footprint are unchanged. The radial falloff, cast ray, light range, light
center, collision, depth testing and AI behavior are unchanged. Both the
software renderer and GLES use the same curves. No new render passes,
textures, ray casts or light objects are introduced.

Enabled under Stage 10 by default (no additional environment variable).
With the separate default patch, all four stages run with no activation
variables. Without that earlier patch, Stage 10 still requires
LT_BEAMFIDELITY=1. For comparisons:
- LT_NPCBEAMCAP=0 restores only the previous NPC shaft and footprint edges.
- LT_BEAMCAP=0 restores both player and NPC hard ends.
- LT_BEAMSHAFT=0 rolls back the wide first-person shaft, but not the NPC fix.
- LT_NPCFLASH_GRADIENT_LEGACY still bypasses the analytic NPC ribbon; aligned
  footprint smoothing is independent of the legacy ribbon selection.

Rebuild the host and game code together (the private footprint structure
has a new field). For example: ./engine/build_linux.sh clean -j 4

Verification: real CPU canvas rasterization, GLES canvas and world shader
compilation/linking, GLES sampling of the actual footprint function,
near plane clipping, existing profiles and rollback switches. The Chile
embassy scene itself needs confirmation on the Pi; scene-depth intersection
can still produce a line if the camera-facing ribbon intersects geometry.
