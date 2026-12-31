# Stages 8 and 8B — Character shadow restoration (default-on)

The original Windows renderer exposes circular shadows and a projected-shadow
path. NOLF's normal Advanced Display menu lists None and Circular; Projected
is commented out. The original D3D renderer's console defaults include
`ModelShadowAlpha 230`, `ModelShadowOffset 0.05`,
`ModelShadowProj 0`, and `MaxModelShadows 1`. The client shell saves
`MaxModelShadows` and sets it to zero while in a cinematic.

This stage restores **circular ground/contact shadows** using a generated
soft black alpha mask, not the original texture or an exact reconstruction
of D3D's shadow algorithm. Both GLES and the software renderer use the same
geometry and opacity calculations.

## Enable and test

Start with the usual game command: the shadow feature is enabled by
default (unset or empty `LT_CHARACTER_SHADOWS`, or value `1`).
Optionally add `LT_CHARACTER_SHADOW_TRACE=1` for one diagnostic every 120
main-camera passes. Use `LT_CHARACTER_SHADOWS=0` to skip the shadow pass
and startup configuration recovery; the cinematic state fix remains in place.

Choose **Circular** in the game's Advanced Display shadow setting. Existing
config settings are respected; missing variables receive defaults. Stage 8B
also recovers a stale saved DrawShadows=1/MaxModelShadows=0 pair on startup
and fixes repeated cinematic save/restore. If the setting is None, there
will be no shadows.
Changes to DrawShadows, MaxModelShadows, ModelShadowAlpha and ModelShadowOffset
are sampled live. MaxModelShadows below 1 disables this pass; this includes
cinematics. ModelShadowProj is acknowledged but uses circular fallback in this
stage. Stages 8 and 8B are now enabled by default following Pi 5 gameplay
validation of the opt-in path.

The trace reports active/draw/max/projected/alpha/offset, collision readiness,
eligible actors, ray tests, accepted receiver footprints and emitted triangles.
It reports geometry submission, not the number of GPU pixels visible.

## Behaviour and scope

- Actual CCharacter/Body models only, with the original FLAG_SHADOW bit
  after the model hook; no held-weapon duplicates or first-person viewmodels.
- Uses the collision half-extents (animation dimensions as fallback).
- Downward ground ray, nearest opaque solid static main-world floor;
  invisible/transparent/sky/fullbright receivers are not drawn.
  A non-receiving nearest hit suppresses the shadow rather than projecting
  through it.
- Soft falloff with caster height and camera distance. Only coplanar receiver
  triangles intersecting the footprint are drawn. A normal offset reduces
  Z-fighting. Depth testing remains on, depth writes remain off.
- Up to 32 nearest valid casters evaluated per camera pass; at most 128
  receiver triangles per caster and 4096 candidate triangle entries after
  deduplication. No additional mesh skinning or shadow map, one shared
  64x64 mask texture, 16 opacity steps.
- No changes to the light grid, point/sun illumination, sky, surface
  panning, animation, physics, or materials.
- Conservative initial scope: no projected silhouettes or directional
  shadows, no cast shadow onto moving brushes, props or terrain meshes,
  no reflection pass, no crossing non-coplanar steps, no first-person or
  self-shadow pass. Off-screen culled casters are not processed.

## Regression test

```sh
CXX=g++ bash engine/linux/test-character-shadow.sh
```

This tests the setting gates, height/distance fade, radial mask, clipping,
sloped and parallel surfaces, the actual collision-grid floor selection,
non-receiver material rejection, same-world readiness and CPU depth/blend
behaviour. It requires no game data. For gameplay test, use a visible NPC
standing on the main world floor (not a cinematic), walk from bright to
dark areas, check stairs and edges, then check Berlin at night and compare
with `LT_CHARACTER_SHADOWS=0`. The opt-in version was validated in-game;
verify a normal launch without the override after applying the default patch.
