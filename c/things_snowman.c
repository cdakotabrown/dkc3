/* The boss of level $21, a snowman: both throw snowballs at each other across a valley. $B59AC8-$B5A510. docs/things.md
 * Types: the snowman ($108), the Kong who throws ($3C0), snowballs ($3B8), the second Kong who waits ($3E8), the mark for the height of the throw ($048),
 * something that flies up and changes its layer ($02C). Two states of the snowman and its dispatcher stay the original's: see the end of the file. */
#include "things.h"

#define Thrower       W16(0x1BB9)               /* the Kong */
#define ThrowsLeft    W16(0x1B6D)
#define ThrowLow      W16(0x1B6F)               /* 0 high, 1 low */
#define ThrowMark     W16(0x1B77)
#define Timer         W16(0x1B7D)
#define Script        W16(0x1B81)
#define ThrowPause    W16(0x1B8D)
#define OtherKongName(n) (((n) + 1) ^ 3)        /* 05B5 = 0, 1 -> 2, 1 */
enum { UNHURTABLE = 0x10, LOOKS_RIGHT = 0x20, CAME_ONCE = 0x100 };       /* BossFlags */
#define VARIANT(o)    OBJ_60(o)                 /* added to its animations: 0 near, 4 far away (then it is smaller, probably) */
#define FEW_HITS ASSUME(HitsLeft <= 6)          /* set to 6 at the beginning, only counted down */
#define MORE_THAN_NONE ASSUME(HitsLeft >= 1 && HitsLeft <= 6)

/* $B5A38B: a colour of its palette glows; after a hit (+$4C) it runs through a list. $A69A-$A69D = place and value for CGRAM (probably) */
static void glow(void)
{
    u16 o = this_object(), colour;
    if (OBJ_4C(o) == 0) {
        u16 t = FrameCount << 2 & 0x3F;
        if (t & 0x20) t ^= 0x3F;
        colour = t << 5 | 0x1F;
    } else {
        Tmp1A = --OBJ_4C(o) & 0x1C;
        colour = b5w(0xA36B + (Tmp1A >> 1) + Tmp1A);
    }
    W16(0xA69C) = colour;
    W16(0xA69A) = (W16(o + 0x1F) & 0x0E) << 3 | 0x8F;
}
NATIVE(0xB5A38B, snowman_glow, RTS, 0) { glow(); }

/* $B59F51: Start is the pause here, too, but not before the Kong has arrived (its state 5) or while the picture is dark */
static void look_for_pause(void)
{
    u16 light = W16(0x04EC);
    if ((PadNew & PAD_START) && light != 0 && light < 0x100 && OBJ_STATE(held(Thrower)) != 5) GameFlags2 |= 0x10;
}
NATIVE(0xB59F51, look_for_pause, RTS, 0) { look_for_pause(); }

/* ---- pieces of the states ---- */

/* $B5A15A */
static void set_hurtable(void) { BossFlags = (BossFlags & ~UNHURTABLE) | b5w(0xA16A + HitsLeft * 2); }
NATIVE(0xB5A15A, set_hurtable, RTS, Y) { FEW_HITS; set_hurtable(); }

/* $B5A12F: in front (variant 0) it jumps higher: twice the speed less a quarter of it */
static void adapt_jump(void)
{
    u16 o = this_object(), v = OBJ_YSPEED(o);
    if (VARIANT(o) != 0) return;
    OBJ_YSPEED(o) = (minus(v) ? negate(v) >> 2 : negate(v >> 2)) + v + v;
}
NATIVE(0xB5A12F, adapt_jump, RTS, Y) { adapt_jump(); }

/* $B5A0A4: where it comes up: +$5C, +$5E = the lines where the jump up and the one down end */
static void place(u16 x, u16 priority, u16 top, u16 variant, u16 y)
{
    u16 o = this_object();
    OBJ_X(o) = x;
    put_priority(o, priority);
    OBJ_5C(o) = top;
    VARIANT(o) = variant;
    OBJ_Y(o) = OBJ_5E(o) = y;
}
static void choose_place(void)
{
    if (HitsLeft == 2 || HitsLeft >= 5) {
        u16 x = random_below(0x8D, false) + 0x139;
        if (x & 1) place(x, 0x2000, 0x175, 0, 0x1AD); else place(x, 0x1000, 0x145, 4, 0x165);
    } else place(0x180, 0x2000, 0x175, 0, 0x1AD);
}
NATIVE(0xB5A0A4, choose_place, RTS, X) { MORE_THAN_NONE; choose_place(); cpu.x = CurObject; }

