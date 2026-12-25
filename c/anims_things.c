/* Routines of the animation scripts, part 6 ($B9B592-$B9B9C3, $B9BA23-$B9BA69): things and enemies: turning round, leaving,
 * pictures that follow another object, single switches of the levels. docs/anims.md
 * These animations are plain ones (SetAnimation), not the Kongs'. "o" is the object in X at entry. */
#include "anims.h"
#include "engine.h"
#include "engine_away.h"
#include "sound.h"
#define ExitTaken W16(0x04EA)          /* area world */

/* an object that this one keeps in a field */
static u16 kept_object(u16 a) { ASSUME(has_block(a)); return a; }

/* ---- turning round ---- */

/* $B9B867: the animation `animation` if the object wants a speed in x and looks against it */
void turn_to_wanted(u16 o, u16 animation)
{
    if (OBJ_XTARGET(o) != 0 && looks_against(o, OBJ_XTARGET(o))) begin_animation(animation);
}
NATIVE(0xB9B867, turn_to_wanted, RTS, 0) { turn_to_wanted(script_object(), cpu.y); }
/* $B9B592: with animation $11F */
NATIVE(0xB9B592, turn_with_11f, RTS, 0) { turn_to_wanted(script_object(), 0x011F); }

/* Half the distance of the active Kong from the point `range` behind... in the original's own terms: (Kong's x - own x + range) / 2,
 * with its sign. Below `range` (unsigned) the Kong is within `range` on either side. Bit 14 of it is set when the Kong is on the left. */
static u16 kong_offset(u16 o, u16 range) { return asr(OBJ_X(active_kong()) - OBJ_X(o) + range, 1); }

/* $B9B88D: the animation (A) if the active Kong is `+68` or more away and on the side that the object does not look at */
void turn_to_far_kong(u16 o, u16 animation)
{
    Tmp1A = animation;
    u16 offset = kong_offset(o, OBJ_68(o));
    if (offset >= OBJ_68(o) && ((offset ^ OBJ_ATTR(o)) & ATTR_FLIP_X)) begin_animation(animation);
}
NATIVE(0xB9B88D, turn_to_far_kong, RTS, 0) { turn_to_far_kong(script_object(), cpu.a); }

/* $B9B8B1: the same with 8 pixels */
void turn_to_kong(u16 o, u16 animation)
{
    Tmp1A = animation;
    u16 offset = kong_offset(o, 8);
    if (offset >= 8 && ((offset ^ OBJ_ATTR(o)) & ATTR_FLIP_X)) begin_animation(animation);
}
NATIVE(0xB9B8B1, turn_to_near_kong, RTS, 0) { turn_to_kong(script_object(), cpu.a); }

/* ---- pictures that follow another object's animation (the Kongs' animations $3B and $C2) ----
 * +5C is another object; this one shows the picture `first` + 5 * that one's animation number. */

/* $B9B6DC: 5 * the animation number of the object in +5C (the carry of the shifts is added as the original does: 0 for any number of an animation) */
static u16 five_times_its_animation(u16 o)
{
    u16 number = OBJ_ANIMATION(kept_object(OBJ_5C(o)));
    return (number << 2) + number + (number >> 14 & 1);
}
NATIVE(0xB9B6DC, five_times_its_animation, RTS, A | X) { cpu.a = five_times_its_animation(script_object()); }

/* the script goes on at `at` with the picture for the other one's animation at once */
static void follow_picture(u16 o, u16 at, u16 first)
{
    OBJ_ANIM_SCRIPT(o) = at;
    OBJ_ANIM_TIME(o) = 0;
    OBJ_FRAME(o) = five_times_its_animation(o) + first;
}
/* $B9B667: when the other one's animation is not 0; $B9B66F: not 6. Kong 1's. */
static void follow_unless(u16 o, u16 number, u16 at, u16 first)
{
    if (OBJ_ANIMATION(kept_object(OBJ_5C(o))) != number) follow_picture(o, at, first);
}
NATIVE(0xB9B667, follow_unless_0, RTS, 0) { follow_unless(script_object(), 0, 0x3FE4, 0x1135); }
NATIVE(0xB9B66F, follow_unless_6, RTS, 0) { follow_unless(script_object(), 6, 0x3FE4, 0x1135); }
/* $B9B690, $B9B698: Kong 2's */
NATIVE(0xB9B690, follow_unless_0_kong_2, RTS, 0) { follow_unless(script_object(), 0, 0x400A, 0x1987); }
NATIVE(0xB9B698, follow_unless_6_kong_2, RTS, 0) { follow_unless(script_object(), 6, 0x400A, 0x1987); }

