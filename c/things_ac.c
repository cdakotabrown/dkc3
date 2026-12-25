/* Three types whose code lies in bank $AC: a picture whose colours go round ($0C8), what falls in the last laboratory ($4B8), and the arms that turn with the picture of the boss
 * ($478). $ACB000-$ACB29C. docs/things.md */
#include "things.h"

#define StepX      W16(0x1B83)                  /* what the boss moves in this frame: c/things_machine.c */
#define StepY      W16(0x1B85)
#define Barrel     W16(0x1BB1)
#define LabBoss    W16(0x1BBD)
#define Jet        W16(0x1BBF)
#define OWN_20(o)  W16((o) + 0x20)
#define OWN_2C(o)  W16((o) + 0x2C)
#define OWN_54(o)  W16((o) + 0x54)
#define OWN_56(o)  W16((o) + 0x56)
static inline u8  acb(u16 a) { return mem8(0xAC0000 | a); }

/* ---- type $0C8: 12 colours at $7EA1AE that are read from a list, each time one further; $7EA1C8: how far ---- */
static void queue_turning_colors(void)
{
    ASSUME(PaletteAdded < 0x10);
    u16 at = 0x06FC + PaletteAdded * 4;
    W16(at) = W16(0x04F1);
    W16(at + 2) = W16(0x04F3);
    PaletteAdded = (PaletteAdded + 1) & 0x0F;
}
NATIVE(0xACB059, queue_turning_colors, RTS, 0) { queue_turning_colors(); }
NATIVE(0xACB000, map_colors_go_round, OBJ, 0)
{
    enum { COLORS = 0xA1AE, STEP = 0xA1C8, LIST = 0xB073 };
    enter_state();
    ASSUME(state_index() < 2);
    if (cpu.x == 0) { animate(); return; }
    if (FrameCount & 3) return;
    ASSUME(W16(STEP) < 12);
    W16(0x04F3) = (((OBJ_ATTR(CurObject) & 0x0E00) << 3) + 0x8100) | 0x7E;
    W16(0x04F1) = 0xA1AA;
    queue_turning_colors();
    W16(STEP) = W16(STEP) + 1 == 12 ? 0 : W16(STEP) + 1;
    cpu.db = 0xAC;                              /* stays so */
    for (u16 i = 0; i < 24; i += 2) W16(COLORS + i) = mem16(0xAC0000 | (LIST + W16(STEP) * 2 + i));
}

/* ---- type $4B8: hangs $2D frames, then falls on the boss or his jet, or lands beside them, and is thrown back. +$5C wait ---- */
static void in_front_while_down(u16 o) { if (!minus(OBJ_YSPEED(o))) OBJ_ATTR(o) = merge(OBJ_ATTR(o), 0x2000, 0x3000); }
static void falls_on_boss(u16 o)
{
    if (touches(held(Jet))) W16(held(LabBoss) + 0x3C) = 0x18;               /* the jet: the boss is hit (probably) */
    else if (!touches(held(LabBoss)) && OBJ_Y(o) < 0x17B) { run_movement(); return; }
    OBJ_62(o) = random_below(2, true) ? 0x1C3 : 0x239;
    OBJ_64(o) = 0x174;
    OBJ_MOVEMENT(o) = 0x1A;
    OBJ_STATE(o)++;
    in_front_while_down(o);
}
NATIVE(0xACB0A1, falling_part, OBJ, 0)
{
    enter_state();
    u16 o = CurObject;
    switch (state_index()) {
    case 0: OBJ_5C(o) = 0x2D; OBJ_STATE(o)++;   /* fall through */
    case 1:
        if (--OBJ_5C(o) != 0) break;
        OBJ_VISIBLE(o) = 0;
        OBJ_YSPEED(o) = 0x300;
        OBJ_STATE(o)++;
        break;
    case 2: falls_on_boss(o); break;
    case 3:
        if (run_movement()) {
            BossFlags |= 0x10;
            original(0xB58042, RTL);            /* set_barrel_wait() */
            Barrel = 0;
            remove_object();
        } else in_front_while_down(o);
        break;
    default: ASSUME(!"a state of the table");
    }
}

