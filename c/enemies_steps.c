/* The routines that animations call after each picture, or once ($B6F54C-$B6FEB8): 91 numbers, table $B6F553. The animation scripts name a routine in bank $B9
 * (OBJ_ANIM_ROUTINE, or a command); those at $B9BB.. only load one of these numbers and come here. docs/enemies.md has the list with numbers.
 * Each is entered with Y = the object being run. */
#include "enemies.h"

/* What is in A and in the carry flag at the end is part of the result: Animate ($B9A006) hands both on, some of its callers read A, others add with the carry flag that
 * they happen to have (found by playing the demonstrations with and without this file). Entered with the carry flag clear and A = number * 2; a path that changes neither
 * says nothing here, and what start_animation() or a sound leaves is right by itself. */
static void leaves(u16 a, bool carry) { cpu.a = a; cpu.c = carry; }
static void leaves_sides(u16 a, u16 b) { leaves((u16)((a ^ b) << 1), (a ^ b) >> 15); }         /* the test which side: bit 14 goes to the top */

/* ---- how fast the animation runs ----
 * X = the object at the end: the animations' routine at $B9BB8A goes on with it after number 53 */

/* $B6F7B2: as fast as the object, but at least `slowest` */
static u16 animate_with_speed(u16 o, u16 slowest)
{
    Tmp1A = slowest;
    u16 speed = magnitude(OBJ_XSPEED(o));
    leaves(speed >= slowest ? speed : slowest, speed >= slowest);
    return OBJ_ANIM_SPEED(o) = cpu.a;
}
NATIVE(0xB6F8A9, step_17_speed_80, RTL, A | X | C) { animate_with_speed(entered_object(), 0x80); cpu.x = CurObject; }
NATIVE(0xB6F8C5, step_19_speed_C0, RTL, A | X | C) { animate_with_speed(entered_object(), 0xC0); cpu.x = CurObject; }
NATIVE(0xB6FA84, step_38_speed_80, RTL, A | X | C) { animate_with_speed(entered_object(), 0x80); cpu.x = CurObject; }
NATIVE(0xB6FA8A, step_39_speed_80, RTL, A | X | C) { animate_with_speed(entered_object(), 0x80); cpu.x = CurObject; }
NATIVE(0xB6FAC7, step_42_speed_80, RTL, A | X | C) { animate_with_speed(entered_object(), 0x80); cpu.x = CurObject; }
NATIVE(0xB6FB74, step_53_speed_80, RTL, A | X | C) { animate_with_speed(entered_object(), 0x80); cpu.x = CurObject; }
NATIVE(0xB6FB7A, step_47_speed_100, RTL, A | X | C) { animate_with_speed(entered_object(), 0x100); cpu.x = CurObject; }
NATIVE(0xB6FB98, step_55_speed_100, RTL, A | X | C) { animate_with_speed(entered_object(), 0x100); cpu.x = CurObject; }
NATIVE(0xB6FB9E, step_56_speed_C0, RTL, A | X | C) { animate_with_speed(entered_object(), 0xC0); cpu.x = CurObject; }

/* $B6FAD3: number 44 */
static void step_speed_80_or_180(u16 o)
{
    if (OBJ_STATE(o) == 5) leaves(OBJ_ANIM_SPEED(o) = 0x180, 1);
    else animate_with_speed(o, 0x80);
}
NATIVE(0xB6FAD3, step_44_speed_80_or_180, RTL, A | X | C) { u16 o = entered_object(); bool animated = OBJ_STATE(o) != 5; step_speed_80_or_180(o); if (animated) cpu.x = CurObject; }      /* else X stays what it was */

/* $B6F8E0: number 21: faster the further it is from the end of its way that it looks to (+64 right, +66 left; +68 the width) */
static void step_speed_by_way_left(u16 o)
{
    u16 end = looks_left(o) ? OBJ_64(o) : OBJ_66(o);
    Tmp1A = magnitude(end - OBJ_X(o));
    u16 twice = hw_divide(swap_bytes(Tmp1A), OBJ_68(o), 0) * 2;
    leaves(OBJ_ANIM_SPEED(o) = twice + 0x100, twice >= 0xFF00);
}
NATIVE(0xB6F8E0, step_21_speed_by_way_left, RTL, A | X | C) { step_speed_by_way_left(entered_object()); cpu.x = CurObject; }

/* $B6FCC0: number 62: the speed itself speeds up by +6A until it is +6C */
static void step_speed_up(u16 o)
{
    u16 speed = OBJ_ANIM_SPEED(o) + OBJ_6A(o);
    leaves((u16)(speed - OBJ_6C(o)) ^ OBJ_6A(o), speed >= OBJ_6C(o));
    OBJ_ANIM_SPEED(o) = minus(cpu.a) ? speed : OBJ_6C(o);
}
NATIVE(0xB6FCC0, step_62_speed_up, RTL, A | X | C) { u16 o = entered_object(); step_speed_up(o); cpu.x = OBJ_ANIM_SPEED(o); }      /* the original stores X there */

/* $B6FCFA: number 66: something driven by another object (+5C): its speed counts */
enum { CONST_RUN_BOOST = 0x0E, FASTEST = 0x4C0 };
static void step_speed_of_partner(u16 o)
{
    u16 partner = known_object(OBJ_5C(o));
    u16 forward = OBJ_XSPEED(partner);
    if (looks_left(partner)) forward = negate(forward);
    if (OBJ_STATE(partner) == 2) {
        forward += constant(CONST_RUN_BOOST);
    } else {
        Tmp1A = magnitude(OBJ_XTARGET(partner));
        forward += Tmp1A;
    }
    forward += 0x100;
    leaves(forward < FASTEST ? forward : FASTEST, forward >= FASTEST);
    OBJ_ANIM_SPEED(o) = cpu.a;                                       /* unsigned: far too slow is as fast as can be */
}
NATIVE(0xB6FCFA, step_66_speed_of_partner, RTL, A | X | C) { step_speed_of_partner(entered_object()); cpu.x = CurObject; }

