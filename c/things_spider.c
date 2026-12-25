/* The boss of level $1E, a giant spider that hangs in the trees (type $3A4), and its eyes (type $3A8). $B59124-$B599D2. docs/things.md
 * It is a background picture; the object is only its place. The place itself follows a movement program in +$2C, +$32 (move_hidden_place), and the object that
 * is drawn and touched keeps the one before. A barrel lies on the ground; a throw from above hurts. */
#include "things.h"

#define LeftEye       W16(0x1B6D)               /* which one is left: not looked at */
#define RightEye      W16(0x1B6F)
#define PartA         W16(0x1B71)
#define PartB         W16(0x1B73)
#define TrackAt       W16(0x1B7B)               /* where on its way it is: records of 6 bytes, a negative word ends them */
#define Timer         W16(0x1B7D)
#define StunTime      W16(0x1B7F)
#define ShotScript    W16(0x1B81)               /* what it spits at: records of 6 bytes */
#define ShotPause     W16(0x1B83)
#define ShotFaster    W16(0x1B85)
#define ShotPauseMin  W16(0x1B87)
#define ShotKind      W16(0x1B89)               /* for the animation's routine: 0 none, 1 at a place, 2 at the Kong (probably) */
#define Rounds        W16(0x1B8B)
#define Shadow        W16(0x1B8F)               /* a hidden object that gets the same place */
#define Barrel        W16(0x1B91)
#define BarrelWait    W16(0x1B93)
#define EyeShift      W16(0x1B95)               /* address in the table $B599D3 */
#define BarrelY       W16(0x1B97)
#define SWING_AT(o)     OBJ_60(o)
#define SWING_FORCE(o)  OBJ_68(o)
#define SWING_LIMIT(o)  OBJ_6C(o)
enum { TO_A_PLACE = 0x1A, STOP = 0x0D };        /* movement programs: 1A goes to +$62, +$64; +$66 rate, +$6A speed or time (probably) */
enum { SPIDER_WALKS_OTHER_WAY = 0x80 };         /* BossFlags */

/* ---- its place and its ways ---- */

/* $B59456 */
static bool move_spider(void)
{
    bool there = move_hidden_place();
    u16 o = this_object(), s = held(Shadow);
    OBJ_X(s) = OBJ_X(o);               OBJ_Y(s) = OBJ_Y(o);
    OBJ_X_BEFORE(s) = OBJ_X_BEFORE(o); OBJ_Y_BEFORE(s) = OBJ_Y_BEFORE(o);
    OBJ_2C(s) = OBJ_2C(o);             OBJ_32(s) = OBJ_32(o);
    return there;
}
NATIVE(0xB59456, move_spider, RTS, X | Y | C) { cpu.c = move_spider(); cpu.x = CurObject; cpu.y = W16(0x1B8F); }

/* $B594A2 */
static void stop_spider(void)
{
    u16 o = this_object();
    OBJ_MOVEMENT(o) = STOP;
    OBJ_XTARGET(o) = OBJ_YTARGET(o) = 0;
}
NATIVE(0xB594A2, stop_spider, RTS, X) { ASSUME(cpu.x == CurObject); stop_spider(); }

/* $B598C2: begins the way to the place at `track`; false = the way ends here */
static bool go_to(u16 track)
{
    set_animation_of(held(LeftEye), 0x1D2);
    set_animation_of(held(RightEye), 0x1D2);
    TrackAt = track;
    if (minus(b5w(track))) return false;
    u16 o = this_object();
    OBJ_62(o) = b5w(track);
    OBJ_64(o) = b5w(track + 2);
    OBJ_66(o) = b5b(track + 4);
    OBJ_6A(o) = b5b(track + 5);
    OBJ_MOVEMENT(o) = TO_A_PLACE;
    SWING_FORCE(o) = 0xB0;
    SWING_LIMIT(o) = 0x300;
    return true;
}
NATIVE(0xB598C2, go_to, RTS, X | C) { cpu.c = !go_to(cpu.y); }
/* $B598B6 */
static bool go_to_next(void) { return go_to(TrackAt + 6); }
NATIVE(0xB598B6, go_to_next, RTS, X | C) { cpu.c = !go_to_next(); }

