/* The status display: signs that lie over the level: lives, bananas, letters, the clock, a gauge. $BBADD4-$BBB425. docs/world.md
 * A sprite in the buffer: x, y (bytes), a word as in OAM; two bits of each in the 32 bytes at $0400 (the highest bit of x, and large). */
#include "world.h"
#include "kernel.h"

#define BananasShown     W16(0x18CB)    /* decimal digits (BCD) */
#define BananasTaken     W16(0x18CD)    /* what BananasShown is on its way to */
#define BananaSignTime   W16(0x18CF)    /* frames; bit 15: always */
#define BananasKept      W16(0x05D3)
#define LivesShown       W16(0x18D1)
#define LivesLost        W8(0x18D3)
#define LivesAdded       W16(0x18D4)    /* the animation has still to add them (probably: the names could be the other way round) */
#define LifeSignTime     W16(0x18D5)
#define LifeSignPlace    W16(0x18DB)    /* how far it has come down, 1/16 pixel */
#define Lives            W16(0x05D5)
#define LettersObject    W16(0x18DD)
#define CounterObject    W16(0x18DF)    /* +5C place, +5E number, two digits in two bytes */
#define PairObject       W16(0x18E1)    /* shown together with the object in its +5C */
#define ClockObject      W16(0x18E3)
#define ClockTime        W16(0x18E5)    /* how long the time to beat is shown; bit 15: always */
#define GaugeLevel       W16(0x18E9)
#define GaugeRefill      W16(0x18EB)
#define GaugeBubbles     W16(0x18ED)
#define SignAttributes   W16(0x003E)    /* priority and palette of the numbers */
#define LifeAttributes   W16(0x0040)
enum { TILE_DIGITS = 0x01CC /* upper halves; the lower ones 10 further on */ };
#define SPRITE_AT(y)     W16(y)
#define SPRITE_LOOK(y)   W16((y) + 2)

/* begin_sprites() starts each frame at the buffer's beginning; the signs and what is drawn before them do not come near this limit */
static u16 sprite_place(void) { ASSUME(OamPos >= OAM_BUFFER && OamPos < 0x0800); return OamPos; }

static u16 swapped(u16 v) { return v << 8 | v >> 8; }

/* $BBB3D0: a large sprite at the place `y` of the buffer; $BBB3FB: one whose x is negative */
static void set_high_bits(u32 masks, u16 y) { W16(0x0400 + (y >> 4 & 0x1F)) |= rom16(masks + (y & 0x0C)); }
static void mark_large(u16 y) { set_high_bits(0xBBB3EB, y); }
void mark_left_of_screen(u16 y) { set_high_bits(0xBBB416, y); }
NATIVE(0xBBB3D0, mark_large, RTS, Y) { mark_large(cpu.y); }
NATIVE(0xBBB3FB, mark_left_of_screen, RTS, Y) { mark_left_of_screen(cpu.y); }

/* $BBB285: a digit, 8 x 16, at x and the height in $1B; the x of the next one */
static u16 draw_digit(u16 digit, u16 x)
{
    u16 y = sprite_place();
    SPRITE_LOOK(y) = (digit + TILE_DIGITS) | SignAttributes;
    SPRITE_LOOK(y + 4) = SPRITE_LOOK(y) + 10;
    SPRITE_AT(y) = x | Tmp1A;
    SPRITE_AT(y + 4) = SPRITE_AT(y) + 0x0800;
    OamPos = y + 8;
    return x + 8;
}
NATIVE(0xBBB285, draw_digit, RTS, X) { ASSUME(cpu.a < 0x0100); cpu.x = draw_digit(cpu.a, cpu.x); }

