/* The end of a level and a gate, $BBC82E-$BBCCA4: the pole with the flag (type $124), its flag (type $2A0), the mixing of two palettes that colours the
 * flag, and the gate that puts the Kongs behind the scenery (type $148). docs/items.md */
#include "items.h"

#define Tmp3A           W16(0x003A)
#define Tmp3E           W16(0x003E)
#define Tmp40           W16(0x0040)

/* ---- type $124: the pole. Its step is the upper byte of OBJ_STATE ---- */
#define FLAG_HEIGHT(o)  OBJ_ANIM_SCRIPT(o)  /* +46: how far below the top the flag is; the pole has no animation */
#define FLAG(o)         OBJ_5C(o)           /* the flag's object; of the flag: the pole */
#define WITH_PRIZE(o)   OBJ_5E(o)           /* of the pole: not 0 = something comes out when it is reached. Of the flag: how far it is up */
#define POLE_WAIT(o)    OBJ_60(o)
#define HOME_X(o)       OBJ_2C(o)
#define HOME_Y(o)       OBJ_32(o)
#define RaceRecord      W16(0x062F)         /* the best time of level $32: three bytes like the clock */
#define RaceRecordHigh  W16(0x0630)
#define GoalFlags       W16(0x044A)         /* $8000: the pole has been reached */
enum { LEVEL_DONE = 0x0002, LEVEL_DONE_AGAIN = 0x0040 /* (probably) */, RACE_LEVEL = 0x32 };

/* $BBC982: the pole is drawn as a rope of pieces (DRAW_ROPES_16) whose numbers follow the flag's height, and the flag is put beside it */
static void place_flag(void)
{
    u16 o = this_object();
    OBJ_58(o) = (u16)((0x82 + (FLAG_HEIGHT(o) & 3)) << 8) | 0x81;
    OBJ_68(o) = (u16)((0x22 + ((FLAG_HEIGHT(o) & 4) >> 1)) << 8) | 0x07;
    u8 rest = 0x77 - (u8)FLAG_HEIGHT(o);
    W8(0x1A) = rest;
    W8(o + 0x6B) = rest + 8;
    W8(o + 0x6C) = rest >> 4;
    W8(o + 0x62) = rest & 8 ? 0 : 8;
    u16 flag = FLAG(o);
    if (flag == 0) return;
    ASSUME(is_object(flag));
    OBJ_Y(flag) = FLAG_HEIGHT(o) - 0x5B + OBJ_Y(o);
    OBJ_X(flag) = OBJ_X(o) + (OBJ_ATTR(o) & ATTR_FLIP_X ? -8 : 8);
}
NATIVE(0xBBC982, place_flag, RTS, X) { place_flag(); cpu.x = CurObject; }

/* the level's record as the original reads it: `lda $0632,x` through the data bank. With a level number that is none (invented: $E9xx)
 * the address is no longer memory but the bank's ROM, or a place where nothing answers (invented: $2Bxx): there the bus still holds the
 * operand's high byte, $06, and the level counts as done */
static u16 record_read(u16 level) { u16 at = 0x0632 + level; return at < 0x1FFF ? W16(at) : word_after(0x06, (u32)cpu.db << 16 | at); }

/* $BBC9E4: the pole's program moves its home; the pole itself stays where it is drawn */
static void move_home(void)
{
    u16 o = this_object();
    OBJ_X_BEFORE(o) = OBJ_X(o); OBJ_Y_BEFORE(o) = OBJ_Y(o);
    OBJ_X(o) = HOME_X(o); OBJ_Y(o) = HOME_Y(o);
    move_by_program();
    o = CurObject;
    u16 x = OBJ_X(o), y = OBJ_Y(o);
    OBJ_X(o) = HOME_X(o); HOME_X(o) = x;
    OBJ_Y(o) = HOME_Y(o); HOME_Y(o) = y;
}

/* $BBC897: the Kong has touched the pole. In level $32 the clock is compared with the best time. */
static void pole_reached(u16 o)
{
    if (StartLevel == RACE_LEVEL) {
        bool better = RaceRecordHigh != TimeHigh ? RaceRecordHigh > TimeHigh : RaceRecord >= TimeLow;
        if (better) {
            if (TimeHigh < 0x0115) spawn_hidden(0x035E);
            RaceRecord = TimeLow;
            RaceRecordHigh = TimeHigh;
        }
        RaceState = 3;
    }
    play_tune(4);
    play_sound_at_once(0x074D);
    if (WITH_PRIZE(o) != 0) {
        spawn(record_read(StartLevel) & LEVEL_DONE ? 0x0080 : 0x007E);
        play_sound_at_once(0x0518);
        play_sound_at_once(0x0217);
        play_sound_at_once(0x0119);
    }
    SUBSTATE_WORD(o)++;
    GoalFlags |= 0x8000;
    place_flag();
}

