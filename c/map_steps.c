/* What the bears say and do: the conversation in a cabin is a list of steps (3 bytes: routine, next step). Each step shows a text and says how long it stays. docs/map.md
 * bear0..bear12: the number of the cabin (table $B4F6AA). What things are called here is a guess from what is done with them. */
#include "map.h"

enum { TALKING = 0x032F /* the bear's animation */ };
#define SHOP_FLAGS    W16(0x0615)      /* flags of bear n: $0615 + 2n */
#define BEAR_FLAGS(n) W16(0x0615 + 2 * (n))
#define Belongings    W16(0x0605)      /* what is carried from bear to bear, a bit for each thing */
#define BirdsFound    W16(0x05CD)
#define BonusCoins    W16(0x05CB)
#define Wheels        W16(0x0603)      /* high byte: how many are in the machine */
#define WheelsBrought W16(0x1C9B)      /* Wheels | those found */
#define OpenPlaces    W16(0x05FF)
#define GiftObject    W16(0x18E7)      /* +$5C what is taken from the Kongs, +$60 what they get */
#define TextLines     W16(0x1D3F)
#define TextSides     W16(0xA19C)
#define PadExit       W16(0x1C59)      /* direction in which the door is */

/* ---- how a step ends ---- */
static void say(u16 text) { erase_text(); show_text(text, 0x2000, TALKING); }
static void wait_long(void)              { ScreenWait = 0x0160; }                                       /* $B48F7D */
static void then_step_1(void)            { ScreenStep = 1; wait_long(); }                               /* $B48F84 */
static void at_once_step_1(void)         { ScreenWait = 1; ScreenStep = 1; TextLines = 0; }             /* $B48F8C */
static void say_and_wait(u16 text)       { say(text); wait_long(); }                                    /* $B48F99 */
static void say_then_step_1(u16 text)    { say(text); then_step_1(); }                                  /* $B48FA8 */
static void answer(u16 text)             { say(text); ScreenWait = 0x01A0; }                            /* $B490E4 */
static void answer_new_choice(u16 text)  { Choice = 0; answer(text); }
static void say_any(u16 list)            { say_one_of(list, TALKING); }
static void greet(void)                  { say_any(3); wait_long(); }                                   /* $B48F74 */

static void walk_out(void)              /* $B4904A: the Kongs go; the longer the text, the later they are gone */
{
    ScreenWait = swapped(TextLines + 2) >> 2;
    ScreenFlags |= SCREEN_WAITS;
    enum { TURNED = 0x0800 };
    bool from_left = PadExit & PAD_LEFT;
    if (MapFlags & 0x4000) run_out_left();
    else if (ScreenProgress & TURNED) { ScreenProgress ^= TURNED; if (from_left) run_out_right(); else run_out_left(); }
    else if (from_left) walk_out_left();
    else walk_out_right();
}
static void say_and_go(u16 text) { say(text); walk_out(); }                                             /* $B48FB7 */

/* $B490B5: false = too expensive */
bool pay(u16 price, u16 *left)
{
    *left = BearCoins - price;
    if (*left & 0x8000) return BearCoins >= price;      /* the carry of the sum: false, unless there were $8000 coins and more */
    ASSUME(CoinObject >= 0x0878 && CoinObject < 0x1480);
    W16(CoinObject + 0x64) = *left;
    return true;
}
#define COINS_ARE_SANE() ASSUME(BearCoins < 0x0100 && CoinObject >= 0x0878 && CoinObject < 0x1480)
NATIVE(0xB490B5, pay, RTS, A | X | C) { COINS_ARE_SANE(); ASSUME(cpu.a < 0x100); cpu.c = pay(cpu.a, &cpu.a); if (cpu.c) cpu.x = CoinObject; }
static bool can_pay(u16 price) { u16 left; return pay(price, &left); }
static void too_expensive(void)         /* $B4909C */
{
    play_sound(0x0567);
    play_sound(0x0668);
    say_one_of(9, 0);
    ScreenWait = 0x01A0;
}
#define GIFT_IS_SANE() ASSUME(GiftObject >= 0x0878 && GiftObject < 0x1480)
static void get_thing(u16 thing) { GIFT_IS_SANE(); W16(GiftObject + 0x60) = thing; ScreenProgress ^= thing; play_sound(0x0466); }
NATIVE(0xB490C6, get_thing, RTS, 0) { get_thing(cpu.a); }
static void give_thing(u16 thing) { GIFT_IS_SANE(); W16(GiftObject + 0x5C) = thing; play_sound(0x0466); }
NATIVE(0xB490D7, give_thing, RTS, 0) { give_thing(cpu.a); }
static void show_coins(void) { COINS_ARE_SANE(); u16 coins = W16(0x18DF) = CoinObject; OBJ_STATE(coins) = 0; W16(coins + 0x62) = 0; }
NATIVE(0xB49108, show_coins, RTS, 0) { show_coins(); }