/* $B6FDCC: number 76: faster while it rises */
static void step_speed_by_height(u16 o)
{
    u16 speed = 0x400 - OBJ_YSPEED(o);
    if (minus(speed)) leaves(0x100, 0x400 >= OBJ_YSPEED(o));
    else leaves(speed < 0x100 ? 0x100 : speed, speed >= 0x100);
    OBJ_ANIM_SPEED(o) = cpu.a;
}
NATIVE(0xB6FDCC, step_76_speed_by_height, RTL, A | X | C) { step_speed_by_height(entered_object()); }

/* $B6FDB3: number 75: every third picture stays longer: $1B6E counts, and with $1B6D as its low byte it is the time that is added */
static void step_stay_longer(u16 o)
{
    W16(0x1B6E)++;
    if (W16(0x1B6D) == 0x300) W16(0x1B6D) = 0;
    u32 time = OBJ_ANIM_TIME(o) + W16(0x1B6D);
    leaves(OBJ_ANIM_TIME(o) = time, time >> 16);
}
NATIVE(0xB6FDB3, step_75_stay_longer, RTL, A | X | C) { step_stay_longer(entered_object()); }

/* ---- turning round ---- */

/* $B6F8B2: starts the animation when it wants to go to the other side than it looks to */
static void turn_when_target_does(u16 o, u16 animation)
{
    Tmp1A = animation;
    if (OBJ_XTARGET(o) == 0) { cpu.a = 0; return; }
    leaves_sides(OBJ_XTARGET(o), OBJ_ATTR(o));
    if (facing_differs(OBJ_XTARGET(o), OBJ_ATTR(o))) start_animation(animation);
}
NATIVE(0xB6F8AF, step_18_turn, RTL, A | X | C) { turn_when_target_does(entered_object(), 0x204); cpu.x = CurObject; }
NATIVE(0xB6FA7E, step_37_turn, RTL, A | X | C) { turn_when_target_does(entered_object(), 0x23C); cpu.x = CurObject; }
NATIVE(0xB6FA90, step_40_turn, RTL, A | X | C) { turn_when_target_does(entered_object(), 0x252); cpu.x = CurObject; }
NATIVE(0xB6FACD, step_43_turn, RTL, A | X | C) { turn_when_target_does(entered_object(), 0x259); cpu.x = CurObject; }

/* $B6FA96: number 41: in state 8 what it was told while it could not listen is done now */
static void step_turn_or_go_on(u16 o)
{
    cpu.c = OBJ_STATE(o) >= 8;
    if (OBJ_STATE(o) != 8) { turn_when_target_does(o, 0x254); return; }
    OBJ_66(o) = OBJ_5C(o);
    start_animation(minus(OBJ_60(o) ^ OBJ_XTARGET(o)) ? 0x256 : 0x257);
    OBJ_XTARGET(o) = OBJ_62(o) = OBJ_60(o);
    cpu.a = OBJ_STATE(o) = 6;
}
NATIVE(0xB6FA96, step_41_turn_or_go_on, RTL, A | X | C) { step_turn_or_go_on(entered_object()); cpu.x = CurObject; }

/* $B6F9C6: number 28; $B6FE08: number 82, which also turns the target */
static void step_turn_with_speed(u16 o)
{
    if (OBJ_XSPEED(o) != 0 && facing_differs(OBJ_XSPEED(o), OBJ_ATTR(o))) start_animation(0x202);
    else animate_with_speed(o, 0x80);
}
NATIVE(0xB6F9C6, step_28_turn_with_speed, RTL, A | X | C) { step_turn_with_speed(entered_object()); cpu.x = CurObject; }
static void step_turn_and_target(u16 o)
{
    if (OBJ_XSPEED(o) != 0 && facing_differs(OBJ_XSPEED(o), OBJ_ATTR(o))) {
        OBJ_XTARGET(o) = negate(OBJ_XTARGET(o));
        start_animation(0x218);
    } else animate_with_speed(o, 0x80);
}
NATIVE(0xB6FE08, step_82_turn_and_target, RTL, A | X | C) { step_turn_and_target(entered_object()); cpu.x = CurObject; }

/* $B6FCE7: number 65: the other way round: when it does go to where it looks */
static void step_go_when_target_does(u16 o)
{
    if (OBJ_XTARGET(o) == 0) { cpu.a = 0; return; }
    leaves_sides(OBJ_XTARGET(o), OBJ_ATTR(o));
    if (!facing_differs(OBJ_XTARGET(o), OBJ_ATTR(o))) start_animation(0x1B8);
}
NATIVE(0xB6FCE7, step_65_go_when_target_does, RTL, A | X | C) { step_go_when_target_does(entered_object()); }

/* $B6F609: number 0: when the Kong looks to it, only if both look to the same side; else if it looks to where it wants to go */
static void step_turn_to_kong(u16 o)
{
    u16 kong = known_object(ActiveKong);
    u16 side = facing_differs(OBJ_X(o) - OBJ_X(kong), OBJ_ATTR(kong)) ? OBJ_ATTR(kong) : OBJ_XTARGET(o);
    leaves_sides(side, OBJ_ATTR(o));
    if (facing_differs(side, OBJ_ATTR(o))) return;
    start_animation(OBJ_STATE(o) == 2 ? 0x1B3 : 0x1B4);
}
NATIVE(0xB6F609, step_0_turn_to_kong, RTL, A | X | C) { step_turn_to_kong(entered_object()); cpu.x = CurObject; }

