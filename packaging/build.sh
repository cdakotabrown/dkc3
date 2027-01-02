#!/bin/sh
# From a fresh clone and the player's own ROM to a running program, in one command:
#
#   packaging/build.sh <your ROM>             Linux, macOS, WSL, MSYS2: build/pc/dkc3 (window) and build/pc/dkc3_headless
#   packaging/build.sh --windows <your ROM>   on Linux or WSL, with MinGW-w64: build/win/dkc3.exe and dkc3_headless.exe
#
# Needs: python3, a C compiler (gcc or clang), make, and SDL2 with its headers for the window (without it only the headless
# program is built). Not needed: the assembler (cc65), the emulator (Mesen2), tools/setup.sh, any Python package.
# What it does: checks the ROM (docs/release.md), reads the game's code out of it (tools/disasm.py), translates that code
# to C (tools/recomp.py, by `make pc`) and compiles it with the readable C (c/) and the machine under it (pc/).
# Everything made from the ROM stays in build/, which git ignores. The program takes the game's data (pictures, sound, levels, texts) out of
# your ROM at its first start, into a folder "assets" beside it, and needs no ROM after that. It is made for this computer; the packages that
# run on others are made and checked by packaging/make_packages.py (docs/release.md).
# Environment: JOBS (default: all cores), CC, MAKE, PYTHON, SDL_CONFIG; for --windows MINGW_CC, SDL2_WIN.
set -e
cd "$(dirname "$0")/.."

WINDOWS=
ROM=
for a in "$@"; do
    case "$a" in
    --windows) WINDOWS=1 ;;
    -h|--help) sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*) echo "build.sh: unknown option $a" >&2; exit 2 ;;
    *) ROM=$a ;;
    esac
done

say() { echo "build.sh: $*"; }
stop() { echo "build.sh: $*" >&2; exit 1; }

PY=${PYTHON:-}
if [ -z "$PY" ]; then
    for p in python3 python; do
        if command -v $p >/dev/null 2>&1; then PY=$p; break; fi
    done
fi
[ -n "$PY" ] || stop "python3 is missing"
MAKE=${MAKE:-make}
command -v "$MAKE" >/dev/null 2>&1 || stop "make is missing"
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}

# ---- the ROM: the one version this source was made for; a copier's header of 512 bytes is taken off
[ -n "$ROM" ] || [ -e baserom/game.sfc ] || stop "give me your ROM: packaging/build.sh <your Donkey Kong Country 3 ROM, USA, version 1.0>"
"$PY" packaging/take_rom.py ${ROM:+"$ROM"} || exit 1

# ---- the game's code, out of the ROM
"$PY" tools/code_map.py unpack
"$PY" tools/disasm.py | tail -1

SYSTEM=$(uname -s 2>/dev/null || echo unknown)
if [ -n "$WINDOWS" ]; then
    # ---- cross build for Windows
    CC=${MINGW_CC:-}
    if [ -z "$CC" ]; then
        for c in x86_64-w64-mingw32-gcc-posix x86_64-w64-mingw32-gcc build/mingw-root/usr/bin/x86_64-w64-mingw32-gcc-posix; do
            if command -v $c >/dev/null 2>&1; then CC=$c; break; fi
        done
    fi
    [ -n "$CC" ] || stop "no MinGW-w64 compiler (x86_64-w64-mingw32-gcc). On Debian or Ubuntu: sudo apt install gcc-mingw-w64-x86-64; without root: docs/release.md"
    TOOLS=${CC%gcc*}
    if [ -z "$SDL2_WIN" ] && ! ls -d build/sdl2-mingw/SDL2-*/x86_64-w64-mingw32 >/dev/null 2>&1; then
        V=2.32.10
        say "fetching SDL2 $V for MinGW (zlib licence) into build/sdl2-mingw"
        mkdir -p build/sdl2-mingw
        curl -fsSL -o build/sdl2-mingw/sdl2.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$V/SDL2-devel-$V-mingw.tar.gz
        "$PY" - build/sdl2-mingw/sdl2.tar.gz 83a5d74012311edc3c0d40ea6faecbe57ad692aa033fa5dc273cc937e3938ff2 <<'EOF' || stop "the SDL2 archive is not the one expected"
import hashlib, sys
sys.exit(hashlib.sha256(open(sys.argv[1], "rb").read()).hexdigest() != sys.argv[2])
EOF
        tar -C build/sdl2-mingw -xf build/sdl2-mingw/sdl2.tar.gz
    fi
    mkdir -p build/win
    RES=
    if command -v "${TOOLS}windres" >/dev/null 2>&1; then
        CPP=${TOOLS}cpp-posix
        command -v "$CPP" >/dev/null 2>&1 || CPP=${TOOLS}cpp
        "${TOOLS}windres" "--preprocessor=$CPP" --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED \
            -I packaging/windows -o build/win/resources.o packaging/windows/dkc3.rc && RES=build/win/resources.o
    fi
    "$MAKE" -j"$JOBS" pc window PY="$PY" PCB=build/win PC_CC="$CC -static" SDL_CONFIG=tools/win_sdl_config.sh \
        PC_DEFS=-D__USE_MINGW_ANSI_STDIO=1 PC_LDFLAGS="$RES -mwindows" >build/win/build.log 2>&1 || { tail -20 build/win/build.log >&2; stop "the build failed: build/win/build.log"; }
    say "built build/win/dkc3.exe and build/win/dkc3_headless.exe. Start: dkc3.exe <your ROM>   (the ROM once: it takes the data into a folder assets)"
    exit 0
fi

# ---- this system
DEFS=
case "$SYSTEM" in
Darwin) DEFS="-D_XOPEN_SOURCE=600 -D_DARWIN_C_SOURCE" ;;      # ucontext.h (pc/src/apu_glue.c) asks for it there
MINGW*|MSYS*) DEFS=-D__USE_MINGW_ANSI_STDIO=1 ;;
esac
CC=${CC:-}
if [ -z "$CC" ]; then
    for c in gcc cc clang; do
        if command -v $c >/dev/null 2>&1; then CC=$c; break; fi
    done
fi
[ -n "$CC" ] || stop "no C compiler (gcc or clang)"
SDL_CONFIG=${SDL_CONFIG:-sdl2-config}
GOALS="pc window"
if ! command -v "$SDL_CONFIG" >/dev/null 2>&1; then
    GOALS=pc
    say "SDL2 is missing (no $SDL_CONFIG): only the headless program is built. Debian, Ubuntu: libsdl2-dev; Fedora: SDL2-devel; macOS: brew install sdl2; MSYS2: mingw-w64-x86_64-SDL2"
fi
mkdir -p build/pc
"$MAKE" -j"$JOBS" $GOALS PY="$PY" PC_CC="$CC" SDL_CONFIG="$SDL_CONFIG" PC_DEFS="$DEFS" >build/pc/build.log 2>&1 || { tail -20 build/pc/build.log >&2; stop "the build failed: build/pc/build.log"; }
if [ "$GOALS" = pc ]; then
    say "built build/pc/dkc3_headless (no window: SDL2 is missing)"
else
    say "built build/pc/dkc3. Start: build/pc/dkc3 baserom/game.sfc   (the ROM once: it takes the data into a folder assets)"
fi
