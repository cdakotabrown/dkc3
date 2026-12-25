/* What the Kongs collect, $BBCCEB-$BBD6CF: the letters, bananas, the balloon of lives, the things that are counted at the top of the screen, and the bananas of
 * a bonus room. docs/items.md
 * A thing that is taken becomes a picture on the screen (OBJ_VISIBLE = $8000: x and y are places on the screen) and flies to a point there. */
#include "items.h"

/* ---- the flight to a point of the screen ---- */
#define FLY_X(o)       OBJ_XSPEED(o)        /* +2A: where it flies to, 1/256 pixel on the screen */
#define FLY_Y(o)       OBJ_YSPEED(o)        /* +2E */

/* $BBD650 ($BBC806; $BBD64E takes the object being run): point = x in the low byte, y in the high one. The object's place becomes its place on the screen. */
void fly_to_screen_point(u16 object, u16 point)
{
    ASSUME(is_object(object));              /* the callers ($B8ED46 and the items) hand over a block */
    FLY_Y(object) = point & 0xFF00;
    FLY_X(object) = point << 8;
    OBJ_VISIBLE(object) = 0x8000 | DRAW_ON_SCREEN;
    u16 x = OBJ_X(object) - CameraX, y = OBJ_Y(object) - CameraY;
    OBJ_X(object) = OBJ_X(object) < CameraX ? 0 : x >= 0x100 ? 0xFF : x;
    OBJ_Y(object) = OBJ_Y(object) < CameraY ? 0 : y >= 0x100 ? 0xFF : y;
}
/* Y stays as it was: collect() ($BBD48A) goes on reading its table with it */
NATIVE(0xBBD650, fly_to_screen_point, RTL, X | Y) { fly_to_screen_point(cpu.x, cpu.a); }
NATIVE(0xBBD64E, fly_to_screen_point_this, RTL, X | Y) { fly_to_screen_point(this_object(), cpu.a); cpu.x = CurObject; }

/* $BBD6AD: an eighth of the way, at least half a pixel; the last pixel at once */
static u16 flight_step(u16 to, u16 from, int *there)
{
    u16 way = to - from;
    if (way == 0) { ++*there; return 0; }
    u16 length = to >= from ? way : negate(way);
    if (length >= 0x100) { length >>= 3; if (length < 0x80) length = 0x80; }
    return to >= from ? length : negate(length);
}
/* $BBD68C ($BBC809): one step of the object being run; how many of x and y are there */
static int flight_steps(void)
{
    u16 o = this_object();
    int there = 0;
    OBJ_X_FINE(o) += flight_step(FLY_X(o), OBJ_X_FINE(o), &there);
    OBJ_Y_FINE(o) += flight_step(FLY_Y(o), OBJ_Y_FINE(o), &there);
    return there;
}
bool approach_screen_point(void) { return flight_steps() == 2; }       /* true = it is there */
NATIVE(0xBBD68C, approach_screen_point, RTL, X | Y | N | Z) { cpu.y = 1 - flight_steps(); set_nz(cpu.y); cpu.x = CurObject; }

/* ---- what is counted at the top of the screen ---- */
enum { COLLECT_TABLE = 0xBBD4B7 /* 16 bytes for each */, COLLECT_KINDS = 6 };
enum { CT_ROUTINE = 0, CT_COUNTER = 2 /* its address */, CT_AMOUNT = 4, CT_MOST = 6, CT_NUMBER_AT = 8 /* where the number stands: x, y */, CT_FLY_TO = 10,
       CT_STAY = 12 /* frames */, CT_SOUND = 14 };
