/* The boss that spits water: type 0E8 (the boss, level 31), type 4BC (its eyes, lids and mouth) and the drops it spits ($B6D864-$B6E24C). docs/enemies.md
 * Three rounds. An eye that is hit twice closes; when both are closed the round is over. */
#include "enemies.h"

#define Boss           W16(0x1B6B)
#define DropsShown     W16(0x1B6D)
#define BossEye        W16(0x1B6F)
#define BossPicture    W16(0x1B71)       /* the two things that are only pictures: what they show is open */
#define BossPicture2   W16(0x1B73)
#define BossRound      W16(0x1B75)       /* 3, 2, 1; 0 = beaten */
#define BossOtherEye   W16(0x1B77)
#define BossLid        W16(0x1B79)       /* (probably) */
#define BossOtherLid   W16(0x1B7B)       /* (probably) */
#define BossTime       W16(0x1B7D)
#define BossMouth      W16(0x1B83)       /* (probably) */
#define BlinkTimer     W16(0x1B93)
#define ExtraTime      W16(0x1C35)       /* 4 more with each spray whose time has bit 15 */
#define ExtraTurn      W16(0x1C37)       /* 0, 1: every other round takes the time from ExtraTime */
#define ROUND_ROWS     0xDFA1
#define LOOKS          0xDF39            /* pictures of an eye: open, hit once, closed */
enum { PICTURE_CLOSED = 0x39EE, PICTURE_MOUTH_OPEN = 0x3A07, PICTURE_MOUTH_SHUT = 0x3A11, PICTURE_STEP = 5,
       SPAWN_EYE = 0x1D0, SPAWN_EYE_2 = 0x1D2, SPAWN_LID_MOVES = 0x1D4, SPAWN_LID = 0x1D6, SPAWN_LID_2 = 0x1D8, SPAWN_MOUTH = 0x1DA, SPAWN_MOUTH_MOVES = 0x1DC, SPAWN_PICTURE = 0x37E,
       SPAWN_SPLASH = 0x0C, SPAWN_PRIZE = 0x176 };
/* the numbers of a round, in bytes from the start of its row */
enum { ROW_EYE_SPEED = 0, ROW_LID_ANIM = 2, ROW_MOUTH_SPEED = 4, ROW_MOUTH_ANIM = 6, ROW_SPRAYS = 8, ROW_WAIT = 0x0A, ROW_NEXT_ROUND = 0x0C, ROW_AFTER = 0x0E, ROW_TURN = 0x10, ROW_DROPS_EACH = 0x12 };
/* states of the parts */
enum { EYE_RESTS = 0, EYE_CLOSES = 1, EYE_OPENS = 2, EYE_BLINKS = 4, MOUTH_OPENS = 7, PIECE_RUNS = 10, MOUTH_SHUTS = 12, EYE_ENDS_ROUND = 15 };

/* $B6DF97 */
static u16 round_row(void)         { return b6w(ROUND_ROWS + BossRound * 2); }
static u16 row_number(int which)   { return b6w(round_row() + which); }
#define ASSUME_ROUND  ASSUME(BossRound <= 3)
NATIVE(0xB6DF97, water_round_row, RTS, X | Y | C) { ASSUME_ROUND; cpu.y = round_row(); cpu.c = 0; }