/* $B4AB1F: an object that shows a number */
static void make_counter(u16 list, u16 number)
{
    W16(0x1C6D) = number;
    CoinObject = make_thing(list);
    W16(CoinObject + 0x64) = W16(0x1C6D);
    W16(0x18F7) = W16(0x00B6) = take_palette(0x0F);
}
void make_coin_counter(void) { make_counter(0x0266, BearCoins); }
NATIVE(0xB4AB1F, make_coin_counter, RTS, X) { make_coin_counter(); cpu.x = CoinObject; }
NATIVE(0xB4AB25, make_counter, RTS, X) { make_counter(cpu.y, cpu.a); cpu.x = CoinObject; }

/* ---- steps that several have ---- */
void begin_leaving(void)                /* $B486A9 */
{
    ScreenFlags |= SCREEN_LEAVES;
    W16(0x04ED) = 0;
    W16(0x04EC) = 0x820F;
    ScreenStep--;
}
NATIVE(0xB486A9, begin_leaving, RTS, 0) { begin_leaving(); }
NATIVE(0xB48F58, step_first_words, RTS, 0)
{
    if (ScreenProgress & 0x8000 || say_next(0, TALKING)) return;
    ScreenWait = 0x0140;
    ScreenStep++;
}
NATIVE(0xB48F74, step_greet, RTS, 0) { greet(); }
NATIVE(0xB48F7D, step_wait, RTS, 0) { wait_long(); }
NATIVE(0xB48F84, step_1_next, RTS, 0) { then_step_1(); }
NATIVE(0xB48F8C, step_1_at_once, RTS, 0) { at_once_step_1(); }
NATIVE(0xB4904A, walk_out, RTS, 0) { walk_out(); }
NATIVE(0xB48FC7, step_go_without_a_word, RTS, 0)
{
    TextLines = 0;
    stop_text();
    DmaAndHdma = 0x0E01;
    TextSides = 1;
    walk_out();
}
NATIVE(0xB48FDD, step_say_goodbye, RTS, 0) { say_any(6); walk_out(); }
NATIVE(0xB48FE9, step_ask, RTS, 0) { ScreenFlags |= SCREEN_CHOICE; highlight_choice(Choice); ScreenWait = 0; }
NATIVE(0xB48FF9, step_show_choices, RTS, 0)
{
    erase_text();
    show_text(rom16(B4(choice_record())), 0x2000, TALKING);
    TextSides = 0xF904;
    ScreenWait = 0x20;
}
NATIVE(0xB4901A, step_take_answer, RTS, 0)      /* Choice: 0 = none was made, else its number + 1 */
{
    ASSUME(Choice <= 8);
    ScreenFlags &= ~(SCREEN_BIT_0 | SCREEN_BIT_1 | SCREEN_CHOICE);
    DmaAndHdma = 0x1E01;
    if (Choice == 0) { ScreenWait = 1; return; }
    Choice--;
    ScreenStep = rom8(B4(choice_record() + Choice + 5));
    Choice = 0;
}

