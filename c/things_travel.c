/* On the map: the machine's wheels fly ($1C4), a thing with one animation ($08C), the one that carries the Kongs from place to place ($094), what opens a secret ($1C8, $098, $1CC,
 * $09C, $354, $0A0, $0A4); in levels: the sight that hunts the Kong ($358) and the lightning ($1D0). $B2EA00-$B2F322. docs/things.md */
#include "things_map.h"

#define Wheels        W16(0x0603)
#define Opened        W16(0x0601)               /* low byte: what is open; high byte: what is to open now (probably) */
#define SoundLeft     W16(0x051F)
#define MapObject1C5D W16(0x1C5D)
#define MapObject1C97 W16(0x1C97)
#define SceneLine     W16(0x15EC)
#define SceneStart    W16(0x15E8)
#define SceneNow      W16(0x15E4)
#define WaterY        W16(0x050F)               /* none = $FFFF */
#define OWN_18(o)     W16((o) + 0x18)
#define OWN_1A(o)     W16((o) + 0x1A)
#define OWN_42(o)     W16((o) + 0x42)
#define OWN_4C(o)     W16((o) + 0x4C)
#define OWN_4E(o)     W16((o) + 0x4E)
#define OWN_50(o)     W16((o) + 0x50)
#define OWN_58(o)     W16((o) + 0x58)

/* ================ type $1C4: up to five wheels fly out of one place. +$5E, +$5F: how many are new and how many there were, +$5C: 0 out of the bag, else into the machine ================ */
static void make_wheel(u16 o, u16 number)       /* $B2EA4E */
{
    enum { PLACES = 0xEA95 /* 5 x way, animation */, PLACES_IN_MACHINE = 0xEAA9 };
    ASSUME(number < 5);
    W16(0x84) = number * 4;
    spawn_no_slot(0x2C0);
    u16 wheel = held(NewObject);
    OBJ_5C(wheel) = o;
    OBJ_X(wheel) = OBJ_X(o);
    OBJ_Y(wheel) = OBJ_Y(o);
    if (OBJ_5C(o) == 0) {
        OWN_58(wheel) = b2w(PLACES + number * 4);
        OBJ_5C(wheel) = 0x342 + b2w(PLACES + 2 + number * 4);
    } else {
        W16(0x84) = number * 2;
        OWN_58(wheel) = b2w(PLACES_IN_MACHINE + number * 2);
        OBJ_5C(wheel) = 0x344;
    }
}
static void all_wheels(u16 o)
{
    u8 count = W8(o + 0x5E) + W8(o + 0x5F);
    if (count) for (int n = (u8)(count - 1); n >= 0; n--) make_wheel(o, n);
    remove_object();
}
NATIVE(0xB2EA00, map_wheels_fly, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0: OBJ_5E(o) = Wheels & 0xFF00; all_wheels(o); break;
    case 1: all_wheels(o); break;
    case 2:                                     /* only the new ones */
        W16(0x5E) = OBJ_5E(o) & 0xFF;
        ASSUME(W16(0x5E) != 0);
        for (u16 n = (u8)(W8(o + 0x5F) + W8(o + 0x5E) - 1); W16(0x5E) != 0; n--, W16(0x5E)--) make_wheel(o, n);
        remove_object();
        break;
    default: ASSUME(!"a state of the table");
    }
}

/* ---- type $08C ---- */
NATIVE(0xB2EAB3, map_animated, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) { OBJ_STATE(o)++; set_animation(OBJ_5C(o)); }
    animate();
}

/* ================ type $094: flies to and fro and carries the Kongs over the water. +$4C the Kong who sits on it or 0, +$50 order on the way back. Its movement program sets the
 * states 1-4 at the ends of the way ================ */
