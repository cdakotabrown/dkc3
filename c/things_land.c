/* Things that lie on the map itself: what the Kongs carry, in its row (type $0E0), the places of the birds' stones that are walked along in the right order ($1B8), a thing to pick
 * up ($1BC), sparks ($06C), the clock of a race ($1C0), the ways out of an area with their flags ($198), $36C, the rock that moves ($084), the leap on and off ($088), $074
 * and $070. $B2E07B-$B2E9FF. docs/things.md */
#include "things_map.h"
#include "world.h"

#define Belongings     W16(0x0605)              /* what is carried, a bit for each thing */
#define GivenAway      W16(0x0607)
#define CARRIED(slot)  W16(0x0609 + (slot) * 2) /* the four places of the row */
#define Moving         W16(0x1D35)              /* bits of the things that are to move now (probably) */
#define ButtonsObject  W16(0x18E7)
#define SceneLine      W16(0x15EC)
#define ModeFlags      W16(0x053B)
#define ShakeStep      W16(0x1C8B)
#define FadeWord       W16(0x04EC)              /* high byte not 0: the picture is getting darker or brighter */
#define PlayersTurn    W16(0x04C6)
#define ClockObject    W16(0x18E3)
#define ClockTime      W16(0x18E5)
#define PlaceState(n)  W16(0x0632 + (n))
#define OWN_18(o)      W16((o) + 0x18)
#define OWN_1A(o)      W16((o) + 0x1A)
#define OWN_22(o)      W16((o) + 0x22)          /* the frame that its tiles in VRAM belong to (probably): nothing is sent */
#define OWN_4C(o)      W16((o) + 0x4C)
#define OWN_4E(o)      W16((o) + 0x4E)
#define OWN_50(o)      W16((o) + 0x50)
#define OWN_52(o)      W16((o) + 0x52)
#define FRAMES_HIDDEN  0xFFFF

/* $B2E3F2: is `thing` within `size` pixels of object `o` in both directions? */
static bool near_one_way(u16 at, u16 thing, u16 size)
{
    u16 low = at - size;
    if (low >= thing) return false;
    u32 middle = low + size;                    /* `at`, with a carry if it is smaller than the size: the carry gets into the next sum */
    return (u16)(middle + size + (middle >> 16)) >= thing;
}
bool is_near(u16 o, u16 thing, u16 size)
{
    W16(0x3E) = size;
    return near_one_way(OBJ_X(o), OBJ_X(thing), size) && near_one_way(OBJ_Y(o), OBJ_Y(thing), size);
}
NATIVE(0xB2E3F2, map_is_near, RTS, X | Y | C) { cpu.c = is_near(held(cpu.y), held(cpu.x), cpu.a); }

/* ================ type $0E0: a thing that is carried. +$5C its bit, +$5E number, +$60 the bit that makes it move, +$62, +$64 where it goes to ================ */

/* $B2E3D0: X of a place of the row, from the object in its middle. The table $B2E3E1 has four bytes; a fifth place and more read the code behind it (see below). */
enum { ROW_END = 0x0CFB };                      /* as far as the words behind the row are main memory: where a search may end at all */
static u16 place_in_row(u16 slot) { ASSUME(slot < ROW_END); return signed_byte(b2b(0xE3E1 + slot)) + OBJ_X(held(ButtonsObject)); }
/* $B2E3C6. Bug of the original: neither search stops after the fourth place. With four things in the row the first free "place" is the next word
 * that is 0 in what lies behind the row ($0611...), and its X comes from bytes that are code. Seen in the tour talkb (things_land.c was wrong there until 22:40). */
static u16 first_free_place(void)
{
    u16 slot = 0;
    while (CARRIED(slot) != 0) { slot++; ASSUME(slot < ROW_END); }
    return place_in_row(slot);
}
NATIVE(0xB2E3C6, map_first_free_place, RTS, A) { cpu.a = first_free_place(); }
/* $B2E19E: the new object begins where the thing lies in the row (the same search without an end, for a word that has one of the bits) */
static void begin_in_row(u16 bits)
{
    u16 slot = 0;
    while (!(CARRIED(slot) & bits)) { slot++; ASSUME(slot < ROW_END); }
    OBJ_X(held(NewObject)) = place_in_row(slot);
    OBJ_Y(NewObject) = 0x11;
}

