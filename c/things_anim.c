/* What the animation scripts of the bosses and the sideshow call ($B5F358: number in A, 47 routines, $B5F3BD-$B5FC78): throws, shots, sounds, small changes of state.
 * docs/things.md. They run for the object that is being animated, in the middle of animate(). */
#include "things.h"

#define Player        W16(0x1BB9)               /* the Kong that throws: sideshow and snowman */
#define FirstHit      W16(0x1BBF)
#define Timer         W16(0x1B7D)
#define Script        W16(0x1B81)               /* address in bank $B5 of what comes next: where a shot goes */
#define ThrowLow      W16(0x1B6F)               /* snowman's level: 0 high, 1 low */
#define ShotKind      W16(0x1B89)
#define Prizes        W16(0x0543)               /* sideshow: address of the list of prizes, one byte each */
#define WhichGame     W16(0x0549)
#define TwoTents      W16(0x0547)
#define KongInFront   W16(0x05B5)
#define WHO(o)        OBJ_5C(o)                 /* 1, 2: which Kong */
enum { SNOWMAN_LEVEL = 0x21 };

static u16 caller(void) { ASSUME(cpu.y == CurObject); return this_object(); }

/* the bank of the data changes for the time of a routine (phb, phk, plb) */
#define IN_OWN_BANK(what) do { u8 db = cpu.db; cpu.db = 0xB5; what; cpu.db = db; } while (0)

/* ---- throws of the Kongs ---- */

/* $B5F557: the new thing starts at the hand of the Kong that throws; -> who * 4 */
static u16 start_at_hand(void)
{
    u16 o = this_object(), thing = held(NewObject);
    ASSUME(WHO(o) <= 2);
    OBJ_62(thing) = WHO(o);
    u16 at = WHO(o) * 4;
    OBJ_X(thing) = b5w(0xF5F6 + at) + OBJ_X(o);
    OBJ_Y(thing) = b5w(0xF5F8 + at) + OBJ_Y(o);
    return at;
}
NATIVE(0xB5F557, start_at_hand, RTS, X | Y) { cpu.y = start_at_hand(); cpu.x = NewObject; }

/* 5, $B5F511 */
static void kong_throws(void)
{
    u16 o = this_object();
    if (LevelNumber == SNOWMAN_LEVEL) {
        ASSUME(WHO(o) == 1 || WHO(o) == 2);
        play_sound(0x764);
        spawn_no_slot(0xC8);
        u16 at = start_at_hand(), ball = NewObject;
        Tmp1A = at >> 1;
        at += Tmp1A;
        if (!ThrowLow) at += 12;
        OBJ_66(ball) = b5w(0xF5D8 + at);
        OBJ_6A(ball) = b5w(0xF5DA + at);
        OBJ_ANIM_SPEED(ball) = b5w(0xF5DC + at);
        OBJ_62(ball) = half(half(0x180 - OBJ_X(ball))) + OBJ_X(ball);
        OBJ_64(ball) = ThrowLow ? 0x16C : 0x137;
        OBJ_5C(ball) = ThrowLow ? 0x2000 : 0x1000;             /* its priority later (probably) */
    } else if (OBJ_TYPE(o) == 0x4C4 && OBJ_STATE(o) == 13) {
        spawn_no_slot(0xA8);
        start_at_hand();
    } else {
        spawn_no_slot(0x9A);
        u16 at = start_at_hand(), ball = NewObject;
        OBJ_YSPEED(ball) = b5w(0xF602 + at);
        OBJ_YTARGET(ball) = b5w(0xF604 + at);
        OBJ_XSPEED(ball) = OBJ_XTARGET(ball) = 0x180 - OBJ_X(ball);
    }
}
NATIVE(0xB5F511, kong_throws, RTL, 0) { IN_OWN_BANK(kong_throws()); }

/* 6, $B5F60E: after a throw it stands again; the opponent then waits up to 26 steps, fewer when he plays well */
static void opponent_has_thrown(void)
{
    u16 o = this_object();
    set_animation(0x195);
    if (OBJ_STATE(o) == 13) return;
    u16 wait = 0x1A;
    if (WhichGame != 0) { wait = sideshow_part(0x1A) + 14; if (wait >= 0x1A) wait = 0x1A; }
    Script = wait;                              /* here $1B81 is a time (ThrowWait) */
    OBJ_STATE(o) = 1;
}
NATIVE(0xB5F60E, opponent_has_thrown, RTL, 0) { opponent_has_thrown(); }

