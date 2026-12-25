/* The object engine, part 13: movement programs, the last group. docs/objects.md, "Movement programs"
 * Programs 9 (along a path), 11 (a pendulum), 22 and 23 (to a height), 27, 55, 56 (to and fro with other rules) and 57 of the table $B9E042.
 * Each is a `case` of programs_d(); c/engine_programs.c chooses and is what tools/ccheck.py compares ($B9E02A, $B9E02E). All leave by `rts`. */
#include "game.h"
#include "ram.h"
#include "object.h"
#include "engine.h"
#include "engine_programs.h"

#define F8(o, at)   W8((o) + (at))
#define F16(o, at)  W16((o) + (at))
#define Tmp1C       W16(0x001C)
#define Tmp1E       W16(0x001E)
#define Tmp20       W16(0x0020)

static bool plus(u16 difference) { return !(difference & 0x8000); }
static u16 read16(u16 reg) { u16 low = regr8(reg); return low | regr8(reg + 1) << 8; }
static void play_sound(u16 sound) { cpu.a = sound; original(0xB28012, RTL); }
static u16 sign_extended(u16 byte) { return byte & 0x80 ? byte | 0xFF00 : byte; }       /* $B58021 */
static bool add_carry(u32 fine, u16 speed, u8 top) { return top + (speed & 0x8000 ? 0xFF : 0) + ((fine + speed) >> 16) > 0xFF; }
static void add_24(u16 at, u16 speed)
{
    u32 v = (W16(at) | (u32)W8(at + 2) << 16) + (u32)(s32)(s16)speed;
    W16(at) = v; W8(at + 2) = v >> 16;
}

/* ---- program 9: along a path ----
 * The path is a list in the bank of the object's pointer $6A-$6C; +5C is the place in it, +6A its end. An entry is 4 bytes: a point (x, y; one
 * of them may be 0 = keep) or, from $FFF5, a command with one word (two for $FFFA and $FFFB). +5E is the speed along the path (bit 15: points
 * are steps from where the object is), +60/+62 the point it goes to (the lesser distance's is set to 0), +64 the two rates of turning,
 * +66 (period, counter) and +58 a swing across the way. At the path's end: bit 15 of OBJ_STATE, no program. */
static u16 path16(u16 at) { return mem16(((u32)W8(0x006C) << 16) + at); }

/* $B9E406: speed * lesser / greater distance, by the hardware; the three numbers are halved until they fit a byte */
static u16 slope_speed(u16 o, u16 lesser, u16 greater)
{
    s16 shifts = 0;
    while (lesser >= 0x0100) { lesser >>= 1; shifts++; }
    reg8(0x4202, lesser);
    u16 speed = F16(o, 0x5E) & 0x7FFF;
    while (speed >= 0x0100) { speed >>= 1; shifts++; }
    reg8(0x4203, speed);
    reg16(0x4204, read16(0x4216));
    if (greater == 0) return 0;
    while (greater >= 0x0100) { greater >>= 1; shifts--; }
    reg8(0x4206, greater);
    u16 result = read16(0x4214);
    if (shifts < 0) return result >> -shifts;              /* at most 8 */
    return result << shifts;
}

/* $B9E251: the speeds turn to the wanted ones, each with its rate, and the swing is added to the wanted speed across the way */
static void follow(void)
{
    u16 o = CurObject, rates = F16(o, 0x64);
    if (F16(o, 0x60) != 0) rates = rates << 8 | rates >> 8;
    approach_x_target(rates & 0x00FF);
    approach_y_target(rates >> 8);
    o = CurObject;
    if (F16(o, 0x66) == 0) return;
    bool over = F16(o, 0x66) < 0x0100;
    F16(o, 0x66) -= 0x0100;
    if (over) { F8(o, 0x67) = F8(o, 0x66); F16(o, 0x58) = -F16(o, 0x58); }
    if (F16(o, 0x60) != 0) OBJ_YTARGET(o) += F16(o, 0x58); else OBJ_XTARGET(o) += F16(o, 0x58);
}