enum { K_WALKS = 4, K_PADDLES = 7, K_CARRIED = 0x14, K_SITS = 0x15, K_WAITS = 0x16 };          /* states of a Kong: c/things_map.c */
static void sits_on(u16 o, u16 kong)            /* $B2EBD4 */
{
    OBJ_X(kong) = OBJ_X(o);
    OBJ_Y(kong) = OBJ_Y(o);
    OBJ_ORDER(kong) = OBJ_ORDER(o) + 1;
    OBJ_STATE(kong) = K_CARRIED;
    OBJ_ATTR(kong) = merge(OBJ_ATTR(kong), OBJ_ATTR(o), ATTR_FLIP_X);
    if (kong == Kong1Object) OBJ_ORDER(kong)++;
}
static void both_sit_on(u16 o)                  /* $B2EBBF */
{
    u16 one = held(ActiveKong), two = held(OtherKong);
    OBJ_VISIBLE(one) = 0;
    sits_on(o, one);
    if (GameFlags & 0x4000) OBJ_VISIBLE(two) = 0;
    sits_on(o, two);
}
static void steps_off(u16 kong) { OBJ_STATE(kong) = K_WALKS; OBJ_MOVEMENT(kong) = 9; }
static void both_step_off(u16 o)                /* $B2EBFD */
{
    KongWasX = KongWasY = 0;
    OWN_4C(o) = 0;
    take_path_(MapPlace == 3 ? 0x12 : MapPlace == 4 ? 0x13 : MapPlace == 10 ? 0x11 : 0x10);
    steps_off(held(ActiveKong));
    steps_off(held(OtherKong));
}
static bool kong_is_level(u16 o, u16 kong)      /* $B2EB71 */
{
    u16 top = OBJ_Y(kong) - 8;
    return top < OBJ_Y(o) && (u16)(top + 0x10) >= OBJ_Y(o);
}
static void carrier_lets_off(u16 o)
{
    if (OBJ_STATE(held(ActiveKong)) == K_SITS && OWN_4C(o) != 0) both_step_off(o);
}
static void carrier_takes_up(u16 o)
{
    u16 kong = held(ActiveKong), state = OBJ_STATE(kong);
    OBJ_STATE(o) = 0;
    if ((state != 0 && state != K_WAITS) || !kong_is_level(o, kong)) return;
    bool here = minus(OBJ_XSPEED(o)) ? MapPlace == 3 || MapPlace == 11 : MapPlace == 4 || MapPlace == 10;
    if (here) { OWN_4C(o) = kong; both_sit_on(o); }
}
NATIVE(0xB2EACA, map_carrier, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0: {
        u16 kong = held(ActiveKong);
        Tmp1A = OBJ_STATE(kong) == K_PADDLES && OBJ_X(kong) < 0xE0 ? 0x40 : 0;
        OBJ_ORDER(o) = (minus(OBJ_XSPEED(o)) ? OWN_50(o) : 0xC0) + Tmp1A;
        if (OWN_4C(o) != 0) both_sit_on(o);
        just_move();
        /* it has two animations, whose scripts lie one behind the other; an invented place in the script writes anywhere */
        in_scripts(o, 0x320, 0x322);
        animate_keep_state();
        break;
    }
    case 1: OBJ_STATE(o) = 0; set_animation(0x321); carrier_lets_off(o); break;
    case 2: carrier_takes_up(o); break;
    case 3: OBJ_STATE(o) = 0; OBJ_ATTR(o) ^= ATTR_FLIP_X; carrier_lets_off(o); break;
    case 4:                                     /* back to the beginning of its way */
        OBJ_MOVEMENT(o) = OBJ_STATE(o) = 0;
        OBJ_X(o) = W8(o + 0x3C);
        OBJ_Y(o) = W8(o + 0x3D);
        break;
    default: ASSUME(!"a state of the table");
    }
}

/* ================ type $1C8: one light after the other goes on for each thing that is new. +$4E: which, a bit each; +$50: the bit of this one ================ */
static void light_moves(u16 o)
{
    if (!(FrameCount & 1)) OWN_4C(o) = OWN_4C(o) + 1 == 6 ? 0 : OWN_4C(o) + 1;
    just_move();
}
static void light_goes_on(u16 o)
{
    OBJ_STATE(o) = 1;
    OWN_50(o) <<= 1;
    light_moves(o);
}
NATIVE(0xB2EC45, map_lights, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0:
        if (SoundLeft == 0) { remove_object(); return; }
        OBJ_STATE(o)++;
        OWN_4E(o) = SoundLeft;
        play_sound(0x572);                      /* fall through */
    case 1: light_moves(o); break;
    case 2: {
        bool now = OWN_4E(o) & 1;
        OWN_4E(o) >>= 1;
        if (now) {
            Opened |= OWN_50(o);
            if (OWN_4E(o) == 0) {
                MapFlags &= ~0x100;
                MapObject1C5D = 0;
                play_sound(0x500);
                remove_object();
                return;
            }
        }
        light_goes_on(o);
        break;
    }
    case 3: OWN_4E(o) = 0; light_goes_on(o); break;
    default: ASSUME(!"a state of the table");
    }
}