/* 8, $B5F641: the player's Kong has thrown; the buttons are taken away */
static void player_has_thrown(void)
{
    u16 o = caller();
    ASSUME(OBJ_64(o) <= 2 && WHO(o) <= 2);      /* OBJ_64: 0 or 2, which pad */
    if (OBJ_62(o) != 0) W16(0x04CA + OBJ_64(o)) &= 0x7F7F;
    OBJ_STATE(o) = 0;
    set_animation(0x195 + WHO(o));
}
NATIVE(0xB5F641, player_has_thrown, RTL, 0) { player_has_thrown(); }

/* ---- the sideshow ---- */

/* 1 and 4, $B5F4C2: a target is gone: with +$5E it counts for the side it belongs to */
static void target_ends(void)
{
    u16 o = this_object();
    ASSUME(TwoTents == 0 && WhichGame < 3);
    bool second = o != W16(0x1BA3);
    if (second) { W16(0x1B97) = 1; W16(0x1BA5) = W16(0x1BA1) = 0; }
    else        { W16(0x1B95) = 1; W16(0x1BA3) = W16(0x1B9F) = 0; }
    if (OBJ_5E(o) != 0) {
        sideshow_score(second);                 /* the routine at +$16 of the game's numbers */
    } else FirstHit = second ? 0 : WHO(held(Player));
    remove_object();
}
NATIVE(0xB5F4C2, target_ends, RTL, 0) { IN_OWN_BANK(target_ends()); }

/* 3, $B5F3C4: a thrown thing: has it met another one? */
static void thrown_thing_falls(void)
{
    u16 o = this_object();
    load_own_hit_box();
    boxes_ready();
    cpu.a = 0x20; original(0xBCE75E, RTL);                     /* looks for objects of this kind in the box (probably) */
    if (!cpu.c) {
        if (OBJ_X(o) >= 0x137 && OBJ_X(o) < 0x1CD) { OBJ_ATTR(o) ^= 0x1000; OBJ_ORDER(o) = 0xD0; return; }
        FirstHit = OBJ_62(o);
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0;
        OBJ_YSPEED(o) = 0xFE00;
        OBJ_YTARGET(o) = 0x500;
        OBJ_5E(o) = OBJ_5C(o) = 3;
        set_animation(0x18C);
        play_sound(0x776);
        OBJ_ANIM_SPEED(o) = 0x40;
        return;
    }
    play_sound(0x574);
    u16 other = held(OtherObject);
    OBJ_STATE(other)++;
    OBJ_5E(other)++;
    if (OBJ_ANIMATION(other) != 0x18E) set_animation_of(other, 0x18E);
    set_animation(0x18C);
    other = held(OtherObject);
    OBJ_5C(o) = 1;
    OBJ_ANIM_SPEED(other) = 0x300;
    OBJ_YSPEED(o) = 0xFC00;
    OBJ_YTARGET(o) = 0x700;
    OBJ_5E(o) = 4;
    /* it bounces off, the further from the middle the faster; what it has gone in the meantime is taken off */
    u16 dx = OBJ_X(o) - OBJ_X(other), speed = OBJ_XSPEED(o), gone = minus(speed) ? negate(speed) : speed;
    reg16(0x4202, gone);
    reg8(0x4203, OBJ_60(o) >> 1);
    gone = (gone & 0xFF) * (u8)(OBJ_60(o) >> 1) >> 8;
    if (minus(speed)) gone = -gone;
    OBJ_XTARGET(o) = OBJ_XSPEED(o) = (dx - gone) << 6;
    OBJ_ANIM_SPEED(o) = 0x100 - hw_divide(swap_bytes(minus(dx) ? negate(dx) : dx), 0x12, NULL);
}
NATIVE(0xB5F3C4, thrown_thing_falls, RTL, 0) { thrown_thing_falls(); }

