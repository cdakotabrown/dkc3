/* On the map: the Kongs (type $304), what one of them holds (type $038), the foam behind the vehicle (type $03C), the vehicle itself on the whole map (type $30C) and its
 * second picture (type $344). $B2C08E-$B2D52C. docs/things.md */
#include "things_map.h"

#define OWN_18(o)   W16((o) + 0x18)
#define OWN_1A(o)   W16((o) + 0x1A)
#define OWN_1C(o)   W16((o) + 0x1C)
#define OWN_34(o)   W16((o) + 0x34)
#define OWN_3C(o)   W16((o) + 0x3C)
#define OWN_3E(o)   W16((o) + 0x3E)
#define OWN_52(o)   W16((o) + 0x52)
#define OWN_54(o)   W16((o) + 0x54)
#define OWN_58(o)   W16((o) + 0x58)             /* pixels that the picture lies higher or lower, * 256 */
#define ANGLE(o)    OBJ_60(o)                   /* wanted; 1024 = a full turn, 0 = up, 256 = right */
#define SPEED(o)    OBJ_62(o)
#define LEAST(o)    OBJ_64(o)
#define STEP(o)     OBJ_66(o)
#define TURN(o)     OBJ_68(o)
#define MOST(o)     OBJ_6A(o)
#define NOW_ANGLE(o) OBJ_4E(o)

enum { K_NOTHING = 0, K_CHOOSES = 1, K_WALKS = 4, K_PADDLES = 7, K_IN_VEHICLE = 9, K_FOLLOWS = 12, K_LEAPS_IN = 17 };        /* states of a Kong */

static void set_layer(u16 o, u16 priority) { Tmp1A = priority; OBJ_ATTR(o) = (OBJ_ATTR(o) & 0xCFFF) | priority; }              /* $B2C555 */
NATIVE(0xB2C555, map_set_layer, RTS, X | Y) { ASSUME(!(cpu.y & ~0x3000)); set_layer(held(cpu.x), cpu.y); }

/* $B2D0EC: the whole map in blocks of 8 x 8 pixels, 64 in a row, from 256, 256 on: a byte for each at $7E82E8 */
u16 map_tile(u16 x, u16 y)
{
    W16(0x3E) = (u16)(x - 0x100) >> 3;
    u16 at = (((y - 0x100) & 0xFFF8) << 3) + W16(0x3E);
    return mem8(0x7E82E8 + at);
}
/* $B2D10C: the same for a smaller map (32 in a row) that begins at the object's +$52 */
static u16 area_tile(u16 x, u16 y, u16 object)
{
    W16(0x3E) = (u16)(x - OWN_52(object)) >> 3;
    u16 at = ((y & 0xFFF8) << 2) + W16(0x3E);
    return mem8(0x7E82E8 + at);
}
NATIVE(0xB2D0EC, map_tile, RTS, A | Y | Z) { cpu.a = map_tile(cpu.a, cpu.x); cpu.z = cpu.a == 0; }
NATIVE(0xB2D10C, area_tile, RTS, A | Z) { cpu.a = area_tile(cpu.a, cpu.x, held(cpu.y)); cpu.z = cpu.a == 0; }

/* $B2CA2B: the lower one of the Kongs is drawn before the other */
static void order_kongs(void)
{
    u16 one = held(ActiveKong), two = held(OtherKong);
    bool lower = !minus(OBJ_Y(one) - OBJ_Y(two));
    OBJ_ORDER(one) = (lower ? 0xE4 : 0xD8) + OBJ_4C(one);
    OBJ_ORDER(two) = (lower ? 0xD8 : 0xE4) + OBJ_4C(two);
}
NATIVE(0xB2CA2B, map_order_kongs, RTS, X | Y) { order_kongs(); cpu.x = ActiveKong; cpu.y = OtherKong; }

static void same_place(u16 from, u16 to) { OBJ_X(to) = OBJ_X(from); OBJ_Y(to) = OBJ_Y(from); }
static void set_place(u16 o) { OBJ_X(o) = BeforeX; OBJ_Y(o) = BeforeY; }                       /* $B2D1C7: back again */
NATIVE(0xB2D1C7, map_place_back, RTS, X | Y) { set_place(held(cpu.x)); }

/* $B2D1FF: speed and angle to the two speeds */
static void speeds_from_angle(void)
{
    u16 o = this_object(), along, across;
    polar(SPEED(o), ANGLE(o) & 0x3FF, &along, &across);
    OBJ_XSPEED(o) = across;
    OBJ_YSPEED(o) = -along;
}
NATIVE(0xB2D1FF, map_speeds_from_angle, RTS, Y) { speeds_from_angle(); cpu.y = CurObject; }

/* ---- places and the ways that begin at them ---- */

/* The table $B2C7BC: a word for each area: index of its first record; a record has 12 bytes: left, upper, right, lower edge, angle in which one has to go, path (negative: the
 * map is left there). A left edge of 0 ends an area. */
enum { WAYS = 0xC7BC, WAY_SIZE = 12 };
static u16 way(u16 index, int field) { return b2w(WAYS + index + field * 2); }
static u16 first_way(void) { ASSUME(MapArea <= 8); return b2w(WAYS + MapArea * 2); }
/* does the table hold a record there? */
static bool is_way(u16 index)
{
    for (int area = 0; area <= 8; area++)
        for (u16 i = b2w(WAYS + area * 2); i != 0 && way(i, 0) != 0; i += WAY_SIZE) if (i == index) return true;
    return false;
}
static bool stands_at(u16 index, u16 o)         /* $B2C70E; X is counted from the object's +$52 */
{
    u16 x = OBJ_X(o) - OWN_52(o), y = OBJ_Y(o);
    return x >= way(index, 0) && x < way(index, 2) && y >= way(index, 1) && y < way(index, 3);
}
NATIVE(0xB2C70E, map_stands_at, RTS, X | Y | C) { ASSUME(is_way(cpu.x)); cpu.c = !stands_at(cpu.x, held(cpu.y)); }
/* $B2C733: does he go in about this direction (128 to each side, 129 to one)? */
static bool goes_towards(u16 index, u16 o)
{
    Tmp1A = ANGLE(o) + 0x400;
    u16 a = way(index, 4) + 0x380;
    return a < Tmp1A && (u16)(a + 0x101) >= Tmp1A;
}
NATIVE(0xB2C733, map_goes_towards, RTS, X | Y | C) { ASSUME(is_way(cpu.x)); cpu.c = !goes_towards(cpu.x, held(cpu.y)); }