#define FEW_HITS ASSUME(HitsLeft <= 4)          /* set to 4 at the beginning, only counted down */
static u16 way(void)       { return b5w(0x99F3 + HitsLeft * 2); }
static u16 other_way(void) { return b5w(0x99FD + HitsLeft * 2); }
/* $B598A7 */
static void begin_way(void) { go_to(way()); OBJ_STATE(this_object()) = 1; }
NATIVE(0xB598A7, begin_way, RTS, X) { FEW_HITS; begin_way(); }

/* $B5988A: true = the whole way is behind it */
static bool follow_way(void)
{
    if ((OBJ_MOVEMENT(this_object()) & 0xFF) != TO_A_PLACE) begin_way();
    return move_spider() && !go_to_next();
}
NATIVE(0xB5988A, follow_way, RTS, X | C) { FEW_HITS; cpu.c = follow_way(); cpu.x = CurObject; }

/* $B59671: is the Kong up on the ledge at the right, where the barrels come? */
static bool kong_on_ledge(void) { return is_inside(ActiveKong, 0x1CE, 0x1F0, 0x122, 0x1A1); }
NATIVE(0xB59671, kong_on_ledge, RTS, X | C) { cpu.c = kong_on_ledge(); }

/* ---- the picture ---- */

/* $B5994F. The second subtraction takes the borrow of the first along: one less while the spider is left of the camera. */
static void place_picture_x(void)
{
    u16 x = OBJ_X(this_object());
    BossPictureX = negate(x - CameraX - 0x180 - (x < CameraX));
}
NATIVE(0xB5994F, place_picture_x, RTS, A | X) { ASSUME(cpu.x == CurObject); place_picture_x(); cpu.a = BossPictureX; }

/* $B5990E. Which layers are shown goes into the HDMA table at $7EA15A: when it is far down or up its layer is left out. */
static void place_picture(void)
{
    place_picture_x();
    u16 up = W16(0x1975), y = OBJ_Y(this_object()) - up;
    BossPictureY = negate(y - 0x16A - (OBJ_Y(this_object()) < up));
    bool out = HitsLeft == 0 ? y >= 0xD0 : minus(y - 0xFFD8) && y < 0xFFD8;
    W8(0xA15A) = out ? 0x16 : 0x17;
}
NATIVE(0xB5990E, spider_place_picture, RTS, X) { place_picture(); cpu.x = CurObject; }

/* $B597EC: a small cycle of pictures ($1B67), a step every 8 frames; the list at $B5980F ends with $FF */
static void step_picture(void)
{
    u16 o = this_object(), now = FrameCount >> 3;
    if (now == OBJ_5C(o)) return;
    OBJ_5C(o) = now;
    u16 at = OBJ_5E(o) + 1;
    /* In the game the place stays inside the list ($B5980F up to its $FF): it begins there and only this routine moves it.
       The original reads whatever bank $B5 has at an invented place, and so does this; only the stack page is left out,
       because C and original do not share it, and the registers, whose reads change the machine. */
    ASSUME(at < 0x100 || (at >= 0x200 && at < 0x2000) || at >= 0x8000);
    if (mem8(0xB50000 | at) & 0x80) at = 0x980F;
    W8(0x1B67) = mem8(0xB50000 | at);
    OBJ_5E(o) = at;
}
NATIVE(0xB597EC, step_picture, RTS, X) { ASSUME(cpu.x == CurObject); step_picture(); }