/* $B9E2A8: the next entries of the path, until one is a point (or the end) */
static void next_point(u16 o)
{
    cpu.db = 0xB9;
    W16(0x003E) = 0; W16(0x0040) = W16(0x006C);
    for (int guard = 0;; guard++) {
        ASSUME(guard < 256);                               /* a path that jumps to itself would never end, in the original neither */
        u16 at = F16(o, 0x5C);
        if (at == F16(o, 0x6A)) {                          /* the end */
            OBJ_STATE(o) |= 0x8000;
            OBJ_MOVEMENT(o) = 0;
            F16(o, 0x5C) = 0;
            return;
        }
        F16(o, 0x5C) = at + 4;
        u16 first = path16(at), second = path16(at + 2);
        if (first < 0xFFF5) {                              /* a point */
            if (F16(o, 0x5E) & 0x8000) {                   /* steps (never seen running) */
                Tmp1A = first; F16(o, 0x60) = first + OBJ_X(o);
                Tmp1C = second; F16(o, 0x62) = second + OBJ_Y(o);
            } else {
                F16(o, 0x60) = first; Tmp1A = first == 0 ? 0 : first - OBJ_X(o);
                F16(o, 0x62) = second; Tmp1C = second == 0 ? 0 : second - OBJ_Y(o);
            }
            Tmp20 = plus(Tmp1C) ? Tmp1C : -Tmp1C;
            Tmp1E = plus(Tmp1A) ? Tmp1A : -Tmp1A;
            u16 speed = F16(o, 0x5E) & 0x7FFF, other;
            if (Tmp1E < Tmp20) {                           /* further in y */
                F16(o, 0x60) = 0;
                OBJ_YTARGET(o) = plus(Tmp1C) ? speed : -speed;
                other = slope_speed(o, Tmp1E, Tmp20);
                OBJ_XTARGET(o) = plus(Tmp1A) ? other : -other;
            } else {
                F16(o, 0x62) = 0;
                OBJ_XTARGET(o) = plus(Tmp1A) ? speed : -speed;
                other = slope_speed(o, Tmp20, Tmp1E);
                OBJ_YTARGET(o) = plus(Tmp1C) ? other : -other;
            }
            o = CurObject;
            F8(o, 0x67) = F8(o, 0x66) >> 1;                /* $B9E29B: the swing starts in the middle */
            follow();
            return;
        }
        switch (first) {
        case 0xFFF5:                                       /* a sound, not for the Kong that follows */
            if (o != OtherKong) { u16 x = cpu.x, y = cpu.y; cpu.x = o; play_sound(second); cpu.x = x; cpu.y = y; }
            break;
        case 0xFFF6: OBJ_GROUND(o) = second; break;
        case 0xFFF7: OBJ_ATTR(o) = (OBJ_ATTR(o) & 0xCFFF) | second; break;      /* priority; never seen running */
        case 0xFFF8: F16(o, 0x5E) += second; break;                              /* faster or slower; never seen running */
        case 0xFFF9: OBJ_STATE(o) = second; break;
        case 0xFFFA: {                                     /* a value into a field of the object */
            u16 field = o + second;
            ASSUME(field < 0x1F00);
            W16(field) = path16(at + 4);
            o = CurObject;
            F16(o, 0x5C) += 2;
            break;
        }
        case 0xFFFB: F16(o, 0x66) = second; F16(o, 0x58) = path16(at + 4); F16(o, 0x5C) += 2; break;      /* the swing; never seen running */
        case 0xFFFC: F16(o, 0x64) = second; break;         /* the rates; never seen running */
        case 0xFFFD: F16(o, 0x5C) = second; break;         /* go to; never seen running */
        case 0xFFFE: F16(o, 0x5E) = second; break;         /* the speed */
        default:                                           /* $FFFF: no program any more; this frame still follows */
            OBJ_MOVEMENT(o) &= 0xFF00; F8(o, 0x5A) = 0; F8(o, 0x5B) = 0;
            follow();
            return;
        }
    }
}

/* has it reached the point's coordinate, or gone past it? (`cmp`, `ror`, `eor`, `bpl`: the carry of the comparison against the speed's sign) */
static bool reached(u16 point, u16 place, u16 wanted_speed)
{
    return point == place || (point >= place) == ((wanted_speed & 0x8000) != 0);
}

static void along_path(u16 o, u16 step)
{
    ASSUME(step < 2);
    if (step == 0) {                                       /* $B9E221 */
        F16(o, 0x5B)++;
        F16(o, 0x64) = 0x1919;
        F16(o, 0x66) = 0;
        F16(o, 0x58) = 0;
        next_point(o);
        return;
    }
    if (F16(o, 0x5C) != 0) {                               /* $B9E230 */
        if (F16(o, 0x60) != 0) { if (reached(F16(o, 0x60), OBJ_X(o), OBJ_XTARGET(o))) { next_point(o); return; } }
        else if (F16(o, 0x62) != 0 && reached(F16(o, 0x62), OBJ_Y(o), OBJ_YTARGET(o))) { next_point(o); return; }
    }
    follow();
}

/* ---- the others ---- */

