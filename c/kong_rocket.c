/* The Kongs, 6: in the rocket: state $3C. OBJ_5C of the Kong: the rocket's object, whose +$5C, +$60, +$64, +$68 are its parts and +$5E, +$62, +$66 say which
 * of the three engines burn. OBJ_MOVEMENT: step. docs/kongs.md */
#include "kong.h"

#define Fuel       W16(0x18E9)
#define FuelHigh   W16(0x18EB)
#define RocketFlags W16(0x194F)
enum { ENGINE_MAIN = 0x5E, ENGINE_LEFT = 0x62, ENGINE_RIGHT = 0x66 };
static bool burns(u16 rocket, int engine) { return W16(rocket + engine) != 0; }

/* $B8B30E: without fuel it falls faster (it always keeps 1) */
static void rocket_gravity(void)
{
    u16 d = this_data();
    KD_FALL_MAX(d) = constant(KC_ROCKET_FALL_MAX);
    u16 fuel = (u16)(FuelHigh << 8 | FuelHigh >> 8) + Fuel;
    KD_GRAVITY(d) = constant(fuel == 1 ? KC_ROCKET_GRAVITY_EMPTY : KC_ROCKET_GRAVITY);
}
NATIVE(0xB8B30E, rocket_gravity, RTS, 0) { rocket_gravity(); }

/* $B8B32D: the picture looks ahead: to the side by the speed; up or down when the speed has kept its direction (OBJ_60, since OBJ_5E) for 15 frames.
 * Result: what the original leaves in A, body_box() wants it. */
static u16 rocket_camera(void)
{
    u16 k = this_object(), speed = OBJ_XSPEED(k);
    if (speed & 0x8000) speed = -speed;
    u8 part = (u16)(speed << 4) >> 8;
    reg8(0x4202, part);
    reg8(0x4203, 0x20);
    Tmp1A = W16(0x04A8) >> 1;
    u16 ahead = (u16)(part * 0x20 << 3) & 0xFF00;
    if (ahead >= 0x3000) ahead = 0x3000;
    if (!(OBJ_XSPEED(k) & 0x8000)) ahead = -ahead;
    PushX = ahead + 0x4000 - Tmp1A;
    u16 y_speed = OBJ_YSPEED(k) + 0x0040;
    if (y_speed >= 0x0080 && ((y_speed ^ OBJ_60(k)) & 0x8000)) {
        OBJ_60(k) = y_speed & 0x8000;
        OBJ_5E(k) = FrameCount;
    }
    u16 since = OBJ_5E(k) - FrameCount;         /* negative, so nearly always more than 14: the wait does not work (bug of the original) */
    if (since < 0x000F) return since;
    if (OBJ_60(k) & 0x8000) {
        u16 push = PushY + 0x0040;
        if (!(push & 0x8000) && push >= 0x2000) push = 0x2000;
        return PushY = push;
    }
    Tmp3E = OBJ_CONTACT_WORD(k) & ON_GROUND ? 0xFFFF : 0xE800;
    u16 push = PushY - 0x0040;
    if ((push & 0x8000) && push < Tmp3E) push = Tmp3E;
    return PushY = push;
}
NATIVE(0xB8B32D, rocket_camera, RTS, A) { cpu.a = rocket_camera(); }

/* $B8B41F: the rocket and its parts are gone, the Kongs with it */
static void rocket_crash(void)
{
    Fuel = 0;
    FuelHigh = 0;
    u16 k = this_object(), rocket = other_object(OBJ_5C(k));
    CurObject = rocket;
    remove_object();
    OBJ_TYPE(rocket)++;                         /* keeps the block taken while the parts go and the explosion is made */
    remove_this(OBJ_5C(rocket));
    remove_this(OBJ_60(rocket));
    remove_this(OBJ_64(rocket));
    remove_this(OBJ_68(rocket));
    original(0xBEC030, RTL);
    OBJ_TYPE(rocket) = 0;
    CurObject = k;
    request(REQ_LOST);
}

