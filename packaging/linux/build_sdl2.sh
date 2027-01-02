#!/bin/sh
# A static SDL2 for the Linux package, in build/scratch/release/sdl2-linux: packaging/linux/build_sdl2.sh [jobs]
# The system's libSDL2.a will not do: it wants X11, Wayland, PulseAudio and more as libraries the program then cannot start without.
# SDL's own build loads them at run time if they are there. Source: SDL2 2.32.10 (zlib licence), downloaded and checked,
# or the unpacked source in $SDL2_SRC. After ../dkc2/packaging/linux/build_sdl2.sh (same author, MIT).
set -e
cd "$(dirname "$0")/../.."
OUT=${SDL2_LINUX:-build/scratch/release/sdl2-linux}
mkdir -p $OUT
VERSION=2.32.10
SUM=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
if [ -z "$SDL2_SRC" ]; then
    SDL2_SRC=$OUT/SDL2-$VERSION
    if [ ! -d "$SDL2_SRC" ]; then
        curl -fsSL -o $OUT/sdl2.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$VERSION/SDL2-$VERSION.tar.gz
        echo "$SUM  $OUT/sdl2.tar.gz" | sha256sum -c -
        tar -C $OUT -xf $OUT/sdl2.tar.gz
    fi
fi
# strlcpy and its kin are new in glibc 2.38: SDL has its own. No paths of this computer in the library.
cmake -S "$SDL2_SRC" -B $OUT/build -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DSDL2_DISABLE_INSTALL=ON \
    -DHAVE_STRLCPY=OFF -DHAVE_STRLCAT=OFF -DHAVE_WCSLCPY=OFF -DHAVE_WCSLCAT=OFF \
    "-DCMAKE_C_FLAGS=-ffile-prefix-map=$(cd "$SDL2_SRC" && pwd)=SDL2 -ffile-prefix-map=$(pwd)=." >$OUT/configure.log
cmake --build $OUT/build -j "${1:-2}" >$OUT/build.log
mkdir -p $OUT/include/SDL2 $OUT/lib
cp $OUT/build/include/SDL2/*.h $OUT/build/include-config-release/SDL2/*.h $OUT/include/SDL2/
cp $OUT/build/libSDL2.a $OUT/lib/
cp "$SDL2_SRC"/LICENSE.txt $OUT/
echo "$OUT/lib/libSDL2.a"