/* $BBC82E */
static void flagpole(u16 o)
{
    switch (SUBSTATE(o)) {
    case 0: {
        OBJ_X_BEFORE(o) = HOME_X(o) = OBJ_X(o);
        OBJ_Y_BEFORE(o) = HOME_Y(o) = OBJ_Y(o);
        OBJ_VISIBLE(o) = 0x8000 | DRAW_ROPES_16;
        place_flag();
        u16 record = record_read(StartLevel);
        if (!spawn(!(record & LEVEL_DONE) ? 0x0032 : !(record & LEVEL_DONE_AGAIN) ? 0x0034 : 0x0036)) return;
        FLAG(NewObject) = o;
        FLAG(o) = NewObject;
        SUBSTATE_WORD(o)++;
        return;
    }
    case 1: {
        u16 touched = OBJ_MESSAGE(o) & 0x0040;
        OBJ_MESSAGE(o) = 0;
        if (touched) { pole_reached(o); return; }
        bool handed = hand_box_to_kong(3);
        place_flag();
        if (handed) return;
        if (leave_if_away()) { u16 flag = FLAG(CurObject); ASSUME(flag < 0x1F00); FLAG(flag) = 0; }       /* the flag goes by itself then */
        return;
    }
    case 2: {                                   /* the flag goes up */
        u16 flag = FLAG(o);
        ASSUME(flag < 0x1F00);
        WITH_PRIZE(flag) = FLAG_HEIGHT(o) >> 1;
        if (--FLAG_HEIGHT(o) == 0) { SUBSTATE_WORD(o)++; WITH_PRIZE(flag) = 1; }
        place_flag();
        return;
    }
    case 3:
        if (minus(--POLE_WAIT(o))) {
            SUBSTATE_WORD(o)++;
            FreezeFlags = 0x001F;
            cpu.a = 0x001F; cpu.x = cpu.y = o;          /* what the original has in the registers there: the Kongs' routine goes on with them */
            leave_the_level();
            LeaveReason = 0;
        }
        /* fall through */
    case 4:
        move_home();
        place_flag();
        return;
    default: ASSUME(!"the pole has steps 0-4");
    }
}
NATIVE(0xBBC82E, flagpole, OBJ, 0) { flagpole(entered_object()); }

/* ---- mixing colours ---- */

/* $BBCB7A: (a * Amount + b * (32 - Amount)) / 32 for one part of a colour, by the console's multiplier */
static u16 mix_part(u16 a, u16 b)
{
    reg8(0x4202, a & 0x1F); reg8(0x4203, Tmp3E);
    Tmp3A = (a & 0x1F) * (Tmp3E & 0xFF);
    reg8(0x4202, Tmp40); reg8(0x4203, b & 0x1F);
    u16 sum = (u16)(Tmp3A + (Tmp40 & 0xFF) * (b & 0x1F)) >> 5;
    return sum < 0x1F ? sum : 0x1F;
}
/* $BBCB43: the colours in $22 and $24 are mixed into one */
#define ColorA  W16(0x0022)
#define ColorB  W16(0x0024)
#define Mixed   W16(0x0026)
static u16 mix_color(void)
{
    Mixed = mix_part(ColorA, ColorB);
    Mixed |= mix_part(ColorA >> 5, ColorB >> 5) << 5;
    W16(0x27) |= mix_part(W16(0x23) >> 2, W16(0x25) >> 2) << 2;
    return Mixed;
}
static void set_amount(u16 amount) { Tmp3E = amount; Tmp40 = 0x20 - amount; }
static void store_far(u32 pointer, u16 value)
{
    ASSUME((pointer >> 16 == 0x7E || pointer >> 16 == 0x7F) && (pointer & 0xFFFF) != 0xFFFF);       /* the callers mix into memory */
    W16(pointer & 0x1FFFF) = value;
}
static u32 pointer_1a(void) { return (u32)W8(0x1C) << 16 | Tmp1A; }
#define Source       W16(0x0042)        /* 24 bits */
#define SourceBank   W16(0x0044)
#define Source2      W16(0x0046)
#define Source2Bank  W16(0x0048)
enum { MIXED_PALETTE = 0x2F80 /* $7E2F80: 15 colours */, PALETTE_QUEUE = 0x06FC /* 4 bytes each: address, bank, first colour */ };

