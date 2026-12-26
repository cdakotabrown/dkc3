/* The object engine, part 12: movement programs, third group: throws, arcs and chases. docs/objects.md, "Movement programs"
 * Programs 10, 16-20, 24-26, 54, 60, 62, 69-73 of the table $B9E042. Each is a `case` of programs_c(); c/engine_programs.c chooses and is
 * what tools/ccheck.py compares ($B9E02A, $B9E02E).
 * Programs 16-20, 24-26, 69 and 70 do not leave by `rts`: they pull the return address that MoveBy's `jsr` pushed and leave with `rtl`, straight
 * to MoveByProgram's caller, with the carry as their answer (set: it has arrived, or turned). All they skip is MoveBy's `ldx CurObject`, and X
 * is the object then anyway, so here they are cases like the others. */
#include "game.h"
#include "ram.h"
#include "object.h"
#include "engine.h"
#include "engine_programs.h"
#include "engine_ground.h"

#define F8(o, at)   W8((o) + (at))
#define F16(o, at)  W16((o) + (at))
enum { SINES = 0xB9F278 };                                 /* 256 words, a full turn */

static bool plus(u16 difference) { return !(difference & 0x8000); }
static u16 swapped(u16 v) { return v << 8 | v >> 8; }
static u16 read16(u16 reg) { u16 low = regr8(reg); return low | regr8(reg + 1) << 8; }

static bool add_carry(u32 fine, u16 speed, u8 top) { return top + (speed & 0x8000 ? 0xFF : 0) + ((fine + speed) >> 16) > 0xFF; }
static bool add_x_with_carry(u16 o) { bool c = add_carry(OBJ_X_FINE(o), OBJ_XSPEED(o), F8(o, 0x13)); add_x_speed(o); return c; }
static bool add_both_with_carry(u16 o) { add_y_speed(o); return add_x_with_carry(o); }

/* a distance in pixels gone in `frames` frames, as a speed in 1/256 pixels: the hardware divides twice (the whole part, then the remainder) */
static u16 speed_for(u16 distance, u8 frames)
{
    reg16(0x4204, distance); reg8(0x4206, frames);
    u16 whole = swapped(read16(0x4214));
    reg16(0x4204, swapped(read16(0x4216))); reg8(0x4206, frames);
    return whole | read16(0x4214);
}
static u16 signed_speed_for(u16 from, u16 to, u8 frames, u16 *y_left)
{
    u16 d = to - from, distance = plus(d) ? d : -d;
    *y_left = (distance & 0xFF00) | frames;                /* `tay` with an 8-bit A takes the other half along */
    u16 speed = speed_for(distance, frames);
    return plus(d) ? speed : -speed;
}

/* $B9E711 (up = true) and $B9E883: the speeds of a throw from where the object is to the place +62/+64 in byte +6A frames, with the gravity
 * byte +66 a frame: x speed = distance / frames, y speed = distance / frames -+ gravity * frames / 2. $B9E711 is for a gravity that is added
 * each frame (the throw goes up first), $B9E883 for one that is taken away. Y and the carry afterwards are the leftovers. */
static void aim(u16 o, bool up)
{
    u16 y_left;
    u8 frames = F8(o, 0x6A);
    OBJ_XSPEED(o) = signed_speed_for(OBJ_X(o), F16(o, 0x62), frames, &y_left);
    reg8(0x4202, F8(o, 0x66)); reg8(0x4203, frames);
    u16 half = read16(0x4216) >> 1;
    OBJ_YSPEED(o) = up ? -half : half;
    u16 speed = signed_speed_for(OBJ_Y(o), F16(o, 0x64), frames, &y_left);
    cpu.c = (u32)speed + OBJ_YSPEED(o) > 0xFFFF;
    OBJ_YSPEED(o) += speed;
    cpu.y = y_left;
}

