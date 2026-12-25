/* Sounds that differ with the tune of the level, $BFF000-$BFF09D, and the things of a level that only make a sound, type $140 ($BBDF1D). docs/items.md */
#include "items.h"

#define Song W8(0x0008)                 /* the tune that is loaded, 0-63 ($B28080, $BBA200) */
enum { LEVEL_SOUNDS = 0xBFF09D /* a word for each: its list in this bank */, LEVEL_SOUND_COUNT = 89 /* the first list begins behind them */ };

/* $BFF00C ($BFF000): the list of a level sound has 3 bytes for each choice: a tune, the sound; the last one has bit 7 in the tune and is taken by all others.
 * `carry`: the flag as the search leaves it (the routines that hand the sound on leave it to their callers) */
static u16 find_level_sound(u16 number, bool *carry)
{
    ASSUME(number < LEVEL_SOUND_COUNT);
    u16 at = rom16(LEVEL_SOUNDS + number * 2);
    *carry = false;
    while (!(rom8(0xBF0000 | at) & 0x80)) {
        *carry = rom8(0xBF0000 | at) >= Song;
        if (rom8(0xBF0000 | at) == Song) break;
        at += 3;
    }
    return rom16(0xBF0000 | (u16)(at + 1));
}
u16 level_sound(u16 number) { bool carry; return find_level_sound(number, &carry); }
/* The original's last instruction is plb, so the flags a caller sees are those of its own bank, not of the sound: the `beq` behind the call at $BED76B
 * ("no sound") is never taken. Kept. */
NATIVE(0xBFF00C, level_sound, RTL, A | N | Z) { cpu.a = level_sound(cpu.a); cpu.n = cpu.db >> 7; cpu.z = cpu.db == 0; }

/* $BFF053 ($BFF006), $BFF078 ($BFF009), $BFF02E ($BFF003: nothing calls it): the sound is handed on to the sound routines, which return to the caller:
 * X, Y and the flags are what they leave */
void play_level_sound(u16 number) { play_sound(level_sound(number)); }
void hold_level_sound(u16 number) { hold_sound(level_sound(number)); }
NATIVE(0xBFF053, play_level_sound, RTL, X | Y | C) { bool carry; u16 sound = find_level_sound(cpu.a, &carry); cpu.c = carry; play_sound(sound); }
NATIVE(0xBFF078, hold_level_sound, RTL, X | Y | C) { bool carry; u16 sound = find_level_sound(cpu.a, &carry); cpu.c = carry; hold_sound(sound); }
NATIVE(0xBFF02E, play_level_sound_at_once, RTL, X | Y | C) { bool carry; u16 sound = find_level_sound(cpu.a, &carry); cpu.c = carry; play_sound_at_once(sound); }

/* ---- type $140: a place that sounds ---- */
#define SOUND(o)       OBJ_5C(o)
#define SOUND_EVERY(o) OBJ_5E(o)        /* frames between two */
#define SOUND_WAIT(o)  OBJ_60(o)

/* $BBDF1D. State 0: once, and gone. 1: again and again. 2: a sound that lasts. 3: in every frame (while the upper byte of the state is 0: nothing sets it) */
static void sounding_place(u16 o, u16 state)
{
    switch (state) {
    case 0: play_sound(SOUND(o)); remove_object(); return;
    case 1:
        if (SUBSTATE(o) == 0) { SUBSTATE_WORD(o)++; SOUND_WAIT(o) = 0; }
        if (minus(--SOUND_WAIT(o))) { SOUND_WAIT(o) = SOUND_EVERY(o); play_sound(SOUND(o)); }
        break;
    case 2: hold_sound(SOUND(o)); break;
    case 3: if (OBJ_STATE(o) < 0x100) play_sound(SOUND(o)); break;
    default: ASSUME(!"type $140 has states 0-3");
    }
    leave_if_away();
}
NATIVE(0xBBDF1D, sounding_place, OBJ, 0) { sounding_place(entered_object(), entered_state()); }
