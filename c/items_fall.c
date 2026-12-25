/* The end of bank $BE: the ground that follows the Kong (type $168, $BEE189), the list of falling things (type $16C, $BEE2C7) and one such
 * thing (type $2DC, $BEE58C), and the platform that others call ($BEE919). docs/items.md */
#include "items_barrels.h"

#define CameraX       W16(0x196D)
#define CameraY       W16(0x1973)
#define LowestColumn  W16(0x18A1)
#define Column3       W16(0x18A3)           /* $18A3, $18A5, $18A7: of the sinking camera (area world): not named there */
#define Column5       W16(0x18A5)
#define Column7       W16(0x18A7)
#define OwnLeft       W16(0x1840)           /* the box that fixed_hit_box() has just made: left, top, right, bottom */
#define OwnTop        W16(0x1842)
#define OwnRight      W16(0x1844)
#define OwnBottom     W16(0x1846)
#define Platform1     W16(0x00CC)

static u16 thing_or_low(u16 a) { ASSUME(a < 0x1F00 && (a < 0x00A0 || a >= 0x0200)); return a; }

/* ---- type $168: a ground that stays under the active Kong's x, at a height from a table by the level's entrance (+6C: its address in the
 * bank of the constants). SinkingMaxY follows it. When the Kong is below it (and not for ShockTime) the Kong is asked for request $23 and
 * the thing waits $78 frames. In one column of the sinking camera it makes things (spawn $BC) at the x of table $BEE2BD. ---- */
enum { SPAWN_AT_COLUMNS = 0x00BC, COLUMN_TABLE = 0xE2BD };

/* $BEE26C */
static void things_at_columns(void)
{
    if (Column7 >= Column3 || Column7 != 0x001B) return;
    for (u16 at = COLUMN_TABLE; ; at += 2) {
        u16 x = mem16((u32)cpu.db << 16 | at);
        if (x == 0) return;
        if ((u16)(x - CameraX + 0x0018) >= 0x0130) continue;
        spawn(SPAWN_AT_COLUMNS);                                        /* not asked whether it worked */
        u16 new = NewObject;
        OBJ_X(new) = mem16((u32)cpu.db << 16 | at);
        OBJ_Y(new) = SinkingMaxY + 0x00C8;
        if (minus(LowestColumn)) OBJ_ATTR(new) ^= ATTR_FLIP_X;
    }
}
/* $BEE264: the deferred call: who stands on it */
NATIVE(0xBEE264, following_ground_riders, RTL, A | C | Z) { cpu.a = 0x0011; original(0xBEC05C, RTL); }

/* $BEE228 */
static void follow_kong(void)
{
    u16 o = this_object(), kong = active_kong();
    SinkingMaxY = OBJ_Y(o) - 0x00C8;
    OBJ_X(o) = W16(o + 0x54) = OBJ_X(kong);
    OBJ_2C(o) = OBJ_X(kong) + LowestColumn - Column5;
    OBJ_VISIBLE(o) = 0xC001;
    OBJ_58(o) = (u16)((0x001F - Column7) << 8);
    defer_call(0xE264, 0xBE);
    things_at_columns();
}