/* $B2E127: gives it to the bear: the thing flies from the row to the shelf */
static void fly_to_shelf(u16 o)
{
    u16 palette = W16(0x2E) = take_palette(0x0C);
    spawn_no_slot(0x270);
    u16 thing = held(NewObject);
    OBJ_X(thing) = OBJ_X(o);
    OBJ_STATE(thing) = 6;
    OBJ_MOVEMENT(thing) = 0x14;
    begin_in_row(OBJ_5C(o));
    u16 bits = OBJ_5C(o), number = 0;
    ASSUME(bits != 0);
    if (bits & 2) number = 1;
    else while (!(bits >> number & 1)) number++;
    Tmp1C = number;
    OBJ_FRAME(thing) += bits & 2 ? 0x2D : number * 5;
    if (bits & 0x28) OBJ_ATTR(thing) = (OBJ_ATTR(thing) & 0xF1FF) | palette;
    OBJ_64(thing) = place_on_shelf(o, number);
    OBJ_62(thing) = Tmp20;
    OBJ_5C(thing) = OBJ_5C(o);
}
/* $B2E1B9: takes it out of the row; those to its right move up */
static void close_row(u16 o, u16 bits)
{
    Tmp1A = 0;
    int slot = 3;
    while (slot >= 0 && !(CARRIED(slot) & bits)) slot--;
    if (slot < 0) return;
    Tmp1A = CARRIED(slot) ^ bits;               /* (nobody reads it) */
    for (; slot < 3; slot++) CARRIED(slot) = CARRIED(slot + 1);
    CARRIED(3) = 0;
    OBJ_5C(o) = 0;
}
static void carried_given(u16 o)                /* state 2 */
{
    u16 moves = OBJ_60(o);
    if (moves != 0) { OBJ_60(o) = 0; Moving |= moves; }
    u16 bits = OBJ_5C(o);
    if (bits == 0) return;
    Belongings &= ~bits;
    if (!(bits & 0xDFFF)) return;
    GivenAway |= bits & 0xDFFF;
    fly_to_shelf(o);
    close_row(o, OBJ_5C(o));
}

/* state 3: a column of eight pictures that are drawn here, 24 pixels one above the other. +$68: a bit for each that is there, +$6A: a bit for each that shines */
static void draw_tiles(u16 at)                  /* $B2E26E: 3 x 3 empty tiles into the tile map at $7F0000 */
{
    for (int row = 0; row < 3; row++, at += 0x40) {
        W16(0x10000 + at) = 0x1C78;
        W16(0x10002 + at) = W16(0x10004 + at) = 0x1C79;
    }
}
/* $B2E2D5: tile and attributes; +$4C, +$4E, +$50, +$52 of the object: the first ones in four palettes */
static u16 column_tile(u16 o, u16 number, bool shines, u16 offset)
{
    u16 palette = W16(0x28) = b2b(0xE319 + (shines ? 8 : 0) + number);
    u16 tile = offset + W16(o + palette + 0x4C);
    if ((tile & 0xFF) != 0x82) return tile;
    if ((OBJ_68(o) & 0x2002) != 0x2002 && !(OBJ_6A(o) & 2)) return tile;
    return (tile & 0xFF00) | 0xA0;
}
static void draw_column(u16 o)
{
    OBJ_FRAME(o) = 0;
    ASSUME(OamPos >= 0x200 && OamPos <= 0x3E0);
    u16 shine = SceneLine = OBJ_6A(o), there = OBJ_68(o), map = 0x2C8, height = 0xA4;
    if (there & 0x2002) there |= 2;
    Tmp20 = W16(0x26) = 0;
    for (u16 i = 0; i < 8; i++, there >>= 1, shine >>= 1, map += 6) {
        bool shines = shine & 1;
        u16 number = i, offset = i * 2;
        if (!shines) {
            if (there & 1) draw_tiles(map);
            else { offset = 0x22; number = 3; }
        }
        u16 x = OBJ_X(o) - height - CameraX, y = OBJ_Y(o) - CameraY;
        u16 at = OamPos;
        W16(at) = (x & 0xFF) | y << 8;
        W16(at + 2) = column_tile(o, number, shines, offset);
        set_sprite_size(at);
        OamPos = at + 4;
        W16(0x32) = i;
        W16(0x30) = i * 2;
        height = (height - 0x18) & 0xFF;
    }
    W16(0x3E) = 8;
    Tmp1A = 16;
    Tmp1C = there;
    Tmp1E = height;
    W16(0x24) = shine;
    W16(0x2A) = map;
}

