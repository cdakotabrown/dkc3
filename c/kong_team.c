/* The Kongs, 4: the two as a team: on the shoulders, thrown, coming back; in the vehicle, waiting: states $3D-$60. docs/kongs.md */
#include "kong.h"

static void stop(u16 k) { OBJ_XSPEED(k) = 0; OBJ_XTARGET(k) = 0; }
static void fall_by_buttons(u16 buttons) { read_buttons(buttons); face_goal(); gravity_when_falling(); fall_and_move(); }
static bool trail_is_over(void) { return ((TrailTail + 2) & 0x3F) == TrailHead; }
enum { ANIM_TUMBLE = 0x37, HURTS_THROWN = 0x06 };

/* ---- up on the shoulders ------------------------------------------------------------------------------------ */

/* $B8B5D5: 3D: waits for the partner */
static void state_team_wait(void)
{
    GameFlags |= GF_NO_TRAIL;
    stay();
    if (OBJ_STATE(other_kong()) == STATE_ON_SHOULDERS) carry_partner();
    end_turn();
}
NATIVE(0xB8B5D5, state_team_wait, OBJ, 0) { y_is_this(); state_team_wait(); }

/* $B8B5F0: 3E */
static void state_climb_shoulders(void)
{
    TrailFlags |= 2;
    step_on_trail();
    if (trail_is_over()) set_state(this_object(), STATE_ON_SHOULDERS);
    run_animation();
    end_turn();
}
NATIVE(0xB8B5F0, state_climb_shoulders, OBJ, 0) { y_is_this(); state_climb_shoulders(); }

/* $B8B614: 3F */
NATIVE(0xB8B614, state_team_walk, OBJ, 0) { y_is_this(); read_buttons(0x19); check_edge(); fall_and_move(); carry_partner(); end_turn(); }
/* $B8B627: 40: the active Kong's turn does the work */
NATIVE(0xB8B627, state_on_shoulders, OBJ, 0) { y_is_this(); end_turn_short(); }
/* $B8B62A: 41 */
NATIVE(0xB8B62A, state_put_down, OBJ, 0) { y_is_this(); stay(); end_turn(); }

/* $B8B630: 42: the partner jumps down; when it is as low as the active Kong both walk on */
static void state_get_down(void)
{
    kong_gravity();
    move_freely();
    u16 k = this_object();
    if (!(OBJ_YSPEED(k) & 0x8000)) {
        set_order(k, ORDER_OTHER);
        if (OBJ_Y(k) >= OBJ_Y(active_kong())) {
            select_active_kong();
            land();
            select_other_kong();
            set_state(k, STATE_FOLLOW);
            set_order(k, ORDER_OTHER);
            new_trail(0x1F, 2, 0, 0);
            end_turn();
            return;
        }
    }
    blink();
    run_animation_keep_state();
    end_turn();
}
NATIVE(0xB8B630, state_get_down, OBJ, 0) { y_is_this(); ASSUME(CurObject == OtherKong); state_get_down(); }

/* $B8B67B, $B8B694: 43, 44: in the air */
static void team_in_air(u16 buttons) { fall_by_buttons(buttons); carry_partner(); enter_water(); end_turn(); }
NATIVE(0xB8B67B, state_team_catch, OBJ, 0) { y_is_this(); team_in_air(0x1A); }
NATIVE(0xB8B694, state_team_air, OBJ, 0)   { y_is_this(); team_in_air(0x1B); }

/* $B8B6AD: 45: throws */
NATIVE(0xB8B6AD, state_team_throw, OBJ, 0) { y_is_this(); read_buttons(0x1C); stay(); carry_partner(); if (Carried == OtherKong) cpu.a = OBJ_X(OtherKong); box_as_is(); end_turn(); }
/* $B8B6C0: 46 */
NATIVE(0xB8B6C0, state_46, OBJ, 0) { y_is_this(); read_buttons(0x1C); fall_and_move(); end_turn(); }

/* ---- the thrown partner ------------------------------------------------------------------------------------------ */