/* ---- type $478: sits on the boss at a place that depends on his picture: 11 pictures of 5 frames from $3679 on. +$2C, +$32 the place on the ground ---- */
static void swap_words(u16 a, u16 b) { u16 v = W16(a); W16(a) = W16(b); W16(b) = v; }
static void sit_on_boss(u16 o, u16 picture)     /* $ACB1F2 */
{
    enum { PLACES = 0xB26F };                   /* X and Y, a byte with its sign each */
    OWN_54(o) = OBJ_X(o);
    OWN_56(o) = OBJ_Y(o);
    OBJ_X(o) = OWN_2C(o);
    OBJ_Y(o) = OBJ_32(o);
    u16 which = hw_divide(picture - 0x3679, 5, 0), at = PLACES + which * 2, boss = held(BossObject);
    ASSUME(which < 11);                         /* one of the 11 pictures: the list has no more, and far behind it the original reads the next bank */
    u16 x = sign_extend(acb(at));
    OBJ_X(o) = (OBJ_ATTR(o) & ATTR_FLIP_X ? negate(x) : x) + OBJ_X(boss);
    OBJ_Y(o) = sign_extend(acb(at + 1)) + OBJ_Y(boss) + OBJ_60(o);
    swap_words(o + 0x12, o + 0x2C);
    swap_words(o + 0x16, o + 0x32);
}
NATIVE(0xACB1F2, sit_on_boss, RTS, X) { sit_on_boss(this_object(), cpu.a); cpu.x = CurObject; }
NATIVE(0xACB1C2, boss_gives_way, RTL, 0)        /* called when all objects have run: a Kong who comes down on it makes the boss bob */
{
    u16 o = this_object();
    cpu.a = OBJ_68(o) = OBJ_68(o) << 8;
    original(0xBEC018, RTL);                    /* does somebody stand on it? -> NewObject */
    if (!cpu.c || minus(OBJ_YSPEED(held(NewObject)))) return;
    OBJ_68(o) |= 1;
    if (OBJ_68(o) >> 1) return;                 /* he stood there before */
    BobForce = 0x80;
    BobLimit = 0x200;
}
static void goes_with_boss(u16 o) { OWN_2C(o) += StepX; OBJ_32(o) += StepY; }                               /* $ACB25A */
static void arm_moves(u16 o)
{
    goes_with_boss(o);
    if (OBJ_64(o) != 0) defer_call(0xB1C2, 0xAC);
    if (OBJ_5E(o) != 0) {
        OBJ_FRAME(o) = OBJ_5E(o);
        OBJ_5E(o) = 0;
        animate();
    } else {
        animate();
        if (OBJ_FRAME(o) != OWN_20(o)) {        /* the new picture is shown one frame later */
            u16 next = OBJ_5E(o) = OBJ_FRAME(o);
            OBJ_FRAME(o) = OWN_20(o);
            sit_on_boss(o, next);
            return;
        }
    }
    sit_on_boss(o, OBJ_FRAME(o));
}
NATIVE(0xACB134, boss_arm, OBJ, 0)
{
    enter_state();
    u16 o = CurObject, state = state_index();
    ASSUME(state < 3);
    if (state == 0) { goes_with_boss(o); sit_on_boss(o, OBJ_FRAME(o)); return; }
    if (state == 1) { arm_moves(o); return; }
    original(0xB68015, RTL);                    /* area enemies: split_place() */
    sit_on_boss(o, OBJ_FRAME(o));
    OBJ_X(o) = OWN_2C(o);
    OBJ_Y(o) = OBJ_32(o);
    OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));    /* the next one was in the high byte */
    OBJ_64(o) = 0;
    bool right = OBJ_X(o) >= OBJ_X(held(ActiveKong));
    OBJ_ATTR(o) = merge(OBJ_ATTR(o), right ? ATTR_FLIP_X : 0, ATTR_FLIP_X);
    set_animation(OBJ_62(o));
}