static void set_order_by_way(u16 o) { OBJ_ORDER(o) = minus(OBJ_YSPEED(o)) ? 0xFD : 0xFF; }                 /* $B2E3B3 */
static void carried_comes_down(u16 o) { u16 y = OBJ_Y(o) + 1; if (!minus(y - 9)) OBJ_STATE(o)++; OBJ_Y(o) = y; }
static void carried_begins(u16 o)
{
    OBJ_5E(o) = swap_bytes(OBJ_5E(o)) & 0xFF;
    OWN_4C(o) = OBJ_ATTR(o);
    OBJ_ATTR(o) &= 0x01FF;
    OWN_4E(o) = (take_palette(4) + OBJ_ATTR(o)) | 0x3000;
    OBJ_FRAME(o) = OWN_22(o) = FRAMES_HIDDEN;
    u16 state = OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));                    /* its real state was in the high byte */
    if (state == 2) {
        OWN_50(o) = (take_palette(0xD0) + OBJ_ATTR(o)) | 0x3000;
        OWN_52(o) = (take_palette(0xD1) + OBJ_ATTR(o)) | 0x3000;
        OBJ_STATE(o)++;
    } else carried_comes_down(o);
}
static void carried_lands_in_row(u16 o)         /* state 5 */
{
    set_order_by_way(o);
    if (!run_movement()) return;
    cpu.a = OBJ_5C(o); original(0xB4801E, RTL); /* area scene: the thing is found: into the row */
    remove_object();
}
static void carried_lands_on_shelf(u16 o)       /* state 6 */
{
    set_order_by_way(o);
    if (!run_movement()) return;
    ASSUME(cpu.x == o);
    u16 list = W16(0xB8);                       /* the variable of the bear who gets it */
    ASSUME(list >= 0x600 && list < 0x700);
    if (list != 0x0611) W16(list) |= OBJ_5C(o);
    OBJ_MOVEMENT(o) = 0;
    if (OBJ_5C(o) & 0xB1) remove_object();
}
NATIVE(0xB2E07B, map_carried, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0: carried_begins(o); break;
    case 1: carried_comes_down(o); break;
    case 2: carried_given(o); break;
    case 3: draw_column(o); break;
    case 4:
        if (!(Moving & OBJ_5C(o))) break;
        Moving &= ~OBJ_5C(o);
        OBJ_STATE(o)++;
        OBJ_MOVEMENT(o) = 0x14;
        OBJ_62(o) = first_free_place();
        break;
    case 5: carried_lands_in_row(o); break;
    case 6: carried_lands_on_shelf(o); break;
    default: ASSUME(!"a state of the table");
    }
}

/* ================ type $1B8: places that have to be walked over one after the other. +$5C index of the next (X, Y each), +$5E the variable that remembers it, +$60 time
 * left, +$62 time for each ================ */
NATIVE(0xB2E41A, map_secret_walk, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2 && OBJ_5E(o) < 0x80);
    if (cpu.x == 0) {
        if (PlaceState(OBJ_5E(o)) & 1) { remove_and_clear(); return; }
        OBJ_STATE(o)++;
    }
    u16 at = OBJ_5C(o), x = own(at);
    if (!minus(x)) {
        OBJ_X(o) = x;
        OBJ_Y(o) = own(at + 2);
        if (is_near(held(ActiveKong), o, 8)) { OBJ_5C(o) += 4; OBJ_60(o) = OBJ_62(o); }
        else if (OBJ_5C(o) != 0 && minus(--OBJ_60(o))) OBJ_5C(o) = 0;       /* too late: from the beginning */
        return;
    }
    u16 place = OBJ_5E(o);
    if (!(PlaceState(place) & 1)) {
        PlaceState(place) |= 1;
        if (place == 0x64) MapFlags |= 0x8010;
        play_sound(0x71C);
    }
    remove_object();
}

