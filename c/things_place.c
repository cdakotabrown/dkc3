/* In the screens inside places of the map (the bears, the caves, the booths, the workshop) and on the map around them: what jumps in the round opening (type $31C), clouds and other
 * plain pictures ($308, $314, $318, $1D4), the one who throws from two sides ($0F8), $4D8, the bears with what stands beside them ($320, $324, $32C, $328), $34C, $334, the
 * bear's writing ($1AC), $338, $340, and the birds' game: birds ($348), buttons ($10C), the tune ($1B4), the burst ($360). $B2D52D-$B2E079. docs/things.md */
#include "things_map.h"
#include "world.h"

#define SceneWanted    W16(0x15E6)
#define TextAt         W16(0x0042)
#define OpeningWait    W16(0x1C63)
#define Appeared       W16(0x1C37)              /* the frame in which the four jumpers came */
#define MapObject1C5D  W16(0x1C5D)
#define BearNumber     W16(0x1C5F)
#define ModeFlags      W16(0x053B)
#define BirdsFound     W16(0x05CD)
#define BonusCoins     W16(0x05CB)
#define OpenPlaces     W16(0x05FF)
#define CounterObject  W16(0x18DF)
#define ButtonsObject  W16(0x18E7)
#define BoothFlags     W16(0x0613)
#define ShakeStep      W16(0x1C8B)
#define OWN_34(o)      W16((o) + 0x34)
#define OWN_42(o)      W16((o) + 0x42)
#define OWN_44(o)      W16((o) + 0x44)
#define OWN_58(o)      W16((o) + 0x58)
#define FLIP(o)        (OBJ_ATTR(o) ^= ATTR_FLIP_X)

static void move_and_end(void)          { run_movement(); }
static void picture_and_end(void)       { animate_keep_state(); }

/* same place as the object at +$5C ($B2F881) */
static void to_its_place(u16 o) { u16 a = held(OBJ_5C(o)); OBJ_X(o) = OBJ_X(a); OBJ_Y(o) = OBJ_Y(a); }
NATIVE(0xB2F881, map_to_its_place, RTS, X | Y) { u16 o = held(cpu.y); to_its_place(o); cpu.x = OBJ_5C(o); }
static void look_like(u16 o, u16 a) { OBJ_ATTR(o) = merge(OBJ_ATTR(o), OBJ_ATTR(a), ATTR_FLIP_X); }

/* ---- type $31C: jumps out of the round opening and falls back. +$60 sound, +$5E its button, +$66 -> times at which it jumps by itself, +$6A lowest place ---- */

static u16 random_jump(void) { return negate((next_random() & 0x3FF) | 0x100); }
static void jumper_rises(u16 o)
{
    OBJ_YSPEED(o) -= 0x40;
    if (OBJ_6A(o) < OBJ_Y(o)) return;
    OBJ_STATE(o)++;
    OBJ_MOVEMENT(o) = 0x3D;
    OBJ_6A(o) = 0xC3;
}
static void jumper_waits(u16 o)
{
    Appeared = FrameCount;
    if (!(ScreenFlags & 0x4000)) return;
    OBJ_STATE(o)++;
    OBJ_YSPEED(o) = random_jump();
    jumper_rises(o);
}
static void jumper_bounces(u16 o)
{
    if (ScreenFlags & 0x8000) {                 /* the opening closes: they fall out of the picture */
        OBJ_STATE(o)++;
        OBJ_YSPEED(o) = random_jump();
        OBJ_MOVEMENT(o) = 0x3D;
        OBJ_6A(o) = 0x440;
        return;
    }
    if (OpeningWait < 0x80 && (PadNew & OBJ_5E(o))) {
        OpeningWait = 0x80;
        if (minus(OBJ_Y(o) - 0x10)) return;
        play_sound(OBJ_60(o));
    } else {
        u16 when = own(OBJ_66(o));
        if (minus(when) || (u16)(when + Appeared) != FrameCount) return;
        OBJ_66(o) += 2;
    }
    OBJ_YSPEED(o) = 0xF900;
}
NATIVE(0xB2D52D, map_jumper, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 4);
    if (state == 0) jumper_waits(o);
    else if (state == 1) jumper_rises(o);
    else if (state == 2) jumper_bounces(o);
    else if (OBJ_Y(o) >= 0x200) SceneWanted = 0;
    move_and_end();
}

