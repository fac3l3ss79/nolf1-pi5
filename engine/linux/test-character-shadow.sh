#!/usr/bin/env bash
# Standalone regression test; no original game data or GLES driver needed.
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
    -Iengine/world -Iengine/model -Iengine/render -Iengine/kernel/io \
    engine/linux/test-character-shadow.cpp engine/world/ltworldcollide.cpp \
    engine/world/ltworld.cpp engine/render/lt3d.cpp -Wl,--gc-sections -o "$T/test-character-shadow"
"$T/test-character-shadow"
