/* Routines of the animation scripts, part 7 ($B9BA7A-$B9BD9A): enemies: where the active Kong is, turning round (the doors into the numbered steps
 * of the enemies and things are in c/anims_steps.c), animations by the direction of flight. docs/anims.md
 * "o" is the object in X at entry. */
#include "anims.h"

#define BossObject W16(0x1B6B)         /* area things */
#define OBJ_3C(o) W16((o) + 0x3C)      /* of these objects: the first animation of their row (elsewhere OBJ_MESSAGE) */
/* ---- questions ---- */

/* $B9BA7A: does the object look towards the active Kong (a Kong at the same x counts as on the left)? */
static bool asks_faces_kong(u16 o) { return looks_against(o, OBJ_X(o) - OBJ_X(active_kong())); }
NATIVE(0xB9BA7A, asks_faces_kong, RTS, C) { cpu.c = asks_faces_kong(script_object()); }

/* $B9BA89: is the active Kong not more than $80 to the right of it? */
static bool asks_kong_not_far_right(u16 o) { return (u16)(OBJ_X(o) + 0x0080) >= OBJ_X(active_kong()); }
NATIVE(0xB9BA89, asks_kong_not_far_right, RTS, C) { cpu.c = asks_kong_not_far_right(script_object()); }

/* $B9BC79: does the boss not rise? */
static u16 boss(void) { ASSUME(has_block(BossObject)); return BossObject; }
static bool asks_boss_not_rising(void) { return !(OBJ_YSPEED(boss()) & 0x8000); }
NATIVE(0xB9BC79, asks_boss_not_rising, RTS, C) { cpu.c = asks_boss_not_rising(); }

/* $B9BC83: is the boss's speed in y above -16 * its +66 (both as numbers without sign)? */
static bool asks_boss_slower(void) { return (u16)-(OBJ_66(boss()) << 4) < OBJ_YSPEED(boss()); }
NATIVE(0xB9BC83, asks_boss_slower, RTS, C) { cpu.c = asks_boss_slower(); }

/* ---- turning round, after each step ---- */

NATIVE(0xB9BA96, turn_with_136, RTS, 0) { turn_to_wanted(script_object(), 0x0136); }
NATIVE(0xB9BA9C, turn_with_13f, RTS, 0) { turn_to_wanted(script_object(), 0x013F); }
NATIVE(0xB9BB5A, turn_with_2aa, RTS, 0) { turn_to_wanted(script_object(), 0x02AA); }
NATIVE(0xB9BB60, turn_with_2c7, RTS, 0) { turn_to_wanted(script_object(), 0x02C7); }
NATIVE(0xB9BB66, turn_with_2bf, RTS, 0) { turn_to_wanted(script_object(), 0x02BF); }
NATIVE(0xB9BB78, turn_with_275, RTS, 0) { turn_to_wanted(script_object(), 0x0275); }
NATIVE(0xB9BAA2, turn_far_with_142, RTS, 0) { turn_to_far_kong(script_object(), 0x0142); }
NATIVE(0xB9BAA8, turn_far_with_13a, RTS, 0) { turn_to_far_kong(script_object(), 0x013A); }
NATIVE(0xB9BB46, turn_to_kong_with_2b4, RTS, 0) { turn_to_kong(script_object(), 0x02B4); }
NATIVE(0xB9BB6C, turn_to_kong_with_272, RTS, 0) { turn_to_kong(script_object(), 0x0272); }
NATIVE(0xB9BB72, turn_to_kong_with_278, RTS, 0) { turn_to_kong(script_object(), 0x0278); }
NATIVE(0xB9BBA9, turn_to_kong_with_23a, RTS, 0) { turn_to_kong(script_object(), 0x023A); }

/* $B9BB96: with $22C, but not in state $0C */
static void turn_with_22c(void)
{
    u16 o = run_object();
    if ((OBJ_STATE(o) & 0xFF) != 0x0C) turn_to_wanted(o, 0x022C);
}
NATIVE(0xB9BB96, turn_with_22c, RTS, 0) { turn_with_22c(); }


/* $B9BAB7: for an object that swings (movement programs $0A and $0B; +60 is the angle, probably): it turns round when the speed
 * it wants has not the sign of angle + $4000 + its size * `factor` / 64. The product comes from the console's multiplier:
 * `factor` times the high byte of four times the size. With another movement: turn_to_wanted. */