static void begin_to_leave(void) { ScreenFlags |= SCREEN_LEAVES_NOW; Fading = FADE_OUT; }     /* $B2C7AE */
/* $B2C753: takes the way; false = its path is not open */
static bool take_way(u16 index)
{
    u16 path = way(index, 5);
    if (minus(path)) { begin_to_leave(); return true; }
    if (!path_open(path)) return false;
    u16 one = held(ActiveKong);
    StateBefore = OBJ_STATE(one);
    OBJ_STATE(one) = K_WALKS;
    if (StateBefore != K_IN_VEHICLE) {
        KongWasX = OBJ_X(one);
        KongWasY = OBJ_Y(one);
        play_sound(0x500);
    }
    MapPlace = 0;
    BoatFlags &= ~0x4000;
    take_path_(path);
    if (StateBefore != K_IN_VEHICLE) {
        u16 two = held(OtherKong);
        OBJ_MOVEMENT(two) = 1;
        OBJ_STATE(two) = K_FOLLOWS;
    }
    return true;
}
NATIVE(0xB2C753, map_take_way, RTS, C) { ASSUME(is_way(cpu.x)); cpu.c = take_way(cpu.x); }

/* $B2C68B: he has come to the land in his little boat: to which place? */
static void land_there(void)
{
    u16 one = held(ActiveKong), index = first_way();
    do {
        if (stands_at(index, one) && goes_towards(index, one)) { take_way(index); return; }
        index += WAY_SIZE;
    } while (way(index, 0) != 0);
}
NATIVE(0xB2C68B, map_land_there, RTS, 0) { land_there(); }

/* $B2CDE5: the vehicle stops and its sound ends */
static u16 stop_vehicle(void)
{
    u16 o = this_object();
    ScreenSteps = 4;
    SPEED(o) = 0;
    OBJ_5C(o) = 0x500;
    OWN_18(o) &= 0x7FFF;
    return o;
}
NATIVE(0xB2CDE5, stop_vehicle, RTS, X | Y) { cpu.x = stop_vehicle(); }
static void remember_place(void)                /* $B2C6D8 */
{
    u16 o = stop_vehicle();
    StartX = OBJ_X(o);
    StartY = OBJ_Y(o);
    if (Wake != 0) OBJ_5E(held(Wake)) = StartY;
}
NATIVE(0xB2C6D8, map_remember_place, RTS, 0) { remember_place(); }

/* $B2C6B7: a button was pressed in the vehicle: is there a place? The direction does not matter */
static void get_out(void)
{
    u16 one = held(ActiveKong), index = first_way();
    do {
        if (stands_at(index, one)) { if (take_way(index)) remember_place(); return; }
        index += WAY_SIZE;
    } while (way(index, 0) != 0);
}
NATIVE(0xB2C6B7, map_get_out, RTS, 0) { get_out(); }
/* $B2C6EE: the vehicle `o` at the edge of the whole map, where another part begins */
static void leave_at_edge(u16 o)
{
    if ((ScreenFlags & SCREEN_LEAVES_NOW) || !stands_at(b2w(WAYS), o)) return;
    begin_to_leave();
    remember_place();
    StartX = 0;
    SPEED(this_object()) = 0;
}
NATIVE(0xB2C6EE, map_leave_at_edge, RTS, 0) { leave_at_edge(held(cpu.y)); }

/* ---- steering ---- */

static u16 slow_down(u16 o)                     /* $B2D50E */
{
    u16 v = SPEED(o) - STEP(o);
    if (minus(v)) { ANGLE(o) = NOW_ANGLE(o); v = 0; }
    return SPEED(o) = v;
}
static u16 size_of_turn(u16 a) { return !minus(a - 0x300) ? 0 : minus(a) ? -a : a; }           /* $B2D51D */
/* $B2D4D9: faster, or slower if he steers nearly backwards ($26 = the opposite of the wanted angle). With Y held the least speed is the limit instead of the most */
static u16 speed_up(u16 o)
{
    if (!minus(size_of_turn(ANGLE(o) - W16(0x26)) - 0xD0)) {
        u16 limit = MOST(o);
        if (!(PadHeld & PAD_Y)) {
            if (minus(LEAST(o) - SPEED(o))) { cpu.c = SPEED(o) >= STEP(o); return SPEED(o) -= STEP(o); }
            limit = LEAST(o);
        }
        W16(0x28) = limit;
        u16 v = SPEED(o) + STEP(o);
        cpu.c = v >= limit;
        if (minus(v - limit)) SPEED(o) = v;
        return v;
    }
    cpu.c = SPEED(o) >= STEP(o);
    return slow_down(o);
}
NATIVE(0xB2D50E, map_slow_down, RTS, A | X | C) { cpu.c = SPEED(held(cpu.x)) >= STEP(cpu.x); cpu.a = slow_down(held(cpu.x)); }
NATIVE(0xB2D4D9, map_speed_up, RTS, A | X | C) { cpu.a = speed_up(held(cpu.x)); }

/* the angle of the pad's direction to $24, the opposite one to $26. Up beats down, right beats left */
static void angle_of_pad(void)
{
    u16 pad = PadHeld & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);
    if (pad & PAD_UP) pad &= ~PAD_DOWN;
    if (pad & PAD_RIGHT) pad &= ~PAD_LEFT;
    W16(0x24) = b2w(0xD4C3 + swap_bytes(pad) * 2);
    W16(0x26) = (W16(0x24) + 0x200) & 0x3FF;
}
static bool pad_is_pushed(void) { return PadHeld & 0x0F00; }
static void paddle(u16 o)                       /* $B2C934: turns at once */
{
    if ((ScreenFlags & SCREEN_LEAVES_NOW) || !pad_is_pushed()) { slow_down(o); return; }
    angle_of_pad();
    if (minus(speed_up(o) - 0x40) || !minus(size_of_turn(ANGLE(o) - W16(0x26)) - 0xD0)) ANGLE(o) = W16(0x24);
}
NATIVE(0xB2C934, map_paddle, RTS, X) { paddle(held(cpu.x)); }

/* From angle `a` to $24: +1 or -1 = which way is shorter, 0 = it is there. $B2D3FE: $24 lies below $26, $B2D413: above it */
static int turn_low(u16 a)  { u16 to = W16(0x24), away = W16(0x26); return a == to ? 0 : a < to || a >= away ? 1 : -1; }
static int turn_high(u16 a) { u16 to = W16(0x24), away = W16(0x26); return a <= away ? -1 : a == to ? 0 : a > to ? -1 : 1; }
static u16 turned(u16 a, int way_round, u16 step) { return (way_round > 0 ? a + step : a - step) & 0x3FF; }

static void steer_vehicle(void)                 /* $B2D379: the wanted angle */
{
    u16 o = this_object();
    if (OBJ_6C(o) != 0) return;
    if ((!(MapFlags2 & 0x1000) && (Fading & 0xFF00)) || !pad_is_pushed()) { slow_down(o); return; }
    angle_of_pad();
    WantedAngle = W16(0x24);
    speed_up(o);
    W16(0x28) = TURN(o);
    int way_round = !pad_is_pushed() ? 0 : (PadHeld & PAD_RIGHT) || (!(PadHeld & PAD_LEFT) && (PadHeld & 0x0F00) == PAD_UP) ? turn_low(ANGLE(o)) : turn_high(ANGLE(o));
    if (way_round) ANGLE(o) = turned(ANGLE(o), way_round, W16(0x28));
}
NATIVE(0xB2D379, steer_vehicle, RTS, 0) { steer_vehicle(); }

