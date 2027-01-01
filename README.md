# NOLF1 Pi 5

Native ARM64 Linux port of *The Operative: No One Lives Forever* (Game of the Year Edition) for Raspberry Pi 5, based on [MatzeLoCal/NOLF1](https://github.com/MatzeLoCal/NOLF1).

The upstream Metal renderer has been adapted to OpenGL ES 3.1 for the VideoCore VII GPU. This is a work in progress, not an official release of the game.

## Screenshots

Gameplay and cinematic screenshots captured on Raspberry Pi 5 during development, followed by two screenshots from the upstream macOS port.

| Morocco — rooftops | UNITY headquarters |
| --- | --- |
| [![Morocco rooftops](screenshots/pi5-morocco-rooftops.webp)](screenshots/pi5-morocco-rooftops.webp) | [![UNITY headquarters interior](screenshots/pi5-unity-headquarters.webp)](screenshots/pi5-unity-headquarters.webp) |
| **Morocco (upstream)** | **Splash screen (upstream)** |
| [![Morocco](screenshots/marrakech.png)](screenshots/marrakech.png) | [![Splash screen](screenshots/splash.png)](screenshots/splash.png) |

## Features

- Native ARM64 build on Raspberry Pi OS / Debian 12 (Bookworm), without Wine or CPU emulation.
- SDL2 window, input and audio; fullscreen and widescreen display support.
- OpenGL ES 3.1 hardware renderer, separate 3D resolution scaling, and a software-rendering fallback.
- Restored sky objects, moon and water reflections, snow and other particle effects, flashlight beam and intro credits.
- Selective two-sided rendering for the rotating UNITY logo and smoother continuous gray smoke.
- Progressive, soft flashlight beams for the player and NPCs, with continuous gradients and distance-dependent illumination.
- Improved model lighting, translucency, scripted brush colour/indicator lights, environmental reflections and additive flares.
- More reliable mouse capture, movement unlock, interaction feedback and paginated intelligence messages.
- Improved dialogue skipping, attachment visibility/transforms, and character animation cross-fades.
- Monotonic, capped frame timing; continuous skeletal sampling and animation-key playback; pose-aware animated visibility bounds and moving hitbox alignment.
- Optional bidirectional cinematic-cue synchronisation for scripted actor entrances, without visibility holds or changes to widescreen projection.
- Removed the port's temporary cinematic actor-hiding mechanism; cutscene visibility follows the game's normal object flags and scripted movement.
- More robust character hitbox ownership and restoration, death reactions and mission-failure recovery.
- Security-camera line-of-sight and detection timing repairs, preserving authored difficulty settings.
- Time-based BSP texture panning for level-authored scrolling surfaces; retains GPU caching for static geometry.
- Optional VideoCore-friendly skinning, planar-reflection scaling, filtering/MSAA, atmospheric effects, particle ordering and spatial audio controls.
- Native graphical launcher (`launch-rpi5.py`) alongside the existing shell launcher.

## Requirements

- Raspberry Pi 5 running Raspberry Pi OS Bookworm **64-bit** with a working Mesa V3D driver.
- Your own legally obtained installation of NOLF GOTY. Original game archives must be provided separately.

## Build

Clone into a path without spaces.

```bash
sudo apt update
sudo apt install git clang build-essential pkg-config python3 libsdl2-dev libmpg123-dev libgles-dev libegl-dev

git clone https://github.com/fac3l3ss79/nolf1-pi5.git
cd nolf1-pi5

CC=clang CXX=clang++ \
NOLF_EXTRA_FLAGS="-mcpu=cortex-a76" \
NOLF_OPT="-O2 -g1" \
./engine/build_linux.sh clean -j 4
```

This builds `build-linux/nolf1` and `build-linux/libnolfobject.so`.

## Play

Point the launcher at the actual installed GOTY game directory:

```bash
./run-rpi5.sh "$HOME/Jogos/No One Lives Forever"
```

The launcher stores writable configuration separately from the original game data. For an existing installation, you can also copy the two built binaries together into the game directory and use `LT_WINDOW=1 LT_REALTIME=1 LT_GLES=1 LT_FULLSCREEN=1 ./nolf1` there.

## Performance

Start with the launcher's balanced settings. Try a smaller internal 3D target and reflection cap if performance is limited:

```bash
LT_GPU_SCALE=0.667 LT_GPU_REFLECTION_MAX=768 \
LT_PASSTIME=1 LT_PACETRACE=1 \
./run-rpi5.sh "$HOME/Jogos/No One Lives Forever" 2>&1 | tee nolf-performance.log
```

The log should report OpenGL ES 3.1 or later and V3D, rather than llvmpipe. Use `LT_GPU_SCALE=1` for full output resolution (subject to the height cap), or `LT_FULLSCREEN=0` for windowed mode. See [the GLES guide](README-rpi5-gles.md) for additional controls and regression tests.

## Status

The consolidated source integrates the latest compatibility patches into the
engine, rather than requiring users to apply individual patches. Superseded
variants and the earlier experimental Stages 1 and 4 are not included.

The combined source has passed asset-free checks for animation continuity, model
transparency, flashlight geometry, intelligence-message layout, attachment
transforms, audio and launcher behaviour; all combined GLES shader variants
compiled and linked in a desktop Mesa OpenGL ES context. The latest full ARM64
build, GLES draw tests on V3D and mission-by-mission gameplay still require
validation on Raspberry Pi 5. Some rendering improvements are approximations
of the original renderer and can be compared using the documented legacy
switches.

### Additional performance and troubleshooting controls

- `LT_GLES_SKIN=cpu` selects CPU model skinning, useful if GPU skinning is slower
  on the Pi. See [Stage 2](README-rpi5-stage2-skinning.md).
- `LT_GPU_REFLECTION_SCALE=0.75` and `LT_GLES_LEGACY_REFLECTIONS=1` tune or
  disable reflection optimizations. See [Stage 3](README-rpi5-stage3-reflections.md).
- [Atmospheric lighting](README-rpi5-stage5-atmosphere.md),
  [particle sorting](README-rpi5-stage6-particles.md),
  [filtering and MSAA](README-rpi5-stage7.md),
  [spatial audio](README-rpi5-stage8.md),
  [engine transforms](README-rpi5-stage9-engine.md), and
  [graphical launcher](README-rpi5-stage10-launcher.md).
- Cinematic continuity: adaptive animation transitions (A2), automatic and extended cue alignment (A4a), and bounded first-presentation protection (A4b) are enabled by default.
  `LT_CINEADAPTIVE=0`, `LT_CINECUE_AUTO=0`, `LT_CINECUE_EXTENDED=0`, or `LT_CINEA4B=0` disable the corresponding improvements for comparison.
  First-camera teleport deferral remains opt-in (`LT_CINECUE_AUTOSTART=1`); the default does not defer these teleports.
  A4b may retain the prior presented frame for up to 240 ms while a qualifying cinematic entrance settles; it does not pause simulation or alter authored visibility.
  A3 remains experimental (`LT_CINEA3=1`). Optional diagnostics: `LT_CINEA1_TRACE=1`, `LT_CINECUE_AUTO=trace`, and `LT_CINEPOSETRACE=<actor-name-substring>`.
- `LT_LEGACYANIMBOUNDS=1` selects legacy animated-model culling for comparison, and `LT_LEGACYCLOCKCATCHUP=1` restores the previous clock behaviour for diagnostics.
- `LT_LEGACYPOSEBOUNDS=1` restricts pose-dependent hitbox expansion to cover as before.
- `LT_LEGACYANIMFADE=1` restores the old single-key animation fade for
  comparison when investigating cinematic transitions.
- `LT_SURFACEPAN_SCALE=0` disables BSP panning for comparison.
  The default is 1, using authored editor texels per second normalized by the texture dimensions.
  The default direction is corrected for texture-origin motion (verified in the Morocco Scene 3 driving cutscene).
  Signed fractional values adjust speed; negative values reverse the corrected direction.
  `LT_SURFACEPAN_LEGACY=1` restores the previous repeats-per-second interpretation for diagnostics only.
  `LT_SURFACEPAN_TRACE=1` logs the level's authored pan records, scale and units at load time.
  The original DX renderer's exact speed units have not been independently measured.

## Credits and game data

Thanks to Matthias Schonder ([MatzeLoCal/NOLF1](https://github.com/MatzeLoCal/NOLF1)) and the original NOLF and LithTech developers. The upstream history, macOS code, [original README](README-upstream.md) and [upstream engine deviations](DEVIATIONS.md) are retained.

The Raspberry Pi changes do not add commercial game archives or distribute a playable copy of the game. Use your own legally obtained game data. No One Lives Forever, The Operative, LithTech and associated marks belong to their respective owners.

### Lighting fidelity (Stages 1–8B, 10–11)

The lighting sequence is separate from the earlier renderer/launcher stage
numbers. It integrates live baked-ambient sampling, posed model lighting,
ambient-grid deficit correction, authored sunlight on actors and the
viewmodel, bounded local-light occlusion, circular character shadows, and
the improved flashlight/searchlight and soft beam junctions (10–10D).
Lighting Stage 9's extended per-vertex eligibility experiment was reverted;
the earlier per-vertex attenuation support remains.

Stage 11's shared lightmap highlight correction and live renderer calibration
are enabled by default. See [Stage 11](README-rpi5-lighting-stage11.md),
[Stage 7](README-rpi5-lighting-stage7.md),
[Stages 8/8B](README-rpi5-lighting-stage8.md), and
[Stage 10D](README-rpi5-lighting-stage10d.md) for the diagnostic controls.
Use `LT_LIGHTCAL=0` to disable Stage 11's changes (the prior GLES cap remains)
and `LT_LIGHTCAL_TRACE=1` for calibration diagnostics. No activation variables
are required for normal lighting stages. Original Windows colour/gamma
equivalence and Raspberry Pi 5 performance still need real-game verification.