/* 12, $B5F692: the next prize of the list comes: 2, 4 = one of two kinds */
static void prize_comes(void)
{
    ASSUME(Prizes >= 0x8000);
    u16 kind = b5b(Prizes);
    ASSUME(kind <= 4 && !(kind & 1));
    bool full = !spawn(b5w(0xF6C3 + kind));
    u16 prize = held(NewObject);
    OBJ_5C(prize) = kind;
    OBJ_6A(prize) = random_below(0x28, full) + 0x3C;
    OBJ_6C(prize) = ActiveKong;
}
NATIVE(0xB5F692, prize_comes, RTL, 0) { IN_OWN_BANK(prize_comes()); }
/* 13, $B5F6C9 */
static void next_prize(void)
{
    ASSUME(Prizes >= 0x8000 && Prizes < 0xFFFF);
    u16 at = Prizes + 1;
    if (b5b(at) == 0) { set_animation(0x2DF); at = 0; }
    Prizes = at;
}
NATIVE(0xB5F6C9, next_prize, RTL, 0) { IN_OWN_BANK(next_prize()); }

static void leave_result(void) { FirstHit = OBJ_62(caller()); remove_object(); }               /* 0C, $B5F676 */
NATIVE(0xB5F676, leave_result, RTL, 0) { leave_result(); }
static void something_at_hand(void) { spawn_no_slot(0xAE); start_at_hand(); }                  /* 14, $B5F6FF */
NATIVE(0xB5F6FF, something_at_hand, RTL, 0) { IN_OWN_BANK(something_at_hand()); }

/* ---- the spider ---- */

/* $B5F7F9: the new shot starts at its mouth, by the picture's animation ($1D4-$1D7) */
static void start_at_mouth(void)
{
    u16 b = held(BossObject), shot = held(NewObject), at = OBJ_ANIMATION(b) - 0x1D4;
    ASSUME(at < 4);
    OBJ_Y(shot) = OBJ_Y(b) + b5w(0xF81E + at * 4);
    OBJ_X(shot) = OBJ_X(b) + b5w(0xF81C + at * 4);
}
NATIVE(0xB5F7F9, start_at_mouth, RTS, X | Y) { start_at_mouth(); cpu.x = BossObject; cpu.y = NewObject; }

/* 16, $B5F72C with table $B5F737 */
static void spider_spits(void)
{
    ASSUME(ShotKind != 1 || Script >= 0x8000);
    u16 kong = held(ActiveKong);
    ASSUME(ShotKind <= 2);
    if (ShotKind == 0) {                        /* at the Kong */
        play_sound(0x666);
        bool full = !spawn_no_slot(0xB8);
        u16 shot = held(NewObject);
        OBJ_62(shot) = OBJ_X(kong);
        u32 y = OBJ_Y(kong) + 0xFFFA + full;
        OBJ_64(shot) = y;
        OBJ_66(shot) = 10;
        OBJ_6A(shot) = random_below(1, y >> 16) + 0x4F;
        start_at_mouth();
    } else if (ShotKind == 1) {                 /* at the places of the script */
        spawn_no_slot(0xBA);
        u16 shot = held(NewObject), at = Script;
        OBJ_66(shot) = 0;
        OBJ_62(shot) = b5w(at);
        OBJ_64(shot) = b5w(at + 2);
        OBJ_6A(shot) = b5b(at + 4);
        Script = at + 6;
        start_at_mouth();
    } else {                                    /* a flat one to one side, halfway to the Kong's height */
        spawn_no_slot(0xBA);
        start_at_mouth();
        u16 shot = NewObject;
        OBJ_62(shot) = OBJ_ANIMATION(BossObject) == 0x1D4 ? 0x10A : 0x1F7;
        u16 above = OBJ_Y(shot) - OBJ_Y(kong);
        Tmp1A = half(above);
        u32 y = Tmp1A + OBJ_Y(kong) + (above & 1);             /* the bit that fell out and the carry flag are added, too */
        OBJ_64(shot) = (u16)y + 0xFFFA + (y >> 16);
        if (distance(OBJ_64(shot), OBJ_Y(shot)) < 11) OBJ_64(shot) = OBJ_Y(shot) - 10;
        OBJ_66(shot) = 0;
        OBJ_6A(shot) = 0x3C;
    }
}
NATIVE(0xB5F72C, spider_spits, RTL, 0) { IN_OWN_BANK(spider_spits()); }

