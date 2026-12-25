/* What rises out of the lake ($114, $35C), $0B4, the sight that the player moves himself ($1D8), what opens the last places ($1DC, $1E0, $0BC), and the end of the game: the ones who
 * fly ($364, $120, $368, $0C0, $370), the one who follows the Kong inside a small box ($0CC). $B2F323-$B2FB1A. docs/things.md */
#include "things_map.h"

#define TextAt        W16(0x0042)
#define SceneWanted   W16(0x15E6)
#define SceneLine     W16(0x15EC)
#define SceneStart    W16(0x15E8)
#define SceneNow      W16(0x15E4)
#define Opened        W16(0x0601)
#define ChoiceTexts   W16(0x1C4D)
#define PictureX      W16(0x1C49)               /* where the big picture lies: elsewhere Choice and LastChoice */
#define PictureY      W16(0x1C4B)
#define OWN_2C(o)     W16((o) + 0x2C)
#define OWN_3C(o)     W16((o) + 0x3C)
#define OWN_4C(o)     W16((o) + 0x4C)
#define OWN_4E(o)     W16((o) + 0x4E)
#define OWN_50(o)     W16((o) + 0x50)
#define OWN_54(o)     W16((o) + 0x54)
#define OWN_56(o)     W16((o) + 0x56)
#define OWN_58(o)     W16((o) + 0x58)
#define OWN_5B(o)     W16((o) + 0x5B)

/* ================ types $114, $35C: rises out of the water, a pixel in 8 frames; MapFlags2 $0100: it is up already. +$3C the picture of the waves, +$4E wait, +$4C pictures ================ */
static void is_up(u16 o) { DmaAndHdma = 0x0201; OWN_5B(o) = 0; }
static void rises_begin(u16 o)
{
    OBJ_STATE(o)++;
    W16(0x0656) |= 1;
    spawn_hidden(0x30C);
    spawn(0x2E8);
    u16 waves = OWN_3C(o) = held(NewObject);
    OBJ_5C(waves) = o;
    if (!(MapFlags2 & 0x100)) { play_sound(0x662); return; }
    MapFlags &= ~0x100;
    OBJ_Y(o) = 0x8D;
    OBJ_STATE(o) = 4;
    OBJ_STATE(waves) = 5;
    OBJ_FRAME(waves) += 0x14;
    is_up(o);
    spawn_no_slot(0x2EA);
}
static void rises(u16 o)
{
    if (FrameCount & 7) return;
    if (--OBJ_Y(o) < 0x8C) {
        is_up(o);
        OBJ_STATE(o)++;
        spawn_no_slot(0x2EA);
    }
    just_move();
}
static void waves_settle(u16 o)
{
    if (!(FrameCount & 7)) {
        if (--OWN_4C(o) == 0) { OBJ_STATE(o)++; MapFlags &= ~0x100; }
        else OBJ_FRAME(held(OWN_3C(o))) += 5;
    }
    just_move();
}
NATIVE(0xB2F323, map_rises, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0: {
        bool up = MapFlags2 & 0x100;
        rises_begin(o);
        if (!up) rises(o);
        break;
    }
    case 1: rises(o); break;
    case 2: if (--OWN_4E(o) == 0) OBJ_STATE(o)++; run_movement(); break;
    case 3: waves_settle(o); break;
    case 4: run_movement(); break;
    case 5: OBJ_X(o) = OBJ_X(held(OBJ_5C(o))); OBJ_Y(o) = OBJ_Y(OBJ_5C(o)); break;
    default: ASSUME(!"a state of the table");
    }
}

/* ---- type $0B4: three more pictures; +$59 wait, then sound +$5C ----
 * Bug of the original ($B2F420): after the first state the rest takes the object from Y once more, and the calls before have left something else there:
 * the place where the last spawn script ended, or what the sound left. So in that one frame the "object" is an address anywhere in bank $00, mostly in the ROM:
 * what stands there decides whether a sound is played, and the writes go nowhere. Therefore `at` is read and written as an address, not as an object. */
