/* The object engine, part 2: speeds ($B9E0E9-$B9E123, $B9EE6E-$B9EE8F, $B9F478-$B9F611). docs/objects.md
 * Not in C yet: the movement programs ($B9E02A, table $B9E042) and the move with ground ($B9EEA0). */
#include "game.h"
#include "object.h"
#include "engine.h"

/* scratch of the rates (also the animation's: $42, $44 in the direct page) */
#define Part1 W16(0x0042)
#define Part2 W16(0x0044)

/* $B9E0EC: X += OBJ_XSPEED, 24 bits */
void add_x_speed(u16 object)
{
    ASSUME(is_object(object));
    u32 fine = OBJ_X_FINE(object) + OBJ_XSPEED(object);
    OBJ_X_FINE(object) = fine;
    W8(object + 0x13) += ((s16)OBJ_XSPEED(object) < 0 ? 0xFF : 0) + (fine >> 16);
}
NATIVE(0xB9E0EC, add_x_speed, RTS, Y) { add_x_speed(cpu.y); }

/* $B9E108: Y += OBJ_YSPEED */
void add_y_speed(u16 object)
{
    ASSUME(is_object(object));
    u32 fine = OBJ_Y_FINE(object) + OBJ_YSPEED(object);
    OBJ_Y_FINE(object) = fine;
    W8(object + 0x17) += ((s16)OBJ_YSPEED(object) < 0 ? 0xFF : 0) + (fine >> 16);
}
NATIVE(0xB9E108, add_y_speed, RTS, Y) { add_y_speed(cpu.y); }

/* $B9E0E9: Y first, then X */
void add_speeds(u16 object) { add_y_speed(object); add_x_speed(object); }
NATIVE(0xB9E0E9, add_speeds, RTS, Y) { add_speeds(cpu.y); }

/* $B9EE78: falling: OBJ_YSPEED += gravity of the kind, but a speed downwards never gets larger than the kind's largest. (A speed that is already
 * larger and still rising is cut to it; one going up is not limited.) */
void apply_gravity(void)
{
    u16 object = this_object();
    u16 speed = constant(CONST_GRAVITY) + OBJ_YSPEED(object);
    if ((s16)speed >= 0 && speed >= constant(CONST_FALL_MAX)) speed = constant(CONST_FALL_MAX);
    OBJ_YSPEED(object) = speed;
}
NATIVE(0xB9EE78, apply_gravity, RTS, X | Y) { apply_gravity(); cpu.x = CurObject; cpu.y = CONST_FALL_MAX; }

/* The 26 rates of the table $B9F4F0: how much of the difference a speed goes in one frame. Each is a sum of shifts; some leave their parts in $42/$44.
 * *carry: what the last shift, addition or subtraction leaves; a caller of approach_y_target() reads it ($B6B9F2, tools/results.py). */
