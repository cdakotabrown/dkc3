/* Routines of the animation scripts, part 8 ($B9BD9B-$B9BF68): the map's and the scenes' objects (animations from $2D7 on), chance,
 * single switches. docs/anims.md
 * "o" is the object in X at entry. */
#include "anims.h"
#include "engine_spawn.h"
#include "kernel.h"
#include "sound.h"

/* ---- chance ---- */

/* $B9BD9B: one of two */
static bool asks_coin(void) { return next_random() & 0x0001; }
NATIVE(0xB9BD9B, asks_coin, RTS, C) { cpu.c = asks_coin(); }

/* $B9BDC0: the answer is the carry that the random number routine leaves: the bit that fell out of its register (bit 15 of
 * Random1 before). The `and #7` behind the call has no effect on it; probably "one of eight" was meant. */
static bool asks_random_carry(void) { bool top = Random1 & 0x8000; next_random(); return top; }
NATIVE(0xB9BDC0, asks_random_carry, RTS, C) { cpu.c = asks_random_carry(); }

/* $B9BE18: 31 times of 32 */
static bool asks_mostly(void) { return next_random() & 0x001F; }
NATIVE(0xB9BE18, asks_mostly, RTS, C) { cpu.c = asks_mostly(); }

/* ---- single things ---- */

/* $B9BDA8: 8 pixels to the left */
static void step_left_8(u16 o) { OBJ_X(o) -= 8; }
NATIVE(0xB9BDA8, step_left_8, RTS, 0) { step_left_8(script_object()); }

/* $B9BDB1: animation $2E3 once the picture is $3AA2 or a later one */
static void animation_2e3_from_picture(u16 o) { if (OBJ_FRAME(o) >= 0x3AA2) begin_animation(0x02E3); }
NATIVE(0xB9BDB1, animation_2e3_from_picture, RTS, 0) { animation_2e3_from_picture(script_object()); }

/* $B9BDC8: bit 8 of MapFlags is cleared, unless GameProgress is 8 */
static void clear_map_flag_8(void) { if (W16(0x05E5) != 8) W16(0x05FB) &= ~0x0100; }
NATIVE(0xB9BDC8, clear_map_flag_8, RTS, 0) { clear_map_flag_8(); }

/* $B9BDD7, after each step: a counter in bits 8-10 of $062D. While it is not 0: one less, and the word becomes that and bit 15
 * alone; the object in +68 keeps its +5E in +60 and gets $14 there; this one shows the picture $80A5 and its script goes on at $73E3. */
static u16 partner_thing(u16 o) { ASSUME(has_block(OBJ_68(o))); return OBJ_68(o); }
static void count_down_062d(u16 o)
{
    u16 count = W16(0x062D) & 0x0700;
    if (count == 0) return;
    W16(0x062D) = (count - 0x0100) | 0x8000;
    u16 p = partner_thing(o);
    OBJ_60(p) = OBJ_5E(p);
    OBJ_5E(p) = 0x0014;
    OBJ_FRAME(o) = 0x80A5;
    OBJ_ANIM_SCRIPT(o) = 0x73E3;
    OBJ_ANIM_ROUTINE(o) = 0;
}
NATIVE(0xB9BDD7, count_down_062d, RTS, 0) { count_down_062d(script_object()); }

/* $B9BE03: the object in +68 gets its +5E back */
static void restore_5e(u16 o) { u16 p = partner_thing(o); OBJ_5E(p) = OBJ_60(p); }
NATIVE(0xB9BE03, restore_5e, RTS, 0) { restore_5e(script_object()); }

/* $B9BE0C: the object in +4C notes this one in its +5C */
static void tell_owner(u16 o) { ASSUME(has_block(OBJ_4C(o))); OBJ_5C(OBJ_4C(o)) = o; }
NATIVE(0xB9BE0C, tell_owner, RTS, 0) { tell_owner(script_object()); }

/* $B9BE11: bit 13 of $061F */
static void set_061f_bit_13(void) { W16(0x061F) |= 0x2000; }
NATIVE(0xB9BE11, set_061f_bit_13, RTS, 0) { set_061f_bit_13(); }

/* $B9BE25: is +5C clear? It is cleared. */
static bool asks_5c_clear(u16 o) { bool clear = OBJ_5C(o) == 0; OBJ_5C(o) = 0; return clear; }
NATIVE(0xB9BE25, asks_5c_clear, RTS, C) { cpu.c = asks_5c_clear(script_object()); }

/* $B9BE45: are there not exactly five wheels in the machine (the high byte of Wheels)? $B9BE2F: the same, with sound $48 when
 * there are five */
static bool asks_not_five_wheels(void) { return W8(0x0604) != 5; }
NATIVE(0xB9BE45, asks_not_five_wheels, RTS, C) { cpu.c = asks_not_five_wheels(); }
static bool asks_not_five_wheels_sound(void)
{
    if (asks_not_five_wheels()) return true;
    level_sound(0x48);
    return false;
}
NATIVE(0xB9BE2F, asks_not_five_wheels_sound, RTS, C) { cpu.c = asks_not_five_wheels_sound(); }

/* $B9BE54: +6C pixels down, or up when it looks left */
static void step_y_by_6c(u16 o) { OBJ_Y(o) += mirrored(o, OBJ_6C(o)); }
NATIVE(0xB9BE54, step_y_by_6c, RTS, 0) { step_y_by_6c(script_object()); }