enum { COUNT_BEAR_COIN, COUNT_DK_COIN, COUNT_BONUS_COIN, COUNT_3 /* at most 13 */, COUNT_4 /* at most 5 */, COUNT_BONUS_COIN_AGAIN };
#define NUMBER_AT(o)    OBJ_5C(o)           /* place of the number: x in the low byte, y in the high one; it comes down from above the screen */
#define DIGITS(o)       OBJ_5E(o)           /* the number shown: units in the low byte, tens in the high one */
#define TO_COUNT(o)     OBJ_60(o)           /* how much the number still has to grow */
#define NUMBER_GOAL(o)  OBJ_62(o)
#define STAY(o)         OBJ_64(o)
#define COUNT_SOUND(o)  OBJ_66(o)
#define SOUND_BEFORE(o) OBJ_68(o)
#define COUNTER(o)      OBJ_6A(o)           /* address of what it counts */
#define Tmp3A           W16(0x003A)
#define RoomKind        W16(0x04EA)         /* which prize the bonus room has (probably): 2, less, more */
#define Count4Taken     W16(0x0603)

/* $BBD42A ($BBC800): the object being run has been taken and is worth something of the kind `what`. It is counted, becomes the thing that flies to the top and
 * shows the number there ($BBD578). The original leaves its own bank in DBR. */
void collect(u16 what)
{
    ASSUME(what < COLLECT_KINDS);
    u16 o = this_object();
    Tmp1A = rom16(COLLECT_TABLE + what * 16 + CT_ROUTINE);
    /* $BBD517-$BBD577: what each kind does first */
    OBJ_STATE(o) = 0;
    switch (what) {
    case COUNT_DK_COIN: ASSUME(StartLevel < 0x100); /* the records are a byte for each level */ LevelRecord(StartLevel) |= 0x0020; break;
    case COUNT_BONUS_COIN: case COUNT_BONUS_COIN_AGAIN:
        ASSUME(StartLevel < 0x100);
        LevelRecord(StartLevel) |= RoomKind == 2 ? 0x0008 : RoomKind < 2 ? 0x0004 : 0x0010;
        GameFlags2 |= ActiveKong == OtherObject ? 0x0002 : 0x0006;
        if (ModeFlags & 0x0008) what = COUNT_BONUS_COIN_AGAIN;         /* the routine changes the number that its caller has put on the stack: this kind adds 0 */
        break;
    case COUNT_4: Count4Taken++; break;
    }
    u32 kind = COLLECT_TABLE + what * 16;
    u16 counter = rom16(kind + CT_COUNTER);
    ASSUME(counter < 0x1F00);
    u16 before = W16(counter);
    reg16(0x4204, before);
    Tmp3A = before;
    u16 now = before + rom16(kind + CT_AMOUNT);
    if (now >= rom16(kind + CT_MOST)) now = rom16(kind + CT_MOST);
    W16(counter) = now;
    reg8(0x4206, 10);
    TO_COUNT(o) = W16(counter) - Tmp3A;
    DIGITS(o) = (u16)((before / 10) << 8) | before % 10;
    COUNTER(o) = counter;
    NUMBER_GOAL(o) = rom16(kind + CT_NUMBER_AT);
    NUMBER_AT(o) = (NUMBER_GOAL(o) & 0x00FF) | 0xE800;
    fly_to_screen_point(o, rom16(kind + CT_FLY_TO));
    STAY(o) = rom16(kind + CT_STAY);
    u16 sound = rom16(kind + CT_SOUND);
    if (sound != 0) { COUNT_SOUND(o) = sound; SOUND_BEFORE(o) = 0; play_sound(sound); }
    OBJ_ROUTINE(o) = 0xD577; OBJ_ROUTINE_BANK(o) = 0xBBBB;
    OBJ_ATTR(o) |= ATTR_PRIORITY;
    OBJ_ORDER(o) = 0xFF;
    cpu.db = 0xBB;
}
NATIVE(0xBBD42A, collect_counted, RTL, X) { collect(cpu.a); cpu.x = CurObject; }

/* $BBD578: the thing that was taken. State 0: it flies, and the number comes down; 1: the number counts up, every 8 frames; 2: both stay and then leave upwards.
 * Only one shows its number (CounterObject); another one of the same kind hands its amount to it and goes, one of another kind waits for its turn. */