/* $B6DDFE: how the eye looks after so many hits */
static void eye_aims_look(u16 eye) { ASSUME(OBJ_5C(eye) <= 2); OBJ_60(eye) = b6w(LOOKS + OBJ_5C(eye) * 2); }
NATIVE(0xB6DDFE, eye_aims_look, RTS, X) { ASSUME(OBJ_5C(known_object(cpu.x)) <= 2); eye_aims_look(cpu.x); }
/* $B6DF87 */
static void eye_blinks(u16 eye) { OBJ_60(eye) = PICTURE_CLOSED; OBJ_5E(eye) = 0x0404; OBJ_STATE(eye) = EYE_BLINKS; }
NATIVE(0xB6DF87, eye_blinks, RTS, 0) { eye_blinks(known_object(cpu.x)); }
/* $B6DF7A */
static void eyes_state(u16 state) { OBJ_STATE(BossEye) = state; OBJ_STATE(BossOtherEye) = state; }
NATIVE(0xB6DF7A, eyes_state, RTS, Y | C) { known_object(BossEye); known_object(BossOtherEye); eyes_state(cpu.a); cpu.y = BossOtherEye; }
/* $B6DF6F */
static bool eyes_rest(void) { return (OBJ_STATE(BossEye) | OBJ_STATE(BossOtherEye)) == 0; }
NATIVE(0xB6DF6F, eyes_rest, RTS, X | Y | C | Z) { known_object(BossEye); known_object(BossOtherEye); cpu.z = eyes_rest(); cpu.x = BossOtherEye; }
/* $B6DF3F: the round is over: nothing can hit the eyes any more */
static void eyes_end_round(void)
{
    eyes_state(EYE_ENDS_ROUND);
    OBJ_COLLIDES(BossOtherEye) = 0;
    OBJ_COLLIDES(BossEye) = 0;
}
NATIVE(0xB6DF3F, eyes_end_round, RTS, X | C) { known_object(BossEye); known_object(BossOtherEye); eyes_end_round(); cpu.x = BossEye; }
/* $B6DF4E: a lid that opens or closes, at the eye's place and turned like it */
static void spawn_lid_moves(u16 eye)
{
    spawn(SPAWN_LID_MOVES);
    u16 lid = NewObject;
    put_at_same_place(eye, lid);
    OBJ_ATTR(lid) = (OBJ_ATTR(lid) & ~ATTR_FLIP_X) | (OBJ_ATTR(eye) & ATTR_FLIP_X);
}
NATIVE(0xB6DF4E, spawn_lid_moves, RTS, X | Y) { spawn_lid_moves(this_object()); cpu.x = CurObject; cpu.y = NewObject; }

/* ---- the drops: 50 blocks of 20 bytes, no objects ---- */
enum { DROPS = 0x6780, DROP_SIZE = 0x14, DROPS_END = 0x6B68, DROP_PICTURES = 0xE21C, DROP_FALLS = 0xE237, DROP_HAS_HIT = 0x8000, DROP_IS_BIG = 0x4000 };
#define DROP_PICTURE(d)     W16((d) + 0x00)      /* 0 = the block is free */
#define DROP_X_LOW(d)       W16((d) + 0x02)      /* +3: 24 bits, the lowest a fraction */
#define DROP_X(d)           W16((d) + 0x04)
#define DROP_Y_LOW(d)       W16((d) + 0x06)
#define DROP_Y(d)           W16((d) + 0x08)
#define DROP_ANIM_SPEED(d)  W8((d) + 0x0A)       /* a new picture each time that +0B runs over */
#define DROP_ANIM(d)        W8((d) + 0x0B)
#define DROP_TIME(d)        W16((d) + 0x0C)
#define DROP_XSPEED(d)      W16((d) + 0x0E)
#define DROP_YSPEED(d)      W16((d) + 0x10)
#define DROP_FLAGS(d)       W16((d) + 0x12)

/* $B6DCC3: part of the length in Tmp3E's high byte, with the sign the other way round */
static u16 part_of_length(u16 wave)
{
    u16 both = magnitude(wave) | W16(0x3E);
    reg16(0x4202, both);
    u16 part = (u16)((both & 0xFF) * (both >> 8)) >> 8;
    return minus(wave) ? part : negate(part);
}
NATIVE(0xB6DCC3, part_of_length, RTS, A | Y) { ASSUME(cpu.n == cpu.a >> 15); cpu.a = part_of_length(cpu.a); }
static u16 wave_x(u16 angle) { call_a(0xB9E009, angle); return cpu.a; }
static u16 wave_y(u16 angle) { call_a(0xB9E00C, angle); return cpu.a; }
/* a way / frames, with its sign, as a speed */
static u16 speed_for(u16 way, u8 frames)
{
    u16 speed = hw_divide(swap_bytes(magnitude(way)), frames, 0);
    return minus(way) ? negate(speed) : speed;
}
/* $B6DBC7: from the mouth in the direction +61 (256 = all around), +62: how far, +6A: in how many frames */
static void spit_drop(u16 o)
{
    for (u16 d = DROPS; d != DROPS_END; d += DROP_SIZE) {
        if (DROP_PICTURE(d) != 0) continue;
        DROP_X(d) = OBJ_X(o);
        DROP_Y(d) = OBJ_Y(o) + 0x14;
        DROP_TIME(d) = OBJ_6A(o);
        DROP_X_LOW(d) = 0;
        DROP_Y_LOW(d) = 0;
        DROP_FLAGS(d) = 0;
        W16(0x3E) = OBJ_62(o) & 0xFF00;
        W16(0x40) = W8(o + 0x61);
        Tmp1A = part_of_length(wave_x(W16(0x40))) + OBJ_X(o);
        Tmp1C = OBJ_Y(o) - part_of_length(wave_y(W16(0x40)));
        u8 angle = W8(o + 0x61), frames = OBJ_6A(o);
        if (!((angle + 0x40) & 0x80)) frames -= (angle & 0x80 ? angle - 0x80 : 0x80 - angle) >> 4;      /* to the right half: faster */
        Tmp1A = speed_for(Tmp1A - OBJ_X(o), frames);
        DROP_YSPEED(d) = speed_for(Tmp1C - OBJ_Y(o), frames);
        DROP_XSPEED(d) = Tmp1A;
        DROP_PICTURE(d) = DROP_PICTURES;
        W16(d + 0x0A) = 0x40;
        return;
    }
}
NATIVE(0xB6DBC7, spit_drop, RTS, 0) { spit_drop(this_object()); }

