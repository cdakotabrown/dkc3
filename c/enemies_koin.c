/* The Koin with his coin ($B6A05C-$B6A78D): type 190 is his place, type 3D0 he himself, type 3D4 the coin that he holds as his shield. docs/enemies.md
 * What is left of him in each level is kept in two bits: 0 he is there, 1 he is beaten and the coin lies there, 2 the coin is taken. */
#include "enemies.h"

enum { SPAWN_KOIN = 0xD0, SPAWN_KOIN_SHIELD = 0xD2, FIRST_LEVEL_WITH_KOIN = 0x25 };
enum { PRIZE_KOIN, PRIZE_COIN, PRIZE_TAKEN };
#define LevelPrizes(n) W16(0x0697 + (n))             /* read as a word at each byte */

/* The two bits of a level stand in the bytes from $0697, counted from level $25. A level below $25 gives an index of $3FF6 and more: the original then reads and
 * writes bank $B6 at $4000 and up (registers, not memory), which is not written here. Plain play reports it if the game ever does it (types 190 stand in the lists
 * of levels $1A to $1C, too; their places were not reached in a play yet: open). */
static u16 level_from_first(void)
{
    u16 level = StartLevel - FIRST_LEVEL_WITH_KOIN;
    ASSUME(0x0697 + (level >> 2) + 1 < 0x2000);
    return level;
}
/* $B6A5DC */
u16 level_prize(void)
{
    u16 level = level_from_first();
    Tmp1A = LevelPrizes(level >> 2) >> (level & 3) * 2;
    return Tmp1A & 3;
}
NATIVE(0xB6A5DC, level_prize, RTS, A | X | Z) { cpu.a = level_prize(); cpu.z = cpu.a == 0; }
/* $B6A604 */
void set_level_prize(u16 what)
{
    u16 level = level_from_first(), shift = (level & 3) * 2;
    Tmp1A = what << shift;
    Tmp1C = ~(3 << shift);
    LevelPrizes(level >> 2) = (LevelPrizes(level >> 2) & Tmp1C) | Tmp1A;
}
NATIVE(0xB6A604, set_level_prize, RTS, 0) { set_level_prize(cpu.a); }

