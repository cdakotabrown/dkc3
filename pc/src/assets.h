/* The game's data as asset files (docs/assets.md). The player gives the program their ROM once; assets_install writes all of it as ordinary files (PNG, WAV,
 * JSON, text, and plain bytes where nothing better is known) into a folder, and from then on assets_load makes the 4 MiB that the game reads as its cartridge
 * from that folder alone: no ROM and no copy of it is kept. Nothing of the game is in this program.
 * The frame (a new folder appears all at once, or not at all) and the interface are ../dkc2's and ../dkc1's assets.h (same author); the files, their forms
 * and the packers are this game's own.
 * A file that was changed and still reads in its form is taken as it is, and named (assets_changed): that is how a picture or a sound is replaced.
 * A file that is missing or does not read is refused with a sentence that names it.
 * Folders are named without a slash at the end. err: a sentence for the player. */
#ifndef ASSETS_H
#define ASSETS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { ASSETS_ROM = 0x400000 };
bool assets_there(const char *folder);                /* a folder with asset files, whole or not */
bool assets_load(const char *folder, uint8_t *rom, char *err, size_t n);           /* everything is checked first; on failure rom is unchanged */
/* the last assets_load read unchanged files that give the ROM, in a list another version of the program (or tools/assets_extract.py) wrote:
 * assets_install with the same rom[] writes its own */
bool assets_older(void);
/* rom: the right one, already checked, or what assets_load made. The files appear all at once: they are written into <folder>.new, read back, compared with
 * the ROM, then take the place of what was there. */
bool assets_install(const uint8_t *rom, const char *folder, char *err, size_t n);
void assets_tidy(const char *folder);                 /* takes away what an interrupted assets_install left beside the folder: <folder>.new, .old1 ... */
extern void (*assets_progress)(int done, int of);     /* called after each file */
bool assets_held(uint32_t offset);                    /* always: the files hold every byte (the sisters' programs ask) */

int assets_changed(void);                             /* after assets_load: how many files are not what was made of the ROM, but read all the same */
const char *assets_changed_name(int i);
void assets_changed_text(char *text, size_t n);       /* "" if none; else a sentence that names them (the first few) */
#endif
