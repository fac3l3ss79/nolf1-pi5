#!/usr/bin/env bash
# No proprietary game data needed. Run from a desktop or with SDL's offscreen
# driver: SDL_VIDEODRIVER=offscreen ./engine/linux/test-gles.sh
set -euo pipefail
R="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
cd "$R"
"${CXX:-clang++}" -std=c++17 -O2 -pthread -Iengine/compat -Iengine/platform -Iengine/render \
    ${NOLF_SDL_CFLAGS:-$(pkg-config --cflags sdl2 glesv2)} \
    engine/linux/smoke-gles.cpp engine/linux/ltwindow_sdl.cpp engine/linux/ltgles.cpp \
    ${NOLF_SDL_LIBS:-$(pkg-config --libs sdl2 glesv2)} -o "$T/smoke-gles"
"$T/smoke-gles"
