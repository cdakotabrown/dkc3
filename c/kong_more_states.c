/* The Kongs, 5: the change of places, under water with the swordfish, on the spider, ropes in the bosses' levels (probably): states $61-$6F. docs/kongs.md */
#include "kong.h"

static void stop(u16 k) { OBJ_XSPEED(k) = 0; OBJ_XTARGET(k) = 0; }
static void show_and_end(void) { run_animation(); end_turn(); }

/* ---- change of places on land: 61 the one who takes over, 62 the other one. OBJ_MOVEMENT = step; the animations go on to some of them ------------ */

/* $B8C232 */
static u16 divide(u16 value, u8 by)
{
    bool negative = value & 0x8000;
    if (negative) value = -value;
    reg16(0x4204, value);
    reg8(0x4206, by);
    u16 result = by != 0 ? value / by : 0xFFFF;
    return negative ? -result : result;
}
NATIVE(0xB8C232, divide, RTS, A | X | Y) { cpu.a = divide(cpu.a, cpu.y); }
/* the way (its low byte: 255 pixels to the right at most, or 128 back) in 20 frames */
static u16 speed_for(u16 way) { return divide(way << 8, 0x14); }

/* $B8C15A: stands there and is the active one */
static void takes_over(void)
{
    u16 k = this_object();
    OBJ_ORDER(k) = ORDER_ACTIVE;
    OBJ_YSPEED(k) = 0x0100;
    OBJ_XSPEED(k) = 0;
    OBJ_X_FRACTION(k) = 0x8000;
    OBJ_Y_FRACTION(k) = 0x8000;
    OBJ_CONTACT_WORD(k) = STANDS;
    walk_move();
    land();
    unfreeze();
}
NATIVE(0xB8C15A, takes_over, RTS, 0) { takes_over(); }

/* $B8C0D4 */
static void state_swap_1(void)
{
    u16 k = this_object(), step = OBJ_MOVEMENT(k) & 0xFF;
    ASSUME(OBJ_MOVEMENT(k) < 3);                /* begins with 0; one step from the animation, one from below */
    switch (step) {
    case 0:                                     /* the other one holds it (probably) */
        run_animation();
        carry_partner();
        if (OBJ_MOVEMENT(k) != 0) {
            OBJ_5C(k) = 0x14;
            OBJ_XSPEED(k) = speed_for(SavedX - SavedX2);
            OBJ_YSPEED(k) = speed_for(SavedY - SavedY2);
        }
        break;
    case 1:                                     /* flies over to where that one stood */
        move_freely();
        if (--OBJ_5C(k) == 0) {
            OBJ_X(k) = SavedX;
            OBJ_Y(k) = SavedY;
            OBJ_MOVEMENT(k)++;
            kong_animation(0x3D);
        } else run_animation();
        break;
    case 2:
        if (OBJ_STATE(other_kong()) == STATE_FOLLOW) takes_over(); else run_animation();
        break;
    }
    end_turn();
}
NATIVE(0xB8C0D4, state_swap_1, OBJ, 0) { y_is_this(); state_swap_1(); }

/* $B8C1C9 */
static void swap_is_over(u16 k)
{
    set_state(k, STATE_FOLLOW);
    new_trail(0x1F, 2, 0, 0);
    kong_animation(0x02);
}
static void falls_now(u16 k) { OBJ_MOVEMENT(k)++; normal_fall_max(); gravity_falling(); }

/* $B8C181: steps 0-2 for Kong 1, 3-5 for Kong 2, who jumps over */
static void state_swap_2(void)
{
    u16 k = this_object();
    ASSUME(OBJ_MOVEMENT(k) < 6);                /* begins with 0 or 3; the animation adds the last step */
    switch (OBJ_MOVEMENT(k)) {
    case 0:
        if (Carried == 0) falls_now(k);
        break;
    case 1:
        kong_gravity();
        if (height_at(k, OBJ_X(k), OBJ_Y(k)) >= OBJ_Y(k)) walk_move(); else move_freely();
        run_animation();
        break;
    case 2: case 5:
        swap_is_over(k);
        break;
    case 3:
        if (Carried == 0) {
            OBJ_5C(k) = 0x14;
            OBJ_XSPEED(k) = speed_for(SavedX2 - SavedX);
            OBJ_YSPEED(k) = constant(KC_SWAP_YSPEED);
            falls_now(k);
        }
        run_animation();
        break;
    case 4:
        if (--OBJ_5C(k) & 0x8000) OBJ_XSPEED(k) = 0;
        kong_gravity();
        walk_move();
        run_animation();
        break;
    }
    end_turn();
}
NATIVE(0xB8C181, state_swap_2, OBJ, 0) { y_is_this(); state_swap_2(); }