/* ================ type $1BC: something that lies there to be picked up: thing $40 ================ */
static void into_row(u16 bits)                  /* $B2E500 */
{
    u16 slot = 0;
    while (slot < 4 && CARRIED(slot) != 0) slot++;
    ASSUME(slot < 4);
    CARRIED(slot) = bits;
}
static void draw_small_thing(u16 o)             /* $B2E50E: one sprite of 8 x 8 */
{
    u16 palette = W16(0x24) = OBJ_ATTR(o) & 0x0E00, position;
    if (!place_on_screen(OBJ_X(o), OBJ_Y(o)) || !sprite_position(0x807C, &position)) return;
    ASSUME(OamPos >= 0x200 && OamPos < 0x400);
    W16(OamPos) = position;
    W16(OamPos + 2) = palette + 0x21E5;
    OamPos += 4;
}
NATIVE(0xB2E493, map_small_thing, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        if ((Belongings & 0x40) || (W16(0x0619) & 0x40) || !(W16(0x0694) & 2) || !(W16(0x061D) & 4)) { remove_and_clear(); return; }
        u16 palette = take_palette(TwoPlayerMode == 2 && PlayersTurn != 0 ? 0xD5 : 0xCF);
        OBJ_STATE(o)++;
        OBJ_ATTR(o) ^= palette & 0x0E00;
        return;
    }
    draw_small_thing(o);
    if (!is_near(o, held(ActiveKong), 8)) return;
    play_sound(0x71A);
    Belongings |= 0x40;
    into_row(0x40);
    remove_and_clear();
}

/* ================ type $06C: a spark: +$5C chooses the column ================ */
NATIVE(0xB2E556, map_spark, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_STATE(o)++;
        u16 column = OBJ_5C(o) & 0x0F;
        if (column < 4) column -= 5;
        OBJ_X(o) = column * 16 + 0x70;
        OBJ_Y(o) = (next_random() & 0x3F) + 0x80;
        OBJ_YTARGET(o) = (next_random() & 0x1FF) + 0x200;
        if (!(OBJ_YTARGET(o) & 1)) { OBJ_FRAME(o) += 5; W16(o + 0x20) = 0; }
    }
    just_move();
}

/* ================ type $1C0: the clock of a race. $0535 tenths, $0536 seconds, $0537 minutes, each two decimal digits ================ */
static u8 one_more(u8 v)                        /* adc #1 in decimal mode */
{
    ASSUME((v & 0x0F) < 10 && v < 0xA0);
    return (v & 0x0F) == 9 ? (v & 0xF0) == 0x90 ? 0 : (v & 0xF0) + 0x10 : v + 1;
}
static bool below(u8 v, u8 limit) { return (u8)(v - limit) & 0x80; }
static void clock_ticks(void)                   /* $B2E5F0 */
{
    u16 o = this_object();
    if (W16(0x0536) >= 0x0959) return;          /* 9:59 is the end */
    OBJ_64(o) = FrameCount & 7;
    if (--OBJ_62(o) != 0) return;
    OBJ_62(o) = 6;
    W8(0x0535) = one_more(W8(0x0535));
    if (below(W8(0x0535), 0x10)) return;
    W8(0x0535) = 0;
    W8(0x0536) = one_more(W8(0x0536));
    if (below(W8(0x0536), 0x60)) return;
    W8(0x0536) = 0;
    W8(0x0537) = one_more(W8(0x0537));
}
NATIVE(0xB2E5A8, map_race_clock, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 3);
    if (state == 0) {
        ClockObject = o;
        OBJ_STATE(o)++;
        OBJ_62(o) = 6;
        OBJ_ATTR(o) = take_palette(0x70) | 0x3000;
    }
    if (state == 2 || W16(0x0533) >= 2 || (GameFlags & 0x100)) return;
    clock_ticks();
    if (OBJ_X(held(ActiveKong)) >= 0x2751) ClockTime = 0xFFFF;              /* over the line */
}

/* ================ type $198: a way out of the area with its two flags. +$62 place, +$64 name ================ */
static void next_flag_picture(u16 o)            /* $B2E695 */
{
    if (FrameCount & 7) return;
    OBJ_FRAME(o) = OWN_22(o) = swap_bytes((swap_bytes(OBJ_FRAME(o)) + 1) & 0xFF07);
}
static void swap_flags(u16 o) { if (!(FrameCount & 0x0F)) OBJ_5C(o) ^= 3; }                                 /* $B2E6AC */
static void lift_at_exit(u16 o, u16 kong)       /* $B2E6CF: a Kong who stands on it stands higher */
{
    OBJ_Y(o) += 8;
    bool near = is_near(o, kong, 8);
    OBJ_Y(o) -= 8;
    OWN_4C(kong) = near ? 0x18 : 0;
}
/* $B2E702. What it returns is taken for the object afterwards. Bug of the original: after the button it is 1 (`ldy #1` for ScreenWait), so in this frame
 * the flags of "object 1" are moved: words at $23, $25 and $5D, if it is a frame for that */