/* ---- plain pictures ---- */
NATIVE(0xB2D5EC, map_picture, OBJ, 0)       { enter_state(); picture_and_end(); }
static void moving_picture(void)            { run_movement(); picture_and_end(); }
NATIVE(0xB2D5F3, map_pair_of_pictures, OBJ, 0)                          /* the first brings the second */
{
    enter_state();
    ASSUME(state_index() < 2);
    if (cpu.x == 0) { OBJ_STATE(CurObject)++; spawn(0x338); }
    moving_picture();
}
NATIVE(0xB2D604, map_moving_picture, OBJ, 0) { enter_state(); moving_picture(); }
NATIVE(0xB2D6FC, map_moving_thing, OBJ, 0)  { enter_state(); move_and_end(); }

/* ---- type $0F8: walks to the one side, throws 14 things, walks back. +$60 wait, +$62 index of the next thing, +$64 time to it, +$66 which buttons are then shown ---- */

static void walker_waits(u16 o)             { if (--OBJ_60(o) == 0) OBJ_STATE(o)++; }
static void set_goal(u16 o, u16 x, u16 speed) { OBJ_5E(o) = x; OBJ_XTARGET(o) = OBJ_XSPEED(o) = speed; }
static bool walker_moves(void)              { return run_movement_by(0x12); }
static void walker_comes(u16 o)
{
    if (walker_moves()) { OBJ_60(o) = 0x150; OBJ_STATE(o)++; }
    picture_and_end();
}
static void walker_throws(u16 o)
{
    enum { THINGS = 0xD6A4 };                   /* spawn numbers, 0 at the end */
    if (--OBJ_60(o) == 0) OBJ_STATE(o)++;
    if (OBJ_64(o) != 0) { OBJ_64(o)--; return; }
    OBJ_62(o) += 2;
    ASSUME(OBJ_62(o) <= 28);
    u16 thing = b2w(THINGS + OBJ_62(o));
    if (thing == 0) return;
    OBJ_64(o) = thing == 0x240 ? 0x28 : 0x0C;
    spawn(thing);
}
static void walker_goes(void)
{
    if (walker_moves()) { set_animation(0x2DB); OBJ_STATE(CurObject) = 0; }
    picture_and_end();
}
NATIVE(0xB2D60F, map_walker, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    switch (state) {
    case 0: picture_and_end(); break;
    case 8: picture_and_end(); run_movement(); break;           /* $B2D6F8: as 0, and it moves */
    case 1: OBJ_60(o) = 0x1B0; OBJ_STATE(o)++;  /* fall through */
    case 2: walker_waits(o); picture_and_end(); break;
    case 3:
        set_animation(0x2D9);
        set_goal(o, 0x120, 0xA0);
        OBJ_62(o) = 0xFFFE;
        OBJ_STATE(o)++;
        OBJ_5C(held(ButtonsObject)) = OBJ_66(o);
        walker_comes(o);
        break;
    case 4: walker_comes(o); break;
    case 5: walker_throws(o); break;
    case 6:
        FLIP(o);
        set_animation(0x2DA);
        set_goal(o, 0xE2, 0xFF60);
        OBJ_STATE(o)++;                         /* fall through */
    case 7: walker_goes(); break;
    default: ASSUME(!"a state of the table");
    }
}

/* ---- type $4D8: waits until the first Kong stands, and changes when $0543 is set ---- */
NATIVE(0xB2D703, map_booth_keeper, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 3);
    if (state == 0 && OBJ_STATE(held(ActiveKong)) == 0) OBJ_STATE(o)++;
    if (state == 1 && W16(0x0543) != 0) {
        OBJ_STATE(o)++;
        set_animation(0x2E2);
        BoothFlags |= 0x10;
    }
    animate_and_end();
}

/* ---- type $320: a bear. +$5E which one, +$6A a bit for each thing that stands on its shelf, +$68 the object that shows the thing ---- */