/* $B8B729: not out of the picture to the sides */
static void keep_thrown_in_picture(void)
{
    u16 k = this_object(), left = CameraX + 0x10, right = left + 0xE0;
    if (left >= OBJ_X(k)) { OBJ_X(k) = left; if (OBJ_XSPEED(k) & 0x8000) stop(k); }
    else if (right < OBJ_X(k)) { OBJ_X(k) = right; if (!(OBJ_XSPEED(k) & 0x8000)) stop(k); }
}
NATIVE(0xB8B729, keep_thrown_in_picture, RTS, 0) { keep_thrown_in_picture(); }

/* $B8B74F: below the picture (above it counts as inside) */
static bool below_picture(void) { u16 y = OBJ_Y(this_object()); return y >= CameraY && (u16)(y - CameraY) >= 0x0100; }
NATIVE(0xB8B74F, below_picture, RTS, X | C) { cpu.c = below_picture(); cpu.x = CurObject; }

/* $B8B946: back to the active Kong: from the edge of the picture at most */
void send_catch_up(void)
{
    u16 k = this_object();
    set_state(k, STATE_CATCH_UP);
    u16 left = CameraX - 0x10, right = left + 0x0120;
    if (left >= OBJ_X(k)) OBJ_X(k) = left;
    else if (right < OBJ_X(k)) OBJ_X(k) = right;
    set_order(k, ORDER_OTHER);
    new_trail(0x1F, ANIM_TUMBLE, 0, 0);
    kong_animation(ANIM_TUMBLE);
}
NATIVE(0xB8B946, send_catch_up, RTS, 0) { send_catch_up(); }

static bool within(u16 difference, u16 reach) { return (u16)(difference + reach) < 2 * reach; }
/* $B8B89D, $B8BD06, $B8B923: the active Kong is near */
static bool active_near(void) { u16 a = active_kong(), o = other_kong(); return within(OBJ_X(a) - OBJ_X(o), 0x18) && within(OBJ_Y(a) - OBJ_Y(o), 0x20); }
static bool active_very_near(void) { u16 a = active_kong(), o = other_kong(); return within(OBJ_X(a) - OBJ_X(o), 0x10) && within(OBJ_Y(a) - OBJ_Y(o), 0x20); }
NATIVE(0xB8B89D, active_near, RTS, C) { cpu.c = !active_near(); }
NATIVE(0xB8BD06, active_near_too, RTS, C) { cpu.c = !active_near(); }
NATIVE(0xB8B923, active_very_near, RTS, C) { cpu.c = !active_very_near(); }

static void fall_thrown(void)                   /* a frame of flight without steering */
{
    gravity_falling();
    normal_fall_max();
    kong_gravity();
    approach_x_target(3);
    walk_move();
    run_animation();
    attack_box(HURTS_THROWN);
    other_body_box();
}

/* $B8B6CC: 47: thrown and has hit something (probably): lies dazed when it comes to the ground */
static void state_thrown_away(void)
{
    fall_thrown();
    u16 k = this_object();
    if (OBJ_CONTACT_WORD(k) & STANDS) {
        if (!check_deadly_ground()) {
            kong_animation(0x34);
            set_state(k, STATE_THROWN_LANDED);
            OBJ_XSPEED(k) = 0;
        }
    } else {
        keep_thrown_in_picture();
        if (water_zone() == WATER_UNDER || below_picture()) send_catch_up();
    }
    end_turn_short();
}
NATIVE(0xB8B6CC, state_thrown_away, OBJ, 0) { y_is_this(); state_thrown_away(); }

/* $B8B75D: 48: the active Kong while the thrown one flies */
NATIVE(0xB8B75D, state_thrower_waits, OBJ, 0) { y_is_this(); GameFlags |= GF_NO_TRAIL; read_buttons(0x00); stay(); end_turn(); }

static void fly_to_partner(void)                /* the active Kong goes where the partner is */
{
    select_active_kong();
    set_state(this_object(), STATE_FLY_TO_THROWN);
    kong_animation(ANIM_TUMBLE);
    GlideStep = 0;
    GlideSteps = 0x20;
}
static void active_lands(void) { select_active_kong(); land(); select_other_kong(); }

