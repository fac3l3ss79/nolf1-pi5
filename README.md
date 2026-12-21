# NOLF1 Pi 5

Native ARM64 Linux port of *The Operative: No One Lives Forever* (Game of the Year Edition) for Raspberry Pi 5, based on [MatzeLoCal/NOLF1](https://github.com/MatzeLoCal/NOLF1).

The upstream Metal renderer has been adapted to OpenGL ES 3.1 for the VideoCore VII GPU. This is a work in progress, not an official release of the game.

## Features

- Native ARM64 build on Raspberry Pi OS / Debian 12 (Bookworm), without Wine or CPU emulation.
- SDL2 window, input and audio; fullscreen and widescreen display support.
- OpenGL ES 3.1 hardware renderer, separate 3D resolution scaling, and a software-rendering fallback.
- Restored sky objects, moon and water reflections, snow and other particle effects, flashlight beam and intro credits.
- Selective two-sided rendering for the rotating UNITY logo and smoother continuous gray smoke.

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

The ARM64 build and synthetic rendering regression tests pass. Raspberry Pi 5 gameplay and the repaired intro effects have been tested by the project maintainer; complete mission-by-mission validation and GPU performance improvements are ongoing. GPU skinning may fall back to the CPU, and the flashlight remains a visual approximation.

## Credits and game data

Thanks to Matthias Schonder ([MatzeLoCal/NOLF1](https://github.com/MatzeLoCal/NOLF1)) and the original NOLF and LithTech developers. The upstream history, macOS code, [original README](README-upstream.md) and [upstream engine deviations](DEVIATIONS.md) are retained.

The Raspberry Pi changes do not add commercial game archives or distribute a playable copy of the game. Use your own legally obtained game data. No One Lives Forever, The Operative, LithTech and associated marks belong to their respective owners.