static void counted_thing_state(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (CounterObject == 0) { CounterObject = o; OBJ_ORDER(o) = 0xFF; }
        {
            u16 at = NUMBER_AT(o) + 0x200;
            if (!minus(at) && at >= NUMBER_GOAL(o)) at = NUMBER_GOAL(o);
            NUMBER_AT(o) = at;
        }
        animate();
        if (approach_screen_point() && NUMBER_AT(o) == NUMBER_GOAL(o)) OBJ_STATE(o)++;
        return;
    case 1:
        if (o != CounterObject) {
            ASSUME(CounterObject == 0 || is_object(CounterObject));     /* only this routine, type $290 and collect() write it: an object or 0 */
            u16 shown = CounterObject;          /* 0 when the one before has just gone: the original then reads the direct page as if it were an object */
            if (OBJ_STATE(shown) >= 2) { CounterObject = o; OBJ_ORDER(o) = 0xFF; }
            else if (COUNTER(shown) == COUNTER(o)) { TO_COUNT(shown) += TO_COUNT(o); remove_object_one_slot(); return; }
            else { animate(); return; }
        }
        if ((FrameCount & 7) == 0) {
            if (minus(--TO_COUNT(o))) OBJ_STATE(o)++;
            else {
                bool same = COUNT_SOUND(o) == SOUND_BEFORE(o);          /* not the first time: collect() has just played it */
                SOUND_BEFORE(o) = COUNT_SOUND(o);
                if (same) play_sound(COUNT_SOUND(o));
                if (DIGITS(o) == 0x0909) OBJ_STATE(o)++;
                else { bool carry = DIGITS(o) >= 0x0909; DIGITS(o) = decimal_add(DIGITS(o), 0x0091, &carry) & 0x0F0F; }        /* units + 1, the carry into the upper byte */
            }
        }
        animate();
        return;
    case 2:
        if (o == CounterObject) {
            animate();
            if (!minus(--STAY(o))) return;
            OBJ_Y(o) -= 2;
            NUMBER_AT(o) -= 0x200;
            if (!minus(NUMBER_AT(o)) || NUMBER_AT(o) >= 0xF000) return;
            CounterObject = 0;
        }
        remove_object_one_slot();
        return;
    default: ASSUME(!"the counted thing has states 0-2");
    }
}
NATIVE(0xBBD578, counted_thing, OBJ, 0) { counted_thing_state(entered_object(), entered_state()); }

/* ---- types $284, $288, $2A4: things that are counted ---- */
#define WORTH(o)        OBJ_6C(o)           /* the kind for collect() */

/* $BBD24E: type $284 (also the end of type $440, area enemies) */
static void counted_item(void)
{
    u16 o = this_object();
    animate();
    load_own_hit_box();
    if (!kong_takes_it()) { leave_if_away(); return; }
    collect(WORTH(o));
}
NATIVE(0xBBD24E, counted_item, OBJ, 0) { entered_object(); counted_item(); }

/* the Kong that follows takes things only in a state that allows it */
static bool taker_may(void) { u16 kong = OtherObject; if (kong != OtherKong) return true; return kong_state_flags(kong) & 0x0080; }

/* $BBD26A: type $288 (also the end of type $468): it stays where it is, also far away */
static void counted_item_that_stays(void)
{
    u16 o = this_object();
    animate();
    load_own_hit_box();
    if (!kong_takes_it() || !taker_may()) return;
    collect(WORTH(o));
}
NATIVE(0xBBD26A, counted_item_that_stays, OBJ, 0) { entered_object(); counted_item_that_stays(); }

/* $BBD29F: type $2A4: it moves for +5C frames, after that the active Kong can take it */
static void counted_item_that_moves(u16 o, u16 state)
{
    ASSUME(state < 2);
    if (state == 0) { if (minus(--OBJ_5C(o))) OBJ_STATE(o)++; }
    else if (touches_object(ActiveKong)) { collect(WORTH(o)); return; }
    move_by_program();
    animate();
}
NATIVE(0xBBD29F, counted_item_that_moves, OBJ, 0) { counted_item_that_moves(entered_object(), entered_state()); }

/* ---- bananas ---- */
#define BUNCH_LEFT(o)   OBJ_68(o)           /* decimal: how many bananas it is worth, and then how many are still to fly */

