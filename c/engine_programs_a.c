/* The object engine, part 10: movement programs, first group: the plain ones. docs/objects.md, "Movement programs"
 * Programs 1-3, 12-15, 21, 29, 53, 58, 59, 61, 63 of the table $B9E042. Each is a `case` of programs_a(); c/engine_programs.c chooses and is
 * what tools/ccheck.py compares ($B9E02A, $B9E02E). All of these leave by their `rts`. A program leaves Y and the carry to the caller. */
#include "game.h"
#include "object.h"
#include "engine.h"
#include "engine_programs.h"

#define F8(o, at)   W8((o) + (at))
#define F16(o, at)  W16((o) + (at))
#define CameraMaxX  W16(0x04BC)

/* the carry that AddXSpeed ($B9E0EC) and AddYSpeed ($B9E108) leave: out of the top byte of the 24 bits */
static bool add_carry(u32 fine, u16 speed, u8 top)
{
    return top + (speed & 0x8000 ? 0xFF : 0) + ((fine + speed) >> 16) > 0xFF;
}
static bool add_x_with_carry(u16 o) { bool c = add_carry(OBJ_X_FINE(o), OBJ_XSPEED(o), F8(o, 0x13)); add_x_speed(o); return c; }
static bool add_y_with_carry(u16 o) { bool c = add_carry(OBJ_Y_FINE(o), OBJ_YSPEED(o), F8(o, 0x17)); add_y_speed(o); return c; }
static bool add_both_with_carry(u16 o) { add_y_speed(o); return add_x_with_carry(o); }

/* $B9E57C: to and fro in x like program 5, with the fields in other places: +62 home, +66 pace, +65 reach to the left, +64 to the right; and it
 * turns only when it is past the left end, not on it. Gives the carry of its last comparison. */
static bool pace_x_66(u16 o, u16 step)
{
    ASSUME(step < 2);                                      /* the table $B9E588 has two entries */
    if (step == 0) {
        F16(o, 0x62) = OBJ_X(o);
        F16(o, 0x66) = OBJ_XTARGET(o);
        F16(o, 0x5B)++;
        return false;
    }
    bool turn, carry;
    if (OBJ_XTARGET(o) & 0x8000) {
        u16 end = F16(o, 0x62) - F8(o, 0x65);
        turn = end > OBJ_X(o); carry = end >= OBJ_X(o);
    } else {
        u16 end = F16(o, 0x62) + F8(o, 0x64);
        turn = end < OBJ_X(o); carry = !turn;
    }
    if (turn) OBJ_XTARGET(o) = F16(o, 0x66) = -F16(o, 0x66);
    return carry;
}

/* $B9E5D8, one half: every `period` frames (+19 for x, +18 for y; counted in +2D, +2C) the amount that is added to the wanted speed changes its
 * sign: the wanted speed swings. A count of 0 = not at all. */
static void swing(u16 o, int count, int period, int amount, int target)
{
    if (F8(o, count) == 0) return;
    if (--F8(o, count) == 0) {
        F8(o, count) = F8(o, period);
        F16(o, amount) = -F16(o, amount);
    }
    cpu.c = (u32)F16(o, target) + F16(o, amount) > 0xFFFF;
    F16(o, target) += F16(o, amount);
}

/* $B9E548: keeps the object inside the level: x from $108 to the camera's largest x + $F8. At an end the speed is 0, and if it wanted to go on
 * that way the wanted speed too, with bit 1 of OBJ_CONTACT (a wall). */
void keep_in_level(u16 o)
{
    u16 x = OBJ_X(o), end = 0x0108;
    cpu.c = 1;
    if (x == end) return;
    if (x > end) {
        end = CameraMaxX + 0x00F8;
        if (end >= x) return;
    }
    OBJ_X(o) = end;
    bool against = (OBJ_XTARGET(o) ^ OBJ_XSPEED(o)) & 0x8000;
    OBJ_XSPEED(o) = 0;
    if (against) return;
    OBJ_XTARGET(o) = 0;
    OBJ_CONTACT_WORD(o) |= 0x0002;
    cpu.c = 0;
}

/* $B9EB66: falls faster ($100 more a frame) and bounces on the floor at +6A, losing a quarter of its speed */
static void bounce_on_floor(u16 o)
{
    OBJ_YSPEED(o) += 0x0100;
    add_y_speed(o);
    u16 y = OBJ_Y(o), floor = F16(o, 0x6A);
    cpu.c = y >= floor;
    if ((u16)(y - floor) & 0x8000) return;                 /* above it; the original writes y again */
    if (!(OBJ_YSPEED(o) & 0x8000)) {
        Tmp1A = OBJ_YSPEED(o) >> 2;
        OBJ_YSPEED(o) = -(OBJ_YSPEED(o) - Tmp1A);
        cpu.c = 1;
    }
    OBJ_Y(o) = floor;
}

/* False: not one of this group. `step` is the high byte of OBJ_MOVEMENT. On entry the carry is clear (the choosing shifts). */
bool programs_a(u16 program, u16 step, u16 o)
{
    cpu.y = o;
    switch (program) {
    case 1: cpu.c = add_both_with_carry(o); return true;                         /* $B9E0E9: goes with its speeds */
    case 2: cpu.c = add_x_with_carry(o); return true;                            /* $B9E0EC */
    case 3: cpu.c = add_y_with_carry(o); return true;                            /* $B9E108 */
    case 12:                                                                     /* $B9E573: to and fro, the second kind */
        pace_x_66(o, step); add_speeds(o); cpu.c = turn_to_x_target();
        return true;
    case 13: case 53:                                                            /* $B9E5CF, $B9E9A2: turns to both wanted speeds */
        turn_to_x_target(); turn_to_y_target(); cpu.c = add_both_with_carry(o);
        return true;
    case 14:                                                                     /* $B9E5D8: the wanted speeds swing; nothing moves here */
        cpu.c = 0;
        swing(o, 0x2D, 0x19, 0x1A, 0x30);
        swing(o, 0x2C, 0x18, 0x1C, 0x34);
        return true;
    case 15: cpu.c = pace_x_66(o, step); return true;                            /* $B9E626: only the turning of program 12 */
    case 21:                                                                     /* $B9E7DE: falls */
        turn_to_x_target(); apply_gravity(); cpu.c = add_both_with_carry(o);
        return true;
    case 29: keep_in_level(o); return true;                                      /* $B9E548 */
    case 58:                                                                     /* $B9EB21: falls to the floor at +5E, then no program */
        apply_gravity(); add_y_speed(o);
        cpu.c = F16(o, 0x5E) >= OBJ_Y(o);
        if (!cpu.c) { OBJ_Y(o) = F16(o, 0x5E); OBJ_MOVEMENT(o) = 0; }
        return true;
    case 59: turn_to_y_target(); cpu.c = add_y_with_carry(o); return true;       /* $B9EB37 */
    case 61: bounce_on_floor(o); return true;                                    /* $B9EB66 */
    case 63: add_speeds(o); cpu.c = turn_to_x_target(); return true;             /* $B9EBF2 */
    default: return false;
    }
}
