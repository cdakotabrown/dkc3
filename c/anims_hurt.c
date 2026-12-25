/* Routines of the animation scripts, part 4 ($B9AF9C-$B9B0C2): a Kong that is hurt or lost; the colours of a Kong. docs/anims.md */
#include "anims.h"
#include "engine_spawn.h"
#include "kernel.h"

/* A byte for each Kong: how its colours are changed: bit 0 and bit 1 (probably darker and frozen; the palette routine $BB975F reads
 * them). $1959 the active Kong's, $195A the other one's. The original works on words there. */
#define ActiveTint W16(0x1959)
#define OtherTint  W16(0x195A)
static void renew_active_colours(void) { original(0xBB8600, RTL); }
static void renew_other_colours(void)  { original(0xBB860F, RTL); }

/* $B9AF9C: makes the thing number $0A */
static void spawn_0a(void) { spawn(0x000A); }
NATIVE(0xB9AF9C, spawn_0a, RTS, 0) { spawn_0a(); }

/* $B9AFA4: sound $20 of the level's kind, in levels of kind 3 only */
static void sound_in_kind_3(void) { if (LevelKind == 3) level_sound(0x20); }
NATIVE(0xB9AFA4, sound_in_kind_3, RTS, 0) { sound_in_kind_3(); }

/* $B9AFB4: the hurt Kong begins to run about (state $37, animation $7E): it stands still first; +5E = where it is, +5C = 0 */
static void begin_hurt_run(u16 o)
{
    OBJ_STATE(o) = STATE_HURT_RUN;
    OBJ_XSPEED(o) = 0;
    OBJ_XTARGET(o) = 0;
    OBJ_YSPEED(o) = 0;
    OBJ_5E(o) = OBJ_X(o);
    OBJ_5C(o) = 0;
    begin_kong_animation(0x7E);
}
NATIVE(0xB9AFB4, begin_hurt_run, RTS, 0) { begin_hurt_run(script_object()); }

/* $B9AFCD: 7 pixels a frame upwards, 4 to the right wanted */
static void leap_away(u16 o) { OBJ_YSPEED(o) = 0xF900; OBJ_XTARGET(o) = 0x0400; }
NATIVE(0xB9AFCD, leap_away, RTS, 0) { leap_away(script_object()); }

/* $B9AFDF: the speed in y of a Kong that has fallen (its number $F8); $B9AFD8: the wanted speed in x is halved first */
static void fallen_bounce(u16 o) { OBJ_YSPEED(o) = constant(0x00F8); }
NATIVE(0xB9AFDF, fallen_bounce, RTS, 0) { fallen_bounce(script_object()); }
static void fallen_bounce_slower(u16 o) { OBJ_XTARGET(o) = asr(OBJ_XTARGET(o), 1); fallen_bounce(o); }
NATIVE(0xB9AFD8, fallen_bounce_slower, RTS, 0) { fallen_bounce_slower(script_object()); }

/* $B9AFE7: the active Kong is lost: the picture fades out (step 2), the level is being left (GF_LEAVING) for the reason $FFFF */
static void fade_out_lost(u16 o)
{
    if (o != ActiveKong) return;
    set_brightness(0x820F);
    GameFlags |= GF_LEAVING;
    LeaveReason = 0xFFFF;
}
NATIVE(0xB9AFE7, fade_out_lost, RTS, 0) { fade_out_lost(script_object()); }

/* $B9B000: is bit 15 clear in the flags of this Kong: KongFlags for the active one, TrailFlags for the other? */
static bool asks_flag_15_clear(u16 o) { return !((o == ActiveKong ? KongFlags : TrailFlags) & 0x8000); }
NATIVE(0xB9B000, asks_flag_15_clear, RTS, C) { cpu.c = asks_flag_15_clear(script_object()); }

/* $B9B015: this Kong's colours: bit 0 set, bit 1 clear. $B9B03C: bit 1 set, bit 0 clear. The colours are sent again. */
static void tint_1(u16 o)
{
    if (o != ActiveKong) { OtherTint = (OtherTint & 0xFFFD) | 0x0001; renew_other_colours(); }
    else                 { ActiveTint = (ActiveTint & 0xFFFD) | 0x0001; renew_active_colours(); }      /* never seen running */
}
NATIVE(0xB9B015, tint_1, RTS, 0) { tint_1(script_object()); }
static void tint_2(u16 o)
{
    if (o != ActiveKong) { OtherTint = (OtherTint & 0xFFFE) | 0x0002; renew_other_colours(); }
    else                 { ActiveTint = (ActiveTint & 0xFFFE) | 0x0002; renew_active_colours(); }      /* never seen running */
}
NATIVE(0xB9B03C, tint_2, RTS, 0) { tint_2(script_object()); }

/* $B9B063: its own colours again, and bit 15 of its flags is cleared. Bug of the original: for the active Kong, too, the bits of the
 * other Kong's byte are cleared (never seen running). */
static void tint_off(u16 o)
{
    OtherTint &= ~0x0003;
    if (o != ActiveKong) { TrailFlags &= ~0x8000; renew_other_colours(); }
    else                 { KongFlags &= ~0x8000; renew_active_colours(); }
}
NATIVE(0xB9B063, tint_off, RTS, 0) { tint_off(script_object()); }

/* $B9B0A2, after each step: once the Kong does not rise any more it hangs in the air (speed in y 0) and the animation gets slower by
 * $10 a step; at $80 the script goes on at $27FC and this routine ends */
static void slow_down_in_air(u16 o)
{
    if (OBJ_YSPEED(o) & 0x8000) return;
    OBJ_YSPEED(o) = 0;
    OBJ_ANIM_SPEED(o) -= 0x0010;
    if (OBJ_ANIM_SPEED(o) < 0x0081) { OBJ_ANIM_SCRIPT(o) = 0x27FC; OBJ_ANIM_ROUTINE(o) = 0; }
}
NATIVE(0xB9B0A2, slow_down_in_air, RTS, 0) { slow_down_in_air(script_object()); }

/* $B9B0BD: is a speed in x wanted? */
static bool asks_speed_wanted(u16 o) { return OBJ_XTARGET(o) != 0; }
NATIVE(0xB9B0BD, asks_speed_wanted, RTS, C) { cpu.c = asks_speed_wanted(script_object()); }