/* $B6F63C: number 1 */
static void step_turn_or_speed(u16 o)
{
    if (facing_differs(OBJ_XTARGET(o), OBJ_ATTR(o))) { start_animation(0x1C7); return; }
    OBJ_ANIM_SPEED(o) = minus(OBJ_YSPEED(o)) ? 0x100 : 0xFF;
    leaves(OBJ_YSPEED(o), (OBJ_XTARGET(o) ^ OBJ_ATTR(o)) >> 15);
}
NATIVE(0xB6F63C, step_1_turn_or_speed, RTL, A | X | C) { step_turn_or_speed(entered_object()); cpu.x = CurObject; }

/* $B6F978: number 23 */
static void step_kong_in_front(u16 o)
{
    u16 side = OBJ_X(o) - OBJ_X(known_object(ActiveKong));
    leaves_sides(side, OBJ_ATTR(o));
    if (!facing_differs(side, OBJ_ATTR(o))) start_animation(0x1F3);
}
NATIVE(0xB6F978, step_23_kong_in_front, RTL, A | X | C) { step_kong_in_front(entered_object()); cpu.x = CurObject; }

/* $B6F75C: number 7: looks at the Kong when it does not stand still */
static void step_look_at_kong(u16 o)
{
    if (OBJ_XSPEED(o) == 0) { cpu.a = 0; return; }
    u16 side = OBJ_X(known_object(ActiveKong)) - OBJ_X(o);
    OBJ_ATTR(o) = (OBJ_ATTR(o) & ~ATTR_FLIP_X) | (side & ATTR_FLIP_X);        /* bit 14 of the distance: which side */
    OBJ_68(o) = 0x1AC;
    start_animation(0x1AE);
}
NATIVE(0xB6F75C, step_7_look_at_kong, RTL, A | X | C) { step_look_at_kong(entered_object()); cpu.x = CurObject; }

/* $B6F7C7: number 9: one of three ways to stand, by chance; from $1AC it goes over $1AE */
static void step_stand_somehow(u16 o, bool carry)
{
    u16 r = random_below(8, carry);
    OBJ_68(o) = r < 3 ? 0x1A9 : r < 5 ? 0x1AA : 0x1AB;
    start_animation(OBJ_ANIMATION(o) == 0x1AC ? 0x1AE : OBJ_68(o));
}
NATIVE(0xB6F7C7, step_9_stand_somehow, RTL, A | X | C) { step_stand_somehow(this_object(), cpu.c); }

/* $B6F783: number 8 */
static void step_walk_or_stand(u16 o, bool carry)
{
    u16 target = OBJ_XTARGET(o);
    if (OBJ_XSPEED(o) == 0 && target == 0) { step_stand_somehow(o, carry); return; }
    if (target != 0 && facing_differs(target, OBJ_ATTR(o)) && magnitude(OBJ_XSPEED(o)) < 0xC0) start_animation(0x1AD);
    else animate_with_speed(o, 0x40);
}
NATIVE(0xB6F783, step_8_walk_or_stand, RTL, A | X | C) { step_walk_or_stand(entered_object(), cpu.c); cpu.x = CurObject; }

/* $B6F913: closer to the end of its way than 3/8 of the width? */
static bool near_end_of_way(u16 o)
{
    u16 half_way = OBJ_68(o) >> 1, part = half_way >> 2;
    Tmp1A = half_way;
    bool left = minus(OBJ_XTARGET(o));
    cpu.a = left ? OBJ_64(o) - (u16)(part - half_way) : OBJ_66(o) + (part - half_way) + (part >= half_way);
    return left ? cpu.a >= OBJ_X(o) : cpu.a < OBJ_X(o);                                 /* one more for a width of 0 or 1: carry of the subtraction */
}
/* $B6F8CB: number 20: the next animation when it looks to where it goes and is near the end */
static void step_end_of_way(u16 o)
{
    leaves_sides(OBJ_XTARGET(o), OBJ_ATTR(o));
    if (facing_differs(OBJ_XTARGET(o), OBJ_ATTR(o))) return;
    cpu.c = near_end_of_way(o);
    if (cpu.c) start_animation(OBJ_ANIMATION(o) + 1);
}
NATIVE(0xB6F8CB, step_20_end_of_way, RTL, A | X | C) { step_end_of_way(entered_object()); cpu.x = CurObject; }

/* ---- landing: is the ground so near that the falling object will be there in n frames? ---- */

static bool reaches_ground(u16 o, u16 pixels) { leaves(pixels, pixels >= OBJ_GROUND_BELOW(o)); return cpu.c; }

/* $B6F74B: 13 frames */
static bool lands_in_13(u16 o, u16 falls)
{
    Tmp1A = falls * 4;
    u32 nine = (u16)(falls * 8) + OBJ_YSPEED(o);
    return reaches_ground(o, swap_bytes((u16)nine + Tmp1A + (nine >> 16)) % 0x100);
}
static bool lands_in_3(u16 o)  { return reaches_ground(o, (u16)(OBJ_YSPEED(o) * 3) >> 8); }
static bool lands_in_16(u16 o) { return reaches_ground(o, (u16)(OBJ_YSPEED(o) * 16) >> 8); }

/* $B6F707: number 6: a jumper gets ready to land; in state 5 the side the Kong is on decides which picture, in state 10 the direction in +5C */
static void step_get_ready_to_land(u16 o)
{
    u16 falls = OBJ_YSPEED(o);
    if (minus(falls)) return;
    u16 state = OBJ_STATE(o);
    if (state == 5) {
        if (lands_in_13(o, falls)) start_animation(facing_differs(OBJ_X(o) - OBJ_X(known_object(ActiveKong)), OBJ_ATTR(o)) ? 0x1EF : 0x1F0);
        return;
    }
    bool early = state == 10 ? facing_differs(OBJ_5C(o), OBJ_ATTR(o)) : W8(o + 0x5E) == 1;
    if (early) { if (lands_in_13(o, falls)) start_animation(0x1F0); }
    else if (lands_in_3(o)) start_animation(0x1EF);
}
NATIVE(0xB6F707, step_6_get_ready_to_land, RTL, A | X | C) { step_get_ready_to_land(entered_object()); cpu.x = CurObject; }