/* ---- $BBAE1F: a gauge at the right side ---- */
static void draw_gauge_bubble(u16 height, u16 *y)
{
    if (height >= GaugeLevel) { OamPos = *y; return; }
    SPRITE_AT(*y) = 0xBCEC - (height >> 1 & 0xFF00);
    SPRITE_LOOK(*y) = 0x01C4 | SignAttributes;
    *y += 4;
}
static void draw_gauge(void)
{
    if (GaugeLevel == 0) return;
    if (GaugeRefill != 0) {                                 /* two steps in a frame */
        u16 step = 0x0100;
        if (--GaugeRefill != 0) { step *= 2; GaugeRefill--; }
        u32 level = GaugeLevel + step;
        GaugeLevel = level > 0xFFFF ? 0xFFFF : level;
    }
    u16 y = sprite_place();
    u32 total = swapped(GaugeRefill) + GaugeLevel;
    u16 rest = total - 1;
    bool blinks = total <= 0xFFFF && rest != 0 && rest < 0x3000;
    if (!blinks || !(FrameCount & (rest >= 0x1800 ? 0x10 : 8))) {
        SPRITE_AT(y) = 0xBAE8 - (GaugeLevel >> 1 & 0xFF00);
        SPRITE_AT(y + 4) = SPRITE_AT(y) + 8;
        SPRITE_LOOK(y) = 0x01C9 | SignAttributes;
        SPRITE_LOOK(y + 4) = SPRITE_LOOK(y) ^ 0x4000;
        y += 8;
    }
    SPRITE_AT(y) = 0x35E8; SPRITE_AT(y + 4) = 0x35F0;       /* the upper end */
    SPRITE_LOOK(y) = 0x01C5 | SignAttributes; SPRITE_LOOK(y + 4) = SPRITE_LOOK(y) + 1;
    SPRITE_AT(y + 8) = 0xC0E8; SPRITE_AT(y + 12) = 0xC0F0;
    SPRITE_LOOK(y + 8) = 0x01C7 | SignAttributes; SPRITE_LOOK(y + 12) = SPRITE_LOOK(y + 8) + 1;
    y += 16;
    if ((FrameCount & 7) == 0) GaugeBubbles += 0x0800;
    else for (int i = 0; i < 4; i++) draw_gauge_bubble(GaugeBubbles - i * 0x4000, &y);
    OamPos = y;
}
NATIVE(0xBBAE1F, draw_gauge, RTS, 0) { draw_gauge(); }

/* ---- $BBAF26: the clock, and the time to beat above it. Digits from right to left ---- */
enum { TIME = 0x0535, TIME_AT_CHECKPOINT = 0x05C5 };         /* tenths, seconds in two digits, minutes (probably) */
#define ClockX           W16(0x001A)    /* from the object's place; signed byte */
#define ClockY           W16(0x001C)
enum { COLON = 10, WIDE_COLON = 11 };
static u16 clock_tile(u16 y, u16 o, u16 tile)
{
    SPRITE_LOOK(y) = tile | OBJ_ATTR(o);
    SPRITE_AT(y) = (u8)(OBJ_Y(o) - ClockY) << 8 | (u8)(OBJ_X(o) + ClockX);
    ClockX -= 8;
    return y + 4;
}
static u16 clock_digit(u16 y, u16 o, u16 digit) { return clock_tile(y, o, digit & 15); }
static u16 clock_colon(u16 y, u16 o, u16 tile)  { y = clock_tile(y, o, tile); ClockX += 3; return y; }
static void draw_time(u16 o, u16 last_digit, u16 time)      /* time: address of three bytes */
{
    u16 y = sprite_place();
    ClockX = ClockY = 0;
    y = clock_digit(y, o, last_digit);
    y = clock_digit(y, o, W8(time));
    y = clock_colon(y, o, COLON);
    y = clock_digit(y, o, W8(time + 1));
    y = clock_digit(y, o, W8(time + 1) >> 4);
    y = clock_colon(y, o, COLON);
    y = clock_digit(y, o, W8(time + 2));
    OamPos = y;
}
/* $BBAF98, $BBAFA8: 1:15 or 0:35 */
static void set_time_to_beat(u16 minutes, u16 tens, u16 seconds) { W16(0x24) = seconds; W16(0x26) = tens; W16(0x28) = minutes; }
/* $BBAFC0 */
static void draw_time_to_beat(u16 o)
{
    u16 y = sprite_place();
    ClockX = 0; ClockY = 10;
    y = clock_digit(y, o, 14);
    y = clock_digit(y, o, 13);
    y = clock_colon(y, o, WIDE_COLON);
    y = clock_digit(y, o, W16(0x24));
    y = clock_digit(y, o, W16(0x26));
    y = clock_colon(y, o, COLON);
    y = clock_digit(y, o, W16(0x28));
    OamPos = y;
}
static void blink_time_to_beat(u16 o) { if (!(FrameCount & 8)) draw_time_to_beat(o); }
static void draw_clock(void)
{
    u16 o = other_object(ClockObject);
    if (o == 0) return;
    if (ClockTime & 0x8000) { set_time_to_beat(1, 1, 5); draw_time_to_beat(o); }
    else if (ClockTime != 0) {
        ClockTime--;
        if (W16(0x0533) == 1) {                             /* from the checkpoint: the time that it was reached at stands still */
            set_time_to_beat(0, 3, 5);
            blink_time_to_beat(o);
            draw_time(o, 0, TIME_AT_CHECKPOINT);
            return;
        }
        set_time_to_beat(1, 1, 5);
        blink_time_to_beat(o);
    }
    draw_time(o, OBJ_64(o), TIME);
}
NATIVE(0xBBAF26, draw_clock, RTS, 0) { draw_clock(); }