static void following_ground(u16 o, u16 state)
{
    switch (state) {
    case 0: {
        OBJ_X(o) = OBJ_X(active_kong());
        Constants = Entrance * 2 + OBJ_6C(o);
        OBJ_Y(o) = mem16((u32)W8(0x006C) << 16 | Constants);            /* `lda [$6A]`: the pointer is used for the table */
        SinkingMaxY = OBJ_Y(o) - 0x00C8;
        Constants = OBJ_CONSTANTS(o);
        OBJ_STATE(o)++;
        W16(o + 0x54) = OBJ_2C(o) = OBJ_X(o);                           /* $BED25E */
        W16(o + 0x56) = OBJ_32(o) = OBJ_Y(o);
        OBJ_VISIBLE(o) = (OBJ_VISIBLE(o) & 0xC000) | 0x8001;
        OBJ_58(o) = 0;
        move_own_place(o);
        return;
    }
    case 1: {
        move_own_place(o);
        follow_kong();
        if (ShockTime != 0) return;
        o = this_object();
        cpu.y = active_kong();
        if (OBJ_Y(o) >= OBJ_Y(cpu.y)) {
            cpu.y = other_kong();
            if (!(W16(cpu.y + 0x3A) & 0x0020)) return;
            if (OBJ_Y(o) >= OBJ_Y(cpu.y)) return;
        }
        if (!(GameFlags & 0x2000)) {
            if (!ask_kong(0x0023)) return;
            RequestObject = cpu.y;                                      /* the Kong that is below it: the request leaves Y alone */
        }
        o = this_object();
        OBJ_STATE(o)++;
        OBJ_4C(o) = 0x0078;
        return;
    }
    case 2:
        follow_kong();
        o = this_object();
        if (!minus(--OBJ_4C(o))) return;
        if (GameFlags & 0x2000) return;
        ASSUME(ActiveKongData < 0x1F00);
        if (W16(ActiveKongData + 0x16) != 0) return;
        OBJ_STATE(o)--;
        return;
    default: ASSUME(!"type $168 has states 0 to 2");
    }
}
NATIVE(0xBEE189, following_ground, OBJ, 0) { u16 o = entered_object(); following_ground(o, entered_state()); }

/* ---- type $16C: the falling things of a level. A list in bank $FF (its address in the table $FF5F52, by the word at $0793) holds groups:
 * word 0 = n things, +2 top of the group, +4 its bottom, then 8 bytes for each thing (x, y, the line below which it bursts, speed); the
 * x of the first and of the last thing are the group's edges. State 0 copies the groups' edges into five rows at $7E9882 (11 words each),
 * sorted by the left edge, with $FFFF behind the last. State 1 chooses the group on the screen, copies its things into records of 16
 * bytes at $7E98FA (x, 0, y, speed, burst line, height of the group, bottom, object), lets each fall (below the bottom it comes again at
 * the top) and makes one object (type $2DC, spawn $72) a frame for a record without one that is near the screen but not on it. ---- */
enum { GROUP_LEFT = 0x9882, GROUP_RIGHT = 0x9898, GROUP_TOP = 0x98AE, GROUP_BOTTOM = 0x98C4, GROUP_AT = 0x98DA,       /* $7E.... */
       THING_X = 0x98FA, THING_X_PART = 0x98FC, THING_Y = 0x98FE, THING_SPEED = 0x9900, THING_BURSTS_AT = 0x9902, THING_RANGE = 0x9904,
       THING_BOTTOM = 0x9906, THING_OBJECT = 0x9908, FALL_LISTS = 0xFF5F52, SPAWN_FALLING = 0x0072 };
#define GROUP(o)   OBJ_5C(o)            /* the chosen group's index (2 a group); $FFFF none */
#define COUNT(o)   OBJ_5E(o)            /* its number of things */
#define ROW(row, x)  W16((row) + (u32)(x))
/* `lda [TextAt],y`: the sum and the second byte's address wrap at 24 bits; where nothing answers the pointer's bank byte is read */
static u16 list_word(u16 y) { return word_after(W8(0x0044), ((u32)W8(0x0044) << 16 | TextAt) + y); }

/* $BEE31C: the group at TextAt becomes entry x; it is moved down while the one before has no smaller left edge */
static void note_group(u16 x)
{
    /* the rows have 11 places; a 12th group would be written into the next row's first place, as the original does */
    ROW(GROUP_AT, x) = TextAt;
    ROW(GROUP_TOP, x) = list_word(2);
    ROW(GROUP_BOTTOM, x) = list_word(4);
    ROW(GROUP_LEFT, x) = list_word(6);
    ROW(GROUP_RIGHT, x) = list_word(Check2 - 8);
    if (x == 0) return;
    W16(0x003A) = x;
    for (; x != 0; x -= 2) {
        if (ROW(GROUP_LEFT - 2, x) < ROW(GROUP_LEFT, x)) return;
        static const u16 rows[] = { GROUP_LEFT, GROUP_RIGHT, GROUP_TOP, GROUP_BOTTOM, GROUP_AT };
        for (int i = 0; i < 5; i++) { u16 t = ROW(rows[i] - 2, x); ROW(rows[i] - 2, x) = ROW(rows[i], x); ROW(rows[i], x) = t; }
    }
}