static void place_at_angle(u16 table, u16 angle, u16 o);
static void turn_picture(void)                  /* $B2D439: how it lies in the picture follows the wanted angle */
{
    if (!pad_is_pushed()) return;
    u16 o = this_object();
    W16(0x24) = WantedAngle;
    W16(0x26) = (W16(0x24) + 0x200) & 0x3FF;
    W16(0x28) = TURN(o) << (WholeMapPart != 0);
    int way_round = WantedAngle < 0x200 ? turn_low(NOW_ANGLE(o)) : turn_high(NOW_ANGLE(o));
    if (!way_round) return;
    u16 angle = turned(NOW_ANGLE(o), way_round, W16(0x28));
    if (WholeMapPart != 3) {
        Tmp1E = angle;
        place_at_angle(0xCC42, angle, o);
        if (map_tile(Tmp1A, Tmp1C) & 0x80) {    /* its bow would be on land */
            ANGLE(o) = NOW_ANGLE(o) + 0x20;
            OBJ_4C(o) = 0x10;
            return;
        }
        angle = Tmp1E;
    }
    NOW_ANGLE(o) = angle;
}
NATIVE(0xB2D439, turn_picture, RTS, 0) { turn_picture(); }
static void turn_is_over(void)                  /* $B2D425 */
{
    if (WholeMapPart != 0) return;
    u16 o = this_object();
    if (OBJ_4C(o) != 0 && --OBJ_4C(o) == 0) ANGLE(o) = NOW_ANGLE(o);
}
NATIVE(0xB2D425, turn_is_over, RTS, 0) { turn_is_over(); }

/* ---- the Kongs on the map, type $304 ---- */

static void animate_from(u16 number, u16 o) { set_animation(number + OBJ_ANIMATION(o) - OWN_3C(o)); }          /* $B2C50E: +$3C = the first of the walking ones */
/* $B2C4E1: the angle from the picture he has */
static void angle_from_walk(void)
{
    u16 o = this_object(), step = Tmp1A = OBJ_ANIMATION(o) - OWN_3C(o);
    if (OBJ_ATTR(o) & ATTR_FLIP_X) step = 8 - step;
    ANGLE(o) = swap_bytes(step) >> 1 & 0x3FF;
    set_animation(Tmp1A + 0x313);
}
/* $B2C519: what he holds, and a splash; the result is Y: the object, but not if there was no room */
static u16 take_paddle(void)
{
    if (!spawn_no_slot(0x20A)) return cpu.y;
    u16 o = this_object(), it = held(NewObject);
    OBJ_5C(it) = o;
    W16(it + 0x06) = OBJ_CONTACT_WORD(o);
    OBJ_VISIBLE(it) = OBJ_VISIBLE(o);
    if (OBJ_VISIBLE(it) != 0xC000 && !(Fading & 0xFF00)) play_sound(0x76A);
    return o;
}
static void start_camera(void) { LevelNumber = 1; set_up_camera(); camera_normal(); }          /* $B2C547 */

/* $B2C691...: a copy of `count` bytes upwards, byte by byte: with source and target 6 bytes apart it fills all with the first six */
static void copy_up(u16 from, u16 to, u16 count) { for (; count > 0; count--) W8(to++) = W8(from++); }
static void trail_moves_on(void) { copy_up(TRAIL + TRAIL_STEP, TRAIL, 0xF5); }
static void trail_gets(u16 one) { W16(TRAIL_END) = ANGLE(one); W16(TRAIL_END + 2) = OBJ_X(one); W16(TRAIL_END + 4) = OBJ_Y(one); }