static void add_bananas(u16 n) { bool carry = false; Bananas = decimal_add(n, Bananas, &carry); }
static void blink(u16 o) { OBJ_VISIBLE(o) = (OBJ_VISIBLE(o) & HIDDEN) ^ HIDDEN; }

/* $BBD046 ($BBC812): the bunch has been taken: every 4 frames a banana flies off, and it blinks */
static void bunch_gives(void)
{
    u16 o = this_object();
    if ((FrameCount & 3) == 0) {
        banana_from_object(0xF8F8);
        blink(o);
        bool carry = true;
        BUNCH_LEFT(o) = decimal_sub(BUNCH_LEFT(o), 1, &carry);
        if (BUNCH_LEFT(o) == 0) { remove_object_one_slot(); return; }
    }
    animate();
}
NATIVE(0xBBD046, bunch_gives, OBJ, 0) { bunch_gives(); }

/* $BBD015: type $298, a bunch of bananas (also the end of type $43C) */
static void banana_bunch(u16 o, u16 state)
{
    ASSUME(state < 2);
    if (state == 1) { bunch_gives(); return; }
    animate();
    load_own_hit_box();
    if (!kong_takes_it()) { leave_if_away(); return; }
    OBJ_STATE(o) = 1;
    OBJ_VISIBLE(o) = 0;
    add_bananas(BUNCH_LEFT(o));
    show_banana_counter();
}
NATIVE(0xBBD015, banana_bunch, OBJ, 0) { banana_bunch(entered_object(), entered_state()); }

/* state 0 of the single bananas: tiles and palette of the level's bananas */
static void banana_begins(u16 o)
{
    OBJ_ATTR(o) = (OBJ_ATTR(o) & 0xF000) | (BananaAttr & 0x0FFF);
    OBJ_VISIBLE(o) = 0;
    OBJ_STATE(o)++;
    set_animation(OBJ_ANIMATION(o));
}

/* $BBCFC0: type $14C, one banana that is an object */
static void single_banana(u16 o, u16 state)
{
    ASSUME(state < 2);
    if (state == 0) { banana_begins(o); return; }
    animate();
    load_own_hit_box();
    if (!kong_takes_it()) { leave_if_away(); return; }
    add_bananas(1);
    show_banana_counter();
    banana_from_object(0);
    OBJ_ATTR(o) = 0;
    remove_object();
}
NATIVE(0xBBCFC0, single_banana, OBJ, 0) { single_banana(entered_object(), entered_state()); }

/* ---- the bananas of a bonus room: type $154 makes one after the other at places drawn from the bag, type $150 is the banana ---- */
#define BonusSpots      W16(0x1C3F)         /* how many places the room has */
#define BonusSpot       W16(0x1C41)         /* the one drawn last */
#define BAG             0x06AF              /* c/kernel.c: a byte for each number, bit 7 = drawn */
#define MAKER(o)        OBJ_5C(o)           /* of the banana: who made it */
#define BANANA_TIME(o)  OBJ_5E(o)           /* of the banana: frames until it goes */
#define SPOTS(o)        OBJ_5C(o)           /* of the maker: address of the places in bank $FF, x and y for each */
#define BANANAS_LEFT(o) OBJ_5E(o)
#define MAKER_WAIT(o)   OBJ_60(o)
#define ON_SCREEN(o)    OBJ_62(o)           /* of the maker: the places count from the upper edge of the picture */
#define FIRST_TIME(o)   OBJ_64(o)

/* $BBD1AB: the banana tells its maker that it is gone: one less, and the next one after 32 frames */
static u16 tell_maker(u16 o)
{
    u16 maker = MAKER(o);
    ASSUME(maker < 0x1F00);
    OBJ_STATE(maker)++;
    BANANAS_LEFT(maker)--;
    MAKER_WAIT(maker) = 0x20;
    return maker;
}