/* ---- bear 0: the shop ---- */
NATIVE(0xB49113, shop_welcome, RTS, 0)
{
    COINS_ARE_SANE();
    bool before = SHOP_FLAGS & 0x4000;
    SHOP_FLAGS |= 0x4000;
    if (before) say_any(3); else say(0x0A);
    ChoiceTexts = 0;
    TextSides = 0xF904;
    ScreenWait = 0x20;
    show_coins();
}
NATIVE(0xB4914A, shop_second_ware, RTS, 0) { bool bought = SHOP_FLAGS & 8; ChoiceTexts = bought ? 2 : 8; answer(bought ? 0x24 : 0x44); }
NATIVE(0xB49167, shop_first_ware, RTS, 0)  { bool bought = SHOP_FLAGS & 4; ChoiceTexts = bought ? 4 : 6; answer(bought ? 0x18 : 0x34); }
NATIVE(0xB49184, shop_buy_first, RTS, 0)   { if (!can_pay(5)) { too_expensive(); return; } get_thing(4); answer(0x20); }
NATIVE(0xB4919B, shop_buy_second, RTS, 0)
{
    u16 left;
    if (!pay(50, &left)) { too_expensive(); return; }
    W16(0x1D45) = left;
    get_thing(8);
    answer(0x28);
}
NATIVE(0xB491B5, shop_not_first, RTS, 0)   { answer(0x22); }
NATIVE(0xB491BB, shop_not_second, RTS, 0)  { answer(0x2A); }
NATIVE(0xB491C1, shop_buy_hint, RTS, 0)    { if (can_pay(2)) answer(0x3C); else too_expensive(); }
NATIVE(0xB491D2, shop_tell_first, RTS, 0)  { if (!say_next(0x0C, TALKING)) ScreenStep = 0x0F; wait_long(); }
static void tell_second(void)              { if (!say_next(0x0F, TALKING)) ScreenStep = 0x11; wait_long(); }
NATIVE(0xB491E6, shop_buy_second_hint, RTS, 0) { if (can_pay(13)) tell_second(); else too_expensive(); }
NATIVE(0xB491F1, shop_tell_second, RTS, 0) { tell_second(); }
NATIVE(0xB49205, shop_no_hint, RTS, 0)     { answer(0x50); }

/* ---- bear 1: counts something in six places ---- */
static void count_places(void)          /* $B4926C */
{
    BEAR_FLAGS(1) |= 0x4000;
    TalkCount = 0;
    for (u16 i = 0x5F; i < 0x65; i++) if (PLACE_FLAGS(i) & 2) TalkCount++;
}
NATIVE(0xB4926C, count_places, RTS, 0) { count_places(); }
#define ALL_COUNTED (W16(0x0696) & 1)
NATIVE(0xB4920B, bear1_talk, RTS, 0)
{
    if (ALL_COUNTED) { say_and_wait(BEAR_FLAGS(1) & 0x4000 ? 0x1E : 0x1A); return; }
    count_places();
    say_next(3, TALKING);
    wait_long();
}
NATIVE(0xB49233, bear1_goodbye, RTS, 0)
{
    if (ALL_COUNTED) { say_and_go(BEAR_FLAGS(1) & 0x4000 ? 0x20 : 0x1C); return; }
    ASSUME(Speaker >= 0x0878 && Speaker < 0x1480);
    count_places();
    say_next(6, TALKING);
    OBJ_STATE(Speaker + OBJECT_SIZE)++;
    play_sound(0x0663);
    walk_out();
}