/* ---- change of places in the water: both swim to the other's place for 32 frames: 6E, 6F ------------------------------------------------------------ */

/* $B8C483: Kong 2's turn (the later one) counts and makes the change */
static void count_swap(void)
{
    if (OBJ_TYPE(this_object()) != TYPE_KONG_2 || --GlideStep != 0) return;
    KD_BLINK(active_data()) = 0;
    u16 protected = KD_PROTECTED(active_data());
    swap_active_kong();
    KD_PROTECTED(active_data()) = protected;
    KD_BLINK(active_data()) = 0;
    select_active_kong();
    start_swimming();
    u16 k = this_object();
    OBJ_VISIBLE(k) = 0;
    OBJ_XSPEED(k) = 0;
    OBJ_YSPEED(k) = 0;
    OBJ_X(k) = SavedX;
    OBJ_Y(k) = SavedY;
    OBJ_ORDER(k) = ORDER_ACTIVE;
    select_other_kong();
    u16 partner = this_object();
    set_state(partner, STATE_FOLLOW);
    OBJ_VISIBLE(partner) = 0;
    OBJ_ORDER(partner) = ORDER_OTHER;
    new_trail(0x1F, 0x28, OBJ_ATTR(k), 0);
    restore_palettes();
    unfreeze();
    CurObject = Kong2Object;
}
NATIVE(0xB8C483, count_swap, RTS, 0) { count_swap(); }
NATIVE(0xB8C469, state_swap_water_1, OBJ, 0) { y_is_this(); move_freely(); run_animation_of_swap(); count_swap(); end_turn(); }
NATIVE(0xB8C476, state_swap_water_2, OBJ, 0) { y_is_this(); move_freely(); run_animation_of_swap(); count_swap(); end_turn_short(); }

/* ---- the swordfish: 63-66 ------------------------------------------------------------------------------------------------------------------------------ */

/* $B8C369: its fins get slower down to 1.25 of the normal speed; a stroke sets them faster */
static void slow_fins(void)
{
    u16 k = this_object();
    if (OBJ_ANIM_FLAGS(k) & 0x0008) return;
    u16 speed = OBJ_ANIM_SPEED(k) - 0x000C;
    OBJ_ANIM_SPEED(k) = (u16)(speed - 0x0140) & 0x8000 ? 0x0140 : speed;
}
NATIVE(0xB8C369, slow_fins, RTS, 0) { slow_fins(); }

/* $B8C383: not above the top of the level */
static void keep_below_top(void) { u16 k = this_object(); if (OBJ_Y(k) < 0x0120) OBJ_YSPEED(k) = 0x0010; }
NATIVE(0xB8C383, keep_below_top, RTS, 0) { keep_below_top(); }

/* $B8C392: bounces a little off the bottom (sooner with something in its mouth or a rider) and hard off the ceiling */
static void bounce_in_water(void)
{
    u16 k = this_object(), below = OBJ_GROUND_BELOW(k);
    if (!(OBJ_YSPEED(k) & 0x8000)) {
        if (TileHere & 0x1800) return;
        Tmp1A = Carried != 0 || Mount != 0 ? 0x24 : 8;
        if (below & 0x8000) {                   /* lifted by the ground (probably): counted from the water's surface */
            if (WaterY & 0x8000) return;
            below = WaterY + 0x20 - OBJ_Y(k);
            if (below & 0x8000) below = 0;
        }
        if (below < Tmp1A) OBJ_YSPEED(k) = DeepWater == 0 ? -0x0100 : -0x00C0;
    } else {
        if (!(below & 0x8000) || below == 0x8050 || (TileHere & 0x4000)) return;
        u16 speed = -OBJ_YSPEED(k) + 0x20;
        OBJ_YSPEED(k) = speed < 0x0800 ? speed : 0x0800;
    }
}
NATIVE(0xB8C392, bounce_in_water, RTS, 0) { bounce_in_water(); }

