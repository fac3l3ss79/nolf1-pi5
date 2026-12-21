#!/usr/bin/env bash
# Linux build of the NOLF1 host and its ELF ObjectDLL.
# Source selection follows build_skeleton.sh; no Apple frameworks or Wine.
set -u

R="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
O="${NOLF_OBJ:-$R/build-linux/obj}"
OUT="${NOLF_BIN:-$R/build-linux/nolf1}"
SERVER_OUT="${NOLF_SERVER_OUT:-${OUT%/*}/libnolfobject.so}"
JOBS="${JOBS:-4}"
CXX="${CXX:-clang++}"
CC="${CC:-clang}"
# Use pkg-config on Bookworm, or explicit overrides for cross-build/sysroot.
SDL_CFLAGS="${NOLF_SDL_CFLAGS:-$(pkg-config --cflags sdl2 libmpg123)}"
SDL_LIBS="${NOLF_SDL_LIBS:-$(pkg-config --libs sdl2 libmpg123)}"
while [ $# -gt 0 ]; do
    case "$1" in
        clean) [[ "$O" == "$R/build-linux/obj" ]] || { echo "For custom NOLF_OBJ, remove its contents manually" >&2; exit 2; }; rm -rf "$O"; echo "cleaned $O"; shift ;;
        -j)    JOBS="$2"; shift 2 ;;
        *)     echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done

[[ "$JOBS" =~ ^[1-9][0-9]*$ ]] || { echo "invalid job count" >&2; exit 2; }
command -v "$CXX" >/dev/null && command -v "$CC" >/dev/null || { echo "Install clang first" >&2; exit 1; }
[[ -n "$SDL_LIBS" ]] || { echo "Install libsdl2-dev libmpg123-dev and pkg-config" >&2; exit 1; }
mkdir -p "$(dirname "$OUT")" "$(dirname "$SERVER_OUT")"
# Paths are kept simple because the upstream flags are shell-word lists.
case "$R $O $OUT $SERVER_OUT" in *$'\t'*|*$'\n'*) echo "Whitespace in paths is unsupported" >&2; exit 2;; esac
for p in "$R" "$O" "$OUT" "$SERVER_OUT"; do
    [[ "$p" != *" "* ]] || { echo "Build path contains spaces: $p" >&2; exit 2; }
done
# --- flags ------------------------------------------------------------- //
#
# EVERY ONE OF THESE IS LOAD-BEARING. See HANDOVER.md 3 for the full reasons;
# the short version:
#
#   -iquote (not -I) for the game dirs   NOLF/Shared/unistd.h is a ZERO-BYTE
#                                        file. On -I it shadows the system
#                                        <unistd.h> and silently deletes every
#                                        POSIX declaration.
#   -fdeclspec                           ltserverobj.h's DEFINE_CLASSES() needs
#                                        __declspec.
#   -DSTRICT                             decides WNDPROC vs FARPROC for
#                                        g_pfnMainWndProc; without it
#                                        CallWindowProc does not match.
#   WIN32 / _WINDOWS deliberately UNSET  they come from the .dsp files, which is
#                                        also where every other -D here is from
#                                        (the "Final" configuration).

SYS="-I$R/engine/compat -I$R/engine/compat/include-shims -I$R/LT2/sdk/inc \
 -I$R/LT2/lithshared/incs -I$R/LT2/lithshared/butemgr -I$R/LT2/lithshared/stdlith \
 -I$R/LT2/lithshared/ltguimgr -I$R/LT2/lithshared/lithfontmgr -I$R/LT2/lithshared/lith \
 -I$R/LT2/lithshared/cryptmgr -I$R/LT2/lithshared/mfcstub \
 -I$R/LT2/lithshared/gamespy/gamespyclientmgr -I$R/engine/server -I$R/engine/shared -I$R/engine/skeleton -I$R/engine/generated \
 -I$R/engine/kernel/io -I$R/engine/kernel/record -I$R/engine/kernel/res \
 -I$R/engine/kernel/tex -I$R/engine/kernel/time -I$R/engine/render \
 -I$R/engine/platform -I$R/engine/sound -I$R/engine/model -I$R/engine/kernel/console -I$R/engine/kernel/math -I$R/engine/world"

