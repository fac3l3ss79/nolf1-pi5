#!/usr/bin/env bash
# No game data, display, SDL, or audio libraries needed.
set -euo pipefail
R="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
cd "$R"
"${CXX:-clang++}" -std=c++17 -O2 -fsigned-char -pthread -DNO_PRAGMA_LIBS -D_LITHTECH_ -D_LITHTECH2 -DSTRICT \
    -Iengine/compat -ILT2/sdk/inc -Iengine/skeleton -Iengine/kernel/math -Iengine/kernel/record \
    engine/linux/test-transform.cpp engine/kernel/math/ltmathlt.cpp engine/kernel/math/ltmathimpl.cpp \
    LT2/sdk/inc/ltquatbase.cpp engine/skeleton/ltstub.cpp engine/kernel/record/ltrecord.cpp -o "$T/test-transform"
"$T/test-transform"
