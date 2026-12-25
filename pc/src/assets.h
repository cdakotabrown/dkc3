/* The game's data as asset files (docs/assets.md, docs/runtime.md): the folder that tools/assets_extract.py writes, read in place of the ROM.
 * assets_load is tools/assets_forms.py build() in C: every byte of the 4 MiB comes from a file of the folder, in the form that contents.txt names for it, so a
 * changed picture, text or table is what the game gets. Nothing of the game is in this program: it reads the user's folder when it starts. */
#ifndef ASSETS_H
#define ASSETS_H
#include <stdint.h>

enum { ASSETS_ROM = 0x400000 };
int assets_is_folder(const char *path);               /* 1: a directory (then it is taken for a folder of asset files) */
/* 1: rom[0..ASSETS_ROM) is filled. 0: it is untouched and assets_error() names the file and what is wrong with it. A missing or malformed file is an error, never
 * replaced by something else. */
int assets_load(const char *folder, uint8_t *rom);
const char *assets_error(void);
#endif