/* ---- leaving ---- */

/* $B9B84C: the object being run is removed. Its block keeps being written: the routine after each step ends and the place in the script
 * is counted on by one. */
void remove_and_end_script(void)
{
    remove_object();
    u16 o = run_object();
    OBJ_ANIM_ROUTINE(o) = 0;
    OBJ_ANIM_SCRIPT(o)++;
}
NATIVE(0xB9B84C, remove_and_end_script, RTS, 0) { remove_and_end_script(); }

/* $B9B841, after each step: the same as soon as the object is far enough from the picture (engine's $BBAB46) */
static void remove_when_away(void)
{
    if (!remove_if_away()) return;
    u16 o = run_object();
    OBJ_ANIM_ROUTINE(o) = 0;
    OBJ_ANIM_SCRIPT(o)++;
}
NATIVE(0xB9B841, remove_when_away, RTS, 0) { remove_when_away(); }

/* $B9BA37: removed, and the object in its +5C forgets it (that one's +5C = 0) */
static void remove_and_tell(void)
{
    remove_and_end_script();
    u16 keeper = OBJ_5C(run_object());
    if (keeper != 0) OBJ_5C(kept_object(keeper)) = 0;
}
NATIVE(0xB9BA37, remove_and_tell, RTS, 0) { remove_and_tell(); }

/* ---- small things ---- */

/* $B9B837: the object being run is turned upside down */
static void turn_over_this(void) { OBJ_ATTR(run_object()) ^= ATTR_FLIP_Y; }
NATIVE(0xB9B837, turn_over_this, RTS, 0) { turn_over_this(); }

/* $B9B88A: the next state */
static void next_state_of(u16 o) { OBJ_STATE(o)++; }
NATIVE(0xB9B88A, next_state_of, RTS, 0) { next_state_of(script_object()); }

/* $B9B8D5, after each step: +5C is the address of a word; when that is not 0 it is cleared and the script goes on at $4039 */
static void go_on_when_told(u16 o)
{
    u16 word = OBJ_5C(o);
    ASSUME(word < 0x1FFF);                                    /* read through the data bank $B9: low memory */
    if (W16(word) == 0) return;
    W16(word) = 0;
    OBJ_ANIM_SCRIPT(o) = 0x4039;
}
NATIVE(0xB9B8D5, go_on_when_told, RTS, 0) { go_on_when_told(script_object()); }

/* $B9B8E8: is $1600 clear? It is cleared. */
static bool asks_1600_clear(void) { bool clear = W16(0x1600) == 0; W16(0x1600) = 0; return clear; }
NATIVE(0xB9B8E8, asks_1600_clear, RTS, C) { cpu.c = asks_1600_clear(); }

/* $B9B8F4: 8 pixels a frame upwards, 2 to the right */
static void leap_up_right(u16 o) { OBJ_YSPEED(o) = 0xF800; OBJ_XSPEED(o) = 0x0200; }
NATIVE(0xB9B8F4, leap_up_right, RTS, 0) { leap_up_right(script_object()); }

/* $B9B90D: $1602 = 1 */
static void set_1602(void) { W16(0x1602) = 1; }
NATIVE(0xB9B90D, set_1602, RTS, 0) { set_1602(); }

/* $B9B914: layer 1 and the sprites alone on the main screen, written to the picture chip at once (and 0 to the sub screen's
 * register behind it: the write is 16 bits wide); the camera goes 8 pixels a frame to the left */
static void show_layer_1_only(void) { reg16(0x212C, 0x0011); W16(0x1989) = 0xFFF8; }
NATIVE(0xB9B914, show_layer_1_only, RTS, 0) { show_layer_1_only(); }

/* $B9B921, $B9B927, $B9B92D: the picture's shift (+58: x and y in two bytes): none, (-4, -8), (-8, -16) */
static void shift_picture(u16 o, u16 by) { OBJ_58(o) = by; }
NATIVE(0xB9B921, shift_none, RTS, 0) { shift_picture(script_object(), 0x0000); }
NATIVE(0xB9B927, shift_4_8, RTS, 0) { shift_picture(script_object(), 0xF8FC); }
NATIVE(0xB9B92D, shift_8_16, RTS, 0) { shift_picture(script_object(), 0xF0F8); }

/* $B9B933, after each step: when $7EA35A is not 0 the script goes on at $413B */
static void go_on_when_a35a(u16 o) { if (W16(0xA35A) != 0) OBJ_ANIM_SCRIPT(o) = 0x413B; }
NATIVE(0xB9B933, go_on_when_a35a, RTS, 0) { go_on_when_a35a(script_object()); }