/* $B6F7F3: number 10 */
static void step_land_16(u16 o)
{
    if (minus(OBJ_YSPEED(o))) cpu.a = OBJ_YSPEED(o);
    else if (lands_in_16(o)) start_animation(0x1F7);
}
NATIVE(0xB6F7F3, step_10_land, RTL, A | X | C) { step_land_16(entered_object()); cpu.x = CurObject; }

/* $B6FBA4: number 57: six frames */
static void step_land_6(u16 o)
{
    u16 falls = OBJ_YSPEED(o);
    if (falls == 0 || minus(falls)) { cpu.a = falls; return; }
    Tmp1A = falls * 2;
    u16 y = ((u16)(falls * 6) >> 8) + OBJ_Y(o);
    leaves(y, y >= OBJ_GROUND_Y(o));
    if (cpu.c) start_animation(0x27B);
}
NATIVE(0xB6FBA4, step_57_land, RTL, A | X | C) { step_land_6(entered_object()); }

/* ---- the pair that jumps over each other (types $18C and $3C4, c/enemies_pair.c). +32 = the object that leads both ---- */

/* $B6F814: number 12 */
static void step_jumper_lands(u16 o)
{
    if (minus(OBJ_YSPEED(o))) { cpu.a = OBJ_YSPEED(o); return; }
    if (!lands_in_16(o)) return;
    cpu.a = W8(known_object(OBJ_32(o)) + 0x64);
    if (cpu.a != 0) cpu.a = OBJ_2C(o) |= 1;
    OBJ_ANIM_ROUTINE(o) = 0;
}
NATIVE(0xB6F814, step_12_jumper_lands, RTL, A | X | C) { step_jumper_lands(entered_object()); cpu.x = CurObject; }

/* $B6F839: number 13 */
NATIVE(0xB6F839, step_13_jumper_waits, RTL, A | X | C) { u16 o = entered_object(); OBJ_5C(o) = OBJ_68(o); start_animation(0x1F9); }

/* $B6F848: number 14: up, with another picture for each of the two */
static void step_jumper_jumps(u16 o)
{
    OBJ_MOVEMENT(o) = 0x46;
    start_animation(OBJ_5E(known_object(OBJ_32(o))) == o ? 0x1FE : 0x1FF);
}
NATIVE(0xB6F848, step_14_jumper_jumps, RTL, A | X | C) { step_jumper_jumps(entered_object()); }

/* $B6F85F: number 15: whose turn it is takes the next state from the high byte of the leader's; if there is none it only says so */
static void step_jumper_done(u16 o)
{
    u16 pair = known_object(OBJ_32(o));
    if (jumper_of_pair(pair) == o) {
        if (W8(pair + 0x39) != 0) W8(pair + 0x38) = W8(pair + 0x39);
        else OBJ_2C(o) |= 2;
    }
    start_animation(0x1F9);
}
NATIVE(0xB6F85F, step_15_jumper_done, RTL, A | X | C) { ASSUME(OBJ_5C(known_object(OBJ_32(entered_object()))) <= 2); step_jumper_done(CurObject); }      /* +5C of the pair is 0 or 2 */

/* $B6F88E: number 16 */
static void step_jumper_next(u16 o)
{
    u16 pair = known_object(OBJ_32(o));
    cpu.a = W8(pair + 0x39);
    if (cpu.a != 0) W8(pair + 0x38) = cpu.a;
    else start_animation(0x1F9);
}
NATIVE(0xB6F88E, step_16_jumper_next, RTL, A | X | C) { step_jumper_next(entered_object()); }

/* $B6FB80: number 54: the sound of the one whose turn it is */
static void step_jumper_sound(u16 o)
{
    u16 pair = known_object(OBJ_32(o));
    u16 turn = jumper_of_pair(pair);
    leaves(pair + OBJ_5C(pair), turn >= o);
    if (OBJ_STATE(pair) == 0x0D || turn == o) { cpu.c = 1; play_sound(0x739); }        /* both comparisons leave it set, and the sound hands it on */
}
NATIVE(0xB6FB80, step_54_jumper_sound, RTL, A | X | C) { ASSUME(OBJ_5C(known_object(OBJ_32(entered_object()))) <= 2); u16 pair = OBJ_32(CurObject); bool at_once = OBJ_STATE(pair) == 0x0D; step_jumper_sound(CurObject); cpu.x = at_once ? pair : CurObject; }      /* X: the pair, or what $B69C91 leaves */

/* ---- the fish that follows the Kong and eats (type $384) ---- */

/* $B6F659: number 3: bites. What it catches is gone; a spiny one ($3B4) makes it angrier ($0551, 0-3), others calm it down. */
enum { TYPE_SPINY = 0x3B4 };
static void step_fish_bites(u16 o)
{
    u16 prey = FishPrey;
    bool touched = false;
    if (prey != 0 && OBJ_TYPE(known_object(prey)) != 0) cpu.c = touched = touches_object(prey);       /* asked nothing: the carry flag stays as it was */
    if (touched) {
        FishTimer = OBJ_5E(o);
        OBJ_4C(o) = 0x2D;
        bool at_the_end;                        /* it had been as angry or as calm as it gets before */
        if (OBJ_TYPE(prey) == TYPE_SPINY) {
            FishAnger++;
            OBJ_4E(o) = 0x40;
            at_the_end = FishAnger > 3;
            if (at_the_end) FishAnger = 3;
        } else {
            OBJ_4E(o) = 0x3F;
            FishAnger--;
            at_the_end = minus(FishAnger);
            if (at_the_end) FishAnger = 0;
        }
        if (at_the_end && (LevelKind & 2) && (u16)(EnemiesToBeat - 2) != 0) OBJ_4C(o) = 0;
        CurObject = prey;
        forget_place();
        CurObject = o;
        remove_known_object(prey);
        EnemiesToBeat--;
        play_level_sound(0x2F);
    }
    cpu.a = OBJ_STATE(o) = 1;
}
NATIVE(0xB6F659, step_3_fish_bites, RTL, A | X | C) { step_fish_bites(entered_object()); cpu.x = CurObject; }