/* $B2D82F: the place of thing number `n`, X in Tmp20; true result = Y. A byte each for the 14 bears; bear 0's third thing stands 16 pixels further to the right */
u16 place_on_shelf(u16 o, u16 n)
{
    enum { SHELVES = 0xD861 };
    u16 bear = OBJ_5E(o);
    Tmp1A = n;
    W16(0x22) = bear;
    ASSUME(bear < 14);
    Tmp20 = b2b(SHELVES + bear * 2);
    if (Tmp20 == 0) Tmp20 = 0x120;
    if (bear == 0 && n == 3) Tmp20 += 0x10;
    return b2b(SHELVES + 1 + bear * 2);
}
NATIVE(0xB2D82F, map_place_on_shelf, RTS, A | X | Y) { cpu.a = place_on_shelf(held(cpu.y), cpu.a); cpu.y = CurObject; }
/* $B2D7CB */
static void fill_shelf(u16 o)
{
    u16 palette = W16(0x2E) = take_palette(0x0C), frames = W16(0x84) = 0;
    u16 bit = W16(0x40) = 1;
    for (int n = 0; n < 8; n++) {
        if (OBJ_6A(o) & bit) {
            spawn_no_slot(0x270);
            u16 thing = held(NewObject);
            OBJ_FRAME(thing) += frames;
            OBJ_X(thing) = OBJ_X(o);
            OBJ_5C(thing) = bit;
            if (bit & 0x28) OBJ_ATTR(thing) = (OBJ_ATTR(thing) & 0xF1FF) | palette;
            OBJ_Y(thing) = place_on_shelf(o, n);
            OBJ_X(thing) = Tmp20;
        }
        bit = W16(0x40) = bit << 1;
        frames = W16(0x84) = frames + 5;
    }
}
static void bear_begins(u16 o)
{
    enum { COMPANIONS = 0xD7B1 };               /* what stands beside each bear: a spawn number or 0 */
    u16 bear = OBJ_5E(o);
    OBJ_STATE(o)++;
    ASSUME(bear < 13);
    u16 companion = b2w(COMPANIONS + bear * 2);
    if (companion == 0) return;
    if (bear == 5) { spawn_hidden(companion); W16(0x06DA) = 0xFFFF; return; }
    if (bear == 12) {
        spawn_hidden(companion);
        companion = W8(0x0604) == 5 ? 0x222 : 0x354;                    /* its machine has all five wheels */
    }
    spawn(companion);
    OBJ_4C(CurObject) = NewObject;
}
static void bear_stands(u16 o)
{
    if (OBJ_5E(o) == 5 && (OBJ_6A(o) & 0x4000)) {
        OBJ_6A(o) ^= 0x4000;
        OBJ_5E(held(OBJ_68(o))) = 0x23;
        set_animation(0x330);
        W16(0x061F) |= 0x1000;
    }
    picture_and_end();
}
NATIVE(0xB2D732, map_bear, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) { bear_begins(o); fill_shelf(o); }
    bear_stands(o);
}

/* ---- type $324: a second picture of the object at +$5C, +$5E frames further ---- */
NATIVE(0xB2D87D, map_second_picture, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) { to_its_place(o); look_like(o, OBJ_5C(o)); OBJ_STATE(o)++; }
    OBJ_FRAME(o) = OBJ_FRAME(held(OBJ_5C(o))) + OBJ_5E(o);
}

/* ---- type $32C: the same, but with 5 pictures of its own that run while state 2 lasts. +$60 the first one, +$62 frames left ---- */
NATIVE(0xB2D8A6, map_running_picture, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 3);
    if (state == 0) {
        OBJ_STATE(o)++;
        OBJ_60(o) = OBJ_FRAME(o);
        OBJ_62(o) = 0x40;
        to_its_place(o);
        look_like(o, OBJ_5C(o));
    } else if (state == 2) {
        OBJ_FRAME(o) = OBJ_60(o) + OBJ_5E(o);
        OBJ_5E(o) = OBJ_5E(o) + 5 == 25 ? 0 : OBJ_5E(o) + 5;
        if (--OBJ_62(o) == 0) { OBJ_FRAME(o) = OBJ_60(o); OBJ_STATE(o)--; }
    }
}

/* ---- type $328: says where it is ---- */
NATIVE(0xB2D8F4, map_known_picture, OBJ, 0)
{
    enter_state();
    ASSUME(state_index() < 2);
    if (cpu.x == 0) { u16 o = CurObject; OBJ_5C(o) = OBJ_FRAME(o); OBJ_STATE(o)++; MapObject1C5D = o; }
}

/* ---- type $34C: flies up and to the left, each a bit differently ---- */
NATIVE(0xB2D90A, map_flies_off, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_STATE(o)++;
        OBJ_YTARGET(o) = OBJ_YSPEED(o) -= next_random() & 0x3FF;
        OBJ_XTARGET(o) = OBJ_XSPEED(o) -= next_random() & 0x3FF;
    }
    moving_picture();
}

/* ---- type $334: something that turns. +$5C step, +$42/2 - +$44: it stands as soon as this is above 0 (probably) ---- */