/* the 15 colours (or `last` / 2 + 1 of them) of two palettes of a list in bank $FD are mixed into $7E2F80 */
static void mix_palettes(u32 list, u16 amount, u16 first, u16 second, u16 shift, u16 last)
{
    set_amount(amount);
    Source2 = rom16(list + (u16)(first * 2)) + shift;
    Source = rom16(list + (u16)(second * 2));
    SourceBank = 0x00FD;
    Source2Bank = 0x00FD;
    Tmp1A = MIXED_PALETTE;
    Tmp1C = 0x007E;
    ASSUME(!(last & 0x8000));
    for (int y = last; y >= 0; y -= 2) {
        ColorA = mem16(0xFD0000 + Source + y);
        ColorB = mem16(0xFD0000 + Source2 + y);
        W16(MIXED_PALETTE + y) = mix_color();
    }
}
/* $BBCA6F: ... and sent as the palette of the object being run. `amount` 0-32: how much of the second one */
static void mix_own_palette(u16 amount, u16 first, u16 second)
{
    u16 o = this_object();
    mix_palettes(0xFD3201, amount, first, second, Source2, 0x1C);
    ASSUME(PaletteAdded < 0x10);
    W16(PALETTE_QUEUE + PaletteAdded * 4) = MIXED_PALETTE;
    W16(PALETTE_QUEUE + 2 + PaletteAdded * 4) = (u16)(((W16(o + 0x1F) & 0x000E) << 3) + 0x81) << 8 | 0x7E;
    PaletteAdded = (PaletteAdded + 1) & 0x000F;
}
NATIVE(0xBBCA6F, mix_own_palette, RTL, Y) { mix_own_palette(cpu.a, cpu.x, cpu.y); cpu.y = CurObject; }
/* $BBCAE0 ($BBC821): the same from the list $FD54E9, not sent; Tmp1E = 2 * (colours - 1) */
static void mix_palettes_of_map(u16 amount, u16 first, u16 second) { mix_palettes(0xFD54E9, amount, first, second, 0, Tmp1E); }
NATIVE(0xBBCAE0, mix_palettes_of_map, RTL, Y) { u16 last = Tmp1E; mix_palettes_of_map(cpu.a, cpu.x, cpu.y); cpu.y = last & 1 ? 0xFFFF : 0xFFFE; }
/* $BBCB24 ($BBC80F): the colours at [Source] up to offset `last` are mixed with one colour and stored at [$1A] */
static void mix_with_color(u16 amount, u16 color, u16 last)
{
    ColorA = color;
    set_amount(amount & 0x3F);
    ASSUME(!(last & 0x8000));
    /* the colours are read from the ROM or from memory, never from the registers between them: the callers ($80870E, $808737, $B2DF25) point at palettes */
    ASSUME(Source + last < 0xFFFF && (((W8(0x44) == 0x7E || W8(0x44) == 0x7F) && Source >= 0x2000) || W8(0x44) >= 0xC0 || (W8(0x44) >= 0x80 && Source >= 0x8000)));
    ASSUME(pointer_1a() >= 0x7E2000 && pointer_1a() + last < 0x7FFFFF);              /* they store at $7E2F80 and $7E3140 */
    /* below $7E2000 lie the scratch words that the mixing itself writes */
    for (int y = last; y >= 0; y -= 2) {
        ColorB = mem16(((u32)W8(0x44) << 16 | Source) + y);
        store_far(pointer_1a() + y, mix_color());
    }
}
NATIVE(0xBBCB24, mix_with_color, RTL, Y) { u16 last = cpu.y; mix_with_color(cpu.a, cpu.x, last); cpu.y = last & 1 ? 0xFFFF : 0xFFFE; }

/* ---- type $2A0: the flag ---- */
#define FLAG_UP(o)      OBJ_5E(o)           /* set by the pole: 0-32 */
#define FLAG_SHOWN(o)   OBJ_60(o)
#define COLORS_1(o)     OBJ_62(o)           /* palette while Kong 1 is in front, */
#define COLORS_2(o)     OBJ_64(o)           /* ... Kong 2 */

