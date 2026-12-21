#!/usr/bin/env bash
# Requires clang++, libsdl2-dev, libmpg123-dev, libgles-dev and ffmpeg. No game files needed.
set -euo pipefail
R="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
cd "$R"
"${CXX:-clang++}" -std=c++17 -O1 -pthread -Iengine/compat -Iengine/platform -Iengine/sound -Iengine/render \
    ${NOLF_SDL_CFLAGS:-$(pkg-config --cflags sdl2 libmpg123 glesv2)} \
    engine/linux/smoke-platform.cpp engine/linux/ltwindow_sdl.cpp engine/linux/ltaudio_sdl.cpp \
    engine/linux/ltgles.cpp engine/sound/ltmixer.cpp \
    ${NOLF_SDL_LIBS:-$(pkg-config --libs sdl2 libmpg123 glesv2)} -o "$T/smoke"
ffmpeg -v error -f lavfi -i 'sine=frequency=440:sample_rate=22050:duration=0.25' -ac 1 -c:a libmp3lame "$T/tone.mp3"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy LT_SOFTWARE=1 LT_WINDOW=1 LT_FULLSCREEN=0 "$T/smoke" "$T/tone.mp3"
env -u LT_SOFTWARE SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy LT_GLES=1 LT_WINDOW=1 LT_FULLSCREEN=0 "$T/smoke" "$T/tone.mp3"