/* steers with the active Kong's pad; without left or right it slows down */
static void steer(void)
{
    u16 k = this_object(), pad = KD_HELD(active_data());
    OBJ_XTARGET(k) = pad & PAD_RIGHT ? constant(KC_THROWN_XSPEED) : pad & PAD_LEFT ? -constant(KC_THROWN_XSPEED) : 0;
    approach_x_target(constant(KC_THROWN_RATE));
}
/* It hangs on to something: the active Kong comes after it. The turn ends without the level's routine. */
static void hold_on(void)
{
    fly_to_partner();
    select_other_kong();
    set_state(this_object(), STATE_THROWN_HOLDS);
    kong_animation(0x16);
}
/* the end of the turn: in levels with 0004 the level's routine is called, but with 0200 only when the active Kong is not behind the front (bit 6 of its order) */
static void end_thrown_turn(void)
{
    if (!(LevelFlags & 0x0004)) return;
    if ((LevelFlags & 0x0200) && (OBJ_ORDER(active_kong()) & 0x0040)) return;
    end_turn_short();
}

/* $B8B76F: 49: thrown up: Kong 1's flight is steered. On the ground the active Kong flies to it and the two go on there. */
static void state_thrown(void)
{
    normal_fall_max();
    KD_GRAVITY(this_data()) = constant(KC_THROWN_GRAVITY);
    kong_gravity();
    steer();
    keep_thrown_in_picture();
    walk_move();
    run_animation();
    attack_box(HURTS_THROWN);
    other_body_box();
    u16 k = this_object();
    if (!(OBJ_YSPEED(k) & 0x8000)) {
        if (handle_in_reach()) { hold_on(); return; }
        if (active_near()) request(REQ_CATCH_THROWN);
        else if ((OBJ_CONTACT_WORD(k) & STANDS) == STANDS) {
            if (!check_deadly_ground()) {
                fly_to_partner();
                OBJ_COLLIDES(ActiveKong) = 0x0100;
                OBJ_GROUND_BELOW(ActiveKong) = OBJ_GROUND_BELOW(OtherKong);
                copy_layer(OtherKong, ActiveKong);
                select_other_kong();
                set_state(this_object(), STATE_THROWN_STANDS);
                stop(this_object());
                kong_animation(0x01);
            }
        } else if (water_zone() == WATER_UNDER || below_picture()) { active_lands(); send_catch_up(); }
    }
    end_thrown_turn();
}
NATIVE(0xB8B76F, state_thrown, OBJ, 0) { y_is_this(); state_thrown(); }

/* $B8BBE4: 4F: Kong 2 is heavy: falls twice as fast, shakes the ground when it comes down, and comes back by itself */
static void state_thrown_heavy(void)
{
    normal_fall_max();
    u16 k = this_object(), gravity = constant(KC_THROWN_GRAVITY);
    KD_GRAVITY(this_data()) = OBJ_YSPEED(k) & 0x8000 ? gravity : gravity << 1;
    kong_gravity();
    steer();
    if (k == Kong2Object && !(OBJ_YSPEED(k) & 0x8000)) OBJ_XSPEED(k) = asr(OBJ_XSPEED(k), 1);
    run_animation();
    keep_thrown_in_picture();
    walk_move();
    attack_box(HURTS_THROWN);
    other_body_box();
    if (!(OBJ_YSPEED(k) & 0x8000)) {
        if (handle_in_reach()) { hold_on(); return; }
        if (active_near()) request(REQ_CATCH_THROWN);
        else if ((OBJ_CONTACT_WORD(k) & STANDS) == STANDS) {
            if (!check_deadly_ground()) {
                shake_up_down(0x0800, false);
                active_lands();
                send_catch_up();
            }
        } else if (water_zone() == WATER_UNDER || below_picture()) { active_lands(); send_catch_up(); }
    }
    end_thrown_turn();
}
NATIVE(0xB8BBE4, state_thrown_heavy, OBJ, 0) { y_is_this(); state_thrown_heavy(); }