/* ---- type $098: is there after the variable $064E says so. Bug of the original: at the beginning it is just then removed, and what follows works on the removed object: `y` is
 * what remove_object() leaves ---- */
NATIVE(0xB2ECBA, map_shown_later, OBJ, 0)
{
    enter_state();
    u16 y = CurObject;
    bool shown = W16(0x064E) & 1;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_STATE(y)++;
        if (shown) { original(0xBB9482, RTL); y = cpu.y; }
    }
    if (!shown) return;
    if (W16(y + 0x40) != 0x31E) set_animation(0x31E);
    animate();
}

/* ---- type $1CC: waits for $8000 in MapFlags, and is gone 24 * 8 frames later ---- */
static void waits_for_flag(u16 o)
{
    bool now = MapFlags & 0x8000;
    MapFlags &= 0x7FFF;
    if (now) { OBJ_STATE(o)++; play_sound(0x662); }
}
static void no_more(void) { MapObject1C97 = 0; remove_and_clear(); }
NATIVE(0xB2ECEB, map_waits_for_flag, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 3);
    if (state == 0) {
        if (W16(0x0696) & 1) { no_more(); return; }
        OBJ_STATE(o)++;
        MapObject1C97 = o;
    }
    if (state < 2) { waits_for_flag(o); return; }
    if (FrameCount & 7) return;
    if ((u16)(OBJ_5C(o) + 1) >= 0x18) { MapFlags2 |= 8; no_more(); }
    else OBJ_5C(o)++;
}

/* ---- type $09C: 25 of the same picture at places that chance chooses once: $7EA258 ---- */
NATIVE(0xB2ED3D, map_scattered, OBJ, 0)
{
    enum { COUNT = 25, PLACES = 0xA258 };
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_STATE(o)++;
        for (int n = COUNT - 1; n >= 0; n--) {
            W16(PLACES + n * 4) = (next_random() & 0x1F) + 0x298;
            W16(PLACES + 2 + n * 4) = (next_random() & 0x0F) + 0x21F;
        }
    }
    for (int n = COUNT - 1; n >= 0; n--) draw_object_at(o, W16(PLACES + n * 4), W16(PLACES + 2 + n * 4));
    animate();
}

/* ---- type $354: a platform that swings: the Kongs stand on it at place 10, and the picture's lines bend with it ($7EA1EA-$7EA268) ---- */
static void stands_on_swing(u16 o, u16 kong)    /* $B2EDBF */
{
    if ((OBJ_STATE(kong) & 0x7FFF) > 1) return;
    OBJ_X(kong) = OBJ_X(o) + Tmp1A;
    OBJ_Y(kong) = OBJ_Y(o);
}
static void bend_lines(u16 o)                   /* $B2EDD9 */
{
    u16 away = OBJ_X(o) - OBJ_5C(o), step = 0xFFFF;
    if (minus(away)) { step = 1; away = -away; }
    Tmp1E = step;
    u16 lines = W16(0x3E) = Tmp1C = 0x20 - (u16)(away << 3);
    Tmp1A = 0;
    for (u16 at = 0x10; at < 0x90; at += 2) {
        W16(0xA1DA + at) = Tmp1A;
        if (--Tmp1C == 0) { Tmp1C = lines; Tmp1A += step; }
    }
}
NATIVE(0xB2ED93, map_swinging, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    if (MapPlace == 10) {
        Tmp1A = 0;
        u16 one = held(ActiveKong);
        if (OWN_18(one) != 0) {
            stands_on_swing(o, one);
            Tmp1A -= 4;
            stands_on_swing(o, held(OtherKong));
        }
    }
    bend_lines(o);
    just_move();
}

/* ---- types $0A0, $0A4 ---- */
NATIVE(0xB2EE22, map_opens, OBJ, 0)             /* +$5C: its bit in Opened */
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_STATE(o)++;
        if (OBJ_5C(o) & Opened) remove_object();
        return;
    }
    u16 now = swap_bytes(Opened);
    if (!(now & OBJ_5C(o))) return;
    Opened |= now;
    spawn(0x2F6);
    spawn(0x322);
    play_sound(0x60E);
    remove_object();
}
NATIVE(0xB2EE62, map_shows_for_a_time, OBJ, 0)  /* +$5C frames */
{
    enter_state();
    u16 o = CurObject;
    if (OBJ_5C(o) == 0) return;
    OBJ_VISIBLE(o) = --OBJ_5C(o) == 0 ? HIDDEN : 0;
}

