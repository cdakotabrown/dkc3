/* The sideshow: levels $4D and $4E (type $4C4), Kong against Cranky (or against the other player) in one of three games; a tent for each at the top and at the
 * bottom of the picture. $B5804B-$B590BE, $B59112. docs/things.md
 * Objects: the opponent (type $4C4, also the host who starts everything), the master of the game (type $184), the player's Kong (type $4D4), numbers.
 * Time runs in units of 50 ($32) of the master's steps. */
#include "things.h"

#define Opponent      W16(0x1B7F)               /* his object, type HOST when nobody plays him */
#define Player        W16(0x1BB9)
#define WhichGame     W16(0x0549)               /* 0..2 */
#define Outcome       W16(0x1BC5)               /* 0, 1, 2 = nobody won */
#define OutcomeCopy   W16(0x0545)
#define OutcomeKongs  W16(0x0543)               /* address of the list of prizes that belongs to it */
#define TwoTents      W16(0x0547)               /* 0 in level $4D, the opponent's address in $4E */
#define OpponentPlays W16(0x054B)
#define Goal          W16(0x054D)
#define ThrowWait     W16(0x1B81)               /* steps until the opponent throws */
#define TimeLeft      W16(0x1B8F)
#define TimeAll       W16(0x1BB5)
#define Rope          W16(0x1B9D)               /* game 0: 0..6, 3 = the middle */
#define PlayerScore   W16(0x1BAF)
#define OpponentScore W16(0x1BB1)
#define FirstHit      W16(0x1BBF)               /* game 1: who won it, $FFFF = nobody yet */
#define Wait          W16(0x1BC3)
#define SideFlags     W16(0x1B7D)               /* 04 a text is shown, 08 the last one, 10 the time blinks */
#define TextState     BossFlags                 /* bits 0-2 */
enum { TEXT_SHOWN = 4, TEXT_LAST = 8, TIME_DARK = 0x10 };
enum { TIME_DIGITS = 0x1B8B, SCORE_1 = 0x1BA7, SCORE_2 = 0x1BAB, CHANCE_1 = 0x1B95, CHANCE_2 = 0x1B97, TARGET_1 = 0x1B9F, TARGET_2 = 0x1BA1 };
enum { HOST = 0x4C4, WHO = 0x5C /* 1, 2: which Kong */ };
enum { BUTTONS = PAD_B | PAD_A };

/* the numbers of a game: table $B5FC85, 46 bytes each */
enum { G_CHANCE_1 = 0x00, G_CHANCE_2 = 0x02, G_CHANCE_3 = 0x04, G_STEP_EVERY = 0x06, G_MORE = 0x08, G_BALANCE = 0x0A, G_NUMBERS = 0x0C, G_STAY_LONG = 0x0E, G_STAY_SHORT = 0x10,
       G_TIME = 0x12, G_MORE_EVERY = 0x14, G_SCORE = 0x16, G_BEGIN = 0x18, G_WAIT_A = 0x1A, G_WAIT_B = 0x1C, G_WAIT_C = 0x1E, G_EASE = 0x22, G_CHANCE_START = 0x24, G_GROWTH = 0x26,
       G_IS_OVER = 0x28, G_END_BEGIN = 0x2A, G_END = 0x2C };

/* The two-tent variant (level $4E) is not finished in the original: with TwoTents set it takes routines from places that hold none ($B581E6 is code, not a table). */
#define ONE_TENT ASSUME(TwoTents == 0)
#define GOOD_GAME ASSUME(WhichGame < 3)
static u16 of_game_list(void)  { GOOD_GAME; ONE_TENT; return b5w(0xFC85 + WhichGame * 2); }
static u16 of_game(int which)  { return b5w(of_game_list() + which); }


/* ---- text (area enemies) ---- */
static void clear_text(void) { original(0xB68045, RTL); }
static void show_text(u16 number) { cpu.x = number; original(0xB68048, RTL); }

/* ---- leaving ---- */

/* $B590EA */
static bool button_ends_it(void) { return ((Pad1Held | Pad2Held) & BUTTONS) && !minus(W16(0x04EC)); }
NATIVE(0xB590EA, button_ends_it, RTS, X | Y | C) { cpu.c = button_ends_it(); }

/* $B590D1: true when it is dark */
static bool faded_out(void)
{
    if (!minus(W16(0x04EC))) set_brightness(0x830F);
    run_fade();
    return W16(0x04EC) == 0;
}
NATIVE(0xB590D1, faded_out, RTS, C) { cpu.c = faded_out(); }

/* $B590FE: mode $B48000 follows. (The original loads $8348 into A as well and does not use it.) */
static void to_the_map(void)
{
    ModeRoutine = 0x8000;
    W16(0x0050) = 0x00B4;
    W16(0x0613) |= 0x4000;
}
NATIVE(0xB590FE, to_the_map, RTS, 0) { to_the_map(); }

/* ---- the opponent ---- */

/* $B58120 */
static void spawn_player(void)
{
    spawn(TwoTents * 2 + 0x9E);
    u16 kong = Player = NewObject;
    OBJ_5C(kong) = W16(0x05B5) + 1;
    OBJ_64(kong) = 0;                           /* the first pad */
    set_animation_of_new(0x198 + OBJ_5C(kong));
    kong = held(NewObject);
    OBJ_ANIM_SPEED(kong) = 0x80;
    if (TwoTents == 0) { OBJ_X(kong) = 0xE0; OBJ_Y(kong) = 0x16E; } else OBJ_Y(kong) = TwoTents;
    if (!(OBJ_5C(kong) & 1)) give_palette(kong, TwoTents * 8 + 8);
}
NATIVE(0xB58120, spawn_player, RTS, 0) { ASSUME(TwoTents < 0x1500); spawn_player(); }

/* $B5817C: the other player's Kong. With carry set (nobody does that) it would be nobody. */
static void spawn_opponent(bool nobody)
{
    spawn(TwoTents * 2 + 0x9E);
    u16 kong = Opponent = NewObject;
    OBJ_5C(kong) = nobody ? 0 : (W16(0x05B5) ^ 1) + 1;
    OBJ_64(kong) = 2;                           /* the second pad */
    u16 who = OBJ_5C(kong);
    if (who != 0) give_palette(kong, TwoTents * 8 + (who & 1 ? 7 : 8));
}
NATIVE(0xB5817C, spawn_opponent, RTS, 0) { ASSUME(TwoTents < 0x1500); spawn_opponent(cpu.c); }

