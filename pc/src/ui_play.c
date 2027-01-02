/* Comforts that belong to playing: the start of the level again with one key, a controller that shakes, and the sound while the game runs faster.
 * They look at the game's memory and never write there; none of them exists in the program that is compared with the console (main.c).
 * Retry and rumble after umihara-kawase/pc/ui_enhanced.c and window.c (same author), the rest is new. docs/frontend.md */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rewind.h"
#include "savestate.h"
#include "settings.h"
#include "snes.h"
#include "ui_api.h"

/* ================================================ the level's start again ================================================ */

/* A state in memory, made at the first checkpoint of a level. It belongs to one attempt. Attempts have numbers, and a saved state remembers in which
 * one it was made, so loading it brings the right to retry back; one from another attempt, or from before the program was started, does not. */
static uint8_t *start;
static size_t start_size;
static uint64_t start_frame;
static int started, now_in, slot_in[SLOTS];           /* the attempt `start` belongs to; the present one, 0 = unknown */

void play_level_begins(uint32_t resume_pc) {
    static int count;
    uint8_t *b;
    size_t n = state_save(&b, resume_pc);
    now_in = 0;
    if (!n) return;
    free(start);
    start = b; start_size = n; start_frame = snes.frame;
    now_in = started = ++count;
}
bool play_before_start(void) { return start && now_in == started && snes.frame < start_frame; }       /* rewound past it */
bool play_can_retry(void) {
    int where = GAME_RETRY ? extra_where() : WHERE_NO_GAME;
    return start && now_in == started && snes.frame >= start_frame && (where == WHERE_LEVEL || where == WHERE_BETWEEN);
}
void play_retry(void) {
    if (!play_can_retry()) return;
    rewind_jump(start, start_size);
    say("Back at the start of the level");
    state_load_keep_battery(start, start_size);       /* does not return */
}
void play_saved(int slot) { slot_in[slot] = now_in; }
void play_autosaved(void) { slot_in[SLOT_AUTO] = now_in; for (int i = SLOT_AUTO + 1; i < SLOTS; i++) slot_in[i] = 0; }
int play_loading(int slot) { int before = now_in; now_in = slot_in[slot]; return before; }
void play_not_loaded(int before) { now_in = before; }

/* ================================================ rumble ================================================ */

/* What a hand should feel is the game's to say: game_rumble() (game_port.h) reads its memory after a frame of logic */
void play_rumble(void) {
    const char *what = NULL;
    int strength = 0, ms = 0, players = 0;
    if (!GAME_RUMBLE || !game_rumble(&what, &strength, &ms, &players)) return;
    if (getenv(GAME_ENV("LOG"))) printf("rumble: %s, frame %lu, players %d, strength %d\n", what, (unsigned long)snes.frame, players, strength);
    if (!settings.rumble) return;
    for (int p = 0; p < PLAYERS; p++) if (players >> p & 1) input_rumble(p, strength, ms);
}

/* ================================================ the sound while the game runs faster ================================================ */

/* The console's sound comes `speed` times too fast. Of each stretch only the first part is played, at its own pitch and pace, and the parts are blended into
 * each other; so the ears get as much as the clock allows, and what waits in the device stays the same. The sound chip notices nothing.
 * In place: returns how many samples there are now. speed 0: the key was let go; the first samples are blended with the part that was playing. */
int play_fast(int16_t *s, int n, int speed) {
    enum { PART = 2400, BLEND = 480 };                /* 50 and 10 ms at 48 kHz */
    static int16_t part[2][2 * (PART + BLEND)];
    static int64_t in, out;
    static double owed;
    static int now;
    if (!speed) {
        int o = (int)(out % PART), have = (int)(in - out / PART * PART * now) - o, k = (int)(out / PART & 1);
        int fade = now ? (have < BLEND ? have : BLEND) : 0;
        if (fade > n) fade = n;
        for (int i = 0; i < fade; i++) for (int c = 0; c < 2; c++) s[2 * i + c] = (int16_t)((part[k][2 * (o + i) + c] * (fade - i) + s[2 * i + c] * i) / fade);
        now = 0;
        return n;
    }
    if (now != speed) { now = speed; in = out = 0; owed = 0; }
    for (int i = 0; i < n; i++, in++) {
        int64_t k = in / (PART * speed), o = in % (PART * speed);
        if (o < PART + BLEND) { part[k & 1][2 * o] = s[2 * i]; part[k & 1][2 * o + 1] = s[2 * i + 1]; }
    }
    int m = 0;
    for (owed += (double)n / speed; owed >= 1; owed--, out++, m++) {
        int k = (int)(out / PART & 1), o = (int)(out % PART);
        for (int c = 0; c < 2; c++) {
            int v = part[k][2 * o + c];
            if (o < BLEND && out >= PART) v = (part[!k][2 * (PART + o) + c] * (BLEND - o) + v * o) / BLEND;
            s[2 * m + c] = (int16_t)v;
        }
    }
    return m;
}