/* $B5977F: it swings when it starts to move: to and fro, each time by a quarter less, until a small swing stays */
static void swing_spider(void)
{
    u16 o = this_object();
    if (SWING_LIMIT(o) != 0) {
        u16 at = SWING_AT(o) += SWING_FORCE(o), limit = SWING_LIMIT(o);
        bool turn = minus(at) ? minus(SWING_FORCE(o)) && at < limit : !minus(SWING_FORCE(o)) && at >= limit;
        if (turn) {
            limit = half(half(limit)) - limit;
            bool small = minus(limit) ? limit >= 0xFF01 : limit < 0x100;
            if (small) {
                limit = minus(limit) ? 0xFF01 : 0x100;
                SWING_FORCE(o) = minus(SWING_FORCE(o)) ? 0xFFC0 : 0x40;
            }
            SWING_LIMIT(o) = limit;
            SWING_FORCE(o) = -SWING_FORCE(o);
        }
    }
    OBJ_58(o) = OBJ_58(held(PartA)) = OBJ_58(held(PartB)) = SWING_AT(o) & 0xFF00;
}
NATIVE(0xB5977F, swing_spider, RTS, 0) { ASSUME(cpu.x == CurObject); swing_spider(); }

/* $B59816: where the eyes look */
static void look_at_kong(void)
{
    u16 kong = held(ActiveKong);
    Tmp1E = OBJ_X(kong);
    Tmp20 = OBJ_Y(kong) - 10;
    Tmp1E = direction_to(this_object()) * 4;
    EyeShift = 0x99D3 + Tmp1E;
}
NATIVE(0xB59816, spider_look_at_kong, RTS, 0) { look_at_kong(); }

/* ---- the barrel ---- */

/* $B594BA (the first one), $B594C2 */
static void spawn_barrel(u16 x, u16 y)
{
    spawn(0xD6);
    Barrel = NewObject;
    OBJ_X(Barrel) = x;
    OBJ_Y(Barrel) = y;
    BarrelWait = 0;
}
NATIVE(0xB594BA, spawn_first_barrel, RTS, 0) { spawn_barrel(0x150, 0x1D0); }
NATIVE(0xB594C2, spawn_next_barrel, RTS, 0) { spawn_barrel(0x1DE, 0x199); }

/* $B5983B: when the barrel is gone (its block is free or something else) a new one comes 60 frames later, 9 frames after something that announces it */
static void keep_barrel(void)
{
    enum { TYPE_BARREL = 0x2C0 };
    if (Barrel == 0) {
        if (--BarrelWait == 0) spawn_barrel(0x1DE, 0x199);
    } else {
        u16 b = held(Barrel);
        if (OBJ_TYPE(b) == TYPE_BARREL) {
            OBJ_AWAY_TIME(b) = 0x1010;          /* it never counts as away */
            BarrelY = OBJ_Y(b);
            return;
        }
        BarrelWait = 60;
        Barrel = 0;
    }
    if (BarrelWait != 9) return;
    spawn(0xCC);
    set_animation_of_new(0x174);
    u16 cloud = held(NewObject);
    OBJ_YSPEED(cloud) = 0;
    OBJ_X(cloud) = 0x1DE;
    OBJ_Y(cloud) = 0x184;
}
NATIVE(0xB5983B, spider_keep_barrel, RTS, 0) { keep_barrel(); }

/* ---- what it does ---- */

/* $B5976D: how every state ends */
static void end_frame(void)
{
    look_at_kong();
    place_picture();
    step_picture();
    swing_spider();
    keep_barrel();
    animate_and_end();
}

/* $B59690 with table $B59697: what comes after a pause (hurt = after a hit) */
static void choose_next(bool hurt)
{
    u16 o = this_object();
    if (HitsLeft == 1 || HitsLeft == 2) {
        Rounds++;
        if (hurt || (Rounds & 1) == 0) { OBJ_STATE(o) = 5; return; }
        u16 track = way();
        if (BossFlags & SPIDER_WALKS_OTHER_WAY) { BossFlags &= ~SPIDER_WALKS_OTHER_WAY; track = other_way(); }
        else BossFlags |= SPIDER_WALKS_OTHER_WAY;
        go_to(track);
        OBJ_STATE(o) = 10;
    } else if (hurt) begin_way();
    else {                                      /* $B596DF */
        OBJ_MOVEMENT(o) = TO_A_PLACE;
        if (!go_to_next()) begin_way();
        OBJ_STATE(o) = 1;
    }
}
NATIVE(0xB59690, spider_choose_next, RTS, 0) { FEW_HITS; choose_next(cpu.c); }