Q="-iquote$R/NOLF/Shared -iquote$R/NOLF/ObjectDLL -iquote$R/NOLF/ClientShellDLL"

DEF="-DNO_PRAGMA_LIBS -D_NOLFBUILD -D_REZFILE -D_FINAL -DNDEBUG \
 -D_LITHTECH_ -D_LITHTECH2 -DSTRICT"

FLAGS="-std=c++17 -fdeclspec -fPIC -fsigned-char -pthread -Wno-everything ${NOLF_OPT:--O2 -g} ${NOLF_EXTRA_FLAGS:-}"
SYS="$SYS $SDL_CFLAGS"

# ASan: NOLF_ASAN=1 ./build_skeleton.sh   (HANDOVER.md 4.6 -- reach for this
# early; a degenerate backtrace means stop inferring and let ASan name the PC.)
if [ "${NOLF_ASAN:-0}" = "1" ]; then
    FLAGS="$FLAGS -fsanitize=address -fno-omit-frame-pointer"
fi

# --- helpers ----------------------------------------------------------- //

fail=0

# ⚠️ Compiles run in the background, so their exit status cannot reach `fail`
# through a variable -- a subshell's assignment is invisible to the parent.
# Each failed compile touches this file instead. Without it the first symptom
# of a compile error is an undefined symbol at link time, which reads as an
# unrelated problem.
ERRFLAG="$O/.build_failed"
mkdir -p "$O"
# Invalidate old object files if flags or compiler change. Header edits also
# invalidate the object cache; source edits use normal timestamp checks.
STAMP="$O/.flags"
header_hash=$(find "$R/NOLF" "$R/LT2" "$R/engine" -type f -iname '*.h' -print0 | sort -z | xargs -0 sha256sum | sha256sum)
signature="$CXX $CC $FLAGS $DEF $SYS $Q $header_hash"
if [[ ! -f "$STAMP" || "$(cat "$STAMP")" != "$signature" ]]; then
    find "$O" -type f -name '*.o' -delete
    printf '%s\n' "$signature" > "$STAMP"
fi
rm -f "$ERRFLAG"

# Wait until fewer than $JOBS background compiles are running.
throttle() {
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n 2>/dev/null || break; done
}

# compile <src> <objdir> <extra-defines...>
compile() {
    local src="$1" objdir="$2"; shift 2
    local obj="$objdir/$(basename "${src%.*}").o"
    mkdir -p "$objdir"
    # Incremental: skip if the object is newer than the source. Deliberately
    # NOT a real dependency scan -- after any header change, run `clean`.
    if [ -f "$obj" ] && [ "$obj" -nt "$src" ]; then return 0; fi
    throttle
    ( if ! $CXX $FLAGS $DEF $SYS $Q "$@" -c "$src" -o "$obj" 2>"$obj.log"; then
          echo "COMPILE FAILED: $src"
          head -60 "$obj.log"
          rm -f "$obj"                 # never leave a stale object behind
          echo "$src" >> "$ERRFLAG"
      fi
      ) &
}

# dsp_sources <dsp-path> -- the .dsp file list IS the source of truth.
# Six ObjectDLL .cpp files on disk are not in the build (HANDOVER.md 4.2);
# parsing the .dsp excludes them automatically rather than by a hand list.
dsp_sources() {
    grep "^SOURCE=" "$1" | sed 's/^SOURCE=//' | tr -d '\r' \
        | grep -i '\.cpp$' | tr '\\' '/'
}

section() { printf '\n--- %s ---\n' "$1"; }

# --- 1. engine support libraries --------------------------------------- //