/* $B8B3CE: moves; what the ground makes of the speed is judged by how fast it was: down slower than KC_ROCKET_LAND_MAX (1.5 pixels are left of it at most, on
 * a slope nothing), up against the ceiling not faster than KC_ROCKET_CRASH_UP (it is thrown back). Else it bursts. */
static void rocket_move(void)
{
    u16 k = this_object(), before = OBJ_YSPEED(k);
    walk_move();
    if (OBJ_YSPEED(k) == before) return;
    Tmp3E = before;
    bool falls = !(before & 0x8000);
    if (OBJ_GROUND_BELOW(k) < 0x0040) {
        if (falls) {
            if (before >= constant(KC_ROCKET_LAND_MAX)) { rocket_crash(); return; }
            if (OBJ_XPUSH(k) != 0) before = 0;
            if (before >= 0x0180) before = 0x0180;
        }
    } else if (!falls) {
        if (before < constant(KC_ROCKET_CRASH_UP)) { rocket_crash(); return; }
        before = (u16)~before >> 1;
        if (before < 0x0100) before = 0x0100;
    }
    OBJ_YSPEED(k) = before;
}
NATIVE(0xB8B3CE, rocket_move, RTS, 0) { rocket_move(); }

/* $B8B585: what the slope does to a rocket that touches the ground: a table with two words for each slope: greatest speed down it -> $1A, added each frame -> $1C.
 * Result: the carry that the original leaves */
static bool slope_of_ground(void)
{
    u16 k = this_object();
    if ((OBJ_CONTACT_WORD(k) >> 1) == 0) { Tmp1A = 0; Tmp1C = 0; return OBJ_CONTACT_WORD(k) & 1; }
    u16 slope = (OBJ_GROUND(k) & 7) << 2;
    Tmp1A = rom16(0xB8B5B5 + slope);
    Tmp1C = rom16(0xB8B5B7 + slope);
    if (OBJ_GROUND(k) & 0x8000) Tmp1A = -Tmp1A;
    return false;
}
NATIVE(0xB8B585, slope_of_ground, RTS, C) { cpu.c = slope_of_ground(); }

/* the side engines: speed to the side, with the slope, or a little less each frame. The result is the carry that the original has then: it makes the limit to
 * the left one smaller or larger, see below. */
static bool push_to_side(u16 k, u16 push, bool carry)
{
    u16 speed = OBJ_XSPEED(k);
    if ((push | Tmp1C) == 0) {
        if (speed != 0) OBJ_XSPEED(k) = speed & 0x8000 ? speed + 1 : speed - 1;
        return carry;
    }
    speed += push;
    OBJ_XSPEED(k) = speed;
    u16 way = Tmp1A - speed;                    /* to the speed that the slope gives */
    carry = Tmp1A >= speed;
    if (way == 0) return carry;
    if (way & 0x8000) {
        if (Tmp1A != 0 && !((Tmp1A | speed) & 0x8000)) return carry;
        carry = speed >= Tmp1C;
        OBJ_XSPEED(k) = speed - Tmp1C;
        if (carry) return carry;
    } else {
        if (speed & Tmp1A & 0x8000) return carry;
        carry = (u32)speed + Tmp1C >= 0x10000;
        OBJ_XSPEED(k) = speed + Tmp1C;
        if (!carry) return carry;
    }
    if (Tmp1A == 0) OBJ_XSPEED(k) = 0;          /* past 0 on level ground */
    return carry;
}

