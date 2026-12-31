#!/usr/bin/env bash
# No original game data needed.
set -euo pipefail
R="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$R"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
compiler="${CXX:-clang++}"
extra=()
if "$compiler" --version | head -1 | grep -qi clang; then extra+=(-fdeclspec); fi
"$compiler" -std=c++17 -O2 -ffunction-sections -fdata-sections "${extra[@]}" \
    -DNO_PRAGMA_LIBS -D_LITHTECH_ -D_LITHTECH2 -DSTRICT \
    -Iengine/compat -Iengine/compat/include-shims -ILT2/sdk/inc \
    -Iengine/world -Iengine/model -Iengine/render -Iengine/shared -Iengine/kernel/io \
    engine/linux/test-player-resize.cpp engine/world/ltworldcollide.cpp \
    engine/world/ltworld.cpp -Wl,--gc-sections -o "$T/test-player-resize"
"$T/test-player-resize"
