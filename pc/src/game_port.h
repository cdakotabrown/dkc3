/* What the shared files of pc/src have to know about the game they run: its names, its ROM, the few places of its memory that the front end,
 * early.c and savestate.c look at, and which of the features that need to know the game it has. The shared files are the same in every project
 * of this runtime (docs/FROM_DKC2.md); this header and the files named game_*.c are the game's own. Nothing here runs in parity mode
 * except the names: every function is called by the window program or by a test's switch only, and none writes to the console's memory
 * but game_test_level(), which a test asks for. */
#ifndef GAME_PORT_H
#define GAME_PORT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- names ---- */
#define GAME_NAME        "Donkey Kong Country 3"        /* the window's title, the menu's head, the dialogs */
#define GAME_FILE        "dkc3"                         /* the program, dkc3.ini, dkc3.srm, dkc3.sfc, screenshots/dkc3-0001.png, the system's folder */
#define GAME_ENV(name)   "DKC3_" name                   /* the switches of the tests: getenv(GAME_ENV("LOG")) */
#define GAME_MAGIC       0x33434B44u                    /* "DKC3": the machine as bytes (savestate.c) */
#define GAME_STATE_MAGIC "DKC3 state\r\n"               /* 12 bytes: the head of a state's file (ui_states.c) */
#define GAME_ABOUT       "Donkey Kong Country 3: Dixie Kong's Double Trouble! came out for the Super NES in 1996, by Rare and Nintendo."
#define GAME_EDITION     "(USA, version 1.0)"           /* the ROM the start screen asks for */

/* ---- what this game has of the features that must know the game. 0: "not in this game yet": no setting, no key, no line in the menu or the ini file ---- */
#define GAME_ASSETS  1          /* the first start takes the data out of the ROM (assets*.c, game_assets.c); 0: a copy of the ROM is kept in the player's folder */
#define GAME_WIDE    0          /* the wide view (video_wide*.c) */
#define GAME_ZOOM    0          /* "zoomed out", a third choice of the wide view: asked for in ../dkc2 only (the user); 0: not in the file, not in the menu, never on */
#define GAME_RETRY   1          /* the level's start again with one key (ui_play.c) */
#define GAME_RUMBLE  1          /* a controller that shakes (ui_play.c, game_rumble) */
#define GAME_RUMBLE_TEXT "The controller shakes when a Kong is hit or a life is lost, when a barrel shoots, a boss is hit or the ground shakes, and after a long fall."
#define GAME_VOLUMES 1          /* music and effects apart (apu_glue.c, the sound driver's flags) */

/* ---- the ROM ---- */
enum { GAME_ROM_SIZE = 0x400000 };
#define GAME_ROM_SHA1 "d737e90d91dba8620fd5c2985eb6ff2cda7f23f9"
/* A file of the ROM's size with another sum: the sentence that tells the player what it is instead */
void game_rom_trouble(const uint8_t *image, const char *name, char *text, size_t room);

/* ---- memory the tests' lines print (work RAM, bank $7E) ---- */
enum {
    GAME_AT_LEVEL = 0x00C0,             /* LevelNumber: the number of the level or room */
    GAME_AT_HELD_1 = 0x04CA, GAME_AT_HELD_2 = 0x04CC, GAME_AT_NEW_2 = 0x04D0,      /* the pads as the game keeps them (docs/kernel.md, "Pads and pause") */
    GAME_AT_FRAME = 0x004E,             /* ModeRoutine: what the game runs in each frame; its bank is in $50 */
    GAME_SPC_EFFECT_FLAGS = 0x01E0,     /* sound CPU: one byte for each voice, nonzero = an effect has it (docs/sound.md, "Two volumes"). 0 = not known (GAME_VOLUMES) */
};

/* ---- where the game is, at a checkpoint (the end of a frame's logic). Read only ---- */
enum { WHERE_NO_GAME, WHERE_LEVEL, WHERE_MAP, WHERE_BETWEEN };       /* logos, title, demonstration, ending: no game. Between: it loads */
int game_where(void);
bool game_level_starts(void);           /* in WHERE_LEVEL: this is a level one came to from the map, and its frame runs: its start is worth keeping */
bool game_picture_bright(void);         /* the picture has come out of the dark */
int game_level_id(void);                /* which level, and in a game for two in turns whose turn it is: the same number = the same level again */

/* ---- for tests: a new game goes to `level` (GAME_ENV("LEVEL"), a recording's LEVEL). Called from hook_mode_change() (mode_changes) and after each frame of logic.
 * Some games need more than one moment for it: `step` is what the call before returned, 0 at first; GAME_LEVEL_DONE and more: nothing is left to do ---- */
enum { GAME_LEVEL_DONE = 2 };
int game_test_level(int level, int step, bool mode_changes);

/* ---- rumble: what happened in this frame of a level that a hand should feel. false: nothing. players: bit 0 player 1, bit 1 player 2 ---- */
bool game_rumble(const char **what, int *strength, int *ms, int *players);
#endif