/* $B5A110: state 2 */
static void begin_jump_up(void)
{
    u16 o = this_object(), record = 0xA3D7 + (HitsLeft - 1) * 4;
    OBJ_STATE(o) = 2;
    OBJ_YSPEED(o) = b5w(record);
    set_animation(b5w(record + 2) + VARIANT(o));
    adapt_jump();
}
NATIVE(0xB5A110, begin_jump_up, RTS, 0) { ASSUME(cpu.x == CurObject); MORE_THAN_NONE; begin_jump_up(); }

/* $B5A080: state 3, waits */
static void begin_waiting(void)
{
    OBJ_STATE(this_object()) = 3;
    Timer = b5b(0xA3EF + HitsLeft - 1);
    if (!(BossFlags & CAME_ONCE)) { BossFlags |= CAME_ONCE; Timer = 90; }
}
NATIVE(0xB5A080, begin_waiting, RTS, 0) { ASSUME(cpu.x == CurObject); MORE_THAN_NONE; begin_waiting(); }

/* $B5A074 */
static void set_throw_speed(void) { OBJ_ANIM_SPEED(this_object()) = b5w(0xA429 + HitsLeft * 2); }
NATIVE(0xB5A074, set_throw_speed, RTS, 0) { FEW_HITS; set_throw_speed(); }

/* $B59FE8: begins to throw: state 4, one ball after the other from its place, or 9, a row of them to one side */
static void face(bool right)
{
    u16 o = this_object();
    if (right) { BossFlags |= LOOKS_RIGHT; Script = 0xA4F9; OBJ_ATTR(o) |= ATTR_FLIP_X; }
    else       { BossFlags &= ~LOOKS_RIGHT; Script = 0xA4E1; OBJ_ATTR(o) &= ~ATTR_FLIP_X; }
    set_animation(right ? 0x1E7 : 0x1E6);
}
static void begin_throwing(void)
{
    u16 o = this_object();
    set_hurtable();
    if (HitsLeft == 2 || HitsLeft >= 5) {
        u16 record = b5w(0xA3F5 + HitsLeft * 2);
        ThrowsLeft = b5w(record);
        ThrowPause = b5w(record + 2);
        OBJ_STATE(o) = 4;
        Timer = 1;
    } else {
        face(OBJ_X(held(Thrower)) >= 0x180);
        ThrowsLeft = 3;
        Timer = 0;
        OBJ_STATE(o) = 9;
        set_throw_speed();
    }
}
NATIVE(0xB59FE8, begin_throwing, RTS, 0) { MORE_THAN_NONE; begin_throwing(); }

/* $B59F9B: one throw of state 4; after the last it hides (state 5) */
static void throw_one(void)
{
    u16 o = this_object();
    set_animation(0x1DF + VARIANT(o));
    if (--ThrowsLeft != 0) return;
    if (HitsLeft == 2 && ++OBJ_62(o) >= 8) { OBJ_62(o) = 0; Timer = 50; }      /* every eighth time it stays longer */
    else Timer = b5b(0xA40F + HitsLeft);
    OBJ_STATE(o) = 5;
}
NATIVE(0xB59F9B, throw_one, RTS, 0) { ASSUME(cpu.y == CurObject && (HitsLeft == 2 || HitsLeft == 5 || HitsLeft == 6)); throw_one(); }

/* $B59F05: state 11: tired, it can be hurt */
static void begin_rest(void)
{
    u16 o = this_object();
    OBJ_MESSAGE(o) = 0;
    OBJ_STATE(o) = 11;
    Timer = b5b(0xA424 + HitsLeft);
    set_animation(0x1E8);
    BossFlags &= ~UNHURTABLE;
}
NATIVE(0xB59F05, begin_rest, RTS, 0) { FEW_HITS; begin_rest(); }

/* $B59F28 */
void spawn_thrower(void)
{
    spawn(0xC4);
    u16 kong = Thrower = NewObject;
    OBJ_64(kong) = 0;                           /* pad 1 */
    if (W16(0x05B5) != 0) give_palette(kong, 8);
    OBJ_5C(kong) = W16(0x05B5) + 1;
    set_animation_of_new(0x198 + OBJ_5C(kong));
}
NATIVE(0xB59F28, spawn_thrower, RTS, X) { spawn_thrower(); }