static u16 leave_through(u16 o)
{
    if (MapPlace != 0) return o;
    u16 kong = held(ActiveKong);
    if (!is_near(o, kong, 8)) {
        u16 name = held(OWN_18(kong));
        if (name != 0) { OBJ_6C(name) = 8; OWN_18(kong) = 0; }
        return o;
    }
    if (PadNew & (PAD_START | PAD_B)) {
        MapPlace = OBJ_62(o);
        bool leaves = ScreenFlags & SCREEN_LEAVES_NOW;
        ScreenFlags |= SCREEN_LEAVES_NOW;
        if (!leaves) return ScreenWait = 1;
    } else if (OWN_18(kong) == 0) {
        OWN_1A(kong) = OBJ_64(o);
        show_name_(OBJ_62(o));
    }
    return o;
}
static u16 kongs_at_exit(u16 o)                /* $B2E6BD */
{
    if (distance(OBJ_X(held(ActiveKong)), OBJ_X(o)) >= 0x10) return o;
    lift_at_exit(o, ActiveKong);
    lift_at_exit(o, held(OtherKong));
    return leave_through(o);
}
NATIVE(0xB2E638, map_exit, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0: if (MapArea == 0 && WholeMapPart == 3) OBJ_ORDER(o) = 0x80; break;
    case 1:
    {
        u16 flags = kongs_at_exit(o);
        next_flag_picture(flags);
        swap_flags(flags);
        return;
    }
    case 2:                                     /* sinks: +$66 pixels, after +$68 frames */
        if (OBJ_66(o) == 0 || !minus(--OBJ_68(o)) || (FrameCount & 7)) break;
        OBJ_VISIBLE(o) = 0x8004;
        OBJ_Y(o)--;
        if (--OBJ_66(o) == 0) { OBJ_5E(o) |= 0x3000; OBJ_60(o) |= 0x3000; }
        break;
    default: ASSUME(!"a state of the table");
    }
    next_flag_picture(o);
}

/* ================ type $36C: gives its place in VRAM back and uses a fixed one ================ */
NATIVE(0xB2E753, map_fixed_tiles, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        W16(0x06D8 + ((OBJ_ATTR(o) & 0x1E0) >> 4)) = 0;
        W16(0x06F4) = o;
        OBJ_ATTR(o) = (OBJ_ATTR(o) & 0xFE1F) | 0x1C0;
        OBJ_STATE(o)++;
    }
    animate_keep_state();
}

/* ================ type $084: a rock that moves aside, one pixel in 32 frames, +$6C of them, and then falls (probably). MapFlags $0400: that has happened ================ */
static void rock_waits(u16 o)
{
    bool now = MapFlags & 0x1000;
    MapFlags &= ~0x1000;
    if (now) OBJ_STATE(o)++;
}
static void rock_moves(u16 o)
{
    if (FrameCount & 0x1F) return;
    play_sound(0x673);
    ShakeStep = 0x0F;
    OBJ_X(o)++;
    if (--OBJ_6C(o) != 0) return;
    OBJ_STATE(o)++;
    set_animation(0x331);
    MapFlags |= 0x400;
}
NATIVE(0xB2E784, map_rock, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0:
        OBJ_STATE(o)++;
        if (!(MapFlags & 0x400)) { rock_waits(o); break; }
        OBJ_FRAME(o) += 0x19;
        OBJ_X(o) = 0x69;
        OBJ_Y(o) = 0x65;
        OBJ_ORDER(o) = 0;
        break;
    case 1: rock_waits(o); break;
    case 2: rock_moves(o); break;
    case 3:
        if (OBJ_MOVEMENT(o) == 0) MapFlags &= ~0x100;
        animate();
        just_move();
        break;
    default: ASSUME(!"a state of the table");
    }
}