/* $B6F6D2: number 4: the picture for how angry it is */
static void step_fish_mood(void) { start_animation(0x1B9 + FishAnger); fish_show_anger(CurObject); }
NATIVE(0xB6F6D2, step_4_fish_mood, RTL, A | X | Y | C) { ASSUME(FishAnger <= 3); known_object(OBJ_68(entered_object())); step_fish_mood(); cpu.y = OBJ_68(CurObject); cpu.a = OBJ_ATTR(cpu.y); }        /* $B68969 and the bite keep it between 0 and 3 */

/* ---- throwing and shooting ---- */

/* $B6F93F: number 22: makes thing $CE, which flies to where the thrower looks, with the speed +5E */
static void step_throw(u16 o)
{
    spawn_no_slot(0xCE);
    u16 thing = NewObject;
    OBJ_ANIM_SPEED(thing) = OBJ_5E(o);
    if (looks_left(o)) { OBJ_ATTR(thing) |= ATTR_FLIP_X; OBJ_XSPEED(thing) = negate(OBJ_5E(o)); }
    else { OBJ_ATTR(thing) &= ~ATTR_FLIP_X; OBJ_XSPEED(thing) = OBJ_5E(o); }
    OBJ_XTARGET(thing) = OBJ_XSPEED(thing);
    leaves(OBJ_XSPEED(thing), OBJ_ATTR(o) >> 15);
}
NATIVE(0xB6F93F, step_22_throw, RTL, A | X | C) { step_throw(entered_object()); cpu.x = CurObject; }

/* $B6F993: number 25: throws the Kong forwards */
static void step_throw_kong(u16 o)
{
    if (!ask_kong_action(0x13)) { leaves(0x13, 1); return; }
    AskedXSpeed = looks_left(o) ? -0x400 : 0x400;
    AskedYSpeed = -0x380;
    AskedValue = OBJ_ATTR(o) << 1;
    leaves(AskedValue, OBJ_ATTR(o) >> 15);
}
NATIVE(0xB6F993, step_25_throw_kong, RTL, A | X | C) { step_throw_kong(entered_object()); cpu.x = CurObject; }

/* $B6FBC7: number 58: the cannon shoots sideways: thing number +64 of the list, 36 pixels in front of it, with the speed +68; then the smoke at the muzzle, a quarter
 * as fast. The gun itself jumps back. The new thing's +6C becomes the processor's flags, two times: the original pushes them by mistake (probably instead of A). */
/* spawn() through the original's entry: these two steps end with the X that it leaves, and the animation hands that on */
static bool spawn_as_original(u16 number) { cpu.y = number; original(0xBB8585, RTL); return !cpu.c; }
enum { SHOT_LIST = 0xFC4A, SHOT_ANIMATIONS = 0xFC54, SPAWN_SMOKE_SIDEWAYS = 0x14E, SPAWN_SMOKE_UPWARDS = 0x150 };
static void step_shoot(u16 o)
{
    OBJ_XSPEED(o) = looks_left(o) ? 0x100 : -0x100;
    OBJ_XTARGET(o) = 0;
    u8 kind = OBJ_64(o) * 2;
    u8 flags = looks_left(o) << 6 | cpu.dec << 3 | cpu.i << 2 | (kind == 0) << 1 | OBJ_64(o) >> 15;
    if (!spawn_as_original(b6w(SHOT_LIST + kind))) { leaves(flags << 8 | flags, 1); return; }
    u16 shot = NewObject;
    OBJ_6C(shot) = flags << 8 | flags;
    OBJ_5E(shot) = OBJ_6A(o);
    u16 x = OBJ_X(o) + 0x24;
    if (looks_left(o)) x -= 0x48;
    OBJ_X(shot) = x;
    u16 speed = OBJ_68(o);
    OBJ_XSPEED(shot) = speed;
    u8 animation = minus(speed) ? OBJ_64(o) + 3 : OBJ_64(o);
    start_animation_of_new(b6w(SHOT_ANIMATIONS + animation * 2));
    if (!spawn_as_original(SPAWN_SMOKE_SIDEWAYS)) { leaves(x, 1); return; }
    leaves(x, speed >> 1 & 1);                              /* what the second halving pushes out */
    OBJ_XSPEED(NewObject) = half(half(speed));
    OBJ_X(NewObject) = x;
}
NATIVE(0xB6FBC7, step_58_shoot, RTL, A | X | C) { step_shoot(entered_object()); }       /* X: what the last spawn leaves */

/* $B6FC6B: number 60: the same upwards; the shot is made by $B6BD17 */
static void step_shoot_up(u16 o)
{
    spawn_shot(o);
    u16 shot = NewObject;
    OBJ_X(shot) = OBJ_X(o) - 8;
    OBJ_Y(shot) -= 0x1E;
    OBJ_5E(shot) = OBJ_6A(o);
    OBJ_YSPEED(shot) = OBJ_68(o);
    u16 x = OBJ_X(shot), y = OBJ_Y(shot), speed = OBJ_YSPEED(shot);
    spawn_as_original(SPAWN_SMOKE_UPWARDS);
    OBJ_YSPEED(NewObject) = speed >> 2 | 0xC000;
    OBJ_Y(NewObject) = y;
    OBJ_X(NewObject) = x;
    leaves(x, speed >> 1 & 1);
}
NATIVE(0xB6FC6B, step_60_shoot_up, RTL, A | X | C) { step_shoot_up(entered_object()); }       /* X: what the last spawn leaves */

