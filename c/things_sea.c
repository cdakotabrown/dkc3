/* The boss of level $22, under water, and what belongs to it. $B5A511-$B5BAA8. docs/things.md
 * It is a big mouth that opens and closes (Opening, 2..54 pixels) while it swims, first upright, then upside down (StandsUpright). It is hurt when one of its own
 * shots gets into it (probably); the shots are turned round by its two companions, which circle around it.
 * Types: boss $1EC; the two eyes $054; their pupils $058; companions $408; shots $40C, $410 (this one steers to the Kong); bubbles $050. The picture is a
 * background; eyes, pupils and hit boxes are placed around it by hand. */
#include "things.h"

#define LeftEye       W16(0x1B6D)
#define RightEye      W16(0x1B6F)
#define LeftPupil     W16(0x1B71)
#define RightPupil    W16(0x1B73)
#define Body          W16(0x1B7B)               /* type? spawn number $116; follows the boss */
#define Timer         W16(0x1B7D)
#define StepX         W16(0x1B83)               /* how far the boss moved in this frame */
#define StepY         W16(0x1B85)
#define Opening       W16(0x1B87)
#define EyeSpread     W16(0x1B8B)               /* how far the eyes go apart when it closes */
#define EyeSpreadStep W16(0x1B8F)
#define EyeHeight     W16(0x1B91)
#define EyeHeightStep W16(0x1B95)
#define StayWait      W16(0x1B93)
#define Companion1    W16(0x1B97)
#define Companion2    W16(0x1B99)
#define Companions    W16(0x1B9B)               /* how many are left */
#define Bites         W16(0x1B9D)
#define StayTimes     W16(0x1B9F)               /* low byte: frames between closing and opening; the word at $1BA0: between opening and closing */
#define StayTimes2    W16(0x1BA0)
#define Shake         W16(0x1BA1)
#define Lean          W16(0x1BA3)
#define LeanStep      W16(0x1BA7)
#define ShakePixels   W16(0x1BA5)
#define ShotsOut      W16(0x1BA9)
#define StandsUpright W16(0x15E4)
#define ShakeTime     W16(0x15E6)
#define ShakeMirrored W16(0x15E2)
#define UprightBit    W16(0x0038)               /* scratch: bit 15 */
#define UPRIGHT       (UprightBit & 0x8000)

/* fields */
#define MOUTH_MODE(o)   OBJ_5C(o)               /* low byte: now (table $B5AA3E); high byte: next */
#define MOUTH_SPEED(o)  OBJ_5E(o)
#define MOUTH_AT(o)     OBJ_60(o)               /* Opening * 256 */
#define IS_RIGHT_ONE(o) minus(OBJ_68(o))        /* pupils and companions */

static u16 by_hits(void)       { ASSUME(HitsLeft >= 1 && HitsLeft <= 5); return b5w(0xB9AF + (HitsLeft - 1) * 2); }        /* $B5B99A: the numbers for this stage */
static u16 by_companions(void) { ASSUME(Companions <= 2); return b5w(0xBA63 + Companions * 2); }            /* $B5B9A5 */
NATIVE(0xB5B99A, by_hits, RTS, X | Y | C) { cpu.y = by_hits(); cpu.c = 0; }
NATIVE(0xB5B9A5, by_companions, RTS, X | Y) { cpu.y = by_companions(); }
#define RANGES ASSUME(HitsLeft <= 5)            /* counted down from 5; Companions is looked at in by_companions() */

/* $B5B97A: a state for eyes and pupils; $B5B993: for the body */
static void set_eyes(u16 state) { OBJ_STATE(held(LeftPupil)) = OBJ_STATE(held(RightPupil)) = OBJ_STATE(held(LeftEye)) = OBJ_STATE(held(RightEye)) = state; }
static void set_body(u16 state) { OBJ_STATE(held(Body)) = state; }
NATIVE(0xB5B97A, set_eyes, RTS, X) { set_eyes(cpu.a); }
NATIVE(0xB5B993, set_body, RTS, X) { set_body(cpu.a); }

/* $B5B959: both second subtractions take the borrow of the first along */
static void place_picture(void)
{
    u16 o = this_object();
    BossPictureX = negate(OBJ_X(o) - CameraX - 0x85 - (OBJ_X(o) < CameraX));
    BossPictureY = negate(OBJ_Y(o) - CameraY - 0x65 - (OBJ_Y(o) < CameraY));
}
NATIVE(0xB5B959, sea_place_picture, RTS, X) { ASSUME(cpu.x == CurObject); place_picture(); }

/* ---- the mouth ---- */

static void swap_modes(u16 o) { MOUTH_MODE(o) = swap_bytes(MOUTH_MODE(o)); }
/* $B5AA4F: at each end the next mode begins */
static bool move_mouth(void)
{
    u16 o = this_object();
    bool carry = MOUTH_AT(o) + MOUTH_SPEED(o) > 0xFFFF;
    MOUTH_AT(o) += MOUTH_SPEED(o);
    Opening = MOUTH_AT(o) >> 8;
    if (Opening < 0x80) carry = Opening >= 0x37;
    if (Opening >= 0x80 || Opening < 3) {
        Opening = 2;
        if (minus(MOUTH_SPEED(o))) swap_modes(o);
    } else if (Opening >= 0x37) {
        Opening = 0x36;
        if (!minus(MOUTH_SPEED(o))) swap_modes(o);
    }
    return carry;
}
static void turn_mouth(void) { u16 o = this_object(); MOUTH_SPEED(o) = -MOUTH_SPEED(o); }      /* $B5AB1C */
/* the results are the carry flag as the original leaves it */
static bool run_mouth(void)
{
    u16 o = this_object();
    switch (MOUTH_MODE(o) & 0xFF) {
    case 0: break;                              /* (the table's entry is an rts of the next boss, $B5E22B) */
    case 1: return move_mouth();
    case 2: turn_mouth(); MOUTH_MODE(o) = 0x201; return move_mouth();                          /* to and fro */
    case 3:                                     /* stays, then turns; Bites counts, 0 = without end */
        if (--StayWait != 0) break;
        if (!minus(MOUTH_SPEED(o))) StayWait = StayTimes & 0xFF;
        else {
            if (Bites != 0 && --Bites == 0) { MOUTH_MODE(o) = 0; break; }
            StayWait = StayTimes2 & 0xFF;
        }
        turn_mouth();
        MOUTH_MODE(o) = 0x301;
        break;
    case 4:
        StayWait = (minus(MOUTH_SPEED(o)) ? StayTimes : StayTimes2) & 0xFF;
        MOUTH_MODE(o) = 0x301;
        return move_mouth();
    case 5: MOUTH_SPEED(o) = 0x300; MOUTH_MODE(o) = 0x706; return move_mouth();                /* trembles, less and less */
    case 6:
        if (Opening <= 0x13 && minus(MOUTH_SPEED(o))) { Opening = 0x13; turn_mouth(); }
        MOUTH_SPEED(o) += minus(MOUTH_SPEED(o)) ? 5 : -5;
        return move_mouth();
    case 7: turn_mouth(); MOUTH_MODE(o) = 0x706; return move_mouth();
    default: ASSUME(!"a mode of the mouth: 0-7");
    }
    return false;
}
NATIVE(0xB5AA31, run_mouth, RTS, C) { cpu.c = run_mouth(); }

