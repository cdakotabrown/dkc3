/* The objects of the screens before the game, $B28F5C-$B2935B: nine types whose routines lie beside the screens' own code (c/sound_intro.c).
 * docs/sound.md, "The objects of the screens". Which screen makes which type is read from the screens' setups and the fields they fill; what each
 * one shows was not looked at in pictures ("probably"). */
#include "game.h"
#include "object.h"
#include "engine_anim.h"
#include "engine_programs.h"
#include "world.h"
#include "sound.h"
#include "boot.h"
#include "screens.h"

#define ARRIVED(i)       W16(0x15FE + (i) * 2)  /* 1: letter i of the title has arrived (draw_letter() in c/sound_intro.c sets it; who clears it was not looked for) */
#define ThrowStage       W16(0x1602)            /* the first picture: 0 the two riders sit, 1 the first one is thrown off, 2 the second one, 3 both are off.
                                                   The same word as ARRIVED(2): the two screens are never there together */
#define Landings         W16(0x7EA15A)          /* the first picture: how often the falling one has come down, up to 2 */
#define Carrier          W16(0x7EA15C)          /* the first picture: the object that the two riders sit on (setup_first_picture()) */
#define HandleDown       W16(0x7EA35A)          /* the title: 1 = the hanging part of the right side has come down as far as it goes (nobody was seen to read it here) */

enum { SINES_256 = 0xB9F278 /* 256 words: 256 * sine */, SEATS = 0xB29073 /* for each picture of the carrier, from $800A on: bytes, the seat's y and x */ };

/* what the loop hands to a type's routine: the object in $70 and in Y, its state * 2 in X */
static u16 me(void) { ASSUME(cpu.y == CurObject && is_object(CurObject)); return CurObject; }
/* an object that this one follows: the screen's setup wrote its address */
static u16 followed(u16 a) { ASSUME(is_object(a)); return a; }
static u16 sine_256(u16 angle) { return rom16(SINES_256 + (angle & 0xFF) * 2); }

/* $B2903B, $B29057: a step by the speed, without ground or gravity. Only the fraction's high byte takes part, its low byte stays. */
static void step_x(u16 o)
{
    u16 fraction = OBJ_X_FRACTION(o) + (u16)(OBJ_XSPEED(o) << 8);
    bool carry = fraction < OBJ_X_FRACTION(o);
    OBJ_X_FRACTION(o) = fraction;
    OBJ_X(o) += (s8)(OBJ_XSPEED(o) >> 8) + carry;
}
static void step_y(u16 o)
{
    u16 fraction = OBJ_Y_FRACTION(o) + (u16)(OBJ_YSPEED(o) << 8);
    bool carry = fraction < OBJ_Y_FRACTION(o);
    OBJ_Y_FRACTION(o) = fraction;
    OBJ_Y(o) += (s8)(OBJ_YSPEED(o) >> 8) + carry;
}
NATIVE(0xB2903B, step_x, RTS, X) { ASSUME(cpu.x < 0x1F00); step_x(cpu.x); }
NATIVE(0xB29057, step_y, RTS, X) { ASSUME(cpu.x < 0x1F00); step_y(cpu.x); }

/* ---- the title ------------------------------------------------------------------------------------------- */

/* $B28F5C, type $214: one at each side of the title (the right one is mirrored). It sways with the picture's scrolling: both of its places come
 * from sines of CameraYLessOne, a quarter turn apart. */
static void sway_with_picture(void)
{
    u16 o = me();
    u16 y = ((u16)(sine_256(CameraYLessOne + 0x80) + 0x100) >> 4) + 0x3A;
    u16 x = ((u16)(sine_256(CameraYLessOne + 0xC0) + 0x100) >> 7) + 0x10;
    W16(0x1A) = y; W16(0x1C) = x;               /* scratch */
    if (OBJ_ATTR(o) & ATTR_FLIP_X) {
        OBJ_X(o) = x + 0xDE;
        OBJ_Y(o) = (u16)~y + 0x94;
    } else {
        OBJ_X(o) = x;
        OBJ_Y(o) = y;
    }
}
NATIVE(0xB28F5C, sway_with_picture, OBJ, 0) { sway_with_picture(); }

/* $B290AC, type $210: hangs below one of those (its address is in +$10, where others have the fraction of X). It falls by its own speed and is held
 * $27 below the right one, $3C below the left one. */
static void hang_below(void)
{
    animate();
    ASSUME(cpu.x < 0x1F00);                     /* X as Animate leaves it: the object itself, as long as its script calls nothing that changes X */
    step_y(cpu.x);
    u16 o = CurObject;
    u16 holder = followed(W16(o + 0x10));
    bool right = OBJ_ATTR(o) & ATTR_FLIP_X;
    u16 lowest = OBJ_Y(holder) + (right ? 0x27 : 0x3C);
    W16(0x1A) = lowest;                         /* scratch */
    if ((s16)(lowest - OBJ_Y(o)) < 0) {
        OBJ_Y(o) = lowest;
        if (!right) HandleDown = 1;
    }
    OBJ_X(o) = OBJ_X(holder);
}
NATIVE(0xB290AC, hang_below, OBJ, 0) { hang_below(); }

/* $B28FC6, type $DC: nothing. $B28FC9, type $44: only its animation. */
NATIVE(0xB28FC6, title_idle, OBJ, 0) { }
static void only_animate(void) { animate(); }
NATIVE(0xB28FC9, only_animate, OBJ, 0) { only_animate(); }