static void turn_when_swinging(u16 o, u16 factor, u16 animation)
{
    reg16(0x4202, factor);
    u16 movement = OBJ_MOVEMENT(o) & 0x00FF;
    if (movement < 0x0A || movement >= 0x0C) { turn_to_wanted(o, animation); return; }
    u16 size = magnitude(OBJ_XTARGET(o)) << 2;
    reg16(0x4203, (u16)(size >> 8 | size << 8));              /* the high byte goes to the multiplier, the low one to the divider's register behind it */
    Tmp3E = OBJ_60(o) + 0x4000;
    u16 product = regr8(0x4216); product |= regr8(0x4217) << 8;
    product = product >> 8 | product << 8;
    u16 ahead = (product >> 2) + (product >> 1 & 1);          /* rounded as the shifts leave the carry */
    if (OBJ_XTARGET(o) & 0x8000) ahead = -(product >> 2);
    ahead += Tmp3E;
    if (looks_against(o, ahead ^ OBJ_XTARGET(o))) begin_animation(animation);
}
NATIVE(0xB9BAB7, turn_when_swinging, RTS, 0) { turn_when_swinging(script_object(), cpu.a, cpu.y); }
/* $B9BAAE: with the factor 6 and animation $13C */
NATIVE(0xB9BAAE, turn_swinging_13c, RTS, 0) { turn_when_swinging(script_object(), 6, 0x013C); }

/* ---- single things of enemies ---- */

/* $B9BB02: the tile bits of OBJ_ATTR go on by 16 (as $B9B957) */
static void next_tiles_2(u16 o) { OBJ_ATTR(o) = (OBJ_ATTR(o) + 0x000E) & 0xFFEE; }
NATIVE(0xB9BB02, next_tiles_2, RTS, 0) { next_tiles_2(script_object()); }

/* $B9BB0E, $B9BB14: the animation runs at half speed, at its usual speed */
static void animation_speed(u16 o, u16 speed) { OBJ_ANIM_SPEED(o) = speed; }
NATIVE(0xB9BB0E, animation_half_speed, RTS, 0) { animation_speed(script_object(), 0x0080); }
NATIVE(0xB9BB14, animation_full_speed, RTS, 0) { animation_speed(script_object(), 0x0100); }

/* $B9BB19, $B9BB1E, $B9BB23: the picture of the object in +5C of the one being run is shifted by 0, 4, 8 pixels in x; when this
 * one looks left the byte is turned over (-1, -5, -9). The byte for y becomes 0. */
static void shift_kept(u16 by)
{
    u16 o = run_object(), kept = OBJ_5C(o);
    if (kept == 0) return;
    ASSUME(has_block(kept));
    OBJ_58(kept) = looks_left(o) ? by ^ 0x00FF : by;
}
NATIVE(0xB9BB19, shift_kept_0, RTS, 0) { shift_kept(0); }
NATIVE(0xB9BB1E, shift_kept_4, RTS, 0) { shift_kept(4); }
NATIVE(0xB9BB23, shift_kept_8, RTS, 0) { shift_kept(8); }

/* $B9BB3E: priority bit 12 of OBJ_ATTR is cleared */
static void lower_priority(u16 o) { OBJ_ATTR(o) &= ~0x1000; }
NATIVE(0xB9BB3E, lower_priority, RTS, 0) { lower_priority(script_object()); }

/* $B9BB4C, $B9BB4F, $B9BB54: the picture's shift in y (+58, high byte): 0, -2, -4 */
static void shift_up(u16 o, u16 by) { OBJ_58(o) = by; }
NATIVE(0xB9BB4C, shift_up_0, RTS, 0) { shift_up(script_object(), 0x0000); }
NATIVE(0xB9BB4F, shift_up_2, RTS, 0) { shift_up(script_object(), 0xFE00); }
NATIVE(0xB9BB54, shift_up_4, RTS, 0) { shift_up(script_object(), 0xFC00); }

/* $B9BBAF: the object in +68 looks the way this one does and is drawn; $B9BBC6: it is not drawn */
/* +68 is the second object, made in the owner's first turn. The owner's first animation begins before that, when the owner itself
 * is made (the hungry fish, type $384, animation $1B9: seen in level 54), and its script calls this at once: +68 is still 0, as the
 * making left it. Bug of the original, kept: it then works on "object 0": bit 14 of the word at $1E follows the owner, the word at
 * $26 becomes 0 (or $C000). */
static u16 part(u16 o) { ASSUME(OBJ_68(o) == 0 || has_block(OBJ_68(o))); return OBJ_68(o); }
static void show_part(u16 o)
{
    u16 p = part(o);
    OBJ_ATTR(p) = (((OBJ_ATTR(o) & ATTR_FLIP_X) ^ OBJ_ATTR(p)) & ATTR_FLIP_X) ^ OBJ_ATTR(p);
    OBJ_VISIBLE(p) = 0;
}
NATIVE(0xB9BBAF, show_part, RTS, 0) { show_part(script_object()); }
static void hide_part(u16 o) { OBJ_VISIBLE(part(o)) = HIDDEN; }
NATIVE(0xB9BBC6, hide_part, RTS, 0) { hide_part(script_object()); }
/* $B9BBC3: this one is drawn; $B9BBC9: it is not */
static void show_it(u16 o) { OBJ_VISIBLE(o) = 0; }
NATIVE(0xB9BBC3, show_it, RTS, 0) { show_it(script_object()); }
static void hide_it(u16 o) { OBJ_VISIBLE(o) = HIDDEN; }
NATIVE(0xB9BBC9, hide_it, RTS, 0) { hide_it(script_object()); }

