/* A swarm that sits on places of a picture and flies up now and then ($B68D2C-$B6923E): type 0D4 makes it, type 1FC is one of them. No level's list holds them;
 * the level's own code makes them (probably birds or insects of a scene, see docs/enemies.md).
 * The places: $B6F48A = how many, then three bytes for each at $B6F48C: x, y, flips. $1B6B... one bit for each: taken.
 * One of them: +5C frames, +5E its place, +60, +62 where it flies to, +64 frames until it changes its mind, +66 X speed of the frame before, +68, +6A what is added to
 * the speeds, +6C its attributes without the flips. */
#include "enemies.h"

#define PLACE_TAKEN(byte) W16(0x1B6B + (byte))
#define SwarmFlying  W16(0x1B6F)         /* how many fly */
#define SwarmCount   W16(0x1B71)         /* how many there are */
#define SwarmLeft    W16(0x1B73)         /* the area they keep to while they fly */
#define SwarmRight   W16(0x1B75)
#define SwarmTop     W16(0x1B77)
#define SwarmBottom  W16(0x1B79)
#define SwarmAsked   W16(0x05CD)         /* how many the scene wants */
#define PLACE_COUNT  b6w(0xF48A)
#define PLACE_X(n)     b6b(0xF48C + (n) * 3)
#define PLACE_Y(n)     b6b(0xF48D + (n) * 3)
#define PLACE_FLIPS(n) b6b(0xF48E + (n) * 3)

/* $B68D2C: type 028 */
NATIVE(0xB68D2C, leaves_at_once, OBJ, 0) { entered_object(); remove_if_away(); }

/* ---- numbers by chance ----
 * `carry`: the flag that the original happens to have there gets into the number (random_below); so each caller says what it is. The additions behind it clear it. */
static u16 one_way_or_the_other(void) { return random_below(2, 0) == 0 ? Tmp1A : negate(Tmp1A); }           /* sets the carry flag */
static u16 swarm_x_push(bool carry) { return random_below(0x0D, carry) + 0x2B; }                            /* $B691CC */
static u16 swarm_push(bool carry)   { return random_below(0x10, carry) + 0x20; }                            /* $B691D8, $B6920B */
static u16 swarm_x_push_any(bool carry) { Tmp1A = swarm_x_push(carry); return one_way_or_the_other(); }     /* $B691E4 */
static u16 swarm_small_push(bool carry) { return random_below(5, carry) + 5; }                              /* $B691FF */
static u16 swarm_y_push_any(bool carry) { Tmp1A = swarm_small_push(carry); return one_way_or_the_other(); } /* $B69217 */
static u16 swarm_new_mind(u16 o, bool carry) { return OBJ_64(o) = random_below(0x14, carry) + 0x28; }       /* $B691BE */
static void swarm_sits_a_while(u16 o, bool carry) { OBJ_5C(o) = random_below(0xF0, carry) + 0x3C; }         /* $B68DD2 */
NATIVE(0xB691CC, swarm_x_push, RTS, A | X | C)     { cpu.a = swarm_x_push(cpu.c); cpu.c = 0; }
NATIVE(0xB691D8, swarm_push, RTS, A | X | C)       { cpu.a = swarm_push(cpu.c); cpu.c = 0; }
NATIVE(0xB6920B, swarm_push_2, RTS, A | X)     { cpu.a = swarm_push(cpu.c); }
NATIVE(0xB691E4, swarm_x_push_any, RTS, A | X | C) { cpu.a = swarm_x_push_any(cpu.c); cpu.c = 1; }
NATIVE(0xB691FF, swarm_small_push, RTS, A | X | C) { cpu.a = swarm_small_push(cpu.c); cpu.c = 0; }
NATIVE(0xB69217, swarm_y_push_any, RTS, A | X | C) { cpu.a = swarm_y_push_any(cpu.c); cpu.c = 1; }
NATIVE(0xB691BE, swarm_new_mind, RTS, A | X | C)   { cpu.a = swarm_new_mind(known_object(cpu.x), cpu.c); cpu.c = 0; }
NATIVE(0xB68DD2, swarm_sits_a_while, RTS, X) { swarm_sits_a_while(known_object(cpu.x), cpu.c); }