/* ---- the states ---- */

static void snowman_is_hit(void)                /* $B59C4D, state 8 */
{
    if (--Timer != 0) { animate_and_end(); return; }
    u16 o = this_object();
    if (--HitsLeft != 0) {                      /* it falls back into its hole */
        OBJ_STATE(o) = 6;
        OBJ_YSPEED(o) = 0x200;
        animate_and_end();
        return;
    }
    play_sound(0x66B);
    OBJ_STATE(o) = 12;
    u16 kong = held(Thrower);
    OBJ_STATE(kong) = 6;
    set_animation_of(kong, 0x195 + OBJ_5C(kong));
}
/* $B59C19: true = it was hit, the rest of the state is left out */
static bool snowman_hit(void)
{
    u16 o = this_object();
    if ((BossFlags & UNHURTABLE) || OBJ_MESSAGE(o) == 0) return false;
    play_sound(0x66A);
    Timer = 100;
    OBJ_STATE(o) = 8;
    set_animation(0x1E1 + VARIANT(o));
    BossFlags |= UNHURTABLE;
    snowman_is_hit();
    return true;
}
static void snowman_comes_up(void)              /* $B59B8B, state 2 */
{
    u16 o = this_object();
    if (snowman_hit()) return;
    run_movement_by(3);
    if (OBJ_5C(o) >= OBJ_Y(o)) { OBJ_Y(o) = OBJ_5C(o); begin_waiting(); }
    animate_and_end();
}
static void snowman_starts(void)                /* $B59B7E, state 1 */
{
    OBJ_MESSAGE(this_object()) = 0;
    choose_place();
    begin_jump_up();
    set_hurtable();
    snowman_comes_up();
}
static void snowman_begins(void)                /* $B59B09, state 0 */
{
    u16 o = BossObject = this_object();
    OBJ_STATE(o)++;
    OBJ_62(o) = 0;
    HitsLeft = 6;
    spawn_thrower();
    if (GameFlags & 0x4000) {                   /* the second Kong was freed before: it is there and leaves */
        spawn(0xC4);
        u16 kong = NewObject;
        OBJ_X(kong) -= 0x28;
        OBJ_STATE(kong) = 3;
        give_palette(kong, W16(0x05B5) == 0 ? 8 : 7);
        OBJ_5C(kong) = OtherKongName(W16(0x05B5));
        set_animation_of_new(0x198 + OBJ_5C(kong));
        /* bug: meant for the Kong (as in $B5A2E3, where it is right), but X is the snowman again after the call */
        OBJ_ANIM_SPEED(o)--;
        OBJ_ORDER(o) -= 2;
    } else spawn(0xE4);
    clear_boss_flags();
    spawn_no_slot(0xC6);
    ThrowMark = NewObject;
    ThrowLow = 1;
    snowman_starts();
}
static void snowman_waits(void)                 /* $B59BA3, state 3 */
{
    if (snowman_hit()) return;
    if (--Timer == 0) begin_throwing();
    animate_and_end();
}
static void snowman_throws(void)                /* $B59BB1, state 4 */
{
    if (snowman_hit()) return;
    if (--Timer == 0) { Timer = ThrowPause; throw_one(); }
    animate_and_end();
}
static void snowman_stays(void)                 /* $B59BC5, state 5 */
{
    if (snowman_hit()) return;
    if (--Timer == 0) {
        u16 o = this_object();
        OBJ_STATE(o) = 6;
        OBJ_YSPEED(o) = b5w(0xA416 + HitsLeft * 2);
        adapt_jump();
    }
    animate_and_end();
}
static void snowman_goes_down(void)             /* $B59BE4, state 6 */
{
    u16 o = this_object();
    if (snowman_hit()) return;
    run_movement_by(3);
    if (OBJ_5E(o) < OBJ_Y(o)) {
        OBJ_Y(o) = OBJ_5E(o);
        OBJ_STATE(o) = 7;
        Timer = b5b(0xA3D1 + HitsLeft - 1);
    }
    animate_and_end();
}
static void snowman_is_below(void)              /* $B59C0B, state 7 */
{
    if (--Timer == 0) OBJ_STATE(this_object()) = 1;
    animate_and_end();
}
static void snowman_throws_row(void)            /* $B59C8A, state 9: three rows, from one side and the other */
{
    u16 o = this_object();
    if (snowman_hit()) return;
    if (Timer != 0) {
        Timer = 0;
        if (--ThrowsLeft == 0) {
            if (HitsLeft == 4) begin_rest();
            else {
                ASSUME(HitsLeft == 1 || HitsLeft == 3);         /* the others never come to state 9 */
                Script = HitsLeft == 1 ? 0xA45A : 0xA433;
                Timer = HitsLeft == 1 ? 0x1E : 0x28;
                OBJ_STATE(o) = 10;
                set_animation(0x1EC);
            }
        } else {
            bool right = !(BossFlags & LOOKS_RIGHT);
            BossFlags ^= LOOKS_RIGHT;
            Script = right ? 0xA4F9 : 0xA4E1;
            set_animation(right ? 0x1E7 : 0x1E6);
            set_throw_speed();
        }
    }
    animate_and_end();
}
static void snowman_throws_script(void)         /* $B59CD0, state 10 */
{
    if (--Timer == 0) {
        if (b5b(Script) == 0) { begin_rest(); return; }
        Timer = b5b(Script + 1);
        set_animation(0x1ED);
    }
    animate_and_end();
}
static void snowman_rests(void)                 /* $B59CFC, state 11 */
{
    if (snowman_hit()) return;
    if (OBJ_ANIMATION(this_object()) == 0x1EB) { if (Timer != 0) begin_throwing(); }
    else if (--Timer == 0) { set_animation(0x1EB); return; }
    animate_and_end();
}
static void snowman_shakes(void)                /* $B59D1F, state 12: faster and faster, then it bursts */
{
    u16 o = this_object();
    OBJ_ANIM_SPEED(o) += 6;
    if (OBJ_ANIM_SPEED(o) >= 0x400) {
        play_sound(0x60E);
        play_sound(0x70F);
        OBJ_STATE(o) = 13;
        OBJ_ORDER(o) = 0xDA;
        OBJ_5C(o) = 0x9EB0;
        u16 mark = held(ThrowMark);
        ThrowMark = 0;
        remove_object_y(mark);
        spawn(0xE0);
        spawn_level_prize_slot(0x15C);
        u16 prize = held(NewObject), kong = held(Thrower);
        OBJ_62(prize) = OBJ_X(kong);            /* it goes to the Kong */
        OBJ_64(prize) = OBJ_Y(kong);
        OBJ_X(prize) = OBJ_X(o);
        OBJ_Y(prize) = OBJ_Y(o);
        OBJ_STATE(kong) = 6;
        set_animation_of(kong, 0x192 + OBJ_5C(kong));
    }
    animate_and_end();
}
/* $B59D97, state 13: a piece in each frame; list at $B59EB0, 11 bytes each: picture (0-3), speed down and its divisor, how low it falls at least and at most
 * (a word and a byte), +7..+10 what goes into +$66, +$60, X and Y */