/* $B8C33A */
static void dive(void)
{
    W16(0x0474) |= 0x2000;
    slow_fins();
    keep_below_top();
    kong_gravity();
    approach_x_target(LevelFlags & 0x0800 ? 3 : 2);
    slope_push_here();
    walk_move();
    bounce_in_water();
    finish_move();
}
NATIVE(0xB8C33A, dive, RTS, 0) { dive(); }

/* $B8C265: 63: near the surface of water that does not fill the level the fish is beaten (seen in no play) */
static void state_dive(void)
{
    TrailFlags |= 1;
    read_buttons(0x1D);
    dive();
    if ((u16)(OBJ_Y(this_object()) + 0x10) >= WaterY) request(REQ_MOUNT_BEATEN);
    end_turn();
}
NATIVE(0xB8C265, state_dive, OBJ, 0) { y_is_this(); state_dive(); }

/* $B8C28B: 64: takes something in its mouth: glides to it, then goes a pixel a frame to where there is room for both */
static void state_dive_pick(void)
{
    u16 k = this_object();
    if (OBJ_MOVEMENT(k) == 0) {
        GlideX = mirrored(k, 0x11);
        GlideY = -0x24;
        u16 thing = other_object(Carried);
        bool there = glide(k, thing);
        CarryX = mirrored(k, OBJ_X(thing) - OBJ_X(k));
        CarryY = OBJ_Y(thing) - OBJ_Y(k);
        if (there) {
            OBJ_X(DUMMY_OBJECT) = OBJ_X(k);
            OBJ_Y(DUMMY_OBJECT) = OBJ_Y(k);
            ActiveKong = thing;                 /* the way out of the wall is looked for from there */
            put_beside_kong(DUMMY_OBJECT);
            ActiveKong = k;
            OBJ_5C(k) = OBJ_X(DUMMY_OBJECT);
            OBJ_MOVEMENT(k)++;
        }
    } else if (OBJ_5C(k) == OBJ_X(k)) {
        set_state(k, STATE_DIVE_CARRY);
        read_buttons(0x1E);
        dive();
        end_turn();
        return;
    } else if (OBJ_5C(k) < OBJ_X(k)) OBJ_X(k)--;
    else OBJ_X(k)++;
    read_buttons(0x01);
    show_and_end();
}
NATIVE(0xB8C28B, state_dive_pick, OBJ, 0) { y_is_this(); state_dive_pick(); }

/* $B8C328, $B8C334: 65, 66 */
NATIVE(0xB8C328, state_dive_carry, OBJ, 0) { y_is_this(); held_is_block(); read_buttons(0x1E); dive(); end_turn(); }
NATIVE(0xB8C334, state_dive_turn, OBJ, 0)  { y_is_this(); dive(); end_turn(); }

/* ---- the rest: 67 and 68 with the spider, on the ground and in the air ------------------------------------------------------------------------------------- */
NATIVE(0xB8C3FA, state_ride_67, OBJ, 0) { y_is_this(); read_buttons(0x1F); check_edge(); fall_and_move(); enter_water(); end_turn(); }
NATIVE(0xB8C40C, state_ride_68, OBJ, 0) { y_is_this(); read_buttons(0x20); face_goal(); gravity_when_falling(); fall_and_move(); enter_water(); end_turn(); }
NATIVE(0xB8C421, state_69, OBJ, 0)      { y_is_this(); read_buttons(0x11); gravity_when_falling(); fall_and_move(); enter_water(); end_turn(); }
NATIVE(0xB8C433, state_duck, OBJ, 0)    { y_is_this(); read_buttons(0x22); fall_and_move(); enter_water(); end_turn(); }
NATIVE(0xB8C442, state_6b, OBJ, 0)      { y_is_this(); read_buttons(0x01); kong_gravity(); move_on_ground(); end_turn(); }
NATIVE(0xB8C451, state_6c, OBJ, 0)      { y_is_this(); read_buttons(0x23); fall_and_move(); end_turn(); }
NATIVE(0xB8C45D, state_6d, OBJ, 0)      { y_is_this(); read_buttons(0x24); fall_and_move(); end_turn(); }