/* The word of the level that the map knows (StartLevel) in the list at $0632: bits 2, 3, 4 belong to its three ways out (probably:
 * what was found there) */
static u16 level_word(void) { ASSUME(StartLevel < 0x0200); return W16(0x0632 + StartLevel); }

/* $B9B93F: are all three bits set? */
static bool asks_all_three(void) { return (level_word() & 0x001C) == 0x001C; }
NATIVE(0xB9B93F, asks_all_three, RTS, C) { cpu.c = asks_all_three(); }

/* $B9B969: is the bit of the way out that was taken set (ExitTaken 0, 1: bit 2; 2: bit 3; more: bit 4)? The bit goes to +5C of the
 * object being run. */
static bool asks_exit_bit(void)
{
    u16 bit = ExitTaken == 2 ? 0x0008 : ExitTaken < 2 ? 0x0004 : 0x0010;
    bit &= level_word();
    OBJ_5C(run_object()) = bit;
    return bit != 0;
}
NATIVE(0xB9B969, asks_exit_bit, RTS, C) { cpu.c = asks_exit_bit(); }

/* $B9B957: the tile bits of OBJ_ATTR go to the next 16 tiles (+ $0E, then bits 0 and 4 cleared) */
static void next_tiles(u16 o) { OBJ_ATTR(o) = (OBJ_ATTR(o) + 0x000E) & 0xFFEE; }
NATIVE(0xB9B957, next_tiles, RTS, 0) { next_tiles(script_object()); }

/* $B9B963: is the state not 0? */
static bool asks_state_set(u16 o) { return OBJ_STATE(o) != 0; }
NATIVE(0xB9B963, asks_state_set, RTS, C) { cpu.c = asks_state_set(script_object()); }

/* $B9B98A: the effect 6 on voice 6, unless the partner is there (GF_PARTNER) */
static void effect_without_partner(void) { if (!(GameFlags & GF_PARTNER)) queue_effect(0x0606); }
NATIVE(0xB9B98A, effect_without_partner, RTS, 0) { effect_without_partner(); }

/* $B9B9AD: an object drawn with two palettes (OBJ_VISIBLE $8002 and a palette in bits 9-11) and a plain one change into each other:
 * the mark is turned over and the palettes of OBJ_VISIBLE and OBJ_ATTR change places */
static void swap_palettes(u16 o)
{
    OBJ_VISIBLE(o) ^= 0x8002;
    u16 differing = (OBJ_VISIBLE(o) ^ OBJ_ATTR(o)) & ATTR_PALETTE;
    OBJ_VISIBLE(o) ^= differing;
    OBJ_ATTR(o) ^= differing;
}
/* $B9B99A: if it is drawn plainly (neither bit of $8002); $B9B9A2: if it is drawn with two palettes (both bits) */
static void two_palettes_on(u16 o)  { if ((OBJ_VISIBLE(o) & 0x8002) == 0) swap_palettes(o); }
NATIVE(0xB9B99A, two_palettes_on, RTS, 0) { two_palettes_on(script_object()); }
static void two_palettes_off(u16 o) { if ((OBJ_VISIBLE(o) & 0x8002) == 0x8002) swap_palettes(o); }
NATIVE(0xB9B9A2, two_palettes_off, RTS, 0) { two_palettes_off(script_object()); }

/* $B9BA23, after each step: the object stays on the water's surface */
static void stay_on_water(u16 o) { OBJ_Y(o) = WaterY; }
NATIVE(0xB9BA23, stay_on_water, RTS, 0) { stay_on_water(script_object()); }

/* $B9BA43, after each step: the animation's speed is $100 + 16 * the high byte of +5E */
static void animate_by_5e(u16 o) { OBJ_ANIM_SPEED(o) = ((OBJ_5E(o) & 0xFF00) >> 4) + 0x0100; }
NATIVE(0xB9BA43, animate_by_5e, RTS, 0) { animate_by_5e(script_object()); }

/* $B9BA52, after each step: when +5E is 0 the script goes on at $47F4 and the routine ends; $B9BA5E: when it is not 0, animation $182 */
static void go_on_when_5e_clear(u16 o) { if (OBJ_5E(o) == 0) { OBJ_ANIM_SCRIPT(o) = 0x47F4; OBJ_ANIM_ROUTINE(o) = 0; } }
NATIVE(0xB9BA52, go_on_when_5e_clear, RTS, 0) { go_on_when_5e_clear(script_object()); }
static void animation_182_when_5e(u16 o) { if (OBJ_5E(o) != 0) begin_animation(0x0182); }
NATIVE(0xB9BA5E, animation_182_when_5e, RTS, 0) { animation_182_when_5e(script_object()); }