/* ================ type $358: the sight that follows the Kong and shoots: level with the unseen shooter. +$5E time from shot to shot, +$60 left of it, +$62 $4000 with two Kongs, +$66
 * frames in which it does not steer (+$68 after the shot), +$6A: where it begins ================ */
#define SIGHT_COLORS 0x2F80                     /* $7E2F80: 8 colours that go round */
/* the way to the Kong is added to the wanted speed, up to a limit; near him (`near` pixels) the speed is halved */
static u16 pulled_speed(u16 speed, u16 way, u16 limit)
{
    Tmp1C = way;
    u16 v = speed + way;
    if (minus(v)) { u16 back = -v; return -(back < limit ? back : limit); }
    return v < limit ? v : limit;
}
static u16 slower_when_near(u16 v)              /* $B2EFA1 */
{
    Tmp1E = v;
    if (distance(Tmp1C, 0) < 8) Tmp1E = half(v);
    return Tmp1E;
}
static bool kong_is_safe(u16 o)                 /* $B2EFBC: at the end of the level */
{
    u16 kong = held(ActiveKong);
    if (OBJ_Y(kong) < 0x141 || OBJ_Y(kong) >= 0x35A || OBJ_X(kong) < 0x84F) return false;
    OBJ_STATE(o) = 2;
    return true;
}
static void send_shot(u16 o)                    /* $B2F065: its speed is worked out from the time that it needs */
{
    if (!spawn(0x302)) return;
    u16 shot = held(NewObject);
    OWN_4C(shot) = OWN_4C(o);
    OBJ_X(shot) = CameraX + 0x80;
    OBJ_Y(shot) = CameraY + 0xE0;
    OBJ_66(shot) = OWN_18(o);
    OBJ_62(shot) = OBJ_X(o);
    OBJ_64(shot) = OBJ_Y(o);
    W16(shot + 0x2C) = OBJ_32(shot) = 0;
    OBJ_5C(shot) = 0x1400;
    OBJ_6A(shot) = OWN_1A(o);
    OBJ_5E(shot) = hw_divide(0x1400, OWN_1A(o), 0);
    W16(shot + 0x44) = hw_divide(0x1C00, OWN_1A(o), 0);
}
static void time_to_shoot(u16 o)                /* $B2EFE8 */
{
    if (SceneStart != 0 || OBJ_60(o) == 0) {
        SceneStart = 0;
        play_sound(0x70C);
        OBJ_60(o) = OBJ_5E(o);
        SceneLine = o;
        send_shot(o);
    } else if (OBJ_60(o) == 0x60) play_sound(0x667);
}
static void sight_blinks(u16 o)                 /* $B2F013: the colours go round faster and faster */
{
    OBJ_60(o)--;
    if (!minus(OBJ_60(o))) {
        u16 left = OBJ_60(o);
        if (left == 0) return;
        if (left == 0x20) {
            left = OBJ_66(o) = OBJ_68(o);
            OBJ_XTARGET(o) = OBJ_XSPEED(o) = OBJ_YTARGET(o) = OBJ_YSPEED(o) = 0;
        }
        Tmp1A = left < 0x41 ? 0 : left < 0x71 ? 1 : 0xFFFF;
        if (FrameCount & Tmp1A) return;
    }
    Tmp1A = W16(SIGHT_COLORS + 14);
    for (int at = 12; at >= 0; at -= 2) W16(SIGHT_COLORS + 2 + at) = W16(SIGHT_COLORS + at);
    W16(SIGHT_COLORS) = Tmp1A;
}
static void sight_follows(u16 o)
{
    if (GameFlags & 0x2000) return;
    if ((GameFlags & 0x4000) != OBJ_62(o)) OBJ_60(o) = 0x100;
    OBJ_62(o) = GameFlags & 0x4000;
    u16 kong = held(ActiveKong), limit = Tmp1A = own(0);
    if (OBJ_66(o) == 0) {
        OBJ_XTARGET(o) = slower_when_near(pulled_speed(OBJ_XTARGET(o), OBJ_X(kong) - OBJ_X(o), limit));
        OBJ_YTARGET(o) = slower_when_near(pulled_speed(OBJ_YTARGET(o), OBJ_Y(kong) - 8 - OBJ_Y(o), limit));
    }
    if (OBJ_66(o) != 0) OBJ_66(o)--;
    if (!kong_is_safe(o)) { time_to_shoot(o); sight_blinks(o); }
    just_move();
}
static void sight_begins(u16 o)                 /* $B2EE80 */
{
    if (SceneLine != 0) { remove_object(); return; }        /* there is one already */
    OBJ_STATE(o)++;
    SceneLine = o;
    OBJ_62(o) = GameFlags & 0x4000;
    u16 number = W8(o + 0x1F) & 0x0E;
    OBJ_5C(o) = (number << 3) + 0x81;
    u16 colors = rom16(0xFD3201 + (u16)(W16(0x073C + number) << 1));
    for (int i = 0; i < 16; i++) W8(SIGHT_COLORS + i) = rom8(0xFD0000 | (u16)(colors + i));
    cpu.db = 0x7E;                              /* left behind by the block move */
    play_sound(0x566);
}
/* $B2EF62: the sight flies away to a fixed place. The two subtractions take the carry flag that the caller left: one pixel */
static void sight_leaves(u16 o, bool carry)
{
    u16 x = OBJ_X(o) + !carry;
    bool second = 0x7E9 >= OBJ_X(o) + !carry;
    OBJ_XTARGET(o) = 0x7E9 - x;
    OBJ_YTARGET(o) = 0x16E - OBJ_Y(o) - !second;
    if (!kong_is_safe(o)) OBJ_STATE(o)--;
    just_move();
}
NATIVE(0xB2EE75, hunting_sight, OBJ, 0)
{
    bool carry = cpu.c;
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0: sight_begins(o); break;
    case 1: sight_follows(o); break;
    case 2: sight_leaves(o, carry); break;
    case 3:                                     /* a second one that begins later in the level */
        if (SceneLine != 0) { remove_object(); break; }
        if (OBJ_X(held(ActiveKong)) < OBJ_6A(o)) break;
        OBJ_STATE(o) = 0;
        OBJ_66(o) = 1;
        sight_begins(o);
        break;
    default: ASSUME(!"a state of the table");
    }
}