/* $BBCA33: the flag's colours go from its own palette to palette $2B as it rises. The second player has other colours ($1E further) */
static void color_flag(u16 o, u16 up)
{
    FLAG_SHOWN(o) = up;
    u16 first = KongInFront != 0 ? COLORS_2(o) : COLORS_1(o);
    Source2 = 0;
    if (TwoPlayerMode == 2 ? PlayersTurn != 0 : (ModeFlags & 0x0040) != 0) Source2 = 0x1E;
    mix_own_palette(FLAG_SHOWN(o), first, 0x2B);
}
/* $BBCA0D. State 0 does not exist (the table's entry is 0); the spawn script begins with 1 */
static void flag(u16 o, u16 state)
{
    ASSUME(state == 1 || state == 2);
    if (state == 1 && FLAG_UP(o) != FLAG_SHOWN(o)) color_flag(o, FLAG_UP(o));
    if (FLAG(o) != 0) animate(); else remove_object();
}
NATIVE(0xBBCA0D, goal_flag, OBJ, 0) { flag(entered_object(), entered_state()); }

/* ---- type $148: a gate: between its two sides the Kongs and the animal are drawn behind the scenery, and the active Kong is led through ---- */
#define GATE_NEAR(o)    OBJ_5C(o)           /* x of the side where the priority begins, */
#define GATE_FAR(o)     OBJ_5E(o)           /* ... of the place where the Kong is taken over, */
#define GATE_GOAL(o)    OBJ_60(o)           /* ... and where it is led to. In the script: distances from the gate, towards where it looks */
#define GATE_TOP(o)     OBJ_62(o)           /* in the script: two bytes, how far up and down it reaches */
#define GATE_BOTTOM(o)  OBJ_64(o)

/* is v between a and b (one below, one not)? The original keeps the first answer in the top bit of $1A */
static bool between(u16 v, u16 a, u16 b)
{
    Tmp1A = Tmp1A >> 1 | (v >= a) << 15;
    return (v >= a) != (v >= b);
}
static void behind_scenery(u16 object) { OBJ_ATTR(object) = (OBJ_ATTR(object) & ~ATTR_PRIORITY) | 0x2000; }
/* $BBCC6B */
static bool in_gate(u16 o, u16 who)
{
    ASSUME(who < 0x1F00);
    if (between(OBJ_X(who), GATE_NEAR(o), OBJ_X(o)) && between(OBJ_Y(who), GATE_TOP(o), GATE_BOTTOM(o))) { behind_scenery(who); return true; }
    OBJ_ATTR(who) |= ATTR_PRIORITY;
    return false;
}
/* $BBCBFC */
static u16 gate_side(u16 o, u16 distance) { return (OBJ_ATTR(o) & ATTR_FLIP_X ? distance : negate(distance)) + OBJ_X(o); }

/* $BBCBB2 */
static void gate(u16 o, u16 state)
{
    ASSUME(state < 2);
    if (state == 1) return;
    switch (SUBSTATE(o)) {
    case 0:
        SUBSTATE_WORD(o)++;
        GATE_NEAR(o) = gate_side(o, GATE_NEAR(o));
        GATE_FAR(o) = gate_side(o, GATE_FAR(o));
        GATE_GOAL(o) = gate_side(o, GATE_GOAL(o));
        GATE_BOTTOM(o) = W8(o + 0x63) + OBJ_Y(o);
        GATE_TOP(o) = OBJ_Y(o) - W8(o + 0x62);
        break;
    case 1:
        if (Mount != 0) in_gate(o, Mount);
        in_gate(o, OtherKong);
        if (!in_gate(o, ActiveKong) || !between(OBJ_X(ActiveKong), GATE_FAR(o), OBJ_X(o))) break;
        behind_scenery(OtherKong);
        if (Mount != 0) behind_scenery(Mount);
        if (!ask_kong(0x001D)) return;
        RequestArg(0) = OBJ_4C(o);
        RequestArg(1) = GATE_GOAL(o);
        RequestArg(2) = OBJ_Y(o);
        SUBSTATE_WORD(o)++;
        return;
    case 2: return;
    default: ASSUME(!"the gate has steps 0-2");
    }
    leave_if_away();
}
NATIVE(0xBBCBB2, priority_gate, OBJ, 0) { gate(entered_object(), entered_state()); }