/* $B58053, state 0: prepares the picture, too */
static void opponent_begins(void)
{
    u16 o = Opponent = this_object();
    OBJ_STATE(o)++;
    if (W16(0x0623) & 0x4000) TextState = 4;    /* the explanation was read before */
    Goal = 25;
    if (LevelNumber == 0x4D) {
        OBJ_STATE(o) = 6;
        spawn_hidden(0x8C);                     /* the master of the game */
        TwoTents = 0;
        set_animation(0x195);
    } else {
        TwoTents = o;
        set_animation(LevelNumber);             /* bug (probably left over): the level's number becomes the animation */
    }
    if (TwoPlayerMode == 1 && OpponentPlays != 0) {
        WhichGame = 3;
        spawn_player();
        spawn_opponent(false);
        remove_object();
    } else spawn_player();
    if (TwoTents == 0) {
        u16 he = held(Opponent);
        OBJ_X(he) = OBJ_TYPE(he) == HOST ? 0x180 : 0xE0;
        OBJ_Y(he) = 0x1DE;
    }
    cpu.x = OBJ_TYPE(held(Opponent)) == HOST ? 0x180 : 0xE0; cpu.y = Opponent;
    original(0xBB8564, RTL);                    /* screen and HDMA off */
    Tmp1E = Tmp20 = 0;
    cpu.a = 0x10; original(0xB78027, RTL);      /* two background pictures (probably) */
    original(0xB7802A, RTL);
    reg16(0x4310, 0x1102);                      /* channel 1: the border between the tents by HDMA (probably) */
    reg16(0x4312, 0xA174);
    reg8(0x4314, 0x7E);
    reg8(0x4317, 0);
    for (int i = 0; i < 20; i++) W8(0xA174 + i) = b5b(0xFD80 + i);
    W16(0x04E4) = 0x0201;
    clear_text();
    reg8(0x4200, 0x81);
}

/* $B584E5: true once when the wait for the next throw is over; a new one begins */
static bool throw_wait_over(void)
{
    if (ThrowWait != 0) return false;
    ThrowWait = of_game(G_WAIT_B);
    return true;
}
NATIVE(0xB584E5, throw_wait_over, RTS, X | Y | C) { GOOD_GAME; ONE_TENT; cpu.c = throw_wait_over(); if (cpu.c) cpu.y = of_game_list(); }

/* $B58688: is it useless to go for the lower target? */
static bool target_not_worth_it(void)
{
    if (WhichGame == 1 && TimeLeft < 0xB4) return true;
    u16 target = held(W16(0x1BA5));
    return OBJ_ANIMATION(target) == 0x18E || OBJ_5C(target) < 24;
}
NATIVE(0xB58688, target_not_worth_it, RTS, X | Y | C) { cpu.c = target_not_worth_it(); if (WhichGame != 1 || TimeLeft >= 0xB4) cpu.y = W16(0x1BA5); }

static bool overflows(u16 a, u16 b) { return a + b > 0xFFFF; }      /* the carry of an addition */

static void opponent_goes_to(u16 x)
{
    u16 o = this_object();
    OBJ_5E(o) = x;
}
/* $B58547, state 1: stands and thinks */
static void opponent_thinks(void)
{
    u16 o = this_object();
    if (throw_wait_over()) {
        if (W16(TARGET_2) == 0) {                                      /* nothing to do: a walk now and then */
            if (random_step(true) >> 8 < W16(0x1B77)) {
                OBJ_STATE(o) = 2;
                OBJ_5E(o) = random_below(0xC0, false) + 0x120;
                OBJ_XTARGET(o) = minus(OBJ_5E(o) - OBJ_X(o)) ? 0xFD00 : 0x0300;
                set_animation(0x198);
            }
        } else if (random_step(true) >> 8 < W16(0x1B79)) ThrowWait = of_game(G_WAIT_A);
        else if (target_not_worth_it()) ThrowWait = of_game(G_WAIT_A);
        else {
            u16 target = held(W16(0x1BA5)), at = OBJ_X(target);
            if (random_step(false) >> 8 >= W16(0x1B7B)) {
                OBJ_STATE(o) = 3;
                W16(0x1C15) = at + 5;
                OBJ_5E(o) = random_below(20, at >= 0xFFFB) + W16(0x1C15);
                OBJ_XTARGET(o) = minus(OBJ_5E(o) - OBJ_X(o)) ? 0xFD00 : 0x0300;
            } else {
                OBJ_STATE(o) = 4;
                if (minus(OBJ_X(o) - at)) OBJ_5E(o) = at - 42;
                else {
                    W16(0x1C15) = at + 22;
                    OBJ_5E(o) = random_below(20, overflows(at, 22)) + W16(0x1C15);
                }
                OBJ_XTARGET(o) = OBJ_5E(o) >= OBJ_X(o) ? 0x0300 : 0xFD00;
            }
            set_animation(0x198);
        }
    }
    animate_and_end();
}

static void opponent_stands_again(void)         /* $B58669 */
{
    u16 o = this_object();
    OBJ_STATE(o) = 1;
    OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0;
    ThrowWait = of_game(G_WAIT_C);
    set_animation(0x195);
    animate_and_end();
}
/* $B5863F, states 2 and 4: walks */
static void opponent_walks(void)
{
    u16 o = this_object();
    approach_x_target(10);
    if (run_movement_by(0x12)) {                        /* it is there */
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0;
        if (OBJ_STATE(o) == 2) { opponent_stands_again(); return; }
        OBJ_STATE(o) = 5;
        set_animation(0x18F);                   /* throws; the animation goes back to state 1 */
    }
    animate_and_end();
}
/* $B58634, state 3: walks to the target as long as there is one */
static void opponent_walks_to_target(void)
{
    if (W16(TARGET_2) == 0 || target_not_worth_it()) opponent_stands_again();
    else opponent_walks();
}
/* $B586AF, state 9: goes away */
static void opponent_leaves(void) { approach_x_target(6); run_movement_by(0x12); animate_and_end(); }