/* ---- bear 2 ---- */
NATIVE(0xB4928A, bear2_talk, RTS, 0)
{
    if (BEAR_FLAGS(2) & 0x40) { say_any(6); then_step_1(); return; }
    if (W16(0x0692) & 2) {
        bool before = BEAR_FLAGS(2) & 0x4000;
        BEAR_FLAGS(2) |= 0x4000;
        if (!before) { say_and_wait(0x0A); return; }
    }
    greet();
}
NATIVE(0xB492B7, bear2_wants, RTS, 0) { if (Belongings & 0x40) say_and_wait(0x0C); else at_once_step_1(); }
NATIVE(0xB492C8, bear2_is_given, RTS, 0)
{
    give_thing(0x40);
    make_no_slot(0x0184);
    ScreenFlags |= SCREEN_NO_INPUT;
    BirdsFound++;
    answer(0x14);
}
NATIVE(0xB492E4, bear2_no, RTS, 0)  { answer(0x16); }
NATIVE(0xB492EA, bear2_tell, RTS, 0) { answer_new_choice(0x18); }

/* ---- bear 3 ---- */
#define FLAGS_3  BEAR_FLAGS(3)
#define FLAGS_11 BEAR_FLAGS(11)
NATIVE(0xB492F3, bear3_talk, RTS, 0)
{
    Belongings |= 0x8000;
    if (FLAGS_3 & 0x4000) { say_any(6); then_step_1(); return; }
    if (!(FLAGS_3 & 8)) { greet(); return; }
    if ((Belongings & 0x4000) && !(FLAGS_11 & 0x2000)) return;
    answer(0x18);
}
/* Bug of the original: `bit $4000` and `bit $2000` where #$4000 and #$2000 were meant: it reads places where nothing answers. Such a read gets the byte
 * that was on the bus last, and that is the last byte of the instruction itself, the address's upper byte, for both bytes of the word: $4040 and $2020.
 * Not read through the bus here: the C has no instruction that puts that byte there (seen as a difference in the tours thc, thd, tkn when the
 * comparison began to keep the bus's last byte). */
static u16 nothing_at(u16 address) { return (address >> 8) * 0x0101; }
NATIVE(0xB4932C, bear3_wants, RTS, 0)
{
    if (FLAGS_3 & 8) {
        if (!(Belongings & nothing_at(0x4000)) || (FLAGS_11 & nothing_at(0x2000))) { at_once_step_1(); return; }
        show_coins();
        ChoiceTexts = 2;
    } else if (!(Belongings & 8) || !(FLAGS_3 & 0x80)) at_once_step_1();
}
NATIVE(0xB4935F, bear3_swap, RTS, 0)     { give_thing(8); get_thing(0x80); answer(0x14); }
NATIVE(0xB49371, bear3_no_swap, RTS, 0)  { answer_new_choice(0x16); }
NATIVE(0xB4937A, bear3_offer, RTS, 0)    { show_coins(); say_and_wait(0x22); }
NATIVE(0xB49384, bear3_other_choices, RTS, 0) { ChoiceTexts = 4; }
NATIVE(0xB4938B, bear3_no, RTS, 0)       { answer_new_choice(0x20); }
NATIVE(0xB49394, bear3_buy, RTS, 0)
{
    if (!can_pay(10)) { answer_new_choice(0x2E); return; }
    get_thing(8);
    FLAGS_3 |= 0x4000;
    answer(0x2A);
}
NATIVE(0xB493B7, bear3_do_not_buy, RTS, 0) { answer_new_choice(0x2C); }

/* ---- bear 4 ---- */
NATIVE(0xB493C0, bear4_talk, RTS, 0)     { if (BEAR_FLAGS(4) & 4) { say_any(6); then_step_1(); } else greet(); }
NATIVE(0xB493D7, bear4_wants, RTS, 0)    { if (Belongings & 4) say_and_wait(0x0A); else at_once_step_1(); }
NATIVE(0xB493E8, bear4_is_given, RTS, 0) { give_thing(4); ScreenFlags |= SCREEN_NO_INPUT; BirdsFound++; answer(0x12); }
NATIVE(0xB493FD, bear4_no, RTS, 0)       { answer_new_choice(0x14); }

