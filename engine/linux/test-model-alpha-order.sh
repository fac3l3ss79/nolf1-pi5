#!/usr/bin/env bash
# No game data, SDL, or GPU required.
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
    -Iengine/model -Iengine/render -Iengine/kernel/io \
    engine/linux/test-model-alpha-order.cpp engine/model/ltmodeldraw.cpp \
    engine/model/ltabc.cpp engine/render/lt3d.cpp -Wl,--gc-sections -o "$T/test-model-alpha"
env -u LT_LIGHTONLY -u LT_MODELFACESORT "$T/test-model-alpha"
env -u LT_LIGHTONLY LT_MODELFACESORT=0 "$T/test-model-alpha" legacy
