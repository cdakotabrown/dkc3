/* The object engine, part 11: movement programs, second group: the ones that walk on the ground. docs/objects.md, "Movement programs"
 * Programs 64-68 and 74-82 of the table $B9E042 ($B9EBF8-$B9EE63). Each is a `case` of programs_b(); c/engine_programs.c chooses and is what
 * tools/ccheck.py compares ($B9E02A, $B9E02E). All of these leave by their `rts`.
 *
 * What a program leaves in Y and the carry is its answer. These programs end in MoveWithGround ($B9EEA0, move_with_ground() leaves both in
 * cpu.y and cpu.c), in the push of a slope ($B9F65E, here) or in the level's hook (the pointer at $18B1, area world's). */
#include "game.h"
#include "ram.h"
#include "object.h"
#include "engine.h"
#include "engine_programs.h"
#include "engine_ground.h"
#include "world.h"

#define F8(o, at)   W8((o) + (at))
#define F16(o, at)  W16((o) + (at))
#define WaterY      W16(0x050F)                            /* the water's surface, negative = none */

static bool plus(u16 difference) { return !(difference & 0x8000); }      /* `cmp` and `bpl` */

/* $B9F6C1: a speed kept between the two limits of a slope's entry (0 = no limit); the carry is that of the last comparison made */
static u16 limited(u16 speed, u16 entry, bool *carry)
{
    Tmp1A = speed;
    u16 least = rom16(0xB90000 + entry + 2), most = rom16(0xB90000 + entry + 4);
    if (least != 0) { *carry = least >= speed; if (plus(least - speed)) return least; }
    if (most == 0) return speed;
    *carry = most >= speed;
    return !plus(most - speed) && most < speed ? most : speed;
}

/* $B9F65E: the push of a slope. An object that stands on the ground (bits 0 and 4 of OBJ_CONTACT: on it, not on another object) gets +36 and
 * limits for its speed in x from the slope's entry: 8 entries of 3 words (push, least, most speed) for the slopes 0-7 of OBJ_GROUND, in the
 * table $B9F6DA, or $B9F70A in levels where ground goes by priority (LevelFlags $0200). Bit 15 of OBJ_GROUND: the slope goes the other way.
 * Level $24 has a current instead: +36 = $0507 for what stands (bits 0 and 8) at y $1A0 or below.
 * y_register: the original's Y before; it is still there afterwards when the object does not stand. */
static void push_by_table(u16 y_register, u16 entry)        /* $B9F66E */
{
    u16 o = this_object();
    W16(0x001C) = entry;
    cpu.x = o; cpu.y = y_register;
    if (LevelNumber == 0x0024) {
        bool in_it = (OBJ_CONTACT_WORD(o) & 0x0101) == 0x0101 && OBJ_Y(o) >= 0x01A0;
        W16(o + 0x36) = in_it ? W16(0x0507) : 0;
        cpu.c = in_it;
        return;
    }
    cpu.c = (OBJ_CONTACT_WORD(o) & 0x0011) >= 1;
    if ((OBJ_CONTACT_WORD(o) & 0x0011) != 0x0001) { W16(o + 0x36) = 0; return; }
    Tmp1A = OBJ_GROUND(o) & 0x0007;
    cpu.y = entry += Tmp1A * 6;
    u16 push = rom16(0xB90000 + entry);
    bool carry;
    if (OBJ_GROUND(o) & 0x8000) {
        W16(o + 0x36) = push;
        carry = false;
        OBJ_XSPEED(o) = limited(OBJ_XSPEED(o), entry, &carry);
    } else {
        W16(o + 0x36) = -push;
        carry = push == 0;
        OBJ_XSPEED(o) = -limited(-OBJ_XSPEED(o), entry, &carry);
    }
    cpu.c = carry;
}
void slope_push(u16 y_register) { push_by_table(y_register, LevelFlags & 0x0200 ? 0xF70A : 0xF6DA); }
NATIVE(0xB9F65E, slope_push, RTL, X | Y | C) { slope_push(cpu.y); }