/* $B8B8C0: 4A: lies or stands dazed until the active Kong comes. When the picture has gone on without it, it is lost, if there is no ground (probably). */
static void state_thrown_landed(void)
{
    kong_gravity();
    approach_x_target(7);
    slope_push_here();
    walk_move();
    run_animation();
    if (!check_deadly_ground()) {
        other_body_box();
        u16 k = this_object();
        if (water_zone() == WATER_UNDER || active_very_near()) send_catch_up();
        else if ((u16)(OBJ_Y(k) - CameraY) >= 0x0120 && (!(OBJ_CONTACT_WORD(k) & STANDS) || (u16)(W16(0x04BE) + 0x0120) < OBJ_Y(k))) {
            GameFlags &= ~GF_PARTNER;
            absent(k);
            return;
        }
    }
    end_turn_short();
}
NATIVE(0xB8B8C0, state_thrown_landed, OBJ, 0) { y_is_this(); state_thrown_landed(); }

/* $B8B97C: 4B: comes back along a trail */
static void state_catch_up(void)
{
    TrailFlags |= 2;
    step_on_trail();
    run_animation_keep_state();
    u16 k = this_object();
    if (trail_is_over()) set_state(k, STATE_FOLLOW);
    if (!(LevelFlags & 0x0200)) { end_turn_short(); return; }
    cpu.y = (OBJ_ORDER(active_kong()) ^ OBJ_ORDER(k)) & 0x0040 ? 0xE000 : 0xA000;
    level_hook(cpu.y);
}
NATIVE(0xB8B97C, state_catch_up, OBJ, 0) { y_is_this(); state_catch_up(); }

/* ---- a straight way to somewhere in GlideSteps frames ---- */

/* $B8BA6A: way * step / steps, on the calculator of the console: the way is halved until it fits 8 bits, and the result doubled as often */
static u16 part_of_length(u16 way, u8 step, u8 steps)
{
    int halved = 0;
    while (way >= 0x100) { way >>= 1; halved++; }
    reg8(0x4202, way);
    reg8(0x4203, step);
    u16 product = way * step;
    reg16(0x4204, product);
    reg8(0x4206, steps);
    return (u16)(steps != 0 ? product / steps : 0xFFFF) << halved;
}
static u16 part_of_way(u16 way, u8 step, u8 steps)
{
    return way & 0x8000 ? -part_of_length(-way, step, steps) : part_of_length(way, step, steps);
}
NATIVE(0xB8BA6A, part_of_way, RTL, A) { cpu.a = part_of_way(cpu.a, cpu.x, cpu.y); }
NATIVE(0xB8BA5B, part_of_glide, RTS, A | X | Y) { cpu.a = part_of_way(cpu.a, GlideStep, GlideSteps); }

/* $B8BA01: `object` a step nearer to `to` (+ GlideX, GlideY). The first call only remembers where it begins. True: is there */
bool glide(u16 object, u16 to)
{
    if (GlideStep == 0) { GlideFromX = OBJ_X(object); GlideFromY = OBJ_Y(object); GlideStep++; return false; }
    u16 x = OBJ_X(to) + GlideX, y = OBJ_Y(to) + GlideY;
    bool there = GlideStep >= GlideSteps;
    if (!there) {
        x = GlideFromX + part_of_way(x - GlideFromX, GlideStep, GlideSteps);
        y = GlideFromY + part_of_way(y - GlideFromY, GlideStep, GlideSteps);
        GlideStep++;
    }
    OBJ_X(object) = x;
    OBJ_Y(object) = y;
    return there;
}
NATIVE(0xB8BA01, glide, RTS, X | Y | C) { x_is_object(); y_is_object(); cpu.c = glide(cpu.x, cpu.y); }
NATIVE(0xB8B9F3, glide_active_to_other, RTS, X | Y | C) { cpu.x = active_kong(); cpu.y = other_kong(); cpu.c = glide(ActiveKong, OtherKong); }
NATIVE(0xB8B9FB, glide_other_to_active, RTS, X | Y | C) { cpu.x = other_kong(); cpu.y = active_kong(); cpu.c = glide(OtherKong, ActiveKong); }

/* $B8B9DF: the goal is the place on the shoulders */
static void aim_at_shoulders(void) { GlideY = this_object() == Kong2Object ? -0x1A : -0x20; GlideX = 0; }
NATIVE(0xB8B9DF, aim_at_shoulders, RTS, 0) { aim_at_shoulders(); }