/* $BEE3C9: the group on the screen (a wider frame around it); of several the one ... (the second choice was never played). When it is
 * another one than before, its things are copied. */
static void choose_group(void)
{
    Tmp1A = CameraX - 0x0038; Tmp1C = Tmp1A + 0x0170;
    Tmp1E = CameraY - 0x0038; Tmp20 = Tmp1E + 0x0150;
    W16(0x003A) = 0xFFFF; W16(0x003C) = 0;
    for (u16 x = 0; ; x += 2) {
        if (ROW(GROUP_LEFT, x) >= Tmp1C) break;
        if (ROW(GROUP_RIGHT, x) < Tmp1A || ROW(GROUP_BOTTOM, x) < Tmp1E) continue;
        u16 top = ROW(GROUP_TOP, x);
        if (top >= Tmp20) continue;
        if (!minus(W16(0x003A))) {
            if (top >= W16(0x003C)) { if (top >= Tmp1E) continue; }
            else if (Check1 < Tmp1E) continue;
        }
        W16(0x003A) = x; W16(0x003C) = top; Check1 = ROW(GROUP_BOTTOM, x);
    }
    u16 o = this_object(), group = W16(0x003A);
    if (group == GROUP(o)) return;
    GROUP(o) = group;
    if (minus(group)) return;
    Check1 = ROW(GROUP_TOP, group);
    Check2 = ROW(GROUP_BOTTOM, group);
    TextAt = ROW(GROUP_AT, group);
    TextBank = 0x00FF;
    u16 count = list_word(0);
    COUNT(o) = Tmp1A = count;
    ASSUME(count >= 1 && count < 0x0600);                               /* a list's number; with 0 or thousands the original fills all of the memory */
    /* a group lies in bank $FF, where state 0 found it. With an address that is none (invented $FFFF) its things would be read on in
     * bank 0: low memory and, from the 62nd thing, the stack page, which the C does not have as the original has it */
    ASSUME((u32)TextAt + 6 + (u32)count * 8 <= 0x10000);
    u16 at = 6;
    for (u32 x = 0; Tmp1A != 0; x += 0x10, Tmp1A--, at += 8) {
        ROW(THING_X, x) = list_word(at);
        ROW(THING_X_PART, x) = 0;
        ROW(THING_Y, x) = list_word(at + 2);
        ROW(THING_BURSTS_AT, x) = list_word(at + 4);
        ROW(THING_SPEED, x) = list_word(at + 6);
        ROW(THING_BOTTOM, x) = Check2;
        ROW(THING_RANGE, x) = Check2 - Check1;
    }
}

/* $BEE4A5: every thing of the group falls by its speed (1/256 pixels; the part is the byte before the y); below the bottom: up by the range */
static void things_fall(void)
{
    u16 o = this_object();
    if (minus(GROUP(o))) return;
    u16 count = COUNT(o);
    ASSUME(count >= 1 && count < 0x0600);
    W16(0x003A) = count;
    for (u32 x = 0; W16(0x003A) != 0; x += 0x10, W16(0x003A)--) {
        u16 speed = ROW(THING_SPEED, x);
        Check1 = minus(speed) ? 0xFFFF : 0;
        u32 place = (W8(THING_Y - 1 + x) | (u32)ROW(THING_Y, x) << 8) + (speed | (u32)(Check1 & 0xFF) << 16);
        W8(THING_Y - 1 + x) = place;
        u16 y = place >> 8;
        if (y >= ROW(THING_BOTTOM, x)) y -= ROW(THING_RANGE, x);
        ROW(THING_Y, x) = y;
    }
}