static void on_map_begins(void)                 /* $B2C25D, state 4 */
{
    u16 o = this_object();
    OBJ_32(o) = 0xC0;
    if (MapArea < 2) set_layer(o, 0x3000);
    ScreenNumber = 0;
    OBJ_XSPEED(o) = OBJ_YSPEED(o) = 0;
    set_animation(0x2ED);
    if (active(o)) PlaceLeft = PlaceRight = 0x8000;
    OBJ_STATE(o) = active(o) ? K_CHOOSES : K_NOTHING;
}
static void chooses_way(void)                   /* $B2C298, state 1 */
{
    if ((ScreenFlags & SCREEN_LEAVES_NOW) || (MapFlags & 0x6000)) return;
    order_kongs();
    u16 one = held(ActiveKong), two = held(OtherKong);
    if (OBJ_MOVEMENT(one) == 0 && OWN_18(one) != 0 && (!(GameFlags & 0x4000) || OBJ_MOVEMENT(two) == 0)) {
        cpu.x = one; cpu.y = two;
        if (PadHeld & PAD_UP)    { go_direction_(6); return; }
        if (PadHeld & PAD_DOWN)  { go_direction_(7); return; }
        if (PadHeld & PAD_LEFT)  { go_direction_(9); return; }
        if (PadHeld & PAD_RIGHT) { go_direction_(8); return; }
    }
    if (Wake != 0) OBJ_5E(held(Wake)) = two;
}
static void in_vehicle_begins(void)             /* $B2C362, state 8 */
{
    camera_normal();
    u16 o = this_object();
    set_layer(o, 0x2000);
    MapPlace = 2;
    KongWasX = KongWasY = 0;
    OBJ_VISIBLE(o) |= 0x8001;
    OBJ_MOVEMENT(o) = 0;
    OBJ_XSPEED(o) = OBJ_YSPEED(o) = 0;
    BoatFlags |= 0x4000;
    OBJ_STATE(o) = active(o) ? K_IN_VEHICLE : K_NOTHING;
    u16 number = 0x2F7;
    if (active(o)) {
        OBJ_X(o) = StartX;
        OBJ_Y(o) = StartY;
        number = 0x2EE;
        if (MapFlags2 & 0x1000) { give_palette(o, 0xF1); number = 0x300; }
    }
    set_animation(number);
}
static void leap_begins(void)                   /* $B2C417 */
{
    u16 o = this_object();
    OBJ_MOVEMENT(o) = 1;
    OBJ_STATE(o) = K_LEAPS_IN;
    OBJ_5C(o) = 0xFF70;                         /* how its speed upwards changes */
    OWN_1C(o) = 18;                             /* frames */
    animate_from(0x309, o);
}
/* $B2C45B, state 6: from now on he paddles */
static void paddling_begins(void)
{
    u16 o = this_object();
    angle_from_walk();
    if (active(o)) TrailLeft = 0xEE;
    set_layer(o, 0x2000);
    u16 speed = OBJ_32(o), state = K_PADDLES;
    if (!active(o)) {                           /* the second one goes where the first one was */
        just_move();
        W16(TRAIL) = ANGLE(held(ActiveKong));
        W16(TRAIL + 2) = OBJ_X(o);
        W16(TRAIL + 4) = OBJ_Y(o);
        copy_up(TRAIL, TRAIL + TRAIL_STEP, (TrailLeft ? TrailLeft : 0xEE) + 2);
        speed = OBJ_32(o);
        state = K_FOLLOWS;
    }
    OBJ_STATE(o) = state;
    OBJ_MOVEMENT(o) = 1;
    SPEED(o) = speed;
    TURN(o) = 0;
    MOST(o) = 0xA1;
    LEAST(o) = 0x61;
    STEP(o) = 8;
    if (take_paddle() != ActiveKong) return;
    if (MapArea == 0) start_camera();
    play_sound(0x56B);
}
static void leaps_in(void)                      /* $B2C433, state 17 */
{
    u16 o = this_object();
    OBJ_YSPEED(o) += OBJ_5C(o);
    OBJ_5C(o) += 0x19;
    if (--OWN_1C(o) != 0) return;
    OBJ_STATE(o) = 6;
    if (!(OBJ_VISIBLE(o) & 0x4000)) play_sound(0x76A);
    paddling_begins();
}
/* $B2C561, state 12: the second Kong takes the first one's places, some frames later. He is not moved by his speed */
static void follows_trail(void)
{
    u16 one = held(ActiveKong), two = held(OtherKong);
    if (OBJ_STATE(one) == K_PADDLES && SPEED(one) == 0) return;
    trail_moves_on();
    if (OBJ_STATE(one) != K_PADDLES) W16(TRAIL_END + 2) = 0;    /* the end of the trail */
    if (W16(TRAIL + 2) != 0) {
        OBJ_X(two) = W16(TRAIL + 2);
        ANGLE(two) = W16(TRAIL);
        OBJ_Y(two) = W16(TRAIL + 4);
    } else {
        OBJ_MOVEMENT(two) = 9;
        OBJ_STATE(two) = K_WALKS;
        OBJ_5C(two) += 4;
    }
}
/* $B2C5C4, state 7: the first Kong paddles; true = he is not moved once more */
static bool paddles(void)
{
    u16 o = this_object();
    paddle(o);
    order_kongs();
    speeds_from_angle();
    if (OBJ_STATE(OtherKong) != K_FOLLOWS) {
        trail_moves_on();
        o = held(ActiveKong);
        trail_gets(o);
        if (TrailLeft != 0 && (u16)(TrailLeft - 6) >= 6) TrailLeft -= 6;
    }
    trail_gets(o);
    BeforeX = OBJ_X(o);
    BeforeY = OBJ_Y(o);
    just_move();
    o = held(cpu.y);
    bool whole = MapArea == 0;
    Tmp1A = whole ? 0xD0EC : 0xD10C;            /* (the original jumps through it) */
    u16 tile = whole ? map_tile(OBJ_X(o), OBJ_Y(o)) : area_tile(OBJ_X(o), OBJ_Y(o), o);
    if (tile == 0) return true;
    if (tile == 9 && (W16(0x053B) & 4)) {       /* the way out of the area into a cave (probably) */
        if (OBJ_Y(o) != 0x230) return true;
        MapPlace = 0x15;
        if (!(ScreenFlags & SCREEN_LEAVES_NOW)) ScreenWait = 1;
        ScreenFlags |= SCREEN_LEAVES_NOW;
        return false;
    }
    set_place(this_object());
    OBJ_XSPEED(o) = OBJ_YSPEED(o) = 0;
    land_there();
    return true;
}
/* $B2C99E: with X held these buttons one after the other: then the music changes, another one for each part of the map */
static void look_for_secret(void)
{
    if (!(PadHeld & PAD_X) || PadNew == 0) return;
    u16 step = SecretStep;
    ASSUME(step < 0x40);
    if (PadNew != b2w(0xC9D2 + step)) { SecretStep = 0; return; }
    SecretStep += 2;
    if (b2w(0xC9D4 + step) == 0) play_sound(b2w(0xC9D6 + WholeMapPart * 2));
}
NATIVE(0xB2C99E, map_look_for_secret, RTS, 0) { ASSUME(WholeMapPart <= 3); look_for_secret(); }
static void sits_in_vehicle(void)               /* $B2C983, state 9 */
{
    if (WholeMapPart == 3) return;
    look_for_secret();
    if (PadNew & PAD_X) play_sound(0x767);
}
static void waits_for_vehicle(void) { u16 o = this_object(); if (--OWN_1C(o) == 0) { OBJ_MOVEMENT(o) = 9; OBJ_STATE(o) = K_WALKS; } }          /* $B2CA18, state 5 */