/* $BBD110: type $150. It blinks when its time runs out: under 48 frames every second frame, then every 4th, every 8th (table $BBD181) */
static void bonus_banana(u16 o, u16 state)
{
    ASSUME(state < 2);
    if (state == 0) { banana_begins(o); return; }
    /* What a Kong carries ($186B) is 0 or an object. With an address in the stack page there (invented: $01EC) and an animation that is
     * none of a banana's (invented: $53, one of a Kong that carries), the animation's routines of bank $B9 write the "carried object",
     * that is return addresses, which the C does not have: 8 differences in replay itemvc, none of them in this routine's own code. */
    ASSUME(W16(0x186B) == 0 || W16(0x186B) >= 0x0200);
    animate();
    if (minus(--BANANA_TIME(o))) {
        u16 maker = tell_maker(o);
        BANANAS_LEFT(maker)++;                  /* nobody took it: it does not count (the original's X is the maker here) */
        ASSUME(BonusSpot < 0x20);
        W16(BAG + BonusSpot) ^= 0x80;           /* its place may be drawn again */
        remove_object();
        return;
    }
    if (BANANA_TIME(o) < 0x30 && (rom16(0xBBD181 + ((BANANA_TIME(o) & 0x30) >> 3)) & FrameCount) == 0) blink(o);
    load_own_hit_box();
    if (!kong_takes(0x08AA)) return;
    banana_from_object(0xF8F8);
    tell_maker(o);
    bool carry = true;
    u16 sum = decimal_add(BananaWorthLess1, Bananas, &carry);        /* + 1: with $9998 one less */
    Bananas = minus(sum) ? 0 : sum;
    remove_object();
}
NATIVE(0xBBD110, bonus_banana, OBJ, 0) { bonus_banana(entered_object(), entered_state()); }

/* $BBD07A: type $154. State 0: the bag gets 32 numbers; 1: makes a banana; 2: waits for it; 3: waits MAKER_WAIT frames */
static void banana_maker(u16 o, u16 state)
{
    switch (state) {
    case 0:
        OBJ_STATE(o) = 3;
        BonusSpots = BANANAS_LEFT(o);
        BagMask = 0x1F;
        refill_bag();
        return;
    case 1:
        if (BANANAS_LEFT(o) == 0) { remove_object(); return; }
        {
            ASSUME(BonusSpots != 0);            /* state 0 has set it from the number of bananas, which is not 0 here: else no number would do */
            bool last;
            u16 spot;
            do spot = draw_from_bag(&last); while (spot >= BonusSpots);
            BonusSpot = spot;
            if (!spawn_hidden(0x0280)) return;
            play_sound(0x071A);
            u16 banana = NewObject;
            MAKER(banana) = o;
            BANANA_TIME(banana) = FIRST_TIME(o);
            OBJ_60(banana) = ON_SCREEN(o);
            u32 place = 0xFF0000 | (u16)(spot * 4 + SPOTS(o));
            OBJ_X(banana) = mem16(place);
            OBJ_Y(banana) = OBJ_60(banana) != 0 ? mem16(place + 2) + CameraY : mem16(place + 2);
            OBJ_STATE(o)++;
        }
        return;
    case 2: return;
    case 3: if (minus(--MAKER_WAIT(o))) OBJ_STATE(o) = 1; return;
    default: ASSUME(!"type $154 has states 0-3");
    }
}
NATIVE(0xBBD07A, banana_maker, OBJ, 0) { banana_maker(entered_object(), entered_state()); }

/* ---- type $29C: the balloon that gives lives ---- */
#define LIVES(o)        OBJ_5C(o)
#define RISE_WAIT(o)    OBJ_6C(o)           /* $8000: it stays; else frames until it moves by its program */

/* $BBD1B9. State 0: any balloon; 1: one that is there only once in a game (bit $10 of FoundLetters); 2: it flies to the lives at the top */
static void life_balloon(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (FreezeFlags & 0x0004) return;
        load_own_hit_box();
        if (kong_takes_it()) break;
        goto floats;
    case 1:
        if (FoundLetters & 0x0010) { remove_object_one_slot(); return; }
        load_own_hit_box();
        if (kong_takes_it()) { FoundLetters |= 0x0010; break; }
    floats:
        animate();
        if (RISE_WAIT(o) == 0x8000) { leave_if_away(); return; }
        if (minus(--RISE_WAIT(o))) { move_by_program(); remove_if_away(); }
        return;
    case 2:
        if (!approach_screen_point()) { animate(); return; }
        take_from_lives_shown(LIVES(o));
        remove_object_one_slot();
        return;
    default: ASSUME(!"type $29C has states 0-2");
    }
    /* taken */
    play_sound(0x0714);
    add_lives_shown(LIVES(o));
    OBJ_STATE(o) = 2;
    fly_to_screen_point(o, 0x28D4);
    animate();
}
NATIVE(0xBBD1B9, life_balloon, OBJ, 0) { life_balloon(entered_object(), entered_state()); }