/* $B586C0, state 11: crosses the picture; on the way back it meets the player and stops there */
static void opponent_visits(void)
{
    u16 o = this_object();
    approach_x_target(9);
    bool there = run_movement_by(0x12);
    if (there) {
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0xFC00;
        OBJ_Y(o) = 0x16E;
        OBJ_5E(o) = 0xE0;
        turn_x(o);
    }
    if (minus(OBJ_XTARGET(o)) && (u16)(OBJ_X(o) - OBJ_X(held(Player)) - !there) < 0x40) {
        u16 player = NewObject = held(Player);
        OBJ_STATE(o)++;
        OBJ_XTARGET(player) = 0xFC00;                          /* now the player's Kong walks out before him */
        OBJ_XSPEED(player) = 0;
        OBJ_STATE(player) = 5;
        OBJ_5E(player) = 0;
        set_animation_of_new(0x1CD + OBJ_5C(player));
        OBJ_ANIM_SPEED(held(Player)) = 0x200;
        OBJ_ANIM_SPEED(o) = 0x180;
    }
    animate_and_end();
}
/* $B58726, state 12: walks out below and takes the player along */
static void opponent_takes_player(void)
{
    u16 o = this_object();
    if (run_movement_by(0x12)) {
        OBJ_Y(o) = 0x1DE;
        OBJ_X(o) = 0x80;
        turn_x(o);
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0x0400;
        u16 kong = held(Player);
        OBJ_5E(o) = OBJ_5E(kong) = 0x1500;
        turn_x(kong);
        OBJ_XSPEED(kong) = OBJ_XTARGET(kong) = 0x0400;
        OBJ_Y(kong) = 0x1DE;
    }
    animate_and_end();
}
/* $B5852D, state 13 */
static void opponent_waits_to_throw(void)
{
    if (Wait != 0 && --Wait == 0) set_animation_of_new(0x18F);
    animate_and_end();
}
static void opponent(void)
{
    u16 state = OBJ_STATE(this_object());
    if (state == 0) { opponent_begins(); return; }
    ONE_TENT;
    switch (state) {
    case 1:  opponent_thinks(); break;
    case 2: case 4: opponent_walks(); break;
    case 3:  opponent_walks_to_target(); break;
    case 9:  opponent_leaves(); break;
    case 11: opponent_visits(); break;
    case 12: opponent_takes_player(); break;
    case 13: opponent_waits_to_throw(); break;
    default: ASSUME(state <= 14); animate_and_end();       /* 5-8, 10, 14: only the animation */
    }
}
NATIVE(0xB5804B, opponent, OBJ, 0) { enter_state(); opponent(); }
NATIVE(0xB58547, opponent_thinks, OBJ, 0) { enter_state(); GOOD_GAME; ONE_TENT; opponent_thinks(); }
NATIVE(0xB58634, opponent_walks_to_target, OBJ, 0) { enter_state(); GOOD_GAME; ONE_TENT; opponent_walks_to_target(); }
NATIVE(0xB5863F, opponent_walks, OBJ, 0) { enter_state_70(); GOOD_GAME; ONE_TENT; opponent_walks(); }
NATIVE(0xB586AF, opponent_leaves, OBJ, 0) { enter_state(); opponent_leaves(); }
/* the sideshow's animations ($18C-$19A, $1A5-$1A7, $1CD-$1D1) lie in one piece of scripts, up to where $19B begins */
NATIVE(0xB586C0, opponent_visits, OBJ, 0) { enter_state(); in_scripts(CurObject, 0x18C, 0x19B); opponent_visits(); }
NATIVE(0xB58726, opponent_takes_player, OBJ, 0) { enter_state(); opponent_takes_player(); }
NATIVE(0xB5852D, opponent_waits_to_throw, OBJ, 0) { enter_state(); opponent_waits_to_throw(); }

/* types that do nothing by themselves: numbers and pictures that the master changes */
NATIVE(0xB582E8, sideshow_type_4cc, OBJ, 0) { }
NATIVE(0xB582EB, sideshow_type_010, OBJ, 0) { }
NATIVE(0xB584F6, sideshow_type_4c8, OBJ, 0) { }

/* ---- numbers in the picture ---- */

/* $B583BE */
static u16 time_left_units(void) { return hw_divide(TimeLeft, 0x32, NULL); }
NATIVE(0xB583BE, time_left_units, RTS, A | X | Y) { cpu.a = time_left_units(); }

/* $B583F0: a number of one or two digits; `digits` = where the two objects are kept. A single digit stands in the middle. */
static void show_number(u16 number, u16 digits, u16 left)
{
    u16 ones, tens = hw_divide(number, 10, &ones);
    W16(0x1C15) = ones;
    W16(0x1C17) = tens;
    u16 o = held(W16(digits));
    if (tens != 0) {
        OBJ_VISIBLE(o) = 0x8000;
        OBJ_FRAME(o) = tens * 5 + 0x2981;
        OBJ_X(o) = left - 8;
        left += 9;
    } else OBJ_VISIBLE(o) = HIDDEN;
    o = held(W16(digits + 2));
    OBJ_X(o) = left;
    OBJ_FRAME(o) = ones * 5 + 0x2981;
}
NATIVE(0xB583F0, show_number, RTS, 0) { ASSUME(cpu.x == TIME_DIGITS || cpu.x == SCORE_1 || cpu.x == SCORE_2); show_number(cpu.a, cpu.x, cpu.y); }

/* $B58E58 with $B58E65: the time; in game 1 it counts up */
static void show_time(void)
{
    if (OBJ_STATE(this_object()) == 2) TimeLeft--;
    u16 units = time_left_units();
    if (WhichGame == 1) units = of_game(G_TIME) - units;
    show_number(units, TIME_DIGITS, 0x18);
}
NATIVE(0xB58E58, show_time, RTS, 0) { GOOD_GAME; ONE_TENT; show_time(); }

/* $B58E88: in the last ten units the time blinks. Bug: from 10 on both digits were meant to, but the same one is set twice. */
static void blink_time(void)
{
    if (TimeLeft > 0x1F4) return;
    time_left_units();
    OBJ_VISIBLE(held(W16(TIME_DIGITS + 2))) = TimeLeft & 8 ? HIDDEN : 0x8000;
}
NATIVE(0xB58E88, blink_time, RTS, 0) { blink_time(); }