static void spider_is_hurt(void)                /* $B59643, state 4: thrown back */
{
    u16 o = this_object();
    if (OBJ_6A(o) == 0) { stop_spider(); OBJ_STATE(o) = 15; }
    else {
        move_spider();
        if (OBJ_X(o) <= 0x130)     { OBJ_X(o) = 0x130; OBJ_XSPEED(o) = 0; }
        else if (OBJ_X(o) > 0x1D0) { OBJ_X(o) = 0x1D0; OBJ_XSPEED(o) = 0; }
    }
    end_frame();
}

/* $B59526: true = it was hit, and the rest of the state is left out (the original throws the return address away) */
static bool hit_or_touch(void)
{
    u16 o = this_object(), kong = held(ActiveKong);
    if (!struck_by(0x38)) {
        load_own_hit_box();
        kong_contact((u16)(OBJ_Y(kong) - 10) < OBJ_Y(o) ? 0x8AA : 0, NULL);
        return false;
    }
    if ((u16)(BarrelY - 0x10) < OBJ_Y(o)) { OBJ_MESSAGE(o) = 0; return false; }        /* not from above */
    set_animation(0x1D9);
    u16 kong_x = OBJ_X(kong);
    if (HitsLeft == 1) {                        /* the last one: it goes up and falls */
        play_sound(0x768);
        OBJ_MOVEMENT(o) = TO_A_PLACE;
        OBJ_62(o) = kong_x < 0x180 ? ((u16)(0x1F7 - kong_x) >> 1) + kong_x : ((u16)(kong_x - 0x10A) >> 1) + 0x10A;
        OBJ_64(o) = 0x230;
        OBJ_66(o) = 0x46;
        OBJ_6A(o) = 0x64;
        OBJ_STATE(o) = 11;
        NewObject = held(LeftEye);  OBJ_STATE(NewObject)++; set_animation_of_new(0x1D7);
        NewObject = held(RightEye); OBJ_STATE(NewObject)++; set_animation_of_new(0x1D7);
        OBJ_STATE(held(Shadow)) = 2;
        end_frame();
        return true;
    }
    play_sound(0x66C);
    Rounds = 0;
    BossFlags &= ~SPIDER_WALKS_OTHER_WAY;
    OBJ_STATE(o) = 4;
    OBJ_MOVEMENT(o) = TO_A_PLACE;
    OBJ_62(o) = OBJ_X(o) - kong_x + OBJ_X(o);
    OBJ_64(o) = OBJ_Y(o) - 0x34;
    OBJ_66(o) = 0x19;
    OBJ_6A(o) = 0x2D;
    StunTime = 60;
    spider_is_hurt();
    return true;
}

/* $B596F6, state 2 begins: it comes to face the ledge, faster the fewer hits are left (probably) */
static void turn_to_ledge(void)
{
    u16 o = this_object();
    OBJ_STATE(o) = 2;
    OBJ_MOVEMENT(o) = TO_A_PLACE;
    OBJ_62(o) = OBJ_64(o) = 0x150;
    u16 dy = (distance(OBJ_Y(o), 0x150) >> 1) + 1, dx = (distance(OBJ_X(o), 0x150) >> 1) + 1;
    Tmp1A = dx >= dy ? dx : dy;
    u16 v = hw_multiply(b5b(0x9AC3 + HitsLeft), Tmp1A) >> 8;
    OBJ_6A(o) = v < 20 ? 20 : v;
    OBJ_66(o) = hw_divide(1000, OBJ_6A(o), NULL);
    end_frame();
}
static void wait_a_little(void) { OBJ_STATE(this_object()) = 16; Timer = 20; }         /* $B594AC */