/* $B6DB92 */
static void boss_spits(u16 o)
{
    if ((OBJ_5C(o) & 0xFF) == 0) return;
    ASSUME((OBJ_5C(o) & 0xFF) == 1);                        /* the states set only 0 and 1 */
    loop_sound(0x569);
    OBJ_60(o) += OBJ_XSPEED(o);                             /* the direction turns */
    OBJ_5E(o)--;
    if ((OBJ_5E(o) & 0xFF) != 0) return;
    OBJ_5E(o) |= swap_bytes(OBJ_5E(o));                     /* the high byte says how many frames from drop to drop */
    spit_drop(o);
}
NATIVE(0xB6DB92, boss_spits, RTS, 0) { this_object(); boss_spits(CurObject); }

/* $B6DB26: now and then an eye that is not hit blinks. The carry flag gets into the random number */
static void eyes_blink(bool carry)
{
    if (!minus(--BlinkTimer)) return;
    BlinkTimer = 10;
    if (random_below(50, carry) >= 7) return;
    if (OBJ_5C(BossEye) == 0) {
        if (OBJ_STATE(BossEye) != EYE_RESTS) return;
        eye_blinks(BossEye);
    }
    if (OBJ_5C(BossOtherEye) == 0 && OBJ_STATE(BossOtherEye) == EYE_RESTS) eye_blinks(BossOtherEye);
}
NATIVE(0xB6DB26, eyes_blink, RTS, 0) { known_object(BossEye); known_object(BossOtherEye); eyes_blink(cpu.c); }

/* $B6DB5A: both eyes are closed */
static void round_won(u16 o)
{
    if (OBJ_5C(BossEye) != 2 || OBJ_5C(BossOtherEye) != 2) return;
    OBJ_STATE(o) = 10;
    eyes_end_round();
    OBJ_5C(BossEye) = 0;
    OBJ_60(BossEye) = PICTURE_CLOSED;
    OBJ_5C(BossOtherEye) = 0;
    OBJ_60(BossOtherEye) = PICTURE_CLOSED;
    play_sound(0x66F);
}
NATIVE(0xB6DB5A, round_won, RTS, 0) { known_object(BossEye); known_object(BossOtherEye); round_won(this_object()); }

/* $B6DA44 */
static void next_spray(u16 o) { OBJ_STATE(o) = 1; BossTime = row_number(ROW_NEXT_ROUND); }
NATIVE(0xB6DA44, next_spray, RTS, C) { ASSUME_ROUND; next_spray(known_object(cpu.x)); cpu.c = 0; }
/* $B6DABD */
static void eye_shows_pain(u16 eye)
{
    eye_aims_look(eye);
    NewObject = eye;
    start_animation_of_new(0x2D6);
}
NATIVE(0xB6DABD, eye_shows_pain, RTS, X) { ASSUME(OBJ_5C(known_object(cpu.x)) <= 2); eye_shows_pain(cpu.x); cpu.x = CurObject; }
/* $B6DACA */
static void remove_pictures(void)
{
    remove_other_object(BossPicture);
    remove_other_object(BossPicture2);
    remove_other_object(BossLid);
    remove_other_object(BossOtherLid);
}
NATIVE(0xB6DACA, remove_pictures, RTS, 0)
{
    this_object(); known_object(BossPicture); known_object(BossPicture2); known_object(BossLid); known_object(BossOtherLid);
    remove_pictures();
}
static void eye_is_beaten(u16 eye) { OBJ_FRAME(eye) = OBJ_60(eye) = PICTURE_CLOSED; OBJ_STATE(eye) = EYE_RESTS; OBJ_5C(eye) = 0; }

