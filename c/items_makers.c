/* Two small types at the end of bank $BE: the thing that keeps up to four things of one kind in the level (type $170, $BEE64F), and the
 * switch of a flag (type $174, $BEE844). docs/items.md */
#include "items_barrels.h"

#define CameraX  W16(0x196D)
#define CameraY  W16(0x1973)

/* a field that holds an object: a block (or low memory when it was invented; not the stack page, where the original reads its own calls) */
static u16 thing_at(u16 a) { ASSUME(a < 0x1F00 && (a < 0x00A0 || a >= 0x0200)); return a; }

/* ---- type $170: makes things of the kind +6C, one every (lower byte of +60) frames, and keeps the last four in +4C (newest) to +52.
 * +5C counts those it holds, +62 is how near the newest must be to be shown specially, +2C, +2D, +32, +33 are its region around it in
 * 8 pixels (left, right, up, down). Outside the screen and with nothing left it goes to sleep. ---- */
#define THINGS(o, i)   W16((o) + 0x4C + 2 * (i))
#define HELD(o)        OBJ_5C(o)
#define LIMIT_WORD(o)  OBJ_5E(o)            /* +5E, +5F: two bytes whose sum is the number it may hold at most (probably) */
#define TIMER(o)       OBJ_60(o)            /* upper byte: frames left; lower byte: frames between two */
#define NEAR(o)        OBJ_62(o)
#define SHOWN_AS(o)    OBJ_6A(o)            /* +26 of the newest when it was made */
#define KIND(o)        OBJ_6C(o)
enum { SPAWN_PUFF = 0x0076, ROUTINE_BLINKS_AWAY = 0xE820 };

static u16 read16(u16 reg) { u16 low = regr8(reg); return low | regr8(reg + 1) << 8; }
static u16 limit(u16 o) { return (u8)(W8(o + 0x5E) + W8(o + 0x5F)); }

/* $BEE682: is its region on the screen (+0C = 1 then), and how many does it hold? False: neither */
static bool maker_looks(u16 o)
{
    OBJ_AWAY_TIME(o) = 0;
    u16 left = OBJ_X(o) - (W8(o + 0x2C) * 8 + 0x0100);
    if (minus(left) || left < CameraX) {
        if ((u16)(W8(o + 0x2D) * 8 + OBJ_X(o)) >= CameraX) {
            u16 top = OBJ_Y(o) - (W8(o + 0x32) * 8 + 0x0100);
            if (minus(top) || top < CameraY)
                if ((u16)(W8(o + 0x33) * 8 + OBJ_Y(o)) >= CameraY) OBJ_AWAY_TIME(o)++;
        }
    }
    HELD(o) = 0;
    for (int i = 0; i < 4; i++) if (THINGS(o, i) != 0) HELD(o)++;
    Check1 = 0xFFFF;                                    /* the loop's counter */
    return (HELD(o) | OBJ_AWAY_TIME(o)) != 0;
}

/* $BEE7A1: the newest is near: when the maker is full (and +5E is $100 or more) it is drawn in a special way in 6 of 16 frames */
static void show_newest(u16 o, u16 newest)
{
    if (limit(o) == HELD(o) && LIMIT_WORD(o) >= 0x0100 && (FrameCount & 0x000F) < 6) W16(newest + 0x26) = SHOWN_AS(o) | 0xC000;
    else W16(newest + 0x26) = SHOWN_AS(o) & 0xC000;
}

/* $BEE7D4: a new one at the maker's place. It is "held" (test 15 of the away tests) by the maker, whose number goes into the upper byte of
 * its place flags: (block - $080A) / $6E, by the console's divider. False: the maker is away, or no room. */
static bool make_thing(void)
{
    if (is_away()) return false;
    if (!spawn_kind(KIND(this_object()))) return false;
    u16 o = this_object(), new = NewObject;
    THINGS(o, 0) = new;
    SHOWN_AS(o) = W16(new + 0x26);
    OBJ_X(new) = OBJ_X(o);
    OBJ_Y(new) = OBJ_Y(o);
    reg16(0x4204, o - 0x080A);
    reg8(0x4206, 0x6E);
    wait_read_long();
    wait_read();
    OBJ_PLACE_FLAGS(new) = swapped(read16(0x4214)) | 0x000F;
    spawn(SPAWN_PUFF);                                  /* not asked whether it worked */
    return true;
}