static void spider_walks(void)                  /* $B591C8, state 1 */
{
    if (hit_or_touch()) return;
    if (kong_on_ledge()) { turn_to_ledge(); return; }
    if (follow_way()) { OBJ_MOVEMENT(this_object()) = 0; follow_way(); }
    end_frame();
}
static void spider_begins(void)                 /* $B59149, state 0 */
{
    u16 o = BossObject = this_object();
    OBJ_60(o) = OBJ_68(o) = OBJ_6C(o) = OBJ_5C(o) = 0;
    OBJ_5E(o) = 0x980F;
    place_picture_x();
    W16(0xA388) = BossPictureX;
    OBJ_STATE(o)++;
    spawn(0xB0); LeftEye = NewObject;
    spawn(0xB2); RightEye = NewObject;
    spawn_no_slot(0xB4); PartA = NewObject;
    spawn_no_slot(0xB6); PartB = NewObject;
    spawn_hidden(0xD4);
    u16 s = Shadow = NewObject;
    OBJ_X_BEFORE(s) = OBJ_2C(s) = OBJ_X_BEFORE(o) = OBJ_2C(o) = OBJ_X(o);
    OBJ_Y_BEFORE(s) = OBJ_32(s) = OBJ_Y_BEFORE(o) = OBJ_32(o) = OBJ_Y(o);
    spawn_barrel(0x150, 0x1D0);
    HitsLeft = 4;
    Rounds = 0;
    clear_boss_flags();
    spider_walks();
}
static void spider_goes_to_ledge(void)             /* $B591E0, state 2 */
{
    if (hit_or_touch()) return;
    if (!kong_on_ledge()) wait_a_little();
    else if (move_spider()) { OBJ_STATE(this_object()) = 3; Timer = 1; stop_spider(); }
    end_frame();
}
static void spider_watches_ledge(void)            /* $B59207, state 3: spits now and then */
{
    move_spider();
    if (hit_or_touch()) return;
    if (!kong_on_ledge()) wait_a_little();
    else if (--Timer == 0) {
        Timer = random_below(1, true) + 0x8B;   /* 0 + $8B: always the same */
        set_animation(0x1D6);
        ShotKind = 0;
    }
    end_frame();
}
static void spider_ends_spitting(void);
static void spider_spits_at_places(void)        /* $B592E1, state 7 */
{
    if (hit_or_touch()) return;
    if (kong_on_ledge()) { turn_to_ledge(); return; }
    move_spider();
    if (--Timer == 0) {
        u16 shot = ShotScript;
        if (minus(b5w(shot))) {
            Timer = 10;
            OBJ_STATE(this_object()) = 8;
            spider_ends_spitting();
            return;
        }
        Tmp1E = b5w(shot);
        Tmp20 = b5w(shot + 2);
        Timer = b5b(shot + 5);
        set_animation(b5w(0x9516 + direction_to(this_object()) * 2));
        ShotKind = 1;                           /* the animation's routine takes the next record (probably) */
    }
    end_frame();
}
/* $B5932D, state 8 */
static void spider_ends_spitting(void)
{
    move_spider();
    if (hit_or_touch()) return;
    if (kong_on_ledge()) { turn_to_ledge(); return; }
    if (--Timer == 0) { Rounds = 0; choose_next(false); }
    end_frame();
}
static void begin_spitting_at_places(void)      /* $B592C2 */
{
    stop_spider();
    OBJ_STATE(this_object()) = 7;
    Timer = 1;
    ShotScript = HitsLeft == 2 ? 0x94E2 : 0x94F6;
    spider_spits_at_places();
}
static bool kong_is_lower(void) { return (u16)(OBJ_Y(this_object()) + 10) < OBJ_Y(held(ActiveKong)); }
static void spider_spits_at_kong(void)          /* $B5934A, state 9: faster and faster */
{
    move_spider();
    if (hit_or_touch()) return;
    if (kong_on_ledge()) { turn_to_ledge(); return; }
    if (kong_is_lower()) { begin_spitting_at_places(); return; }
    if (--Timer == 0) {
        u16 pause = ShotPause - ShotFaster;
        Timer = ShotPause = pause < ShotPauseMin ? ShotPauseMin : pause;
        set_animation(OBJ_X(this_object()) < OBJ_X(held(ActiveKong)) ? 0x1D6 : 0x1D4);
        ShotKind = 2;
    }
    end_frame();
}
static void spider_goes_to_middle(void)         /* $B5927E, state 6 */
{
    if (hit_or_touch()) return;
    if (kong_on_ledge()) { turn_to_ledge(); return; }
    if (!move_spider()) { end_frame(); return; }
    if (kong_is_lower()) { begin_spitting_at_places(); return; }
    OBJ_STATE(this_object()) = 9;
    Timer = 1;
    ShotPause = 200;
    ShotFaster = 5;
    ShotPauseMin = 60;
    stop_spider();
    spider_spits_at_kong();
}
static void spider_starts_to_middle(void)       /* $B59237, state 5 */
{
    u16 o = this_object();
    OBJ_STATE(o)++;
    OBJ_MOVEMENT(o) = TO_A_PLACE;
    OBJ_62(o) = 0x178;
    OBJ_64(o) = 0x180;
    OBJ_66(o) = 0x14;
    u16 dy = (distance(OBJ_Y(o), 0x180) >> 1) + 1, dx = (distance(OBJ_X(o), 0x178) >> 1) + 1;
    Tmp1A = dx >= dy ? dx : dy;
    OBJ_6A(o) = tmp_times(0xC8) << 1;
    spider_goes_to_middle();
}
static void spider_walks_other_way(void)        /* $B593A4, state 10 */
{
    if (hit_or_touch()) return;
    if (kong_on_ledge()) { turn_to_ledge(); return; }
    if (follow_way()) OBJ_STATE(this_object()) = 5;
    end_frame();
}
static void spider_recovers(void)               /* $B5964D, state 15 */
{
    move_spider();
    if (--StunTime == 0) { HitsLeft--; choose_next(true); }
    end_frame();
}
static void spider_waits(void)                  /* $B5965F, state 16 */
{
    move_spider();
    if (hit_or_touch()) return;
    if (--Timer == 0) choose_next(false);
    end_frame();
}

