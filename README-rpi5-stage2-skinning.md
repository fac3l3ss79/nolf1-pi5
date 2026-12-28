### Stage 2 – VideoCore-friendly GPU skinning

The original GLES shader pulls mesh and bone data from four vertex-stage
SSBOs. Drivers exposing fewer than four cannot run that path. The alternative
uses core GLES 3.1 vertex texture fetches: exact packed RGBA32UI mesh data
and RGBA32F bone palettes. The same shader math handles weights, animation,
normal transforms, lighting and UVs in both modes. Large meshes or palettes
that cannot be allocated still take the existing CPU fallback.

* `LT_GLES_SKIN=auto` (default): prefer texture-fetch on V3D/VC4; elsewhere
  prefer SSBO when supported. Try the other GPU implementation if initialization
  fails.
* `LT_GLES_SKIN=texture`: explicitly select texture-fetch, including on drivers
  with no vertex SSBO support.
* `LT_GLES_SKIN=ssbo`: explicitly select the original SSBO approach (if supported).
* `LT_GLES_SKIN=cpu`, `LT_GLES_CPU_SKIN=1` or `LT_GPUSKIN=0`: retain GPU rendering
  with CPU-skinned models. The first two disable shader initialization.
* The startup line `[GLES] skinning backend:` reports which path initialized,
  and the advertised vertex storage and texture limits.

The asset-free test checks both weighted animation with nontrivial
lighting and bind pose, including a palette resize and row-boundary accesses.
On a desktop supporting both modes, run the script once for each:
```bash
SDL_VIDEODRIVER=offscreen LT_GLES_SKIN=texture ./engine/linux/test-gles.sh
SDL_VIDEODRIVER=offscreen LT_GLES_SKIN=ssbo ./engine/linux/test-gles.sh
```
A GPU mode explicitly requested by the test must initialize or the test fails.
Actual V3D performance still needs measurement on the Pi.