static void shown_waits(u16 at)                 /* $B2F420 */
{
    if (mem16((u16)(at + 0x58)) == 0) return;
    if (MapFlags2 & 0x100) reg16((u16)(at + 0x26), 0);         /* not drawn */
    if (FrameCount & 7) return;
    u8 wait = mem8((u16)(at + 0x59)) - 1;
    reg8((u16)(at + 0x59), wait);
    if (wait != 0) return;
    u16 sound = mem16((u16)(at + 0x5C));
    if (sound == 0) return;
    play_sound(sound);
    MapFlags2 |= 0x100;
}
NATIVE(0xB2F3F2, map_shown_with_three, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_STATE(o)++;
        for (u16 n = 0x310; n <= 0x314; n += 2) spawn_no_slot(n);
        if (!(MapFlags2 & 0x100)) play_sound(0x777);
        o = cpu.y;
    }
    shown_waits(o);
}

/* ================ type $1D8: the sight that the player moves. +$62 index of the speed (faster with Y), +$5C time to the next shot, +$5E time between two ================ */
static void steer_sight(u16 o)                  /* $B2F471 */
{
    u16 pad = PadHeld;
    OBJ_XTARGET(o) = !(pad & (PAD_LEFT | PAD_RIGHT)) ? 0 : pad & PAD_RIGHT ? own(OBJ_62(o)) : negate(own(OBJ_62(o)));
    OBJ_YTARGET(o) = !(pad & (PAD_UP | PAD_DOWN)) ? 0 : pad & PAD_DOWN ? own(OBJ_62(o)) : negate(own(OBJ_62(o)));
    OBJ_62(o) = pad & PAD_Y ? 8 : 6;
    if (OBJ_5C(o) != 0) { OBJ_5C(o)--; return; }
    if (PadNew & (PAD_B | PAD_A)) { SceneStart++; OBJ_5C(o) = OBJ_5E(o); return; }
    if ((PadNew & PAD_START) && Fading != 0 && Fading < 0x100 && !(GameFlags & 0x2000)) GameFlags2 |= 0x10;            /* pause */
}
NATIVE(0xB2F44F, steered_sight, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    if (GameFlags & 1) return;
    ask_kong(0x2B);
    steer_sight(o);
    run_movement();
    if (OBJ_CONTACT_WORD(o) & 3) OBJ_YSPEED(o) = 0;
}

/* ================ type $1DC: the picture gets brighter, and then something is there ($2E6). +$5C counts down ================ */
static void brighten(u16 o)                     /* $B2F552 */
{
    u16 left = OBJ_5C(o), line = (left >> 1) - 5 - !(left & 1);
    SceneNow = minus(line) ? 0 : line;
    Tmp1E = 0xFE;
    cpu.a = 0x1F - left; cpu.x = 0x3C; cpu.y = 0x4B;
    original(0xBBC821, RTL);                    /* mixes a palette with white (probably) */
    MapFlags2 |= 0x200;
    SceneStart = 0x100;
}
static void brighten_ends(u16 o) { (void)o; spawn(0x2E6); remove_object(); }
static void after_light(u16 o)
{
    if (!minus(--W16((u16)(o + 0x5C)))) return;
    DmaAndHdma = 0x0601;
    brighten_ends(o);
}
/* `at` is the object, except in the turn that state 0 ends in: see there. The addresses wrap at 64 KiB */
static void light_stays(u16 at)
{
    if (!minus(--W16((u16)(at + 0x5C)))) return;
    Opened |= 0x20;
    W16((u16)(at + 0x38))++;
    W16((u16)(at + 0x5C)) = 0x40;
    after_light(at);
}
NATIVE(0xB2F4F1, map_light, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 3);
    if (state == 2) { after_light(o); return; }
    if (state == 1) { light_stays(o); return; }
    MapFlags |= 0x100;
    if (MapFlags2 & 0x100) { brighten_ends(o); return; }
    if (FrameCount & 3) return;
    if (OBJ_5C(o) < 0x20) brighten(o);
    if (!minus(--OBJ_5C(o))) return;
    OBJ_STATE(o)++;
    OBJ_5C(o) = 0x20;
    /* bug of the original: the next state takes the object from Y, and the palette routine has left something else there: a word elsewhere is counted down once */
    u16 y = cpu.y;
    ASSUME(y >= 0xFF00 || is_object(y));        /* what it leaves, seen so far: $FFFE */
    light_stays(y);
}