static bool boss_begins(u16 o)                              /* $B6D883. The carry flag of its last spawn */
{
    Boss = o;
    BossRound = 3;
    OBJ_STATE(o)++;
    OBJ_5C(o) = 0;
    OBJ_5E(o) = 0x0303;
    OBJ_62(o) = 0x5000;
    OBJ_6A(o) = 0x1E;
    OBJ_XSPEED(o) = 0x80;
    spawn(SPAWN_EYE);       BossEye = NewObject;
    spawn(SPAWN_EYE_2);     BossOtherEye = NewObject;
    spawn(SPAWN_LID);       BossLid = NewObject;
    spawn(SPAWN_LID_2);     BossOtherLid = NewObject;
    spawn(SPAWN_MOUTH);     BossMouth = NewObject;
    spawn_no_slot(SPAWN_PICTURE); BossPicture = NewObject;
    bool made = spawn_no_slot(SPAWN_PICTURE + 2); BossPicture2 = NewObject;
    reg8(0x2109, 0x7A);
    BossTime = 0x12C;
    return !made;
}

static void water_boss(u16 o, u16 state, bool carry)
{
    switch (state) {
    case 0:
        carry = boss_begins(o);
        /* fall through */
    case 1:
        if (minus(--BossTime)) {
            set_palette_of(o, 0x6C);
            carry = cpu.c;
            OBJ_STATE(BossMouth) = MOUTH_OPENS;
            OBJ_STATE(o)++;
        }
        break;
    case 2:                                                 /* the mouth is open: spits; the Kong's side says which way the spray goes (probably: away from him) */
        if (OBJ_STATE(BossMouth) == 0) {
            u16 turn = row_number(ROW_TURN);
            carry = OBJ_X(o) >= OBJ_X(ActiveKong);
            Tmp1A = turn;
            OBJ_XSPEED(o) = carry ? turn : negate(turn);
            OBJ_60(o) = 0x8000;
            OBJ_5E(o) = row_number(ROW_DROPS_EACH);
            u16 time = row_number(ROW_SPRAYS);
            if (minus(time)) {
                time &= 0x7FFF;
                ExtraTime += 4;
                if (ExtraTurn != 0) { carry = time & 1; time >>= 1; }
            }
            BossTime = time;
            OBJ_STATE(o)++;
            OBJ_5C(o) = 1;
        }
        break;
    case 3:
        if (--BossTime == 0) { OBJ_5C(o) = 0; BossTime = row_number(ROW_AFTER); OBJ_STATE(o)++; carry = false; }
        break;
    case 4:
        if (--BossTime == 0) { OBJ_STATE(o)++; OBJ_STATE(BossMouth) = MOUTH_SHUTS; OBJ_5C(o) = 0; }
        break;
    case 5:
        if (OBJ_STATE(BossMouth) == 0) { OBJ_STATE(o)++; eyes_state(EYE_CLOSES); }
        break;
    case 6:
        if (eyes_rest()) { eyes_state(EYE_OPENS); OBJ_STATE(o)++; }
        break;
    case 7:                                                 /* the eyes are open: now they can be hit */
        if (eyes_rest()) {
            OBJ_STATE(o)++;
            ExtraTurn ^= 1;
            BossTime = ExtraTurn != 0 && ExtraTime != 0 ? ExtraTime : row_number(ROW_WAIT);
            carry = false;
            set_priority(BossLid, 0x3000);
            set_priority(BossOtherLid, 0x3000);
            OBJ_COLLIDES(BossEye) = 0x40;
            OBJ_COLLIDES(BossOtherEye) = 0x40;
        }
        break;
    case 8:
        if (--BossTime == 0) { OBJ_STATE(o)++; eyes_end_round(); }
        break;
    case 9:
        if (eyes_rest()) { next_spray(o); carry = false; }
        break;
    case 10:                                                /* both eyes were closed */
        if (eyes_rest()) {
            if (--BossRound == 0) {
                eye_is_beaten(BossEye);
                eye_is_beaten(BossOtherEye);
                BlinkTimer = 0xFF;
                remove_pictures();
                OBJ_STATE(o) = 12;
                OBJ_STATE(BossMouth) = MOUTH_OPENS;
                play_sound(0x66F);
            } else {
                play_sound(0x66E);
                OBJ_STATE(o)++;
                OBJ_STATE(BossEye) = PIECE_RUNS;
                eye_shows_pain(BossEye);
                OBJ_STATE(BossOtherEye) = PIECE_RUNS;
                eye_shows_pain(BossOtherEye);
            }
        }
        boss_spits(o);
        return;
    case 11:
        if (eyes_rest()) next_spray(o);
        boss_spits(o);
        return;
    case 12:
        if (OBJ_STATE(BossMouth) == 0) {
            OBJ_STATE(o)++;
            if (!(W16(0x0632 + LevelNumber) & 2)) W16(0x073C) = W16(0x074C) = 0;        /* a palette's place is free again (probably) */
            call_y(0xB5803C, SPAWN_PRIZE);                  /* what the level is played for */
            carry = cpu.c;
            OBJ_X(NewObject) = 0x1A0;
            OBJ_Y(NewObject) = 0x166;
        }
        break;
    case 13:
        boss_spits(o);
        return;
    default: NO_SUCH_STATE;
    }
    eyes_blink(carry);
    round_won(o);
    boss_spits(o);
}
NATIVE(0xB6D864, water_boss, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    if (state != 0) {
        ASSUME_ROUND;
        known_object(BossEye); known_object(BossOtherEye); known_object(BossMouth); known_object(ActiveKong);
        if (state < 12) { known_object(BossLid); known_object(BossOtherLid); known_object(BossPicture); known_object(BossPicture2); }
        if (state >= 10 && state <= 12) ASSUME(LevelNumber < 256 && OBJ_5C(BossEye) <= 2 && OBJ_5C(BossOtherEye) <= 2);
    }
    water_boss(o, state, cpu.c);
}