/* $B58E27 */
static void show_scores(void) { show_number(PlayerScore, SCORE_1, 0xE6); show_number(OpponentScore, SCORE_2, 0xE6); }
NATIVE(0xB58E27, show_scores, RTS, 0) { show_scores(); }

/* $B58389: a chance of game 1, from 0 to its full value while the first units of time pass */
static u16 eased_chance(u16 full)
{
    W16(0x1C15) = full;
    u16 passed = hw_divide(TimeAll - TimeLeft, 0x32, NULL);
    if (passed >= of_game(G_EASE)) return full;
    return hw_divide(hw_multiply(passed, full), of_game(G_EASE), NULL);
}
/* $B58335 */
static void ease_chances(void)
{
    W16(0x1B77) = eased_chance(of_game(G_CHANCE_1));
    W16(0x1B79) = eased_chance(of_game(G_CHANCE_2));
    W16(0x1B7B) = eased_chance(of_game(G_CHANCE_3));
}
NATIVE(0xB58335, ease_chances, RTS, 0) { GOOD_GAME; ONE_TENT; ease_chances(); }

/* $B58CE3: what each game shows: routine G_NUMBERS */
static void show_game(void)
{
    GOOD_GAME; ONE_TENT;
    show_time();
    if (WhichGame == 0) blink_time();
    else if (WhichGame == 1) ease_chances();
    else { blink_time(); show_scores(); }
}
NATIVE(0xB58CE3, show_game, RTS, 0) { show_game(); }

/* ---- beginning ---- */

static u16 spawn_digit(void) { spawn(0x90); return NewObject; }
/* $B58318 with $B58E19: the time's two digits */
static void spawn_time(void)
{
    W16(TIME_DIGITS) = spawn_digit();
    W16(TIME_DIGITS + 2) = spawn_digit();
    OBJ_Y(held(W16(TIME_DIGITS + 2))) = 0x7C;
    OBJ_Y(held(W16(TIME_DIGITS))) = 0x7C;
}
NATIVE(0xB58E19, spawn_time, RTS, 0) { spawn_time(); }

/* $B582C3: the picture of the lamp that the rope is at */
static void set_lamp(u16 frame)
{
    ASSUME(Rope <= 6);                          /* seven words from $1BA7 on: the head above, five lamps, the head below */
    OBJ_FRAME(held(W16(SCORE_1 + Rope * 2))) = frame;
}
static u16 spawn_head(u16 y) { spawn(0x94); OBJ_Y(NewObject) = y; return NewObject; }          /* $B58DBA */
static void set_head(u16 o, u16 frame) { OBJ_FRAME(o) = OBJ_ANIMATION(o) = frame; }

/* $B58D6D: game 0: a head at the top and at the bottom, five lamps between them ($1BA7-$1BB3) */
static void begin_game_0(void)
{
    spawn_time();
    u16 o = W16(0x1BA7) = spawn_head(0x32);
    set_head(o, W16(0x05B5) == 0 ? 0x816D : 0x817C);
    o = W16(0x1BB3) = spawn_head(0xB2);
    set_head(o, OpponentPlays == 0 ? 0x818B : W16(0x05B5) == 0 ? 0x817C : 0x816D);
    spawn_no_slot(0x96);
    OBJ_Y(NewObject) = 0x48;
    W16(0x1BA9) = NewObject;
    for (int i = 1; i <= 4; i++) {
        spawn_no_slot(0x96);
        OBJ_ATTR(NewObject) = OBJ_ATTR(held(W16(0x1BA9)));
        OBJ_Y(NewObject) = 0x48 + 20 * i;
        W16(0x1BA9 + 2 * i) = NewObject;
    }
    set_lamp(0x50);
}
NATIVE(0xB58D6D, begin_game_0, RTS, 0) { ASSUME(Rope <= 6); begin_game_0(); }

/* ---- a target was hit: routine G_SCORE of the games' table. `second` (the carry flag) = it was the second target, the opponent's ---- */

/* $B5824C, game 0: the light goes one lamp towards the head of who was hit less; at a head the game is over (is_over_0) and nothing shines.
 * Otherwise both heads get the picture for where the light is: tables $B582AB and $B582B7, added to the head's first picture (kept in +$40). */
static void score_game_0(bool second)
{
    set_lamp(0x4B);                             /* dark */
    Rope += second ? 1 : -1;
    if (Rope == (second ? 6 : 0)) return;
    set_lamp(0x50);
    u16 above = held(W16(SCORE_1)), below = held(W16(0x1BB3));
    OBJ_FRAME(above) = b5w(0x82AB + Rope * 2) + OBJ_ANIMATION(above);
    OBJ_FRAME(below) = b5w(0x82B7 + Rope * 2) + OBJ_ANIMATION(below);
}
/* $B582D2 (game 1) and $B582DD (game 2), the same code twice: a point */
static void score_point(bool second) { if (second) OpponentScore++; else PlayerScore++; }
void sideshow_score(bool second)
{
    GOOD_GAME;
    if (WhichGame == 0) score_game_0(second); else score_point(second);
}
NATIVE(0xB5824C, score_game_0, RTS, 0) { score_game_0(cpu.c); }
NATIVE(0xB582D2, score_game_1, RTS, 0) { score_point(cpu.c); }
NATIVE(0xB582DD, score_game_2, RTS, 0) { score_point(cpu.c); }

/* $B58DE4: game 1 */
static void begin_game_1(void) { spawn_time(); FirstHit = 0xFFFF; }
NATIVE(0xB58DE4, begin_game_1, RTS, 0) { begin_game_1(); }

/* $B58E0F: game 2: two numbers of two digits. The scores are shown twice for no reason. */
static void begin_game_2(void)
{
    for (int i = 0; i < 4; i++) {
        u16 o = spawn_digit();
        W16(SCORE_1 + 2 * i) = o;
        give_palette(o, 0x3E);
    }
    OBJ_Y(held(W16(SCORE_1))) = OBJ_Y(held(W16(SCORE_1 + 2))) = 0x44;
    OBJ_Y(held(W16(SCORE_2))) = OBJ_Y(held(W16(SCORE_2 + 2))) = 0xB4;
    show_scores();
    show_scores();
    spawn_time();
}
NATIVE(0xB58E0F, begin_game_2, RTS, 0) { begin_game_2(); }