/* $B8B9C6: 4C: the active Kong has touched the partner: up on the shoulders */
static void state_thrown_fetched(void)
{
    aim_at_shoulders();
    if (glide(other_kong(), active_kong())) request(REQ_THROWN_FETCHED);
    else run_animation();
    end_turn_short();
}
NATIVE(0xB8B9C6, state_thrown_fetched, OBJ, 0) { y_is_this(); state_thrown_fetched(); }

/* $B8BAB2: 4D: waits there for the active Kong, state 4E */
NATIVE(0xB8BAB2, state_thrown_stands, OBJ, 0) { y_is_this(); fall_and_move(); end_turn_short(); }

/* The end of a turn on the way through the air to the partner ($B8BAD3, $B8BF33): the level's routine is asked, but with 0200 only when one of the two is behind the front
 * and the other before it */
static void fly_on(u16 k, u16 partner)
{
    run_animation_keep_state();
    if (!(LevelFlags & 0x0004)) return;
    if ((LevelFlags & 0x0200) && !((OBJ_ORDER(k) ^ OBJ_ORDER(partner)) & 0x0040)) return;
    level_hook(0);
}

/* A bug of the original: two ends of state 4E are `rtl` and not the jump back to the objects' loop. An object's routine is not called, so this takes the return address of
 * the loop itself: the frame's logic goes on behind its `jsl` to the loop. For one frame the objects behind this Kong have no turn, no request is carried out, no deferred
 * call and no step of the trail is made. When the loop is C (engine's run_objects()), it is told to stop; else original() runs that rtl and what the frame still does, up to its end. */
static void end_all_turns(void) { if (!end_objects_loop()) original(0xB8BBCB, OBJ); }

/* the active Kong takes over the partner's hold on the handle, and the partner follows again */
static void take_the_handle(void)
{
    u16 k = active_kong(), partner = other_kong();
    OBJ_X(k) = OBJ_X(partner);
    OBJ_Y(k) = OBJ_Y(partner);
    OBJ_4C(k) = OBJ_4C(partner);
    set_state(k, STATE_HOOK);
    stop(k);
    OBJ_YSPEED(k) = 0;
    OBJ_YTARGET(k) = 0;
    kong_animation(0x16);
    hang_with_camera();
    set_state(partner, STATE_FOLLOW);
    new_trail(1, 0x16, 0, 0);
}
/* the partner is in a barrel: the active Kong is in it, too */
static void join_in_barrel(void)
{
    u16 k = active_kong();
    set_state(k, STATE_IN_BARREL);
    OBJ_MESSAGE(k) = 0;
    stop(k);
    OBJ_YSPEED(k) = 0;
    OBJ_CONTACT_WORD(k) = 0;
    OBJ_ANIM_FLAGS(k) = 0;
    hide_kong_and_mount();
}
/* the active Kong stands where the partner stood */
static void stand_in_its_place(u16 k, u16 partner)
{
    set_order(partner, ORDER_OTHER);
    set_order(k, ORDER_ACTIVE);
    stop(k);
    OBJ_COLLIDES(k) = COLLIDES_KONG;
    OBJ_X(k) = OBJ_X(partner);
    OBJ_X_BEFORE(k) = OBJ_X_BEFORE(partner);
    OBJ_Y(k) = OBJ_Y(partner);
    OBJ_Y_BEFORE(k) = OBJ_Y_BEFORE(partner);
    OBJ_CONTACT_WORD(k) = OBJ_CONTACT_WORD(partner);
    land();
    end_turn_short();
}

/* $B8BAB8: 4E: the active Kong flies to where the thrown partner stands, hangs or sits, and takes its place */
static void state_fly_to_thrown(void)
{
    u16 k = active_kong(), partner = other_kong();
    GlideY = OBJ_STATE(partner) == STATE_THROWN_HOLDS ? -0x14 : -0x04;
    GlideX = 0;
    if (!glide(k, partner)) { fly_on(k, partner); return; }
    switch (OBJ_STATE(partner)) {
    case STATE_THROWN_HOLDS: take_the_handle(); end_all_turns(); return;
    case STATE_WITH_OTHER:   join_in_barrel();  end_all_turns(); return;
    case STATE_IN_VEHICLE_OTHER: break;                         /* it stays there */
    default:
        new_trail(0x1F, 2, 0, 0);
        set_state(partner, STATE_FOLLOW);
        OBJ_COLLIDES(partner) = 0;
        OBJ_CONTACT_WORD(partner) &= ~0x0010;
    }
    stand_in_its_place(this_object(), partner);
}
NATIVE(0xB8BAB8, state_fly_to_thrown, OBJ, 0) { y_is_this(); state_fly_to_thrown(); }