/* ---- $B6DCEB: type 4BC: eyes, lids, the mouth, and the pieces that move them. +60 the picture it goes to, +5E in how many frames each, +62 the piece ---- */
/* $B6DD6D: water flies from the eye */
static void eye_splashes(u16 o)
{
    W16(0x1867) = OBJ_X(o);
    W16(0x1869) = OBJ_Y(o);
    if (!spawn(SPAWN_SPLASH)) return;
    u16 splash = NewObject;
    OBJ_ATTR(splash) = (OBJ_ATTR(splash) & ~0x3000) | (OBJ_ATTR(o) & 0x3000);
    OBJ_ORDER(splash) = (OBJ_ORDER(splash) & ~0x40) | (OBJ_ORDER(o) & 0x40);
}
NATIVE(0xB6DD6D, eye_splashes, RTS, X) { eye_splashes(current_in_x()); cpu.x = CurObject; }

static void part_shows(u16 o)                               /* $B6DD12 */
{
    if (OBJ_MESSAGE(o) != 0) {
        OBJ_MESSAGE(o) = 0;
        if (OBJ_5C(o) < 2) {                                /* hit */
            eye_splashes(o);
            play_sound(0x670);
            OBJ_5C(o)++;
            eye_aims_look(o);
            OBJ_5E(o) = 0x0404;
        }
    }
    if (OBJ_FRAME(o) == OBJ_60(o)) { W8(o + 0x5E) = W8(o + 0x5F); return; }
    bool back = OBJ_FRAME(o) >= OBJ_60(o);
    OBJ_5E(o)--;
    if ((OBJ_5E(o) & 0xFF) != 0) return;
    OBJ_5E(o) |= swap_bytes(OBJ_5E(o));
    OBJ_FRAME(o) += back ? -PICTURE_STEP : PICTURE_STEP;
}
/* the piece that moves over it has run: true = and is gone */
static bool piece_is_done(u16 o)
{
    u16 piece = known_object(OBJ_62(o));
    if (OBJ_STATE(piece) != 0) return false;
    remove_known_object(piece);
    return true;
}
static void pictures_priority(u16 priority) { set_priority(BossPicture, priority); set_priority(BossPicture2, priority); }
static void aims_at(u16 o, u16 picture, int speed) { OBJ_60(o) = picture; OBJ_STATE(o)++; OBJ_5E(o) = row_number(speed); }