/* ---- type $294: the four letters ---- */
/* Each letter that is taken flies to its place in the row at the top. It keeps four words, one for each letter (+5C, +5E, +60, +62): the low byte is not 0 when
 * that letter has been found, the high byte is its y in the row. The letter taken last draws the row (LettersObject). */
#define LETTER_BIT(o)   OBJ_66(o)
#define OWN_WORD(o)     W16((u16)((o) + OBJ_64(o)))        /* +64: which of the four words is its own (the offset) */
#define ROW_Y(o)        W8((o) + 0x58)              /* where the row comes down to, */
#define ROW_AWAY_Y(o)   W8((o) + 0x59)              /* ... and goes up to again */
#define LETTERS_FOUND(o) OBJ_MOVEMENT(o)            /* +5A: 0 = all four */
#define LETTER_SOUND(o) OBJ_68(o)
#define LETTER_TIME(o)  OBJ_6C(o)
#define Tmp3E           W16(0x003E)
#define Tmp40           W16(0x0040)

/* $BBCF73: the four fields of one letter while they fly to the lives: its word, x and y in 1/256 pixel, the goal (table $BBCFB0: offsets in the object) */
static void letter_fields(u16 letter)
{
    ASSUME(letter < 4);
    for (int i = 0; i < 4; i++) W16(0x1A + i * 2) = rom8(0xBBCFB0 + letter * 4 + i) + CurObject;
}
#define FLYING_WORD W16(Tmp1A)
#define FLYING_X    W16(Tmp1C)
#define FLYING_Y    W16(Tmp1E)
#define FLYING_GOAL W16(Tmp20)

/* $BBCF8E: a sixteenth of the way, at least `least`; the last pixel at once */
static u16 letter_step(u16 to, u16 from, u16 least, int *there)
{
    u16 way = to - from;
    if (way == 0) { ++*there; return 0; }
    u16 length = to >= from ? way : negate(way);
    if (length >= 0x100) { length >>= 4; if (length < least) length = least; }
    return to >= from ? length : negate(length);
}
/* $BBCF16 with the carry set: the letter starts from its place in the row */
static void letter_starts(u16 letter, u16 goal)
{
    letter_fields(letter);
    FLYING_X = (FLYING_WORD & 0x00FF) << 8;
    FLYING_Y = FLYING_WORD & 0xFF00;
    FLYING_GOAL = goal;
}
/* $BBCF16 with the carry clear: one step; true = it is there. A letter that was not found stays (and is "not there") */
static bool letter_flies(u16 letter)
{
    letter_fields(letter);
    if (FLYING_WORD == 0) return false;
    int there = 0;
    Tmp3E = 0x200;
    FLYING_X += letter_step((u16)(FLYING_GOAL << 8), FLYING_X, 0x200, &there);
    FLYING_WORD = FLYING_X >> 8;
    Tmp3E = 0x40;
    FLYING_Y += letter_step(FLYING_GOAL & 0xFF00, FLYING_Y, 0x40, &there);
    FLYING_WORD |= FLYING_Y & 0xFF00;
    return there == 2;
}
NATIVE(0xBBCF16, letter_to_lives, RTS, N)
{
    ASSUME(is_object(CurObject) && cpu.a < 4);
    if (cpu.c) { letter_starts(cpu.a, cpu.y); cpu.n = 0; }
    else cpu.n = letter_flies(cpu.a);
}

/* the letters of the row go one step (2 pixels) towards y; how many are still on their way */
static u16 move_row(u16 o, u8 y, int step)
{
    u16 moving = 0;
    for (int i = 0; i < 4; i++) {
        u16 word = o + 0x5C + i * 2;
        if (W8(word) != 0 && W8(word + 1) != y) { W8(word + 1) += step; moving++; }
    }
    return moving;
}

