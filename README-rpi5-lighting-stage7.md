# Lighting Stage 7 — local light occlusion (default)

Builds on lighting Stages 1–6B. This is separate from the port's earlier
Stage 7 texture filtering/AA work. No game assets or gameplay rules changed.

Apply the incremental patch from the repository root, then rebuild:
```sh
git apply --check /path/to/NOLF1-RPi5-Lighting-Stage7-LocalOcclusion.patch
git apply /path/to/NOLF1-RPi5-Lighting-Stage7-LocalOcclusion.patch
git apply --check /path/to/NOLF1-RPi5-Lighting-Stage7-Default.patch
git apply /path/to/NOLF1-RPi5-Lighting-Stage7-Default.patch
./engine/build_linux.sh clean -j 4
```

With the newly built binaries in your game directory, use your normal
launch command and add:
```sh
LT_MODELLOCAL_OCCLUSION_TRACE=1 \
LT_LIGHTTRACE=VIEWMODEL LT_GLES=1 LT_WINDOW=1 LT_REALTIME=1 LT_FULLSCREEN=1 \
./nolf1 2>&1 | tee nolf-local-occlusion.log
```

Default is ON (unset or empty variable). Explicit `LT_MODELLOCAL_OCCLUSION=0`
is the A/B control; `1` explicitly enables it. Unknown non-empty values
retain legacy lighting. No extra variables are needed for normal play;
tracing stays opt-in. The launcher can also be used with the same variables. Filter `[MODELOCC]` in the
log for individual visible/blocked sources and periodic frame ray counts.

- Only lit character and eligible Stage 6B viewmodel candidates.
- Authored static Light/DirLight with ClipLight (SDK default true); ObjectLight
  is exempt unless explicitly requesting clipping. Dynamic lights must carry
  FLAG_CASTSHADOWS; soft effects and flashlight footprints are exempt.
- Fast-light ambient grid, baked lightmap fill, sunlight, world surfaces,
  model materials, attenuation and the gameplay collision API are preserved.
- Only a known solid opaque polygon blocks the finite, inset segment.
  The existing static grid and live solid-brush boxes accelerate the query;
  invisible/transparent/sky faces and unknown moving-brush materials pass.
- At most four rays per model lighting evaluation and 96 across the frame's
  renders. Very short/long/invalid segments and budget exhaustion retain
  legacy lighting. Strongest candidates are considered first.
- This is not a shadow projector, translucent shadow solver, per-vertex
  visibility pass or ambient-grid occlusion fix. A single model/eye sample
  can change abruptly at a shadow boundary. Non-solid geometry and unknown
  brushes do not occlude; material filtering is by authored surface flags,
  not texture alpha. These conservative limitations remain. The Stage 7 playtest exercised the
  real renderer across four levels, with a sampled maximum of 12 of 96 rays
  per frame; this is not a controlled FPS comparison.

Suggested tests: move across a doorway near an authored light; compare
open vs closed; check glass and invisible blockers; repeat in the Morocco
safe house and Berlin at night. Check that daylight still looks the same,
that the weapon stays lit outdoors, and that performance remains acceptable.
If the trace records zero tests, no eligible direct local source was selected
in that sample (ambient-grid sources are not traced). Do not use global
brightness changes to compensate.

CPU regression test (synthetic geometry, no game assets or display):
```sh
CXX=clang++ bash engine/linux/test-model-local-occlusion.sh
```