static void water_boss_part(u16 o, u16 state)
{
    switch (state) {
    case EYE_RESTS:
        break;
    case EYE_CLOSES:
        OBJ_60(o) = PICTURE_CLOSED;
        OBJ_STATE(o) = 14;
        OBJ_5E(o) = row_number(ROW_EYE_SPEED);
        break;
    case EYE_OPENS:
        spawn_lid_moves(o);
        start_animation_of_new(0x2D2);
        OBJ_STATE(o)++;
        OBJ_62(o) = NewObject;
        OBJ_ANIM_SPEED(NewObject) = row_number(ROW_LID_ANIM);
        /* fall through */
    case 3:
        if (piece_is_done(o)) {
            set_priority(o, 0x3000);
            eye_aims_look(o);
            OBJ_STATE(o) = EYE_RESTS;
            pictures_priority(0x3000);
        }
        break;
    case EYE_BLINKS:
        if (OBJ_60(o) == OBJ_FRAME(o)) { play_sound(0x63E); OBJ_STATE(o) = EYE_RESTS; eye_aims_look(o); }
        break;
    case 5: case 6:
        return;
    case MOUTH_OPENS:
        aims_at(o, PICTURE_MOUTH_OPEN, ROW_MOUTH_SPEED);
        /* fall through */
    case 8:
        if (OBJ_60(o) == OBJ_FRAME(o)) {
            spawn(SPAWN_MOUTH_MOVES);
            start_animation_of_new(0x2D4);
            OBJ_STATE(o)++;
            OBJ_62(o) = NewObject;
            OBJ_ANIM_SPEED(NewObject) = row_number(ROW_MOUTH_ANIM);
        }
        break;
    case 9:
        if (piece_is_done(o)) { set_priority(o, 0x3000); OBJ_STATE(o) = EYE_RESTS; }
        break;
    case PIECE_RUNS:                                        /* its animation sets the next state */
        run_animation();
        return;
    case 11:
        OBJ_STATE(o) = EYE_RESTS;
        return;
    case MOUTH_SHUTS:
        OBJ_STATE(o)++;
        set_priority(o, 0x2000);
        spawn(SPAWN_MOUTH_MOVES);
        start_animation_of_new(0x2D5);
        OBJ_62(o) = NewObject;
        /* fall through */
    case 13:
        if (piece_is_done(o)) aims_at(o, PICTURE_MOUTH_SHUT, ROW_MOUTH_SPEED);
        break;
    case 14:
        if (OBJ_60(o) == OBJ_FRAME(o)) OBJ_STATE(o) = EYE_RESTS;
        break;
    case EYE_ENDS_ROUND:
        aims_at(o, PICTURE_CLOSED, ROW_EYE_SPEED);
        break;
    case 16:
        if (OBJ_60(o) == OBJ_FRAME(o)) {
            OBJ_STATE(o)++;
            set_priority(o, 0x2000);
            set_priority(BossLid, 0x2000);
            set_priority(BossOtherLid, 0x2000);
            spawn_lid_moves(o);
            start_animation_of_new(0x2D3);
            OBJ_62(o) = NewObject;
            OBJ_5E(o) = row_number(ROW_MOUTH_SPEED);
            pictures_priority(0x2000);
        }
        break;
    case 17:
        if (piece_is_done(o)) { OBJ_STATE(o) = EYE_RESTS; OBJ_5E(o) = row_number(ROW_MOUTH_SPEED); eye_aims_look(o); }
        break;
    default: NO_SUCH_STATE;
    }
    part_shows(o);
}
NATIVE(0xB6DCEB, water_boss_part, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    ASSUME_ROUND;
    if (state == 2 || state == 3 || state == 16) { known_object(BossPicture); known_object(BossPicture2); known_object(BossLid); known_object(BossOtherLid); }
    water_boss_part(o, state);
}

/* ---- $B6DFF9: moves and draws the drops, one sprite each ---- */
static void mark_drop(u16 sprite, u16 table) { W16(0x0400 + (sprite >> 4 & 0x1F)) |= b6w(table + (sprite & 0x0C)); }