static void snowman_bursts(void)
{
    enum { P_KIND = 0, P_SPEED = 1, P_STEPS = 3, P_FALL_MIN = 4, P_FALL_MAX = 6, P_66 = 7, P_60 = 8, P_X = 9, P_Y = 10, P_SIZE = 11 };
    u16 o = this_object(), record = OBJ_5C(o);
    ASSUME(record >= 0x8000);                   /* a table in bank $B5 */
    u16 kind = b5w(record + P_KIND);
    if (minus(kind)) {
        Timer = 1;
        OBJ_STATE(o) = 14;
        animate_and_end();
        return;
    }
    spawn(0xDA);
    set_animation_of_new(kind + 0x208);
    u16 piece = held(NewObject);
    W8(piece + 0x12) = b5b(record + P_X);
    W8(piece + 0x16) = b5b(record + P_Y);
    W8(piece + 0x66) = b5b(record + P_66);
    u8 v60 = b5b(record + P_60), steps = b5b(record + P_STEPS);
    W8(piece + 0x60) = v60;
    u8 least = b5b(record + P_FALL_MIN), most = b5b(record + P_FALL_MAX);
    u16 fall = random_below((u8)(most - least), most >= least) + b5w(record + P_FALL_MIN);
    OBJ_5E(piece) = fall;
    W8(piece + 0x6C) = steps;
    u16 speed = hw_divide(fall, steps, NULL);
    if (minus(b5w(record + P_SPEED))) speed = -speed;
    OBJ_5C(piece) = speed + half(speed);
    u16 product = hw_multiply(steps, v60);
    OBJ_68(piece) = kind;
    if (kind != 0) OBJ_ORDER(piece) = 0xE0;
    u16 rate = hw_divide(b5w(0x9F01 + kind * 2), product, NULL);
    u16 share = hw_multiply(rate, 0xF0 - OBJ_5E(piece));
    u16 pace = hw_divide(share, 0xF0, NULL);
    OBJ_ANIM_SPEED(piece) = pace ? pace : 0x100;
    OBJ_5C(o) += P_SIZE;
    animate_and_end();
}
static void snowman_is_gone(void)               /* $B59E8D, state 14 */
{
    u16 o = this_object();
    if (--Timer != 0) return;
    OBJ_VISIBLE(o) = HIDDEN;
    OBJ_STATE(o) = 15;
    give_palette_back(o);
    free_sprite_slots(o);
}
NATIVE(0xB59B09, snowman_begins, OBJ, 0) { enter_state(); snowman_begins(); }
NATIVE(0xB59B7E, snowman_starts, OBJ, 0) { enter_state_70(); MORE_THAN_NONE; snowman_starts(); }
NATIVE(0xB59B8B, snowman_comes_up, OBJ, 0) { enter_state_70(); MORE_THAN_NONE; snowman_comes_up(); }
NATIVE(0xB59BA3, snowman_waits, OBJ, 0) { enter_state(); MORE_THAN_NONE; snowman_waits(); }
NATIVE(0xB59BB1, snowman_snowman_throws, OBJ, 0) { enter_state(); ASSUME(HitsLeft == 2 || HitsLeft == 5 || HitsLeft == 6); snowman_throws(); }
NATIVE(0xB59BC5, snowman_stays, OBJ, 0) { enter_state(); MORE_THAN_NONE; snowman_stays(); }
NATIVE(0xB59BE4, snowman_goes_down, OBJ, 0) { enter_state(); MORE_THAN_NONE; snowman_goes_down(); }
NATIVE(0xB59C0B, snowman_is_below, OBJ, 0) { enter_state(); in_scripts(CurObject, 0x1DE, 0x1ED); snowman_is_below(); }
NATIVE(0xB59C4D, snowman_is_hit, OBJ, 0) { ASSUME(is_object(CurObject) && (cpu.y == CurObject || Timer != 1)); snowman_is_hit(); }
NATIVE(0xB59C8A, snowman_throws_row, OBJ, 0) { enter_state(); MORE_THAN_NONE; snowman_throws_row(); }
NATIVE(0xB59CD0, snowman_throws_script, OBJ, 0) { enter_state(); FEW_HITS; snowman_throws_script(); }
NATIVE(0xB59CFC, snowman_rests, OBJ, 0) { enter_state(); MORE_THAN_NONE; snowman_rests(); }
NATIVE(0xB59D1F, snowman_shakes, OBJ, 0) { enter_state(); snowman_shakes(); }
NATIVE(0xB59D97, snowman_bursts, OBJ, 0) { enter_state(); snowman_bursts(); }
NATIVE(0xB59E8D, snowman_is_gone, OBJ, 0) { enter_state(); snowman_is_gone(); }
/* $B59AF7, state 16: when it is dark the level is left at once ($FFFF: probably "given up") */
static void leaves_at_once(void)
{
    if (W16(0x04EC) == 0) { LeaveReason = 0xFFFF; cpu.s -= 3; leave_by_reason(); }        /* called with jsl, and does not come back */
}
static void fades_and_leaves(void)              /* $B59EAA, state 15 */
{
    cpu.s -= 2;                                 /* called with jsr */
    if (!leave_when_dark()) cpu.s += 2;
}
NATIVE(0xB59AF7, snowman_leaves_at_once, OBJ, 0) { enter_state(); leaves_at_once(); }
NATIVE(0xB59EAA, snowman_leaves, OBJ, 0) { enter_state(); fades_and_leaves(); }