/* ---- hanging on another object: +5C is what it hangs on, whose +64 looks to one side; dx pixels to that side, dy down ---- */
static void hang_on(u16 o, u16 dx, u16 dy)
{
    u16 holder = known_object(OBJ_5C(o));
    Tmp1A = looks_left(known_object(OBJ_64(holder))) ? dx : negate(dx);
    OBJ_Y(o) = OBJ_Y(holder) + dy;
    u32 x = OBJ_X(holder) + Tmp1A;
    leaves(OBJ_X(o) = x, x >> 16);
}
NATIVE(0xB6FB1E, step_48_hang, RTL, A | X | C) { hang_on(entered_object(), 10, -30); }
NATIVE(0xB6FB28, step_49_hang, RTL, A | X | C) { hang_on(entered_object(), 10, -40); }
NATIVE(0xB6FB32, step_50_hang, RTL, A | X | C) { hang_on(entered_object(), 10, -50); }
NATIVE(0xB6FB3C, step_51_hang, RTL, A | X | C) { hang_on(entered_object(), 16, -52); }
NATIVE(0xB6FB46, step_52_hang, RTL, A | X | C) { hang_on(entered_object(), 5, -51); }
/* $B6FB0F: number 90: hangs on the object whose address is in $6E: who made it (probably) */
NATIVE(0xB6FB0F, step_90_hang_on_maker, RTL, A | X | C) { u16 o = entered_object(); OBJ_5C(o) = W16(0x6E); hang_on(o, 10, -30); }

/* ---- the state is changed by the animation ---- */
static void go_to_state(u16 state) { cpu.a = OBJ_STATE(entered_object()) = state; }
NATIVE(0xB6F98F, step_24_next_state, RTL, A | X | C) { OBJ_STATE(entered_object())++; cpu.x = CurObject; }
NATIVE(0xB6F9B8, step_26_state_1, RTL, A | X | C) { go_to_state(1); cpu.x = CurObject; }
NATIVE(0xB6F9BF, step_27_state_9, RTL, A | X | C) { go_to_state(9); cpu.x = CurObject; }
NATIVE(0xB6F9DE, step_29_state_2, RTL, A | X | C) { go_to_state(2); }
NATIVE(0xB6F9E5, step_72_state_8, RTL, A | X | C) { go_to_state(8); }
NATIVE(0xB6F9EA, step_73_state_12, RTL, A | X | C) { go_to_state(12); }
NATIVE(0xB6FA1D, step_31_state_7, RTL, A | X | C) { go_to_state(7); cpu.x = CurObject; }
NATIVE(0xB6FA5A, step_34_state_11, RTL, A | X | C) { go_to_state(11); cpu.x = CurObject; }
NATIVE(0xB6FA61, step_35_state_1, RTL, A | X | C) { go_to_state(1); cpu.x = CurObject; }
NATIVE(0xB6F6E1, step_5_hop, RTL, A | X | C) { cpu.a = OBJ_MOVEMENT(entered_object()) = 0x45; cpu.x = CurObject; }
NATIVE(0xB6FCD6, step_63_hop_next_state, RTL, A | X | C) { u16 o = entered_object(); cpu.a = OBJ_MOVEMENT(o) = 0x45; OBJ_STATE(o)++; cpu.x = CurObject; }

/* $B6F9EF: number 30: when its time is over: state 4 for a while, or at once the other animation if it was in state 7 */
static void step_wait_again(u16 o)
{
    if (OBJ_5C(o) != 0) { cpu.a = OBJ_5C(o); return; }
    u16 state = OBJ_STATE(o);
    OBJ_STATE(o) = 4;
    if (state == 7) { start_animation(0x1CB); return; }
    OBJ_5C(o) = random_below(0x14, state > 7) + 0xB4;
    start_animation(0x1C9);
}
NATIVE(0xB6F9EF, step_30_wait_again, RTL, A | X | C) { step_wait_again(entered_object()); cpu.x = CurObject; }

/* $B6FE31, $B6FE28: numbers 84 and 83 (once its picture is +66 or a later one) */
static void step_give_up(u16 o)
{
    leaves(OBJ_STATE(o), OBJ_STATE(o) >= 9);
    if (OBJ_STATE(o) == 9) { OBJ_ANIMATION(o) = 0; OBJ_ANIM_ROUTINE(o) = 0; }
    else cpu.a = OBJ_STATE(o) = 11;
}
NATIVE(0xB6FE31, step_84_give_up, RTL, A | X | C) { u16 o = entered_object(); bool nine = OBJ_STATE(o) == 9; step_give_up(o); if (nine) cpu.x = o; }       /* only that way loads X */
NATIVE(0xB6FE28, step_83_give_up_at_picture, RTL, A | X | C) { u16 o = entered_object(); bool nine = OBJ_STATE(o) == 9; leaves(OBJ_FRAME(o), OBJ_FRAME(o) >= OBJ_66(o)); if (cpu.c) { step_give_up(o); if (nine) cpu.x = o; } }

/* $B6FDE1: number 77 */
NATIVE(0xB6FDE1, step_77_split_place, RTL, A | X | C) { go_to_state(1); split_place(); cpu.a = OBJ_VISIBLE(CurObject); cpu.x = CurObject; }
/* $B6FC60: number 59 */
NATIVE(0xB6FC60, step_59_split_place, RTL, A | X | C) { entered_object(); split_place(); cpu.a = OBJ_VISIBLE(CurObject); cpu.x = CurObject; }

/* ---- one animation after another ---- */
NATIVE(0xB6F80C, step_11_animation_6C, RTL, A | X | C) { start_animation(OBJ_6C(entered_object())); }
NATIVE(0xB6FCDF, step_64_animation_68, RTL, A | X | C) { start_animation(OBJ_68(entered_object())); }
NATIVE(0xB6FE83, step_86_animation_by_state, RTL, A | X | C) { start_animation(OBJ_STATE(entered_object()) == 2 ? 0x271 : 0x26E); }