/* $B2D9BA: two pictures in VRAM, one turning forwards, the other backwards: +$58, +$68 and +$6A, +$6C */
static void turning_pictures(u16 o)
{
    u16 step = OBJ_5C(o);
    OWN_58(o) = swap_bytes((step & 3) + 0x8692);
    OBJ_68(o) = swap_bytes((step >> 2 & 1) + 8) | 0x13;
    Tmp1A = step = negate(step);
    OBJ_6A(o) = swap_bytes((step & 3) + 0x8692) - 0x0F;
    OBJ_6C(o) = swap_bytes((step >> 2 & 1) + 8) | 0x13;
}
static void wheel_sounds(void) { play_sound(0x564); play_sound(0x66E); }
NATIVE(0xB2D943, map_wheels, OBJ, 0)
{
    enum { FLAGS = 0x0629, TURNS = 0x1000, BEGINS = 0x2000 };
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_STATE(o)++;
        if (BearNumber == 9) wheel_sounds();
        else if (W16(FLAGS) & TURNS) { OWN_44(o) = 0x100; wheel_sounds(); }
    }
    turning_pictures(o);
    if (!(W16(FLAGS) & TURNS) && (W16(FLAGS) & BEGINS)) {
        if (++OWN_44(o) >= 0x100) {
            W16(FLAGS) &= ~BEGINS;
            W16(FLAGS) |= TURNS;
            wheel_sounds();
        }
    }
    u16 still = (OWN_42(o) >> 1) - OWN_44(o);
    if (still == 0 || minus(still)) OBJ_5C(o)++;
    picture_and_end();
}

/* ---- type $1AC: a writing of 32 characters that runs through a window of 6 in front of a bear, and two rows of lights. $7EA8DE: the characters ---- */

enum { WRITING = 0xA8DE, SPACE = 0x0B };
static void clear_writing(void) { for (int at = 0x44; at >= 0; at -= 2) W16(WRITING + at) = SPACE << 8 | SPACE; }          /* $B2DAF7 */
NATIVE(0xB2DAF7, map_clear_writing, RTS, Y) { clear_writing(); }
static void copy_lights(u16 from, u16 to)       /* $B2DB06 */
{
    for (Tmp1A = 4; Tmp1A != 0; Tmp1A--, from += 2, to += 2) W16(to) = b2w(0xDB3D + from);
}
static void write_record(void)                  /* the best time in the race (probably) with its digits */
{
    for (int at = 0; at < 0x20; at += 2) W16(WRITING + 0x0B + at) = b2w(0xDB1D + at);
    W16(0xA8EF) = 0x0A01;
    W8(0xA8F2) = 5;
    W8(0xA8F1) = 1;
    W16(0xA902) = (W16(0x0631) & 0x0F) | 0x0A00;
    W8(0xA904) = W8(0x0630) >> 4;
    W8(0xA905) = W8(0x0630) & 0x0F;
    W8(0xA907) = W8(0x062F) & 0x0F;
}
NATIVE(0xB2D9FD, map_writing, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2 && OamPos >= 0x200 && OamPos < 0x3E8);
    if (cpu.x == 0) {
        OBJ_STATE(o)++;
        OBJ_5C(o) = take_palette(0xCC) | 0x2000;
        FrameCount = 0;
        clear_writing();
        if (W16(0x0649) & 4) write_record();
    }
    Tmp1A = OBJ_5C(o) + 0x20;
    Tmp1E = (FrameCount & 0x1F8) >> 3;
    u16 place = 0xA820 - (FrameCount & 7);      /* high byte Y */
    place = swap_bytes(place);
    place = (place & 0xFF00) | (u8)(place - CameraY);
    Tmp1C = swap_bytes(place);
    for (u16 i = 0; i < 6; i++, OamPos += 4) {
        W16(OamPos + 2) = W8(WRITING + i + Tmp1E) | Tmp1A;
        W16(OamPos) = Tmp1C;
        Tmp1C += 8;
    }
    if (FrameCount & 3) return;
    u16 lights = (FrameCount & 0x0C) << 1;
    copy_lights(lights, 0xA90B);
    copy_lights(lights, 0xA914);
}