/* $BBCCEB: (also the end of type $438) */
static void letter(u16 o, u16 state)
{
    switch (state) {
    case 0:                                     /* in the level */
        if (LETTER_BIT(o) & FoundLetters) { remove_object_one_slot(); return; }
        animate();
        load_own_hit_box();
        if (!kong_takes_it()) { leave_if_away(); return; }
        OBJ_ATTR(o) |= ATTR_PRIORITY;
        ASSUME((u16)(o + OBJ_64(o)) < 0x1F00);
        fly_to_screen_point(o, (OWN_WORD(o) & 0x00FF) | ROW_Y(o) << 8);
        OBJ_STATE(o)++;
        FoundLetters |= LETTER_BIT(o);
        LETTERS_FOUND(o) = (FoundLetters + 1) & 0x000F;
        if (LETTERS_FOUND(o) == 0) add_lives_shown(1);
        play_sound(LETTER_SOUND(o));
        for (int i = 0; i < 4; i++) if (!(FoundLetters >> i & 1)) W16(o + 0x5C + i * 2) = 0;
        return;
    case 1:                                     /* flies; its animation moves it on (probably) */
        animate();
        approach_screen_point();
        return;
    case 2:                                     /* the pictures of the row are sent */
        approach_screen_point();
        Tmp1A = 0x2D40; Tmp1C = 0x00FC; W16(0x1D) = 0x0008;
        if (!queue_tiles_for_sprites(OBJ_ATTR(o) & 0x01E0)) return;
        Tmp1A = 0x2E40; Tmp1C = 0x00FC; W16(0x1D) = 0x0008;
        if (!queue_tiles_for_sprites((OBJ_ATTR(o) & 0x01E0) | 0x0010)) { UploadQueueUsed -= 8; return; }       /* the first half is taken back */
        LettersObject = o;
        OBJ_VISIBLE(o) = HIDDEN;
        OBJ_STATE(o)++;
        /* fall through */
    case 3: {                                   /* the row comes down, the letter joins it */
        Tmp40 = W16(o + 0x58);
        Tmp3E = move_row(o, ROW_Y(o), 2);
        if (!approach_screen_point()) Tmp3E++;
        ASSUME((u16)(o + OBJ_64(o)) < 0x1F00);
        OWN_WORD(o) = (OBJ_Y(o) & 0xFF) << 8 | (OBJ_X(o) & 0xFF);
        if (Tmp3E != 0) return;
        OBJ_STATE(o)++;
        if (LETTERS_FOUND(o) != 0) return;
        OBJ_STATE(o)++;                         /* all four */
        LETTER_TIME(o) = 0;
        for (int i = 3; i >= 0; i--) letter_starts(i, 0x20E8);
        return;
    }
    case 4:                                     /* the row goes up again */
        if (!minus(--LETTER_TIME(o))) return;
        Tmp40 = W16(o + 0x59);
        Tmp3E = move_row(o, ROW_AWAY_Y(o), -2);
        if (Tmp3E != 0) return;
        if (CurObject == LettersObject) LettersObject = 0;
        remove_object_one_slot();
        return;
    case 5: {                                   /* all four: the row blinks, then one letter after the other flies to the lives */
        LivesTime = 0x78;
        u16 time = ++LETTER_TIME(o);
        if (time < 0x2F) { OBJ_ATTR(o) = time & 0x0008 ? OBJ_ATTR(o) & 0x7FFF : OBJ_ATTR(o) | 0x8000; return; }
        static const u8 starts[4] = { 0x2F, 0x4B, 0x67, 0x83 };
        for (int i = 3; i >= 0; i--) {
            if (time < starts[i]) continue;
            if (time == starts[i]) play_sound(0x0710 + i);
            if (letter_flies(i)) {
                if (i == 3) OBJ_STATE(o)++;
                FLYING_WORD = 0;
                return;
            }
        }
        return;
    }
    case 6:
        remove_object_one_slot();
        take_from_lives_shown(1);
        if (CurObject == LettersObject) LettersObject = 0;
        return;
    default: ASSUME(!"a letter has states 0-6");
    }
}
NATIVE(0xBBCCEB, kong_letter, OBJ, 0) { letter(entered_object(), entered_state()); }