/* $B6FAE8, $B6FAFF: numbers 45 and 46: something that turns faster and faster, then slower and slower */
static void step_fast_enough(u16 o) 
{
    leaves(OBJ_ANIM_SPEED(o), OBJ_ANIM_SPEED(o) >= 0x300);
    if (cpu.c) { start_animation(0x263); cpu.a = OBJ_ANIM_SPEED(o) = 0x300; }
}
NATIVE(0xB6FAE8, step_45_fast_enough, RTL, A | X | C) { step_fast_enough(entered_object()); }
static void step_slow_enough(u16 o) { leaves(OBJ_ANIM_SPEED(o), OBJ_ANIM_SPEED(o) >= 0x100); if (OBJ_ANIM_SPEED(o) < 0x100) start_animation(0x264); }
NATIVE(0xB6FAFF, step_46_slow_enough, RTL, A | X | C) { step_slow_enough(entered_object()); }

/* $B6FCAD: number 61 */
static void step_wound_up(u16 o) { leaves(OBJ_ANIM_SPEED(o), OBJ_ANIM_SPEED(o) >= 0x140); if (OBJ_ANIM_SPEED(o) == 0x140) { OBJ_STATE(o)++; start_animation(0x28B); } }
NATIVE(0xB6FCAD, step_61_wound_up, RTL, A | X | C) { step_wound_up(entered_object()); }

/* $B6FA24, $B6FA4E, $B6FA68: numbers 32, 33, 36: with a second object (+5C) that belongs to it: both turn; it goes; both are mirrored */
static void step_both_turn(u16 o)
{
    if (OBJ_XSPEED(o) != 0 && facing_differs(OBJ_XSPEED(o), OBJ_ATTR(o))) {
        NewObject = OBJ_5C(o);
        start_animation(0x221);
        start_animation_of_new(0x222);
    } else {
        u16 speed = animate_with_speed(o, 0x80);
        OBJ_ANIM_SPEED(OBJ_5C(o)) = speed;
    }
}
NATIVE(0xB6FA24, step_32_both_turn, RTL, A | X | C) { other_object(OBJ_5C(entered_object())); step_both_turn(CurObject); cpu.x = CurObject; }
NATIVE(0xB6FA4E, step_33_second_goes, RTL, A | X | C) { OBJ_5C(other_object(OBJ_5C(this_object()))) = 0; original(0xBB9482, RTL); }          /* remove_object(), with what it leaves in the registers */
static void step_both_mirrored(u16 o)
{
    flip_x(o);
    if (OBJ_5C(o) != 0) flip_x(known_object(OBJ_5C(o)));
    cpu.a = OBJ_ATTR(OBJ_5C(o) != 0 ? OBJ_5C(o) : o);
}
NATIVE(0xB6FA68, step_36_both_mirrored, RTL, A | X | C) { step_both_mirrored(entered_object()); cpu.x = CurObject; }

/* ---- up and down ---- */
NATIVE(0xB6FD88, step_68_up_1, RTL, A | X | C)   { OBJ_Y(entered_object()) -= 1; cpu.x = CurObject; }
NATIVE(0xB6FD8C, step_69_up_2, RTL, A | X | C)   { OBJ_Y(entered_object()) -= 2; cpu.x = CurObject; }
NATIVE(0xB6FD91, step_70_down_1, RTL, A | X | C) { OBJ_Y(entered_object()) += 1; cpu.x = CurObject; }
NATIVE(0xB6FD95, step_71_down_2, RTL, A | X | C) { OBJ_Y(entered_object()) += 2; cpu.x = CurObject; }

/* $B6FD3D: number 67: goes up and down between +60 - +5D and +60 + +5C - 1 and turns there */
static void step_up_and_down(u16 o)
{
    u16 speed = OBJ_YSPEED(o);
    u16 end = minus(speed) ? OBJ_60(o) - W8(o + 0x5D) : OBJ_60(o) + W8(o + 0x5C) - 1;
    leaves((u16)(end - OBJ_Y(o)) ^ speed, end >= OBJ_Y(o));
    if (!minus(cpu.a)) return;
    OBJ_YSPEED(o) = negate(speed);
    start_animation(minus(OBJ_YSPEED(o)) ? 0x1C2 : 0x1C3);
    animate_with_y_speed(o);
    cpu.a = OBJ_ANIM_SPEED(o);
}
NATIVE(0xB6FD3D, step_67_up_and_down, RTL, A | X | C) { step_up_and_down(entered_object()); }

/* ---- others ---- */

/* $B6FD9A: number 74: sounds with four pictures, none with the next four */
static void step_sounds(u16 o)
{
    u16 n = ++OBJ_62(o);
    leaves(n >> 3 | cpu.c << 13 | (n & 3) << 14, n >> 2 & 1);
    if (n & 4) { play_level_sound(0x2C); play_level_sound(0x2D); }
}
NATIVE(0xB6FD9A, step_74_sounds, RTL, A | X | C) { step_sounds(entered_object()); cpu.x = CurObject; }

/* $B6FDEC, $B6FDF9, $B6FE02, $B6FEB4: numbers 79, 80, 81, 89 */
NATIVE(0xB6FDEC, step_79_to_the_front, RTL, A | X | C) { u16 o = entered_object(); OBJ_ORDER(o) = 0xD8; set_priority(o, 0x3000); cpu.a = OBJ_ATTR(o); cpu.x = CurObject; }
NATIVE(0xB6FDF9, step_80_can_be_touched, RTL, A | X | C) { u16 o = entered_object(); OBJ_60(o)++; cpu.a = OBJ_COLLIDES(o) = 0x840; cpu.x = CurObject; }
NATIVE(0xB6FE02, step_81_cannot_be_touched, RTL, A | X | C) { u16 o = entered_object(); OBJ_60(o) = 0; OBJ_COLLIDES(o) = 0; cpu.x = CurObject; }
NATIVE(0xB6FEB4, step_89_clear_4C, RTL, A | X | C) { OBJ_4C(entered_object()) = 0; cpu.x = CurObject; }