/* ---- type $338: brings a second picture ($12E) as long as something is there: +$5C ---- */
NATIVE(0xB2DB5D, map_with_companion, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_STATE(o)++;
        spawn(0x350);
        if (!(W16(0x061D) & 4)) {
            UploadUsed = UploadQueueUsed = 0;
            spawn_no_slot(0x12E);
            u16 second = held(NewObject);
            OBJ_5C(o) = second;
            OBJ_ORDER(second) = 0;
            FLIP(second);
            OBJ_X(second) = OBJ_X(o);
            OBJ_Y(second) = OBJ_Y(o) - 0x16;
        }
    }
    if (OBJ_5C(o) != 0 && (W16(0x061D) & 4)) { OBJ_STATE(held(OBJ_5C(o))) = 7; OBJ_5C(o) = 0; }
}

/* ---- type $340: is drawn a second time, with a thing from the shelf ---- */
NATIVE(0xB2DBBA, map_drawn_twice, OBJ, 0)
{
    enter_state();
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_STATE(CurObject)++;
        spawn_no_slot(0x270);
        u16 thing = held(NewObject);
        OBJ_FRAME(thing) += 0x1E;
        OBJ_X(thing) = 0x54;
        OBJ_Y(thing) = 0x38;
        OBJ_ORDER(thing) = 0;
    }
    draw_object_at(CurObject, 0xA4, 0x88);
}

/* ---- types $0A8, $0AC: a picture that swells and shrinks: +$59 grows with +$5C, frames of it left, above $30 and falls below $10 ---- */
NATIVE(0xB2DBF3, map_swelling, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) return;
    if (!(FrameCount & 1)) {
        if (OBJ_5C(o) == 0) { remove_object(); return; }
        if (W8(o + 0x5C) >= 0x30) W8(o + 0x59)--;
        else if (W8(o + 0x5C) < 0x10) W8(o + 0x59)++;
        OBJ_5C(o)--;
    }
    animate();
}
NATIVE(0xB2DC1E, map_stands_only, OBJ, 0) { }

/* ---- type $0B0, state 0: a picture that is drawn two or four times. State 1 is that of type $070 ---- */
static void draw_frame_at(u16 o, u16 frame) { OBJ_FRAME(o) = frame; draw_object_at(o, 0xA1, 0x80); }
NATIVE(0xB2DC2E, map_drawn_often, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, first = OBJ_5C(o) = OBJ_FRAME(o);
    draw_frame_at(o, first + 5);
    if (OBJ_STATE(held(ActiveKong)) < 2 && MapPlace < 3) {
        draw_frame_at(o, first + 10);
        draw_frame_at(o, first + 15);
    }
    OBJ_FRAME(o) = first;
}
NATIVE(0xB2DC27, map_drawn_or_block, OBJ, 0) { ASSUME(state_index() < 2); original(cpu.x ? 0xB2E9AC : 0xB2DC2E, OBJ); }       /* type $0B0 */

/* ================ the birds' game: a bird plays a tune with the four buttons, and the player repeats it ================ */

#define GameState  W16(0x1C71)                  /* 000F: buttons that are pressed now; 0F00: those that have gone; 0020 a mistake, 0040 ..., 0050 done, 0800 the bird is won */
enum { TUNE = 0xA8DE };                         /* the tune: a byte for each step, 1, 2, 4 or 8 */
#define BearLevel(n) W16(0x0632 + (n))

/* ---- type $348: a bird. +$5C which picture it has, +$60 wait ---- */