/* $B9E7C0: one frame of a throw: the frames left (+6A) count down; at 0 it has arrived (carry set), else gravity and the step */
static bool throw_step(u16 o, bool land)
{
    if (--F16(o, 0x6A) == 0) {
        if (land) { OBJ_X(o) = F16(o, 0x62); OBJ_Y(o) = F16(o, 0x64); }
        return true;
    }
    OBJ_YSPEED(o) += F16(o, 0x66);
    add_speeds(o);
    cpu.y = o;
    return false;
}

/* $B9F260, $B9F26A and $B9E520: sine and cosine of an angle (256 = a full turn) times the radius in the high byte of $3E */
static u16 times_radius(u16 value)
{
    bool negative = !plus(value);
    if (negative) value = -value;
    reg16(0x4202, value | W16(0x003E));
    read16(0x4216);
    u16 product = read16(0x4217) & 0x00FF;
    return negative ? product : -product;                  /* the sign is turned over (probably the table is of minus sines) */
}
static u16 sine(u16 angle) { return rom16(SINES + (angle & 0x00FF) * 2); }
static void leave_sine(u16 angle) { cpu.x = (angle & 0x00FF) * 2; cpu.a = sine(angle); cpu.c = 0; set_nz(cpu.a); }
/* $B9F260, $B9F26A for the other banks ($B9E009, $B9E00C): the word of the table for the angle in A, without a radius; Y is kept (enemies read it) */
NATIVE(0xB9F260, sine_of, RTL, A | X | Y | C | Z | N) { leave_sine(cpu.a); }
NATIVE(0xB9F26A, cosine_of, RTL, A | X | Y | C | Z | N) { leave_sine(cpu.a + 0x0040); }
NATIVE(0xB9E009, enter_sine_of, RTL, A | X | Y | C | Z | N) { native_sine_of(); }
NATIVE(0xB9E00C, enter_cosine_of, RTL, A | X | Y | C | Z | N) { native_cosine_of(); }

/* $B9E4EE: the place on a circle round +5C/+5E: radius the high byte of +62, angle the byte +61. Leaves the data bank at $B9. */
void place_on_circle(u16 o)
{
    cpu.db = 0xB9;
    W16(0x003E) = F16(o, 0x62) & 0xFF00;
    W16(0x0040) = F8(o, 0x61);
    OBJ_X(o) = times_radius(sine(W16(0x0040))) + F16(o, 0x5C);
    u16 height = times_radius(sine(W16(0x0040) + 0x40));
    cpu.c = (u32)(u16)~height + F16(o, 0x5E) + 1 > 0xFFFF;
    OBJ_Y(o) = F16(o, 0x5E) - height;
}

/* $B9E9AB: the wanted speeds point to the active Kong: 8 times the distance, at most 8 times the kind's first number */
static u16 towards(u16 from, u16 to)
{
    u16 d = to - from;
    if (plus(d)) return (d < Tmp1A ? d : Tmp1A) << 3;
    d = -d;
    return (u16)-(d < Tmp1A ? d : Tmp1A) << 3;
}

/* $B9ED5A, $B9ED8A: walks towards the active Kong: the pace (in `pace`) changes its sign when the Kong is on the other side. The sides are
 * told by bit 14 of the difference in x against bit 14 of OBJ_ATTR (probably meant: the sign against the way it looks). */
static void chase(u16 o, int pace, u16 rate)
{
    u16 kong = ActiveKong;
    ASSUME(kong < 0x1F00);
    if (((OBJ_X(kong) - OBJ_X(o)) ^ OBJ_ATTR(o)) & 0x4000)
        if (!((OBJ_ATTR(o) ^ F16(o, pace)) & 0x4000)) F16(o, pace) = -F16(o, pace);
    OBJ_XTARGET(o) = F16(o, pace);
    approach_x_target(rate);
    apply_gravity();
    move_with_ground();
}