u16 sideshow_part(u16 value) { return hw_multiply(value, W16(0x1B6F)) >> 8; }                   /* $B584F9 */
/* $B58CEB: the numbers of the game. `easier`: the opponent's chances are (256 - easier) / 256 of those in the table. */
static void set_up_game(u16 easier)
{
    W16(0x1B6F) = 0x100 - easier;
    W16(0x1B99) = W16(0x1B9B) = 0;
    W16(0x1B93) = of_game(G_GROWTH);
    W16(CHANCE_1) = W16(CHANCE_2) = of_game(G_CHANCE_START);
    W16(0x1B71) = sideshow_part(of_game(G_CHANCE_1));
    W16(0x1B73) = sideshow_part(of_game(G_CHANCE_2));
    W16(0x1B75) = sideshow_part(of_game(G_CHANCE_3));
    W16(0x1B91) = of_game(G_STEP_EVERY);
    W16(0x1B83) = of_game(G_MORE_EVERY);
    if (WhichGame == 1) W16(0x1B77) = W16(0x1B79) = W16(0x1B7B) = 0;
    else {
        W16(0x1B77) = W16(0x1B71);
        W16(0x1B79) = W16(0x1B73);
        W16(0x1B7B) = W16(0x1B75);
        if (WhichGame == 0) Rope = 3;
    }
    TimeLeft = TimeAll = hw_multiply(of_game(G_TIME) + 1, 0x32) - 1;                          /* $B58F9E */
}
NATIVE(0xB58CEB, set_up_game, RTS, 0) { GOOD_GAME; ONE_TENT; set_up_game(cpu.a); }

/* ---- while it is played: targets appear ---- */

/* $B584C0 with $B584CF: a chance goes down to $FFFF / 2^difference, never up; at 0 it becomes 1. Returns the carry flag, which goes into the next random number. */
static bool limit_chance(u16 chance)
{
    u16 difference = W16(0x1C15), limit = 0xFFFF;
    if (difference != 0) {
        limit = difference < 16 ? 0xFFFF >> difference : 0;
        W16(0x1C15) = limit;
    }
    if (limit == 0) { W16(chance) = 1; return difference == 16; }
    if (limit >= W16(chance)) return true;
    W16(chance) = limit;
    return false;
}
/* $B58450, game 0: who is behind gets fewer targets... (the comparison of the numbers of targets so far). For the player's side the doubling was meant to be
 * left out next to the middle, as for the opponent's; but Rope - 4 is never 0 there. */
static bool balance_game_0(void)
{
    u16 d = W16(0x1C15) = W16(0x1B99) - W16(0x1B9B);
    if (Rope == 3) return true;
    if (Rope < 3) {
        if (minus(d)) return false;
        W16(0x1C15) = d << 1;
        return limit_chance(CHANCE_1);
    }
    if (!minus(d)) return true;
    d = -d;
    W16(0x1C15) = Rope == 4 ? d : d << 1;
    return limit_chance(CHANCE_2);
}
NATIVE(0xB58450, balance_game_0, RTS, C) { cpu.c = balance_game_0(); }
/* $B5849C, games 1 and 2 */
static bool balance_game_1(void)
{
    u16 d = W16(0x1B99) - W16(0x1B9B);
    if (d == 0) return true;
    W16(0x1C15) = minus(d) ? -d : d;
    return limit_chance(minus(d) ? CHANCE_2 : CHANCE_1);
}
NATIVE(0xB5849C, balance_game_1, RTS, C) { cpu.c = balance_game_1(); }

/* $B58F62: how long a target stays: less and less with the time */
static bool set_stay(u16 target)
{
    W16(0x1C15) = of_game(G_STAY_LONG) - of_game(G_STAY_SHORT);
    u16 share = hw_multiply(time_left_units(), W16(0x1C15));
    u16 stay = hw_divide(share, of_game(G_TIME), NULL);
    OBJ_5C(target) = stay + of_game(G_STAY_SHORT);
    return overflows(stay, of_game(G_STAY_SHORT));
}
/* $B58EFE: `side` = $1B9F (above) or $1BA1: its target's place 1..n, +4 the object, -6 how many it had, -10 its chance. Takes and returns the carry flag. */
static bool maybe_new_target(u16 side, bool carry)
{
    if (W16(side + 4) != 0) return carry;
    W16(0x1C19) = side;
    W16(0x1C15) = W16(side - 10) >> 8;
    if (random_below(0xFF, carry) >= W16(0x1C15)) return true;
    W16(side - 6)++;
    spawn(0x98);
    W16(side + 4) = NewObject;
    u16 place = random_below(b5w(0xFC79), cpu.c);
    W16(side) = place + 1;
    OBJ_Y(NewObject) = side == TARGET_1 ? 0x139 : 0x1A9;
    OBJ_X(NewObject) = b5w(0xFC7B + place * 2);
    return set_stay(NewObject);
}
NATIVE(0xB58EFE, maybe_new_target, RTS, C) { GOOD_GAME; ONE_TENT; ASSUME(cpu.y == TARGET_1 || cpu.y == TARGET_2); cpu.c = maybe_new_target(cpu.y, cpu.c); }

/* $B58EB3 */
static void run_targets(void)
{
    if (--W16(0x1B83) == 0) {
        W16(0x1B93) += of_game(G_MORE);
        W16(0x1B83) = of_game(G_MORE_EVERY);
    }
    if (--W16(0x1B91) != 0) return;
    W16(0x1B91) = of_game(G_STEP_EVERY);
    W16(CHANCE_1) += W16(0x1B93);
    W16(CHANCE_2) += W16(0x1B93);
    bool carry = WhichGame == 0 ? balance_game_0() : balance_game_1();
    carry = maybe_new_target(TARGET_1, carry);
    maybe_new_target(TARGET_2, carry);
}
NATIVE(0xB58EB3, run_targets, RTS, 0) { GOOD_GAME; ONE_TENT; run_targets(); }