static void as_fast_as_boss(void) { u16 o = caller(); OBJ_ANIM_SPEED(o) = hw_divide(0x3000, OBJ_6A(held(BossObject)), NULL); }  /* 15, $B5F70E */
NATIVE(0xB5F70E, as_fast_as_boss, RTL, 0) { as_fast_as_boss(); }

/* ---- the snowman ---- */

/* 17, $B5F834: throws at the Kong; in front of the hill (+$60) the ball takes half as long again */
static void snowman_throws(void)
{
    u16 o = this_object();
    ASSUME(HitsLeft >= 1 && HitsLeft <= 6);
    spawn(0xC2);
    set_animation_of_new(0x1E0 + OBJ_60(o));
    u16 ball = held(NewObject), at = OBJ_60(o) ? 4 : 0, kong = held(Player);
    OBJ_X(ball) += b5w(0xF82C + at);
    OBJ_Y(ball) += b5w(0xF82E + at);
    OBJ_62(ball) = OBJ_X(kong);
    OBJ_64(ball) = OBJ_Y(kong);
    u16 record = 0xA4C9 + (HitsLeft - 1) * 4, height = b5w(record), steps = b5w(record + 2);
    if (OBJ_60(o)) { height += height >> 1; steps += steps >> 1; }
    OBJ_66(ball) = height;
    OBJ_6A(ball) = Tmp1A = steps;
    /* 30 or 50 / steps, with 8 bits behind the point: so its animation ends when it arrives */
    u16 rest, whole = hw_divide(OBJ_60(held(BossObject)) ? 0x32 : 0x1E, steps, &rest);
    Tmp1C = swap_bytes(whole);
    OBJ_ANIM_SPEED(ball) = hw_divide(swap_bytes(rest), steps, NULL) | Tmp1C;
}
NATIVE(0xB5F834, anim_snowman_throws, RTL, 0) { IN_OWN_BANK(snowman_throws()); }

/* $B5F96A: a puff at the hand (record: +4, +6 place, +8 speed) */
static void puff_at_hand(void)
{
    ASSUME(W16(0x1C15) >= 0x8000);
    u16 record = W16(0x1C15);
    spawn(0xCC);
    set_animation_of_new(0x173);
    u16 puff = held(NewObject);
    OBJ_X(puff) += b5w(record + 4);
    OBJ_Y(puff) += b5w(record + 6);
    OBJ_XSPEED(puff) = b5w(record + 8);
}
NATIVE(0xB5F96A, puff_at_hand, RTS, 0) { puff_at_hand(); }

/* 18, 1D, 1E, $B5F903...: throws at the place that the script names */
static void throws_by_script(u16 hand)
{
    W16(0x1C15) = hand;
    play_sound(0x60C);
    spawn(0xC2);
    set_animation_of_new(0x1E9);
    u16 ball = held(NewObject), at = Script;
    OBJ_X(ball) += b5w(hand);
    OBJ_Y(ball) += b5w(hand + 2);
    OBJ_62(ball) = b5w(at);
    OBJ_64(ball) = b5w(at + 2);
    OBJ_66(ball) = b5b(at + 4);
    OBJ_6A(ball) = b5b(at + 5);
    Script = at + 6;
    puff_at_hand();
}
#define GOOD_SCRIPT ASSUME(Script >= 0x8000)
NATIVE(0xB5F903, throws_by_script_1, RTL, 0) { GOOD_SCRIPT; IN_OWN_BANK(throws_by_script(0xF8E5)); }
NATIVE(0xB5F908, throws_by_script_2, RTL, 0) { GOOD_SCRIPT; IN_OWN_BANK(throws_by_script(0xF8EF)); }
NATIVE(0xB5F90D, throws_by_script_3, RTL, 0) { GOOD_SCRIPT; IN_OWN_BANK(throws_by_script(0xF8F9)); }