/* $B6FE46: number 85: a list of places (address in +4C, bank of the constants): x, y, 0 ends it. In the first one that it is in, 144 pixels wide and 80 high,
 * it is replaced by thing $296. */
static void step_replaced_at_place(u16 o)
{
    u32 list = OBJ_4C(o) | (u32)ConstantsBank << 16;
    W16(0x42) = OBJ_4C(o);
    W16(0x44) = W16(0x6C);
    for (int i = 0; ; i += 4) {
        u16 x = mem16(list + i);
        if (x == 0) { cpu.a = 0; return; }
        cpu.c = x >= OBJ_X(o) || (u16)(x + 0x90) >= OBJ_X(o);
        if (x >= OBJ_X(o) || (u16)(x + 0x90) < OBJ_X(o)) continue;
        u16 y = mem16(list + i + 2);
        cpu.c = y >= OBJ_Y(o) || (u16)(y + 0x50) >= OBJ_Y(o);
        if (y >= OBJ_Y(o) || (u16)(y + 0x50) < OBJ_Y(o)) continue;
        remove_object();
        call_y(0xBB8585, 0x296);                            /* spawn(), with what it leaves in the registers */
        return;
    }
}
NATIVE(0xB6FE46, step_85_replaced_at_place, RTL, A | X | C)
{
    ASSUME(ConstantsBank == 0xFF); entered_object();            /* the loop at $BBB8CE sets the bank */
    step_replaced_at_place(CurObject);
    cpu.x = CurObject;
}

/* $B6FE95: number 87: so many times (+64), the last one with another sound */
static void step_counted_sound(u16 o)
{
    OBJ_64(o)--;
    cpu.a = 0x663;
    if (!minus(OBJ_64(o))) play_sound(OBJ_64(o) != 0 ? 0x663 : 0x66D);
}
NATIVE(0xB6FE95, step_87_counted_sound, RTL, A | X | C) { step_counted_sound(entered_object()); cpu.x = CurObject; }

/* $B6FEA7: number 88 */
NATIVE(0xB6FEA7, step_88_sound_39, RTL, A | X | C) { cpu.x = W16(0x1BCD); if (cpu.x == 0) play_level_sound(0x39); }

/* $B6F54C: step number A of the object being run: `jmp (table,x)`, so the step returns to the caller of this routine. 2 and 78 have no routine (0 in the table).
 * A step is entered with Y = the object, A = X = its number * 2 and the carry flag clear. */
enum { STEPS = 91 };                                        /* the table: $B6F553 */
static void (*const step_routines[STEPS])(void) = {         /* in the order of the numbers */
    native_step_0_turn_to_kong, native_step_1_turn_or_speed, 0, native_step_3_fish_bites, native_step_4_fish_mood, native_step_5_hop,
    native_step_6_get_ready_to_land, native_step_7_look_at_kong, native_step_8_walk_or_stand, native_step_9_stand_somehow, native_step_10_land,
    native_step_11_animation_6C, native_step_12_jumper_lands, native_step_13_jumper_waits, native_step_14_jumper_jumps, native_step_15_jumper_done,
    native_step_16_jumper_next, native_step_17_speed_80, native_step_18_turn, native_step_19_speed_C0, native_step_20_end_of_way,
    native_step_21_speed_by_way_left, native_step_22_throw, native_step_23_kong_in_front, native_step_24_next_state, native_step_25_throw_kong,
    native_step_26_state_1, native_step_27_state_9, native_step_28_turn_with_speed, native_step_29_state_2, native_step_30_wait_again,
    native_step_31_state_7, native_step_32_both_turn, native_step_33_second_goes, native_step_34_state_11, native_step_35_state_1,
    native_step_36_both_mirrored, native_step_37_turn, native_step_38_speed_80, native_step_39_speed_80, native_step_40_turn,
    native_step_41_turn_or_go_on, native_step_42_speed_80, native_step_43_turn, native_step_44_speed_80_or_180, native_step_45_fast_enough,
    native_step_46_slow_enough, native_step_47_speed_100, native_step_48_hang, native_step_49_hang, native_step_50_hang, native_step_51_hang,
    native_step_52_hang, native_step_53_speed_80, native_step_54_jumper_sound, native_step_55_speed_100, native_step_56_speed_C0, native_step_57_land,
    native_step_58_shoot, native_step_59_split_place, native_step_60_shoot_up, native_step_61_wound_up, native_step_62_speed_up,
    native_step_63_hop_next_state, native_step_64_animation_68, native_step_65_go_when_target_does, native_step_66_speed_of_partner,
    native_step_67_up_and_down, native_step_68_up_1, native_step_69_up_2, native_step_70_down_1, native_step_71_down_2, native_step_72_state_8,
    native_step_73_state_12, native_step_74_sounds, native_step_75_stay_longer, native_step_76_speed_by_height, native_step_77_split_place, 0,
    native_step_79_to_the_front, native_step_80_can_be_touched, native_step_81_cannot_be_touched, native_step_82_turn_and_target,
    native_step_83_give_up_at_picture, native_step_84_give_up, native_step_85_replaced_at_place, native_step_86_animation_by_state,
    native_step_87_counted_sound, native_step_88_sound_39, native_step_89_clear_4C, native_step_90_hang_on_maker,
};
void run_step(u16 number)
{
    ASSUME(number < STEPS && step_routines[number] != 0);                   /* constants in $B9BB8A-$B9BC5D */
    cpu.y = this_object();
    cpu.a = cpu.x = number * 2; cpu.c = 0;
    step_routines[number]();
}
NATIVE(0xB6F54C, run_step, RTL, A | X | C) { run_step(cpu.a); }