/* ---- bear 5: something opens as long as $0630 is below 277 (it counts something down, probably) ---- */
NATIVE(0xB49406, bear5_talk, RTS, 0)
{
    if (BEAR_FLAGS(5) & 0x1000) { say_one_of(0x0C, 0); ScreenStep--; walk_out(); }
    else if (W16(0x0630) >= 0x0115) greet();
    else if (say_next(9, 0)) {
        W16(Speaker + 0x6A) = 0x4000;
        ScreenStep--;
        W16(0x0649) &= ~4;
        MapFlags |= 0x1100;
        FrameCount = 0;
        walk_out();
    } else { ScreenStep++; wait_long(); }
}

/* ---- bear 6 ---- */
NATIVE(0xB4945E, bear6_talk, RTS, 0)
{
    if (BEAR_FLAGS(6) & 0x10) { say_any(9); then_step_1(); }
    else if (Belongings & 0x10) { ScreenFlags |= SCREEN_NO_INPUT; say_and_wait(0x0A); }
    else greet();
}
NATIVE(0xB49489, bear6_is_given, RTS, 0) { if (!(Belongings & 0x10)) { at_once_step_1(); return; } play_sound_2(0x62); give_thing(0x10); wait_long(); }
NATIVE(0xB494A4, bear6_gives, RTS, 0)    { get_thing(0x20); say_and_wait(0x0C); }

/* ---- bear 7 ---- */
NATIVE(0xB494B0, bear7_talk, RTS, 0)     { if (BEAR_FLAGS(7) & 0x20) { say_any(6); wait_long(); } else greet(); }
NATIVE(0xB494C7, bear7_wants, RTS, 0)
{
    if (Belongings & 0x20) say_and_wait(0x0E);
    else if (BEAR_FLAGS(7) & 0x20) wait_long();
    else at_once_step_1();
}
NATIVE(0xB494E0, bear7_is_given, RTS, 0) { MapFlags |= 0x4000; if (!(BEAR_FLAGS(7) & 0x20)) give_thing(0x20); answer(0x16); }
NATIVE(0xB494F7, bear7_no, RTS, 0)       { answer_new_choice(0x18); }

/* ---- bear 8 ---- */
NATIVE(0xB49500, bear8_talk, RTS, 0)
{
    if (BEAR_FLAGS(8) & 0x10) { say_and_wait(4); return; }
    say_any(BEAR_FLAGS(6) & 0x10 ? 6 : 3);
    then_step_1();
}
NATIVE(0xB49526, bear8_gives, RTS, 0)    { get_thing(0x10); answer_new_choice(0x0C); }
NATIVE(0xB49535, bear8_no, RTS, 0)       { answer_new_choice(0x0E); }

/* ---- bear 9 ---- */
NATIVE(0xB4953E, bear9_talk, RTS, 0)     { greet(); }
NATIVE(0xB49541, bear9_yes, RTS, 0)      { MapFlags |= 0x0800; BEAR_FLAGS(9) |= 0x0800; answer_new_choice(0x10); }
NATIVE(0xB49553, bear9_no, RTS, 0)       { answer_new_choice(0x12); }

/* ---- bear 10 ---- */
#define FLAGS_10 BEAR_FLAGS(10)
static void carry_kongs(void) { FLAGS_10 |= 0x0800; MapFlags |= 0x0800; }       /* (probably: to the other side) */
NATIVE(0xB4955C, bear10_talk, RTS, 0)    { if (FLAGS_10 & 0x80) greet(); else answer(0x16); }
NATIVE(0xB4956D, bear10_wants, RTS, 0)
{
    if (Belongings & 0x80) return;
    if (FLAGS_10 & 0x4000) { make_coin_counter(); show_coins(); ChoiceTexts = 2; return; }
    if (FLAGS_10 & 0x80) carry_kongs();
    at_once_step_1();
}
NATIVE(0xB4959E, bear10_is_given, RTS, 0)
{
    give_thing(0x80);
    FLAGS_10 |= 0x2000;
    if (!(FLAGS_10 & 0x4000)) { carry_kongs(); answer_new_choice(0x22); return; }
    make_coin_counter();
    show_coins();
    ChoiceTexts = 2;
    ScreenStep = 3;
    answer(0x26);
}
NATIVE(0xB495DC, bear10_no, RTS, 0)      { FLAGS_10 |= 0x4000; answer_new_choice(0x24); }
NATIVE(0xB495EB, bear10_pay, RTS, 0)     { if (!can_pay(2)) { say_then_step_1(0x32); return; } carry_kongs(); answer_new_choice(0x2E); }
NATIVE(0xB4960B, bear10_do_not_pay, RTS, 0) { answer_new_choice(0x30); }

