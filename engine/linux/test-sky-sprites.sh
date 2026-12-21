#!/usr/bin/env bash
# Run after build_linux.sh, with a matching native build. No game assets.
set -euo pipefail
R="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$R"
O="${NOLF_OBJ:-$R/build-linux/obj}"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
[[ -f "$O/libs/ltworldrender.o" ]] || { echo "Build the native engine first." >&2; exit 1; }
objs=()
for f in "$O"/{libs,support,compat,csh,shared_csh}/*.o; do
    [[ "$f" == */nolf1_main.o ]] || objs+=("$f")
done
"${CXX:-clang++}" -std=c++17 -fdeclspec -fsigned-char -pthread -Wno-everything \
    -DNO_PRAGMA_LIBS -D_LITHTECH_ -D_LITHTECH2 -DSTRICT \
    -Iengine/compat -ILT2/sdk/inc -Iengine/world -Iengine/render -Iengine/kernel/io -Iengine/kernel/tex \
    -Iengine/kernel/res -Iengine/model -Iengine/platform -Iengine/libs/mfcstub \
    ${NOLF_SDL_CFLAGS:-$(pkg-config --cflags sdl2 glesv2)} \
    engine/linux/test-sky-sprites.cpp "${objs[@]}" -Wl,--export-dynamic \
    ${NOLF_SDL_LIBS:-$(pkg-config --libs sdl2 glesv2 libmpg123)} -ldl -lm -o "$T/test-sky"
"$T/test-sky" "$T"