/* $B5ACBF, $B5ACD1 */
static u16 eye_spread(void) { u16 v = ((u16)(0x36 - Opening) >> 1) - 0x10; return minus(v) ? 0 : v; }
static u16 part_of_opening(u8 percent) { return hw_divide(hw_multiply(percent, Opening), 100, NULL); }
NATIVE(0xB5ACBF, eye_spread, RTS, A | X | Y) { cpu.a = eye_spread(); }
NATIVE(0xB5ACD1, part_of_opening, RTS, A | X | Y) { u16 x = cpu.x, y = cpu.y; cpu.a = part_of_opening(cpu.a); cpu.x = x; cpu.y = y; }

/* $B5AB25: puts everything that belongs to it in its place */
static void place_parts(void)
{
    u16 o = this_object();
    UprightBit = UprightBit >> 1 | (StandsUpright & 1) << 15;
    StepX = OBJ_X(o) - OBJ_X_BEFORE(o);
    StepY = OBJ_Y(o) - OBJ_Y_BEFORE(o);
    OBJ_X_BEFORE(o) = OBJ_X(o);
    OBJ_Y_BEFORE(o) = OBJ_Y(o);
    place_picture();

    u16 lean = minus(ShakePixels) ? negate(ShakePixels) : ShakePixels;
    /* bug: bit 7 of the word is looked at here, not bit 15 (the accumulator is 8 bits wide): the side it had 8 calls ago, if nobody else used $38 */
    lean = hw_divide(hw_multiply(lean, UprightBit & 0x80 ? 0x3C : 0x28), 0x80, NULL);
    if (minus(ShakePixels)) lean = -lean;
    if (StandsUpright == 0) lean = -lean;
    LeanStep = lean - Lean;
    Lean = lean;

    u16 spread = eye_spread();
    EyeSpreadStep = spread - EyeSpread;
    EyeSpread = spread;
    u16 eye = held(LeftEye);
    OBJ_X(eye) = OBJ_X(o) - spread - 10 + Lean;
    u16 height = (UPRIGHT ? negate(part_of_opening(0x3C)) : part_of_opening(0x28)) - 8;
    EyeHeightStep = height - EyeHeight;
    EyeHeight = height;
    u16 y = height - 0x14 + OBJ_Y(o);
    OBJ_Y(eye) = y;
    eye = held(RightEye);
    OBJ_X(eye) = eye_spread() + OBJ_X(o) + 10 + Lean;
    OBJ_Y(eye) = y;

    u16 step_y = EyeHeightStep + StepY;
    u16 pupil = held(LeftPupil);
    OBJ_X(pupil) += StepX + LeanStep - EyeSpreadStep;
    OBJ_Y(pupil) += step_y;
    pupil = held(RightPupil);
    OBJ_X(pupil) += StepX + LeanStep + EyeSpreadStep;
    OBJ_Y(pupil) += step_y;

    /* after a hit it shakes from side to side, less and less: sine * time, with the signed multiplier of the PPU */
    if (ShakeTime != 0) ShakeTime--;
    u8 strength = ShakeTime >> 2;
    u16 sine = rom16(0xB9F278 + (ShakeTime << 4 & 0x1FF));
    reg8(0x211C, strength);
    reg8(0x211B, sine);
    reg8(0x211B, sine >> 8);
    u16 shake = (s16)sine * (s8)strength;
    if (ShakeMirrored) shake = -shake;
    Shake = shake;
    ShakePixels = sign_extend(shake >> 8);
    u16 body = held(Body);
    OBJ_X(body) = (StandsUpright ? 0 : negate(ShakePixels)) + OBJ_X(o);
    OBJ_Y(body) = (UPRIGHT ? 0 : Opening) - 0x18 + OBJ_Y(o);
}
NATIVE(0xB5AB25, place_parts, RTS, X) { place_parts(); cpu.x = CurObject; }

/* $B5A631: how far the picture may move ($CC = who has the borders in +$4C..+$52; 0 = nobody, probably) */
static void set_borders(void)
{
    u16 o = this_object();
    if (OBJ_STATE(o) == 12 || OBJ_STATE(o) == 13) { W16(0x00CC) = 0; return; }
    W16(0x00CC) = o;
    u16 borders = b5w(0xA663 + HitsLeft * 2);
    OBJ_4C(o) = b5w(borders);
    OBJ_4E(o) = b5w(borders + 2);
    OBJ_50(o) = b5w(borders + 4);
    OBJ_52(o) = b5w(borders + 6);
}
NATIVE(0xB5A631, set_borders, RTS, 0) { ASSUME(cpu.x == CurObject); RANGES; set_borders(); }

/* ---- contact ---- */

/* $B5B321: does the object touch the boss: first the upper half, then the lower? Bug: while it stands upside down the second box uses X as $B68012 leaves it,
 * the object being run, not the boss: a shot is compared with its own height then. */
static bool is_in_mouth(u16 object)
{
    u16 b = held(BossObject);
    u16 more = object == ActiveKong ? 5 : 0;
    if (StandsUpright) {
        if (is_inside(object, OBJ_X(b) - 0x2B, OBJ_X(b) + 0x2B, OBJ_Y(b) - Opening - 0x48, OBJ_Y(b) - Opening - 0x1A + more)) return true;
        Tmp1E = OBJ_Y(b) - 0x18;
    } else {
        if (is_inside(object, OBJ_X(b) - 0x2B, OBJ_X(b) + 0x35, OBJ_Y(b) - 0x48, OBJ_Y(b) - 0x1A + more)) return true;
        Tmp1E = OBJ_Y(this_object()) + Opening - 0x18;
    }
    Tmp20 = Tmp1E + 0x38;
    return is_in_tmp_box(object);
}
NATIVE(0xB5B321, is_in_mouth, RTS, X | Y | C) { cpu.c = is_in_mouth(held(cpu.y)); }

/* $B5B3C0: the place of the object gets something (spawn number $0C: a splash or a star, probably) */
static void spawn_splash(u16 at)
{
    spawn(0x0C);
    OBJ_X(NewObject) = OBJ_X(at);
    OBJ_Y(NewObject) = OBJ_Y(at);
    OBJ_ORDER(NewObject) = 0xF8;
}
NATIVE(0xB5B3C0, spawn_splash, RTS, X | Y) { u16 at = held(cpu.y); spawn_splash(at); cpu.x = NewObject; cpu.y = at; }
NATIVE(0xB5B3BC, spawn_splash_far, RTL, X | Y) { native_spawn_splash(); }           /* for another bank; no caller found */
static bool splash_in_mouth(u16 object)         /* the three lines that every state has */
{
    if (!is_in_mouth(object)) return false;
    spawn_splash(object);
    put_priority(NewObject, 0x3000);
    return true;
}

/* $B5A971 */
static void touch_kong(void)
{
    u16 kong = held(ActiveKong);
    if (OBJ_COLLIDES(kong) & 0x100) return;
    if (splash_in_mouth(kong)) ask_kong_23();
}
NATIVE(0xB5A971, sea_touch_kong, RTS, 0) { touch_kong(); }