static void bird_moves(u16 o)                   /* $B2DCB3 */
{
    run_movement();
    ASSUME(cpu.y == o);                         /* the original takes the object from Y after the movement program ($B2DD30), which leaves it there in all that was seen */
    if (OBJ_Y(o) <= 0xE4) OBJ_Y(o) = 0xE4;      /* not higher than this */
    animate_and_end();
}
static void bird_flies_off(u16 o)               /* $B2DCFD */
{
    OBJ_5E(o) = 0xFFE0;
    OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0xFE00;
    OBJ_YSPEED(o) = 0xF0;
    OBJ_STATE(o) = 2;
    bird_moves(o);
}
static void bird_turns_away(u16 o)              /* $B2DCE5 */
{
    ModeFlags &= ~4;
    set_animation(0x198 + OBJ_5C(o));
    FLIP(o);
    bird_flies_off(o);
}
static void bird_comes(u16 o)                   /* state 0 */
{
    if (run_movement_by(0x12)) { OBJ_STATE(o)++; set_animation(0x195 + OBJ_5C(o)); }
    bird_moves(o);
}
static void bird_waits(u16 o)                   /* state 1: then the tune begins, unless this one has been won before */
{
    if (!minus(--OBJ_60(o))) { animate_and_end(); return; }
    ASSUME(BearNumber < 0x24);
    if (BearLevel(BearNumber) & 2) { bird_turns_away(o); return; }
    bool begun = GameState & 0x40;
    GameState |= 0x40;
    if (!begun) spawn_hidden(0x27E);
    OBJ_STATE(o) += 2;
    animate_and_end();
}
static void bird_leaves(u16 o)                  /* states 2 and 4: to the edge, then the picture gets dark */
{
    if (run_movement_by(0x12) && !(W16(0x04EC) & 0xFF00)) W16(0x04EC) = 0x820F;
    bird_moves(o);
}
static void bird_listens(u16 o)                 /* state 3 */
{
    if (!(GameState & 0x30)) { animate(); return; }
    if (GameState & 0x20) { bird_turns_away(o); return; }
    OBJ_STATE(o) = 5;
    OBJ_60(o) = 0x120;
    bool first = GameState & 0x40;              /* there may be two birds: only the first one counts */
    GameState &= ~0x40;
    if (!first) { animate(); return; }
    ASSUME(BearNumber < 0x24);
    if (BearNumber != 0) BirdsFound++;
    else {
        ModeFlags &= ~4;
        if (!(BearLevel(0) & 2)) ModeFlags |= 0x28;
    }
    BearLevel(BearNumber) |= 2;
    GameState |= 0x800;
}
static void bird_is_won(u16 o)                  /* state 5 */
{
    u16 left = --OBJ_60(o);
    if (left == 0xE0) {
        set_animation(0x192 + OBJ_5C(o));
        if (o == OtherKong) { animate_and_end(); return; }
        if (!(ModeFlags & 0x20)) spawn_no_slot(0x186);
        MapFlags |= 0x1000;                     /* the burst begins: type $360 */
        bool all = ModeFlags & 0x20;
        ModeFlags &= ~0x20;
        if (all) {                              /* the first bird: from now on places for coins are shown (probably) */
            W16(0x00B6) = W16(0x18F7) = (take_palette(0x0F) & 0x0E00) | 0x01A0;
            LevelNumber = 0;
            spawn(0x2A0);
            u16 counter = CounterObject = held(NewObject);
            OBJ_STATE(counter) = OBJ_62(counter) = 0;
            ASSUME(OpenPlaces < 5);
            BonusCoins = OBJ_64(counter) = b2b(0xDE3D + OpenPlaces);
        }
        reg8(0x212D, 0);
        return;
    }
    if (o != OtherKong) {
        if (left == 0xA0) { play_music(1); animate_and_end(); return; }
        if (!minus(left - 0xB0)) { ShakeStep &= 0x0F; animate_and_end(); return; }
    }
    if (minus(left)) { set_animation(0x1CD + OBJ_5C(o)); bird_flies_off(o); return; }
    animate_and_end();
}
NATIVE(0xB2DC8E, map_bird, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    switch (state) {
    case 0: bird_comes(o); break;
    case 1: bird_waits(o); break;
    case 2: case 4: bird_leaves(o); break;
    case 3: bird_listens(o); break;
    case 5: bird_is_won(o); break;
    default: ASSUME(!"a state of the table");
    }
}

/* ---- type $360: eight pieces fly when $1000 is set in MapFlags ---- */
NATIVE(0xB2DE43, map_burst, OBJ, 0)
{
    static const u16 pieces[8] = { 0x2A8, 0x2AA, 0x2AC, 0x2AE, 0x2B2, 0x2B4, 0x2B6, 0x2B8 };
    enter_state();
    bool begins = MapFlags & 0x1000;
    MapFlags &= ~0x1000;
    if (!begins) return;
    for (int i = 0; i < 8; i++) spawn_no_slot(pieces[i]);
    play_sound(0x667);
    play_sound(0x768);
    remove_object();
}

/* ---- type $10C: a button. +$5C its bit, +$5E how long it still shines, +$60 sound, +$62 and +$64 palette dark and bright, +$66 steps left while it fades away ---- */