/* 1F, $B5FA96: several balls at once: the script has their number and 4 bytes for each */
static void throws_several(void)
{
    ASSUME(Script >= 0x8000 && Script < 0xFF00 && b5b(Script) >= 1 && b5b(Script) <= 8);       /* its place in the table of throws */
    play_sound(0x60C);
    u16 at = Script;
    W16(0x1C15) = b5b(at);
    do {
        spawn(0xC2);
        set_animation_of_new(0x1E9);
        u16 ball = held(NewObject), b = held(BossObject);
        OBJ_X(ball) = OBJ_X(b);
        OBJ_Y(ball) = OBJ_Y(b) - 20;
        OBJ_62(ball) = 0x100 | b5b(at + 2);
        OBJ_64(ball) = 0x100 | b5b(at + 3);
        OBJ_66(ball) = b5b(at + 4);
        OBJ_6A(ball) = b5b(at + 5);
        at += 4;
    } while (--W16(0x1C15) != 0);
    Script = at + 2;
    W16(0x1C15) = 0xF8EF;
    puff_at_hand();
}
NATIVE(0xB5FA96, throws_several, RTL, 0) { IN_OWN_BANK(throws_several()); }

/* 1A, $B5F997: has the ball hit the Kong that throws? Then he falls over and the ball flies off */
static void ball_meets_kong(void)
{
    u16 o = this_object();
    if (OBJ_MOVEMENT(o) == 4 || OBJ_66(held(Player)) != 0) return;
    if (!touches(held(Player)) || OBJ_STATE(held(cpu.y)) == 5) return;
    if (!(GameFlags & 0x4000)) { play_music(2); original(0xB8808A, RTL); }                     /* there is no second Kong: it is lost */
    u16 kong = held(OtherObject);
    play_sound(WHO(kong) >> 1 ? 0x703 : 0x704);
    NewObject = kong;
    OBJ_STATE(kong) = 5;
    set_animation_of_new(0x205 + WHO(kong));
    original(0xBEC021, RTL);                    /* a star (probably) */
    o = this_object();                          /* read again: one invented call left another object there */
    u16 between_x = (u16)(OBJ_X(o) + OBJ_X(held(OtherObject))) >> 1, between_y = (u16)(OBJ_Y(o) + OBJ_Y(OtherObject)) >> 1;
    u16 star = held(NewObject);
    OBJ_Y(star) = between_y - 15;
    OBJ_X(star) = between_x;
    put_priority(star, 0x3000);

    Tmp1A = OBJ_YSPEED(o) >> 8;                 /* did it touch a frame before, too? Then it came from the side */
    W16(0x1C15) = OBJ_Y(o);
    OBJ_Y(o) = OBJ_Y(o) - Tmp1A - 1;
    u16 speed;
    if (touches(held(Player))) {
        speed = OBJ_XSPEED(o) = -OBJ_XSPEED(o);
        speed = (minus(speed) ? negate(speed) : speed) - 0x700;
        if (!minus(speed)) speed = 0;
    } else {
        OBJ_Y(o) = W16(0x1C15);
        speed = OBJ_YSPEED(o);
        speed = negate((speed >> 1) + speed);
    }
    if (speed != 0 && speed < 0xF780) speed = 0xF780;
    OBJ_YSPEED(o) = speed;
    OBJ_XTARGET(o) = OBJ_XSPEED(o);
    OBJ_MOVEMENT(o) = 4;
    W16(o + 0x06) = rom16(0xFF1BC2);
    BossFlags |= 0x40;
    OBJ_ORDER(o) = 0xDC;
}
NATIVE(0xB5F997, ball_meets_kong, RTL, 0) { ball_meets_kong(); }

/* 20, $B5FB18: the Kong's ball reaches the snowman: he gets a message */
static void ball_meets_snowman(void)
{
    if (!touches(held(BossObject))) return;
    OBJ_MESSAGE(held(cpu.y))++;
    remove_object();
}
NATIVE(0xB5FB18, ball_meets_snowman, RTL, 0) { ball_meets_snowman(); }