/* $B9F62E ($B9E018): the same with the level's kind of ground: slippery levels (LevelFlags $0020 or $0040) have the table $B9F76A; levels with
 * bit 7 of LevelFlags2 push only what is on the ground (+1A = 0), by the table $B9F79A, or $B9F73A when the level entered is $42. Where
 * nothing is pushed Y and the carry stay what they were. */
void slope_push_of_level(u16 y_register)
{
    if (LevelFlags & 0x0060) { push_by_table(y_register, 0xF76A); return; }
    if (!(LevelFlags2 & 0x0080)) { slope_push(y_register); return; }
    u16 o = this_object();
    cpu.x = o; cpu.y = y_register;
    if (OBJ_GROUND_BELOW(o) != 0) { W16(o + 0x36) = 0; return; }
    push_by_table(y_register, StartLevel == 0x0042 ? 0xF73A : 0xF79A);
}
NATIVE(0xB9F62E, slope_push_of_level, RTL, X | Y | C) { slope_push_of_level(cpu.y); }

/* $B9EE18: the level's hook for things that move (LevelFlags bit 2), entered with the carry clear; the hook's carry is the program's answer */
static void level_hook(void)
{
    if (!(LevelFlags & 0x0004)) return;
    /* the four hooks that the loading of a level sets (c/world_load.c: none $BB9A86, by x $BB9F1F, by y $BB9F88, walls $BB9FAF); an
     * invented pointer runs bytes that are no code (seen: $1FCC, the stack then differs) */
    u16 hook = W16(0x18B1);
    ASSUME(W8(0x18B3) == 0xBB && (hook == 0x9A86 || hook == 0x9F1F || hook == 0x9F88 || hook == 0x9FAF));
    HookAnswer left = run_level_hook(cpu.y, false);        /* area world's, c/world_load.c */
    cpu.y = left.y; cpu.c = left.c;
}

/* the speed as the original quarters it: two shifts to the right, the sign taken from bit 15 first and from bit 14 the second time */
static u16 quarter(u16 v) { return (v & 0x4000) << 1 | (v & 0x8000) >> 1 | v >> 2; }

/* $B9EC09: moves with the ground; more than 16 pixels below the water's surface with a quarter of its speeds */
static void move_in_water(u16 o)
{
    if ((WaterY & 0x8000) || (u16)(WaterY + 0x0010) >= OBJ_Y(o)) { move_with_ground(); return; }
    u16 x_speed = OBJ_XSPEED(o), y_speed = OBJ_YSPEED(o);
    OBJ_XSPEED(o) = quarter(x_speed);
    OBJ_YSPEED(o) = quarter(y_speed);
    move_with_ground();
    o = CurObject;
    OBJ_YSPEED(o) = y_speed;
    OBJ_XSPEED(o) = x_speed;
}

/* $B9EBFB: turns to its x speed, moves, stays in the level, is pushed by the slope */
static void walk(u16 o)
{
    turn_to_x_target();
    move_in_water(o);
    keep_in_level(CurObject);
    slope_push(cpu.y);
}

/* The steps of programs 67, 78 and 82 (table $B9EC5C): to and fro on the ground. +5C home, +62 pace, byte +61 reach to the left, +60 to the
 * right. At a wall (bit 1 of OBJ_CONTACT) it turns and takes a new home, so that the wall is the end of its reach. */