/* $B59AC8: type $108, the snowman */
NATIVE(0xB59AC8, snowman_boss, OBJ, 0)
{
    enter_state();
    u16 state = state_index();
    ASSUME(state < 17);
    glow();
    look_for_pause();
    if (state >= 1 && state <= 11 && state != 7 && state != 8) MORE_THAN_NONE;
    if (state == 4) ASSUME(HitsLeft == 2 || HitsLeft == 5 || HitsLeft == 6);
    switch (state) {
    case 0: snowman_begins(); break;
    case 1: snowman_starts(); break;
    case 2: snowman_comes_up(); break;
    case 3: snowman_waits(); break;
    case 4: snowman_throws(); break;
    case 5: snowman_stays(); break;
    case 6: snowman_goes_down(); break;
    case 7: snowman_is_below(); break;
    case 8: snowman_is_hit(); break;
    case 9: snowman_throws_row(); break;
    case 10: { FEW_HITS; snowman_throws_script(); break; }
    case 11: snowman_rests(); break;
    case 12: snowman_shakes(); break;
    case 13: snowman_bursts(); break;
    case 14: snowman_is_gone(); break;
    case 15: fades_and_leaves(); break;
    case 16: leaves_at_once(); break;
    }
}

/* ---- the Kong who throws, type $3C0. States 0 and 1 are those of the sideshow (stand_walk, stand_throw) ---- */