/* $B68DE0: their voices, now and then */
static void swarm_sounds(bool carry)
{
    if (SwarmCount == 0) return;
    carry = random_below(0xFF, carry) >= 1;
    if (!carry) { cpu.c = 0; play_sound(0x76B); carry = cpu.c; }    /* what the sound's routine leaves there: it can hand on the flag it gets */
    if (SwarmFlying != 0 && random_below(0xFF, carry) < 4) play_sound(0x569);
}
NATIVE(0xB68DE0, swarm_sounds, RTS, 0) { swarm_sounds(cpu.c); }

/* ---- $B68D33: type 0D4 ---- */
static void swarm_maker(u16 o, u16 state, bool carry)
{
    ASSUME(state <= 1);                                             /* NO_SUCH_STATE */
    if (state == 1) { swarm_sounds(carry); return; }
    SwarmCount = SwarmAsked;
    ASSUME(PLACE_TAKEN(0) == 0 && PLACE_TAKEN(2) == 0);             /* it is made when the scene begins, with everything cleared */
    if (SwarmCount != 0) for (AimX = SwarmCount; AimX != 0; AimX--) {
        carry = !spawn_no_slot(0x88);
        u16 one = NewObject, place, byte, bit;
        OBJ_6C(one) = OBJ_ATTR(o) & 0x3FFF;
        do {
            OBJ_5E(one) = place = random_below(PLACE_COUNT, carry);
            bit = bit_of(place, &byte);
            carry = place >> 2 & 1;                                 /* what bit_of shifts out last */
        } while (PLACE_TAKEN(byte) & bit);
        PLACE_TAKEN(byte) |= bit;
        W8(one + 0x12) = PLACE_X(place);
        W8(one + 0x16) = PLACE_Y(place);
        W8(one + 0x1F) ^= PLACE_FLIPS(place);
        swarm_sits_a_while(one, 0);
        if (OBJ_5C(one) < 0x87) OBJ_5C(one) = 1;                    /* some fly at once */
    }
    OBJ_STATE(o)++;
    SwarmLeft = 0x30; SwarmRight = 0xD0; SwarmTop = 0x38; SwarmBottom = 0x90;
}
NATIVE(0xB68D33, swarm_maker, OBJ, 0)
{
    ASSUME(SwarmAsked < PLACE_COUNT);                               /* else it never finds a free place */
    swarm_maker(entered_object(), entered_state(), cpu.c);
}

/* ---- $B68E11: type 1FC ---- */

/* $B6915B: the pictures $1E0 + n * 5 have their tiles one after another; the table has where each starts */
enum { SWARM_FIRST_PICTURE = 0x1E0, SWARM_TILES = 0x918C, SWARM_PICTURES = 21 };
static void swarm_picture(u16 o)
{
    Tmp1A = OBJ_ATTR(o) & 0xC000;
    u16 number = hw_divide(OBJ_FRAME(o) - SWARM_FIRST_PICTURE, 5, 0);
    ASSUME(number < SWARM_PICTURES);                                /* the table's length; only this type's animations and its spawn script set the picture */
    OBJ_ATTR(o) = (b6b(SWARM_TILES + number) + OBJ_6C(o)) | Tmp1A;
}
NATIVE(0xB6915B, swarm_picture, RTS, 0) { swarm_picture(this_object()); }

/* $B691A1: at most 3 pixels a frame sideways, 1 1/4 up and down. -> the carry flag of the last comparison */
static bool swarm_steers(u16 o)
{
    OBJ_XTARGET(o) = OBJ_XSPEED(o) += OBJ_68(o);
    limit_x_speed(o, 0x300);
    OBJ_YTARGET(o) = OBJ_YSPEED(o) += OBJ_6A(o);
    bool carry = (minus(OBJ_YSPEED(o)) ? negate(0x140) : 0x140) >= OBJ_YSPEED(o);
    limit_y_speed(o, 0x140);
    return carry;
}
NATIVE(0xB691A1, swarm_steers, RTS, X | C) { cpu.c = swarm_steers(known_object(cpu.x)); }

/* $B690B7: up and away, to where it looks */
static void swarm_flies_up(u16 o, bool carry)
{
    swarm_new_mind(o, carry);
    OBJ_XSPEED(o) = OBJ_XTARGET(o) = OBJ_66(o) = looks_left(o) ? -0x80 : 0x80;
    OBJ_68(o) = swarm_x_push_any(0);
    OBJ_6A(o) = swarm_y_push_any(1);
    OBJ_YSPEED(o) = -0x200;
}
NATIVE(0xB690B7, swarm_flies_up, RTS, X | C) { swarm_flies_up(known_object(cpu.x), cpu.c); cpu.c = 1; }