#define ButtonColors 0x2F80
/* $B2DF5D: where the object's palette lies in the ROM; where its copy goes to */
void find_colors(u16 o)
{
    u16 number = W8(o + 0x1F) & 0x0E;
    W16(0x46) = rom16(0xFD3201 + (u16)(W16(0x073C + number) << 1)) - 2;
    W16(0x48) = 0x00FD;
    TextAt = 0x3180;
    W16(0x44) = 0x007E;
    Tmp1C = 0x007E;
}
void copy_colors(void)                   /* $B2DF82: 15 colours, the first one black */
{
    u32 from = (u32)W8(0x48) << 16 | W16(0x46), to = (u32)W8(0x0044) << 16 | TextAt;
    ASSUME(to >= 0x7E0000);
    for (u16 y = 0x1E; y != 0; y -= 2) W16(TextAt + y) = mem16(from + y);
    W16(TextAt) = 0;
}
static bool button_fades(u16 o)                 /* $B2DF08: true = gone */
{
    find_colors(o);
    copy_colors();
    Tmp1A = ButtonColors;
    cpu.a = (0x10 - OBJ_66(o)) & 0x3F; cpu.x = 0; cpu.y = 0x1E;
    original(0xBBC80F, RTL);                    /* mixes the palette with another one */
    ASSUME(PaletteAdded < 0x10);
    u16 at = 0x06FC + PaletteAdded * 4;         /* the queue of palettes */
    W16(at) = ButtonColors;
    u16 place = ((OBJ_ATTR(o) & 0x0E00) << 3) + 0x8100;
    W16(at + 2) = (place & 0xFF00) | 0x7E;
    PaletteAdded = (PaletteAdded + 1) & 0x0F;
    return minus(--OBJ_66(o));
}
NATIVE(0xB2DF5D, map_find_colors, RTS, 0) { find_colors(held(cpu.x)); }
NATIVE(0xB2DF08, map_button_fades, RTS, C) { ASSUME(cpu.x == CurObject && is_object(CurObject)); cpu.c = button_fades(CurObject); }     /* the button's own routine calls it ($B2DEE2); anything else as X is read in bank $B2 by the original */
NATIVE(0xB2DE98, map_button, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, bit = OBJ_5C(o);
    bool pressed = GameState & bit;
    GameState &= ~bit;
    if (pressed) {
        give_palette(o, OBJ_64(o));
        play_sound(GameState & 0x20 ? 0x766 : OBJ_60(o));
        OBJ_5E(o) = 0x20;
        GameState &= 0x7FFF;
    }
    if (!(GameState & swap_bytes(OBJ_5C(o)))) {
        if (OBJ_5E(o) != 0 && --OBJ_5E(o) == 0) { give_palette(o, OBJ_62(o)); GameState |= 0x8000; }
        return;
    }
    if (!button_fades(o)) return;
    GameState = merge(GameState, (GameState & 0x0F00) >> 1, 0x0F00);    /* now the next one */
    play_sound(0x60E);
    remove_object();
}

/* ---- type $1B4: the tune: longer with every bird that was found. +$5C steps left, +$62 all of them, +$5E time to the next one ---- */

static void press(u16 bits) { GameState |= bits; }
static u16 pressed_button(void)                 /* $B2E03E: which one: 4 A, 1 X, 8 B, 2 Y; 0 none */
{
    u16 pad = PadNew;
    if (pad & 0x40) { press(4); return 4; }
    if (pad & 0x80) { press(1); return 1; }
    if (pad & 0x8000) { press(8); return 8; }
    if (pad & 0x4000) { press(2); return 2; }
    return 0;
}
static void make_tune(u16 o)
{
    ASSUME(BearNumber == 0 || BirdsFound < 16);
    u16 length = b2b(0xDFD4 + (BearNumber == 0 ? 15 : BirdsFound));
    OBJ_5C(o) = OBJ_62(o) = length;
    for (int at = length; at >= 0; at--) W8(TUNE + at) = b2b(0xDFD0 + (next_random() & 3));
    OBJ_STATE(o)++;
    OBJ_5E(o) = 0;
}
static void play_tune(u16 o)
{
    if (OBJ_5E(o) != 0) { OBJ_5E(o)--; return; }
    press(W8(TUNE + OBJ_5C(o)));
    OBJ_5E(o) = 0x30;
    if (minus(--OBJ_5C(o))) { OBJ_STATE(o)++; OBJ_5C(o) = OBJ_62(o); }
}
static void hear_tune(u16 o)
{
    if (!(GameState & 0x8000)) return;          /* a button still shines */
    u16 button = pressed_button();
    if (button == 0) return;
    Tmp1A = button;
    if (W8(TUNE + OBJ_5C(o)) & button) {
        if (!minus(--OBJ_5C(o))) return;
        press(0x50);
    } else press(0x20);
    remove_object();
}
NATIVE(0xB2DF91, map_tune, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 3);
    if (state == 0) make_tune(o);
    else { ASSUME(OBJ_5C(o) < 0x40); if (state == 1) play_tune(o); else hear_tune(o); }
}