/* $B5A994: a contact with the opened mouth: result 2 (the Kong attacks, probably) hurts the boss */
static void look_for_hit(void)
{
    u16 o = this_object(), result;
    if (Opening <= 0x14) return;
    load_hit_box((StandsUpright ? 0x21 : 0x1F) + (Opening < 0x1B));
    if (!kong_contact3(0, 0, 0x3A0, &result) || result != 2) return;
    u16 kong = held(cpu.y);
    play_sound(0x674);
    play_sound(0x575);
    ShakeTime = 0x80;
    ShakeMirrored = minus(OBJ_X(kong) - OBJ_X(o));
    OBJ_STATE(o) = 4;
    MOUTH_MODE(o) = 5;
    set_eyes(2);
    set_body(3);
    if (!ask_kong(0x13)) return;                /* the Kong is thrown back */
    AskKongValue0 = minus(OBJ_XSPEED(held(ActiveKong))) ? 0x400 : 0xFC00;
    AskKongValue1 = AskKongValue2 = 0;
}
NATIVE(0xB5A994, look_for_hit, RTS, 0) { look_for_hit(); }

/* ---- the states of the boss ---- */

/* $B5A622: how nearly all of them end */
static void end_frame(void)
{
    touch_kong();
    run_mouth();
    place_parts();
    set_borders();
}
/* $B5A952 */
static void spawn_companions(void)
{
    spawn(0x118); Companion1 = NewObject;
    spawn(0x11A); Companion2 = NewObject;
    Companions = 2;
}
NATIVE(0xB5A952, spawn_companions, RTS, 0) { spawn_companions(); }

static void go_to(u16 x, u16 y, u16 rate, u16 time)
{
    u16 o = this_object();
    OBJ_62(o) = x;
    OBJ_64(o) = y;
    OBJ_66(o) = rate;
    OBJ_6A(o) = time;
    OBJ_MOVEMENT(o) = 0x14;
}
static void start_mouth(u16 mode, u16 speed) { u16 o = this_object(); MOUTH_MODE(o) = mode; MOUTH_SPEED(o) = speed; }

static void sea_waits_for_kong(void)            /* $B5A5E1, state 1 */
{
    if (OBJ_Y(held(ActiveKong)) >= 0x23D) { OBJ_STATE(this_object())++; start_mouth(1, 0x100); Timer = 20; }
    end_frame();
}
static u16 spawn_part(u16 number) { spawn_no_slot(number); return NewObject; }
static void sea_begins(void)                    /* $B5A550, state 0 */
{
    u16 o = BossObject = this_object();
    OBJ_Y(o) = 0x308;
    HitsLeft = 5;
    OBJ_X_BEFORE(o) = OBJ_X(o);
    OBJ_Y_BEFORE(o) = OBJ_Y(o);
    OBJ_STATE(o)++;
    LeftEye = spawn_part(0x10E);
    RightEye = spawn_part(0x110);
    LeftPupil = spawn_part(0x112);
    OBJ_X(LeftPupil) = OBJ_X(o) - 10;
    u16 y = OBJ_Y(LeftPupil) = OBJ_Y(o) - 0x1C;
    RightPupil = spawn_part(0x114);
    OBJ_X(RightPupil) = OBJ_X(o) + 10;
    OBJ_Y(RightPupil) = y;
    spawn(0x116);
    Body = NewObject;
    EyeHeight = 0xFFF8;
    StandsUpright = 1;
    set_eyes(1);
    set_body(1);
    sea_waits_for_kong();
}
/* $B5A602, state 2, and $B5A75E, state 9: opens; the companions come after a while */
static void open_mouth(u16 pause)
{
    if (Timer != 0 && --Timer == 0) spawn_companions();
    if (Opening == 0x36) { OBJ_STATE(this_object())++; Timer = pause; }
    end_frame();
}
static void sea_opens(void)       { open_mouth(20); }
static void sea_opens_again(void) { open_mouth(80); }