static u16 sum(u16 a, u16 b, bool *carry) { *carry = (u32)a + b > 0xFFFF; return a + b; }
static u16 shifted(u16 d, int by, bool *carry) { *carry = d >> (by - 1) & 1; return d >> by; }
static u16 approach_step(u16 rate, u16 d, bool *carry)
{
    switch (rate) {
    case 0:  return shifted(d, 8, carry);
    case 1:  return shifted(d, 7, carry);
    case 2:  return shifted(d, 6, carry);
    case 3:  return shifted(d, 5, carry);
    case 4:  Part1 = d >> 5; return sum(d >> 7, Part1, carry);
    case 5:  Part1 = d >> 5; return sum(d >> 6, Part1, carry);
    case 6:  Part1 = d >> 5; Part2 = d >> 6; return sum((d >> 7) + Part1, Part2, carry);
    case 7:  return shifted(d, 4, carry);
    case 8:  Part1 = d >> 4; return sum(d >> 6, Part1, carry);
    case 9:  Part1 = d >> 4; return sum(d >> 5, Part1, carry);
    case 10: Part1 = d >> 4; Part2 = d >> 5; return sum((d >> 6) + Part1, Part2, carry);
    case 11: return shifted(d, 3, carry);
    case 12: Part1 = d >> 3; return sum(d >> 4, Part1, carry);
    case 13: return shifted(d, 2, carry);
    case 14: Part1 = d >> 2; *carry = d >> 4 >= Part1; return Part1 - (d >> 4);
    case 15: Part1 = d >> 2; return sum(d >> 3, Part1, carry);
    case 16: Part1 = d >> 2; Part2 = d >> 3; return sum((d >> 4) + Part2, Part1, carry);
    case 17: return shifted(d, 1, carry);
    case 18: Part1 = d >> 1; return sum(d >> 4, Part1, carry);
    case 19: Part1 = d >> 1; return sum(d >> 3, Part1, carry);
    case 20: Part1 = d >> 1; Part2 = d >> 3; return sum((d >> 4) + Part1, Part2, carry);
    case 21: Part1 = d >> 1; return sum(d >> 2, Part1, carry);
    case 22: Part1 = d >> 1; Part2 = d >> 2; return sum((d >> 4) + Part2, Part1, carry);
    case 23: Part1 = d >> 1; Part2 = d >> 2; return sum((d >> 3) + Part2, Part1, carry);
    case 24: Part1 = d; return sum(-(d >> 4), Part1, carry);
    default: ASSUME(rate == 25); return d;       /* the table has 26 entries; the carry stays that of the subtraction before */
    }
}

/* the speed goes towards the goal by the rate's part of the difference; when that part is 0 it is there */
static u16 approach(u16 speed, u16 goal, u16 rate, bool *carry, bool *there)
{
    u16 difference = goal - speed;
    *carry = goal >= speed;
    bool up = (s16)difference >= 0;
    u16 step = approach_step(rate, up ? difference : -difference, carry);
    *there = step == 0;
    if (*there) return goal;
    return up ? sum(speed, step, carry) : sum(speed, -step, carry);
}

/* $B9F4B0: OBJ_XSPEED of the object being run goes to OBJ_XTARGET + OBJ_XPUSH */
static bool approach_x(u16 rate)
{
    u16 object = this_object();
    bool carry, there;
    OBJ_XSPEED(object) = approach(OBJ_XSPEED(object), OBJ_XTARGET(object) + OBJ_XPUSH(object), rate, &carry, &there);
    if (there) sum(OBJ_XTARGET(object), OBJ_XPUSH(object), &carry);      /* the original adds them once more for the result */
    return carry;
}
void approach_x_target(u16 rate) { approach_x(rate); }
NATIVE(0xB9F4B0, approach_x_target, RTL, X | Y | C) { cpu.c = approach_x(cpu.a); cpu.x = cpu.y = CurObject; }

/* $B9F478: OBJ_YSPEED goes to OBJ_YTARGET */
static bool approach_y(u16 rate)
{
    u16 object = this_object();
    bool carry, there;
    OBJ_YSPEED(object) = approach(OBJ_YSPEED(object), OBJ_YTARGET(object), rate, &carry, &there);
    return carry;
}
void approach_y_target(u16 rate) { approach_y(rate); }
NATIVE(0xB9F478, approach_y_target, RTL, X | Y | C) { cpu.c = approach_y(cpu.a); cpu.x = cpu.y = CurObject; }

/* $B9EE6E */
bool turn_to_x_target(void) { return approach_x(constant(CONST_TURN)); }
NATIVE(0xB9EE6E, turn_to_x_target, RTS, X | Y | C) { cpu.c = approach_x(constant(CONST_TURN)); cpu.x = cpu.y = CurObject; }

/* $B9EE64: the same for OBJ_YSPEED */
bool turn_to_y_target(void) { return approach_y(constant(CONST_TURN)); }
NATIVE(0xB9EE64, turn_to_y_target, RTS, X | Y | C) { cpu.c = approach_y(constant(CONST_TURN)); cpu.x = cpu.y = CurObject; }