/* $B8BD29: 50: Kong 2 thrown forwards: rolls when it comes down or against a wall */
static void state_thrown_fell(void)
{
    fall_thrown();
    u16 k = this_object(), d = this_data();
    if (!(OBJ_CONTACT_WORD(k) & TOUCHES)) {
        keep_thrown_in_picture();
        if (water_zone() == WATER_UNDER || below_picture()) send_catch_up();
    } else if (!check_deadly_ground()) {
        if (OBJ_CONTACT_WORD(k) & 0x0002) OBJ_ATTR(k) ^= ATTR_FLIP_X;
        OBJ_XSPEED(k) = OBJ_XTARGET(k) = mirrored(k, constant(KC_BOUNCED_XSPEED));
        OBJ_5C(k) = constant(KC_BOUNCED_TIME);
        set_state(k, STATE_THROWN_ROLLS);
        kong_animation(0x36);
        OBJ_2C(k) = OBJ_X_BEFORE(k) = OBJ_X(k); /* where the ball itself is; OBJ_X, OBJ_Y are its frame behind (probably so that a Kong can stand on it) */
        OBJ_32(k) = OBJ_Y(k) + 4;
        OBJ_Y_BEFORE(k) = OBJ_Y(k) - 4;
        OBJ_58(k) = 0;
        gravity_falling();
        normal_fall_max();
        KD_ROLL_START(d) = FrameCount;
        KD_ROLL_TIME(d) = 0;
        keep_thrown_in_picture();
    }
    end_turn_short();
}
NATIVE(0xB8BD29, state_thrown_fell, OBJ, 0) { y_is_this(); state_thrown_fell(); }

/* $B8BEE8: from a wall it rolls back: the speeds that the move has kept for it, with the sign of the new facing */
static u16 towards(u16 k, u16 speed) { return looks_left(k) != (speed >> 15) ? -speed : speed; }
static void roll_off_wall(void)
{
    u16 k = this_object();
    if (!(OBJ_CONTACT_WORD(k) & 0x0002)) return;
    OBJ_ATTR(k) ^= ATTR_FLIP_X;
    OBJ_XSPEED(k) = towards(k, W16(0x00B0));
    OBJ_XTARGET(k) = towards(k, W16(0x00AE));
}
NATIVE(0xB8BEE8, roll_off_wall, RTS, 0) { roll_off_wall(); }

/* $B8BE76: moves the ball and swaps the two places again */
static void move_ball(void)
{
    u16 k = this_object();
    OBJ_X_BEFORE(k) = OBJ_X(k);
    OBJ_Y_BEFORE(k) = OBJ_Y(k);
    OBJ_X(k) = OBJ_2C(k);
    OBJ_Y(k) = OBJ_32(k);
    roll_gravity();
    approach_goal();
    slope_push_here();
    walk_move();
    roll_off_wall();
    u16 kept = OBJ_2C(k); OBJ_2C(k) = OBJ_X(k); OBJ_X(k) = kept;
    kept = OBJ_32(k); OBJ_32(k) = OBJ_Y(k); OBJ_Y(k) = kept;
}
NATIVE(0xB8BE76, move_ball, RTS, 0) { move_ball(); }