/* the companions are gone: it bites (state 6) */
static void begin_biting(u16 record)
{
    u16 o = this_object();
    OBJ_STATE(o) = 6;
    MOUTH_MODE(o) = 4;
    Bites = 0;
    MOUTH_SPEED(o) = b5w(record);
    StayTimes = b5w(record + 2);
    set_body(6);
}
static void sea_shoots(void)                    /* $B5A67F, state 3 */
{
    if (--Timer == 0) {
        spawn(0x11C);
        play_sound(0x66C);
        play_sound(0x56D);
        u16 record = by_companions(), least = b5w(record + 0x12), most = b5w(record + 0x14);
        Timer = random_below(most - least, most >= least) + least;
    }
    if (Companions == 0) begin_biting(by_hits() + 9);
    end_frame();
}
static void sea_shakes(void)                    /* $B5A6D9, state 4: after a hit */
{
    if (ShakeTime == 0) {
        OBJ_STATE(this_object())++;
        set_eyes(4);
        set_body(5);
        start_mouth(1, 0xFC00);
        Timer = 20;
    }
    if (ShakeTime < 0x40) touch_kong();
    run_mouth();
    place_parts();                              /* the borders stay */
}
static void sea_closes(void)                    /* $B5A711, state 5: one hit less */
{
    u16 o = this_object();
    if ((MOUTH_MODE(o) & 0xFF) == 0 && --Timer == 0) {
        ASSUME(HitsLeft != 0);                  /* with none left he dies (state 18, from this table) and is not hit again; from 0 the original would read far behind the table, in the next bank */
        HitsLeft--;
        OBJ_STATE(o) = b5w(0xBA9F + HitsLeft * 2);
    }
    end_frame();
}
static void sea_bites(void) { look_for_hit(); end_frame(); }                                   /* $B5A72F, state 6 */
static void sea_goes_down(void)                 /* $B5A750, state 8 */
{
    if (run_movement()) OBJ_STATE(this_object()) = 20;
    end_frame();
}
static void sea_starts_down(void)               /* $B5A735, state 7 */
{
    OBJ_STATE(this_object())++;
    go_to(OBJ_X(this_object()), 0x44A, 11, 0x78);
    sea_goes_down();
}
static void sea_shoots_steering(void)           /* $B5A781, state 10: one steering shot at a time, soon after the last one is gone */
{
    if (Companions == 0) begin_biting(by_hits() + 15);
    else if (--Timer == 0) { Timer = b5w(by_companions() + 0x19); spawn(0x11E); }
    else {
        u16 out = ShotsOut;
        ShotsOut = 0;
        if (out == 0 && Timer > 0x1E) Timer = 0x1E;
    }
    end_frame();
}
static void sea_goes_deeper(void)               /* $B5A7F2, state 12 */
{
    if (run_movement()) { OBJ_STATE(this_object())++; start_mouth(1, 0x100); }
    end_frame();
}
static void sea_starts_deeper(void)             /* $B5A7D7, state 11 */
{
    OBJ_STATE(this_object())++;
    go_to(OBJ_X(this_object()), 0x561, 8, 0x8C);
    sea_goes_deeper();
}
static void sea_waits_deep(void)                /* $B5A807, state 13 */
{
    if (OBJ_Y(held(ActiveKong)) >= 0x4F6) {
        OBJ_STATE(this_object())++;
        start_mouth(1, 0xFC00);
        go_to(OBJ_X(this_object()), 0x4B0, 12, 0x50);
    }
    end_frame();
}
static void sea_comes_back(void)                /* $B5A83A, state 14 */
{
    if (run_movement()) OBJ_STATE(this_object())++;
    end_frame();
}
static void sea_blows(void)                     /* $B5A86B, state 16: now and then seven bubbles */
{
    if (Bites == 0) { OBJ_STATE(this_object()) = 21; Timer = b5w(by_hits() + 0x2C); }
    else if (--Timer == 0) {
        play_sound(0x671);
        W16(0x1C15) = 7;
        u16 record = by_hits(), number = 0x120;
        Timer = b5w(record + 14);
        record += 16;
        do {
            spawn_no_slot(number);
            OBJ_XSPEED(NewObject) = b5w(record);
            OBJ_YSPEED(NewObject) = b5w(record + 2);
            record += 4;
            number += 2;
        } while (--W16(0x1C15) != 0);
    }
    look_for_hit();
    end_frame();
}
static void sea_starts_blowing(void)            /* $B5A845, state 15 */
{
    u16 o = this_object();
    MOUTH_MODE(o) = 4;
    StandsUpright = 0;
    u16 record = by_hits();
    Bites = b5w(record);
    MOUTH_SPEED(o) = b5w(record + 2);
    StayTimes = b5w(record + 4);
    Timer = b5w(record + 12);
    OBJ_STATE(o)++;
    sea_blows();
}
static void sea_bites_quickly(void)             /* $B5A8CA, state 17: until Bites is used up */
{
    u16 o = this_object();
    if (MOUTH_MODE(o) == 0) OBJ_STATE(o) = 15;
    look_for_hit();
    end_frame();
}
static void sea_dies(void)                      /* $B5A8DB, state 18 */
{
    OBJ_STATE(this_object())++;
    set_eyes(7);
    set_body(3);
    spawn_level_prize_slot(0x160);
    play_sound(0x676);
    play_sound(0x577);
    look_for_hit();
    end_frame();
}
static void sea_waits_below(void)               /* $B5A906, state 20 */
{
    if (OBJ_Y(held(ActiveKong)) >= 0x3A5) { OBJ_STATE(this_object()) = 9; start_mouth(1, 0x100); Timer = 20; }
    end_frame();
}
static void sea_rests(void)                     /* $B5A92B, state 21 */
{
    if (--Timer == 0) {
        u16 o = this_object(), record = by_hits();
        OBJ_STATE(o) = 17;
        MOUTH_MODE(o) = 4;
        Bites = b5w(record + 6);
        MOUTH_SPEED(o) = b5w(record + 8);
        StayTimes = b5w(record + 10);
    }
    end_frame();
}
static void sea_boss(u16 state)
{
    if (FreezeFlags & 4) { place_picture(); return; }
    switch (state) {
    case 0:  sea_begins(); break;
    case 1:  sea_waits_for_kong(); break;
    case 2:  sea_opens(); break;
    case 3:  sea_shoots(); break;
    case 4:  sea_shakes(); break;
    case 5:  sea_closes(); break;
    case 6: case 19: sea_bites(); break;
    case 7:  sea_starts_down(); break;
    case 8:  sea_goes_down(); break;
    case 9:  sea_opens_again(); break;
    case 10: sea_shoots_steering(); break;
    case 11: sea_starts_deeper(); break;
    case 12: sea_goes_deeper(); break;
    case 13: sea_waits_deep(); break;
    case 14: sea_comes_back(); break;
    case 15: sea_starts_blowing(); break;
    case 16: sea_blows(); break;
    case 17: sea_bites_quickly(); break;
    case 18: sea_dies(); break;
    case 20: sea_waits_below(); break;
    case 21: sea_rests(); break;
    default: ASSUME(!"a state of the boss: 0-21");
    }
}
NATIVE(0xB5A511, sea_boss, OBJ, 0) { enter_state(); if (state_index() != 0) RANGES; sea_boss(state_index()); }         /* state 0 sets them */
NATIVE(0xB5A550, sea_begins, OBJ, 0) { enter_state(); sea_begins(); }
NATIVE(0xB5A5E1, sea_waits_for_kong, OBJ, 0) { enter_state_70(); RANGES; sea_waits_for_kong(); }
NATIVE(0xB5A602, sea_opens, OBJ, 0) { enter_state(); RANGES; sea_opens(); }
NATIVE(0xB5A67F, sea_shoots, OBJ, 0) { enter_state(); RANGES; sea_shoots(); }
NATIVE(0xB5A6D9, sea_shakes, OBJ, 0) { enter_state(); RANGES; sea_shakes(); }
NATIVE(0xB5A711, sea_closes, OBJ, 0) { enter_state(); RANGES; sea_closes(); }
NATIVE(0xB5A72F, sea_bites, OBJ, 0) { enter_state(); RANGES; sea_bites(); }
NATIVE(0xB5A735, sea_starts_down, OBJ, 0) { enter_state(); RANGES; sea_starts_down(); }
NATIVE(0xB5A750, sea_goes_down, OBJ, 0) { enter_state_70(); RANGES; sea_goes_down(); }
NATIVE(0xB5A75E, sea_opens_again, OBJ, 0) { enter_state(); RANGES; sea_opens_again(); }
NATIVE(0xB5A781, sea_shoots_steering, OBJ, 0) { enter_state(); RANGES; sea_shoots_steering(); }
NATIVE(0xB5A7D7, sea_starts_deeper, OBJ, 0) { enter_state(); RANGES; sea_starts_deeper(); }
NATIVE(0xB5A7F2, sea_goes_deeper, OBJ, 0) { enter_state_70(); RANGES; sea_goes_deeper(); }
NATIVE(0xB5A807, sea_waits_deep, OBJ, 0) { enter_state(); RANGES; sea_waits_deep(); }
NATIVE(0xB5A83A, sea_comes_back, OBJ, 0) { enter_state(); RANGES; sea_comes_back(); }
NATIVE(0xB5A845, sea_starts_blowing, OBJ, 0) { enter_state(); RANGES; sea_starts_blowing(); }
NATIVE(0xB5A86B, sea_blows, OBJ, 0) { enter_state(); RANGES; sea_blows(); }
NATIVE(0xB5A8CA, sea_bites_quickly, OBJ, 0) { enter_state(); RANGES; sea_bites_quickly(); }
NATIVE(0xB5A8DB, sea_dies, OBJ, 0) { enter_state(); RANGES; sea_dies(); }
NATIVE(0xB5A900, sea_is_dead, OBJ, 0) { enter_state(); RANGES; sea_bites(); }
NATIVE(0xB5A906, sea_waits_below, OBJ, 0) { enter_state(); RANGES; sea_waits_below(); }
NATIVE(0xB5A92B, sea_rests, OBJ, 0) { enter_state(); RANGES; sea_rests(); }

/* ---- the eyes, type $054, and the pupils, type $058 ---- */

enum { EYE_CLOSED = 0x3AC, EYE_OPEN = 0x3A7 };
void show_pupils(u16 visible) { OBJ_VISIBLE(held(LeftPupil)) = OBJ_VISIBLE(held(RightPupil)) = visible; }        /* $B5ADB0 */
NATIVE(0xB5ADA8, hide_pupils, RTS, X) { show_pupils(HIDDEN); }
NATIVE(0xB5ADAD, unhide_pupils, RTS, 0) { show_pupils(0); }
static void begin_blink(u16 eye)                /* $B5ADBD */
{
    OBJ_FRAME(eye) = EYE_CLOSED;
    OBJ_STATE(eye) = 6;
    OBJ_5E(eye) = 8;
    play_sound(0x73E);
}
NATIVE(0xB5ADBD, begin_blink, RTS, X | Y) { begin_blink(held(cpu.y)); }