/* ================ type $1D0: lightning. +$5C time to the next one, +$60 X at which it strikes, +$62 how long before the end it is shown, +$64 longest time, +$66 it has hit,
 * +$40, +$42 the part of the level in which there is any ================ */
#define BoltX       W16(0x1C35)                 /* left edge of its picture; in this level */
#define BoltY       W16(0x1C37)                 /* lower end */
#define SearchLeft(n)  W16(0x1830 + (n) * 16)
#define SearchTop(n)   W16(0x1832 + (n) * 16)
#define SearchRight(n) W16(0x1834 + (n) * 16)
#define SearchDown(n)  W16(0x1836 + (n) * 16)

static u16 kong_soon(u16 o)                     /* $B2F1E7: X to which his speed takes the sight; the carry of the halving is added */
{
    u16 quarter = half(OBJ_XSPEED(held(ActiveKong)));
    return half(quarter) + OBJ_X(o) + (quarter & 1);
}
static void aim(u16 o)                          /* $B2F1A8 */
{
    u16 x = kong_soon(o);
    if (x < OBJ_ANIMATION(o) || x >= OWN_42(o) || OBJ_5C(o) != 0 || SceneNow != 0 || (next_random() & 1)) return;
    u8 far = OBJ_X(o) >> 8;                     /* further to the right they come faster */
    u16 wait = (u16)~(far >> 1) + OBJ_64(o) + (far & 1);
    OBJ_5C(o) = wait < 0x40 ? 0x40 : wait;
    OBJ_60(o) = kong_soon(o);
    BoltX = OBJ_60(o) - 0x70;
}
static void find_bolt_end(u16 o)                /* $B2F1F8: the ground below the picture's upper edge, or the water */
{
    u16 y = Tmp1C = CameraY;
    ground_is_ready();
    for (Tmp1E = 3;;) {
        BoltY = y;
        cpu.x = o;
        cpu.a = Tmp1A = OBJ_60(o);
        original(0xB880B1, RTL);
        ASSUME(cpu.x == o);
        y = cpu.a;
        if (!cpu.c) break;
        y = BoltY;
        if (--Tmp1E == 0) break;
        y += 0x40;
        Tmp1C = y;
    }
    if (y >= WaterY) y = WaterY - 0x20;
    u32 end = y + 0x30;
    BoltY = end;
    /* not lower than the picture. The original subtracts with the carries that the sums before leave */
    s32 over = (u16)end - CameraY - !(end >> 16);
    s32 out = (u16)over - 0xF0 - (over < 0);
    if (out >= 0) BoltY -= out;
}
static bool bolt_box(u16 o)                     /* $B2F245; the result is the carry that the subtraction for the upper edge leaves */
{
    SearchLeft(0) = SearchLeft(1) = OBJ_60(o) - 0x10;
    SearchRight(0) = SearchRight(1) = OBJ_60(o) + 0x10;
    SearchTop(0) = SearchTop(1) = CameraY - 0x120;
    SearchDown(0) = SearchDown(1) = BoltY;
    W16(0x183C) = 0;
    return CameraY >= 0x120;
}
static void bolt_hits_thing(u16 o)              /* the highest one that it touches ends it */
{
    W16(0x3E) = 0x7F00;
    W16(0x40) = OtherObject;
    do {
        u16 thing = cpu.y = held(OtherObject);
        cpu.a = OBJ_Y(thing);
        if (OBJ_Y(thing) < W16(0x3E)) { W16(0x3E) = OBJ_Y(thing); W16(0x40) = thing; }
        original(0xBCE779, RTL);                /* the next one */
    } while (cpu.c);
    u32 end = W16(0x3E) + 0x30;
    BoltY = end;
    SearchDown(0) = SearchDown(1) = (u16)end - 0x60 - !(end >> 16);
    OBJ_66(o)++;
    u16 thing = held(W16(0x40));
    W16(thing + 0x3C) |= 0x810;
    u16 way = merge(OBJ_XSPEED(o), OBJ_ATTR(o), 0x4000) & 0xC000;
    cpu.a = W16(thing + 0x3E) = way + o - 0x80A;
}
static void bolt_strikes(u16 o)                 /* $B2F275 */
{
    u16 struck;
    if (OBJ_5C(o) != 0) return;
    u16 kong = held(ActiveKong);
    bool in_water = (u16)(WaterY + 0x10) == BoltY;
    if (in_water) OtherObject = kong;
    if (in_water && WaterY < OBJ_Y(kong)) struck = kong;            /* it struck the water, and he swims */
    else {
        bool carry = bolt_box(o);
        if (OBJ_66(o) != 0) cpu.a = SearchDown(0) = SearchDown(1) = BoltY - 0x60 - !carry;
        else {
            cpu.a = 0x60;
            original(0xBCE75E, RTL);            /* does it touch anything? */
            if (cpu.c) bolt_hits_thing(o);
        }
        original(0xBEC012, RTL);                /* a Kong? */
        if (!cpu.c) return;
        struck = held(cpu.y);
    }
    if ((OBJ_COLLIDES(struck) ^ 0x20) & 0x120) return;
    if (ask_kong(0x25)) AskKongBy = OtherObject;
}
static void bolt_sounds(u16 o, u16 sound)
{
    SceneLine = sound;
    play_level_sound(sound);
    play_level_sound(0x57);
    SceneNow = 0x13;
    OBJ_66(o) = 0;
}
static void bolt_waits(u16 o)
{
    u16 left = OBJ_5C(o)--;
    if (left == 1) {
        find_bolt_end(o);
        OWN_4C(o) ^= 1;
        bolt_sounds(o, OWN_4C(o) ? 0x56 : 0x55);
    } else if (left == OBJ_62(o)) {        /* a flash before it */
        BoltY = CameraY - 0x1A0;
        SceneLine = 0;
        SceneNow = 0x15;
        OBJ_66(o) = 0;
    }
}
NATIVE(0xB2F0E0, lightning, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, kong = held(ActiveKong), limit = Tmp1A = own(0), both = GameFlags & 0x4000;
    if (both != OBJ_32(o)) OBJ_5C(o) = 0xB4;
    OBJ_32(o) = both;
    u16 speed = Tmp1E = pulled_speed(OBJ_XTARGET(o), OBJ_X(kong) - OBJ_X(o), limit);
    if (distance(Tmp1C, 0) < 0x10) aim(o);
    OBJ_XTARGET(o) = speed;
    if (OBJ_5C(o) != 0) bolt_waits(o);
    if (SceneNow != 0) bolt_strikes(o);
    just_move();
}