/* false = it has flown out of the picture or its pictures are through */
static bool drop_moves(u16 d)
{
    if (--DROP_TIME(d) == 0) { DROP_PICTURE(d) = DROP_FALLS; W16(d + 0x0A) = 0x28; DROP_FLAGS(d) |= DROP_IS_BIG; }
    u32 way = (W16(d + 3) | W8(d + 5) << 16) + (u32)(s16)DROP_XSPEED(d);
    W16(d + 3) = way; W8(d + 5) = way >> 16;
    if (DROP_X(d) < Tmp20 || DROP_X(d) >= W16(0x22)) return false;
    DROP_YSPEED(d) += 12;
    way = (W16(d + 7) | W8(d + 9) << 16) + (u32)(s16)DROP_YSPEED(d);
    W16(d + 7) = way; W8(d + 9) = way >> 16;
    if (DROP_Y(d) < Tmp1C || DROP_Y(d) >= Tmp1E) return false;
    u16 anim = DROP_ANIM(d) + DROP_ANIM_SPEED(d);
    DROP_ANIM(d) = anim;
    if (anim < 0x100) return true;
    DROP_PICTURE(d) += 3;
    u8 first = b6b(DROP_PICTURE(d));
    if (first < 0x80) return true;
    ASSUME(first >= 0xFE);
    if (first == 0xFE) return false;
    DROP_PICTURE(d) = W16(DROP_PICTURE(d) + 1);             /* from the beginning. The original reads bank $7E here, not the list: no drop lives that long */
    return true;
}
static void drop_hits_kong(u16 d)
{
    if (DROP_Y(d) >= W16(0x1806) || DROP_Y(d) < W16(0x1802) || DROP_X(d) >= W16(0x1804) || DROP_X(d) < W16(0x1800)) return;      /* the Kong's box */
    DROP_FLAGS(d) |= DROP_HAS_HIT;
    if (!(DROP_FLAGS(d) & DROP_IS_BIG)) { DROP_PICTURE(d) = DROP_FALLS; W16(d + 0x0A) = 0x28; }
    ask_kong_action(0x13);                                  /* also when it does not listen: */
    AskedValue = 0;
    AskedXSpeed = DROP_XSPEED(d) * 2;
    AskedYSpeed = DROP_YSPEED(d) * 2;
}
static void draw_drops(void)
{
    u8 bank = cpu.db;
    DropsShown = 0;
    Tmp1A = OBJ_ATTR(Boss);
    Tmp1C = CameraY - 0x10;
    Tmp1E = Tmp1C + 0xF0;
    Tmp20 = CameraX - 0x10;
    W16(0x22) = Tmp20 + 0x110;
    for (u16 d = DROPS; d != DROPS_END; d += DROP_SIZE) {
        if (DROP_PICTURE(d) == 0) continue;
        W16(0x6E) = d;
        if (!drop_moves(d)) { DROP_PICTURE(d) = 0; continue; }
        W16(0x88) = DROP_X(d) + 0x100 - CameraX;
        W16(0x8A) = DROP_Y(d) + 0x100 - CameraY;
        u16 picture = W16(0x3E) = DROP_PICTURE(d);          /* the picture from before a hit */
        if (!(DROP_FLAGS(d) & DROP_HAS_HIT)) { cpu.db = 0x7E; drop_hits_kong(d); }
        W16(0x3A) = b6w(picture);                           /* tile, sideways, down */
        W16(0x3C) = b6w(picture + 2);
        u16 at = OamPos;
        ASSUME(at >= 0x200 && at < 0x400);
        u16 x = (u16)(s8)W8(0x3B) + W16(0x88);
        W16(at) = x;
        if (!(x & 0x100)) mark_drop(at, 0xE1F8);      /* left of the picture: $100 was added above */
        W8(at + 1) = W8(0x3C) + W8(0x8A);
        W16(at + 2) = W8(0x3A) + Tmp1A;
        if (W16(0x3E) >= DROP_FALLS) mark_drop(at, 0xE1E8);
        OamPos = at + 4;
        DropsShown++;
    }
    cpu.db = bank;
}
NATIVE(0xB6DFF9, draw_drops, RTL, 0) { known_object(Boss); draw_drops(); }
