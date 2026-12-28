#!/usr/bin/env bash
# No sound card or proprietary assets needed.
set -euo pipefail
R="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
cd "$R"
"${CXX:-clang++}" -std=c++17 -O2 -pthread -Iengine/sound \
    harness/enginetest_mixer.cpp engine/sound/ltmixer.cpp -o "$T/mixer"
"$T/mixer"
"${CXX:-clang++}" -std=c++17 -O2 -pthread -Iengine/sound \
    engine/linux/smoke-audio-dsp.cpp engine/sound/ltmixer.cpp -o "$T/dsp"
"$T/dsp"
