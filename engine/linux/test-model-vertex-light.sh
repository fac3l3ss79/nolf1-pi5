#!/usr/bin/env bash
# Synthetic math + real CPU triangle path; no game data or display needed.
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
    engine/linux/test-model-vertex-light.cpp engine/model/ltmodeldraw.cpp \
    engine/model/ltabc.cpp engine/render/lt3d.cpp -Wl,--gc-sections -o "$T/test-model-vertex-light"
env -u LT_NOBIASNORM -u LT_NOSKINNORMAL -u LT_NOBINDINVERSE -u LT_SKINPERCORNER \
    -u LT_HIDEPIECE "$T/test-model-vertex-light"
env -u LT_NOBIASNORM -u LT_NOSKINNORMAL -u LT_NOBINDINVERSE -u LT_HIDEPIECE \
    LT_SKINPERCORNER=1 "$T/test-model-vertex-light"
env -u LT_MODELVERTEXATTEN "$T/test-model-vertex-light" .25
for p in '0 0' '.5 .5' '1 1' '-1 0' '5 1' 'nan .25' 'junk .25' '0.5x .25'; do
    read -r value expected <<< "$p"
    LT_MODELVERTEXATTEN="$value" "$T/test-model-vertex-light" "$expected"
done
