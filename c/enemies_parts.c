/* Small types that others make in play, mostly parts of bosses and of scenes ($B6E24D-$B6EE50). docs/enemies.md. What each is in the game is only supposed where it says so. */
#include "enemies.h"

#define BossObject   W16(0x1B6B)
#define BossMovedX   W16(0x1B83)

/* the contact that ends or hurts: struck by something, or touched by a Kong */
static bool struck_or_touched(void) { return was_struck(0x38) != NOT_STRUCK || touch_kong(0) != KONG_NOT_TOUCHED; }

/* $B6E24D: type 4D0 */
static void waits_for_animation(u16 o, u16 state)
{
    switch (state) {
    case 0: if (--OBJ_5C(o) == 0) start_animation(0x18E);
        /* fall through */
    case 1: run_animation(); return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E24D, waits_for_animation, OBJ, 0) { waits_for_animation(entered_object(), entered_state()); }

/* $B6E263: type 014: gone when it comes to the height $16D-$175 */
NATIVE(0xB6E263, falls_to_height, OBJ, 0)
{
    u16 o = entered_object();
    ASSUME(OBJ_5C(o) <= 25 && OBJ_5E(o) <= 25);             /* rates, see approach_x_target() */
    approach_x_target(OBJ_5C(o));
    approach_y_target(OBJ_5E(o));
    run_movement_program(1);
    if (OBJ_Y(o) > 0x16C && OBJ_Y(o) <= 0x175) remove_object(); else run_animation();
}

/* $B6E290: type 018: flies to a place beside another object, bounces off and falls */
static void flies_and_bounces(u16 o, u16 state, bool carry)
{
    switch (state) {
    case 0: {
        u16 goal = known_object(W16(0x1BB9)), beside = W16(0x05B5);
        if (beside != 0) { carry = beside > 0xFFF7; beside += 8; }
        OBJ_62(o) = OBJ_X(goal) + beside + carry;           /* the carry flag that the loop leaves gets in when $05B5 is 0 */
        OBJ_64(o) = OBJ_Y(goal) - 0x1E;
        OBJ_STATE(o)++;
    }   /* fall through */
    case 1:
        if (run_movement()) {
            OBJ_XSPEED(o) = negate(half(OBJ_XSPEED(o)));
            OBJ_YSPEED(o) = -0x500;
            OBJ_STATE(o)++;
        }
        break;
    case 2:
        push_y(state * 2, 0x90);                            /* a fault of the original: X is not the object, so it pushes the words $32 and $38 */
        run_movement();                                     /* and this takes no number, the 1 before it is lost */
        break;
    default: NO_SUCH_STATE;
    }
    run_animation();
}
NATIVE(0xB6E290, flies_and_bounces, OBJ, 0) { flies_and_bounces(entered_object(), entered_state(), cpu.c); }

/* $B6E2E7: type 01C: falls for +5C frames */
NATIVE(0xB6E2E7, falls_for_time, OBJ, 0)
{
    u16 o = entered_object();
    if (--OBJ_5C(o) == 0) { remove_object(); return; }
    push_y(o, 0x20);
    run_movement_program(1);
    run_animation();
}

/* $B6E301: type 4DC: flies somewhere, then +5C says what it was: 2 = ten bananas, 4 = a prize */
#define Bananas  W16(0x05D3)                                /* decimal, also in c/world_bananas.c */
static void give_ten_bananas(u16 o)                         /* $B6E31A */
{
    OBJ_STATE(o)++;
    OBJ_68(o) = 10;
    u16 sum = 0;
    int carry = 0;
    for (int d = 0; d < 16; d += 4) {                       /* decimal: $0A as a digit counts as ten */
        int t = (0x000A >> d & 15) + (Bananas >> d & 15) + carry;
        if (t > 9) t += 6;
        carry = t > 15;
        sum |= (t & 15) << d;
    }
    Bananas = sum;
    original(0xB7E4A8, RTL);                                /* the counter is shown */
}
static void flies_home(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (!run_movement()) { run_animation(); return; }
        ASSUME(OBJ_5C(o) == 2 || OBJ_5C(o) == 4);
        if (OBJ_5C(o) == 2) give_ten_bananas(o); else win_prize(0);
        return;
    case 1: original(0xBBC812, OBJ); return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E301, flies_home, OBJ, 0) { flies_home(entered_object(), entered_state()); }

/* ---- $B6E344: type 47C: comes out of a boss, goes with it, and back into it ---- */
/* $B6E3AB: throws the Kong; then nothing for 30 frames. When the request is refused it stays 10 pixels beside its place: a fault of the original */
static void swinging_arm_contact(u16 o)
{
    if (OBJ_60(o) != 0) { OBJ_60(o)--; return; }
    u16 kong = ActiveKong;
    if (!touches_object(kong)) return;
    u16 x = OBJ_X(o), up;
    OBJ_X(o) += looks_left(o) ? 10 : -10;
    bool still = touches_object(kong);
    if (!ask_kong_action(0x13)) return;
    if (still) {
        AskedXSpeed = OBJ_XSPEED(kong);
        up = OBJ_Y(kong) < OBJ_Y(o) ? -0x600 : 0x400;
    } else {
        AskedXSpeed = OBJ_STATE(o) >= 2 ? negate(OBJ_XSPEED(kong)) : looks_left(o) ? -0x500 : 0x500;
        up = -0x100;
    }
    AskedYSpeed = up;
    OBJ_X(o) = x;
    AskedValue = 0;
    OBJ_60(o) = 30;
}
NATIVE(0xB6E3AB, swinging_arm_contact, RTS, 0) { ASSUME(cpu.y == CurObject); known_object(ActiveKong); swinging_arm_contact(this_object()); }

static void swinging_arm(u16 o, u16 state)
{
    OBJ_X(o) += BossMovedX;
    OBJ_Y(o) = OBJ_Y(BossObject);
    swinging_arm_contact(o);
    switch (state) {
    case 0:                                                 /* out, until it is +5C beside the boss */
        run_movement();
        if (minus((OBJ_X(BossObject) + OBJ_5C(o) - OBJ_X(o)) ^ OBJ_XSPEED(o))) { OBJ_STATE(o)++; OBJ_XSPEED(o) = negate(OBJ_XSPEED(o)); }
        return;
    case 1: case 2:
        run_animation();
        return;
    case 3:                                                 /* back, until +5E */
        run_movement();
        if (minus((OBJ_X(BossObject) + OBJ_5E(o) - OBJ_X(o)) ^ OBJ_XSPEED(o))) remove_object();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E344, swinging_arm, OBJ, 0)
{
    known_object(BossObject); known_object(ActiveKong);
    ASSUME(OBJ_STATE(entered_object()) == entered_state());
    swinging_arm(CurObject, OBJ_STATE(CurObject));
}

/* ---- $B6E436: type 498: flies up and down until it is hit or comes to the height $1D2, then it bursts ---- */
/* $B6E494 */
static bool flapper_touches_kong(u16 o) { return OBJ_4C(o) != 0 && touch_kong(0) != KONG_NOT_TOUCHED; }
NATIVE(0xB6E494, flapper_touches_kong, RTS, X | C) { cpu.c = flapper_touches_kong(this_object()); cpu.x = CurObject; }
/* $B6E48B */
static bool flapper_is_hit(u16 o) { return was_struck(0x38) != NOT_STRUCK || flapper_touches_kong(o); }
NATIVE(0xB6E48B, flapper_is_hit, RTS, X | C) { cpu.c = flapper_is_hit(this_object()); cpu.x = CurObject; }

static void flapper_bursts(u16 o)                           /* $B6E442 */
{
    OBJ_STATE(o)++;
    OBJ_COLLIDES(o) = 0;
    becomes_burst(o);
    OBJ_ANIM_SPEED(o) = 0x80;
    flip_y(o);
}
static void flapper(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (flapper_is_hit(o)) { flapper_bursts(o); return; }
        run_movement();
        if (OBJ_Y(o) >= 0x1D2) { flapper_bursts(o); return; }
        if (!minus(OBJ_YSPEED(o) ^ OBJ_ATTR(o))) {          /* turned over: bit 15 is the same side */
            flip_y(o);
            start_animation(0x29B);
        } else if (minus(OBJ_YSPEED(o)) || OBJ_Y(o) >= 0x100) run_animation();
        return;
    case 1:
        flapper_touches_kong(o);
        run_movement();
        run_animation();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E436, flapper, OBJ, 0) { flapper(entered_object(), entered_state()); }

/* ---- $B6E4A7: type 404: somebody who looks up and down; others set its state (probably) ---- */
static void looker(u16 o, u16 state, bool carry)
{
    switch (state) {
    case 0: return;
    case 1: OBJ_STATE(o)++; start_animation(0x23E); return;
    case 2: if (random_below(0xFF, carry) < 3) start_animation(0x241); run_animation(); return;
    case 3: OBJ_STATE(o)++; start_animation(0x23F); return;
    case 4: run_animation(); return;
    case 5: OBJ_STATE(o) = 2; start_animation(0x242); return;
    case 6: OBJ_STATE(o)++; start_animation(0x240); return;
    case 7: if (random_below(0xFF, carry) < 3) start_animation(0x243); run_animation(); return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E4A7, looker, OBJ, 0) { looker(entered_object(), entered_state(), cpu.c); }

/* ---- $B6E523: type 3DC: jumps +6C times by +5C, each time half as high, and slides on ---- */
static void skipper_aims(u16 o)                             /* $B6E52F */
{
    OBJ_6A(o) = OBJ_60(o);
    OBJ_MOVEMENT(o) = 0x14;
    OBJ_62(o) = OBJ_X(o) + OBJ_5C(o);
    OBJ_64(o) = (OBJ_68(o) != 0 ? OBJ_ANIM_SPEED(o) : negate(OBJ_ANIM_SPEED(o) >> 2)) + OBJ_Y(o);
}
static void skipper_slides(u16 o)                           /* $B6E595 */
{
    approach_x_target(5);
    approach_y_target(5);
    run_movement_program(1);
    if (OBJ_ANIM_SPEED(o) != 0) {                           /* its animation gets slower, too: 3/64 less in each frame */
        Tmp1A = OBJ_ANIM_SPEED(o) >> 5;
        u16 less = (Tmp1A >> 1) + Tmp1A;
        OBJ_ANIM_SPEED(o) = less == 0 || minus(OBJ_ANIM_SPEED(o) - less) ? 0 : OBJ_ANIM_SPEED(o) - less;
    }
    run_animation();
}
static void skipper(u16 o, u16 state)
{
    switch (state) {
    case 0:
        OBJ_STATE(o)++;
        skipper_aims(o);
        /* fall through */
    case 1:
        while (run_movement()) {
            OBJ_Y(o) = OBJ_64(o);
            if (OBJ_68(o) != 0) spawn(0xDC); else spawn_no_slot(0xDE);
            if (--OBJ_6C(o) == 0) {
                OBJ_STATE(o)++;
                OBJ_YSPEED(o) = OBJ_68(o) != 0 ? OBJ_ANIM_SPEED(o) : negate(OBJ_ANIM_SPEED(o));
                skipper_slides(o);
                return;
            }
            OBJ_66(o) >>= 1;
            skipper_aims(o);
        }
        if (!minus(OBJ_YSPEED(o))) set_priority(o, 0x3000);
        run_animation();
        return;
    case 2:
        skipper_slides(o);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E523, skipper, OBJ, 0) { skipper(entered_object(), entered_state()); }

/* ---- things that are thrown at the Kongs ---- */
/* $B6E5CC: type 020 */
NATIVE(0xB6E5CC, thrown_thing, OBJ, 0)
{
    entered_object();
    if (struck_or_touched()) { remove_object(); return; }
    run_movement();
    remove_or_animate();
}
/* $B6E664 */
static void turn_back(u16 o) { OBJ_XSPEED(o) = negate(OBJ_XSPEED(o)); }
NATIVE(0xB6E664, turn_back, RTS, X) { turn_back(known_object(cpu.x)); }
/* $B6E5EC: type 024: bounces between two walls and off the ground */
static void bouncing_thing(u16 o, u16 state)
{
    switch (state) {
    case 0:
        run_movement();
        OBJ_MOVEMENT(o) = 1;
        OBJ_STATE(o)++;
        break;
    case 1:
        if (struck_or_touched()) { remove_object(); return; }
        run_movement();
        if (OBJ_X(o) <= 0x10A)      { OBJ_X(o) = 0x10B; turn_back(o); start_animation(0x1DB); }
        else if (OBJ_X(o) > 0x1F7)  { OBJ_X(o) = 0x1F7; turn_back(o); start_animation(0x1DB); }
        else if (OBJ_Y(o) > 0x255)  { OBJ_Y(o) = 0x255; OBJ_YSPEED(o) = negate(OBJ_YSPEED(o)); start_animation(0x1DA); }
        break;
    default: NO_SUCH_STATE;
    }
    remove_or_animate();
}
NATIVE(0xB6E5EC, bouncing_thing, OBJ, 0) { bouncing_thing(entered_object(), entered_state()); }

/* ---- $B6E66D: type 194: a place to stand on, without a picture ---- */
NATIVE(0xB6E686, stands_for_boss, RTL, 0) { this_object(); stand_on_fixed_box(0x1C); }
static void standing_place(u16 o, u16 state)
{
    switch (state) {
    case 0: split_place(); OBJ_STATE(o)++;
        /* fall through */
    case 1: defer_call(0xE686, THIS_BANK); return;
    case 2: return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E66D, standing_place, OBJ, 0) { standing_place(entered_object(), entered_state()); }

/* ---- $B6E68E: type 3A0: goes beside a boss and throws the Kong up, or is stood on ---- */
/* $B6E70F */
static void throw_kong_up(void) { if (ask_kong_action(0x13)) { AskedYSpeed = -0x700; AskedXSpeed = 0; AskedValue = 0; } }
NATIVE(0xB6E70F, throw_kong_up, RTS, X) { throw_kong_up(); }
static void boss_side(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (OBJ_5C(o) != 0) { OBJ_5C(o)--; break; }
        int found = touch_kong(8);
        if (found != KONG_NOT_TOUCHED) {
            OBJ_5C(o) = 10;
            if (found == KONG_BOUNCED) throw_kong_up();
        } else if (!minus(OBJ_YSPEED(ActiveKong))) {
            fixed_hit_box(0x1D);
            if (kong_contact(0x08AA) != KONG_NOT_TOUCHED) OBJ_5C(o) = 10;
        }
        break;
    case 1:
        OBJ_COLLIDES(o) = state * 2;                        /* what is in A */
        break;
    default: NO_SUCH_STATE;
    }
    OBJ_X(o) = OBJ_X(BossObject) + (looks_left(o) ? 0x30 : -0x30);
    OBJ_Y(o) = OBJ_Y(BossObject) + (W16(0x1B75) != 0 ? 0x3C : -0x38);
    run_animation();
}
NATIVE(0xB6E68E, boss_side, OBJ, 0) { ASSUME(cpu.a == cpu.x); known_object(BossObject); known_object(ActiveKong); boss_side(entered_object(), entered_state()); }

/* ---- palettes that get brighter and darker; also used by the texts ---- */
/* $B6F0C6: +66 is the number of a palette: its address in bank $FD instead, and where its colours go into +68 */
void palette_begins(u16 o)
{
    OBJ_66(o) = rom16(0xFD3201 + (u16)(OBJ_66(o) * 2));
    OBJ_68(o) = (OBJ_ATTR(o) & 0x0E00) * 8 + 0x8100;
}
NATIVE(0xB6F0C6, palette_begins, RTL, Y) { palette_begins(known_object(cpu.y)); }
/* $B6F0E3: 5 bits of a colour times the brightness, which the multiplier has already */
static u16 scaled(u16 part)
{
    reg8(0x4203, part & 0x1F);
    return ((part & 0x1F) * snes.wrmpya) >> 8 & 0x1F;
}
/* 16 colours of the palette at $FD0000 + +66, as bright as the multiplier says (0-255), to $057B, and into the queue. The original has this twice: $B6E75B and $B6EFD8 */
void queue_scaled_palette(u16 o)
{
    W16(0x47) = 0xFD00;
    W16(0x46) = OBJ_66(o);
    for (int i = 0; i < 16; i++) {
        u16 colour = rom16(0xFD0000 + (u32)OBJ_66(o) + i * 2);
        u16 red = scaled(colour), green = scaled(colour >> 5) << 5, blue = scaled(colour >> 10) << 10;
        W16(0x3C) = green | red;
        W16(0x057B + i * 2) = blue | green | red;
    }
    W16(0x3A) = 0;
    u16 at = 0x06FC + (u16)(PaletteAdded * 4);
    W16(at) = 0x057B;
    W16(at + 2) = OBJ_68(o);
    PaletteAdded = (PaletteAdded + 1) & 0x0F;
}

/* ---- $B6E725: types 20C, 4AC: a picture at one of two places, its colours as bright as $1BD9 says; or the mirror image of the object in $1BDB ---- */
/* $B6E7DB */
static void place_by_camera(u16 o) { OBJ_X(o) = CameraX < 0x150 ? OBJ_5C(o) : OBJ_5E(o); }
NATIVE(0xB6E7DB, place_by_camera, RTS, X) { place_by_camera(known_object(cpu.x)); }
/* $B6ECF1 */
static void show_frame(u16 o, u16 frame) { OBJ_FRAME(o) = frame; OBJ_FRAME_SHOWN(o) = frame; OBJ_FRAME_SENT(o) = frame; }
NATIVE(0xB6ECF1, show_frame, RTS, X) { show_frame(known_object(cpu.x), cpu.a); }

static void bright_thing(u16 o, u16 state)
{
    switch (state) {
    case 0:
        palette_begins(o);
        OBJ_STATE(o)++;
        /* fall through */
    case 1: {
        place_by_camera(o);
        Tmp1A = OBJ_ATTR(o) & ~0x4000;
        OBJ_ATTR(o) = ((0x150 - OBJ_X(o)) & 0x4000) ^ Tmp1A;
        u16 brightness = W16(0x1BD9);
        OBJ_VISIBLE(o) = brightness != 0 ? 0 : 0xC000;
        reg16(0x4202, brightness);
        ASSUME(PaletteAdded < 16);
        queue_scaled_palette(o);
        run_animation();
        return;
    }
    case 2: {
        u16 other = known_object(W16(0x1BDB));
        show_frame(o, OBJ_FRAME(other));
        place_by_camera(o);
        OBJ_ATTR(o) = OBJ_ATTR(other) | 0x8000;
        return;
    }
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E725, bright_thing, OBJ, 0) { bright_thing(entered_object(), entered_state()); }

/* ---- $B6E7EA: type 4C0: is seen after +5C frames; sways between two places with somebody else ---- */
#define SWAY_X  W16(0xA21E)                                 /* bank $7E */
#define SWAY_X2 W16(0xA21C)
/* $B6E806, $B6E81E */
static void sways(u16 o)         { OBJ_X(o) = W16(0x15E6) & 4 ? SWAY_X2 : SWAY_X; }
static void sways_against(u16 o) { OBJ_X(o) = W16(0x15E6) & 4 ? SWAY_X : SWAY_X2; }
NATIVE(0xB6E806, sways, RTS, 0)         { sways(known_object(cpu.y)); }
NATIVE(0xB6E81E, sways_against, RTS, 0) { sways_against(known_object(cpu.y)); }
static void swaying_thing(u16 o, u16 state)
{
    if (minus(--OBJ_5C(o))) OBJ_VISIBLE(o) = 0;
    switch (state) {
    case 0: sways(o); break;
    case 1: sways_against(o); break;
    default: NO_SUCH_STATE;
    }
    run_animation();
}
NATIVE(0xB6E7EA, swaying_thing, OBJ, 0) { swaying_thing(entered_object(), entered_state()); }

/* $B6E828: type 090: at the place of the object in $1B6D */
NATIVE(0xB6E828, stays_with_other, OBJ, 0) { put_at_same_place(known_object(W16(0x1B6D)), entered_object()); run_animation(); }

/* ---- $B6E838: type 474: hangs below a boss, the higher this is the closer; and $B6E932: type 480: what comes up from the ground below it ---- */
#define BossTop      W16(0x1B89)        /* of the way it goes up and down */
#define BossBottom   W16(0x1B8B)
#define BossNear     W16(0x1C05)        /* 0 at the top, 30 at the bottom */
#define BossHanger   W16(0x1B7B)
enum { TALL_ROOM = 0x20 };              /* the level in which both have more room */
static bool boss_is_low(u16 boss, u16 y) { return OBJ_Y(boss) > y; }
static u16 low_from(void) { return LevelNumber == TALL_ROOM ? 0x205 : 0x17E; }

/* $B6E9A7 */
static void hurts_kong(void) { touch_kong(0); }
NATIVE(0xB6E9A7, hurts_kong, RTS, X) { this_object(); hurts_kong(); cpu.x = CurObject; }

static u16 how_near(u16 boss)
{
    u16 room = BossBottom - BossTop, way = OBJ_Y(boss) - BossTop;
    Tmp1A = room;
    if (minus(way)) return 0;
    u16 part = hw_divide(swap_bytes(way), room, 0);
    if (part >= 0xFF) return 30;
    reg16(0x4202, 0x1E00 | part);
    return part * 30 >> 8;
}
static void boss_hanger(u16 o, u16 state)
{
    u16 boss = BossObject;
    switch (state) {
    case 0: {
        OBJ_X(o) = OBJ_X(boss);
        u16 near = BossNear = how_near(boss);
        OBJ_Y(o) = near + OBJ_Y(boss) + 0x3A;
        if (near >= 10) hurts_kong();
        if (near >= 0x11 && boss_is_low(boss, low_from()) && W16(0x1BAB) == 0) {
            spawn(0x188); W16(0x1BAB) = NewObject;
            spawn(0x18A); W16(0x1BAD) = NewObject;
        }
        break;
    }
    case 1: {
        u32 y = OBJ_Y(boss) + 0x3A;
        OBJ_X(o) = OBJ_X(boss);
        OBJ_Y(o) = (u16)y + 0x1E + (y >> 16);
        break;
    }
    case 2: {
        u16 other = known_object(W16(0x1B6F));
        OBJ_X(o) = OBJ_X(other);
        OBJ_Y(o) = OBJ_Y(other) + 0x24;
        break;
    }
    case 3:                                                 /* flies back up into it */
        cpu.y = o;
        original(0xB58045, RTL);                            /* goes with it */
        OBJ_YSPEED(o) -= 0x2D;
        run_movement();
        if (OBJ_Y(o) < OBJ_Y(boss)) { BossHanger = 0; remove_object(); return; }
        break;
    default: NO_SUCH_STATE;
    }
    run_animation();
}
NATIVE(0xB6E838, boss_hanger, OBJ, 0) { known_object(BossObject); boss_hanger(entered_object(), entered_state()); }

static void boss_dust(u16 o, u16 state)
{
    u16 boss = BossObject;
    switch (state) {
    case 0:
        OBJ_Y(o) = LevelNumber == TALL_ROOM ? 0x259 : 0x1D2;
        OBJ_X(o) = OBJ_X(boss);
        hurts_kong();
        OBJ_VISIBLE(o) = 0;
        if (OBJ_STATE(known_object(BossHanger)) != 3 && boss_is_low(boss, low_from()) && BossNear >= 0x11) { run_animation(); return; }
        OBJ_XSPEED(o) = OBJ_XSPEED(boss);                   /* the boss has gone up: it blows away */
        OBJ_STATE(o)++;
        start_animation(0x298);
        return;
    case 1:
        hurts_kong();
        approach_x_target(4);
        run_movement_program(2);
        run_animation();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E932, boss_dust, OBJ, 0) { known_object(BossObject); if (entered_state() == 0) known_object(BossHanger); boss_dust(entered_object(), entered_state()); }

/* ---- $B6E9B3: type 4B0: goes down, up, waits, and lifts the boss (probably); $B6EA44: type 11C ---- */
/* $B6EA5B: moves; true = it is where +5C says */
static bool comes_to_height(u16 o) { run_movement(); return !minus((OBJ_Y(o) - OBJ_5C(o)) ^ OBJ_YSPEED(o)); }
NATIVE(0xB6EA5B, comes_to_height, RTS, X | N) { cpu.n = !comes_to_height(this_object()); cpu.x = CurObject; }

static void boss_lifter(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (comes_to_height(o)) { OBJ_STATE(o)++; OBJ_5C(o) = 0x16A; OBJ_YSPEED(o) = -0x180; play_level_sound(0x3D); }
        return;
    case 1:
        if (comes_to_height(o)) { OBJ_STATE(o)++; OBJ_5C(o) = 0x170; OBJ_YSPEED(o) = 0x180; }
        return;
    case 2:
        if (comes_to_height(o)) { OBJ_5E(o) = 0x32; OBJ_STATE(o)++; }
        return;
    case 3:
        if (--OBJ_5E(o) != 0) return;
        OBJ_STATE(o)++;
        OBJ_YSPEED(o) = -0x100;
        OBJ_YSPEED(BossObject) = -0x100;
        OBJ_MOVEMENT(BossObject) = 3;
        OBJ_5C(o) = 0x90;
        OBJ_5E(o) = 0x78;
        play_sound(0x66E);
        return;
    case 4:
        if (!comes_to_height(o) || !minus(--OBJ_5E(o))) return;
        OBJ_STATE(BossObject) = 0x1E;
        remove_object();
        return;
    case 5:
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6E9B3, boss_lifter, OBJ, 0) { known_object(BossObject); boss_lifter(entered_object(), entered_state()); }

static void leaves_to_height(u16 o, u16 state)
{
    switch (state) {
    case 0: if (minus(--OBJ_5E(o)) && comes_to_height(o)) remove_object(); return;
    case 1: return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6EA44, leaves_to_height, OBJ, 0) { leaves_to_height(entered_object(), entered_state()); }

/* ---- $B6EA67: type 4A4: held by the object in $1BBD, where its picture has the hand (probably) ---- */
#define Holder  W16(0x1BBD)
/* $B6EAF1: the same colours and side as the holder, its own tiles */
static void like_holder(u16 o)
{
    Tmp1A = OBJ_ATTR(o) & 0x1F;
    OBJ_ATTR(o) = (OBJ_ATTR(Holder) & 0xFE00) | Tmp1A;
}
NATIVE(0xB6EAF1, like_holder, RTS, X | Y | C) { ASSUME(cpu.y == CurObject); known_object(Holder); like_holder(this_object()); cpu.x = CurObject; }

/* $B6EB22: `places`: two signed bytes for each of 12 pictures; pictures are 5 apart */
static void into_hand(u16 o, u16 first_picture, u16 places)
{
    u16 holder = Holder;
    Tmp1A = places;
    u16 picture = hw_divide(OBJ_FRAME(holder) - first_picture, 5, 0);
    u16 at = places + (picture < 12 ? picture : 11) * 2;
    u16 x = sign_extend(b6w(at));
    if (looks_left(holder)) x = negate(x);
    x += OBJ_X(holder);
    OBJ_Y(o) = sign_extend(b6w(at + 1)) + OBJ_Y(holder);
    OBJ_X(o) = x;
    OBJ_58(o) = OBJ_58(holder);
}
/* $B6EB08, $B6EB16 */
static void into_hand_low(u16 o)  { into_hand(o, 0x38C7, 0xEB87); }
static void into_hand_high(u16 o) { into_hand(o, 0x8005, 0xEB6F); }
NATIVE(0xB6EB08, into_hand_low, RTS, Y)  { known_object(Holder); into_hand_low(this_object()); cpu.y = CurObject; }
NATIVE(0xB6EB16, into_hand_high, RTS, Y) { known_object(Holder); into_hand_high(this_object()); cpu.y = CurObject; }

static void hand_held_thing(u16 o, u16 state)
{
    switch (state) {
    case 0:
        return;
    case 1:                                                 /* slides in */
        like_holder(o);
        into_hand_high(o);
        if (--OBJ_5C(o) == 0) OBJ_STATE(o)++;
        OBJ_Y(o) += OBJ_5C(o) >> 1;
        return;
    case 2:
        like_holder(o);
        if (W16(0x1B75) != 0) {
            touch_kong(0);
            u16 target = other_object(W16(0x1BB1));
            if (target != 0 && OBJ_COLLIDES(target) != 0 && touches_object(target)) {
                OBJ_MESSAGE(target) = 0x0800;
                OBJ_COLLIDES(o) = 0;
                if (LevelNumber == 0x24) OBJ_MESSAGE(Holder) = 0x10;
            }
        }
        into_hand_high(o);
        run_animation();
        return;
    case 3:
        like_holder(o);
        if (OBJ_ANIM_SPEED(o) >= 0xD0) { OBJ_STATE(o)--; OBJ_STATE(Holder) = 6; }
        run_animation();
        return;
    case 4:
        like_holder(o);
        into_hand_low(o);
        run_animation();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6EA67, hand_held_thing, OBJ, 0) { if (entered_state() != 0) known_object(Holder); hand_held_thing(entered_object(), entered_state()); }

/* ---- $B6EB9F: type 4B4: falls, bounces once with half of its speed ---- */
NATIVE(0xB6EB9F, bounces_once, OBJ, 0)
{
    u16 o = entered_object();
    if (OBJ_60(o) != 0) touch_kong(0);
    if (OBJ_Y(o) >= 0x210) { remove_object(); return; }
    if (run_movement()) {
        OBJ_ORDER(o) = 0xF8;
        OBJ_YSPEED(o) = negate(OBJ_YSPEED(o) >> 1);
        spawn(0x1C4);
        play_sound(0x667);
    }
    run_animation();
}

/* ---- $B6EBDE: types 208, 4A8: a button that sinks when it is hit, and comes back (probably). +64 its height, +62 how far it is down (0-255), +66 how deep that is ---- */
/* $B6ED1F, $B6ED32: +62 with +60; back with +2E, every ($100 / +6A)th frame */
static void button_sinks(u16 o)
{
    u16 down = OBJ_60(o) + OBJ_62(o);
    OBJ_62(o) = down < 0xFF ? down : 0xFF;
}
static void button_rises(u16 o)
{
    OBJ_6C(o) = (OBJ_6C(o) & 0xFF) + OBJ_6A(o);
    if (OBJ_6C(o) < 0x100) return;
    u16 down = OBJ_62(o) - OBJ_YSPEED(o);
    OBJ_62(o) = minus(down) ? 0 : down;
}
NATIVE(0xB6ED1F, button_sinks, RTS, X) { button_sinks(known_object(cpu.x)); }
NATIVE(0xB6ED32, button_rises, RTS, X) { button_rises(known_object(cpu.x)); }
/* $B6ECF8 */
static void button_works(u16 o) { if (OBJ_5E(o) != 0) button_rises(o); else button_sinks(o); }
NATIVE(0xB6ECF8, button_works, RTS, X) { button_works(known_object(cpu.x)); }
/* $B6ED04 */
static void button_height(u16 o) { OBJ_32(o) = (hw_multiply(OBJ_66(o), OBJ_62(o)) >> 8) + OBJ_64(o); }
NATIVE(0xB6ED04, button_height, RTS, X) { button_height(known_object(cpu.x)); }

static bool button_hit(void) { original(0xB69301, RTS); return !cpu.z; }        /* in c/enemies_wheels.c */
static void show_same_frame(u16 variable, u16 frame) { if (W16(variable) != 0) OBJ_FRAME(known_object(W16(variable))) = frame; }

static void sinking_button(u16 o, u16 state)
{
#define BUTTON_Y(o)  OBJ_32(o)
    switch (state) {
    case 3:                                                 /* is there anew */
        OBJ_2C(o) = OBJ_X(o);
        OBJ_64(o) = OBJ_Y(o);
        OBJ_6C(o) = 0;
        OBJ_62(o) = 0;
        BUTTON_Y(o) = OBJ_Y(o);
        OBJ_STATE(o) = 0;
        /* fall through */
    case 0:
        OBJ_Y(o) = BUTTON_Y(o);
        button_works(o);
        button_height(o);
        if (!button_hit()) { hand_box_to_kong(2); return; }
        OBJ_STATE(o)++;
        if (OBJ_5E(o) != 0) {
            spawn(0x18C);
            W16(0x1BB1) = NewObject;
            OBJ_5E(o) = 0;
            OBJ_AWAY_TIME(NewObject) = 0xFFFF;
            OBJ_X(NewObject) += OBJ_GROUND_Y(o);
        }
        return;
    case 1:
        OBJ_Y(o) = BUTTON_Y(o);
        if (!button_hit()) { OBJ_5C(o) = 30; OBJ_STATE(o)++; return; }
        button_works(o);
        button_height(o);
        return;
    case 2:
        OBJ_Y(o) = BUTTON_Y(o);
        if (--OBJ_5C(o) == 0) OBJ_STATE(o) = 0;
        button_works(o);
        button_height(o);
        return;
    case 4:                                                 /* comes down to +1A */
        if (OBJ_Y(o) < OBJ_GROUND_BELOW(o)) OBJ_Y(o) += 2; else OBJ_STATE(o) = 3;
        return;
    case 5: {
        if (button_hit()) ask_kong_action(0x0D);
        if (OBJ_68(o) == 0) return;
        if (OBJ_ANIMATION(o) != 0x2A8) start_animation(0x2A8);
        run_animation();
        u16 frame = OBJ_FRAME(o);
        show_same_frame(0x1BC3, frame);
        show_same_frame(0x1BC5, frame);
        show_same_frame(0x1BD1, frame);
        show_same_frame(0x1BD3, frame);
        return;
    }
    case 6:                                                 /* goes up and away */
        if (OBJ_Y(o) >= 0x100) { OBJ_Y(o) -= 2; return; }
        if (o == W16(0x1BC3)) W16(0x1BC3) = 0;
        else if (o == W16(0x1BC5)) W16(0x1BC5) = 0;
        remove_object();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6EBDE, sinking_button, OBJ, 0) { sinking_button(entered_object(), entered_state()); }

/* ---- $B6ED4E: type 0C4: a wide platform that goes sideways between two places and gives way under what stands on it; compare wide_platform() in c/enemies_movers.c ---- */
/* $B6EDFE */
static void drifting_platform_begins(u16 o) { split_place(); OBJ_6A(o) = 0; OBJ_6C(o) = 0; OBJ_STATE(o)++; }
NATIVE(0xB6EDFE, drifting_platform_begins, RTS, X) { drifting_platform_begins(this_object()); cpu.x = CurObject; }

static void drifting_platform_moves(u16 o)                  /* $B6ED7F */
{
    move_hidden_place();
    platform_gives_way(o);
    if (OBJ_X(o) < 0x2D8) set_priority(o, 0x3000);
    if (OBJ_XTARGET(o) == 0 && magnitude(OBJ_XSPEED(o)) < 0x60) OBJ_XSPEED(o) = 0;
    defer_call(0xEE09, THIS_BANK);
}
static void drifting_platform_goes(u16 o)                   /* $B6ED71: until +5C */
{
    if (!minus((OBJ_X(o) - OBJ_5C(o)) ^ OBJ_XTARGET(o))) { OBJ_XTARGET(o) = 0; OBJ_STATE(o)++; }
    drifting_platform_moves(o);
}
static void drifting_platform_to(u16 o, u16 x, u16 speed)   /* $B6EDE5 */
{
    OBJ_5C(o) = x;
    OBJ_XTARGET(o) = speed;
    drifting_platform_begins(o);
    OBJ_STATE(o) = 1;
    drifting_platform_goes(o);
}
static void drifting_platform(u16 o, u16 state)
{
    switch (state) {
    case 0:
        drifting_platform_begins(o);
        OBJ_5C(o) = 0x2D3;
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = -0x180;
        /* fall through */
    case 1:
        drifting_platform_goes(o);
        return;
    case 2:
        drifting_platform_moves(o);
        return;
    case 3:
        OBJ_XTARGET(o) = -0x200;
        OBJ_5C(o) = 0x170;
        OBJ_STATE(o) -= 2;
        drifting_platform_moves(o);
        return;
    case 4:
        drifting_platform_begins(o);
        /* fall through */
    case 5:                                                 /* to and fro between +5E and +60 */
        if (minus(((minus(OBJ_XTARGET(o)) ? OBJ_5E(o) : OBJ_60(o)) - OBJ_X(o)) ^ OBJ_XTARGET(o))) OBJ_XTARGET(o) = negate(OBJ_XTARGET(o));
        drifting_platform_moves(o);
        return;
    case 6: drifting_platform_to(o, 0x148, -0x180); return;
    case 7: drifting_platform_to(o, 0x2B7, 0x180); return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6ED4E, drifting_platform, OBJ, 0) { drifting_platform(entered_object(), entered_state()); }

/* $B6EE09: after all have run: who stands on it presses it down, the first Kong of the pair less than the big one (probably) */
static void drifting_platform_carries(u16 o)
{
    int stands = stand_on_box(cpu.a);                       /* a number would only count for types $128-$20F */
    if (stands == RIDER_NONE) { OBJ_68(o) = 0; return; }
    if (stands == RIDER_FIRM) return;
    u16 who = known_object(NewObject);
    if (!minus(OBJ_YSPEED(who))) {
        u16 type = OBJ_TYPE(who), weight = type == 0x22C ? 0x600 : type == 0x230 ? 0xA00 : 0x800;
        if (weight != 0x800) W8(o + 0x68) = 1;
        if (weight >= OBJ_6A(o)) OBJ_6A(o) = weight;
    } else W8(o + 0x68) = 1;
}
NATIVE(0xB6EE09, drifting_platform_carries, RTL, 0) { drifting_platform_carries(this_object()); }