/* ---- $B6A05C: type 190, the place: +5C the Koin, +5E the coin ---- */
static void koin_place(u16 o, u16 state)
{
    switch (state) {
    case 0: {
        u16 prize = level_prize();
        ASSUME(prize <= PRIZE_TAKEN);
        if (prize != PRIZE_COIN) {
            spawn(SPAWN_KOIN);
            u16 koin = OBJ_5C(o) = NewObject;
            OBJ_5E(koin) = o;
            if (prize == PRIZE_KOIN) {
                spawn(SPAWN_KOIN_SHIELD);
                OBJ_5C(koin) = NewObject;
                OBJ_5E(o) = NewObject;
                OBJ_5C(NewObject) = o;
            }
        } else {
            spawn(SPAWN_KOIN_SHIELD);
            OBJ_5E(o) = NewObject;
            OBJ_5C(NewObject) = o;
            OBJ_STATE(NewObject)++;
            start_animation_of_new(0x149);
        }
        OBJ_STATE(o)++;
    }   /* fall through */
    case 1:
        if (!leave_if_away()) return;
        if (OBJ_5C(o) != 0) remove_known_object(OBJ_5C(o));
        if (OBJ_5E(o) != 0) remove_known_object(OBJ_5E(o));
        return;
    case 2:                                                 /* both are gone */
        suspend_place();
        free_object();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6A05C, koin_place, OBJ, 0)
{
    u16 o = entered_object();
    if (entered_state() == 0) ASSUME(StartLevel >= FIRST_LEVEL_WITH_KOIN && StartLevel < 0x100);
    if (entered_state() == 1) { other_object(OBJ_5C(o)); other_object(OBJ_5E(o)); }
    koin_place(o, entered_state());
}

/* ---- $B6A0E7: type 3D0, the Koin ----
 * +5C the coin, +5E his place; +60, +61 how far to the right and left of +64 he runs, +62, +63 up and down: where he sees the Kong; +66 a picture, +68 frames until he can
 * push again */
enum { KOIN_BEATEN = 2, KOIN_LETS_KONG_STAND, KOIN_TURNS, KOIN_RUNS = 8, KOIN_AT_END, KOIN_CLOSE, KOIN_LOST };
#define SHIELD(o) OBJ_5C(o)
enum { KOIN_HOLDS_AHEAD = 0x2DCD, KOIN_HOLDS_UP = 0x2DE2, KOIN_HOLDS_OVER = 0x2DEF };       /* his pictures: where the shield is */

/* $B6A638: the shield's picture is $2D after his, and $37 further when he looks to the left */
static void shield_like(u16 o, u16 picture)
{
    picture += 0x2D;
    if (looks_left(o)) picture += 0x37;
    if (SHIELD(o) != 0) OBJ_FRAME(SHIELD(o)) = picture;
}
NATIVE(0xB6A638, shield_like, RTS, X) { other_object(SHIELD(known_object(cpu.x))); shield_like(cpu.x, cpu.a); }

/* $B6A651: looks at the Kong. `turns`: turns to him, too. true: he is overhead on the other side, so state KOIN_TURNS begins; else *picture = how he holds the shield
 * against him: the smaller distance as a part of the larger one, in 1/256, picks it from one of two tables. */
#define PICTURES_FLAT  0xA718               /* a byte and a picture each */
#define PICTURES_STEEP 0xA727
static bool koin_looks(u16 o, bool turns, u16 *picture)
{
    distance_to(o, ActiveKong);
    if (Tmp1E >= 2) {                                       /* the Kong is above */
        u16 side = OBJ_X(ActiveKong) - OBJ_X(o);
        side = minus(side) ? (side | 7) + 1 : side & 0xFFF8;                /* less than 8 pixels: no side */
        if (side != 0 && facing_differs(side, OBJ_ATTR(o))) {
            OBJ_STATE(o) = KOIN_TURNS;
            start_animation(0x216);
            *picture = OBJ_ANIM_ROUTINE(o);                 /* not a picture, but what SetAnimation leaves in A: 0. State KOIN_RUNS keeps it in +66, nobody reads it (probably) */
            return true;
        }
        *picture = KOIN_HOLDS_AHEAD;
        return false;
    }
    if (turns) {
        u16 flip = Tmp1E == 1 ? 0 : ATTR_FLIP_X;
        if (SHIELD(o) != 0) OBJ_ATTR(SHIELD(o)) = (OBJ_ATTR(SHIELD(o)) & ~ATTR_FLIP_X) | flip;
        OBJ_ATTR(o) = (OBJ_ATTR(o) & ~ATTR_FLIP_X) | flip;
    }
    bool steep = Tmp1C >= Tmp1A;
    u16 part = (steep ? hw_divide(swap_bytes(Tmp1A), Tmp1C, 0) : hw_divide(swap_bytes(Tmp1C), Tmp1A, 0)) + 1;
    Tmp20 = part < 0x100 ? part : 0xFF;
    u16 row = steep ? PICTURES_STEEP : PICTURES_FLAT;
    while (b6b(row) < Tmp20) row += 3;                      /* the last one is $FF */
    *picture = b6w(row + 1);
    return false;
}
NATIVE(0xB6A651, koin_looks, RTS, A | X | C)
{
    u16 o = this_object(); other_object(SHIELD(o)); known_object(ActiveKong);
    u16 picture; bool turned = koin_looks(o, cpu.c, &picture);
    cpu.a = picture; cpu.c = turned;
}

/* $B6A48C: when all objects have run: one can stand on the shield that he holds over his head */
enum { SHIELD_CARRIES = 0xA48C };
static void shield_carries(void) { if (stand_on_fixed_box(0x1B) == RIDER_NEW) play_sound(0x649); }
NATIVE(0xB6A48C, shield_carries, RTL, 0) { this_object(); shield_carries(); }
/* $B6A180 */
static void shield_can_carry(void) { if (!(LevelFlags2 & 0x1000)) defer_call(SHIELD_CARRIES, 0xB6); }
NATIVE(0xB6A180, shield_can_carry, RTS, 0) { shield_can_carry(); }
/* $B6A42D: in the pictures where it is over him */
static void shield_carries_overhead(u16 o)
{
    if (OBJ_FRAME(o) < 0x2DF0 || OBJ_FRAME(o) >= 0x2DF6) return;
    split_place();
    shield_can_carry();
}
NATIVE(0xB6A42D, shield_carries_overhead, RTS, X) { shield_carries_overhead(this_object()); cpu.x = CurObject; }
/* $B6A482: the shield follows (its last Y is forgotten) */
static void shield_follows(u16 o) { if (SHIELD(o) != 0) OBJ_58(SHIELD(o)) = 0; }
NATIVE(0xB6A482, shield_follows, RTS, X) { other_object(SHIELD(this_object())); shield_follows(CurObject); cpu.x = CurObject; }

/* $B6A443: his aim is always towards the Kong */
static void koin_aims_at_kong(u16 o)
{
    if (!facing_differs(OBJ_X(o) - OBJ_X(ActiveKong), OBJ_XTARGET(o))) OBJ_XTARGET(o) = negate(OBJ_XTARGET(o));
}
NATIVE(0xB6A443, koin_aims_at_kong, RTS, X) { known_object(ActiveKong); koin_aims_at_kong(known_object(cpu.x)); }
/* $B6A45A: is he at the end of his way? *end = its X */
static bool koin_at_end(u16 o, u16 *end)
{
    if (minus(OBJ_XTARGET(o))) { *end = OBJ_64(o) - W8(o + 0x61); return *end >= OBJ_X(o); }
    *end = OBJ_64(o) + W8(o + 0x60);
    return (u16)(*end - 1) < OBJ_X(o);
}
NATIVE(0xB6A45A, koin_at_end, RTS, X | Y | C) { u16 end; cpu.c = koin_at_end(known_object(cpu.x), &end); cpu.y = end; }

/* $B6A4FE: only from behind, and by what is on the ground or not much above, can he be beaten. true = beaten, his routine is over */
static bool koin_is_beaten(u16 o)
{
    if (was_struck(0x0400) != STRUCK) return false;
    play_sound(0x633);
    u16 by = known_object(OtherObject);
    if ((OBJ_CONTACT_WORD(by) & 0x0101) != 0x0101 && !minus(OBJ_Y(o) - OBJ_Y(by) - 0x14)) return false;
    if (facing_differs(OBJ_X(o) - OBJ_X(by), OBJ_ATTR(o))
        && (OBJ_ANIMATION(o) == 0x211 || OBJ_ANIMATION(o) == 0x215 || OBJ_FRAME(o) < KOIN_HOLDS_UP)) return false;
    OBJ_STATE(o) = KOIN_BEATEN;
    u16 place = OBJ_5E(o);
    if (place != 0) {
        OBJ_5C(place) = 0;
        if (level_prize() == PRIZE_KOIN) {                  /* the coin falls */
            NewObject = known_object(SHIELD(o));
            OBJ_STATE(NewObject)++;
            start_animation_of_new(0x213);                  /* the original means 0x214 when he looks left, but loads Y between the test and
                                                             * the branch, so the branch sees the flags of $0213: always this one (kept) */
            set_level_prize(PRIZE_COIN);
        } else OBJ_STATE(OBJ_5E(o)) = 2;
    }
    begin_defeat(0x212);
    throw_off();
    fall_away();
    return true;
}
/* $B6A49F: pushes the Kong away, at least with $500 and upwards, at most every 10 frames */
static bool koin_contact(u16 o)
{
    if (minus(--OBJ_68(o))) {
        OBJ_68(o)++;
        load_hit_box();
        if (kong_contact(0x8000) != KONG_NOT_TOUCHED && ask_kong_action(0x0F)) {
            contact_effect();
            play_sound(0x664);
            u16 speed = OBJ_XSPEED(o) != 0 ? OBJ_XSPEED(o) : sign_extend(swap_bytes(OBJ_ATTR(o)) << 1);
            if (minus(speed)) { if (speed >= (u16)-0x500) speed = -0x500; }
            else if (speed < 0x500) speed = 0x500;
            AskedXSpeed = speed;
            AskedYSpeed = -0x400;
            AskedValue = 0;
            AskedBy = OtherObject;
            OBJ_68(o) = 10;
        }
    }
    return koin_is_beaten(o);
}
/* $B6A587: in the picture in which he holds it ahead the Kong can stand in front of it: true = so it is now (then his routine is over) */
static bool koin_lets_kong_stand(u16 o)
{
    u16 kong = ActiveKong;
    if (!(OBJ_COLLIDES(kong) & 0x20) || magnitude(OBJ_X(o) - OBJ_X(kong)) >= 0x24) return false;
    u16 top = OBJ_Y(o) - 0x20;
    if (top >= OBJ_Y(kong) || (u16)(top + 0x25) < OBJ_Y(kong)) return false;
    OBJ_STATE(o) = KOIN_LETS_KONG_STAND;
    if (SHIELD(o) != 0) OBJ_FRAME(SHIELD(o)) = looks_left(o) ? 0x2E31 : 0x2DFA;
    start_animation(0x215);
    return true;
}

static void koin_shows_shield(u16 o) { if (!leave_if_away()) shield_carries_overhead(o); }          /* $B6A204 and others: without his animation */
static void koin_shows(u16 o) { if (!leave_if_away()) { shield_carries_overhead(o); run_animation(); } }
static bool koin_holds_ahead(u16 o) { return OBJ_ANIMATION(o) == 0x211 || OBJ_ANIMATION(o) == 0x215; }

static void koin_stands(u16 o)                              /* $B6A120 */
{
    if (koin_is_beaten(o)) return;
    u16 picture;
    if (koin_looks(o, true, &picture)) shield_like(o, OBJ_FRAME(o));
    else {
        bool ahead = false;
        if (picture < KOIN_HOLDS_OVER) {
            Tmp1A = picture;
            if (koin_lets_kong_stand(o)) return;
            ahead = picture == KOIN_HOLDS_AHEAD;
        }
        if (!ahead) {
            OBJ_FRAME(o) = picture;
            OBJ_ANIMATION(o) = 0;
            shield_follows(o);
            shield_like(o, OBJ_FRAME(o));
        } else if (OBJ_ANIMATION(o) == 0x211) { run_animation(); shield_follows(o); }
        else if (OBJ_ANIMATION(o) == 0x215) run_animation();
        else { start_animation(0x211); shield_follows(o); shield_like(o, KOIN_HOLDS_AHEAD); }
    }
    if (OBJ_5E(o) != 0 || !leave_if_away()) shield_can_carry();
}

static void koin_runs(u16 o);
/* from the list's scripts 44, none when koin_place makes him; 4: throw_off() */
static void koin_moves(u16 o) { ASSUME(OBJ_MOVEMENT(o) == 0 || OBJ_MOVEMENT(o) == 0x44 || OBJ_MOVEMENT(o) == 4); run_movement(); }
static void koin_runs_on(u16 o)                             /* $B6A279 */
{
    if (OBJ_ANIMATION(o) != 0x217) start_animation(0x217);
    koin_runs(o);
}
static void koin_runs(u16 o)                                /* $B6A284 */
{
    koin_aims_at_kong(o);
    koin_moves(o);
    u16 end;
    if (!koin_at_end(o, &end)) { koin_shows(o); return; }
    OBJ_X(o) = end;
    OBJ_XSPEED(o) = 0;
    OBJ_STATE(o)++;
    u16 picture;
    koin_looks(o, true, &picture);
    OBJ_66(o) = picture;
    start_animation(0x21B);
    koin_shows_shield(o);
}
static bool koin_is_near(u16 o) { distance_to(o, ActiveKong); return Tmp1C >= Tmp1A && Tmp1A < 0x1E; }    /* the Kong is more above than beside him */
static void koin_close(u16 o)                               /* $B6A34B */
{
    if (koin_contact(o)) return;
    if (OBJ_ANIMATION(o) == 0x219 || OBJ_ANIMATION(o) == 0x21B) { koin_shows(o); return; }
    if (!koin_is_near(o)) { OBJ_STATE(o) = KOIN_RUNS; koin_runs_on(o); return; }
    u16 target = OBJ_XTARGET(o);
    OBJ_XTARGET(o) = 0;                                     /* slows down */
    koin_moves(o);
    OBJ_XTARGET(o) = target;
    if (magnitude(OBJ_XSPEED(o)) >= 0x60) { koin_shows(o); return; }
    OBJ_XSPEED(o) = 0;
    u16 picture;
    if (!koin_looks(o, false, &picture)) {
        OBJ_66(o) = picture;
        start_animation(OBJ_ANIMATION(o) == 0 ? 0x219 : 0x21B);
    }
    koin_shows_shield(o);
}

static void koin(u16 o, u16 state)
{
    u16 picture, end;
    switch (state) {
    case 0:
        split_place();
        OBJ_STATE(o)++;
        look_at_kong(o);
        if (SHIELD(o) != 0) { look_at_kong(SHIELD(o)); shield_like(o, KOIN_HOLDS_AHEAD); }
        return;
    case 1:                                                 /* stays where he is */
        koin_stands(o);
        return;
    case KOIN_BEATEN:
        beaten_flies();
        return;
    case KOIN_LETS_KONG_STAND:
        if (koin_is_beaten(o)) return;
        shield_can_carry();
        run_animation();
        return;
    case KOIN_TURNS:
        run_animation();
        shield_like(o, OBJ_FRAME(o));
        return;
    case 5:                                                 /* the turn is over (its animation says so, probably) */
        split_place();
        OBJ_STATE(o) = 1;
        look_at_kong(o);
        return;
    case 6:                                                 /* runs, without a shield behind him */
        OBJ_STATE(o)++;
        look_at_kong(o);
        target_follows_facing(o);
        OBJ_64(o) = OBJ_X(o);
        /* fall through */
    case 7:                                                 /* until the Kong is near */
        if (koin_contact(o)) return;
        Tmp1A = OBJ_X(o) - W8(o + 0x61);
        Tmp1C = OBJ_X(o) + W8(o + 0x60);
        Tmp1E = OBJ_Y(o) - W8(o + 0x63);
        Tmp20 = OBJ_Y(o) + W8(o + 0x62);
        if (object_in_box(0x1A, ActiveKong)) OBJ_STATE(o)++;
        else if (!koin_looks(o, true, &picture)) {
            if (picture != KOIN_HOLDS_AHEAD) { OBJ_FRAME(o) = picture; OBJ_ANIMATION(o) = 0; }
            else if (koin_holds_ahead(o)) { koin_shows(o); return; }
            else start_animation(0x211);
        }
        koin_shows_shield(o);
        return;
    case KOIN_RUNS:
        if (koin_contact(o)) return;
        if (OBJ_ANIMATION(o) == 0x218) koin_runs(o);
        else if (koin_is_near(o)) { OBJ_STATE(o) += 2; koin_close(o); }
        else koin_runs_on(o);
        return;
    case KOIN_AT_END:
        if (koin_contact(o)) return;
        if (OBJ_ANIMATION(o) == 0x219 || OBJ_ANIMATION(o) == 0x21B) { koin_shows(o); return; }
        if (!koin_looks(o, true, &picture)) {
            if (picture >= KOIN_HOLDS_OVER) { OBJ_FRAME(o) = picture; OBJ_ANIMATION(o) = 0; }
            else {
                koin_aims_at_kong(o);
                if (!koin_at_end(o, &end)) { OBJ_STATE(o) = KOIN_LOST; start_animation(0x21A); }
                else {
                    OBJ_XSPEED(o) = 0;
                    if (picture != KOIN_HOLDS_AHEAD) { OBJ_FRAME(o) = picture; OBJ_ANIMATION(o) = 0; }
                    else if (koin_holds_ahead(o)) { koin_shows(o); return; }
                    else start_animation(0x211);
                }
            }
        }
        koin_shows_shield(o);
        return;
    case KOIN_CLOSE:
        koin_close(o);
        return;
    case KOIN_LOST:
        if (koin_contact(o)) return;
        if (OBJ_ANIMATION(o) == 0x21A) { koin_shows(o); return; }
        distance_to(o, ActiveKong);
        if (Tmp1A < 0x1E && Tmp1C >= 8) {
            if (!koin_looks(o, true, &picture)) { OBJ_FRAME(o) = picture; OBJ_ANIMATION(o) = 0; }
            koin_shows_shield(o);
            return;
        }
        if (koin_looks(o, true, &picture)) { koin_shows_shield(o); return; }
        if (OBJ_FRAME(o) != KOIN_HOLDS_AHEAD) { start_animation(0x21A); leave_if_away(); return; }
        /* fall through */
    case 12:
        OBJ_STATE(o) = KOIN_RUNS;
        koin_shows_shield(o);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6A0E7, koin, OBJ, 0)
{
    u16 o = entered_object(); known_object(ActiveKong); other_object(SHIELD(o)); other_object(OBJ_5E(o));
    koin(o, entered_state());
}

/* ---- $B6A736: type 3D4, the coin: +5C the place ---- */
static void coin_is_won(void) { set_level_prize(PRIZE_TAKEN); win_prize(1); }
static void coin(u16 o, u16 state)
{
    switch (state) {
    case 0:                                                 /* he holds it: he moves it */
        return;
    case 1:                                                 /* lies there */
        if (!touches_object(ActiveKong)) { run_animation(); return; }
        OBJ_STATE(OBJ_5C(o)) = 2;
        coin_is_won();
        return;
    case 2:                                                 /* flies out of something */
        item_moves(o);
        if (touches_object(ActiveKong) && taken_by_active_kong()) { coin_is_won(); ask_kong_2A(); }
        else run_animation();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6A736, coin, OBJ, 0) { u16 o = entered_object(); known_object(ActiveKong); if (entered_state() == 1) known_object(OBJ_5C(o)); coin(o, entered_state()); }