static void sea_eye(u16 state)
{
    u16 o = this_object();
    switch (state) {
    case 0: break;
    case 1:
        if (o == LeftEye && random_below(0xFF, true) < 2) {
            begin_blink(o);
            begin_blink(held(RightEye));
            show_pupils(HIDDEN);
        } else { ASSUME(OBJ_5C(o) <= 16); OBJ_FRAME(o) = b5w(0xADD7 + OBJ_5C(o)); }       /* by where the pupil is */
        break;
    case 2: case 4:                             /* hurt */
        OBJ_FRAME(o) = EYE_CLOSED;
        OBJ_5E(o) = 10;
        OBJ_STATE(o)++;
        show_pupils(HIDDEN);
        play_sound(0x73E);
        break;
    case 3:
        if (--OBJ_5E(o) == 0) { OBJ_STATE(o) = 0; OBJ_FRAME(o) = EYE_OPEN; show_pupils(0); }
        break;
    case 5: case 6:
        if (--OBJ_5E(o) == 0) { OBJ_STATE(o) = 1; show_pupils(0); }
        break;
    case 7: OBJ_FRAME(o) = EYE_CLOSED; show_pupils(HIDDEN); break;
    default: ASSUME(!"a state of the eyes: 0-7");
    }
}
NATIVE(0xB5ACF7, sea_eye, OBJ, 0) { enter_state(); sea_eye(state_index()); }
NATIVE(0xB5AD0A, sea_eye_0, OBJ, 0) { enter_state(); sea_eye(0); }
NATIVE(0xB5AD0D, sea_eye_1, OBJ, 0) { enter_state(); sea_eye(1); }
NATIVE(0xB5AD38, sea_eye_2, OBJ, 0) { enter_state(); sea_eye(2); }
NATIVE(0xB5AD52, sea_eye_3, OBJ, 0) { enter_state(); sea_eye(3); }
NATIVE(0xB5AD64, sea_eye_4, OBJ, 0) { enter_state(); sea_eye(4); }
NATIVE(0xB5AD7E, sea_eye_5, OBJ, 0) { enter_state(); sea_eye(5); }
NATIVE(0xB5AD8D, sea_eye_6, OBJ, 0) { enter_state(); sea_eye(6); }
NATIVE(0xB5AD9C, sea_eye_7, OBJ, 0) { enter_state(); sea_eye(7); }

/* For a direction given by Tmp1A, Tmp1C (distances) and Tmp1E (signs): the smaller distance / the larger one is looked up in a list of borders at `borders`:
 * -> how many it is behind. Leaves bit 15 of Tmp1E = a is above b, turned round when it is more to the side. ($B5AE8D-$B5AF10 and $B5B76D-$B5B7D0) */
static u16 slope(u16 borders)
{
    bool above = Tmp1E & 2, flat = Tmp1C < Tmp1A;
    u16 ratio = flat ? hw_divide(swap_bytes(Tmp1C), Tmp1A, NULL) : hw_divide(swap_bytes(Tmp1A), Tmp1C, NULL);
    if (above != flat) Tmp1E |= 0x8000;
    Tmp20 = (u16)(ratio + 1) >= 0x100 ? 0xFF : ratio + 1;
    u16 n = 0;
    while (b5b(borders + n) < Tmp20) n++;
    return n;
}

/* $B5AE7A: where the pupil has to go: towards the Kong, at the edge of its eye */
static void pupil_looks(void)
{
    u16 o = this_object(), eye = held(IS_RIGHT_ONE(o) ? RightEye : LeftEye), b = held(BossObject);
    compare_places(eye, held(ActiveKong));
    u16 at = slope(0xAF7B) * 2, place;
    if (minus(Tmp1E)) at += 8;
    if (Tmp1E & 1) place = b5w((Tmp1E & 2 ? 0xAFAF : 0xAF9F) + at);
    else           place = b5w((Tmp1E & 2 ? 0xAF8F : 0xAF7F) + at);
    OBJ_5C(eye) = Tmp1E & 2 ? 0x10 : at;        /* its picture */
    Tmp1A = sign_extend(place);
    OBJ_62(o) = (IS_RIGHT_ONE(o) ? EyeSpread + 10 : negate(EyeSpread) - 10) + Lean + OBJ_X(b) + Tmp1A;
    OBJ_64(o) = sign_extend(swap_bytes(place)) + OBJ_Y(b) - 0x14 + EyeHeight;
}
NATIVE(0xB5AE7A, pupil_looks, RTS, X) { pupil_looks(); cpu.x = CurObject; }

static void sea_pupil(u16 state)
{
    u16 o = this_object();
    switch (state) {
    case 0: case 5: case 6: case 7: break;
    case 1:
        pupil_looks();
        OBJ_MOVEMENT(o) = 0x14;
        OBJ_6A(o) = 10;
        just_move();
        break;
    case 2:                                     /* hurt: they roll */
        OBJ_60(o) = 0;
        OBJ_62(o) = 0x400;
        OBJ_XSPEED(o) = o == LeftPupil ? 0xA00 : 0xF600;
        OBJ_MOVEMENT(o) = 0x10A;
        OBJ_STATE(o)++;
        break;
    case 3: {
        u16 b = held(BossObject);
        OBJ_5C(o) = (IS_RIGHT_ONE(o) ? EyeSpread + 10 : negate(EyeSpread) - 10) + Lean + OBJ_X(b);
        OBJ_5E(o) = OBJ_Y(b) - 0x14 + EyeHeight;
        just_move();
        OBJ_XSPEED(o) -= 4;
        break;
    }
    case 4: OBJ_STATE(o) = 1; break;
    default: ASSUME(!"a state of the pupils: 0-7");
    }
}
NATIVE(0xB5ADE9, sea_pupil, OBJ, 0) { enter_state(); sea_pupil(state_index()); }
NATIVE(0xB5ADFC, sea_pupil_0, OBJ, 0) { enter_state(); sea_pupil(0); }
NATIVE(0xB5ADFF, sea_pupil_1, OBJ, 0) { enter_state(); sea_pupil(1); }
NATIVE(0xB5AE13, sea_pupil_2, OBJ, 0) { enter_state(); sea_pupil(2); }
NATIVE(0xB5AE32, sea_pupil_3, OBJ, 0) { enter_state(); sea_pupil(3); }
NATIVE(0xB5AE71, sea_pupil_4, OBJ, 0) { enter_state(); sea_pupil(4); }

/* ---- the companions, type $408 ---- */

/* $B5B156 */
static void companion_touches(void) { load_own_hit_box(); kong_contact3(0, 0, 0x300, NULL); }
NATIVE(0xB5B156, companion_touches, RTS, 0) { companion_touches(); }

/* $B5B168: swims up and down beside the boss (movement program 6 with +$5E, +$64, +$66) */
static void companion_hovers(void)
{
    u16 o = this_object(), record = by_hits();
    OBJ_5E(o) = OBJ_Y(held(BossObject)) - 0x38;
    OBJ_64(o) = b5w(record + 1);
    OBJ_66(o) = OBJ_YTARGET(o) = b5w(record + (IS_RIGHT_ONE(o) ? 5 : 3));
    OBJ_YSPEED(o) = 0;
    OBJ_MOVEMENT(o) = 0x106;
}
NATIVE(0xB5B168, companion_hovers, RTS, X) { RANGES; companion_hovers(); cpu.x = CurObject; }