section "engine libs"
# ⚠️ SUPPORT libraries go to their OWN directory, separate from the engine.
# ObjectDLL needs them (ButeMgr, RegMgr, CryptMgr, GameSpy, stdlith, mfcstub)
# and must NOT get the engine or the skeleton, which belong to the host. Before
# this split the only way to give the server its libraries was to give it
# everything, which pulled in CreateClientShell and the whole renderer.
for f in "$R"/engine/libs/*/*.cpp; do compile "$f" "$O/support"; done
compile "$R/LT2/sdk/inc/ltquatbase.cpp" "$O/libs"

# The flex/bison AI-animation parser. AnimationLex.cpp and AnimationParse.cpp
# are listed in Object.dsp but do not exist on disk -- they are generated.
# They go to $O/obj, not $O/libs: they are ObjectDLL's, and the client link
# below must not see them (AnimationLex.o calls into CAnimationParser).
for f in "$R"/engine/generated/*.cpp; do compile "$f" "$O/obj"; done

# The real (non-stub) engine subsystems, as they appear. Globbed rather than
# listed so a new subsystem directory needs no build change -- but note the
# depths differ: kernel/ groups by subsystem, render/ and friends do not.
for pat in "$R/engine/kernel/*/*.cpp" "$R/engine/render/*.cpp" \
           "$R/engine/world/*.cpp" "$R/engine/model/*.cpp" \
           "$R/engine/sound/*.cpp" "$R/engine/shared/*.cpp" \
           "$R/engine/server/*.cpp" "$R/engine/platform/*.cpp"; do
    if compgen -G "$pat" > /dev/null; then
        for f in $pat; do compile "$f" "$O/libs"; done
    fi
done

# Linux replacements: SDL2 desktop and audio, libmpg123 RIFF/MP3.
# The complete CPU rasterizer remains in engine/render; Metal is unavailable.
compile "$R/engine/linux/ltwindow_sdl.cpp" "$O/libs"
compile "$R/engine/linux/ltaudio_sdl.cpp" "$O/libs"
compile "$R/engine/linux/ltmetal_unavailable.cpp" "$O/libs"
compile "$R/tool/nolf1_main.cpp" "$O/libs"
LINK_EXTRA="$SDL_LIBS -ldl -lm -pthread"
compile "$R/engine/skeleton/ltstub.cpp"            "$O/libs"
compile "$R/engine/skeleton/skeleton_generated.cpp" "$O/libs"
compile "$R/engine/skeleton/skeleton_host.cpp"      "$O/libs" -D_CLIENTBUILD

wait
mkdir -p "$O/compat"
"$CC" -std=gnu11 -fPIC -pthread ${NOLF_OPT:--O2 -g} ${NOLF_EXTRA_FLAGS:-} \
    -I"$R/engine/compat" -c "$R/engine/compat/windows_compat.c" -o "$O/compat/windows_compat.o" || {
    echo "Win32 compatibility C build failed" >&2; exit 1;
}
# --- 2. ObjectDLL (server flavour) ------------------------------------- //
#
# NOTE the flavour split. Shared/ is compiled TWICE with different defines
# (HANDOVER.md 4.1): CDebrisMgr::CreateDebris and ~43 other symbols exist only
# in the _CLIENTBUILD flavour. Building one set and linking it into both looks
# like several unrelated link failures.

section "ObjectDLL + Shared (server flavour)"
while read -r f; do
    case "$f" in
        ./AnimationLex.cpp|./AnimationParse.cpp) continue ;;   # generated, above
        ../../lt2/*) continue ;;                               # ltquatbase, above
        ../Shared/*) compile "$R/NOLF/Shared/$(basename "$f")" "$O/shared" ;;
        *)           compile "$R/NOLF/ObjectDLL/$(basename "$f")" "$O/obj" ;;
    esac
done < <(dsp_sources "$R/NOLF/ObjectDLL/Object.dsp")
wait

# --- 3. ClientShellDLL (client flavour) -------------------------------- //

section "ClientShellDLL + Shared (client flavour)"
while read -r f; do
    case "$f" in
        ../Shared/*) compile "$R/NOLF/Shared/$(basename "$f")" "$O/shared_csh" -D_CLIENTBUILD ;;
        *)           compile "$R/NOLF/ClientShellDLL/$(basename "$f")" "$O/csh" -D_CLIENTBUILD ;;
    esac
done < <(dsp_sources "$R/NOLF/ClientShellDLL/ClientShellDLL.dsp")

# SharedMovement.cpp is in Object.dsp's Shared list but NOT in
# ClientShellDLL.dsp's -- yet the client flavour needs it to link. Kept
# explicitly so the asymmetry is visible rather than an accident of globbing.
compile "$R/NOLF/Shared/SharedMovement.cpp" "$O/shared_csh" -D_CLIENTBUILD
wait

# --- 4. link ----------------------------------------------------------- //
#
# ⚠️ THE CLIENT AND SERVER SIDES CANNOT SHARE ONE EXECUTABLE.
#
# Shared/ is compiled twice (see 2 above), so $O/shared and $O/shared_csh define
# the SAME symbols with different bodies. In the original game those are two
# DLLs; in one Mach-O they are duplicate-symbol errors. The skeleton host is
# therefore a CLIENT link: libs + compat + csh + shared_csh.
#
# ObjectDLL is still compiled above -- keeping "141/141 compile" a live test --
# it is simply not linked here. That is also why the two flex/bison parser
# objects, which are ObjectDLL's, never reach this link.

if [ -f "$ERRFLAG" ]; then
    echo
    echo "BUILD FAILED -- $(wc -l < "$ERRFLAG" | tr -d ' ') file(s) did not compile:"
    sed 's/^/    /' "$ERRFLAG"
    exit 1
fi

section "link (client side)"
$CXX $FLAGS -Wl,--export-dynamic -o "$OUT" \
    "$O"/libs/*.o "$O"/support/*.o "$O"/compat/*.o \
    "$O"/csh/*.o "$O"/shared_csh/*.o $LINK_EXTRA || fail=1

if [ "$fail" != "0" ]; then
    echo "BUILD FAILED"
    exit 1
fi

# --- 5. the SERVER shell, as a dynamic library -------------------------- //
#
# ⚠️ THIS IS HOW THE ORIGINAL WAS BUILT, AND IT IS WHY IT WORKS. NOLF ships an
# ObjectDLL and a ClientShellDLL: two modules, each with its own copy of
# Shared/. Trying to put both in one Mach-O is what made the server side
# unlinkable (§4.8) -- the duplicate symbols are not an accident to be worked
# around, they are the architecture.
#
# So the server side becomes a real dylib, exactly as it was a real DLL. It
# takes ObjectDLL + the SERVER flavour of Shared + the support libraries, and
# NOT the engine: engine symbols are resolved at load time from the host, which
# is what `-undefined dynamic_lookup` says.
#
# ⚠️ It exports GetServerShellFunctions / GetServerShellVersion (SETUP_SERVERSHELL
# in GameServerShell.cpp), which is the pair the host looks up.

section "link (server shell ELF shared library)"
$CXX $FLAGS -shared -Wl,-Bsymbolic -o "$SERVER_OUT" \
    "$O"/obj/*.o "$O"/shared/*.o "$O"/support/*.o \
    -ldl -lm -pthread || fail=1

if [ "$fail" != "0" ]; then
    echo "BUILD FAILED (server .so)"
    exit 1
fi

printf '\nbuilt %s\n' "$SERVER_OUT"
printf '\nbuilt %s\n' "$OUT"
printf 'objects:'
for d in obj csh shared shared_csh libs support compat; do
    printf ' %s=%s' "$d" "$(find "$O/$d" -maxdepth 1 -type f -name '*.o' | wc -l | tr -d ' ')"
done
printf '\n'