/* states 18-27: scenes in which one goes on or off the vehicle, probably; each lets something else begin ($300-$30A) */
static void goes_from_here(u16 path) { KongWasX = KongWasY = 0; OBJ_STATE(this_object()) = K_CHOOSES; take_path_(path); }
static void may_go_back(void)                   /* $B2C1AC, state 22 */
{
    u16 o = this_object();
    OBJ_MOVEMENT(o) = 0;
    if (!active(o)) return;
    if (MapPlace == 3) { if (PadNew & PAD_RIGHT) goes_from_here(0x13); }
    else if (MapPlace == 10 && (PadNew & PAD_LEFT)) goes_from_here(0x10);
}
static void jumps(void)                         /* $B2C1FA, state 18 */
{
    u16 o = this_object();
    OBJ_STATE(o)++;
    set_animation(0x319);
    play_sound(0x60D);
    ScreenWait = 0x80;
    if (o == OtherKong && !(GameFlags & 0x4000)) OBJ_VISIBLE(o) = HIDDEN;
}
static void lands_at(void)                      /* $B2C224, state 19: at X = +$4C the jump is over; +$4E = the path */
{
    u16 o = this_object();
    OBJ_YSPEED(o) += 0x40;
    if (minus(OBJ_XSPEED(o)) ? OBJ_X(o) >= OBJ_4C(o) : OBJ_X(o) < OBJ_4C(o)) return;
    OBJ_STATE(o) = K_WALKS;
    set_animation(0x2E9);
    if (o == OtherKong) { take_path_(OBJ_4E(o)); MapFlags &= ~0x4000; }
}
static void map_kong_state(u16 state);
/* true = the frame's move is left out */
static bool map_kong(u16 state)
{
    if (state == 7) return paddles();
    if (state == 12) { follows_trail(); return true; }
    map_kong_state(state);
    return false;
}
static void map_kong_state(u16 state)
{
    u16 o = this_object();
    switch (state) {
    case 0: case 21: break;
    case 1: chooses_way(); break;
    case 2: DmaAndHdma = 0xFC01; OBJ_STATE(o) = K_WALKS; break;                                /* $B2C32E */
    case 3:                                     /* $B2C33B */
        if (active(o)) OBJ_5E(o) += 0x20; else play_sound(0x66C);
        OBJ_STATE(o) = K_NOTHING;
        DmaAndHdma = 0xFE01;
        animate_from(0x309, o);
        break;
    case 4: on_map_begins(); break;
    case 5: waits_for_vehicle(); break;
    case 6: paddling_begins(); break;
    case 8: in_vehicle_begins(); break;
    case 9: sits_in_vehicle(); break;
    case 10: animate_from(0x309, o); OBJ_STATE(o) = 13; play_sound(0x769); break;              /* $B2C2FF */
    case 11: OWN_1C(o) = 0; OBJ_STATE(o) = K_WALKS; break;                                     /* $B2C313 */
    case 13: OWN_1C(o) += 8; OWN_34(o) += OWN_1C(o); break;                                    /* $B2C31C: sinks faster and faster (probably) */
    case 14:                                    /* $B2C3E1 */
        OBJ_STATE(o) = K_NOTHING;
        angle_from_walk();
        take_paddle();
        start_camera();
        if (active(o)) { spawn(0x26); play_sound(0x76A); }
        break;
    case 15: OBJ_5E(o) = 0x170; OBJ_5E(held(OtherKong)) = 0x180; take_way(0x1E); break;        /* $B2C403 */
    case 16: if (MapArea == 0 && (MapFlags & 4)) in_vehicle_begins(); else leap_begins(); break;       /* $B2C3D1 */
    case 17: leaps_in(); break;
    case 18: jumps(); break;
    case 19: lands_at(); break;
    case 20: OBJ_STATE(o)++; set_animation(0x31A); break;                                      /* $B2C1A1 */
    case 22: may_go_back(); break;
    case 23:                                    /* $B2C166 */
        if (active(o)) { spawn(0x306); OBJ_32(o) = NewObject; }
        OBJ_STATE(o) = K_CHOOSES;
        OBJ_ATTR(o) &= 0xCFFF;
        OBJ_5E(o) = 0x120;
        break;
    case 24:                                    /* $B2C18F */
        if (OBJ_32(o) == 0) break;
        remove_other(held(OBJ_32(o)));
        OBJ_STATE(o) = K_CHOOSES;
        OBJ_32(o) = 0;
        break;
    case 25:                                    /* $B2C0E6 */
        if (active(o)) spawn_no_slot(0x308);
        OBJ_STATE(o) = K_CHOOSES;
        OBJ_ATTR(o) &= 0xEFFF;
        set_animation(0x318);
        KongWasX = KongWasY = 0;
        OBJ_6A(held(ActiveKong)) = OBJ_6A(o);
        OBJ_MOVEMENT(ActiveKong) = 9;
        break;
    case 26:                                    /* $B2C13B */
        if (active(o)) spawn_no_slot(0x30A);
        OBJ_STATE(o) = K_CHOOSES;
        OBJ_ATTR(o) &= 0xEFFF;
        OBJ_5E(o) = 0x40;
        set_animation(0x318);
        break;
    case 27: if (active(o)) spawn_no_slot(0x300); OBJ_STATE(o) = K_CHOOSES; set_animation(0x319); break;      /* $B2C11F */
    default: ASSUME(!"a state of a Kong on the map: 0-27");
    }
}
/* $B2C08E. While it runs the bank of the numbers is $7E: the lists of the paths are there */
NATIVE(0xB2C08E, map_kong, OBJ, 0)
{
    enter_state();
    u16 state = state_index();
    W16(0x6C) = 0x7E;
    if (!(MapFlags & 0x100) && !map_kong(state)) just_move();
    animate_keep_state();
    W16(0x6C) = 0xFF;
}
#define KONG_STATE(n) enter_state(); map_kong_state(n)
NATIVE(0xB2C298, map_kong_1, RTS, 0) { KONG_STATE(1); }
NATIVE(0xB2C32E, map_kong_2, RTS, 0) { KONG_STATE(2); }
NATIVE(0xB2C33B, map_kong_3, RTS, 0) { KONG_STATE(3); }
NATIVE(0xB2C25D, map_kong_4, RTS, 0) { KONG_STATE(4); }
NATIVE(0xB2CA18, map_kong_5, RTS, 0) { KONG_STATE(5); }
NATIVE(0xB2C45B, map_kong_6, RTS, 0) { KONG_STATE(6); }
NATIVE(0xB2C362, map_kong_8, RTS, 0) { KONG_STATE(8); }
NATIVE(0xB2C983, map_kong_9, RTS, 0) { KONG_STATE(9); }
NATIVE(0xB2C2FF, map_kong_10, RTS, 0) { KONG_STATE(10); }
NATIVE(0xB2C313, map_kong_11, RTS, 0) { KONG_STATE(11); }
NATIVE(0xB2C31C, map_kong_13, RTS, 0) { KONG_STATE(13); }
NATIVE(0xB2C3E1, map_kong_14, RTS, 0) { KONG_STATE(14); }
NATIVE(0xB2C403, map_kong_15, RTS, 0) { KONG_STATE(15); }
NATIVE(0xB2C3D1, map_kong_16, RTS, 0) { KONG_STATE(16); }
NATIVE(0xB2C433, map_kong_17, RTS, 0) { KONG_STATE(17); }
NATIVE(0xB2C1FA, map_kong_18, RTS, 0) { KONG_STATE(18); }
NATIVE(0xB2C224, map_kong_19, RTS, 0) { KONG_STATE(19); }
NATIVE(0xB2C1A1, map_kong_20, RTS, 0) { KONG_STATE(20); }
NATIVE(0xB2C1AC, map_kong_22, RTS, 0) { KONG_STATE(22); }
NATIVE(0xB2C166, map_kong_23, RTS, 0) { KONG_STATE(23); }
NATIVE(0xB2C18F, map_kong_24, RTS, 0) { KONG_STATE(24); }
NATIVE(0xB2C0E6, map_kong_25, RTS, 0) { KONG_STATE(25); }
NATIVE(0xB2C13B, map_kong_26, RTS, 0) { KONG_STATE(26); }
NATIVE(0xB2C11F, map_kong_27, RTS, 0) { KONG_STATE(27); }

/* ---- type $038, $B2CAC4: what a Kong holds in the water (a paddle, probably): its place comes from a table by his picture ---- */
static void held_thing(void)
{
    u16 o = this_object(), state = OBJ_STATE(held(ActiveKong)) & 0x7FFF;
    if (state != K_PADDLES && state != K_NOTHING) { remove_object(); return; }
    u16 kong = held(OBJ_5C(o));
    OBJ_ORDER(o) = OBJ_ORDER(kong) - 1;
    OBJ_ATTR(o) = merge(OBJ_ATTR(o), OBJ_ATTR(kong), ATTR_FLIP_X);
    u16 at = (OBJ_ANIMATION(kong) - 0x313) * 2, dx = own(at);
    if (OBJ_ATTR(kong) & ATTR_FLIP_X) dx = 2 - dx;
    Tmp1A = dx + OBJ_X(kong);
    Tmp1C = own(at + 10) + OBJ_Y(kong);
    OBJ_X(o) = Tmp1A;
    OBJ_Y(o) = Tmp1C;
    animate_keep_state();
}
NATIVE(0xB2CAC4, held_thing, OBJ, 0) { enter_state(); held_thing(); }

/* ---- type $03C: the foam behind the vehicle: up to 8 dots, that the picture's program draws ---- */

