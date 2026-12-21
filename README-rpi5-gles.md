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