/* False: not one of this group. `step` is what MoveBy was given. On entry the carry is clear. */
bool programs_c(u16 program, u16 step, u16 o)
{
    cpu.y = o;
    switch (program) {
    case 10:                                                                     /* $B9E468: round a circle: the angle +60 grows by the x speed */
        if (step == 0) {
            F16(o, 0x5C) = OBJ_X(o); F16(o, 0x5E) = OBJ_Y(o);
            OBJ_XSPEED(o) = OBJ_XTARGET(o);
            F16(o, 0x5B)++;
        }
        F16(o, 0x60) += OBJ_XSPEED(o);
        place_on_circle(o);
        return true;
    case 16:                                                                     /* $B9E629: up and down between +5C - byte +5F and +5C + byte +5E; never seen running */
        if (F8(o, 0x5B) == 0) {
            F16(o, 0x5C) = OBJ_Y(o);
            F16(o, 0x60) = OBJ_YTARGET(o);
            F16(o, 0x5B)++;
            cpu.c = 0;
            return true;
        } else {
            bool turn = OBJ_YTARGET(o) & 0x8000 ? (u16)(F16(o, 0x5C) - F8(o, 0x5F)) >= OBJ_Y(o) : (u16)(F16(o, 0x5C) + F8(o, 0x5E)) < OBJ_Y(o);
            if (turn) OBJ_YTARGET(o) = F16(o, 0x60) = -F16(o, 0x60);
            turn_to_y_target();
            cpu.c = turn;
            return true;
        }
    case 17:                                                                     /* $B9E68D: goes; at y +5C or below the y speed turns round (carry); never seen running */
        turn_to_x_target(); turn_to_y_target(); add_speeds(o);
        cpu.c = OBJ_Y(o) >= F16(o, 0x5C);
        if (cpu.c) OBJ_YSPEED(o) = -OBJ_YSPEED(o);
        return true;
    case 18:                                                                     /* $B9E6A5: goes in x until it is at +5E or past it (carry) */
        add_x_speed(o);
        cpu.c = plus(F16(o, 0x5E) - OBJ_X(o)) == ((OBJ_XTARGET(o) & 0x8000) != 0);
        if (cpu.c) OBJ_X(o) = F16(o, 0x5E);
        return true;
    case 19: {                                                                   /* $B9E6C2: a throw at the object +6C, which may move meanwhile; never seen running */
        u16 target = F16(o, 0x6C);
        ASSUME(target < 0x1F00);
        if (step == 0) {
            F16(o, 0x62) = OBJ_X(target); F16(o, 0x64) = OBJ_Y(target);
            aim(o, true);
            F16(o, 0x5B)++;
        } else {
            if (--F16(o, 0x6A) == 0) { cpu.c = 1; return true; }
            OBJ_X(o) += OBJ_X(target) - F16(o, 0x62); F16(o, 0x62) = OBJ_X(target);
            OBJ_Y(o) += OBJ_Y(target) - F16(o, 0x64); F16(o, 0x64) = OBJ_Y(target);
        }
        OBJ_YSPEED(o) += F16(o, 0x66);
        add_speeds(o);
        cpu.y = o; cpu.c = 0;
        return true;
    }
    case 20:                                                                     /* $B9E7B6: a throw to +62/+64 in +6A frames; there: carry */
        if (step == 0) { aim(o, true); F16(o, 0x5B)++; }
        cpu.c = throw_step(CurObject, true);
        return true;
    case 24:                                                                     /* $B9E86E: a throw with the gravity upwards; goes on as program 20 */
        aim(o, false);
        F16(o, 0x66) = -F16(o, 0x66);
        OBJ_MOVEMENT(o) = 0x0114;
        cpu.c = throw_step(CurObject, true);
        return true;
    case 25: {                                                                   /* $B9E8E1: along an arc at the height +5E until the angle +60 reaches +64 (carry) */
        bool back = OBJ_XSPEED(o) & 0x8000;
        if (F16(o, 0x64) < F16(o, 0x60) ? !back : back) { cpu.c = 1; return true; }
        F16(o, 0x60) += OBJ_XSPEED(o);
        W16(0x003E) = F16(o, 0x62) & 0xFF00;
        OBJ_X(o) = times_radius(sine(F8(o, 0x61))) + F16(o, 0x5C);
        OBJ_Y(o) = F16(o, 0x5E);
        cpu.c = 0;
        return true;
    }
    case 26:                                                                     /* $B9E91A: program 20 that does not put the object on the place at the end */
        if (step == 0) { aim(o, true); F16(o, 0x5B)++; }
        cpu.c = throw_step(CurObject, false);
        return true;
    case 54: {                                                                   /* $B9E9AB: follows the active Kong; never seen running */
        u16 kong = ActiveKong;
        ASSUME(kong < 0x1F00);
        Tmp1A = constant(0);
        OBJ_XTARGET(o) = towards(OBJ_X(o), OBJ_X(kong));
        OBJ_YTARGET(o) = towards(OBJ_Y(o), OBJ_Y(kong));
        turn_to_x_target(); turn_to_y_target(); cpu.c = add_both_with_carry(o);
        return true;
    }
    case 60: {                                                                   /* $B9EB3D: falls by the numbers at AnimKong (+8 gravity, +A the most) to the floor +60; never seen running */
        u16 numbers = AnimKong;
        ASSUME(numbers < 0x1F00);
        add_y_speed(o);
        u16 speed = W16(numbers + 8) + OBJ_YSPEED(o);
        if (plus(speed) && speed >= W16(numbers + 0x0A)) speed = W16(numbers + 0x0A);
        OBJ_YSPEED(o) = speed;
        cpu.y = numbers;
        cpu.c = F16(o, 0x60) >= OBJ_Y(o);
        if (!plus(F16(o, 0x60) - OBJ_Y(o))) { OBJ_Y(o) = F16(o, 0x60); OBJ_MOVEMENT(o) = 0; OBJ_STATE(o)++; }
        return true;
    }
    case 62:                                                                     /* $B9EB98: up and down like program 6, and rests 8 frames (+68) at each end; never seen running */
        if (F16(o, 0x68) != 0) { F16(o, 0x68)--; cpu.c = 0; return true; }
        if (F8(o, 0x5B) == 0) {
            F16(o, 0x5E) = OBJ_Y(o);
            F16(o, 0x66) = OBJ_YTARGET(o);
            F16(o, 0x5B)++;
        } else {
            bool turn = OBJ_YTARGET(o) & 0x8000 ? (u16)(F16(o, 0x5E) - F8(o, 0x65)) > OBJ_Y(o) : (u16)(F16(o, 0x5E) + F8(o, 0x64)) < OBJ_Y(o);
            if (turn) { OBJ_YTARGET(o) = F16(o, 0x66) = -F16(o, 0x66); F16(o, 0x68) = 8; }
        }
        add_y_speed(o);
        cpu.c = turn_to_y_target();
        return true;
    case 69:                                                                     /* $B9ED25: a throw that moves with the ground */
        if (step == 0) { aim(o, true); F16(o, 0x5B)++; }
        o = CurObject;
        OBJ_YSPEED(o) += F16(o, 0x66);
        move_with_ground();
        return true;
    case 70:                                                                     /* $B9ED40: walks until x is at +62 or past it (carry) */
        turn_to_x_target();
        move_with_ground();
        o = CurObject;
        cpu.y = OBJ_XTARGET(o);
        cpu.c = (OBJ_X(o) >= F16(o, 0x62)) == plus(OBJ_XTARGET(o));
        return true;
    case 71: chase(o, 0x5E, F16(o, 0x5C)); return true;                          /* $B9ED5A: never seen running */
    case 72: chase(o, 0x66, F16(o, 0x64)); return true;                          /* $B9ED8A */
    case 73: approach_x_target(1); apply_gravity(); move_with_ground(); return true;      /* $B9EDBA: never seen running */
    default: return false;
    }
}