/* ---- who has won ---- */

/* $B58C76, $B58C9D, $B58CB9: true = it is over */
static bool is_over_0(u16 *outcome)
{
    *outcome = 0;
    if (Rope == 0) return true;
    if (Rope == 6) { *outcome = 1; return true; }
    if (TimeLeft != 0) return false;
    *outcome = Rope < 3 ? 0 : Rope == 3 ? 2 : 1;
    return true;
}
static bool is_over_1(u16 *outcome)
{
    *outcome = 0;
    if (!minus(FirstHit)) { *outcome = FirstHit == OBJ_5C(held(Player)); return true; }
    if (TimeLeft != 0) return false;
    *outcome = 1;
    return true;
}
static bool is_over_2(u16 *outcome)
{
    *outcome = 0;
    if (Goal == PlayerScore) return true;
    if (Goal == OpponentScore) { *outcome = 1; return true; }
    if (TimeLeft != 0) return false;
    *outcome = OpponentScore < PlayerScore ? 0 : OpponentScore == PlayerScore ? 2 : 1;
    return true;
}
NATIVE(0xB58C76, is_over_0, RTS, C | X) { cpu.c = is_over_0(&cpu.x); }
NATIVE(0xB58C9D, is_over_1, RTS, C | X) { cpu.c = is_over_1(&cpu.x); }
NATIVE(0xB58CB9, is_over_2, RTS, C | X) { cpu.c = is_over_2(&cpu.x); }

/* $B58AF2 */
static void see_who_won(void)
{
    u16 outcome;
    if (!(WhichGame == 0 ? is_over_0(&outcome) : WhichGame == 1 ? is_over_1(&outcome) : is_over_2(&outcome))) return;
    Outcome = OutcomeCopy = outcome;
    OutcomeKongs = b5w((TimeLeft != 0 ? 0x8B4D : 0x8B53) + outcome * 2);
    play_music(b5w(0x8B32 + outcome * 2));
    OBJ_STATE(this_object()) = 5;
    if (W16(0x1BA3) != 0) OBJ_5C(held(W16(0x1BA3))) = 1;       /* the targets go */
    if (W16(0x1BA5) != 0) OBJ_5C(held(W16(0x1BA5))) = 1;
}
NATIVE(0xB58AF2, see_who_won, RTS, 0) { GOOD_GAME; ONE_TENT; see_who_won(); }

/* $B58B5F, $B58BBA, $B58C15: glad or sad, with a sign above each (spawn number) */
static void spawn_sign(u16 number, u16 y) { spawn_two_slots(number); OBJ_Y(NewObject) = y; }
static void show_outcome(void)
{
    static const struct { u16 player, player_sign, opponent, opponent_sign, state, state_two_tents; } looks[3] = {
        {0x192, 0xA2, 0x1A5, 0xA4,  8, 11}, {0x1A5, 0xA4, 0x192, 0xA2, 7, 10}, {0x1A5, 0xA6, 0x1A5, 0xA6, 10, 12} };
    ASSUME(Outcome < 3);
    u16 player = NewObject = held(Player);
    OBJ_STATE(player) = 4;
    set_animation_of_new(looks[Outcome].player + OBJ_5C(player));
    spawn_sign(looks[Outcome].player_sign, 0x1E);
    u16 he = NewObject = held(Opponent), animation = looks[Outcome].opponent;
    if (OBJ_TYPE(he) != HOST) { animation += OBJ_5C(he); OBJ_STATE(he) = 4; }
    else OBJ_STATE(he) = TwoTents == 0 ? looks[Outcome].state : looks[Outcome].state_two_tents;
    set_animation_of_new(animation);
    spawn_sign(looks[Outcome].opponent_sign, 0x8E);
}

/* ---- prizes and last words: what Cranky does while a text is shown ---- */

static void cranky(u16 state, u16 wait) { OBJ_STATE(held(Opponent)) = state; OBJ_5C(this_object()) = wait; }
/* $B58881: walks slowly out */
static void cranky_walks_out(void)
{
    u16 he = held(Opponent);
    OBJ_5E(he) = 0x230;
    OBJ_XSPEED(he) = OBJ_XTARGET(he) = 0x180;
    cranky(9, 200);
    set_animation_of_new(0x1CD);
    OBJ_ANIM_SPEED(held(NewObject)) = 0x80;
}
/* $B588AD: runs and comes back through the player's tent */
static void cranky_visits(void)
{
    u16 he = held(Opponent);
    OBJ_5E(he) = 0x250;
    OBJ_XTARGET(he) = 0x400;
    OBJ_XSPEED(he) = 0;
    cranky(11, 320);
    set_animation_of_new(0x1CD);
    OBJ_ANIM_SPEED(held(NewObject)) = 0x180;
}
/* $B588FE */
static void cranky_with_prize(void)
{
    cranky(14, 400);
    set_animation_of_new(0x1D0);
    OBJ_ORDER(held(Player)) = 0xD0;
}
static void cranky_does(u16 routine)            /* the lists at $B5FD15 name these */
{
    switch (routine) {
    case 0x8881: cranky_walks_out(); break;
    case 0x88AD: cranky_visits(); break;
    case 0x88DC: Wait = 80; cranky(13, 250); break;
    case 0x88F0: cranky(8, 230); break;
    case 0x88FE: cranky_with_prize(); break;
    case 0x891C: cranky(7, 230); break;
    case 0x892A: cranky(10, 230); break;
    default: ASSUME(!"a routine of the lists at $B5FD15");
    }
}
NATIVE(0xB58881, cranky_walks_out, RTS, 0) { ASSUME(cpu.y == Opponent); cranky_walks_out(); }
NATIVE(0xB588AD, cranky_visits, RTS, 0) { ASSUME(cpu.y == Opponent); cranky_visits(); }
NATIVE(0xB588DC, cranky_throws_later, RTS, 0) { ASSUME(cpu.y == Opponent); cranky_does(0x88DC); }
NATIVE(0xB588F0, cranky_state_8, RTS, 0) { ASSUME(cpu.y == Opponent); cranky_does(0x88F0); }
NATIVE(0xB588FE, cranky_with_prize, RTS, 0) { ASSUME(cpu.y == Opponent); cranky_with_prize(); }
NATIVE(0xB5891C, cranky_state_7, RTS, 0) { ASSUME(cpu.y == Opponent); cranky_does(0x891C); }
NATIVE(0xB5892A, cranky_state_10, RTS, 0) { ASSUME(cpu.y == Opponent); cranky_does(0x892A); }