/* $B9BBCF, $B9BBDA, after each step: the animation of the object being run gets faster by $0E, slower by 5 */
static void animation_faster(void) { OBJ_ANIM_SPEED(run_object()) += 0x000E; }
NATIVE(0xB9BBCF, animation_faster, RTS, 0) { animation_faster(); }
static void animation_slower(void) { OBJ_ANIM_SPEED(run_object()) -= 0x0005; }
NATIVE(0xB9BBDA, animation_slower, RTS, 0) { animation_slower(); }

/* ---- animations by the direction of flight ----
 * Five animations follow each other from the number in +3C: straight up, up and sideways, sideways, down and sideways, straight
 * down. "Sideways" and "up or down" begin at the speed `least`; sideways the object also looks where it flies. */

/* $B9BCBC */
static void animate_by_direction(u16 o, u16 least)
{
    u16 x = OBJ_XSPEED(o), y = OBJ_YSPEED(o), which;
    Tmp1A = least;
    if (magnitude(x) >= least) {
        if (x & 0x8000) OBJ_ATTR(o) |= ATTR_FLIP_X; else OBJ_ATTR(o) &= ~ATTR_FLIP_X;
        which = magnitude(y) < least ? 2 : y & 0x8000 ? 1 : 3;
    } else {
        if (y == 0) return;
        which = y & 0x8000 ? 0 : 4;
    }
    u16 number = which + OBJ_3C(o);
    if (number != OBJ_ANIMATION(o)) begin_animation(number);
}
NATIVE(0xB9BCBC, animate_by_direction, RTS, 0) { animate_by_direction(script_object(), Tmp1A); }
/* $B9BCB7: from half a pixel a frame */
NATIVE(0xB9BCB7, animate_by_direction_80, RTS, 0) { animate_by_direction(script_object(), 0x0080); }
/* $B9BCA5: the same, but not in the states $0D and $11 */
static void animate_by_direction_unless(u16 o) { if (OBJ_STATE(o) != 0x0D && OBJ_STATE(o) != 0x11) animate_by_direction(o, 0x0080); }
NATIVE(0xB9BCA5, animate_by_direction_unless, RTS, 0) { animate_by_direction_unless(script_object()); }
/* $B9BCB4: state 0. No script names it. */
static void state_0(u16 o) { OBJ_STATE(o) = 0; }
NATIVE(0xB9BCB4, state_0, RTS, 0) { state_0(script_object()); }

/* $B9BD14, a part of another object (+6C; none: nothing): flips and priority are that one's, and the animation is the one that
 * its +50 picks from this one's row (+3C) */
static void animate_as_owner(u16 o)
{
    u16 owner = OBJ_6C(o);
    if (owner == 0) return;
    ASSUME(has_block(owner));
    OBJ_ATTR(o) = ((OBJ_ATTR(owner) ^ OBJ_ATTR(o)) & 0xF000) ^ OBJ_ATTR(o);
    u16 number = OBJ_50(owner) + OBJ_3C(o);
    if (number != OBJ_ANIMATION(o)) begin_animation(number);
}
NATIVE(0xB9BD14, animate_as_owner, RTS, 0) { animate_as_owner(script_object()); }

/* $B9BD33, a Kong in the animations $313-$317 (steered by an angle in +60, 0-$3FF, probably): in state 0 by the direction of flight
 * from a quarter pixel a frame, with the row $313. Else, while a direction is held (the Kong that follows: always): it looks left
 * from the angle $200 on, and the animation is picked by the eighth of the circle from the list at $B9BD8B (8 words: up to the fifth and back).
 * The animation's speed is $100 + +62. */
static void animate_by_angle(u16 o)
{
    if (OBJ_STATE(o) == 0) {
        OBJ_3C(o) = 0x0313;
        animate_by_direction(o, 0x0040);
        return;
    }
    if (o == OtherKong || (PadHeld & 0x0F00)) {
        if ((s16)(OBJ_60(o) - 0x0200) >= 0) OBJ_ATTR(o) |= ATTR_FLIP_X; else OBJ_ATTR(o) &= ~ATTR_FLIP_X;
        u16 number = rom16(0xB9BD8B + (OBJ_60(o) >> 6 & 0xFFFE)) + OBJ_3C(o);
        if (number != OBJ_ANIMATION(o)) { begin_animation(number); o = object_left_in_x(); }
    }
    OBJ_ANIM_SPEED(o) = OBJ_62(o) + 0x0100;
}
NATIVE(0xB9BD33, animate_by_angle, RTS, 0) { animate_by_angle(script_object()); }