static void pace_on_ground(u16 o, u16 step)
{
    ASSUME(step < 3);
    bool edge = (OBJ_GROUND(o) & 0x0007) == 6;             /* the kind of ground below: 6 (probably where the ground ends) */
    switch (step) {
    case 0:                                                /* $B9EC62 */
        F16(o, 0x5C) = OBJ_X(o);
        F16(o, 0x5E) = OBJ_Y(o);
        F16(o, 0x62) = OBJ_XTARGET(o);
        F16(o, 0x5B)++;
        break;
    case 1:                                                /* $B9EC72 */
        if (edge) { F16(o, 0x5B)++; break; }               /* never seen running */
        if (OBJ_CONTACT_WORD(o) & 0x0002) {
            if (F16(o, 0x62) & 0x8000) {
                u16 home = F8(o, 0x61) + OBJ_X(o);
                F16(o, 0x5C) = home >= 0x0100 ? home : 0x0100;
            } else {
                F16(o, 0x5C) = OBJ_X(o) - F8(o, 0x60);
            }
            OBJ_XTARGET(o) = F16(o, 0x62) = -F16(o, 0x62);
        } else {
            bool turn = OBJ_XTARGET(o) & 0x8000 ? (u16)(F16(o, 0x5C) - F8(o, 0x61)) >= OBJ_X(o) : (u16)(F16(o, 0x5C) + F8(o, 0x60)) < OBJ_X(o);
            if (turn) OBJ_XTARGET(o) = F16(o, 0x62) = -OBJ_XTARGET(o);
        }
        break;
    default:                                               /* $B9ECFC, never seen running */
        if (edge) break;
        F16(o, 0x62) = -F16(o, 0x62);
        OBJ_CONTACT_WORD(o) |= 0x0002;
        F16(o, 0x5B)--;
        break;
    }
}

/* at a wall: the wanted speed and the pace turn round */
static void turn_at_wall(void)
{
    u16 o = CurObject;
    cpu.y = o;
    if (OBJ_CONTACT_WORD(o) & 0x0002) OBJ_XTARGET(o) = F16(o, 0x62) = -F16(o, 0x62);
}

/* False: not one of this group. `step` is what MoveBy was given. */
bool programs_b(u16 program, u16 step, u16 o)
{
    switch (program) {
    case 64: apply_gravity(); walk(o); return true;                              /* $B9EBF8: falls and walks */
    case 65: move_in_water(o); return true;                                      /* $B9EC09 */
    case 66: {                                                                   /* $B9EC3C: 64, and turns round at a wall */
        u16 wanted = OBJ_XTARGET(o);
        apply_gravity(); walk(o);
        o = CurObject;
        if (OBJ_CONTACT_WORD(o) & 0x0002) OBJ_XTARGET(o) = -wanted;
        cpu.y = wanted;
        return true;
    }
    case 67: pace_on_ground(o, step); apply_gravity(); walk(o); return true;     /* $B9EC55: to and fro on the ground */
    case 68: turn_to_x_target(); apply_gravity(); move_with_ground(); return true;      /* $B9ED1A */
    case 74: move_with_ground(); turn_to_x_target(); apply_gravity(); slope_push(CONST_FALL_MAX); return true;      /* $B9EDC9 */
    case 75: move_with_ground(); turn_to_x_target(); slope_push(o); return true;                       /* $B9EDD8: 74 without falling */
    case 76: apply_gravity(); turn_to_x_target(); move_with_ground(); turn_at_wall(); return true;     /* $B9EDE4 */
    case 77: turn_to_x_target(); move_with_ground(); turn_at_wall(); return true;                      /* $B9EDE7: 76 without falling */
    case 78: pace_on_ground(o, step); walk(o); return true;                      /* $B9EE06: 67 without falling */
    case 79: apply_gravity(); walk(o); level_hook(); return true;                /* $B9EE0D: 64 and the level's hook */
    case 80:                                                                     /* $B9EE21: floats: turns to both speeds, moves, stays in the level */
        turn_to_y_target(); turn_to_x_target(); move_in_water(o); keep_in_level(CurObject);
        return true;
    case 81: apply_gravity(); turn_to_x_target(); move_in_water(o); slope_push(cpu.y); level_hook(); return true;    /* $B9EE2E */
    case 82: pace_on_ground(o, step); apply_gravity(); walk(o); level_hook(); return true;       /* $B9EE4C: 67 and the hook; never seen running */
    default: return false;
    }
}