/* the place `angle` away from the object, 16 directions: $B2CBD5 (table $CC42, 16 pixels: the bow) and $B2D045 ($D07A) */
static void place_at_angle(u16 table, u16 angle, u16 o)
{
    u16 at = table + ((angle & 0x3FF) >> 5 & 0xFFFE);
    Tmp1A = signed_byte(b2b(at)) + OBJ_X(o);
    Tmp1C = signed_byte(b2b(at + 1)) + OBJ_Y(o);
}
NATIVE(0xB2CBD5, map_place_of_bow, RTS, X | Y) { ASSUME(cpu.db == 0xB2); place_at_angle(0xCC42, cpu.a, held(cpu.x)); cpu.y = CurObject; }
NATIVE(0xB2D045, map_place_of_stern, RTS, X | Y) { ASSUME(cpu.db == 0xB2); place_at_angle(0xD07A, cpu.a, held(cpu.x)); cpu.y = CurObject; }

/* $B2CB78: a free dot, from the last on; Tmp20 its index, Tmp1E twice that; negative = none (bug: it goes on below the list until it finds a 0) */
static u16 free_dot(void)
{
    u16 at = 0x10;
    do at -= 2; while (mem8(0x7E0000 + DOT_LOOKS + at) != 0);
    Tmp20 = at;
    return Tmp1E = at * 2;
}
static void new_dot(u16 o)                      /* $B2CB8D */
{
    if (FrameCount & 3) return;
    u16 vehicle = held(OBJ_5C(o));
    if (SPEED(vehicle) == 0 || minus(OWN_58(vehicle) - 0xFF00)) return;
    if (minus(free_dot())) return;
    place_at_angle(0xCC42, NOW_ANGLE(vehicle), vehicle);
    if (SPEED(vehicle) < 0x101 && map_tile(Tmp1A, Tmp1C) != 0) return;
    ASSUME(Tmp20 < 0x10);
    W16(DOTS + Tmp1E) = Tmp1A;
    W16(DOTS + 2 + Tmp1E) = Tmp1C;
    W16(DOT_LOOKS + Tmp20) = 0x0514;            /* 5 frames for each of 4 pictures */
}
static void dots_go_on(void)                    /* $B2CC0A */
{
    for (int at = 14; at >= 0; at -= 2) {
        u16 look = DOT_LOOKS + at;
        if (W8(look) == 0 || W8(look + 1) == 0) continue;
        if (W8(look + 1) != 1) W8(look + 1)--;
        else if (W8(look) >= 5) W16(look) = (W8(look) - 5) | 0x0500;
    }
}
NATIVE(0xB2CB8D, map_new_dot, RTS, 0) { ASSUME(cpu.db == 0xB2 && cpu.y == CurObject); new_dot(held(cpu.y)); }
NATIVE(0xB2CC0A, map_dots_go_on, RTS, 0) { dots_go_on(); }
static void foam(void)                          /* $B2CB59 */
{
    u16 o = this_object();
    if ((MapFlags & 0x10) || OBJ_5E(o) != 0) { Wake = 0; remove_and_clear(); return; }
    new_dot(o);
    dots_go_on();
}
static void foam_begins(void)                   /* $B2CB3E */
{
    u16 o = this_object();
    Wake = o;
    OBJ_STATE(o)++;
    OBJ_60(o) = OBJ_FRAME(o);
    OBJ_FRAME(o) = 0;
    for (u16 at = 0; at < 0x30; at += 2) W16(DOTS + at) = 0;
    foam();
}
NATIVE(0xB2CB37, map_foam, OBJ, 0) { enter_state(); u16 state = state_index(); ASSUME(state < 2); if (state == 0) foam_begins(); else foam(); }

/* ---- type $30C: the vehicle on the whole map ---- */

#define JUMP(o)     OBJ_6C(o)                   /* it was thrown up: not 0 */
static void set_look(u16 o, u16 look) { OBJ_50(o) = look; OBJ_FRAME(o) = look * 5 + OBJ_5E(o); }               /* $B2CE6B */
NATIVE(0xB2CE6B, vehicle_set_look, RTS, X | Y) { set_look(held(cpu.x), cpu.a); }

/* $B2D2C6. Bug: with the vehicle lower than $1C0 the original jumps to the end of vehicle_bobs() and comes back from there to where this one was called: +$58 is written twice */
static u16 height_over_map(u16 o)
{
    u16 above = 0x1C0 - OBJ_Y(o);
    if (minus(above)) return OWN_58(o) = OBJ_ANIMATION(o);
    return (swap_bytes(above) >> 2 & 0xFF00) + OBJ_ANIMATION(o);
}
static void vehicle_bobs(void)                  /* $B2D284: up and down while it is slow */
{
    u16 o = this_object();
    if (SPEED(o) < 0x40) {
        if (FrameCount & 3) return;
        u16 step = FrameCount >> 1 & 0xF;
        if (WholeMapPart != 3) { OWN_58(o) = b2w(0xD2DF + step); return; }
        u16 height = height_over_map(o) + b2w(0xD2EF + step);
        OWN_58(o) = minus(height) ? height : 0;
    } else if (WholeMapPart == 3) OWN_58(o) = height_over_map(o);
}
NATIVE(0xB2D284, vehicle_bobs, RTS, 0) { ASSUME(cpu.db == 0xB2); vehicle_bobs(); }

static void throw_up(u16 o, u16 speed)          /* $B2D30A */
{
    BounceSpeed = speed;
    OBJ_2C(o) = JUMP(o) = WholeMapPart == 2 ? -speed : 0xFF00;
    OWN_58(o) = 0;
}
static void over_wave(u16 o) { if (JUMP(o) == 0 && SPEED(o) >= 0x130) throw_up(o, SPEED(o)); }                 /* $B2D2FF */
NATIVE(0xB2D2FF, vehicle_over_wave, RTS, A | X | Y)
{
    u16 o = held(cpu.x), jump = JUMP(o), speed = SPEED(o);
    over_wave(o);
    cpu.y = jump != 0 ? jump : speed < 0x130 ? speed : WholeMapPart;
}
static void vehicle_flies(void)                 /* $B2D326 */
{
    u16 o = this_object();
    if (JUMP(o) == 0) return;
    W8(o + 0x59) += W8(o + 0x2D);
    if (!(W8(o + 0x59) & 0x80)) {
        JUMP(o) = 0;
        if (minus(BounceSpeed - SPEED(o))) SPEED(o) = BounceSpeed;
    }
    OBJ_2C(o) += 0x60;
    SPEED(o) += 4;
}
NATIVE(0xB2D326, vehicle_flies, RTS, 0) { vehicle_flies(); }

/* $B2D127: against land: `kind` & 7 = how its border lies; it is thrown back like light by a mirror and loses half of its speed, or three quarters */
static void vehicle_bounces(u16 o, u16 kind)
{
    if (SPEED(o) < 0x30) ANGLE(o) = NOW_ANGLE(o);
    else {
        static const u16 MIRROR[4][2] = {{0x200, 0x100}, {0x400, 0x000}, {0x300, 0x180}, {0x100, 0x080}};      /* the angle is taken from the first; straight on the second */
        W16(0x24) = ANGLE(o);
        kind &= 7;
        if (kind >= 1 && kind <= 4) {
            u16 angle = (MIRROR[kind - 1][0] - ANGLE(o)) & 0x3FF, straight = MIRROR[kind - 1][1];
            if (angle == straight || angle == straight + 0x200) { ANGLE(o) -= 0x40; set_place(o); return; }
            ANGLE(o) = angle;
        }
    }
    u16 v = half(SPEED(o));
    SPEED(o) = WholeMapPart != 0 ? half(v) : v;
    OBJ_4C(o) = 0x10;
    set_place(o);
}
NATIVE(0xB2D127, vehicle_bounces, RTS, 0) { vehicle_bounces(held(cpu.x), cpu.a); }