void stand_walk(void);
void stand_throw(u16 speed);

/* $B5A277: up and down choose the height of the throw */
static void choose_height(void)
{
    u16 pad = W16(0x04D6 + OBJ_64(this_object()));
    if (pad & PAD_UP) ThrowLow = 0; else if (pad & PAD_DOWN) ThrowLow = 1;
}
NATIVE(0xB5A277, choose_height, RTS, X) { ASSUME(cpu.x == CurObject && OBJ_64(CurObject) <= 2); choose_height(); }

/* $B5A295: blinks after a hit: +$66 times, 6 frames each */
static void blink(void)
{
    u16 o = this_object();
    if (OBJ_68(o) == 0 || --OBJ_68(o) != 0 || --OBJ_66(o) == 0) return;
    OBJ_68(o) = 6;
    OBJ_VISIBLE(o) ^= HIDDEN;
}
NATIVE(0xB5A295, snowman_blink, RTS, X) { ASSUME(cpu.x == CurObject); blink(); }

/* $B5A2AE, $B5A2CC: runs out to the left, comes in from there */
static void run(u16 to, u16 speed)
{
    u16 o = this_object();
    OBJ_5E(o) = to;
    OBJ_ANIM_SPEED(o) = 0x200;
    OBJ_XSPEED(o) = OBJ_XTARGET(o) = speed;
    OBJ_MOVEMENT(o) = 0x12;
}
void snowman_run_in(void) { run(0x220, 0x400); }
static void run_out(void) { run(0xD0, 0xFC00); turn_x(this_object()); }
NATIVE(0xB5A2AE, run_out, RTS, X) { ASSUME(cpu.x == CurObject); run_out(); }
NATIVE(0xB5A2CC, run_in, RTS, X) { ASSUME(cpu.x == CurObject); run(0x220, 0x400); }

