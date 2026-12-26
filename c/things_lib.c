/* What the bosses and the sideshow share: random numbers, distances, directions, priorities ($B5F0C0-$B5F357, $B5A150). docs/things.md */
#include "things.h"

/* ---- random numbers ---- */

/* $B5F2F6: the same shift register as next_random() ($808C60), but in this copy the lowest bit comes from the carry flag that the caller happens
 * to have, and Random0 counts one further. (The same code is in DKC2, there and here with Random0 and Random1 at $00:0002.) */
u16 random_step(bool carry)
{
    u16 r0 = Random0, r1 = Random1;
    u16 middle = r0 >> 8 | r1 << 8;             /* the word at $03: across both */
    u16 number = middle ^ (u16)(r1 << 1 | carry);
    Random1 = r0;
    Random0 = number + 1;
    return number;
}
NATIVE(0xB5F2F6, random_step, RTL, A | X | Y) { cpu.a = random_step(cpu.c); }

/* $B5F2B9: 0..n-1. n above 255 is halved until it fits the divider, and the rest doubled again: then only every 2nd, 4th... number can come. */
u16 random_below(u16 n, bool carry)
{
    u16 number = random_step(carry), rest;
    int halved = 0;
    while (n >= 0x100) { n >>= 1; halved++; }
    hw_divide(number, n, &rest);
    return rest << halved;
}
NATIVE(0xB5F2B9, random_below, RTL, A | X | Y | C) { u16 n = cpu.a; cpu.a = random_below(cpu.a, cpu.c); cpu.c = n < 0x100; }

/* ---- distances ---- */

/* $B5F1B2 */
u16 sign_extend(u16 v) { return (u16)(s8)v; }
NATIVE(0xB5F1B2, sign_extend, RTL, A | X | Y | C | N) { cpu.a = sign_extend(cpu.a); cpu.n = cpu.a >> 15; }

/* $B5F1BF */
bool compare_places(u16 a, u16 b)
{
    u16 dx = OBJ_X(a) - OBJ_X(b), dy = OBJ_Y(a) - OBJ_Y(b);
    Tmp1E = minus(dx) | minus(dy) << 1;
    Tmp1A = distance(OBJ_X(a), OBJ_X(b));
    Tmp1C = distance(OBJ_Y(a), OBJ_Y(b));
    return OBJ_Y(a) >= OBJ_Y(b);
}
NATIVE(0xB5F1BF, compare_places, RTL, A | X | Y | C) { cpu.c = compare_places(held(cpu.x), held(cpu.y)); cpu.a = Tmp1C; }

/* $B5F1E4 */
u16 tmp_times(u8 factor) { return hw_multiply(factor, Tmp1A) >> 8; }
NATIVE(0xB5F1E4, tmp_times, RTL, A | X | Y) { cpu.a = tmp_times(cpu.a); }

/* $B5F1F8: in eighths of a circle, clockwise from "up" as seen from the object: 0 the place Tmp1E, Tmp20 is above it, 2 right, 4 below, 6 left. The
 * border between two directions lies where one distance is half of the other. Leaves the distances in Tmp1A and Tmp1C. */
u16 direction_to(u16 object)
{
    u16 x = OBJ_X(object), y = OBJ_Y(object);
    bool right = minus(x - Tmp1E), below = minus(y - Tmp20);
    Tmp1A = distance(x, Tmp1E);
    Tmp1C = distance(y, Tmp20);
    if (Tmp1C < Tmp1A) {                        /* more to the side: is it still level after half of that way? */
        u16 h = Tmp1A >> 1;
        if (right) return below ? ((u16)(h + y) < Tmp20 ? 3 : 2) : ((u16)(y - h) >= Tmp20 ? 1 : 2);
        return below ? ((u16)(h + y) < Tmp20 ? 5 : 6) : ((u16)(y - h) >= Tmp20 ? 7 : 6);
    }
    u16 h = Tmp1C >> 1;
    if (right) return below ? ((u16)(h + x) < Tmp1E ? 3 : 4) : ((u16)(h + x) < Tmp1E ? 1 : 0);
    return below ? ((u16)(x - h) >= Tmp1E ? 5 : 4) : ((u16)(x - h) >= Tmp1E ? 7 : 0);
}
NATIVE(0xB5F1F8, direction_to, RTL, A | X | Y) { cpu.a = direction_to(held(cpu.x)); }

/* ---- the picture ---- */

/* $B5F30C, $B5F314 */
void turn_x(u16 object) { OBJ_ATTR(object) ^= ATTR_FLIP_X; }
void turn_y(u16 object) { OBJ_ATTR(object) ^= ATTR_FLIP_Y; }
NATIVE(0xB5F30C, turn_x, RTS, X | C) { turn_x(held(cpu.x)); }
NATIVE(0xB5F314, turn_y, RTS, X) { turn_y(held(cpu.x)); }

/* $B5A150: priority = 0000, 1000, 2000 or 3000 */
void put_priority(u16 object, u16 priority) { OBJ_ATTR(object) = merge(OBJ_ATTR(object), priority, ATTR_PRIORITY); }
NATIVE(0xB5A150, put_priority, RTS, X | Y | C) { put_priority(held(cpu.x), cpu.a); }

/* ---- bosses ---- */

/* $B5F0F0: bits 0-2 belong to the sideshow (its text) and stay */
void clear_boss_flags(void) { BossFlags &= 0x0007; }
NATIVE(0xB5F0F0, clear_boss_flags, RTS, 0) { clear_boss_flags(); }