/* ---- type $28C: the prize of a bonus room, and what leaves a room ---- */
#define LEAVES_ROOM(o)  OBJ_5C(o)           /* not 0: taking it only ends the room */

/* $BBD2CB. States 0 and 3 make a puff and go on as 1 and 4. 1: a Kong takes it; 4: something thrown takes it (message $40); 2: taken */
static void room_prize(u16 o, u16 state)
{
    ASSUME(state < 5);
    if (state == 0 || state == 3) {
        if (!spawn(0x0014)) return;
        OBJ_STATE(o)++;
        state = OBJ_STATE(o) & 0xFF;
        ASSUME(state == 1 || state == 4);
    }
    animate();
    if (state == 2) return;
    load_own_hit_box();
    if (state == 1) {
        if (!kong_takes_it() || !taker_may()) return;
        LeaveX = OBJ_X(o);
        LeaveY = OBJ_Y(o);
        if (LEAVES_ROOM(o) == 0) { collect(WORTH(o)); return; }
        GameFlags2 |= ActiveKong == OtherObject ? 0x0002 : 0x0006;
        OBJ_STATE(o)++;
    } else {
        if (!strike(0x0040, cpu.y)) return;
        if (LEAVES_ROOM(o) == 0) { collect(WORTH(o)); return; }
        GameFlags2 |= 0x0002;
        OBJ_STATE(o) = 2;
    }
}
NATIVE(0xBBD2CB, room_prize, OBJ, 0) { room_prize(entered_object(), entered_state()); }

/* ---- type $290: a number at the top that follows a counter ---- */
#define SHOWN_COUNTER(o) OBJ_60(o)          /* its address */
#define SHOWN_GOAL(o)    OBJ_64(o)          /* what the counter is to become */
#define SHOWN_STAY(o)    OBJ_62(o)

/* $BBD381. State 0: the digits; 1: comes down to the y in +14; 2: the counter goes to its goal by one, each time through state 0; 3: leaves upwards */
static void shown_number(u16 o, u16 state)
{
    switch (state) {
    case 0: {
        ASSUME(SHOWN_COUNTER(o) < 0x1F00);
        u16 value = W16(SHOWN_COUNTER(o));
        reg16(0x4204, value);
        reg8(0x4206, 10);
        CounterObject = o;
        W8(o + 0x38)++;                     /* the original counts the state as a byte here: the step above it (+39) stays */
        DIGITS(o) = (u16)((value / 10) << 8) | value % 10;
        return;
    }
    case 1:
        if (minus(OBJ_Y(o) + 1 - OBJ_Y_FRACTION(o))) { OBJ_Y(o)++; W8(o + 0x5D)++; }
        else OBJ_STATE(o)++;
        break;
    case 2: {
        if (SHOWN_STAY(o) != 0 && --SHOWN_STAY(o) == 0) OBJ_STATE(o)++;
        ASSUME(SHOWN_COUNTER(o) < 0x1F00);
        u16 counter = SHOWN_COUNTER(o);
        if (SHOWN_GOAL(o) == W16(counter)) break;
        if (SHOWN_GOAL(o) >= W16(counter)) W16(counter)++; else W16(counter)--;
        OBJ_STATE(o) = 0;
        play_sound(0x071A);
        break;
    }
    case 3:
        if (o != CounterObject) return;
        animate();
        if (!minus(--SHOWN_STAY(o))) return;
        OBJ_Y(o) -= 2;
        NUMBER_AT(o) -= 0x200;
        if (!minus(NUMBER_AT(o)) || NUMBER_AT(o) >= 0xE800) return;
        CounterObject = 0;
        return;
    default: ASSUME(!"type $290 has states 0-3");
    }
    animate();
}
NATIVE(0xBBD381, shown_number, OBJ, 0) { shown_number(entered_object(), entered_state()); }