/* ---- $BBB069: while the Kong is an animal of type $234, in levels with LevelFlags2 & 20: what it has in store (probably) ---- */
static void draw_store(void)
{
    if (W16(0x007E) != 0x0234 || !(LevelFlags2 & 0x0020)) return;
    u16 attributes = W16(0x3A) = (OBJ_ATTR(other_object(ActiveKong)) & ATTR_PALETTE) | 0x3000, y = sprite_place();
    ASSUME(W16(0x1891) < 8);                                /* pictures of the table */
    u32 row = 0xBBB0F1 + W16(0x1891) * 8;
    SPRITE_LOOK(y) = rom16(row) | attributes;
    for (int i = 1; i < 4; i++) SPRITE_LOOK(y + 4 * i) = SPRITE_LOOK(y + 4 * i - 4) + rom16(row + 2 * i);
    for (int i = 0; i < 3; i++) SPRITE_LOOK(y + 16 + 4 * i) = (0x01C9 | attributes) + i;
    static const u16 places[7] = { 0xCAD4, 0xCADC, 0xCAE4, 0xCAEC, 0xC6C8, 0xCEC7, 0xCEC9 };
    for (int i = 0; i < 7; i++) SPRITE_AT(y + 4 * i) = places[i];
    OamPos = y + 4 * 7;
}
NATIVE(0xBBB069, draw_store, RTS, 0) { draw_store(); }

/* ---- $BBB155: two objects that are drawn over all others ---- */
static void draw_pair(void)
{
    u16 o = other_object(PairObject);
    if (o == 0) return;
    draw_sprite_at(o, OBJ_X(o), OBJ_Y(o));
    o = OBJ_5C(PairObject);
    ASSUME(is_object(o));
    draw_sprite_at(o, OBJ_X(o), OBJ_Y(o));
}
NATIVE(0xBBB155, draw_pair, RTS, 0) { draw_pair(); }

/* ---- $BBB16C: lives ---- */
enum { NOT_AN_OBJECT = 0x080A /* the block before the first object is used to draw the sign's picture */ };
static void draw_life_picture(u16 x16, u16 y16, u16 attributes)
{
    OBJ_ATTR(NOT_AN_OBJECT) = attributes | 0x01C0;
    OBJ_FRAME_SHOWN(NOT_AN_OBJECT) = W16(0x18D9);
    OBJ_FRAME(NOT_AN_OBJECT) = W16(0x18D7);
    OBJ_VISIBLE(NOT_AN_OBJECT) = 0;
    draw_sprite_at(NOT_AN_OBJECT, x16, y16);
    W16(0x18D9) = OBJ_FRAME_SENT(NOT_AN_OBJECT);
}
NATIVE(0xBBB261, draw_life_picture, RTS, 0) { draw_life_picture(cpu.x, cpu.y, cpu.a); }

static void play_sound(u16 sound)     { cpu.a = sound; original(0xB28012, RTL); }
static void play_life_lost(void)
{
    cpu.a = 0x0716; original(0xB28027, RTL);
    u16 silent = W16(0x044A);                               /* this sound also comes when the demo has none */
    W16(0x044A) = 0;
    cpu.a = 0x0716; original(0xB28018, RTL);
    W16(0x044A) = silent;
}
static void draw_life_number(void)
{
    u16 lives = LivesShown;
    if (lives & 0x8000) return;
    if (lives > 99) lives = 99;
    reg16(0x4204, lives);
    reg8(0x4206, 10);
    ASSUME(LifeSignPlace < 0x1000);                         /* the sign goes to 180 */
    Tmp1A = ((LifeSignPlace << 4) + 0xF000) & 0xFF00;
    u16 tens = regr8(0x4214); tens |= regr8(0x4215) << 8;
    u16 x = tens != 0 ? draw_digit(tens, 0xDF) : 0xE4;
    u16 ones = regr8(0x4216); ones |= regr8(0x4217) << 8;
    draw_digit(ones, x);
}
static void draw_lives(void)
{
    if (LifeSignTime == 0) return;
    if (LifeSignTime == 1) {                                /* goes up again */
        if (LifeSignPlace >= 0x30) LifeSignPlace -= 0x30;
        else LifeSignPlace = LifeSignTime = 0;
    } else if (LifeSignPlace < 0x0180) LifeSignPlace += 0x30;
    else LifeSignTime--;
    W16(0x18D7) = rom16(0xB9B73D);
    draw_life_picture(0x1D40, LifeSignPlace + 0x1000, LifeAttributes);
    if ((FrameCount & 15) == 0) {                           /* one step of counting */
        u16 lost = Tmp1A = LivesLost, added = Tmp1C = LivesAdded & 0xFF, wanted = added - lost + Lives;
        if (wanted > LivesShown) {
            LivesShown++;
            LifeSignTime = 60;
            play_sound(0x0715);
        } else if (added != 0) {
            draw_life_number();
            if (LifeSignTime >= 90) return;
            LivesAdded--;
            LivesShown--;
            play_life_lost();
            LifeSignPlace = 0;
            LifeSignTime = 90;
            return;
        }
    }
    draw_life_number();
}
NATIVE(0xBBB16C, draw_lives, RTS, 0) { draw_lives(); }