/* $B8BE24: when all objects have run: the active Kong stands on the ball when its feet are 8 to 24 pixels above and 16 to the side */
static void stand_on_ball(void)
{
    u16 a = active_kong(), k = this_object();
    if (!(OBJ_COLLIDES(a) & 0x0004)) return;
    u16 above = OBJ_Y(k) - OBJ_Y(a);
    if (above >= 0x18 || above < 8 || !within(OBJ_X(k) - OBJ_X(a), 0x10)) return;
    W16(0x00D0) = OBJ_X(k) - 8;
    W16(0x00D4) = W16(0x00D0) + 0x10;
    W16(0x00D6) = OBJ_Y(k);
    W16(0x00D2) = OBJ_Y(k) - 0x18;
    OtherObject = a;
    cpu.x = k; cpu.y = a;
    original(0xBEC042, RTL);
    if (!cpu.n) OBJ_5C(k) = 0x1E;               /* it rolls on as long as it is stood on, and 30 frames more */
}
NATIVE(0xB8BE24, stand_on_ball, RTL, 0) { stand_on_ball(); }

/* $B8BDD7: 51: rolls like a ball */
static void state_thrown_rolls(void)
{
    u16 k = this_object();
    if (--OBJ_5C(k) == 0) OBJ_XTARGET(k) = 0;
    move_ball();
    if (!check_deadly_ground()) {
        keep_in_picture();
        run_animation();
        if (OBJ_XSPEED(k) == 0) set_state(k, STATE_THROWN_LANDED);
        else {
            keep_thrown_in_picture();
            if (below_picture() || water_zone() == WATER_UNDER) send_catch_up();
            else {
                attack_box(HURTS_THROWN);
                other_body_box();
                defer_call(0xBE24, 0xB8);
            }
        }
    }
    end_turn_short();
}
NATIVE(0xB8BDD7, state_thrown_rolls, OBJ, 0) { y_is_this(); state_thrown_rolls(); }

/* $B8BEAC: 52, 57: the active Kong on the ball or on a thing of type $2D4. OBJ_52: how far it stands from the middle between OBJ_4E and OBJ_50 */
static void state_on_ball(void)
{
    u16 k = this_object();
    if (OBJ_CONTACT_WORD(k) & 0x0010) {
        OBJ_52(k) = ((u16)(OBJ_4E(k) + OBJ_50(k)) >> 1) - OBJ_X(k);
        read_buttons(0x21);
        check_edge();
    } else {
        read_buttons(0x21);
        land();
    }
    fall_and_move();
    enter_water();
    end_turn();
}
NATIVE(0xB8BEAC, state_on_ball, OBJ, 0) { y_is_this(); state_on_ball(); }

/* $B8BF19: 53: hangs on to something and waits for the active Kong */
NATIVE(0xB8BF19, state_thrown_holds, OBJ, 0) { y_is_this(); run_animation_keep_state(); end_turn_short(); }

/* ---- leaves the level together (bit 2 of GameFlags2) ---------------------------------------------------------------- */

/* $B8BF20: 54: the active Kong flies to the partner; then it leaves as usual, after a boss with the walk script */
static void state_fly_to_leaver(void)
{
    GlideY = 0;
    GlideX = 0;
    u16 k = active_kong(), partner = other_kong();
    if (!glide(k, partner)) {
        fly_on(k, partner);
        return;
    }
    OBJ_CONTACT_WORD(k) = OBJ_CONTACT_WORD(partner);
    GameFlags2 &= ~GF2_CAN_LEAVE;
    if (LevelNumber >= 0x1D && LevelNumber < 0x25) after_boss(); else leave_through();
    new_trail(1, 2, 0, 0);
    set_state(partner, STATE_FOLLOW);
}
NATIVE(0xB8BF20, state_fly_to_leaver, OBJ, 0) { y_is_this(); state_fly_to_leaver(); }

/* $B8BF97: 55: the partner sinks to the ground */
static void state_leaver_waits(void)
{
    u16 k = this_object();
    OBJ_XSPEED(k) = 0;
    if (OBJ_Y(k) >= WaterY) OBJ_YSPEED(k) = 0x0100;
    kong_gravity();
    walk_move();
    run_animation_keep_state();
}
NATIVE(0xB8BF97, state_leaver_waits, OBJ, 0) { y_is_this(); state_leaver_waits(); }

/* $B8BFB4: 56: nothing at all */
NATIVE(0xB8BFB4, state_still, OBJ, 0) { y_is_this(); }

/* ---- in the vehicle, waiting ------------------------------------------------------------------------------------------------------- */