/* 21, $B5FB29: the Kong that threw lies there: the other one takes his place, or the level is lost */
static void other_kong_throws(void)
{
    ASSUME(KongInFront <= 1);
    u16 o = caller();
    if (!(GameFlags & 0x4000)) {
        cpu.a = 0x830F; original(0x808024, RTL);
        OBJ_STATE(held(BossObject)) = 16;
        return;
    }
    GameFlags &= ~0x4000;
    WHO(o) = KongInFront + 1;
    set_animation(0x198 + WHO(o));
    freeze(0x23, 2000);
    if (TwoPlayerMode == 1) WhoLeads ^= 2;
    OBJ_STATE(o) = 4;
    snowman_run_in();
    u16 x = OBJ_X(o);                           /* kept before the new one is made */
    KongInFront ^= 1;
    spawn_thrower();
    u16 next = held(NewObject);
    OBJ_STATE(next) = 0x802;                    /* comes, then 8: waits for a button */
    OBJ_4C(o) = 0;                              /* bug: meant for the new one, but X is the old one after the call; without effect: a new block is empty */
    OBJ_66(next) = 25;                          /* he blinks */
    OBJ_68(next) = 6;
    OBJ_5E(next) = x;
    OBJ_ANIM_SPEED(next) = 0x200;
    OBJ_XSPEED(next) = OBJ_XTARGET(next) = 0x400;
}
NATIVE(0xB5FB29, other_kong_throws, RTL, 0) { other_kong_throws(); }

/* ---- the sea boss ---- */

/* 26 and 27, $B5FBE8, $B5FC0F (two entries with the same result): bubbles to the side it looks to */
static void blow_bubble(void)
{
    u16 o = caller();
    if (OBJ_5C(o) & 1) return;
    spawn(OBJ_ATTR(o) & ATTR_FLIP_X ? 0x170 : 0x16E);
    cpu.x = BossObject; cpu.y = NewObject; original(0xB68054, RTL);
    play_sound(0x76D);
}
NATIVE(0xB5FBE8, blow_bubble, RTL, 0) { blow_bubble(); }
NATIVE(0xB5FC0F, blow_bubble_2, RTL, 0) { blow_bubble(); }
static void remove_two(void) { remove_object_y(held(W16(0x1BAB))); remove_object_y(held(W16(0x1BAD))); W16(0x1BAB) = W16(0x1BAD) = 0; }     /* 2, $B5FC25 */
NATIVE(0xB5FC25, remove_two, RTL, 0) { remove_two(); }

/* ---- small ones ---- */

static void look_where_it_goes(void)            /* 0A, $B5F65E */
{
    u16 o = caller();
    if ((OBJ_XSPEED(o) | OBJ_XTARGET(o)) && (OBJ_XSPEED(o) ^ OBJ_ATTR(o)) & 0x4000) OBJ_ATTR(o) ^= ATTR_FLIP_X;
}
static void cheer(void) { u16 o = caller(); OBJ_ANIM_SPEED(o) = 0x180; set_animation(0x198 + WHO(o)); }                                       /* 0D, $B5F681 */
static void count_down_to_state_0(void) { u16 o = caller(); if (--OBJ_5C(o) == 0) OBJ_STATE(o) = 0; }                                         /* 0E, $B5FBE0 */
static void next_movement(void) { u16 o = caller(); OBJ_MOVEMENT(o) = swap_bytes(OBJ_MOVEMENT(o)); }                                          /* 22, $B5FBB0 */
static void next_state(void) { u16 o = caller(); OBJ_STATE(o) = swap_bytes(OBJ_STATE(o)); }                                                   /* 2D, $B5FC51 */
static void step_on(void) { u16 o = caller(); OBJ_Y(o) += minus(OBJ_YSPEED(o)) ? 0xFFFD : 3; }                                                /* 23, $B5FBB7 */
static void sound_after_landing(u16 sound) { if (OBJ_CONTACT_WORD(caller()) & 0x100) play_sound(sound); }                                     /* 24, 25, $B5FBC9 */
static void random_speed(bool carry) { u16 o = caller(); OBJ_ANIM_SPEED(o) = random_below(0x80, carry) + 0xC0; }                              /* 2A, $B5FC3A */
static void machines_off(void)                  /* 2E, $B5FC59: what brings the barrels in level $23 goes into state 6 */
{
    static const u16 holders[] = { 0x1BC3, 0x1BC5, 0x1BD1, 0x1BD3 };
    for (int i = 0; i < 4; i++) if (W16(holders[i]) != 0) OBJ_STATE(held(W16(holders[i]))) = 6;
}
NATIVE(0xB5F3BD, set_boss_flag, RTL, 0) { BossFlags |= 0x10; }
NATIVE(0xB5F65E, look_where_it_goes, RTL, 0) { look_where_it_goes(); }
NATIVE(0xB5F681, cheer, RTL, 0) { cheer(); }
NATIVE(0xB5FBE0, count_down_to_state_0, RTL, 0) { count_down_to_state_0(); }
NATIVE(0xB5F993, timer_up, RTL, 0) { Timer++; }
NATIVE(0xB5FA89, timer_up_2, RTL, 0) { Timer++; }
NATIVE(0xB5FA8D, look_right, RTL, 0) { OBJ_ATTR(caller()) &= ~ATTR_FLIP_X; }
NATIVE(0xB5FBB0, next_movement, RTL, 0) { next_movement(); }
NATIVE(0xB5FBB7, step_on, RTL, 0) { step_on(); }
NATIVE(0xB5FBC9, sound_after_landing_1, RTL, 0) { sound_after_landing(0x63E); }
NATIVE(0xB5FBDA, sound_after_landing_2, RTL, 0) { sound_after_landing(0x739); }
NATIVE(0xB5FC1A, hide_eyes, RTL, 0) { show_pupils(HIDDEN); }
NATIVE(0xB5FC1E, show_eyes, RTL, 0) { show_pupils(0x8001); }
NATIVE(0xB5FC3A, random_speed, RTL, 0) { random_speed(cpu.c); }
NATIVE(0xB5FC49, clear_64, RTL, 0) { OBJ_64(caller()) = 0; }
NATIVE(0xB5FC4D, count_64, RTL, 0) { OBJ_64(caller())++; }
NATIVE(0xB5FC51, next_state, RTL, 0) { next_state(); }
NATIVE(0xB5FC59, machines_off, RTL, 0) { machines_off(); }