/* ================ type $310: a Kong in such a screen, moved by the screen's steps: comes in, goes, leaps out (one object for each) ================
 * +$5E where he goes to (program $12), +$6A where he leaps (with bit 15: from where he has not passed it yet, whichever way he goes), +$60 the height he leaps from */
#define LEAPS_AT(o) OBJ_6A(o)
static void screen_kong_stands(u16 o) { OBJ_XTARGET(o) = OBJ_XSPEED(o) = 0; }
static void screen_kong_comes(u16 o)                 /* $B2BFE0, state 1 */
{
    if (run_movement_by(0x12)) {
        if (OBJ_ATTR(o) & ATTR_FLIP_X) {        /* there, but he looks to the left: one point back, and he turns round on the way */
            OBJ_X_FRACTION(o) = 0x8000;
            OBJ_XTARGET(o) = 1;
            OBJ_XSPEED(o) = 0;
            OBJ_5E(o) = OBJ_X(o) - 1;
            return;
        }
        OBJ_STATE(o) = 0;
        screen_kong_stands(o);
    }
    run_movement_by(3);
}
static void screen_kong_leaps_out(u16 o)             /* $B2C037, state 2 */
{
    if (run_movement_by(0x12)) { screen_kong_stands(o); LEAPS_AT(o) = 0; return; }
    if (OBJ_MOVEMENT(o) != 0) return;
    u16 at = LEAPS_AT(o);
    if (minus(at)) { if (minus((at & 0x0FFF) - OBJ_X(o))) return; }
    else if (minus(OBJ_XSPEED(o)) == minus(at - OBJ_X(o))) return;      /* not there yet */
    set_kong_animation(0x84);
    OBJ_XSPEED(o) += half(half(OBJ_XSPEED(o)));
    OBJ_60(o) = OBJ_Y(o);
    OBJ_YTARGET(o) = OBJ_YSPEED(o) = 0xF780;
    OBJ_MOVEMENT(o) = 0x3C;
}
static void screen_kong_lands(u16 o)                 /* $B2C026, state 3 */
{
    set_kong_animation(0x85);
    OBJ_STATE(o) = 1;
    OBJ_YSPEED(o) = OBJ_YTARGET(o) = 0;
}
static void screen_kong_leaves(u16 o)                /* $B2C010, state 4 */
{
    if (!run_movement_by(0x12)) return;
    OBJ_STATE(o) = 0;
    screen_kong_stands(o);
    ScreenFlags |= 0x800;
}
/* Bug of the original: whoever leaves the screen while he leaps gets state 4 ($B48661), the landing (movement program $3C, $B9EB3D) counts it up to 5, and the table
 * $B2BFB8 has five entries. The sixth is the code behind it, read as the address $B2F9AE: the middle of an instruction. What runs there is `ora ($00)`, `sta $0012,y`, `rts`:
 * he stands at a senseless place until the screen is gone. Seen in the tour tov. */
NATIVE(0xB2BF9A, screen_kong, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    AnimKong = o == ActiveKong ? ActiveKongData : W16(0x04FF);
    ASSUME(AnimKong == 0x1480 || AnimKong == 0x14D2);
    ASSUME(W16(0x007E) == 0);       /* the type of the ridden animal: nobody rides in here. With an invented one the routine after an animation's step reads behind its table */
    switch (state_index()) {
    case 0: break;
    case 1: screen_kong_comes(o); break;
    case 2: screen_kong_leaps_out(o); break;
    case 3: screen_kong_lands(o); break;
    case 4: screen_kong_leaves(o); break;
    case 5: OBJ_X(o) = AnimKong | mem16((u32)cpu.db << 16 | W16(0x0000)); break;   /* bug of the original: see above */
    default: ASSUME(!"a state of the table");
    }
    /* $B2BFC2: compares the two Kongs' height, then exchanges their places in the drawing order either way. Both objects do it, so it is undone in the same frame */
    u16 one = held(ActiveKong), two = held(OtherKong), order = OBJ_ORDER(two);
    OBJ_ORDER(two) = OBJ_ORDER(one);
    OBJ_ORDER(one) = order;
    just_move();
    animate_keep_state();
}