/* $BEE4E9: one object for a thing that has none, is inside a frame around the screen, above its burst line, and not on the screen itself */
static void make_one_thing(void)
{
    Tmp1A = CameraX - 0x0030; Tmp1C = Tmp1A + 0x0160;
    Tmp1E = CameraY - 0x0030; Tmp20 = Tmp1E + 0x0140;
    OtherObject = COUNT(this_object()) << 4;                            /* the original counts in this word */
    for (;;) {
        u16 x = OtherObject - 0x0010;
        if (minus(x)) return;
        OtherObject = x;
        if (ROW(THING_OBJECT, x) != 0) continue;
        if (ROW(THING_X, x) < Tmp1A || ROW(THING_X, x) >= Tmp1C) continue;
        u16 y = ROW(THING_Y, x);
        if (y < Tmp1E || y >= Tmp20 || y >= ROW(THING_BURSTS_AT, x)) continue;
        if ((u16)(ROW(THING_X, x) - CameraX) < 0x0128 && (u16)(y - CameraY) < 0x0108) continue;
        break;
    }
    if (!spawn(SPAWN_FALLING)) return;
    u16 x = OtherObject, new = NewObject;
    OBJ_X(new) = ROW(THING_X, x);
    W16(new + 0x14) = ROW(THING_X_PART, x);
    OBJ_Y(new) = ROW(THING_Y, x);
    OBJ_YSPEED(new) = ROW(THING_SPEED, x);
    OBJ_5C(new) = x;
    ROW(THING_OBJECT, x) = new;
}

static void falling_list(u16 o, u16 state)
{
    switch (state) {
    case 0: {
        TextBank = 0x00FF;
        TextAt = word_after(FALL_LISTS >> 16, FALL_LISTS + (u32)W16(0x0793));       /* `lda f:$FF5F52,x`: behind the bank's end comes bank 0 */
        u16 x = 0;
        for (;; x += 2) {
            u16 count = list_word(0);
            if (count == 0) break;
            Check1 = count;
            Check2 = (u16)(count << 3) + 6 + (count >> 13 & 1);         /* the carry of the last shift gets into the sum */
            note_group(x);
            TextAt += Check2;
        }
        /* Quirk kept: the list of variant $0C (levels 58 and others, see docs/items.md) has 11 groups, as many as a row has places, so
         * the $FFFF behind the last left edge is written into the first place of the next row: the right edge of the first group
         * (after sorting) is $FFFF from then on. choose_group() finds that $FFFF as the 12th left edge and ends there. */
        ROW(GROUP_LEFT, x) = 0xFFFF;
        for (int i = 0x0A; i >= 0; i -= 2) ROW(THING_OBJECT, i) = 0;    /* six words from there: not the objects of six things */
        o = this_object();
        GROUP(o) = 0xFFFF;
        COUNT(o) = 0;
        OBJ_STATE(o)++;
        return;
    }
    case 1: {
        bool has_objects = false;
        if (COUNT(o) != 0) {
            ASSUME(COUNT(o) < 0x0600);
            for (int x = (COUNT(o) - 1) * 16; x >= 0 && !has_objects; x -= 0x10) has_objects = ROW(THING_OBJECT, x) != 0;
        }
        if (!has_objects) choose_group();                               /* the group stays while one of its things is an object */
        things_fall();
        make_one_thing();
        return;
    }
    default: ASSUME(!"type $16C has states 0 and 1");
    }
}
NATIVE(0xBEE2C7, falling_list, OBJ, 0) { u16 o = entered_object(); falling_list(o, entered_state()); }

/* ---- type $2DC: the object of a falling thing (+5C: its record). It moves around its own place by its program, can be stood on, and
 * is gone when it leaves a frame around the screen; below its burst line (never played) it bursts into the barrel's pieces. ---- */
/* $BEE60E */
static bool out_of_frame(void)
{
    Tmp1A = CameraX - 0x0040; Tmp1C = Tmp1A + 0x0180;
    Tmp1E = CameraY - 0x0038; Tmp20 = Tmp1E + 0x0160;
    u16 o = this_object();
    if (OBJ_X(o) < Tmp1A || OBJ_X(o) >= Tmp1C || OBJ_Y(o) < Tmp1E || OBJ_Y(o) >= Tmp20) return true;
    hold_level_sound(0x001E);
    return false;
}
NATIVE(0xBEE5D7, falling_thing_riders, RTL, A | C | Z) { original(0xBEC04E, RTL); }       /* the deferred call: `jsl StandOnBox; rtl` */

