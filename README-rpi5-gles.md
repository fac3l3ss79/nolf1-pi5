# Native OpenGL ES 3.1 backend — Raspberry Pi 5 / Debian 12 ARM64

This is an experimental Linux GPU backend for the MatzeLoCal/NOLF1 port,
built on the upstream Metal scene traversal and GPU API. It does not contain
original game data. Use your existing legally obtained installation.

## Build

The updated Linux build needs SDL2, mpg123 and GLES:

```bash
sudo apt update
sudo apt install clang build-essential pkg-config libsdl2-dev libmpg123-dev libgles-dev libegl-dev
CC=clang CXX=clang++ NOLF_EXTRA_FLAGS="-mcpu=cortex-a76" NOLF_OPT="-O2 -g1" ./engine/build_linux.sh clean -j 4
```

The existing native host and `libnolfobject.so` are rebuilt. Do not mix the
new executable with an older game-directory copy; use the repo launcher.

## Launch

```bash
LT_PACETRACE=1 ./run-rpi5.sh "/path/to/No One Lives Forever" 2>&1 | tee nolf-gles.log
```

Look for `[GLES] OpenGL ES 3.1` or later, a V3D renderer, and `[COMP] compositor on`.
A renderer named llvmpipe is CPU emulation, not Pi hardware acceleration.
The normal GPU path uses the 640x480 UI and a separate 3D framebuffer, scaled
to the output. The GPU composites these without reading the scene back to RAM.

## Controls

| Option | Effect |
|---|---|
| `LT_GPU_SCALE=0.75` | Default 75% per dimension of desktop resolution for the 3D target. |
| `LT_GPU_SCALE=0.5` | Faster GPU profile, 25% of native 3D pixels. |
| `LT_GPU_SCALE=1` | Full output resolution, subject to the height cap. |
| `LT_GPU_MAX_HEIGHT=1080` | Default limit for the internal 3D height; 0 disables it. |
| `LT_GPU_REFLECTION_MAX=1024` | Maximum reflection target dimension; 0 disables its cap. |
| `LT_GPUSKIN=0` | Keep GPU 3D but skin animated meshes on the CPU. |
| `LT_GLES_CPU_SKIN=1` | Skip GPU skinning shader entirely, useful for driver troubleshooting. |
| `LT_COMPOSITOR=0` | Debug path: render in GLES but read back 3D into the CPU UI surface. Slower. |
| `LT_SOFTWARE=1` or `LT_GLES=0` | Restore the previous CPU-rendering path. |
| `LT_FULLSCREEN=0` | Windowed mode. Alt+Enter toggles fullscreen. |
| `LT_GLES_VSYNC=1` | Request vsync instead of relying only on host sleep pacing. |
| `LT_PACETRACE=1` | Report FPS and the longest frame gap. |
| `LT_GLES_TRACE=1` | Report GL errors without the normal message limit. |

If SDL's native Wayland driver fails to create the GLES context, try
`SDL_VIDEODRIVER=x11 SDL_VIDEO_X11_FORCE_EGL=1` before the launcher.
Leave the previous window/cursor and software optimizations in place.

## Asset-free test

```bash
./engine/linux/test-gles.sh
```

On a headless Mesa system:
```bash
SDL_VIDEODRIVER=offscreen MESA_GLES_VERSION_OVERRIDE=3.1 ./engine/linux/test-gles.sh
```

The test exercises actual shaders/FBOs, depth, cutouts, blend modes, static
indexed buffers, lightmaps, fog, env maps, canvas draws, reflections, the
two-layer compositor, dynamic lights, resolution scaling and GPU skinning
when vertex shader storage buffers are supported. The existing
`engine/linux/test-platform.sh` checks the CPU/SDL path (requires ffmpeg).

## Scope

The GLES implementation reuses the upstream world/model pass structure; it
uses separate framebuffer objects and indexed buffers for static geometry,
translates Metal vertex/fragment stages into GLSL ES 310 and uses SSBO-based
skinning where supported. The shader programs require OpenGL ES 3.1, and
render directly through an SDL GLES context. The first implementation uses
single-sample rendering, nearest filtering for cutout textures, and trilinear
filtering for ordinary mipmapped textures. Metal-specific MSAA/alpha-to-
coverage, affine-colour diagnostic mode and GPU command-buffer timing
are not ported. Game assets, world rendering across all missions, and actual
fps on the Raspberry Pi need user validation; the included tests use
synthetic data and do not claim game-wide visual parity.

## Sky, flashlight and particle ordering diagnostics

The renderer now shares the server/client sky definition and registers sky
objects by slot at runtime. Low-alpha BSP textures are blended rather than
discarded by an alpha-test threshold. Ordinary alpha particle systems are
ordered with translucent BSP polygons by view depth (system-centre
approximation); this is not per-pixel order-independent transparency.

The Linux flashlight uses a distance-limited expanding ribbon and offsets
the endpoint point light slightly towards the flashlight when the ray hits
a surface. This is a visual approximation, not a projected spotlight or
volumetric shadow map.

Use these flags for A/B tests:
- `LT_FLASH_LEGACY=1`: restored previous flat flashlight beam and point-light placement.
- `LT_LEGACY_ALPHA_ORDER=1`: restored ordinary particles after the blended brush pass.

To capture sky slots, emitter positions, beam intersections and GPU info:
```bash
LT_SKYTRACE=1 LT_PARTTRACE=1 LT_FLASHTRACE=1 LT_CANVASTRACE=1 \
LT_BRUSHTRACE=1 LT_DYNLIGHTTRACE=1 ./run-rpi5.sh "/path/to/No One Lives Forever" 2>&1 | tee nolf-effects.log
```

`engine/linux/test-sky-sprites.sh` exercises both software and GLES with a
synthetic faint BSP sky layer, a runtime sky definition, and particles behind
a transparent pane. No game assets are used.

## UNITY logo and continuous gray smoke

The two rotating signs in `t01s02` use a local two-sided-world exception.
Global `LT_TWOSIDEDWORLD=1` is no longer needed for these signs.

The harbor's continuous gray smoke texture has a frame-rate-correct burst
clock, resolution-independent size, and overlapping particles with
compensated opacity. Settings for A/B tests:
- `LT_HARBOR_SMOKE_DENSITY=3` (range 1–4)
- `LT_HARBOR_SMOKE_SCALE=1.25` (range 0.5–2)
- `LT_LEGACY_HARBOR_SMOKE=1` restores the previous gray smoke behavior.
- `LT_LEGACY_UNITY_CULL=1` restores previous logo culling.
- `LT_SMOKETRACE=1` logs the chosen smoke parameters.

These changes do not globally retune snow or shower steam. Particle timing
and both sides of the lobby brushes have asset-free regression tests.