/* $B2D09A: the motor's sound step by step: every 8 frames; ScreenSteps < 0: it starts, > 0: it stops */
static void motor_sound(u16 o)
{
    if ((FrameCount + 1) & 7) return;
    u16 steps = ScreenSteps;
    if (steps == 0) return;
    steps += minus(steps) ? 1 : -1;
    if (steps != 0) { ScreenSteps = steps; change_sound(minus(steps) ? 0xC8 : 0x32); return; }
    u16 sound = OBJ_5C(o);
    if (sound == 0) return;
    if (minus(sound)) { play_sound_2(sound & 0x7FFF); OBJ_5C(o) = 0; }
    else { OBJ_5C(o) = sound | 0x8000; set_sound_speed(1); }
}
NATIVE(0xB2D09A, motor_sound, RTS, Y) { ASSUME(cpu.y == CurObject); motor_sound(held(cpu.y)); cpu.y = CurObject; }
static void motor_speed(void)                   /* $B2D247 */
{
    u16 o = this_object();
    if (!(FrameCount & 3)) { set_sound_speed(((SPEED(o) >> 4) - 0x20 - !(SPEED(o) & 8)) & 0xFF); return; }
    if (SPEED(o) == 0 || minus(OWN_18(o)) || (ScreenFlags & SCREEN_LEAVES_NOW)) return;
    OBJ_5C(o) = OWN_18(o);
    ScreenSteps = 0xFFFC;
    OWN_18(o) |= 0x8000;
}
NATIVE(0xB2D247, motor_speed, RTS, X) { motor_speed(); cpu.x = CurObject; }

static void make_foam(void)                     /* $B2D1E4 */
{
    if (OBJ_STATE(held(ActiveKong)) != K_IN_VEHICLE || !spawn_no_slot(0x218)) return;
    OBJ_5C(held(NewObject)) = CurObject;
}
static void foam_or_not(void)                   /* $B2D219: foam while it moves, and still 32 frames afterwards */
{
    u16 o = this_object();
    if (WholeMapPart == 3) return;
    if (SPEED(o) != 0) { if (Wake == 0) make_foam(); return; }
    if (OWN_3E(o) == 0) { OWN_3E(o) = 0x20; return; }
    if (--OWN_3E(o) == 0 && Wake != 0) OBJ_5E(held(Wake)) = o;
}
NATIVE(0xB2D219, vehicle_foam_or_not, RTS, 0) { foam_or_not(); }

/* $B2CA5E, table $B2CAB0: which of the three is in front, by the direction it looks */
static void order_vehicle(void)
{
    u16 o = this_object(), at = OBJ_50(o) * 2;
    ASSUME(OBJ_50(o) <= 9);
    if ((WholeMapPart & 1) && (at == 0 || (at < 3 && WholeMapPart == 1))) at = 0x12;
    OBJ_ORDER(o) = b2b(0xCAB0 + at);
    u16 first = b2b(0xCAB1 + at);
    OBJ_ORDER(held(ActiveKong)) = first;
    OBJ_ORDER(held(OtherKong)) = first == 0xE4 ? 0xD8 : 0xE4;
}
NATIVE(0xB2CA5E, order_vehicle, RTS, 0) { ASSUME(cpu.db == 0xB2); order_vehicle(); }
static void show_direction(void)                /* $B2CE2E */
{
    cpu.db = 0xB2;
    if (OBJ_STATE(held(ActiveKong)) != K_IN_VEHICLE || PadHeld == 0) return;
    u16 o = this_object();
    if (!minus(NOW_ANGLE(o) - 0x200)) OBJ_ATTR(o) |= ATTR_FLIP_X; else OBJ_ATTR(o) &= ~ATTR_FLIP_X;
    ASSUME(NOW_ANGLE(o) < 0x400);
    set_look(o, b2w(0xCE78 + (NOW_ANGLE(o) >> 5 & 0xFFFE)));
}
NATIVE(0xB2CE2E, vehicle_show_direction, RTS, 0) { show_direction(); }

/* ---- only in part 3, where it flies over the map: all places can be reached ---- */

/* $B2CF60: over which place? They are the records of the area 0 in bank $B4 (c/map.h: 11 bytes, X, Y at +2, +4), numbers 1..14 */
static bool find_place_below(u16 o)
{
    for (Tmp1A = 1; Tmp1A < 0x15; Tmp1A++) {
        u16 at = Tmp1A * 11 + 0xD092;
        StartX = rom16(0xB40002 + at);
        if ((u16)(StartX - 0x10) >= OBJ_X(o) || (u16)(StartX + 0x10) < OBJ_X(o)) continue;
        StartY = rom16(0xB40004 + at);
        if ((u16)(StartY - 0x20) >= OBJ_Y(o) || StartY < OBJ_Y(o)) continue;
        MapPlace = Tmp1A;
        return true;
    }
    return false;
}
NATIVE(0xB2CF60, find_place_below, RTS, Y | C) { cpu.c = find_place_below(held(cpu.y)); }
static void forget_name(void)                   /* $B2CF3A */
{
    u16 one = held(ActiveKong), name = held(OWN_18(one));
    if (name != 0) { OBJ_6C(name) = 1; OWN_18(one) = 0; }
}
static void fly_and_land(void)                  /* $B2CE98 */
{
    if (WholeMapPart != 3) return;
    u16 o = this_object();
    if (!(FrameCount & 1)) {                    /* comes down to its height, half of a pixel in a frame */
        u8 height = W8(o + 0x41) - 1;
        if (!((u8)(height - 0xC0) & 0x80)) W8(o + 0x41) = height;
    }
    if (MapFlags & 0x40) {                      /* lands: then the picture gets dark */
        W8(o + 0x62) = 0;
        u8 height = W8(o + 0x41) + 1;
        if (height & 0x80) { W8(o + 0x41) = height; return; }
        if (!(ScreenFlags & SCREEN_LEAVES_NOW)) Fading = FADE_OUT;
        ScreenFlags |= SCREEN_LEAVES_NOW;
        return;
    }
    if (!find_place_below(o)) { forget_name(); return; }
    u16 one = held(ActiveKong);
    if (PadNew & (PAD_B | PAD_START)) {
        remove_other(held(OWN_18(one)));
        W16(0x0541) = 0x1D93;
        ASSUME(MapPlace < 0x18);
        find_place_(MapPlace);
        MapFlags |= 0x40;
        stop_vehicle();
        if (MapPlace == 2) StartX = 0;
    } else if (OWN_18(one) == 0) {
        OWN_1A(one) = b2b(0xCF4B + MapPlace);
        show_name_(MapPlace);
    }
}
NATIVE(0xB2CE98, fly_and_land, RTS, 0) { ASSUME(cpu.db == 0xB2); fly_and_land(); }
void leave_by_air(void)                  /* $B2CDFC */
{
    if (ScreenFlags & SCREEN_LEAVES_NOW) return;
    begin_to_leave();
    MapFlags |= 0x40;
    MapFlags2 |= 0x400;
    stop_vehicle();
    StartX = StartY = 0x148;
    MapPlace = 0x16;
}
NATIVE(0xB2CDFC, leave_by_air, RTS, 0) { if (ScreenFlags & SCREEN_LEAVES_NOW) return; leave_by_air(); }

