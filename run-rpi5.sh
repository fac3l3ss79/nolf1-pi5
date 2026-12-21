#!/usr/bin/env bash
# Start the native Linux build from a private writable profile, not the game data.
set -euo pipefail
R="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="${NOLF_BIN:-$R/build-linux/nolf1}"
[[ -x "$BIN" ]] || { echo "Build first: $R/engine/build_linux.sh" >&2; exit 1; }
BIN="$(realpath "$BIN")"
PROFILE="${NOLF_PROFILE:-${XDG_DATA_HOME:-$HOME/.local/share}/nolf1}"
mkdir -p "$PROFILE"
PROFILE="$(realpath "$PROFILE")"
export LT_CONFIGDIR="${LT_CONFIGDIR:-$PROFILE}"
mkdir -p "$LT_CONFIGDIR"
export LT_CONFIGDIR="$(realpath "$LT_CONFIGDIR")"
# Accept one installed GOTY folder or several copied disc directories. If
# NOLF_GAME_DIR is explicitly supplied, keep its ordering.
if [[ $# -gt 0 ]]; then
    NOLF_GAME_DIR="$(python3 "$R/engine/linux/find-game-data.py" "$PROFILE" "$@")"
    export NOLF_GAME_DIR
elif [[ -z "${NOLF_GAME_DIR:-}" ]]; then
    printf 'Usage: %s "/path/to/installed/NOLF GOTY"\n' "$0" >&2
    printf 'Or provide multiple directories containing the copied GOTY data.\n' >&2
    exit 2
fi
# Case-sensitive Linux paths can have spaces; preserve the quoted list.
export LT_WINDOW=1 LT_REALTIME=1
# Native GLES by default. LT_SOFTWARE=1 (or LT_GLES=0) restores the CPU.
export LT_GLES="${LT_GLES:-${LT_METAL:-1}}"
export LT_GPU_SCALE="${LT_GPU_SCALE:-0.75}"
export LT_GPU_MAX_HEIGHT="${LT_GPU_MAX_HEIGHT:-1080}"
if [[ "${LT_GLES}" == 0 ]]; then export LT_SOFTWARE=1; fi
export LT_SCREEN="${LT_SCREEN:-640x480}"
export LT_FULLSCREEN="${LT_FULLSCREEN:-1}"
# Desktop fullscreen scales the small internal framebuffer. Keep bilinear
# filtering, but avoid the costly additional samples of 4x aniso/trilinear.
if [[ "${NOLF_QUALITY:-balanced}" != high ]]; then
    export LT_ANISO="${LT_ANISO:-1}"
    export LT_NOTRILINEAR="${LT_NOTRILINEAR:-1}"
    export LT_FASTMIP="${LT_FASTMIP:-1}"
    export LT_RENDER_SCALE="${LT_RENDER_SCALE:-0.75}"
fi
# Keep the server module beside the selected executable.
export NOLF_SERVER="${NOLF_SERVER:-$(dirname "$BIN")/libnolfobject.so}"
[[ -f "$NOLF_SERVER" ]] || { echo "Missing native server module: $NOLF_SERVER" >&2; exit 1; }
export NOLF_SERVER="$(realpath "$NOLF_SERVER")"
cd "$PROFILE"
printf 'Game data: %s\nProfile: %s\nRender size: %s\n' "$NOLF_GAME_DIR" "$PROFILE" "$LT_SCREEN"
exec "$BIN"