/* the end: state 12 falls to the ground, 13 bounces, 14 lies there */
static void bounce(int shift)
{
    u16 o = this_object();
    if (OBJ_YSPEED(o) < 0x200) { OBJ_STATE(o)++; return; }
    OBJ_YSPEED(o) = -(OBJ_YSPEED(o) >> shift);
    OBJ_XSPEED(o) = half(OBJ_XSPEED(o));
}
static void spider_falls(void)                  /* $B593ED, state 12 */
{
    u16 o = this_object();
    if (move_spider()) {
        play_sound(0x669);
        OBJ_32(o) = 0x22F;
        OBJ_STATE(o)++;
        bool prize = OBJ_YSPEED(o) >= 0x200;
        bounce(2);
        if (prize) {
            spawn_level_prize(0x172);
            OBJ_62(held(NewObject)) = 0x180;
            OBJ_64(held(NewObject)) = 0x245;
        }
    }
    end_frame();
}
static void spider_is_thrown_up(void)           /* $B593BC, state 11 */
{
    u16 o = this_object();
    move_spider();
    if (OBJ_Y(o) >= 0xF0) { end_frame(); return; }
    HitsLeft--;
    OBJ_STATE(o)++;
    turn_y(o);
    turn_y(held(LeftEye));
    turn_y(held(RightEye));
    reg8(0x2107, 0x78);                         /* its picture upside down */
    set_animation(0x1DC);
    spider_falls();
}
static void spider_bounces(void)                /* $B5942C, state 13 */
{
    u16 o = this_object();
    move_spider();
    if (OBJ_32(o) > 0x230) { OBJ_32(o) = 0x22F; bounce(1); }
    end_frame();
}