/* ---- bear 11 ---- */
NATIVE(0xB49614, bear11_talk, RTS, 0)
{
    Belongings |= 0x4000;
    if ((FLAGS_11 & 8) && (Belongings & 0x8000)) return;
    if (FLAGS_11 & 0x2000) { say_any(9); then_step_1(); return; }
    bool before = FLAGS_11 & 0x1000;
    FLAGS_11 |= 0x1000;
    if (before) greet(); else wait_long();
}
NATIVE(0xB4964D, bear11_wants, RTS, 0)
{
    if (Belongings & 8) answer(0x0C);
    else if (!(Belongings & 0x8000) || !(FLAGS_11 & 8)) at_once_step_1();
    else if (!(FLAGS_3 & 0x80)) { say_any(9); then_step_1(); }
    else ChoiceTexts = 2;
}
NATIVE(0xB4967A, bear11_is_given, RTS, 0) { give_thing(8); FLAGS_11 |= 0x2000; answer_new_choice(0x14); }
NATIVE(0xB4968F, bear11_thanks, RTS, 0)  { answer_new_choice(0x16); }
NATIVE(0xB49698, bear11_no, RTS, 0)      { answer_new_choice(0x18); }
NATIVE(0xB496A1, bear11_sells, RTS, 0)   { make_coin_counter(); show_coins(); ChoiceTexts = 4; }
NATIVE(0xB496AE, bear11_not_interested, RTS, 0) { answer_new_choice(0x28); }
NATIVE(0xB496B7, bear11_buy, RTS, 0)     { if (!can_pay(10)) { say_then_step_1(0x34); return; } get_thing(8); answer_new_choice(0x30); }
NATIVE(0xB496DD, bear11_do_not_buy, RTS, 0) { answer_new_choice(0x32); }