static void swarm_shows(u16 o) { run_animation(); swarm_picture(o); }

/* $B690DD: flies about inside the area */
static void swarm_flies(u16 o)
{
    if (OBJ_X(o) < SwarmLeft && minus(OBJ_68(o)))   { OBJ_68(o) = swarm_x_push(0); swarm_new_mind(o, 0); }
    if (OBJ_X(o) >= SwarmRight && !minus(OBJ_68(o))) { OBJ_68(o) = negate(swarm_x_push(1)); swarm_new_mind(o, 0); }
    if (OBJ_Y(o) < SwarmTop && minus(OBJ_6A(o)))     OBJ_6A(o) = negate(OBJ_6A(o));
    if (OBJ_Y(o) >= SwarmBottom && !minus(OBJ_6A(o))) OBJ_6A(o) = negate(OBJ_6A(o));
    if (--OBJ_64(o) == 0) { OBJ_68(o) = swarm_x_push_any(OBJ_Y(o) >= SwarmBottom); swarm_new_mind(o, 1); }
    bool carry = swarm_steers(o);
    if (minus(OBJ_66(o) ^ OBJ_XSPEED(o))) OBJ_6A(o) = swarm_y_push_any(carry);
    OBJ_66(o) = OBJ_XSPEED(o);
    ASSUME(OBJ_MOVEMENT(o) == 1);                                   /* from the only spawn script of the type; nobody else writes it. Others ($0A) change the data bank, with which the picture's table is read */
    run_movement();
    swarm_shows(o);
}
NATIVE(0xB690DD, swarm_flies, RTS, 0) { swarm_flies(this_object()); }

/* $B68EDA: flies to +60, +62 and sits down there */
static void swarm_goes_to_place(u16 o)
{
    AimX = AimY = 3;
    if (!far_from_point(o, o + 0x60)) {
        OBJ_STATE(o) = 1;
        OBJ_XSPEED(o) = 0;
        OBJ_YSPEED(o) = 0;
        swarm_sits_a_while(o, 0);
        start_animation(0x1C8);
        swarm_shows(o);
        return;
    }
    AimX = AimY = 10;
    bool carry = far_from_point(o, o + 0x60);                       /* asked again with 10; both answers go on at the same place, only the flag stays */
    if (!minus(OBJ_X(o))) carry = OBJ_X(o) >= OBJ_60(o);
    if (minus(OBJ_X(o)) || OBJ_X(o) < OBJ_60(o)) { if (minus(OBJ_68(o))) { OBJ_68(o) = swarm_push(carry); carry = 0; } }
    else if (!minus(OBJ_68(o))) { OBJ_68(o) = negate(swarm_x_push(1)); carry = 0; }
    if (!minus(OBJ_Y(o))) carry = OBJ_Y(o) >= OBJ_62(o);
    if (minus(OBJ_Y(o)) || OBJ_Y(o) < OBJ_62(o)) { if (minus(OBJ_6A(o))) OBJ_6A(o) = swarm_push(carry); }
    else if (!minus(OBJ_6A(o))) OBJ_6A(o) = negate(swarm_push(1));
    swarm_steers(o);
    run_movement_program(1);
    swarm_shows(o);
}

/* the next free place, from a random one on; the bits of the places lie in words, so the search goes over them bit by bit */
static void swarm_looks_for_place(u16 o)
{
    SwarmFlying--;
    u16 place, byte;
    hw_divide(FrameCount, PLACE_COUNT, &place);
    u16 bit = bit_of(place, &byte);
    ASSUME(SwarmCount < PLACE_COUNT);                               /* so one is free; else the original never ends */
    int tries = 0;
    while (PLACE_TAKEN(byte) & bit) {
        ASSUME(tries++ < 64);
        bit <<= 1;
        if (bit == 0) { bit = 1; byte += 2; }
        if (++place >= PLACE_COUNT) { place = 0; bit = 1; byte = 0; }
    }
    Tmp1A = place;
    PLACE_TAKEN(byte) |= bit;
    OBJ_STATE(o)++;
    OBJ_5E(o) = place;
    W8(o + 0x60) = PLACE_X(place);
    W8(o + 0x62) = PLACE_Y(place);
    swarm_goes_to_place(o);
}

static void swarm_area(u16 left, u16 right, u16 top, u16 bottom) { SwarmLeft = left; SwarmRight = right; SwarmTop = top; SwarmBottom = bottom; }
static void swarm_keep_attributes(u16 o) { OBJ_6C(o) = OBJ_ATTR(o) & 0x3FFF; }