/* ================ type $1E0: lamps that go on one after the other, and the palette that then goes round. +$5C a bit for each, +$5E how many ================ */
static void turn_colors(void)
{
    enum { COLORS = 0x3180 };
    Tmp1A = W16(COLORS + 14);
    for (int at = 12; at >= 0; at -= 2) W16(COLORS + 2 + at) = W16(COLORS + at);
    W16(COLORS) = Tmp1A;
}
static void lamps_shine(u16 o)                  /* state 3 */
{
    (void)o;
    SceneStart++;
    if (!(FrameCount & 3)) turn_colors();
    if (SceneStart < 0x1C0) return;
    SceneWanted = 1;
    play_sound(0x462);
    remove_object();
    remove_other(held(SceneLine));
}
static void next_lamp(u16 o)                    /* state 2 */
{
    if (FrameCount & 0x1F) return;
    OBJ_5C(o) = OBJ_5C(o) >> 1 | 0x8000;
    u16 sound = OBJ_5E(o) + 0x665;
    play_sound(sound >= 0x669 ? sound + 3 : sound);
    OBJ_5E(o)++;
    if (OBJ_5C(o) != 0xFFFF) return;
    W16(0x073C) = 0;
    OBJ_STATE(o)++;
    spawn(0x32E);
    u16 shine = SceneLine = held(NewObject);
    find_colors(shine);
    copy_colors();
    SceneStart = 0x100;
    play_sound(0x679);
    lamps_shine(o);
}
NATIVE(0xB2F582, map_lamps, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0:
        OBJ_STATE(o)++;
        spawn_no_slot(0x330);
        if (!(MapFlags2 & 0x40)) break;
        original(0x80807E, RTL);                /* sets the random numbers aside (probably) */
        spawn_no_slot(0xD8);
        original(0x808081, RTL);
        break;
    case 1:
        if (SceneStart == 0) break;
        OBJ_STATE(o)++;
        FrameCount = 0;                         /* fall through */
    case 2: next_lamp(o); break;
    case 3: lamps_shine(o); break;
    default: ASSUME(!"a state of the table");
    }
}
NATIVE(0xB2F64E, map_trembles, OBJ, 0)          /* type $0BC: shakes, and at the end five sounds */
{
    static const u16 sounds[5] = { 0x37A, 0x40C, 0x50F, 0x629, 0x74F };
    enter_state();
    u16 o = CurObject;
    if (!(SceneStart & 0xFF00)) return;
    if (SceneStart < 0x180) { OWN_58(o) = next_random() & 0x0101; return; }
    for (int i = 0; i < 5; i++) play_sound(sounds[i]);
    remove_object();
}

/* ================ the end of the game ================ */