/* $B8B461: the engines: speeds and fuel: 6 a frame, 21 more for the main one, 16 for each side one. A side engine also lifts a little. */
static void rocket_thrust(void)
{
    u16 k = this_object(), rocket = other_object(OBJ_5C(k));
    if (burns(rocket, ENGINE_MAIN)) {
        u16 speed = OBJ_YSPEED(k) + constant(KC_ROCKET_MAIN);
        if ((speed & 0x8000) && speed < constant(KC_ROCKET_RISE_MAX)) speed = constant(KC_ROCKET_RISE_MAX);
        OBJ_YSPEED(k) = speed;
    } else {
        Tmp3E = constant(KC_ROCKET_PUSH_MAX);
        if (!((u16)(OBJ_YSPEED(k) - Tmp3E) & 0x8000)) {
            u16 lift = 0;
            if (burns(rocket, ENGINE_LEFT)) lift += constant(KC_ROCKET_SIDE_LIFT);
            if (burns(rocket, ENGINE_RIGHT)) lift += constant(KC_ROCKET_SIDE_LIFT);
            u16 speed = OBJ_YSPEED(k) + lift;
            OBJ_YSPEED(k) = speed >= Tmp3E ? speed : Tmp3E;
        }
    }
    u16 cost = 6 + (burns(rocket, ENGINE_MAIN) ? 0x15 : 0) + (burns(rocket, ENGINE_LEFT) ? 0x10 : 0) + (burns(rocket, ENGINE_RIGHT) ? 0x10 : 0);
    if (Fuel > cost) Fuel -= cost;
    else { W16(rocket + ENGINE_MAIN) = 0; W16(rocket + ENGINE_LEFT) = 0; W16(rocket + ENGINE_RIGHT) = 0; Fuel = 1; }
    bool carry = slope_of_ground();
    u16 push = 0;
    if (burns(rocket, ENGINE_RIGHT) && !burns(rocket, ENGINE_LEFT)) push = -constant(KC_ROCKET_SIDE_PUSH);
    if (burns(rocket, ENGINE_LEFT) && !burns(rocket, ENGINE_RIGHT)) push = constant(KC_ROCKET_SIDE_PUSH);
    Tmp3E = push;
    carry = push_to_side(k, push, carry);
    u16 most = constant(KC_ROCKET_XSPEED_MAX);
    if (OBJ_XSPEED(k) & 0x8000) {
        most = 1 - most - (carry ? 0 : 1);
        if (most >= OBJ_XSPEED(k)) OBJ_XSPEED(k) = most;
    } else if (most < OBJ_XSPEED(k)) OBJ_XSPEED(k) = most;
}
NATIVE(0xB8B461, rocket_thrust, RTS, 0) { rocket_thrust(); }

/* $BECDAD: how far something goes on with this speed and brake (probably) */
static u16 way_to_stop(u16 speed, u16 brake) { cpu.a = speed; cpu.y = brake; original(0xBEC045, RTL); return cpu.a; }

/* $B8B235: the rocket flies by itself to its place at $0210, $02C0, brakes and lands: the level's end */
static void rocket_lands_itself(void)
{
    u16 k = this_object(), rocket = other_object(OBJ_5C(k));
    if (!(OBJ_YSPEED(k) & 0x8000)) {
        rocket_left();
        rocket_right();
        u16 speed = OBJ_YSPEED(k) + 8;
        OBJ_YSPEED(k) = speed >= 0x0080 ? 0x0080 : speed;
        if (OBJ_Y(k) != 0x02C0) return;
        OBJ_XSPEED(k) = 0;
        OBJ_YSPEED(k) = 0;
        OBJ_MOVEMENT(k)++;
        OBJ_STATE(rocket) = 5;
        OBJ_6A(rocket) = 0x000F;
        Fuel = 1;
        FuelHigh = 0;
        return;
    }
    if ((u16)(way_to_stop(OBJ_YSPEED(k), 0x10) + 0x02A0) >= OBJ_Y(k)) {
        OBJ_YSPEED(k) += 0x10 + 1;              /* the carry of the comparison is added, too */
        W16(rocket + ENGINE_MAIN) = 0;
    } else rocket_main();
    u16 way = Tmp3E = 0x0210 - OBJ_X(k), speed = OBJ_XSPEED(k);
    if (way == 0 && (u16)(speed + 0x0080) < 0x0100) { OBJ_XSPEED(k) = 0; return; }
    if (speed == 0 && (way & 0x8000)) speed = OBJ_XSPEED(k) = 0xFFFF;
    Tmp40 = speed & 0x8000 ? 0x000C : -0x000C;
    if (!((speed ^ way) & 0x8000)) {            /* on the way there: faster, until it is time to brake */
        if (way & 0x8000) Tmp3E = -way;
        if (way_to_stop(speed, Tmp40) < Tmp3E) Tmp40 = -Tmp40;
    }
    speed += Tmp40;
    if (speed & 0x8000) { if (speed < 0xFF00) speed = 0xFF00; }
    else if (speed >= 0x0100) speed = 0x0100;
    OBJ_XSPEED(k) = speed;
    if (Tmp40 & 0x8000) rocket_right(); else rocket_left();
}
NATIVE(0xB8B235, rocket_lands_itself, RTS, 0) { rocket_lands_itself(); }

