#!/bin/sh
# sdl2-config for the Linux package (pc/window.mk, SDL_CONFIG=): the static SDL2 that packaging/linux/build_sdl2.sh makes. After ../dkc2/packaging/linux/sdl_config.sh
S=${SDL2_LINUX:-build/scratch/release/sdl2-linux}
case "$1" in
--cflags) echo "-I$S/include/SDL2 -D_REENTRANT" ;;
--libs) echo "$S/lib/libSDL2.a -pthread -ldl" ;;
esac
