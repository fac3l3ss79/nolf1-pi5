# Lighting Stage 10 — Flashlight and searchlight fidelity

This incremental patch assumes Lighting Stage 9 — Extended per-vertex lighting
has been reversed. Stages 4, 5C, 6/6B, 7 and 8/8B and original surface panning
remain intact. This is not the previous Stage 10 launcher patch.

The original game-side searchlight uses the SearchBeam model, authored scale,
alpha, colour, rotation period and light radius; the ray sets its length and
the light is placed just before the collision endpoint. The flashlight uses
an authored radius range, likewise with an endpoint light. This patch keeps
that architecture. It is not a new long-range volumetric light.

Enabled by default after applying the Stage 10/10B/10C default patch:

    LT_GLES=1 LT_WINDOW=1 LT_REALTIME=1 LT_FULLSCREEN=1 ./nolf1

Use LT_BEAMFIDELITY=0 for the previous Stage 8B behaviour. The option
requires the existing non-legacy flashlight paths for its flashlight changes.
The searchlight's own option is independent of the legacy flashlight options.

- Player flashlight: retain the authored near-field radius as a floor
  alongside the angular profile, rather than reducing a 75-unit light to
  36 units at a short hit. Let the existing soft shaft reach a proportion
  of the lit pool, even when larger than the old shaft-width cap.
  Keep the analytic per-pixel feathering and stable dithering; constrain its
  near width in projected space so the flare does not widen toward the eye.
- Flashlight and searchlight character receivers: explicitly tag actual
  impacts with the ray direction. Use the same endpoint radial falloff
  (and the existing guard footprint mask) as the world. Sample the already
  available conservative posed bounds at the point nearest the endpoint,
  and blend 65% of any positive gain over the origin sample. This helps
  when a collision is near a character's skin but far from its pivot.
  No new per-vertex lighting, per-vertex raycast, shadow map, or draw pass.
  The selected light uses the ray direction rather than an arbitrary
  direction from the hit point into the body. Stage 7's existing shared
  local occlusion budget can reject an obstructed model contribution.
- Searchlights: retain authored beam geometry, alpha, colour and spin.
  Keep the 5-unit endpoint setback, bounded for very short hits, hide a
  zero-length beam, and suppress the otherwise floating endpoint light
  when the ray misses. Restore the authored light radius on the next hit.
  No changes to server-side detection, alarm or other gameplay logic.
- Ordinary lighting, ambient/grid/sun, shadows, surface animation, light
  count limits and FLAG_NOLIGHT / FLAG_ONLYLIGHTWORLD are unchanged.

The profile and posed-box blend are targeted visual approximations, not a
verified pixel match against the original Windows renderer. A conservative
posed box may contain empty corners, and Stage 7's ray budget is finite.
The renderer does not illuminate the entire beam volume: geometry near the
endpoint receives the existing light, as in the original game-side design.
The source is shared by the CPU and GLES renderers.

## Tests

    g++ -std=c++17 -O2 -Iengine/render engine/linux/test-beam-fidelity.cpp -o /tmp/test-beam-fidelity
    env -u LT_BEAMFIDELITY /tmp/test-beam-fidelity 1
    LT_BEAMFIDELITY=1 /tmp/test-beam-fidelity 1
    LT_BEAMFIDELITY=0 /tmp/test-beam-fidelity 0
    CXX=g++ bash engine/linux/test-model-vertex-light.sh

The final command checks that earlier Stage 4 behaviour is still present.
Clean build after patching (private scene light structure changed):

    ./engine/build_linux.sh clean -j 4

Recommended comparisons with default settings and LT_BEAMFIDELITY=0:
- Local flashlight on a wall from several distances, and on an actor.
- NPC flashlight in the Chile intro: confirm the beam aligns and the hit
  actor receives the light rather than remaining dark.
- Berlin searchlight: sweep across a wall and an NPC, and through empty
  space. Check flare, rotating beam, endpoint pool, no stray bright spot,
  and unchanged alarms.
- Compare FPS without verbose tracing; check no changes in ordinary lighting.

To log:

    LT_BEAMFIDELITY=1 LT_FLASHTRACE=1 LT_GLES=1 LT_WINDOW=1 LT_REALTIME=1 LT_FULLSCREEN=1 ./nolf1 2>&1 | tee stage10.log

[BEAM10-FLASH] and [BEAM10-SEARCH] report hit, radius and range information.
Add LT_LIGHTTRACE=<model name substring> to see [BEAM10-MODEL] for sampled
characters. This trace is deliberately not a per-frame FPS benchmark.