/* $B9E4EE of c/engine_programs_c.c is asked through program 10's own step: here only what program 11 does before */
static void pendulum(u16 o, u16 step)
{
    ASSUME(step < 2);
    if (step == 0) {                                       /* $B9E493 */
        F16(o, 0x5C) = OBJ_X(o); F16(o, 0x5E) = OBJ_Y(o);
        OBJ_XSPEED(o) = OBJ_XTARGET(o);
        if (OBJ_XTARGET(o) & 0x8000) F16(o, 0x64) = F16(o, 0x64) << 8 | F16(o, 0x64) >> 8;
        F16(o, 0x5B)++;
    }
    o = CurObject;                                         /* $B9E4A9: the angle +60 swings between 0 and the byte of +64 for this way */
    u16 end = (OBJ_XTARGET(o) & 0x8000 ? F16(o, 0x64) : F16(o, 0x64) << 8) & 0xFF00;
    W16(0x003E) = end;
    u16 angle = W16(0x0040) = F16(o, 0x60);
    F16(o, 0x60) = angle + OBJ_XSPEED(o);
    bool turn = OBJ_XSPEED(o) & 0x8000 ? (u16)(end - angle) >= OBJ_XSPEED(o) : (u32)(u16)(end - angle - 1) + OBJ_XSPEED(o) > 0xFFFF;
    if (turn) OBJ_XTARGET(o) = -OBJ_XTARGET(o);
    approach_x_target(0x000A);
}

/* $B9E7F0: step 0 of programs 22 and 23: two heights from the signed bytes +5D and +5C, each 16 times the byte below or above the object */
static void note_heights(u16 o)
{
    u16 first = (u16)(sign_extended(F8(o, 0x5D)) << 4), second = (u16)(sign_extended(F8(o, 0x5C)) << 4);
    F16(o, 0x5E) = first + OBJ_Y(o);
    cpu.c = (u32)second + OBJ_Y(o) > 0xFFFF;
    F16(o, 0x5C) = second + OBJ_Y(o);
    F16(o, 0x60) = OBJ_Y(o);
    F16(o, 0x5B)++;
}

/* $B9E82A: goes up or down to the height `to`, the wanted speed turned that way; between that height and +60 (where it was) only */
static void to_height(u16 o, u16 to)
{
    Tmp1A = to;
    bool below = to > OBJ_Y(o);                            /* the height is below the object */
    if (below ? to < F16(o, 0x60) : to >= F16(o, 0x60)) { cpu.c = !below; OBJ_YSPEED(o) = 0; return; }
    if (((OBJ_YTARGET(o) & 0x8000) != 0) == below) OBJ_YTARGET(o) = -OBJ_YTARGET(o);
    turn_to_y_target();
    cpu.c = add_carry(OBJ_Y_FINE(o), OBJ_YSPEED(o), F8(o, 0x17));
    add_y_speed(o);
    cpu.y = o;
}

/* $B9E14E with program 27's fields: at home +5C - byte +61 or home + byte +60 the pace +62 and the wanted x speed turn round */
static void turn_x_at_ends(u16 o)
{
    bool turn = OBJ_XTARGET(o) & 0x8000 ? (u16)(F16(o, 0x5C) - F8(o, 0x61)) >= OBJ_X(o) : (u16)(F16(o, 0x5C) + F8(o, 0x60)) < OBJ_X(o);
    if (turn) OBJ_XTARGET(o) = F16(o, 0x62) = -F16(o, 0x62);
}

/* $B9EA30 (x) and $B9EABD (y): to and fro over +5E pixels from home +5C, +5E being +60 while +68 is not 0, else 0. When +68 changes, it turns
 * round with two sounds. At an end it waits (one sound, noted in the field +42) and does not move: the result is true. `x`: program 55. */
static bool wait_at_end(u16 o, bool x)
{
    int target = x ? 0x30 : 0x34;
    if (F8(o, 0x5B) == 0) {                                /* $B9EA17, $B9EAA4 */
        F16(o, 0x5C) = x ? OBJ_X(o) : OBJ_Y(o);
        F16(o, 0x5E) = F16(o, 0x60);
        F16(o, 0x68) = 0;
        F16(o, 0x62) = 0;
        F16(o, target) = -F16(o, target);
        F16(o, 0x5B)++;
        return false;
    }
    if (F16(o, 0x68) != F16(o, 0x62)) {
        F16(o, target) = -F16(o, target);
        if (x) F16(o, 0x42)++;
        cpu.x = o;
        play_sound(0x0763);
        play_sound(0x0565);
        o = cpu.x;
    }
    F16(o, 0x62) = F16(o, 0x68);
    cpu.y = F16(o, 0x5E) = F16(o, 0x68) != 0 ? F16(o, 0x60) : 0;
    u16 place = x ? OBJ_X(o) : OBJ_Y(o);
    bool at_end = F16(o, target) & 0x8000 ? (u16)(F16(o, 0x5C) - F16(o, 0x5E)) >= place : (u16)(F16(o, 0x5E) + F16(o, 0x5C)) < place;
    if (!at_end) { F16(o, 0x42) = 0; return false; }
    if (F16(o, 0x42) == 0) { F16(o, 0x42) = 0x0764; cpu.x = o; play_sound(0x0764); }
    return true;
}