/* ---- the vehicle's two states ---- */

static void like_vehicle(u16 o, u16 kong) { same_place(o, kong); OWN_58(kong) = OWN_58(o); }   /* $B2D1D4 */
static void vehicle_waits(void) { just_move(); if (WholeMapPart != 3) vehicle_bobs(); }  /* $B2CCCC */
static void stay_over_map(void)                 /* $B2CD81: the edges in part 3 */
{
    u16 o = this_object();
    if (OBJ_X(o) < 0x108 || OBJ_X(o) >= 0x300) OBJ_X(o) = BeforeX;
    if (OBJ_Y(o) < 0x120 || OBJ_Y(o) >= 0x2F0) OBJ_Y(o) = BeforeY;
    else if (OBJ_Y(o) < 0x130 && OBJ_X(o) < 0x120) leave_by_air();         /* the upper left corner */
}
static void stay_on_water(void)                 /* $B2CD30: what the map says about the place it has come to */
{
    u16 o = this_object(), tile = map_tile(OBJ_X(o), OBJ_Y(o));
    if (tile != 0) {
        if (tile & 0x20) over_wave(o);
        bool falls = tile == 0x79 && WholeMapPart == 2;         /* a waterfall that this vehicle can go up (probably) */
        if (falls && ANGLE(o) >= 0x180 && ANGLE(o) < 0x280) { ANGLE(o) = 0x200; throw_up(o, 0x200); }
        if (!falls || JUMP(o) == 0) {
            if (tile == 5) leave_at_edge(o);
            else if (tile & OWN_1C(o)) vehicle_bounces(o, tile);
        }
    }
    vehicle_flies();
}
static void vehicle_runs(void)                  /* $B2CCDE */
{
    u16 o = this_object();
    if (MapFlags & 0x10) return;
    motor_sound(o);
    u16 one = held(ActiveKong), two = held(OtherKong);
    if ((OBJ_STATE(one) & 0x7FFF) != K_IN_VEHICLE || OBJ_STATE(two) != K_NOTHING) { vehicle_waits(); return; }
    foam_or_not();
    order_vehicle();
    steer_vehicle();
    turn_picture();
    turn_is_over();
    if (WholeMapPart != 3 && !(ScreenFlags & SCREEN_LEAVES_NOW) && (PadNew & 0x8080)) get_out();       /* $B2D365: A or B */
    motor_speed();
    fly_and_land();
    speeds_from_angle();
    BeforeX = OBJ_X(o);
    BeforeY = OBJ_Y(o);
    just_move();
    if (WholeMapPart == 3) stay_over_map(); else stay_on_water();
    vehicle_bobs();
    like_vehicle(o, one);
    if (OBJ_MOVEMENT(two) == 0) like_vehicle(o, two);
    show_direction();
}
static void vehicle_begins(void)                /* $B2CC69 */
{
    u16 o = this_object();
    OBJ_5E(o) = OBJ_FRAME(o);
    OBJ_6C(held(ActiveKong)) = o;
    OBJ_6C(held(OtherKong)) = o;
    OBJ_STATE(o)++;
    LEAST(o) = own(0) + 1; Constants += 2;
    TURN(o) = own(0); Constants += 2;
    STEP(o) = own(0); Constants += 2;
    MOST(o) = own(0);
    set_look(o, 6);
    if (WholeMapPart == 3 && (OBJ_STATE(ActiveKong) & 0x7FFF) == K_IN_VEHICLE) {
        OBJ_ATTR(o) |= 0x3000;
        spawn(0x268);
        OBJ_5C(held(NewObject)) = CurObject;
        vehicle_runs();
    } else vehicle_waits();
}
#define PART_IS_SANE ASSUME(WholeMapPart <= 3)
NATIVE(0xB2CC62, vehicle, OBJ, 0) { enter_state(); PART_IS_SANE; u16 state = state_index(); ASSUME(state < 2); if (state == 0) vehicle_begins(); else vehicle_runs(); }
NATIVE(0xB2CCDE, vehicle_runs, OBJ, 0) { enter_state(); PART_IS_SANE; vehicle_runs(); }

/* ---- type $344: a second part of the vehicle in part 3 (what drives it, probably), and a sprite that flickers behind it ---- */

/* $B2E329: the bits for a large sprite in the second table */
void set_sprite_size(u16 oam) { W16(0x0400 + (oam >> 4 & 0x1F)) |= b2w(0xE343 + (oam & 0xC)); }
NATIVE(0xB2E329, set_sprite_size, RTS, X) { ASSUME(cpu.db == 0xB2); set_sprite_size(cpu.x); }

static void choose_layer(u16 vehicle)           /* $B2CFE9: behind a mountain in the upper left part (probably) */
{
    W16(0x3E) = OBJ_X(vehicle) < 0x1B0 && OBJ_Y(vehicle) < 0x19C ? 0x2000 : 0x3000;
    OBJ_ATTR(vehicle) = (OBJ_ATTR(vehicle) & 0xCFFF) | W16(0x3E);
}
static void draw_mark(u16 vehicle)              /* $B2D00B */
{
    W16(0x3E) = (OBJ_ATTR(vehicle) & 0x3000) | 0x7EC;
    u16 position;
    if (!place_on_screen(OBJ_X(vehicle), OBJ_Y(vehicle)) || !sprite_position(0x8078, &position)) return;
    u16 oam = OamPos;
    W16(oam) = position;
    W16(oam + 2) = W16(0x3E) + (FrameCount & 1 ? 0 : 2);
    set_sprite_size(oam);
    OamPos = oam + 4;
}
NATIVE(0xB2CFB8, vehicle_second_part, OBJ, 0)
{
    enter_state();
    u16 o = this_object(), vehicle = held(OBJ_5C(o));
    choose_layer(vehicle);
    OBJ_ATTR(o) = merge(OBJ_ATTR(o), OBJ_ATTR(vehicle), 0x3000);
    place_at_angle(0xD07A, NOW_ANGLE(vehicle), vehicle);
    OWN_58(o) = OWN_58(vehicle);
    OBJ_X(o) = Tmp1A;
    OBJ_Y(o) = Tmp1C;
    animate_keep_state();
    draw_mark(vehicle);
}

/* $B2E53B: gone at once; its block is cleared, too */
void remove_and_clear(void)
{
    remove_object();
    u16 o = this_object();
    for (int at = 0x6C; at >= 0; at -= 2) W16(o + at) = 0;
}
NATIVE(0xB2E53B, remove_and_clear, RTS, X) { remove_and_clear(); cpu.x = CurObject; }