/* ---- the master, type $184 ---- */

/* $B58938, state 0 */
static void master_begins(void)
{
    OBJ_STATE(this_object())++;
    SideFlags = 0;
    ThrowWait = 1;
    set_up_game(0x3C);
    if (WhichGame == 0) begin_game_0(); else if (WhichGame == 1) begin_game_1(); else begin_game_2();
    W16(TARGET_1) = W16(TARGET_2) = 0;
    Wait = 16;
}

/* $B5895D: which text comes next: 0, 2, 4 = the explanation, -1 = any other, -2 = no time for it in this frame ($1560 counts the time used, $80 is the limit) */
static int next_text(void)
{
    u16 used = W16(0x1560) + 0x100;
    if (used >= W16(0x0080)) return -2;
    W16(0x1560) = used;
    int step = (TextState & 7) - 3;
    if (step <= 0) TextState++;
    return step < 0 ? (TextState - 1) * 2 : -1;
}
/* $B58A71 */
static u16 spawn_big_number(void)
{
    spawn(0x90);
    give_palette(NewObject, 0x43);
    OBJ_FRAME(NewObject) = 0x2990;              /* a 3 */
    return NewObject;
}
/* $B5898D, state 1: Cranky speaks, one text after the other. A button ends it as soon as the explanation has been read once. */
static void master_talks(void)
{
    u16 o = this_object();
    bool enough = false;
    if (--Wait == 0) {
        enough = SideFlags & TEXT_LAST;
        SideFlags &= ~TEXT_LAST;
        if (!enough) {
            clear_text();
            int text = next_text();
            if (text != -2) {
                if (text == -1) {
                    SideFlags |= TEXT_LAST;
                    text = random_below(8, false) * 2 + 6;
                } else if ((TextState & 7) == 3) {
                    SideFlags |= TEXT_LAST;
                    W16(0x0623) |= 0x4000;
                }
                show_text(text);
                SideFlags |= TEXT_SHOWN;
                Wait = 237;
            }
        }
    }
    if (!enough && (TextState & 7) == 4 && ((Pad1Held | Pad2Held) & BUTTONS)) {
        enough = true;
        u16 kong = held(Player);
        if (OBJ_XSPEED(kong) != 0) {            /* still walking in: faster */
            OBJ_XSPEED(kong) = 0x400;
            OBJ_ANIM_SPEED(kong) = 0x200;
            u16 he = held(Opponent);
            if (OBJ_TYPE(he) != HOST) { OBJ_XSPEED(he) = 0x400; OBJ_ANIM_SPEED(he) = 0x200; }
        }
    }
    if (enough) {                               /* 3, 2, 1 */
        reg8(0x212C, 0x13);                     /* the text's layer goes */
        SideFlags &= ~TEXT_SHOWN;
        OBJ_STATE(o) += 2;
        OBJ_5C(o) = 0x27;
        u16 above = W16(0x1BBB) = spawn_big_number(), below = W16(0x1BBD) = spawn_big_number();
        if (TwoTents == 0) {
            OBJ_X(below) = OBJ_X(above) = 0x80;
            OBJ_Y(below) = 0x32;
            OBJ_Y(above) = 0xA2;
        }
    }
    show_game();
}

/* $B58A8E, state 3: counts down from 3 */
static void master_counts_down(void)
{
    u16 o = this_object();
    if (--OBJ_5C(o) == 0) {
        u16 above = held(W16(0x1BBB)), frame = OBJ_FRAME(above) - 5;
        if (frame == 0x2981) {
            remove_object_y(above);
            play_music(1);
            remove_object_y(held(W16(0x1BBD)));
            OBJ_STATE(o)--;
            OBJ_STATE(held(Player)) = 0;
            u16 he = held(Opponent);
            OBJ_STATE(he) = OBJ_TYPE(he) == HOST;
        } else {
            OBJ_FRAME(above) = frame;
            OBJ_FRAME(held(W16(0x1BBD))) = frame;
            OBJ_5C(o) = 0x27;
        }
    }
    show_game();
}
/* $B58AE3, state 2: the game */
static void master_plays(void)
{
    ThrowWait--;
    show_game();
    run_targets();
    see_who_won();
}

/* $B58355 and $B5835E, only game 1: the time blinks in another colour at the end */
static void time_blinks_begin(void) { OBJ_5E(this_object()) = 1; }
static void colour_time(u16 palette) { give_palette(held(W16(TIME_DIGITS)), palette); give_palette(held(W16(TIME_DIGITS + 2)), palette); }     /* $B59112 */
static void time_blinks(void)
{
    u16 o = this_object();
    if (Wait >= 2) {
        if (--OBJ_5E(o) != 0) return;
        OBJ_5E(o) = 10;
        SideFlags ^= TIME_DARK;
        if (SideFlags & TIME_DARK) { colour_time(0x0F); return; }
    }
    colour_time(0x44);
}
NATIVE(0xB5835E, time_blinks, RTS, 0) { time_blinks(); }