static void falling_thing(u16 o, u16 state)
{
    switch (state) {
    case 0: {
        u16 record = OBJ_5C(o);
        ASSUME(record < 0x6000);
        W16(o + 0x54) = OBJ_X(o) = OBJ_2C(o) = ROW(THING_X, record);
        W16(o + 0x56) = OBJ_Y(o) = OBJ_32(o) = ROW(THING_Y, record);
        OBJ_58(o) = 0;
        OBJ_STATE(o)++;
    }   /* and on */
    case 1: {
        move_own_place(o);
        bool out = out_of_frame();
        o = this_object();
        u16 record = OBJ_5C(o);
        ASSUME(record < 0x6000);
        if (out) { ROW(THING_OBJECT, record) = 0; remove_object(); return; }
        if (OBJ_Y(o) >= ROW(THING_BURSTS_AT, record)) {
            play_sound(0x060C);
            o = this_object();
            ROW(THING_OBJECT, OBJ_5C(o)) = 0;
            OBJ_VISIBLE(o) = 0;
            barrel_pieces();
            remove_object();
            return;
        }
        defer_call(0xE5D7, 0xBE);
        animate();
        return;
    }
    default: ASSUME(!"type $2DC has states 0 and 1");
    }
}
NATIVE(0xBEE58C, falling_thing, OBJ, 0) { u16 o = entered_object(); falling_thing(o, entered_state()); }

/* ---- $BEE919 (others call $BEC048): the thing being run is a platform that is ground only while a Kong is over it. +5C is the height at
 * which it rests, +5E how far from it it still counts, +68 a pause after it has thrown a Kong. Its box (fixed, number 5) becomes
 * Platform1's edges (+4C to +52), unless it is not Platform1 yet and the active Kong's x is inside the box (or the other one's, with +3A
 * bit $20 and without GameFlags $4000).
 * A Kong that touches it then is thrown up: request by KongContactOne ($455), with the speed's sign kept and its height from the box. ---- */
static void kong_platform(void)
{
    u16 o = this_object();
    if (OBJ_68(o) != 0) OBJ_68(o)--;
    u16 away = OBJ_5C(o) - OBJ_Y(o);
    if (away != 0) {
        if (o == Platform1) Platform1 = 0;
        if ((u16)(away + 8) >= OBJ_5E(o)) { cpu.x = o; return; }
    }
    fixed_hit_box(0x0005);
    bool ground = o == Platform1;
    if (!ground) {
        u16 x = OBJ_X(active_kong());
        if (!(x >= OwnLeft && (u16)(x + 1) < OwnRight)) {
            ground = true;
            if (!(GameFlags & 0x4000) && (W16(o + 0x3A) & 0x0020)) {
                x = OBJ_X(other_kong());
                /* left of the box the original tests the same again and again: it would never come back */
                ASSUME(x >= OwnLeft);
                if ((u16)(x + 1) < OwnRight) ground = false;
            }
        }
    }
    if (ground) {
        o = this_object();
        Platform1 = o;
        OBJ_4C(o) = OwnLeft; W16(o + 0x4E) = OwnRight; W16(o + 0x50) = OwnTop; W16(o + 0x52) = OwnBottom;
        W16(o + 0x3A) |= 0x1000;
    }
    o = this_object();
    cpu.x = o;
    if (OBJ_68(o) != 0) return;
    load_hit_box();
    /* the test jumps through $1864, which only $BCE313 and $BCE421 write (as in kong_in_box()); with another address there (invented:
     * $E59D) the original runs into the middle of an instruction and the engine's C does not */
    ASSUME((W16(0x1864) == KONG_TEST_ACTIVE || W16(0x1864) == KONG_TEST_OTHER) && W8(0x1866) == 0xBC);
    cpu.a = 0x0455; original(0xBEC2F9, RTL);
    if (!cpu.c) return;
    if (Request == 0x0014 && !ask_kong(0x0015)) return;
    u16 x = thing_or_low(cpu.x), kong = thing_or_low(OtherObject);
    RequestArg(1) = (u16)(W16(x + 0x50) - W16(kong + 0x16)) << 4;
    RequestArg(0) = minus(RequestArg(0)) ? 0xFE80 : 0x0180;
    W16(x + 0x68) = 0x000F;
}
NATIVE(0xBEE919, kong_platform, RTL, X) { kong_platform(); }