/* False: not one of this group. `step` is what MoveBy was given. */
bool programs_d(u16 program, u16 step, u16 o)
{
    cpu.y = o;
    switch (program) {
    case 9:                                                                      /* $B9E216 */
        along_path(o, step);
        o = CurObject;
        add_y_speed(o);
        cpu.c = add_carry(OBJ_X_FINE(o), OBJ_XSPEED(o), F8(o, 0x13));
        add_x_speed(o);
        cpu.y = o;
        return true;
    case 11:                                                                     /* $B9E48B: never seen running */
        pendulum(o, step);
        place_on_circle(CurObject);
        cpu.y = CurObject;
        return true;
    case 22:                                                                     /* $B9E7E8: to one of two heights, by the byte +68; never seen running */
        ASSUME(step < 2);
        if (step == 0) note_heights(o);
        else to_height(o, F8(o, 0x68) != 0 ? F16(o, 0x5E) : F16(o, 0x5C));
        return true;
    case 23: {                                                                   /* $B9E853: the same, by whether the active Kong is above; never seen running */
        ASSUME(step < 2);
        if (step == 0) { note_heights(o); return true; }
        u16 kong = ActiveKong;
        ASSUME(kong < 0x1F00);
        cpu.y = kong;
        to_height(o, OBJ_Y(kong) >= OBJ_Y(o) ? F16(o, 0x5C) : F16(o, 0x5E));
        return true;
    }
    case 27:                                                                     /* $B9E93A: to and fro in x and y, the reach in y 4 times the byte; never seen running */
        if (F8(o, 0x5B) == 0) {
            F16(o, 0x5C) = OBJ_X(o); F16(o, 0x5E) = OBJ_Y(o);
            F16(o, 0x62) = OBJ_XTARGET(o); F16(o, 0x66) = OBJ_YTARGET(o);
            F16(o, 0x5B)++;
        } else {
            turn_x_at_ends(o);
            bool turn = OBJ_YTARGET(o) & 0x8000 ? (u16)(F16(o, 0x5E) - F8(o, 0x65) * 4) >= OBJ_Y(o) : (u16)(F16(o, 0x5E) + F8(o, 0x64) * 4) < OBJ_Y(o);
            if (turn) OBJ_YTARGET(o) = F16(o, 0x66) = -F16(o, 0x66);
        }
        add_speeds(o); turn_to_x_target(); cpu.c = turn_to_y_target();
        return true;
    case 55:                                                                     /* $B9E9FD: never seen running */
        if (wait_at_end(o, true)) { cpu.c = 1; return true; }
        o = CurObject;
        add_x_speed(o); cpu.c = turn_to_x_target(); cpu.y = o;
        return true;
    case 56:                                                                     /* $B9EA8A: never seen running */
        if (wait_at_end(o, false)) { cpu.c = 1; return true; }
        o = CurObject;
        add_y_speed(o); cpu.c = turn_to_y_target(); cpu.y = o;
        return true;
    case 57: {                                                                   /* $B9EB15: never seen running */
        /* Probably a bug: after ApplyGravity Y is 2 (the index of the kind's largest falling speed), and the program goes on with Y as the
         * object (program 21 has a `txy` here). So the x speed "of the object at 2" is added and program 6's steps work on it: the direct
         * page's words from $13 to $69. Only the turning to the wanted y speed at the end is the real object's. */
        turn_to_x_target();
        apply_gravity();
        u16 fake = CONST_FALL_MAX;
        add_24(fake + 0x11, F16(fake, 0x2A));
        ASSUME(F8(fake, 0x5B) < 2);                        /* program 6's table has two entries */
        if (F8(fake, 0x5B) == 0) {
            F16(fake, 0x5E) = F16(fake, 0x16);
            F16(fake, 0x66) = F16(fake, 0x34);
            F16(fake, 0x5B)++;
        } else {
            bool turn = F16(fake, 0x34) & 0x8000 ? (u16)(F16(fake, 0x5E) - F8(fake, 0x65)) > F16(fake, 0x16) : (u16)(F16(fake, 0x5E) + F8(fake, 0x64)) < F16(fake, 0x16);
            if (turn) F16(fake, 0x34) = F16(fake, 0x66) = -F16(fake, 0x66);
        }
        add_24(fake + 0x15, F16(fake, 0x2E));
        cpu.c = turn_to_y_target();
        cpu.y = o;
        return true;
    }
    default: return false;
    }
}