/* ---- bear 12: opens places for bonus coins (15, 15, 15, 15, 25), and builds five wheels into a machine ---- */
enum { ALL_WHEELS = 0x0500, ALL_BONUS_COINS = 85 };
#define WheelsNow     W16(0x1C71)
NATIVE(0xB496E6, bear12_begin, RTS, 0)
{
    if (BonusCoins == ALL_BONUS_COINS) { say_and_wait(0x18); return; }
    if ((WheelsBrought & 0xFF) == 0) return;
    make_counter(0x0318, W16(0x05D1));
    show_coins();
}
static bool build_wheels_in(void)       /* $B497ED: true = the machine has all five */
{
    if (WheelsNow != Wheels) {
        play_sound(0x0778);
        W16(CoinObject + 0x64) = 0;
        W16(CoinObject + 0x62) = 0x10;
        ScreenFlags |= SCREEN_NO_INPUT;
        u16 wheels = make_hidden(0x0352);
        OBJ_5E(wheels) = WheelsBrought;
        OBJ_STATE(wheels) = 2;
        Wheels = WheelsNow;
        WheelsBrought = 0;
    }
    return WheelsNow == ALL_WHEELS;
}
NATIVE(0xB497ED, build_wheels_in, RTS, Z) { COINS_ARE_SANE(); cpu.z = build_wheels_in(); }
static void start_machine(void) { MapFlags2 |= 0x0080; OpenPlaces = 6; then_step_1(); }                 /* $B497DE */
NATIVE(0xB49709, bear12_wheels, RTS, 0)
{
    if (WheelsBrought == ALL_WHEELS) { ScreenStep = 1; Choice = 0; say_and_wait(0x36); return; }
    u16 found = WheelsBrought & 0xFF, there = WheelsBrought >> 8;
    if (found == 0) {
        if (OpenPlaces != 4) return;
        bool before = BEAR_FLAGS(12) & 0x4000;
        BEAR_FLAGS(12) |= 0x4000;
        if (!before) say_and_wait(8);
        return;
    }
    Tmp1C = found;
    if (found == 5) {
        ScreenFlags |= SCREEN_NO_INPUT;
        WheelsNow = ALL_WHEELS;
        if (!say_next(0x0F, TALKING)) { ScreenStep++; wait_long(); return; }
        build_wheels_in();
        play_sound(0x0665);
        erase_text();
        show_text(0x32, 0x2000, 0);
        start_machine();
        return;
    }
    WheelsNow = (u16)((found + there) << 8);
    if (there == 0) {
        bool over = say_next(6, TALKING);
        if (!over && TalkCount == 4) build_wheels_in();
        if (over) ScreenStep = 6; else ScreenStep++;
        wait_long();
    } else if (found == 1) { ScreenStep = 0x0B; say_and_wait(0x24); }
    else {
        if (say_next(0x0C, TALKING)) ScreenStep = 0x0B; else ScreenStep++;
        wait_long();
    }
}
NATIVE(0xB498F9, bear12_go_on, RTS, 0)
{
    COINS_ARE_SANE();
    ScreenFlags |= SCREEN_NO_INPUT;
    if (!build_wheels_in()) { ScreenStep = 6; return; }
    bool over = say_next(9, TALKING);
    if (!over && TalkCount == 2) play_sound(0x0665);
    if (over) start_machine(); else { ScreenStep = 0x0B; wait_long(); }
}
NATIVE(0xB4982C, bear12_ask, RTS, 0)
{
    if (OpenPlaces == 5) { say_then_step_1(0x34); return; }
    StartLevel = 0x0F;
    make_counter(0x02A0, BonusCoins);
    show_coins();
    ScreenFlags &= ~SCREEN_NO_INPUT;
    ChoiceTexts = 0;
}
static void choose_explosions(u16 n)    /* $B498CE: the first n free bits of $0602 */
{
    W16(0x3A) = n;
    W16(0x051F) = 0;
    Tmp1A = 1;
    for (;;) {
        while (W16(0x0602) & Tmp1A) Tmp1A <<= 1;
        W16(0x051F) |= Tmp1A;
        if (--W16(0x3A) == 0) break;
        Tmp1A <<= 1;
    }
    MapFlags |= 0x0200;
    ScreenFlags |= SCREEN_NO_INPUT;
}
NATIVE(0xB498CE, choose_explosions, RTS, 0) { ASSUME(cpu.a != 0 && cpu.a <= 5 && (W16(0x0602) & 0xFF00) == 0); choose_explosions(cpu.a); }
NATIVE(0xB49856, bear12_open, RTS, 0)
{
    enum { PRICES = 0xB498B9 /* negative, one for each place; the last one can never be paid */ };
    ASSUME(OpenPlaces <= 6);
    W16(0x1C89) = OpenPlaces == 4 ? 25 : 15;
    if (BonusCoins < W16(0x1C89)) { say_then_step_1(0x16); return; }
    Tmp1A = BonusCoins;
    Tmp1C = 0;
    for (u16 i = OpenPlaces; ; i++) {
        u8 left = rom8(PRICES + i) + W8(0x1A);
        if (left & 0x80) break;
        W8(0x1A) = left;
        W8(0x1C)++;
    }
    W16(CoinObject + 0x64) = Tmp1A;
    OpenPlaces += Tmp1C;
    W16(0x062E) |= Tmp1C;
    u16 n = Tmp1C;
    choose_explosions(n);
    Tmp1A = Tmp1C + '0';
    set_digit(0x10, Tmp1A);
    answer(0x10);
}
NATIVE(0xB498BF, bear12_no, RTS, 0) { say_any(3); Choice = 0; then_step_1(); }