/* ---- type $364: the machine flies across the big picture and what is told goes on with its time. +$6A frames, +$54, +$56 the place before, +$2C, +$32 the place of the picture ---- */
static void swap_words(u16 a, u16 b) { u16 v = W16(a); W16(a) = W16(b); W16(b) = v; }
static void told_so_far(u16 o)                  /* $B2F703 */
{
    u16 time = ++OBJ_6A(o);
    bool leaves = !minus(time - 0x7000);
    if (!leaves) {
        if (time == 0x110) { set_animation(0x359); return; }
        if (time == 0x180) { OBJ_5C(held(ChoiceTexts)) = o; return; }
        if (time == 0x386) {
            OBJ_ORDER(o) = 0xE6;
            give_palette(o, 0xF2);
            set_animation(0x35A);
            return;
        }
        if (time == 0x500) { spawn(0x346); return; }
        leaves = !minus(time - 0x500) && (PadNew & (PAD_START | PAD_B | PAD_A));
    }
    if (leaves) original(0xB28603, RTS);        /* the picture gets dark, once */
}
static void leaves_smoke(u16 o)                 /* $B2F763: every fourth frame while it is low */
{
    if (!minus(OBJ_6A(o) - 0x170) || OBJ_Y(o) < 0x248) return;
    if (OBJ_5C(o) == 0) {
        if (spawn(0x334)) {
            bool carry = minus(Random1);        /* the random number leaves its highest bit in the carry flag */
            OBJ_X(held(NewObject)) += (next_random() & 0x3F) + carry;
        }
        OBJ_5C(o) = 4;
    }
    OBJ_5C(o)--;
}
static void move_picture(u16 o)                 /* $B2F797 */
{
    OWN_54(o) = OBJ_X(o);
    OWN_56(o) = OBJ_Y(o);
    OBJ_X(o) = OWN_2C(o);
    OBJ_Y(o) = OBJ_32(o);
    run_movement();
    swap_words(o + 0x12, o + 0x2C);
    swap_words(o + 0x16, o + 0x32);
}
static u16 picture_place(u16 at, u16 camera, u16 middle) { return negate(at - camera - middle - (at < camera)); }
static void to_carrier(u16 o) { u16 a = held(OBJ_5C(o)); OBJ_X(o) = OBJ_X(a); OBJ_Y(o) = OBJ_Y(a); }       /* $B2F881 */
static void animate_and_move(void) { animate(); run_movement(); }
NATIVE(0xB2F691, end_machine, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0:
        OBJ_STATE(o)++;
        OWN_54(o) = OWN_2C(o) = OBJ_X(o);
        OWN_56(o) = OBJ_32(o) = OBJ_Y(o);
        GameFlags &= 0x7FFF;
        W16(0x00BC) = 0;                        /* fall through */
    case 1:
        told_so_far(o);
        leaves_smoke(o);
        move_picture(o);
        PictureX = picture_place(OBJ_X(o), CameraX, 0x7F);
        PictureY = picture_place(OBJ_Y(o), CameraY, 0x99);
        animate();
        break;
    case 2: to_carrier(o); animate_and_move(); break;
    case 3:
        if (OBJ_MOVEMENT(o) == 0) OBJ_Y(o) = OBJ_Y(held(OBJ_5C(o))) - 0x30;
        animate_and_move();
        break;
    default: ASSUME(!"a state of the table");
    }
}

/* ---- type $120: hangs below the machine (+$5C) and pulls it down; then things fly ($33A-$340) ---- */
static void lets_go(u16 o)                      /* $B2F84B */
{
    play_sound_now(0x77B);
    spawn(0x33A);
    spawn(0x33C);
    spawn(0x33E);
    OBJ_5C(held(NewObject)) = OBJ_5C(o);
    spawn(0x340);
    OBJ_5C(held(NewObject)) = OBJ_5C(o);
}
static void hangs_and_waits(u16 o)
{
    if (--OWN_50(o) == 0) { play_sound_now(0x57A); W16(0x044A) = 0; }
    u16 machine = held(OBJ_5C(o));
    if (machine == 0) { if (!(FrameCount & 0x1F)) play_sound_now(0x648); return; }
    OBJ_X(o) = OBJ_X(machine);
    if (OBJ_MOVEMENT(o) == 0) {
        OBJ_STATE(o) = 1;
        OBJ_MOVEMENT(machine) = 0x108;
        OBJ_64(machine) = 0x202;
        OBJ_YTARGET(machine) = OBJ_66(machine) = 0x80;
        OBJ_5E(machine) = 0x250;
        OBJ_5E(o) = 0x1E0;
    }
    just_move();
}
static void hangs_on(u16 o)
{
    u16 machine = held(OBJ_5C(o));
    OBJ_X(o) = OBJ_X(machine);
    OBJ_Y(o) = OBJ_32(machine) + 0x30;
    if (OBJ_5E(o) != 0) {
        u16 speed = OBJ_XTARGET(machine) - 8;
        OBJ_XTARGET(machine) = minus(speed) ? 0 : speed;
        if (--OBJ_5E(o) == 0) lets_go(o);
    }
    just_move();
}
NATIVE(0xB2F7BE, end_hanger, OBJ, 0)
{
    enter_state();
    ASSUME(state_index() < 2);
    if (cpu.x == 0) hangs_and_waits(CurObject); else hangs_on(CurObject);
}