static void companion_comes(void)               /* $B5AFFA, state 1 */
{
    u16 o = this_object();
    companion_touches();
    if (run_movement()) {
        OBJ_STATE(o)++;
        put_priority(o, 0x2000);
        OBJ_ORDER(o) = 0xDC;
        if (o == Companion1) {
            /* the one on the Kong's side gets 0, the other $8000. Bug: for a Kong on the right both writes go to the second one ($B5B033 loads Y, not X). */
            if (minus(OBJ_X(held(ActiveKong)) - OBJ_X(held(BossObject)))) OBJ_68(held(Companion1)) = 0;
            OBJ_68(held(Companion2)) = 0x8000;
        }
        companion_hovers();
    }
    animate_and_end();
}
static void companion_begins(void)              /* $B5AFCC, state 0: out of the mouth to one side */
{
    u16 o = this_object(), b = held(BossObject);
    OBJ_X(o) = OBJ_X(b);
    OBJ_62(o) = OBJ_X(b) + (IS_RIGHT_ONE(o) ? 0x2A : -0x2A);
    OBJ_Y(o) = OBJ_64(o) = OBJ_Y(b) - 0x38;
    OBJ_66(o) = 0;
    OBJ_6A(o) = b5w(by_hits() + 7);
    OBJ_STATE(o)++;
    companion_comes();
}
/* half a circle around the boss to the other side; `forward`: which way round */
static void start_half_circle(u16 o, bool forward)
{
    OBJ_5C(o) = OBJ_X(held(BossObject));
    OBJ_5E(o) = OBJ_Y(o);
    OBJ_60(o) = forward ? 0x4000 : 0xC000;
    OBJ_64(o) = forward ? 0xC000 : 0x4000;
    OBJ_XSPEED(o) = forward ? 0x400 : 0xFC00;
    OBJ_62(o) = 0x2600;                         /* radius $26 (probably) */
    OBJ_MOVEMENT(o) = 0x19;
    OBJ_STATE(o)++;
}
static void companion_guards(void)              /* $B5B041, state 2: when the Kong goes to the other side they change places, one before, one behind the boss */
{
    u16 o = this_object(), b = held(BossObject);
    companion_touches();
    run_movement();
    if (OBJ_68(o) == 0) {
        u16 side = W16(0x1C15) = OBJ_X(held(ActiveKong)) - OBJ_X(b);
        if (((minus(side) ? negate(side) : side) & 0xFFF0) && !minus((OBJ_X(b) - OBJ_X(o)) ^ side)) {
            start_half_circle(o, minus(side));
            put_priority(o, 0x2000);
            OBJ_ORDER(o) = 0xDE;
            set_animation(0x244);
            u16 other = held(Companion1);
            if (other == o) other = held(Companion2);
            if (Companion1 != 0 && other != 0) {
                start_half_circle(other, !minus(W16(0x1C15)));
                NewObject = other;
                put_priority(other, 0x1000);
                OBJ_ORDER(other) = 0xD2;
                set_animation_of_new(0x245);
            }
        }
    }
    animate_and_end();
}
static void companion_changes_side(void)        /* $B5B12A, state 3 */
{
    u16 o = this_object();
    companion_touches();
    if (run_movement()) {
        put_priority(o, 0x2000);
        OBJ_ORDER(o) = 0xDC;
        OBJ_STATE(o)--;
        companion_hovers();
    }
    animate_and_end();
}
static void thrown_away(void)                   /* $B5B146, state 4, and $B5B28D */
{
    if (gone_when_away()) return;
    run_movement();
    animate_and_end();
}
static void sea_companion(u16 state)
{
    switch (state) {
    case 0: companion_begins(); break;
    case 1: companion_comes(); break;
    case 2: companion_guards(); break;
    case 3: companion_changes_side(); break;
    case 4: thrown_away(); break;
    default: ASSUME(!"a state of the companions: 0-4");
    }
}
NATIVE(0xB5AFBF, sea_companion, OBJ, 0) { enter_state(); RANGES; sea_companion(state_index()); }
NATIVE(0xB5AFCC, companion_begins, OBJ, 0) { enter_state(); RANGES; companion_begins(); }
NATIVE(0xB5AFFA, companion_comes, OBJ, 0) { enter_state_70(); RANGES; companion_comes(); }
NATIVE(0xB5B041, companion_guards, OBJ, 0) { enter_state(); RANGES; companion_guards(); }
NATIVE(0xB5B12A, companion_changes_side, OBJ, 0) { enter_state(); RANGES; companion_changes_side(); }
NATIVE(0xB5B146, companion_thrown_away, OBJ, 0) { enter_state(); thrown_away(); }

/* one of the companions was hit by a shot: it is not one of the two any more */
static void lose_companion(void)
{
    Companions--;
    u16 first = held(Companion1);
    if (first == 0) Companion2 = 0;
    else if (first == OtherObject) {
        Companion1 = 0;
        if (Companion2 != 0) OBJ_68(held(Companion2)) = 0;
    } else { Companion2 = 0; OBJ_68(first) = 0; }
}
/* does the object being run touch a companion? -> OtherObject */
static bool touches_companion(void)
{
    return (Companion1 != 0 && touches(held(Companion1))) || (Companion2 != 0 && touches(held(Companion2)));
}

/* ---- the shots, type $40C ---- */

/* $B5B3DB: true = the Kong has thrown it back, the frame is done */
static bool shot_thrown_back(void)
{
    u16 o = this_object(), result;
    load_own_hit_box();
    if (!kong_contact3(0, 0, OBJ_FRAME(o) >= 0x315B ? 0x3A0 : 0x300, &result) || result != 2) return false;     /* only the later pictures can be hit */
    OBJ_XSPEED(o) = OBJ_XSPEED(held(cpu.y));
    OBJ_YSPEED(o) = 0x280;
    OBJ_STATE(o) = 3;
    OBJ_MOVEMENT(o) = 1;
    set_animation(0x249);
    play_sound(0x651);
    return true;
}
static void turn_back_x(void) { u16 o = this_object(); OBJ_XSPEED(o) = -OBJ_XSPEED(o); }        /* $B5B425 */
NATIVE(0xB5B425, turn_back_x, RTS, A | X | N) { ASSUME(cpu.x == CurObject); turn_back_x(); cpu.a = OBJ_XSPEED(cpu.x); cpu.n = cpu.a >> 15; }