static void swarm_one(u16 o, u16 state, bool carry)
{
    switch (state) {
    case 0:
        OBJ_STATE(o)++;
        /* fall through */
    case 1:                                                         /* sits */
        if (OBJ_5C(o) != 0 && --OBJ_5C(o) == 0) {
            if ((SwarmAsked >> 1) + 1 < SwarmFlying) swarm_sits_a_while(o, 0);      /* enough of them fly */
            else {
                u16 byte, bit = bit_of(OBJ_5E(o), &byte);
                PLACE_TAKEN(byte) ^= bit;
                SwarmFlying++;
                swarm_flies_up(o, OBJ_5E(o) >> 2 & 1);
            }
        }
        swarm_shows(o);
        return;
    case 2:                                                         /* flies about ($B6F9DE: its animation brings it here) */
        if (--OBJ_5C(o) != 0) swarm_flies(o);
        else swarm_looks_for_place(o);
        return;
    case 3:
        swarm_goes_to_place(o);
        return;
    case 5:
        swarm_keep_attributes(o);
        OBJ_STATE(o)++;
        /* fall through */
    case 4: case 6:                                                 /* only its animation */
        swarm_shows(o);
        return;
    case 7:
        OBJ_5C(o) = 0;
        swarm_shows(o);
        return;
    case 8:                                                         /* alone: from the right into the picture, about, then out to the left */
        OBJ_STATE(o)++;
        swarm_flies_up(o, carry);
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = -0x100;
        OBJ_YSPEED(o) = 0;
        OBJ_68(o) = -0x10;
        swarm_area(0x50, 0xA0, 0x48, 0x60);
        OBJ_5C(o) = 0xC8;
        SwarmFlying++;
        SwarmCount++;
        carry = 1;                                                  /* since swarm_y_push_any */
        /* fall through */
    case 9:
        if (--OBJ_5C(o) == 0) { OBJ_STATE(o)++; OBJ_60(o) = 0; OBJ_62(o) = 0x70; swarm_goes_to_place(o); return; }
        swarm_sounds(carry);
        swarm_flies(o);
        return;
    case 10:                                                        /* near the left edge it goes straight on */
        if (minus(OBJ_X(o)) || OBJ_X(o) < 10) { carry = run_movement(); swarm_sounds(carry); swarm_shows(o); }
        else { swarm_sounds(1); swarm_goes_to_place(o); }
        return;
    case 11:
        swarm_keep_attributes(o);
        swarm_flies_up(o, carry);
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = -0x100;
        OBJ_YSPEED(o) = 0;
        OBJ_68(o) = -0x10;
        swarm_area(0x50, 0xA0, 0x48, 0x60);
        OBJ_5C(o) = 0x96;
        SwarmFlying++;
        SwarmCount++;
        OBJ_STATE(o) = 9;
        start_animation(0x1C6);
        return;
    case 12:                                                        /* the same from above, and out at the top */
        swarm_keep_attributes(o);
        swarm_flies_up(o, carry);
        OBJ_XSPEED(o) = 0;
        OBJ_XTARGET(o) = 0;
        OBJ_YSPEED(o) = 0x100;
        OBJ_68(o) = 0x10;
        OBJ_6A(o) = 0x20;
        swarm_area(0x60, 0xA0, 0x78, 0x98);
        OBJ_5C(o) = 0x96;
        OBJ_STATE(o)++;
        start_animation(0x1C6);
        return;
    case 13:
        if (--OBJ_5C(o) == 0) {
            OBJ_STATE(o)++;
            OBJ_60(o) = 0x80;
            OBJ_62(o) = 0;
            SwarmFlying++;
            SwarmCount++;
            swarm_goes_to_place(o);
            return;
        }
        swarm_flies(o);
        return;
    case 14:
        if (minus(OBJ_Y(o)) || OBJ_Y(o) < 10) { carry = run_movement(); swarm_sounds(carry); swarm_shows(o); }
        else { swarm_sounds(1); swarm_goes_to_place(o); }
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB68E11, swarm_one, OBJ, 0)
{
    ASSUME(OBJ_5E(entered_object()) < PLACE_COUNT || entered_state() > 2);
    ASSUME(OBJ_MOVEMENT(CurObject) == 1);                           /* see swarm_flies */
    swarm_one(CurObject, entered_state(), cpu.c);
}