/* $BEE6F0 */
static void maker_runs(u16 o)
{
    if (THINGS(o, 2) == 0) THINGS(o, 2) = THINGS(o, 3);                 /* gaps are closed (the last one stays where it is, too) */
    if (THINGS(o, 1) == 0) { THINGS(o, 1) = THINGS(o, 2); THINGS(o, 2) = THINGS(o, 3); }
    u16 newest = THINGS(o, 0);
    if (newest != 0) {
        newest = thing_at(newest);
        if (newest != Carried) {
            u16 away = W16(newest + 0x12) - OBJ_X(o);
            if (minus(away)) away = -away;
            if (away < NEAR(o)) { show_newest(o, newest); return; }
        }
        /* it was taken or has gone away from the maker: it is drawn as it was made, and the next one may come */
        W16(newest + 0x26) = SHOWN_AS(o);
        if (limit(o) == HELD(o)) {
            if (LIMIT_WORD(o) < 0x0100) return;
            /* (not played) full: the one at the place +5E says leaves: its routine becomes $BEE821, which lets it blink away */
            u16 at = W8(o + 0x5E) * 2 + CurObject;
            ASSUME(at < 0x1F00);
            u16 old = thing_at(W16(at + 0x4C));
            W16(at + 0x4C) = 0;
            W16(old + 0x0A) = 0;
            W16(old + 0x02) = ROUTINE_BLINKS_AWAY;
            W16(old + 0x04) = W16(o + 0x04);
            W16(old + 0x42) = 0x001E;
        }
        THINGS(o, 3) = THINGS(o, 2); THINGS(o, 2) = THINGS(o, 1); THINGS(o, 1) = THINGS(o, 0); THINGS(o, 0) = 0;
    }
    if (TIMER(o) >= 0x0100) { TIMER(o) -= 0x0100; return; }
    if (!make_thing()) return;
    o = this_object();
    W8(o + 0x61) = W8(o + 0x60);
    HELD(o)++;
    play_sound(0x0628);
}

static void maker_of_four(u16 o, u16 state)
{
    switch (state) {
    case 0:
        HELD(o) = 0;
        THINGS(o, 0) = 0; THINGS(o, 1) = 0; THINGS(o, 2) = 0; THINGS(o, 3) = 0;
        TIMER(o) = swapped(TIMER(o));
        OBJ_AWAY_TIME(o) = 1;
        OBJ_STATE(o)++;
        return;
    case 1:
        if (maker_looks(this_object())) maker_runs(this_object()); else sleep_until_near();
        return;
    default: ASSUME(!"type $170 has states 0 and 1");
    }
}
NATIVE(0xBEE64F, maker_of_four, OBJ, 0) { u16 o = entered_object(); maker_of_four(o, entered_state()); }

/* $BEE821: the routine that maker_runs() gives a thing in place of its type's: for +42 frames it is shown every fourth frame only (bit 15
 * of its x is turned over), then it sleeps until the level's list makes it again */
static void blinks_away(u16 o)
{
    if (minus(--W16(o + 0x42))) { sleep_until_near(); return; }
    if ((W16(o + 0x42) & 3) == 0) OBJ_X(o) ^= 0x8000;
}
NATIVE(0xBEE821, blinks_away, OBJ, 0) { blinks_away(entered_object()); }

/* $BEE83D: a sound for others, when its voice is free */
NATIVE(0xBEE83D, sound_766_if_free, RTL, A | X | Y | C | Z | N | V) { play_sound_at_once(0x0766); }

/* ---- type $174: sets, clears or counts something in the table of words at $7E9D5A (number +5C), then it is gone for good. With an address
 * in +60 it only does so once the word there (read through the data bank) is +62; until then it waits. ---- */
#define SWITCHES     0x9D5A                  /* $7E9D5A */
#define SWITCH_LIST  0x995A                  /* $7E995A: bytes; state 2 looks for its +5E in three rows of two */
static void done_for_good(void)
{
    forget_place();
    ASSUME(CurObject < 0x1F00);
    OBJ_TYPE(CurObject) = 0;
}
/* $BEE8FA: the byte +5E in one of two places of the list: taken out. False: not there */
static bool take_from_list(u16 o, u16 row)
{
    u32 at = (u16)(row + Tmp1A);
    u8 wanted = W8(o + 0x5E);
    ASSUME(SWITCH_LIST + at + 1 < 0x20000);                             /* still memory */
    if (W8(SWITCH_LIST + at) != wanted) {
        at++;
        if (W8(SWITCH_LIST + at) != wanted) return false;
    }
    W8(SWITCH_LIST + at) = 0;
    return true;
}
static void flag_switch(u16 o, u16 state)
{
    if (OBJ_60(o) != 0) {
        Tmp1A = OBJ_60(o);
        if (mem16((u32)cpu.db << 16 | Tmp1A) != OBJ_62(o)) { gone_when_away(); return; }
    }
    u32 at = (u16)(OBJ_5C(o) * 2);
    switch (state) {
    case 0:
        ASSUME(SWITCHES + at + 1 < 0x20000);
        W16(SWITCHES + at) |= 0x0020;
        done_for_good();
        return;
    case 1:                                                             /* (not played) */
        ASSUME(SWITCHES + at + 1 < 0x20000);
        W16(SWITCHES + at) &= 0xFFDF;
        done_for_good();
        return;
    case 2:                                                             /* (not played) */
        Tmp1A = at;
        ASSUME(SWITCHES + at + 1 < 0x20000);
        if (!take_from_list(o, 0x0500) && !take_from_list(o, 0x0600)) {
            if (take_from_list(o, 0x0700)) W16(SWITCHES + at) -= 1;
            else {
                u8 count = W8(SWITCHES + at) -= 4;
                if (!(count & 0x0C)) W8(SWITCHES + at + 1) = 0;
                else if (W8(o + 0x5E) == W8(SWITCHES + at + 1)) W8(SWITCHES + at) += 1;
            }
        }
        done_for_good();
        return;
    default: ASSUME(!"type $174 has states 0 to 2");
    }
}
NATIVE(0xBEE844, flag_switch, OBJ, 0) { u16 o = entered_object(); flag_switch(o, entered_state()); }