static void shot_begins(bool carry)             /* $B5B1A3, state 0 */
{
    u16 o = this_object(), b = held(BossObject);
    u16 aside = random_below(0x30, carry) - 0x18;
    OBJ_X(o) = aside + OBJ_X(b);
    OBJ_Y(o) = OBJ_Y(b) - 0x62;
    OBJ_62(o) = aside * 4 + OBJ_X(b);
    OBJ_64(o) = OBJ_Y(b) - 0x40;
    OBJ_66(o) = 12;
    OBJ_6A(o) = 60;
    OBJ_STATE(o)++;
    animate_and_end();
}
static void shot_comes_out(void)                /* $B5B1E3, state 1 */
{
    u16 o = this_object();
    if (shot_thrown_back()) return;
    if (run_movement()) {
        OBJ_STATE(o)++;
        OBJ_YSPEED(o) = OBJ_5C(o);
        set_animation(0x248);
        OBJ_ANIM_SPEED(o) = b5w(by_companions() + 0x16);
        return;
    }
    if (minus(OBJ_YSPEED(o))) put_priority(o, 0x3000);
    animate_and_end();
}
static void shot_swims(void)                    /* $B5B213, state 2 */
{
    if (OBJ_Y(this_object()) < 0x200) { remove_object(); return; }
    if (shot_thrown_back()) return;
    animate_and_end();
}
static void shot_goes_back(void)                /* $B5B228, state 3 */
{
    u16 o = this_object();
    if (splash_in_mouth(o)) { struck_and_falls(5, 0x247); return; }
    if (OBJ_Y(o) < 0x200 || OBJ_Y(o) >= 0x300) { remove_object(); return; }
    if (touches_companion()) {                  /* $B5B2A0: it flies away, with 30/256 of the distances (at least) as its speeds */
        u16 other = held(OtherObject);
        bool not_above = compare_places(o, other);
        Tmp1E = (Tmp1E & 2) << 14 | (Tmp1E & 1) << 14 | not_above << 13;
        u16 v = hw_multiply_halves(Tmp1C | 0x1E00);
        OBJ_YSPEED(other) = Tmp1E & 0x8000 ? v : negate(v);
        v = hw_multiply_halves(Tmp1A | 0x1E00);
        OBJ_XSPEED(other) = Tmp1E & 0x4000 ? v : negate(v);
        OBJ_STATE(other) = 4;
        OBJ_MOVEMENT(other) = 1;
        NewObject = other;
        lose_companion();
        set_animation_of_new(0x247);
        play_sound(0x678);
        original(0xBEC021, RTL);
        struck_and_falls(5, 0x247);
        return;
    }
    run_movement();
    if (OBJ_X(o) <= 0x1A0)     { OBJ_X(o) = 0x1A1; turn_back_x(); }
    else if (OBJ_X(o) > 0x280) { OBJ_X(o) = 0x280; turn_back_x(); }
    animate_and_end();
}
static void sea_shot(u16 state, bool carry)
{
    switch (state) {
    case 0: shot_begins(carry); break;
    case 1: shot_comes_out(); break;
    case 2: shot_swims(); break;
    case 3: shot_goes_back(); break;
    case 4: thrown_away(); break;
    case 5: fall_and_end(); break;
    default: ASSUME(!"a state of the shots: 0-5");
    }
}
NATIVE(0xB5B194, sea_shot, OBJ, 0) { enter_state(); RANGES; sea_shot(state_index(), cpu.c); }
NATIVE(0xB5B1A3, shot_begins, OBJ, 0) { enter_state(); shot_begins(cpu.c); }
NATIVE(0xB5B1E3, shot_comes_out, OBJ, 0) { enter_state(); RANGES; shot_comes_out(); }
NATIVE(0xB5B213, shot_swims, OBJ, 0) { enter_state(); shot_swims(); }
NATIVE(0xB5B228, shot_goes_back, OBJ, 0) { enter_state(); shot_goes_back(); }
NATIVE(0xB5B28D, shot_thrown_away, OBJ, 0) { enter_state(); thrown_away(); }
NATIVE(0xB5B29D, shot_falls, OBJ, 0) { enter_state(); fall_and_end(); }

/* ---- the bubbles, type $050 ---- */

static void bubble_rises(void)                  /* $B5B440, state 1 */
{
    load_own_hit_box();
    kong_contact3(0, 0, 0x300, NULL);
    run_movement();
    if (is_out_of_sight()) remove_object();
}
static void bubble_begins(void)                 /* $B5B435, state 0 */
{
    u16 o = this_object();
    OBJ_Y(o) += Opening;
    OBJ_STATE(o)++;
    bubble_rises();
}
NATIVE(0xB5B42E, sea_bubble, OBJ, 0) { enter_state(); ASSUME(cpu.x <= 2); if (cpu.x == 0) bubble_begins(); else bubble_rises(); }
NATIVE(0xB5B435, bubble_begins, OBJ, 0) { enter_state(); bubble_begins(); }
NATIVE(0xB5B440, bubble_rises, OBJ, 0) { enter_state_70(); bubble_rises(); }

/* ---- the steering shot, type $410 ---- */

#define COURSE(o) OBJ_5E(o)                     /* address in the list $B5B88A: 16 directions, 4 bytes each: animation, flips; clockwise */
enum { COURSES = 0xB88A, COURSES_END = 0xB8CA };

/* $B5B90A-$B5B918: a * sine of a direction in 16ths: 0, 1/4, 1/2, 3/4, 1 */
static u16 sine_part(u16 a, u16 direction)
{
    switch (direction & 7) {
    case 0: return 0;
    case 1: case 7: return a >> 2;
    case 2: case 6: return a >> 1;
    case 4: return a;
    default: Tmp1A = a; return (u16)((u16)(a << 1) + a + (a >> 15)) >> 2;
    }
}
/* $B5B8CA: the acceleration for a direction: right with 4, up with 0 */
static void steer(u16 direction)
{
    ASSUME(direction < 16);                    /* OBJ_5E is always one of the 16 entries of COURSES */
    u16 o = this_object(), record = by_companions();
    u16 x = sine_part(b5w(record + 10), direction);
    OBJ_2C(o) = direction & 0xFFF8 ? negate(x) : x;
    u16 y = sine_part(b5w(record + 12), direction + 4);
    OBJ_32(o) = direction < 4 || direction >= 12 ? negate(y) : y;
}
NATIVE(0xB5B8CA, steer, RTS, X | C) { RANGES; ASSUME(cpu.a < 16); u16 way = cpu.a; steer(cpu.a); cpu.x = CurObject; cpu.c = way >= 12; }

/* $B5B76D: turns by one of 16 steps to the direction given by Tmp1A, Tmp1C, Tmp1E, the shorter way round */
static void turn_one_step(void)
{
    u16 o = this_object(), part = slope(0xB881);
    if (minus(Tmp1E)) part += b5w(0xB884 + (part & 3) * 2);
    W16(0x0022) = part;
    u16 direction = Tmp1E & 1 ? (Tmp1E & 2 ? 4 : 0) + part : (Tmp1E & 2 ? 0x0C : 0x10) - part;
    u16 target = COURSES + (direction & 0x0F) * 4, now = COURSE(o);
    if (target == now) return;
    Tmp1A = target - now;
    u16 up = target > now ? Tmp1A : 0x40 + Tmp1A, down = target > now ? 0x40 - Tmp1A : now - target;
    Tmp1C = up;
    now = down >= up ? now + 4 : now - 4;
    if (now < COURSES) now = COURSES_END - 4;
    if (now >= COURSES_END) now = COURSES;
    COURSE(o) = now;
    OBJ_ATTR(o) = (OBJ_ATTR(o) & 0x3FFF) | b5w(now + 2);
    if (OBJ_ANIMATION(o) != b5w(now)) set_animation(b5w(now));
}
NATIVE(0xB5B76D, turn_one_step, RTS, 0) { ASSUME(cpu.x == CurObject); turn_one_step(); }
/* $B5B758: to the Kong */
static void turn_to_kong(void)
{
    u16 o = this_object(), y = OBJ_Y(o);
    OBJ_Y(o) += 10;
    compare_places(o, held(ActiveKong));
    OBJ_Y(o) = y;
    turn_one_step();
}
NATIVE(0xB5B758, turn_to_kong, RTS, 0) { turn_to_kong(); }