/* $B5F0E0: request 23 to the Kong, in the name of the active Kong itself (probably: hurt) */
void ask_kong_23(void) { if (ask_kong(0x23)) AskKongBy = ActiveKong; }
NATIVE(0xB5F0E0, ask_kong_23, RTS, X) { ask_kong_23(); }

/* What a boss leaves behind: spawn number, or the next one (+2) when the level had been won before. $B5F11F: the prize shares the pictures that are there;
 * $B5F13A: it always gets its own place in VRAM. */
#define WonBefore (LevelState(LevelNumber) & LEVEL_WON)
#define A_LEVEL ASSUME(LevelNumber < 256)       /* a level's number; the original reads the list of the levels' states ($0632) with the whole word as the index, and a larger one leaves the memory */
void spawn_level_prize(u16 number)
{
    A_LEVEL;
    if (WonBefore) spawn(number + 2); else spawn_no_slot(number);
    OBJ_VISIBLE(NewObject) = 0;
}
NATIVE(0xB5F11F, spawn_level_prize, RTS, X | C) { spawn_level_prize(cpu.y); cpu.x = NewObject; }
void spawn_level_prize_slot(u16 number)
{
    A_LEVEL;
    spawn(WonBefore ? number + 2 : number);
    OBJ_VISIBLE(NewObject) = 0;
}
NATIVE(0xB5F13A, spawn_level_prize_slot, RTS, X | Y | C) { spawn_level_prize_slot(cpu.y); cpu.x = NewObject; }

/* $B5F0FB: when $1BCF has run out the picture gets dark, and when it is dark the level is left (world: leave_by_reason, which does not come back) */
bool leave_when_dark(void)                      /* true: left */
{
    if (W16(0x04EC) == 0) {
        LeaveReason = 0;
        cpu.s -= 3;                             /* called with jsl, and does not come back */
        leave_by_reason();
        return true;
    }
    if (W16(0x1BCF) != 0 && --W16(0x1BCF) == 0) set_brightness(0x830F);
    return false;
}
NATIVE(0xB5F0FB, leave_when_dark, RTS, 0) { leave_when_dark(); }
NATIVE(0xB5F0F7, leave_when_dark_far, RTL, 0) { cpu.s -= 2; if (!leave_when_dark()) cpu.s += 2; }       /* for another bank ($B58033); the `jsr`'s two bytes are on the stack */

/* $B680C9 (area enemies) and $B5F172, which moves it first */
void fall_out_and_end(void) { original(0xB680C9, OBJ); }
void fall_and_end(void) { run_movement(); animate(); fall_out_and_end(); }
NATIVE(0xB5F172, fall_and_end, OBJ, 0) { fall_and_end(); }

/* ---- for other banks: no call of these was seen ---- */

/* $B5F14A, $B5F152: bit 0 of what may touch the object (X) */
NATIVE(0xB5F14A, set_collides_bit, RTL, X) { OBJ_COLLIDES(held(cpu.x)) |= 1; }
NATIVE(0xB5F152, clear_collides_bit, RTL, X) { OBJ_COLLIDES(held(cpu.x)) &= ~1; }
/* $B5F348, $B5F350: a push: added to the speed, which becomes the target, too */
/* X need not be an object: $B6CEFD calls push_y with what $1B89 holds, and in the sideshow's game 1 that is 4, so the push goes into $0032 and $0038
 * (th_tent1; a bug of the original, kept). Hence the plain "dp,x" of the original and not held(). */
static void push_at(u8 speed, u8 target)         /* bank 0, whatever is there; where nothing answers the bus still holds the operand */
{
    cpu.a += word_after(speed, (u16)(cpu.x + speed)); reg16((u16)(cpu.x + speed), cpu.a); reg16((u16)(cpu.x + target), cpu.a);
}
NATIVE(0xB5F348, push_x, RTL, A | X) { push_at(0x2A, 0x30); }
NATIVE(0xB5F350, push_y, RTL, A | X | Y) { push_at(0x2E, 0x34); }

/* $B5F31C: A / Y with 8 bits behind the point (the high byte of the result is the whole part, as long as it fits) */
static u16 divide_fixed(u16 a, u8 b)
{
    u16 rest, whole = hw_divide(a, b, &rest);
    return swap_bytes(whole) | hw_divide(swap_bytes(rest), b, NULL);
}
NATIVE(0xB5F31C, divide_fixed, RTL, A) { cpu.a = divide_fixed(cpu.a, cpu.y); }

/* $B5F183: the movement program works on the place that the object keeps in +$2C, +$32 (own use), not on the one where it is drawn */
bool move_hidden_place(void)
{
    u16 o = this_object();
    OBJ_X_BEFORE(o) = OBJ_X(o);
    OBJ_Y_BEFORE(o) = OBJ_Y(o);
    OBJ_X(o) = OBJ_2C(o);
    OBJ_Y(o) = OBJ_32(o);
    bool done = run_movement();
    u16 x = OBJ_X(o), y = OBJ_Y(o);
    OBJ_X(o) = OBJ_2C(o); OBJ_2C(o) = x;
    OBJ_Y(o) = OBJ_32(o); OBJ_32(o) = y;
    return done;
}
NATIVE(0xB5F183, move_hidden_place, RTL, X | C) { cpu.c = move_hidden_place(); cpu.x = CurObject; }