static void fly(void) { rocket_thrust(); rocket_gravity(); kong_gravity(); rocket_move(); }

/* $B8B115 */
static void state_rocket(void)
{
    W16(0x0474) = (W16(0x0474) & 0xBFFF) | 0xA000;
    u16 k = this_object(), rocket;
    ASSUME(OBJ_MOVEMENT(k) < 7);                /* begins with 0 and only goes on by one, below and in the rocket's own routine (probably) */
    switch (OBJ_MOVEMENT(k)) {
    case 0:                                     /* gets in */
        OBJ_FRAME(k) = rom16(0xB9B73F);
        OBJ_COLLIDES(k) = COLLIDES_KONG;
        OBJ_XTARGET(k) = 0;
        OBJ_XSPEED(k) = 0;
        OBJ_YSPEED(k) = 0x0180;
        OBJ_MOVEMENT(k)++;
        OBJ_5E(k) = FrameCount;
        OBJ_60(k) = OBJ_YSPEED(k);
        rocket_gravity();
        /* fall through */
    case 1:
        TrailFlags |= 1;
        GameFlags |= GF_NO_TRAIL;
        break;
    case 2:                                     /* takes off: no buttons until the engines have stopped */
        if (OBJ_60(k) & OBJ_YSPEED(k) & 0x8000) { RocketFlags |= 0x8000; OBJ_COLLIDES(k) = 0x00B8; }
        rocket = other_object(OBJ_5C(k));
        if (!burns(rocket, ENGINE_MAIN) && !burns(rocket, ENGINE_LEFT) && !burns(rocket, ENGINE_RIGHT)) { OBJ_MOVEMENT(k)++; RocketFlags &= ~0x8000; }
        read_buttons(0x01);
        fly();
        body_box(rocket_camera());
        break;
    case 3:                                     /* is steered */
        read_buttons(0x18);
        fly();
        body_box(rocket_camera());
        break;
    case 4:                                     /* the last part: the main engine burns by itself */
        read_buttons(0x18);
        rocket_main();
        fly();
        if (OBJ_Y(k) > 0x1880 && OBJ_X(k) <= 0x02E0) OBJ_X(k) = 0x02E0;
        body_box(rocket_camera());
        if (OBJ_Y(k) < 0x0360) OBJ_MOVEMENT(k)++;
        break;
    case 5:
        OBJ_COLLIDES(k) = 0x00B8;
        read_buttons(0x01);
        if (Fuel <= 0x0100) Fuel = 0x0100;
        rocket_lands_itself();
        rocket_move();
        body_box(rocket_camera());
        break;
    case 6:
        read_buttons(0x01);
        box_as_is();
        break;
    }
    end_turn();
}
NATIVE(0xB8B115, state_rocket, OBJ, 0) { y_is_this(); state_rocket(); }