/* ---- $BBB2B1: bananas ---- */
/* the processor's sum of decimal digits, also of digits that are none */
static u16 add_decimal(u16 a, u16 b, int carry)
{
    u32 sum = 0;
    for (int shift = 0; shift < 16; shift += 4) {
        int digit = (a >> shift & 15) + (b >> shift & 15) + carry;
        carry = digit > 9;
        if (carry) digit += 6;
        sum |= (digit & 15) << shift;
    }
    return sum;
}
static u16 minus_100(u16 a) { return add_decimal(a, 0x9900, 0); }
static void count_bananas(void)
{
    if (!(BananaSignTime & 0x8000)) BananaSignTime = 60;
    if (BananasTaken < BananasShown) {                      /* some are taken away: slowly */
        if ((FrameCount & 3) == 0) BananasShown = add_decimal(BananasShown, 0x9999, 0);
    } else if (BananasShown >= 0x99) {                      /* a hundred: a life */
        BananasKept = minus_100(BananasKept);
        BananasTaken = minus_100(BananasTaken);
        BananasShown = 0;
        cpu.a = 1; original(0xB88081, RTL);
    } else BananasShown = add_decimal(BananasShown, 1, 0);
}
static void draw_banana_counter(void)
{
    if (BananasTaken != BananasShown) count_bananas();
    else if (BananaSignTime == 0) return;
    BananaSignTime--;
    u16 y = sprite_place();
    SPRITE_AT(y) = 0x0808;
    SPRITE_LOOK(y) = ((FrameCount & 0x1C) / 2 + W16(0x18F7)) | 0x3000;
    mark_large(y);
    OamPos = y + 4;
    u16 x = 0x18;
    Tmp1A = 0x0800;
    if (BananasShown & 0x0F00) x = draw_digit(BananasShown >> 8 & 15, x);
    if (BananasShown & 0x0FF0) x = draw_digit(BananasShown >> 4 & 15, x);
    draw_digit(BananasShown & 15, x);
}
NATIVE(0xBBB2B1, draw_banana_counter, RTS, 0) { draw_banana_counter(); }

/* ---- $BBB35E: the four letters that were found; places in +5C to +62 of the object, 0 = not yet ---- */
static void draw_letters(void)
{
    u16 o = other_object(LettersObject);
    if (o == 0 || (OBJ_ATTR(o) & 0x8000)) return;
    Tmp1A = OBJ_ATTR(o);
    for (int i = 0; i < 4; i++, Tmp1A += 2) {
        u16 place = W16(o + 0x5C + 2 * i);
        if (place == 0) continue;
        u16 y = sprite_place();
        W8(y) = place - 8;
        W8(y + 1) = (place >> 8) - 0x10;
        SPRITE_LOOK(y) = Tmp1A;
        mark_large(y);
        OamPos = cpu.y = y + 4;             /* Y is the place behind the last letter; as it was if there is none */
    }
}
NATIVE(0xBBB35E, draw_letters, RTS, Y) { draw_letters(); }

/* ---- $BBB3A0: a number of one or two digits ---- */
static void draw_counter(void)
{
    u16 o = other_object(CounterObject);
    if (o == 0) return;
    u16 x = OBJ_5C(o) & 0xFF, number = OBJ_5E(o);
    Tmp1A = OBJ_5C(o) & 0xFF00;
    if (number >= 0x0100) { x = draw_digit(number >> 8, x); draw_digit(number & 0xFF, x); }
    else draw_digit(number, x + 4);
}
NATIVE(0xBBB3A0, draw_counter, RTS, 0) { draw_counter(); }

/* $BBADD9; $BBADD4 for the map's screens with another palette. The letters and numbers change places every 16 frames, so that when there are too many sprites in a line not always
 * the same ones are missing (probably). */
void draw_status(u16 palette)
{
    cpu.a = palette; original(0xBB95C4, RTL);               /* only asks where the palette is: the number of its users is put back */
    W16(0x074C + cpu.x)--;
    LifeAttributes = (cpu.a & ATTR_PALETTE) | 0x3000;
    SignAttributes = (W16(0x00B6) & ATTR_PALETTE) | 0x3000;
    draw_lives();
    draw_banana_counter();
    draw_store();
    draw_gauge();
    draw_clock();
    if (FrameCount & 0x10) { draw_counter(); draw_pair(); } else { draw_pair(); draw_counter(); }
    draw_letters();
}
NATIVE(0xBBADD9, draw_status, RTL, 0) { draw_status(1); }
NATIVE(0xBBADD4, draw_status_of_map, RTL, 0) { draw_status(3); }
