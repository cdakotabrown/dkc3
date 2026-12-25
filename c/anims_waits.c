/* Routines of the animation scripts, part 10: the waits, command $80 ($B9A96D-$B9BA79, 23 routines between those of the other parts). docs/anims.md
 * A wait asks one thing. It does not return to the script's reader but jumps to one of its two ways out: $B9A1B0, the script goes on behind the
 * command, or $B9A1B7, the time left becomes 0 and the step ends, so that the same command is asked again at the next step. In C it is a
 * question with an answer, and the reader (run_script() in c/engine_anim.c) does what follows. So no NATIVE line stands here: the waits are
 * compared as a part of the reader's routines ($B9A101 animate and the ones that begin an animation).
 * When the script waits, the carry flag goes on to whoever called animate(): `answer->carry` is what the original's comparison leaves. */
#include "anims.h"
#include "anims_waits.h"
#include "engine.h"
#include "kernel.h"
#include "world.h"

enum { GROUND_NOW = 0x0001, STANDS_NOW_OR_BEFORE = 0x0101, ON_OBJECT_BEFORE = 0x1000, TILE_NOT_GROUND = 0x0800, NEAR = 0x48, OWNER_READY = 0x0B };
#define CameraSetRiding  W8(0x0473)         /* high byte of CameraSets: which CAMERA_SET on or as an animal */
#define Told15FE         W16(0x15FE)        /* bank $B2's scene sets it ($B28FFB, $B2901D); taken here */

/* an object that a field names, or 0: then the original reads the first words of memory */
static u16 named_by(u16 a) { ASSUME(a == 0 || has_block(a)); return a; }

static bool below(u16 a, u16 b) { return (u16)(a - b) & 0x8000; }           /* cmp, bmi */

/* $B9A9CB: nearly down: it stood on an object, or water or ground is less than NEAR pixels below it */
static bool near_ground_or_water(u16 o)
{
    if (OBJ_CONTACT_WORD(o) & ON_OBJECT_BEFORE) return true;
    if ((u16)(WaterY - OBJ_Y(o)) < NEAR) return true;
    if ((TileHere & TILE_NOT_GROUND) || (OBJ_GROUND_Y(o) & 0x8000)) return false;
    u16 height = OBJ_GROUND_Y(o) - OBJ_Y(o);
    return (height & 0x8000) || below(height, NEAR);
}

/* $B9B3D2: just above the ground the Kong goes into state $6B: it falls straight on, and the camera changes */
static void begin_state_6b(u16 o)
{
    OBJ_STATE(o) = STATE_6B;
    OBJ_XSPEED(o) = 0;
    OBJ_MOVEMENT(o) = 0;
    gravity_falling();
    normal_fall_max();
    CameraSetRiding = 0x10;
    camera_normal();
}

/* $B9B6B4: by chance. 1 time in 64 the script goes on 3 bytes further, else 1 time in 64 it just goes on; else the object shows the picture
 * that fits the animation of the object in its +5C, `first` being the one for animation 0 (five_times_its_animation(), c/anims_things.c). */
static bool by_chance(u16 o, u16 first, WaitAnswer *answer)
{
    Tmp1E = first;
    u16 number = next_random();
    if (!(number & 0x003F)) { answer->at += 3; return true; }
    if (!(number & 0x3F00)) return true;
    u32 picture = (u32)five_times_its_animation(o) + first;
    OBJ_FRAME(o) = picture;
    answer->carry = picture > 0xFFFF;
    return false;
}

bool wait_is_over(u16 routine, u16 o, WaitAnswer *answer)
{
    answer->carry = false;                          /* as the reader enters the routine; only comparisons change it */
    switch (routine) {
    case 0xA96D: return !((OBJ_YSPEED(o) + 0x0100) & 0x8000);                     /* it rises slower than a pixel a frame, or falls */
    case 0xA97B: return !(answer->carry = o == Carried);                          /* it is not carried */
    case 0xA99A: {                                                                /* it stands, now or before, or is below the picture */
        u16 y = OBJ_Y(o) - CameraY;
        answer->carry = y >= 0x00F0;
        return (OBJ_CONTACT_WORD(o) & STANDS_NOW_OR_BEFORE) || !below(y, 0x00F0);
    }
    case 0xA9B3: return !(OBJ_YSPEED(o) & 0x8000);                                /* it does not rise */
    case 0xA9BA: case 0xB883: return OBJ_YSPEED(o) & 0x8000;                      /* it rises ($B9B883: no script names it) */
    case 0xA9C1: case 0xB879: return OBJ_CONTACT_WORD(o) & GROUND_NOW;            /* it stands on ground */
    case 0xA9CB: answer->carry = true; return near_ground_or_water(o);
    case 0xA9F5: {                                                                /* the partner is not thrown up any more */
        u16 state = OBJ_STATE(other_kong());
        return !(answer->carry = state == STATE_THROWN || state == STATE_THROWN_HEAVY);
    }
    case 0xAA6C:                                                                  /* slower than a pixel a frame to either side */
        OBJ_ANIM_FLAGS(o) &= ~0x0002;
        return !(answer->carry = (u16)(OBJ_XSPEED(o) + 0x0100) >= 0x0200);
    case 0xAD9E: return Carried == 0;                                             /* nothing is carried */
    case 0xB08A: {                                                                /* the partner sits on the shoulders: it is put there, and all move again */
        u16 state = OBJ_STATE(other_kong());
        answer->carry = state >= STATE_ON_SHOULDERS;
        if (state != STATE_ON_SHOULDERS) return false;
        carry_partner();
        unfreeze();
        return true;
    }
    case 0xB3D2:
        answer->carry = true;
        if (OBJ_GROUND_BELOW(o) >= 0x0010) return false;
        begin_state_6b(o);
        return true;
    case 0xB582: return (OBJ_68(o) & 0x0003) == 0x0003;                           /* both signals have come */
    case 0xB662: return by_chance(o, 0x1135, answer);                             /* Kong 1's pictures */
    case 0xB68B: return by_chance(o, 0x1987, answer);                             /* Kong 2's */
    case 0xB85B: return !(OBJ_YSPEED(o) & 0x8000) || OBJ_YSPEED(o) >= 0xFE00;     /* it rises by two pixels a frame at most, or falls */
    case 0xB8FF: { bool told = Told15FE != 0; Told15FE = 0; return told; }
    case 0xB94D: return OBJ_5E(o) != 0;
    case 0xB9C4: return ++CarryFlags & 0x4000;                                    /* counted up from $8000 (carry_begins, $B9B9D2) or whatever was there */
    case 0xBA29:
        /* With +5C = 0 the original runs on into $B9BA37, which ends with `rts` where only a jump leaves the reader's stack in order: the
         * script's place is taken for a return address, and the processor goes on in unused space ($B947C2 for animation $180, the only one
         * with this wait). A game that got there would be over, so it does not. +5C is the object that it belongs to. */
        ASSUME(OBJ_5C(o) != 0);
        return OBJ_5E(o) != 0;
    case 0xBA6A: {                                                                /* the owner, in +4A, has come so far */
        u16 state = OBJ_STATE(named_by(OBJ_ANIM_FLAGS(o)));
        answer->carry = state >= OWNER_READY;
        return state == OWNER_READY;
    }
    default: ASSUME(!"one of the routines that command $80 names"); return false;
    }
}