static void steering_shot_bursts(void) { play_sound(0x651); struck_and_falls(5, 0x24F); }      /* $B5B51B */
/* $B5B732: true = it has met a Kong */
static bool steering_shot_met_kong(void)
{
    ShotsOut++;
    load_own_hit_box();
    if (!kong_contact3(0, 0, 0x300, NULL)) return false;
    steering_shot_bursts();
    return true;
}
static void steering_shot_hits_companion(void)  /* $B5B582 */
{
    u16 o = this_object(), other = held(OtherObject);
    OBJ_XSPEED(other) = OBJ_XSPEED(o) << 1;
    OBJ_YSPEED(other) = OBJ_YSPEED(o) << 1;
    OBJ_STATE(other) = 4;
    OBJ_MOVEMENT(other) = 1;
    NewObject = other;
    put_priority(other, 0x3000);
    OBJ_ORDER(other) = 0xF8;
    lose_companion();
    set_animation_of_new(0x247);
    original(0xBEC021, RTL);
    steering_shot_bursts();
}
/* the boss's mouth and the companions; true = the frame is done */
static bool steering_shot_met_own(void)
{
    if (splash_in_mouth(this_object())) { steering_shot_bursts(); return true; }
    if (touches_companion()) { steering_shot_hits_companion(); return true; }
    return false;
}

static void steering_shot_comes_out(void)       /* $B5B4BA, state 1 */
{
    u16 o = this_object();
    if (steering_shot_met_kong()) return;
    run_movement();
    if (--OBJ_5C(o) == 0) {
        OBJ_STATE(o)++;
        put_priority(o, 0x3000);
        OBJ_5C(o) = b5w(by_companions() + 4);
    }
    if (--OBJ_6C(o) == 0) { play_sound(0x66A); play_sound(0x56B); }
}
static void steering_shot_begins(void)          /* $B5B471, state 0 */
{
    u16 o = this_object(), b = held(BossObject), record = by_companions();
    OBJ_STATE(o)++;
    OBJ_X(o) = OBJ_X(b);
    OBJ_Y(o) = OBJ_Y(b) - 0x6C;
    COURSE(o) = COURSES;
    OBJ_YSPEED(o) = b5w(record);
    OBJ_5C(o) = b5w(record + 2);
    OBJ_60(o) = b5w(record + 8);
    OBJ_68(o) = b5w(record + 14);
    OBJ_XTARGET(o) = b5w(record + 16);
    OBJ_6A(o) = b5w(record + 12);
    OBJ_6C(o) = 8;
    steer(0);
    steering_shot_comes_out();
}
static void steering_shot_hunts(void)           /* $B5B4ED, state 2 */
{
    u16 o = this_object();
    if (steering_shot_met_kong()) return;
    if (--OBJ_5C(o) == 0) {
        OBJ_STATE(o)++;
        OBJ_5C(o) = b5w(by_companions() + 6);
        OBJ_XTARGET(o) = OBJ_YTARGET(o) = 0;
        OBJ_MOVEMENT(o) = 0x0D;
        animate_and_end();
        return;
    }
    if (steering_shot_met_own()) return;
    if (--OBJ_60(o) == 0) { OBJ_60(o) = b5w(by_companions() + 8); turn_to_kong(); }
    steer((u16)(COURSE(o) - COURSES) >> 2);
    OBJ_XSPEED(o) += OBJ_2C(o);
    OBJ_YSPEED(o) += OBJ_32(o);
    limit_x_speed(OBJ_68(o));
    limit_y_speed(OBJ_XTARGET(o));
    run_movement();
    animate_and_end();
}
static void steering_shot_aims(void)            /* $B5B5D8, state 3: stands, blinks faster and faster, then darts to where the Kong was 30 frames before */
{
    u16 o = this_object();
    if (steering_shot_met_kong()) return;
    if (minus(--OBJ_4C(o))) {
        OBJ_4E(o) = -OBJ_4E(o);
        give_palette(o, minus(OBJ_4E(o)) ? 0x6A : 0x82);
        OBJ_4C(o) = (OBJ_5C(o) >> 4) + 1;
    }
    if (--OBJ_5C(o) == 0) {
        give_palette(o, 0x82);
        play_level_sound(0x2C);
        OBJ_STATE(o)++;
        OBJ_MOVEMENT(o) = 0x14;
        OBJ_66(o) = 0;
        Tmp1A = distance(OBJ_Y(o), OBJ_64(o));
        u16 d = distance(OBJ_X(o), OBJ_62(o));
        if (d < Tmp1A) d = Tmp1A;
        if (d >= 0xFF) d = 0xFF;
        OBJ_6A(o) = hw_divide(d, b5b(by_companions() + 0x18), NULL);
        animate_and_end();
        return;
    }
    run_movement();
    if (steering_shot_met_own()) return;
    if (OBJ_5C(o) > 30) turn_to_kong();
    else {
        u16 kong = held(ActiveKong);
        if (OBJ_5C(o) == 30) { OBJ_62(o) = OBJ_X(kong); OBJ_64(o) = OBJ_Y(kong) - 10; }
        u16 dx = OBJ_X(o) - OBJ_62(o), dy = OBJ_Y(o) - OBJ_64(o);
        Tmp1E = minus(dx) | minus(dy) << 1;
        Tmp1A = distance(OBJ_X(o), OBJ_62(o));
        Tmp1C = distance(OBJ_Y(o), OBJ_64(o));
        turn_one_step();
    }
    animate_and_end();
}
static void steering_shot_darts(void)           /* $B5B6D8, state 4 */
{
    u16 o = this_object();
    if (steering_shot_met_kong()) return;
    run_movement();
    if (OBJ_Y(o) < 0x1F0 || OBJ_Y(o) >= 0x4A0 || OBJ_X(o) < 0xF0 || OBJ_X(o) >= 0x340) { remove_object(); return; }
    if (steering_shot_met_own()) return;
    animate_and_end();
}
static void steering_shot(u16 state)
{
    switch (state) {
    case 0: steering_shot_begins(); break;
    case 1: steering_shot_comes_out(); break;
    case 2: steering_shot_hunts(); break;
    case 3: steering_shot_aims(); break;
    case 4: steering_shot_darts(); break;
    case 5: fall_and_end(); break;
    default: ASSUME(!"a state of the steering shot: 0-5");
    }
}
NATIVE(0xB5B462, steering_shot, OBJ, 0) { enter_state(); RANGES; steering_shot(state_index()); }
NATIVE(0xB5B471, steering_shot_begins, OBJ, 0) { enter_state(); RANGES; steering_shot_begins(); }
NATIVE(0xB5B4BA, steering_shot_comes_out, OBJ, 0) { enter_state_70(); RANGES; steering_shot_comes_out(); }
NATIVE(0xB5B4ED, steering_shot_hunts, OBJ, 0) { enter_state(); RANGES; steering_shot_hunts(); }
NATIVE(0xB5B5D8, steering_shot_aims, OBJ, 0) { enter_state(); RANGES; steering_shot_aims(); }
NATIVE(0xB5B6D8, steering_shot_darts, OBJ, 0) { enter_state(); RANGES; steering_shot_darts(); }
NATIVE(0xB5B72F, steering_shot_falls, OBJ, 0) { enter_state(); fall_and_end(); }