/* $B9BE6B: the object whose address is in +18 gets $30 in its +5C */
static void set_5c_of_18(u16 o) { ASSUME(has_block(W16(o + 0x18))); OBJ_5C(W16(o + 0x18)) = 0x0030; }
NATIVE(0xB9BE6B, set_5c_of_18, RTS, 0) { set_5c_of_18(script_object()); }

/* $B9BE74: is SceneStart at most $200? No script names it. */
static bool asks_scene_start_200(void) { return W16(0x15E8) <= 0x0200; }
NATIVE(0xB9BE74, asks_scene_start_200, RTS, C) { cpu.c = asks_scene_start_200(); }

/* $B9BE7B: the camera at ($100, $100) */
static void camera_at_100(void) { CameraX = 0x0100; CameraY = 0x0100; }
NATIVE(0xB9BE7B, camera_at_100, RTS, 0) { camera_at_100(); }

/* $B9BE85: the wanted speed in x is the script's word; $B9BE88: the speed in y */
static void script_xtarget(u16 o, u16 speed) { OBJ_XTARGET(o) = speed; }
NATIVE(0xB9BE85, script_xtarget, RTS, 0) { script_xtarget(script_object(), cpu.a); }
static void script_yspeed(u16 o, u16 speed) { OBJ_YSPEED(o) = speed; }
NATIVE(0xB9BE88, script_yspeed, RTS, 0) { script_yspeed(script_object(), cpu.a); }

/* $B9BE8B, $B9BE93: make the things $3EA, $3EC; $B9BE9B: $3EE, which the object being run keeps in +5C; $B9BED4: $34E */
NATIVE(0xB9BE8B, spawn_3ea, RTS, 0) { spawn(0x03EA); }
NATIVE(0xB9BE93, spawn_3ec, RTS, 0) { spawn(0x03EC); }
static void spawn_3ee_and_keep(void) { spawn(0x03EE); OBJ_5C(run_object()) = NewObject; }
NATIVE(0xB9BE9B, spawn_3ee_and_keep, RTS, 0) { spawn_3ee_and_keep(); }
NATIVE(0xB9BED4, spawn_34e, RTS, 0) { spawn_no_slot(0x034E); }

/* $B9BEA9, after each step: the object in +5C shows the picture 9 after this one's and looks the same way */
static void lead_kept(u16 o)
{
    u16 kept = OBJ_5C(o);
    ASSUME(has_block(kept));
    OBJ_FRAME(kept) = OBJ_FRAME(o) + 0x002D;
    OBJ_ATTR(kept) = ((OBJ_ATTR(o) ^ OBJ_ATTR(kept)) & ATTR_FLIP_X) ^ OBJ_ATTR(kept);
}
NATIVE(0xB9BEA9, lead_kept, RTS, 0) { lead_kept(script_object()); }

/* $B9BEC3: +2C counts up to $1F; the count, or $20 once it is full, goes to the sound area's $B28021 (probably the pitch of a sound) */
static void count_up_pitch(u16 o)
{
    u16 next = OBJ_2C(o) + 1;
    if ((s16)(next - 0x0020) < 0) OBJ_2C(o) = next;
    set_sound_pitch(next);
}
NATIVE(0xB9BEC3, count_up_pitch, RTS, 0) { count_up_pitch(script_object()); }

/* $B9BEDC: unless ThingsToMove is $69 the script goes on at $7BC0 */
static void go_on_unless_69(u16 o) { if (W16(0x1D35) != 0x0069) OBJ_ANIM_SCRIPT(o) = 0x7BC0; }
NATIVE(0xB9BEDC, go_on_unless_69, RTS, 0) { go_on_unless_69(script_object()); }

/* $B9BEEA: the animation of the object in +5C stands still; $B9BEF3: it runs again */
static void kept_animation_speed(u16 o, u16 speed) { ASSUME(has_block(OBJ_5C(o))); OBJ_ANIM_SPEED(OBJ_5C(o)) = speed; }
NATIVE(0xB9BEEA, stop_kept_animation, RTS, 0) { kept_animation_speed(script_object(), 0x0000); }
NATIVE(0xB9BEF3, run_kept_animation, RTS, 0) { kept_animation_speed(script_object(), 0x0100); }

/* $B9BEFC: the speed in x is 0; $B9BEFF: a pixel and a half a frame */
static void x_speed(u16 o, u16 speed) { OBJ_XSPEED(o) = speed; }
NATIVE(0xB9BEFC, x_speed_0, RTS, 0) { x_speed(script_object(), 0x0000); }
NATIVE(0xB9BEFF, x_speed_180, RTS, 0) { x_speed(script_object(), 0x0180); }

/* $B9BF05, $B9BF37, after each step: the script goes on at one of four places of a list, by chance; the second four when $1D47
 * is `second`. The routine ends. Scratch: $3E. */
static void go_on_by_chance(u16 o, u32 places, u16 second)
{
    Tmp3E = W16(0x1D47) == second ? 8 : 0;
    OBJ_ANIM_SCRIPT(o) = rom16(places + (next_random() & 0x0006) + Tmp3E);
    OBJ_ANIM_ROUTINE(o) = 0;
}
NATIVE(0xB9BF05, go_on_by_chance, RTS, 0) { go_on_by_chance(script_object(), 0xB9BF27, 2); }
NATIVE(0xB9BF37, go_on_by_chance_2, RTS, 0) { go_on_by_chance(script_object(), 0xB9BF59, 3); }