static void spider(u16 state)
{
    switch (state) {
    case 0:  spider_begins(); break;
    case 1:  spider_walks(); break;
    case 2:  spider_goes_to_ledge(); break;
    case 3:  spider_watches_ledge(); break;
    case 4:  spider_is_hurt(); break;
    case 5:  spider_starts_to_middle(); break;
    case 6:  spider_goes_to_middle(); break;
    case 7:  spider_spits_at_places(); break;
    case 8:  spider_ends_spitting(); break;
    case 9:  spider_spits_at_kong(); break;
    case 10: spider_walks_other_way(); break;
    case 11: spider_is_thrown_up(); break;
    case 12: spider_falls(); break;
    case 13: spider_bounces(); break;
    case 14: end_frame(); break;
    case 15: spider_recovers(); break;
    case 16: spider_waits(); break;
    default: ASSUME(!"a state of the spider: 0-16");
    }
}
NATIVE(0xB59124, spider_spider, OBJ, 0) { enter_state(); if (state_index() != 0) FEW_HITS; spider(state_index()); }         /* state 0 sets them */
NATIVE(0xB59149, spider_begins, OBJ, 0) { enter_state(); spider_begins(); }
NATIVE(0xB591C8, spider_walks, OBJ, 0) { enter_state_70(); FEW_HITS; spider_walks(); }
NATIVE(0xB591E0, spider_goes_to_ledge, OBJ, 0) { enter_state(); FEW_HITS; spider_goes_to_ledge(); }
NATIVE(0xB59207, spider_watches_ledge, OBJ, 0) { enter_state(); FEW_HITS; spider_watches_ledge(); }
NATIVE(0xB5961F, spider_is_hurt, OBJ, 0) { enter_state_70(); FEW_HITS; spider_is_hurt(); }
NATIVE(0xB59237, spider_starts_to_middle, OBJ, 0) { enter_state(); FEW_HITS; spider_starts_to_middle(); }
NATIVE(0xB5927E, spider_goes_to_middle, OBJ, 0) { enter_state_70(); FEW_HITS; spider_goes_to_middle(); }
NATIVE(0xB592E1, spider_spits_at_places, OBJ, 0) { enter_state_70(); FEW_HITS; spider_spits_at_places(); }
NATIVE(0xB5932D, spider_ends_spitting, OBJ, 0) { enter_state_70(); FEW_HITS; spider_ends_spitting(); }
NATIVE(0xB5934A, spider_spits_at_kong, OBJ, 0) { enter_state_70(); FEW_HITS; spider_spits_at_kong(); }
NATIVE(0xB593A4, spider_walks_other_way, OBJ, 0) { enter_state(); FEW_HITS; spider_walks_other_way(); }
NATIVE(0xB593BC, spider_is_thrown_up, OBJ, 0) { enter_state(); FEW_HITS; spider_is_thrown_up(); }
NATIVE(0xB593ED, spider_falls, OBJ, 0) { enter_state_70(); FEW_HITS; spider_falls(); }
NATIVE(0xB5942C, spider_bounces, OBJ, 0) { enter_state(); FEW_HITS; spider_bounces(); }
NATIVE(0xB59453, spider_lies, OBJ, 0) { enter_state_70(); FEW_HITS; end_frame(); }
NATIVE(0xB5964D, spider_recovers, OBJ, 0) { enter_state(); FEW_HITS; spider_recovers(); }
NATIVE(0xB5965F, spider_waits, OBJ, 0) { enter_state(); FEW_HITS; spider_waits(); }

/* ---- the eyes, type $3A8 ---- */

/* $B59960: each goes to a place beside the spider's, shifted to where the Kong is. +$5C, +$5E = where it is now, seen from the spider. */
static void spider_eye(void)
{
    u16 o = this_object(), spider = held(BossObject);
    bool mirrored = OBJ_ATTR(o) & ATTR_FLIP_X;
    W16(0x0022) = (mirrored ? 6 : -4) + OBJ_X(spider);
    OBJ_X(o) = W16(0x0022) + OBJ_5C(o);
    W16(0x0024) = OBJ_Y(spider) - 2;
    OBJ_Y(o) = W16(0x0024) + OBJ_5E(o);
    u16 shift = b5w(EyeShift + (mirrored ? 2 : 0));
    OBJ_62(o) = sign_extend(shift) + W16(0x0022);
    OBJ_64(o) = sign_extend(swap_bytes(shift)) + W16(0x0024);
    OBJ_MOVEMENT(o) = TO_A_PLACE;
    run_movement();
    OBJ_6A(o) = 14;
    OBJ_5C(o) = OBJ_X(o) - W16(0x0022);
    OBJ_5E(o) = OBJ_Y(o) - W16(0x0024);
}
NATIVE(0xB59960, spider_eye, OBJ, 0) { enter_state(); spider_eye(); }
