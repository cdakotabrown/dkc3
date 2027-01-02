/* Which of the two timing models runs. After snes-libble (same author).
 *
 *   parity    "Original", what players get: the translated code with the console's timing, clock by clock: the game lags where it lagged,
 *             loads take as long. tools/pclockstep.py compares this one with Mesen2.
 *   enhanced  for developers: a frame's logic takes no console time, which readable C (NATIVE=1, native.h) needs. No player's setting:
 *             what an "Enhanced" style would be is for the user to decide.
 *
 * --parity or --enhanced on the command line, else the environment variable <GAME>_PROFILE, else what the program asks for. A single switch:
 * the environment variable of its name, 0 or 1. No file is read here: the player's settings (the ini file) are settings.c. */
#ifndef PROFILE_H
#define PROFILE_H

typedef struct { const char *name; unsigned char parity, enhanced; const char *what; } Switch;
enum { SW_CYCLE_TIMING, SW_COUNT };
extern const Switch switches[SW_COUNT];
extern int profile_parity;               /* asked for by name: then none of the player's changes to the original may be on */
extern int sw[SW_COUNT];                 /* current values, read by the runtime */

void profile_init(int *argc, char **argv, int default_enhanced);      /* takes its own words out of argv */
#endif