/* $B8BFB7: 58: the active Kong sits in the vehicle ($220), which moves it */
NATIVE(0xB8BFB7, state_in_vehicle, OBJ, 0) { y_is_this(); TrailFlags |= 2; GameFlags |= GF_NO_TRAIL; read_buttons(0x01); show_and_box(); end_turn(); }
/* $B8BFD3: 59: the partner in it */
NATIVE(0xB8BFD3, state_in_vehicle_other, OBJ, 0) { y_is_this(); run_animation(); end_turn_short(); }

/* $B8BFFC: two players: the picture stands still and the Kong blinks (16 frames seen, 16 not) until the other player presses Start */
static void blink_until_start(void)
{
    u16 k = this_object();
    GameFlags |= GF_WAIT_START;
    FrameCount--;
    FreezeTime = 2;
    u16 time = ++OBJ_64(k) & 0x1F;
    if (time == 0x10) OBJ_VISIBLE(k) = HIDDEN;
    else if (time == 0) { OBJ_VISIBLE(k) = 0; if (StartLevel != 0x2A) sound(0x062D); }
}
/* $B8BFDA: 5A: after a change */
static void state_wait_start(void)
{
    if (!read_buttons(0x25)) { blink_until_start(); return; }
    if (!enter_water()) { if (MountType != 0) fall_off(); else set_state(this_object(), STATE_AIR); }
    end_turn();
}
NATIVE(0xB8BFDA, state_wait_start, OBJ, 0) { y_is_this(); state_wait_start(); }
/* $B8C037: 5B: the state before goes on */
static void state_wait_start_2(void)
{
    if (!read_buttons(0x25)) { blink_until_start(); return; }
    set_state(this_object(), StateBeforeWait);
    end_turn();
}
NATIVE(0xB8C037, state_wait_start_2, OBJ, 0) { y_is_this(); state_wait_start_2(); }

/* $B8C04A, $B8C06E: 5C, 5D: the level or bonus level is won in the vehicle: left when the Kong is out of the picture */
static void stop_vehicle(void) { if (KongsVehicle != 0) OBJ_YSPEED(other_object(KongsVehicle)) = 0; }
static void state_vehicle_out(void)
{
    stop_vehicle();
    u16 k = this_object();
    if ((u16)(OBJ_X(k) - CameraX) >= 0x0100) { set_state(k, STATE_VEHICLE_GONE); leave_level(); }
    run_animation();
    end_turn();
}
NATIVE(0xB8C04A, state_vehicle_out, OBJ, 0) { y_is_this(); state_vehicle_out(); }
NATIVE(0xB8C06E, state_vehicle_gone, OBJ, 0) { y_is_this(); stop_vehicle(); run_animation(); end_turn(); }

/* $B8C07C: 5E: falls off the beaten swordfish */
static void state_mount_lost(void)
{
    read_buttons(0x01);
    kong_gravity();
    approach_goal();
    slope_push_here();
    move_freely();
    OBJ_CONTACT_WORD(this_object()) = 0;
    check_ground_below();
    run_animation();
    end_turn();
}
NATIVE(0xB8C07C, state_mount_lost, OBJ, 0) { y_is_this(); state_mount_lost(); }

/* $B8C09D: 5F: the partner while the active Kong is on a handle that lifts it */
NATIVE(0xB8C09D, state_handle_other, OBJ, 0) { y_is_this(); run_animation(); end_turn_short(); }

/* $B8C0A4: 60: goes up in the shaft between $18A7 and $18A9; out of it, after OBJ_5C frames, with the elephant again */
static void state_updraft(void)
{
    read_buttons(0x01);
    u16 k = this_object();
    bool inside = OBJ_X(k) >= W16(0x18A7) && OBJ_X(k) < W16(0x18A9);
    if (!inside && OBJ_MOVEMENT(k) != 0 && (--OBJ_5C(k) & 0x8000)) {
        set_state(k, STATE_RIDE_WALK);
        fall_and_move();
    } else {
        kong_gravity();
        move_on_ground();
    }
    end_turn();
}
NATIVE(0xB8C0A4, state_updraft, OBJ, 0) { y_is_this(); state_updraft(); }