static void thrower_stands(void)                /* $B5A19E, state 0 */
{
    blink();
    choose_height();
    stand_walk();
    animate_and_end();
}
static void thrower_throws(void)                /* $B5A1AC, state 1 */
{
    blink();
    choose_height();
    stand_throw(0x180);
    animate_and_end();
}
static void thrower_comes(void)                 /* $B5A1BC, state 2: the next state is in the high byte */
{
    u16 o = this_object();
    if (run_movement()) {
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0;
        OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));
        set_animation(0x195 + OBJ_5C(o));
    }
    animate_and_end();
}
static void second_kong_comes(void)             /* $B5A1D8, state 3 */
{
    if (run_movement()) { OBJ_STATE(this_object())++; run_out(); }
    animate_and_end();
}
static void second_kong_leaves(void)            /* $B5A1E6, state 4 */
{
    if (run_movement()) remove_and_end(); else animate_and_end();
}
static void second_kong_freed(void)             /* $B5A1F5, state 7 */
{
    u16 o = this_object();
    if (--OBJ_6A(o) == 0) {
        OBJ_5C(o) = OtherKongName(W16(0x05B5));
        set_animation(0x198 + OBJ_5C(o));
        run_out();
        OBJ_STATE(o) = 4;
    }
    animate_and_end();
}
static void players_change(void)                /* $B5A218, state 8: with two players everything stands still until the one whose turn it is presses a button */
{
    u16 o = this_object();
    if (TwoPlayerMode == 1) {
        GameFlags |= 0x100;
        FrameCount--;
        FreezeTime = 2;
        u16 t = ++OBJ_4C(o) & 0x1F;
        if (t == 0x10) { OBJ_VISIBLE(o) = HIDDEN; return; }
        if (t == 0) {
            OBJ_VISIBLE(o) = 0;
            cpu.a = 0x62D; original(0xB28018, RTL);             /* a sound */
        }
        if (!(PadNew & (PAD_START | PAD_Y)) || OBJ_4C(o) < 0x20) return;
        GameFlags &= ~0x100;
        unfreeze();
    }
    OBJ_STATE(o) = 0;
    OBJ_VISIBLE(o) = 0;
    unfreeze();
    thrower_stands();
}
static void thrower(u16 state)
{
    switch (state) {
    case 0: thrower_stands(); break;
    case 1: thrower_throws(); break;
    case 2: thrower_comes(); break;
    case 3: second_kong_comes(); break;
    case 4: second_kong_leaves(); break;
    case 5: case 6: animate_and_end(); break;
    case 7: second_kong_freed(); break;
    case 8: players_change(); break;
    default: ASSUME(!"a state of the thrower: 0-8");
    }
}
NATIVE(0xB5A189, snowman_thrower, OBJ, 0) { enter_state(); ASSUME(OBJ_64(CurObject) <= 2); thrower(state_index()); }
NATIVE(0xB5A19E, thrower_stands, OBJ, 0) { enter_state_70(); ASSUME(OBJ_64(CurObject) <= 2); thrower_stands(); }
NATIVE(0xB5A1AC, thrower_throws, OBJ, 0) { enter_state(); ASSUME(OBJ_64(CurObject) <= 2); thrower_throws(); }
NATIVE(0xB5A1BC, thrower_comes, OBJ, 0) { enter_state(); thrower_comes(); }
NATIVE(0xB5A1D8, second_kong_comes, OBJ, 0) { enter_state(); second_kong_comes(); }
NATIVE(0xB5A1E6, second_kong_leaves, OBJ, 0) { enter_state(); second_kong_leaves(); }
NATIVE(0xB5A1F5, second_kong_freed, OBJ, 0) { enter_state(); second_kong_freed(); }
NATIVE(0xB5A218, players_change, OBJ, 0) { enter_state(); ASSUME(OBJ_64(CurObject) <= 2); players_change(); }

/* ---- the small things ---- */

/* $B5A178, type $3B8: a ball in the air */
static void snowball(void)
{
    run_movement();
    if (OBJ_Y(this_object()) >= 0x1F0) remove_and_end(); else animate_and_end();
}
NATIVE(0xB5A178, snowball, OBJ, 0) { enter_state(); snowball(); }

/* $B5A2E3, type $3E8: the barrel with the second Kong (probably); a hit by the thrower's object opens it */
static void second_kong_waits(void)
{
    u16 o = this_object();
    if (touches(held(Thrower))) {
        GameFlags |= 0x4000;
        spawn(0xC4);
        u16 kong = NewObject;
        OBJ_X(kong) = OBJ_X(o);
        OBJ_STATE(kong) = 7;
        OBJ_6A(kong) = 20;
        OBJ_ORDER(kong) -= 2;
        give_palette(kong, W16(0x05B5) == 0 ? 8 : 7);
        OBJ_5C(kong) = OtherKongName(W16(0x05B5));
        set_animation_of_new(0x195 + OBJ_5C(kong));
        remove_object();
        play_sound(0x60C);
        burst();
    }
    animate_and_end();
}
NATIVE(0xB5A2E3, second_kong_waits, OBJ, 0) { enter_state(); second_kong_waits(); }

/* $B5A344, type $048 */
static void throw_mark(void) { OBJ_Y(this_object()) = b5w(0xA352 + ThrowLow * 2); }
NATIVE(0xB5A344, throw_mark, OBJ, 0) { enter_state(); ASSUME(ThrowLow <= 1); throw_mark(); }

/* $B5A356, type $02C: goes up behind the others and falls in front of them */
static void flies_over(void)
{
    u16 o = this_object();
    run_movement();
    if (!minus(OBJ_YSPEED(o))) { OBJ_ORDER(o) = 0xD0; put_priority(o, OBJ_5C(o)); }
    animate_and_end();
}
NATIVE(0xB5A356, flies_over, OBJ, 0) { enter_state(); flies_over(); }