/* ---- type $368: flies to and fro ($140 pixels a turn, probably), with one who sits in it (+$5C) and one who hangs on it (+$5E, state 3) ---- */
static void flier_flies(u16 o)
{
    if (!minus(--OWN_4C(o))) return;
    if (!(next_random() & 0x3F)) play_sound_now(0x767);
    if (minus(OBJ_XTARGET(o))) OBJ_ATTR(o) |= ATTR_FLIP_X; else OBJ_ATTR(o) &= ~ATTR_FLIP_X;
    just_move();
    animate();
}
static void flier_begins(u16 o)
{
    OBJ_STATE(o)++;
    run_movement();
    OBJ_X(o) += 0xE0;
    W16(0x073C) = W16(0x074C) = 0;
    spawn(0x344);
    u16 rider = held(NewObject);
    OBJ_5C(rider) = o;
    spawn(0x348);
    u16 hanger = held(NewObject);
    OBJ_5C(hanger) = o;
    OBJ_5E(hanger) = rider;
    flier_flies(o);
}
static void all_away(u16 o)                     /* $B2F962: the last turn: gone; two others come */
{
    play_sound(0x64F);
    play_sound(0x750);
    remove_other(held(OBJ_5C(o)));
    play_sound_now(0x500);
    remove_other(held(OBJ_5E(o)));
    spawn(0x368);
    u16 first = NewObject;
    spawn_two_slots(0x36A);
    OBJ_5C(held(NewObject)) = first;
    remove_object();
}
static void hanger_hangs(u16 o)                 /* state 3: turns with the flier, and then the flier waits and turns back */
{
    to_carrier(o);
    u16 flier = OBJ_5C(o);
    OBJ_X(o) += minus(OBJ_XTARGET(flier)) ? 0x38 : (u16)-0x38;
    if ((OBJ_ATTR(o) ^ OBJ_ATTR(flier)) & ATTR_FLIP_X) {
        play_sound_now(0x566);
        OWN_4C(flier) = 0x100;
        OBJ_XTARGET(flier) = minus(OBJ_XTARGET(flier)) ? (u16)-0x140 : 0x140;
        u16 turn = (OWN_4E(o) - 2) & 3;
        if (turn == 0) OBJ_XTARGET(flier) <<= 1;
        set_animation(0x35F + turn);
        if (--OWN_4E(o) == 0) { all_away(o); return; }
        OBJ_ATTR(o) ^= ATTR_FLIP_X;
    }
    animate();
}
NATIVE(0xB2F88E, end_flier, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0: flier_begins(o); break;
    case 1: flier_flies(o); break;
    case 2: to_carrier(o); OBJ_ATTR(o) = merge(OBJ_ATTR(o), OBJ_ATTR(OBJ_5C(o)), ATTR_FLIP_X); animate(); break;
    case 3: hanger_hangs(o); break;
    default: ASSUME(!"a state of the table");
    }
}