/* ================ type $088: throws the Kongs from one place of the map to another: states 0-2 to the left, to place 1; 3-5 to the right, to place 10. +$59, +$58: wait ================ */
static void begin_leap(u16 o, u16 kong, u16 x)  /* $B2E929 and what stands before it */
{
    OBJ_X(kong) = OBJ_X(o) + x;
    OBJ_Y(kong) = OBJ_Y(o) - 8;
    OBJ_STATE(kong) = 18;
    OBJ_YSPEED(kong) = 0xF9E0;
    OBJ_MOVEMENT(kong) = 1;
    OBJ_VISIBLE(kong) = 0;
}
static void leaps_left(u16 o, u16 kong)         /* $B2E85B */
{
    OBJ_XSPEED(kong) = 0xFCC0;
    begin_leap(o, kong, (u16)-8);
    OBJ_ATTR(kong) |= ATTR_FLIP_X;
    OWN_4C(kong) = 0x38;
}
static void leaps_right(u16 o, u16 kong)        /* $B2E902 */
{
    OBJ_XSPEED(kong) = 0x520;
    OBJ_ATTR(kong) |= 0x3000;
    begin_leap(o, kong, 8);
    OWN_4C(kong) = 0x106;
}
static void recoil(u16 o, u16 x)                /* $B2E894 */
{
    OBJ_X(o) += x;
    KongWasX = KongWasY = 0;
    OBJ_MOVEMENT(o) = 2;
}
static void draw_with_shadow(u16 o)             /* $B2E93B: twice, with the next picture, behind everything */
{
    u16 attr = OBJ_ATTR(o), frame = OBJ_FRAME(o);
    OBJ_ATTR(o) = (attr & 0xCFFF) | 0x8000;
    OBJ_FRAME(o) = frame + 5;
    u16 x = OBJ_X(o) - 4, y = signed_byte(W8(o + 0x59)) + OBJ_Y(o) - 0x0E;
    if (y < 0x7C) y = 0x7C;
    draw_object_at(o, x, y);
    draw_object_at(o, x, y + 4);
    OBJ_FRAME(o) = frame;
    OBJ_ATTR(o) = attr;
}
static void slows_down(u16 o, u16 by) { if (OBJ_XSPEED(o) != 0) OBJ_XSPEED(o) += by; run_movement(); }
static bool thrower_ready(void) { return !(FadeWord & 0xFF00) && (MapFlags & 0x4000); }
NATIVE(0xB2E802, map_throws_kongs, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0:
        if (thrower_ready()) OBJ_STATE(o)++;
        draw_with_shadow(o);
        break;
    case 1:
        if (!(FrameCount & 3) && --W8(o + 0x59) == 0) {
            OBJ_STATE(o)++;
            recoil(o, 5);
            leaps_left(o, held(ActiveKong));
            leaps_left(o, held(OtherKong));
            MapPlace = 1;
            OWN_4E(OtherKong) = 0x41;
        }
        draw_with_shadow(o);
        break;
    case 2: slows_down(o, 8); break;
    case 3: if (thrower_ready()) OBJ_STATE(o)++; break;
    case 4:
        if ((FrameCount & 3) || --W8(o + 0x58) != 0) break;
        OBJ_STATE(o)++;
        recoil(o, (u16)-5);
        leaps_right(o, held(ActiveKong));
        leaps_right(o, held(OtherKong));
        MapPlace = 10;
        OWN_4E(OtherKong) = 10;
        break;
    case 5: slows_down(o, (u16)-8); break;
    default: ASSUME(!"a state of the table");
    }
}

/* ================ types $074 and $070 ================ */
NATIVE(0xB2E992, map_falls_off, OBJ, 0)         /* falls until it is below $D0 */
{
    enter_state();
    if (!minus(OBJ_Y(CurObject) - 0xD0)) { remove_object(); return; }
    animate();
    just_move();
}
/* what blocks a place: as soon as the Kongs are at place +$5E it is gone for good. +$5C: the variable that remembers it, bit 5 */
static void block(u16 o)
{
    u16 variable = OBJ_5C(o);
    ASSUME(variable >= 0x100 && variable < 0x1FFE);
    if (cpu.x == 0) {
        if (W16(variable) & 0x20) { remove_object(); return; }
        OBJ_STATE(o)++;
    }
    if (MapPlace != OBJ_5E(o)) return;
    if (W16(variable) & 0x20) { remove_object(); return; }
    W16(variable) |= 0x20;
    remove_object();
    play_sound(0x671);
    play_sound(0x77C);
    spawn(0x296);
    MapFlags |= 0x100;
}
static void enter_block(void)                          { enter_state(); block(CurObject); }
NATIVE(0xB2E9AC, map_block, OBJ, 0)     { ASSUME(state_index() < 3); if (cpu.x == 4) { enter_state(); return; } enter_block(); }