/* ---- the first picture -------------------------------------------------------------------------------------- */

/* $B28FD0, type $F0: falls and comes down at y = $C0, with a sound for the first, the second and every later landing. Each landing sets
 * ARRIVED(0), from the third on also ARRIVED(1). (Nothing on the first picture was seen to read them; probably this type belongs to the title.) */
static void fall_and_land(void)
{
    u16 o = CurObject;
    ASSUME(o < 0x1F00);
    step_x(o);
    step_y(o);
    if (OBJ_Y(o) >= 0xC0) {
        if (OBJ_YSPEED(o) >= 0x0100) {
            if (Landings >= 2) {
                play_effect_if_free(0x0764);
                ARRIVED(0) = 1;
                ARRIVED(1) = 1;
            } else {
                play_effect_if_free(Landings == 0 ? 0x0762 : 0x0763);
                Landings++;
                ARRIVED(0) = 1;
            }
        }
        OBJ_Y(o) = 0xC0;
        OBJ_YSPEED(o) = 0;
        OBJ_XSPEED(o) = 0;
    }
    OBJ_YSPEED(o) += 0x80;
    animate();
}
NATIVE(0xB28FD0, fall_and_land, OBJ, 0) { fall_and_land(); }

/* $B290F8 (type $218) and $B29167 (type $21C): the two riders. While ThrowStage is 0 each sits on the carrier, at the seat of the carrier's
 * picture, 12 to the right and to the left of it. At stage 1 the first one is thrown off (up with $900, to the right with $300), at stage 2 the
 * second one (up with $D00); from then on they fall. */
static void ride_or_fly(u16 my_stage, u16 up, s16 beside)
{
    animate();
    u16 o = CurObject;
    ASSUME(o < 0x1F00);
    OBJ_YSPEED(o) += 0x40;
    if (ThrowStage != 0) {
        if (ThrowStage == my_stage) {
            OBJ_XSPEED(o) = 0x0300;
            OBJ_YSPEED(o) = -up;
            ThrowStage = my_stage + 1;
        }
        step_x(o);
        step_y(o);
        return;
    }
    u16 carrier = followed(Carrier);
    u16 seat = OBJ_FRAME(carrier) - 0x800A;
    ASSUME(seat < 0x38);                        /* the table has $39 bytes, up to the routine behind it ($B290AC) */
    OBJ_X(o) = mem8(SEATS + 1 + seat) + OBJ_X(carrier) + beside;
    OBJ_Y(o) = mem8(SEATS + seat) + OBJ_Y(carrier) - 0x6D;
}
NATIVE(0xB290F8, first_rider, OBJ, 0)  { ride_or_fly(1, 0x0900, 12); }
NATIVE(0xB29167, second_rider, OBJ, 0) { ride_or_fly(2, 0x0D00, -12); }

/* ---- the scene with the Kong -------------------------------------------------------------------------------- */

/* The scene's objects wait (+$5E frames), move by their program to where they belong, and stay. A button (START_BUTTON) puts them there at once. */
enum { WAITS = 0, COMES = 1, STAYS = 2 };
static unsigned scene_state(void) { ASSUME(cpu.x % 2 == 0 && cpu.x / 2 <= STAYS); return cpu.x / 2; }         /* the tables $B292DE and $B29325 have three entries */
static void wait_to_come(u16 o) { if (--OBJ_5E(o) == 0) OBJ_STATE(o)++; }
static void stay(u16 o) { OBJ_STATE(o) = STAYS; OBJ_MOVEMENT(o) = 0; }

/* $B292BE, type $FC: comes from the left to x = +$5C */
static void come_from_left(void)
{
    u16 o = me();
    unsigned state = scene_state();
    if (StartFlags & START_BUTTON) {
        OBJ_X(o) = OBJ_5C(o);
        stay(o);
        state = STAYS;
    }
    switch (state) {
    case WAITS: wait_to_come(o); break;
    case COMES:
        if (OBJ_5C(o) >= OBJ_X(o)) {            /* not yet (or just) there: it is put there, and its program moves it once more */
            OBJ_X(o) = OBJ_5C(o);
            OBJ_MOVEMENT(o) = 0;
            OBJ_STATE(o)++;
        }
        move_by_program();
        break;
    }
}
NATIVE(0xB292BE, come_from_left, OBJ, 0) { come_from_left(); }

/* $B29305, type $19C: falls in and bounces; its place at the end is y = +$6A. +$4C counts the times it has gone up again (bit 15: on its way
 * up): a sound for the first and another for the second. */
static void fall_in(void)
{
    u16 o = me();
    unsigned state = scene_state();
    if (StartFlags & START_BUTTON) {
        OBJ_Y(o) = OBJ_6A(o);
        stay(o);
        state = STAYS;
    }
    switch (state) {
    case WAITS: wait_to_come(o); break;
    case COMES:
        if (!(OBJ_YSPEED(o) & 0x8000)) OBJ_4C(o) &= 0x7FFF;
        else if (!(OBJ_4C(o) & 0x8000)) {
            u16 count = OBJ_4C(o) += 0x8001;    /* one more, and "on its way up" */
            if (count == 0x8002) queue_effect(0x0679);
            else if (count < 0x8002) queue_effect(0x0670);
        }
        move_by_program();
        break;
    }
}
NATIVE(0xB29305, fall_in, OBJ, 0) { fall_in(); }