/* $B5882A, state 5: waits until the last targets have gone */
static void master_sees_outcome(void)
{
    if (W16(TARGET_1) | W16(TARGET_2)) return;
    OBJ_STATE(this_object())--;
    if (WhichGame == 1) time_blinks_begin();
    Wait = 155;
    show_outcome();
}
/* $B58790, state 4: glad and sad; then Cranky's last words */
static void master_shows_outcome(void)
{
    u16 o = this_object();
    if (minus(W16(0x04EC)) || (Wait < 60 && button_ends_it())) if (faded_out()) to_the_map();
    if (WhichGame == 1) time_blinks();
    if (--Wait != 0) return;
    u16 he = held(Opponent);
    if (OBJ_TYPE(he) != HOST && OBJ_5C(he) != 0) {             /* the other player: no words */
        OBJ_5C(o) = 1;
        OBJ_STATE(o) = 6;
        faded_out();
        return;
    }
    clear_text();
    u16 list = W16(0x003E) = b5w(0xFD15 + Outcome * 2);
    u16 entry = random_below(b5b(list), minus(Outcome)) * 4 + list;
    show_text(b5w(entry + 1));
    SideFlags |= TEXT_SHOWN;
    NewObject = Opponent;
    cranky_does(b5w(entry + 3));
    OBJ_STATE(o) = 6;
}
/* $B58770, state 6 */
static void master_ends(void)
{
    u16 o = this_object();
    if (!minus(W16(0x04EC)) && OBJ_5C(o) != 0 && !button_ends_it() && --OBJ_5C(o) != 0) return;
    if (faded_out()) to_the_map();
}
static void sideshow_master(u16 state)
{
    switch (state) {
    case 0: master_begins(); break;
    case 1: master_talks(); break;
    case 2: master_plays(); break;
    case 3: master_counts_down(); break;
    case 4: master_shows_outcome(); break;
    case 5: master_sees_outcome(); break;
    case 6: master_ends(); break;
    default: ASSUME(!"a state of the master: 0-6");
    }
}
NATIVE(0xB5875F, sideshow_master, OBJ, 0) { enter_state(); GOOD_GAME; ONE_TENT; sideshow_master(state_index()); }
NATIVE(0xB58938, master_begins, OBJ, 0) { enter_state(); GOOD_GAME; ONE_TENT; master_begins(); }
NATIVE(0xB5898D, master_talks, OBJ, 0) { enter_state(); GOOD_GAME; ONE_TENT; master_talks(); }
NATIVE(0xB58AE3, master_plays, OBJ, 0) { enter_state(); GOOD_GAME; ONE_TENT; master_plays(); }
NATIVE(0xB58A8E, master_counts_down, OBJ, 0) { enter_state(); GOOD_GAME; ONE_TENT; master_counts_down(); }
NATIVE(0xB58790, master_shows_outcome, OBJ, 0) { enter_state(); GOOD_GAME; ONE_TENT; ASSUME(Outcome < 3); master_shows_outcome(); }
NATIVE(0xB5882A, master_sees_outcome, OBJ, 0) { enter_state(); GOOD_GAME; ONE_TENT; master_sees_outcome(); }
NATIVE(0xB58770, master_ends, OBJ, 0) { enter_state(); master_ends(); }

/* ---- the player's Kong, type $4D4, and the one in the snowman's level, type $3C0 ---- */

#define PAD_OF(o, pad) W16((pad) + OBJ_64(o))   /* +$64 = 0 or 2: whose pad */

/* $B59088: left and right between X = $120 and $1E0; at the border the speed is halved each frame */
static void stand_steer(u16 o)
{
    u16 pad = PAD_OF(o, 0x04D6);
    OBJ_XTARGET(o) = 0;
    if (pad & PAD_LEFT) {
        if (minus(OBJ_X(o) - 0x120)) OBJ_XSPEED(o) = half(OBJ_XSPEED(o)); else OBJ_XTARGET(o) = -OBJ_60(o);
    } else if (pad & PAD_RIGHT) {
        if (!minus(OBJ_X(o) - 0x1E0)) OBJ_XSPEED(o) = half(OBJ_XSPEED(o)); else OBJ_XTARGET(o) = OBJ_60(o);
    }
}
static void stand_move(u16 o)                   /* $B59053 */
{
    stand_steer(o);
    if (OBJ_XTARGET(o) == 0 && (minus(OBJ_XSPEED(o)) ? negate(OBJ_XSPEED(o)) : OBJ_XSPEED(o)) < 0x60) OBJ_XSPEED(o) = 0;
    approach_x_target(10);
    run_movement_by(2);
}
/* $B5900F: walks; B or A begins a throw (state + 1) */
void stand_walk(void)
{
    u16 o = this_object();
    ASSUME(OBJ_64(o) <= 2 && OBJ_5C(o) <= 2);
    OBJ_60(o) = 0x300;
    u16 wanted = 0;
    if (OBJ_XSPEED(o) | OBJ_XTARGET(o)) wanted = 0x198;
    else if (OBJ_ANIMATION(o) != 0x1A5 + OBJ_5C(o)) wanted = 0x195;            /* $1A5: sad */
    if (wanted != 0 && OBJ_ANIMATION(o) != wanted + OBJ_5C(o)) set_animation(wanted + OBJ_5C(o));
    if (PAD_OF(o, 0x04DA) & BUTTONS) {
        OBJ_STATE(o)++;
        OBJ_62(o) = 0;                          /* 0 = the button is still held */
        set_animation(0x18F + OBJ_5C(o));
        OBJ_60(o) = 0x80;
    }
    stand_move(o);
}
NATIVE(0xB5900F, stand_walk, RTS, 0) { ASSUME(cpu.x == CurObject); stand_walk(); }
/* $B59078: while the arm is out */
void stand_throw(u16 speed)
{
    u16 o = this_object();
    ASSUME(OBJ_64(o) <= 2);
    OBJ_60(o) = speed;
    if (!(PAD_OF(o, 0x04D6) & BUTTONS)) OBJ_62(o)++;
    stand_move(o);
}
NATIVE(0xB59078, stand_throw, RTS, 0) { ASSUME(cpu.x == CurObject); stand_throw(cpu.a); }

/* $B58FE0, state 2: walks in by itself, then stands */
static void player_comes(void)
{
    u16 o = this_object();
    if (run_movement()) {
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0;
        OBJ_STATE(o)++;
        set_animation(0x195 + OBJ_5C(o));
    }
    animate_and_end();
}
static void sideshow_player(u16 state)
{
    switch (state) {
    case 0: stand_walk(); animate_and_end(); break;
    case 1: stand_throw(0x80); animate_and_end(); break;
    case 2: player_comes(); break;
    case 3: case 4: animate_and_end(); break;
    case 5: approach_x_target(13); run_movement_by(0x12); animate_and_end(); break;        /* led out by Cranky */
    default: ASSUME(!"a state of the player: 0-5");
    }
}
NATIVE(0xB58FBD, sideshow_player, OBJ, 0) { enter_state(); sideshow_player(state_index()); }
NATIVE(0xB58FE0, player_comes, OBJ, 0) { enter_state(); player_comes(); }