/* ---- type $0C0: five things in a row ($374-$37C), and the Kongs who are carried ---- */
static void take_along(u16 o, u16 thing)        /* $B2FA6E */
{
    OBJ_X(thing) = OBJ_X(o);
    OBJ_Y(thing) = OBJ_Y(o);
    OBJ_ATTR(thing) = merge(OBJ_ATTR(thing), OBJ_ATTR(o), 0x7000);
}
NATIVE(0xB2FA6E, end_take_along, RTS, X | Y) { take_along(held(cpu.y), held(cpu.x)); }

NATIVE(0xB2F9B4, end_carrier, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 3);
    if (state == 0) {
        OBJ_STATE(o)++;
        W16(0x60) = 5;
        for (W16(0x62) = 0x374; W16(0x60) != 0; W16(0x60)--) { W16(0x62) += 2; spawn_no_slot(W16(0x62) - 2); }
        return;
    }
    if (state == 1) {
        take_along(o, held(ActiveKong));
        take_along(o, held(OtherKong));
        if (OBJ_MOVEMENT(o) == 0) leave_by_air();
    }
    just_move();
    animate();
}

/* ---- type $370: with two more pictures (+$60, +$62) that go through the same animation. +$5E its first animation; theirs: +$5E first picture, +$64 a byte of order for each ---- */
static u16 part(u16 o, u16 number, u16 orders)
{
    spawn(number);
    u16 p = held(NewObject);
    OBJ_5E(p) = OBJ_FRAME(p);
    OBJ_64(p) = orders;
    (void)o;
    return p;
}
static void part_follows(u16 o, u16 p)          /* $B2FA58 */
{
    u16 step = OBJ_ANIMATION(o) - OBJ_5E(o);
    ASSUME(OBJ_64(p) >= 0xFA00);
    OBJ_ORDER(p) = b2b(step + OBJ_64(p));
    u16 twice = Tmp1A = step << 1;
    u32 tenfold = (u16)(twice << 2) + twice;    /* a carry of this sum gets into the next one */
    OBJ_FRAME(p) = tenfold + (tenfold >> 16) + OBJ_5E(p);
    take_along(o, p);
}
NATIVE(0xB2F9FE, end_with_parts, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 3);
    if (state == 0) { if (--OWN_4C(o) != 0) return; OBJ_STATE(o)++; }
    if (state < 2) {
        OBJ_STATE(o)++;
        OBJ_5E(o) = OBJ_ANIMATION(o);
        OBJ_60(o) = part(o, 0x364, 0xFA96);
        OBJ_62(o) = part(o, 0x366, 0xFA9E);
    }
    run_movement();
    animate_keep_state();
    part_follows(o, held(OBJ_60(o)));
    part_follows(o, held(OBJ_62(o)));
}

/* ---- type $0CC: looks after the Kong, 3 pixels to each side of its place: +$5C, +$5E left and right, +$60, +$62 above and below ---- */
NATIVE(0xB2FAA6, map_looks_after_kong, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    ASSUME(state_index() < 2);
    if (cpu.x == 0) {
        OBJ_5C(o) = OBJ_X(o) - 3;
        OBJ_5E(o) = OBJ_5C(o) + 6;
        OBJ_60(o) = OBJ_Y(o) - 3;
        OBJ_62(o) = OBJ_60(o) + 6;
        OBJ_STATE(o)++;
    }
    u16 kong = held(ActiveKong);
    OBJ_XTARGET(o) = (OBJ_X(kong) - OBJ_X(o)) << 1;
    OBJ_YTARGET(o) = (OBJ_Y(kong) - OBJ_Y(o)) << 1;
    OWN_54(o) = OBJ_X(o);
    OWN_56(o) = OBJ_Y(o);
    run_movement();
    if (OBJ_X(o) < OBJ_5C(o) || OBJ_X(o) >= OBJ_5E(o)) OBJ_X(o) = OWN_54(o);
    if (OBJ_Y(o) < OBJ_60(o) || OBJ_Y(o) >= OBJ_62(o)) OBJ_Y(o) = OWN_56(o);
}
NATIVE(0xB2FB18, map_does_nothing, OBJ, 0) { }  /* type $1A0 */