/* $B5F358 with table $B5F35F */
static void call_from_animation(u16 number)
{
    u16 o = this_object();
    cpu.y = o;
    switch (number) {
    case 0x00: BossFlags |= 0x10; break;
    case 0x01: case 0x04: IN_OWN_BANK(target_ends()); break;
    case 0x02: remove_two(); break;
    case 0x03: thrown_thing_falls(); break;
    case 0x05: IN_OWN_BANK(kong_throws()); break;
    case 0x06: opponent_has_thrown(); break;
    case 0x08: player_has_thrown(); break;
    case 0x0A: look_where_it_goes(); break;
    case 0x0C: leave_result(); break;
    case 0x0D: cheer(); break;
    case 0x0E: count_down_to_state_0(); break;
    case 0x12: IN_OWN_BANK(prize_comes()); break;
    case 0x13: IN_OWN_BANK(next_prize()); break;
    case 0x14: IN_OWN_BANK(something_at_hand()); break;
    case 0x15: as_fast_as_boss(); break;
    case 0x16: IN_OWN_BANK(spider_spits()); break;
    case 0x17: IN_OWN_BANK(snowman_throws()); break;
    case 0x18: IN_OWN_BANK(throws_by_script(0xF8E5)); break;
    case 0x19: case 0x1B: Timer++; break;
    case 0x1A: ball_meets_kong(); break;
    case 0x1C: OBJ_ATTR(o) &= ~ATTR_FLIP_X; break;
    case 0x1D: IN_OWN_BANK(throws_by_script(0xF8EF)); break;
    case 0x1E: IN_OWN_BANK(throws_by_script(0xF8F9)); break;
    case 0x1F: IN_OWN_BANK(throws_several()); break;
    case 0x20: ball_meets_snowman(); break;
    case 0x21: other_kong_throws(); break;
    case 0x22: next_movement(); break;
    case 0x23: step_on(); break;
    case 0x24: sound_after_landing(0x63E); break;
    case 0x25: sound_after_landing(0x739); break;
    case 0x26: case 0x27: blow_bubble(); break;
    case 0x28: show_pupils(HIDDEN); break;
    case 0x29: show_pupils(0x8001); break;
    case 0x2A: random_speed(false); break;
    case 0x2B: OBJ_64(o) = 0; break;
    case 0x2C: OBJ_64(o)++; break;
    case 0x2D: next_state(); break;
    case 0x2E: machines_off(); break;
    default: ASSUME(!"a number of the list: 7, 9, 0B, 0F-11 are empty");
    }
}
NATIVE(0xB5F358, call_from_animation, RTL, 0) { call_from_animation(cpu.a); }
