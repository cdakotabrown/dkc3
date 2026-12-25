/* Platforms with a will of their own, and the bird that one can ride on ($B6BA29-$B6BB46, $B6C033-$B6C490). docs/enemies.md */
#include "enemies.h"

/* ---- $B6BA29: type 444, a platform that jumps from one place to another and back while somebody stands on it ----
 * +5C its X, +5E how far it jumps, +60 not 0: where a light shines meanwhile, +62, +64 the aim of the jump, +68 low byte: somebody stands on it (high byte: in the frame
 * before), +6A, +6C numbers of the jump */
enum { JUMPING_CARRIES = 0xBB10 };
#define LOADED(o) W8((o) + 0x68)

/* $B6BB10 */
static void jumping_platform_carries(void)
{
    u16 o = this_object();
    OBJ_68(o) <<= 8;
    if (stand_on_fixed_box(0x24) == RIDER_NONE) return;
    /* NewObject is the rider only when one has just landed; while riders merely stand there it is whoever was made or landed last, and the original
     * reads that one's speed. All 38 stores to NewObject in the ROM put an object's address there (X, Y, or a field that holds an object): read
     * from the listing, not each traced. Above $1FFF the original would read the ROM of the data bank instead. */
    ASSUME(NewObject < 0x2000);
    if (!minus(OBJ_YSPEED(NewObject))) OBJ_68(o) |= 1;
}
NATIVE(0xB6BB10, jumping_platform_carries, RTL, 0) { jumping_platform_carries(); }

/* $B6BB34, $B6BAF1, $B68450: in each state. The box is loaded for a contact that was taken out (probably) */
static void jumping_platform_frame(u16 o)
{
    if (!(OBJ_68(o) & 1)) load_hit_box();
    if (OBJ_60(o) != 0) {
        if (LOADED(o)) { LightFlags |= 0xC000; aim_light(OBJ_60(o)); }
        else { LightX = 0; LightY = 0; }
    }
    move_split_place_keep();
}
static void jumping_platform_shows(void)                    /* $B6BAA3 */
{
    if (leave_if_away()) return;
    defer_call(JUMPING_CARRIES, THIS_BANK);
    run_animation();
}
static void jumping_platform_jumps(u16 o, u16 aim)          /* $B6BA69 */
{
    OBJ_62(o) = aim;
    OBJ_58(o) = 0;
    OBJ_6A(o) = OBJ_6C(o);
    OBJ_64(o) = OBJ_Y(o);
    OBJ_STATE(o)++;
    play_level_sound(is_away() ? 0x2B : 0x2A);
    start_animation(0x27A);
}
static u16 other_place(u16 o) { return OBJ_5C(o) != OBJ_X(o) ? OBJ_5C(o) : OBJ_X(o) + OBJ_5E(o); }       /* $B6BA5E */

static void jumping_platform(u16 o, u16 state)
{
    if (state == 0) {
        OBJ_5C(o) = OBJ_X(o);
        OBJ_68(o) = 0;
        OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));
        split_place();
        return;
    }
    ASSUME(state <= 4);                                     /* NO_SUCH_STATE */
    jumping_platform_frame(o);
    switch (state) {
    case 1:                                                 /* jumps when somebody stands on it, and back when nobody does */
        OBJ_STATE(o) = 0x0101;
        if (LOADED(o)) jumping_platform_jumps(o, other_place(o));
        else if (OBJ_5C(o) != OBJ_X(o)) jumping_platform_jumps(o, OBJ_5C(o));
        else if (OBJ_ANIMATION(o) != 0x279) start_animation(0x279);
        break;
    case 2:
        break;
    case 3:                                                 /* in the air */
        if (OBJ_CONTACT_WORD(o) & 1) {
            OBJ_2C(o) = OBJ_62(o);
            OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));
            OBJ_MOVEMENT(o) = 0;
        }
        break;
    case 4:                                                 /* jumps all the time */
        OBJ_STATE(o) = 0x0401;
        jumping_platform_jumps(o, other_place(o));
        break;
    }
    jumping_platform_shows();
}
NATIVE(0xB6BA29, jumping_platform, OBJ, 0) { jumping_platform(entered_object(), entered_state()); }

/* ---- $B6C033: type 454, a bird ----
 * +18 the ground below it, +5C a place, +5E, +60 how far, +62 its speed, +64 how fast it falls, +66 how fast it brakes, +68 frames that it waits, +4C, +4E for the way up;
 * +6A, +6C numbers for its animation: how it holds itself (probably) */
enum { NO_GROUND = 0x7F00, BIRD_FALLS = 8, BIRD_LOOKS_AROUND = 1 };
static void bird_holds(u16 o, u16 a, u16 b) { OBJ_6C(o) = a; OBJ_6A(o) = b; }
static void bird_flaps(u16 o) { OBJ_64(o) = 0; bird_holds(o, 0x380, 7); }       /* $B6C31F */
NATIVE(0xB6C31F, bird_flaps, RTS, X | Y) { bird_flaps(known_object(cpu.x)); }
static void bird_speed_follows_facing(u16 o) { if (facing_differs(OBJ_ATTR(o), OBJ_62(o))) OBJ_62(o) = negate(OBJ_62(o)); }       /* $B6C32C */
NATIVE(0xB6C32C, bird_speed_follows_facing, RTS, X | Y) { bird_speed_follows_facing(known_object(cpu.x)); }

/* $B6C2C6: who lands on its back pushes it down; else it hurts */
static u16 bird_contact(u16 o)                              /* what it leaves in Y: see state 13 */
{
    u16 who;
    fixed_hit_box(0x29);
    KeepPlace++;
    if (kong_contact_who(8, 8, &who) >= KONG_BOUNCED) { OBJ_YSPEED(o) += 0x120; OBJ_Y(o) += 3; }
    else { load_hit_box(); kong_contact_who(0, 0, &who); }
    return who;
}
NATIVE(0xB6C2C6, bird_contact, RTS, X | Y) { this_object(); cpu.y = bird_contact(CurObject); cpu.x = CurObject; }
/* $B6C2AF */
static void bird_holds_as_it_flies(u16 o) { if (minus(OBJ_YTARGET(o))) bird_holds(o, 0x300, 8); else bird_holds(o, 0x180, -8); }
NATIVE(0xB6C2AF, bird_holds_as_it_flies, RTS, X) { bird_holds_as_it_flies(known_object(cpu.x)); }

static void bird_brakes(u16 o)
{
    u16 speed = OBJ_YSPEED(o) - OBJ_66(o);
    OBJ_YSPEED(o) = minus(speed) || speed < 0x80 ? 0x80 : speed;
    run_movement();
}
static void bird_goes_on(void) { run_movement(); leave_or_animate(); }

static void bird_falls(u16 o, u16 before)                   /* $B6C10D. `before`: its OBJ_GROUND_BELOW of the last frame, but see state 13 */
{
    run_movement();
    OBJ_YSPEED(o) += constant(0);
    limit_y_speed(o, OBJ_64(o));
    if (minus(before) && minus(before ^ OBJ_GROUND_BELOW(o))) OBJ_5E(o) = (u16)(OBJ_GROUND_Y(o) - OBJ_Y(o)) >> 1;       /* there is ground now */
    if (OBJ_GROUND_Y(o) != NO_GROUND && (u16)(OBJ_GROUND_Y(o) - OBJ_Y(o)) < OBJ_5E(o)) {                                /* half the way: it brakes */
        OBJ_66(o) = hw_divide(OBJ_YSPEED(o), OBJ_GROUND_Y(o) - OBJ_Y(o), 0);
        OBJ_XTARGET(o) = OBJ_62(o);
        bird_holds(o, 0x380, 12);
        OBJ_STATE(o)++;
    }
    leave_or_animate();
}

static void diving_bird(u16 o, u16 state)
{
    switch (state) {
    case 0:
        target_follows_facing(o);
        bird_flaps(o);
        OBJ_STATE(o)++;
        /* fall through */
    case BIRD_LOOKS_AROUND: {                               /* until its movement has turned it twice */
        u16 target = OBJ_XTARGET(o);
        run_movement();
        if (minus(target ^ OBJ_XTARGET(o)) && ++OBJ_64(o) == 2) OBJ_STATE(o)++;
        leave_or_animate();
        return;
    }
    case 2:                                                 /* back to +5C */
        if (!minus(OBJ_XSPEED(o) ^ OBJ_XTARGET(o)) && !minus((u16)(OBJ_X(o) - OBJ_5C(o)) ^ OBJ_XSPEED(o))) {
            OBJ_XTARGET(o) = 0;
            OBJ_STATE(o)++;
            bird_holds(o, 0x140, -10);
        }
        /* fall through */
    case 3:                                                 /* lands */
        run_movement_program(0x40);
        leave_or_animate();
        return;
    case 4:
        OBJ_66(o) = OBJ_68(o);
        OBJ_64(o) = hw_divide(OBJ_68(o), 0x1E, 0);
        OBJ_STATE(o)++;
        /* fall through */
    case 5:                                                 /* sits for +68 frames */
        if (--OBJ_66(o) == 0) { OBJ_STATE(o)++; bird_flaps(o); start_animation(0x287); }
        leave_or_animate();
        return;
    case 6:                                                 /* takes off */
        if (OBJ_ANIMATION(o) == 0x288) { OBJ_STATE(o) = BIRD_LOOKS_AROUND; OBJ_XTARGET(o) = OBJ_62(o); }
        leave_or_animate();
        return;
    case 7:
        OBJ_STATE(o)++;
        OBJ_XTARGET(o) = 0;
        OBJ_YSPEED(o) = OBJ_64(o);
        bird_speed_follows_facing(o);
        OBJ_ANIM_SPEED(o) = 0x280;
        bird_holds(o, 0x280, 0);
        /* fall through */
    case BIRD_FALLS:
        bird_falls(o, OBJ_GROUND_BELOW(o));
        return;
    case 9:
        bird_brakes(o);
        if ((OBJ_CONTACT_WORD(o) & 0x0101) == 0x0100) {     /* over an edge: falls again */
            OBJ_XTARGET(o) = half(OBJ_XTARGET(o));
            OBJ_STATE(o)--;
            bird_holds(o, 0x280, -6);
        }
        leave_or_animate();
        return;
    case 10:
        OBJ_STATE(o)++;
        OBJ_5C(o) = OBJ_X(o);
        OBJ_ANIM_SPEED(o) = 0x380;
        bird_holds(o, 0x380, 0);
        bird_speed_follows_facing(o);
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = OBJ_62(o);
        /* fall through */
    case 11:                                                /* flies +60 pixels to the right or +61 to the left */
        bird_contact(o);
        run_movement();
        if (!minus(OBJ_XTARGET(o) ^ OBJ_XSPEED(o))) {
            u16 way = minus(OBJ_XTARGET(o)) ? negate(sign_extend(swap_bytes(OBJ_60(o)))) : W8(o + 0x60);
            if (minus((u16)(way + OBJ_5C(o) - OBJ_X(o)) ^ OBJ_XTARGET(o))) {
                OBJ_XTARGET(o) = 0;
                OBJ_YSPEED(o) = 0;
                OBJ_CONTACT_WORD(o) = 0;
                OBJ_STATE(o)++;
                bird_holds(o, 0x580, 14);
            }
        }
        leave_or_animate();
        return;
    case 12:                                                /* up to +4E */
        bird_contact(o);
        OBJ_YSPEED(o) -= OBJ_4C(o);
        limit_y_speed(o, OBJ_64(o));
        run_movement();
        if (OBJ_CONTACT_WORD(o) & 0x0101) { OBJ_YSPEED(o) = 0; OBJ_CONTACT_WORD(o) = 0; }
        if (OBJ_Y(o) < W16(o + 0x4E)) { OBJ_STATE(o)++; bird_holds(o, 0x280, -14); OBJ_62(o) = negate(OBJ_62(o)); }
        leave_or_animate();
        return;
    case 13:
        bird_falls(o, OBJ_GROUND_BELOW(known_object(bird_contact(o))));       /* Y is the bird only if nobody touched it, else the Kong: a fault of the original */
        return;
    case 14:
        bird_contact(o);
        bird_brakes(o);
        if (OBJ_CONTACT_WORD(o) & 0x0101) OBJ_STATE(o) = 11;
        leave_or_animate();
        return;
    case 15:
        beaten_flies();
        return;
    case 16:
        bird_contact(o);
        bird_goes_on();
        return;
    case 17:                                                /* only up and down, +5E above and +60 below its place */
        OBJ_STATE(o)++;
        OBJ_60(o) += OBJ_Y(o);
        OBJ_5E(o) = OBJ_Y(o) - OBJ_5E(o);
        /* fall through */
    case 18: {
        bird_contact(o);
        bird_holds_as_it_flies(o);
        bool above = OBJ_Y(o) < OBJ_5E(o);
        if ((above || OBJ_Y(o) >= OBJ_60(o)) && !minus((u16)(OBJ_Y(o) - (above ? OBJ_5E(o) : OBJ_60(o))) ^ OBJ_YTARGET(o))) OBJ_YTARGET(o) = negate(OBJ_YTARGET(o));
        bird_goes_on();
        return;
    }
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6C033, diving_bird, OBJ, 0) { diving_bird(entered_object(), entered_state()); }

/* ---- $B6C33C: type 458, a wide platform of two parts that goes down while somebody stands on it, and up again ----
 * +5C upper end, +5E lower end, +62 the second part, 30 pixels to the right, +68 as above, +6A how heavy it is */
enum { SPAWN_WIDE_SECOND = 0x152, WIDE_CARRIES = 0xC3FF, WIDE_SECOND = 30, TYPE_LIGHT = 0x22C /* one of the Kongs */ };
#define WidesBelow   W16(0x054F)         /* one more each time that one has come up (probably) */
#define WIDE_OTHER(o) OBJ_62(o)

/* $B6C3FF */
static void wide_platform_carries(void)
{
    u16 o = this_object();
    OBJ_68(o) <<= 8;
    if (stand_on_fixed_box(0x1A) != RIDER_NEW) return;
    u16 who = NewObject;
    if (minus(OBJ_YSPEED(who))) return;
    u16 weight = OBJ_TYPE(who) == TYPE_LIGHT ? 0x0600 : 0x0A00;
    LOADED(o) = 1;
    if (weight >= OBJ_6A(o)) OBJ_6A(o) = weight;
}
NATIVE(0xB6C3FF, wide_platform_carries, RTL, 0) { wide_platform_carries(); }

/* $B6C458 */
static void wide_second_follows(u16 o)
{
    u16 other = WIDE_OTHER(o);
    OBJ_X(other) = OBJ_X(o) + WIDE_SECOND;
    OBJ_Y(other) = OBJ_Y(o);
    W16(other + 0x54) = W16(o + 0x54) + WIDE_SECOND;
    W16(other + 0x56) = W16(o + 0x56);
    OBJ_2C(other) = OBJ_2C(o) + WIDE_SECOND;
    OBJ_32(other) = OBJ_32(o);
    OBJ_VISIBLE(other) = OBJ_VISIBLE(o);
    OBJ_58(other) = OBJ_58(o);
}
NATIVE(0xB6C458, wide_second_follows, RTS, X | Y) { known_object(WIDE_OTHER(this_object())); wide_second_follows(CurObject); cpu.x = CurObject; cpu.y = WIDE_OTHER(CurObject); }

/* $B6C43A, $B6C44C: its speed is turned when it goes away from `y`: only down, only up */
static bool goes_away_from(u16 o, u16 y) { return minus((u16)(y - OBJ_Y(o)) ^ OBJ_YTARGET(o)); }
static void wide_turns_down(u16 o, u16 y) { if (goes_away_from(o, y) && !minus(OBJ_YTARGET(o))) OBJ_YTARGET(o) = negate(OBJ_YTARGET(o)); }
static void wide_turns_up(u16 o, u16 y)   { if (goes_away_from(o, y) && minus(OBJ_YTARGET(o))) OBJ_YTARGET(o) = negate(OBJ_YTARGET(o)); }
NATIVE(0xB6C43A, wide_turns_down, RTS, X | Y) { wide_turns_down(known_object(cpu.x), cpu.a); }
NATIVE(0xB6C44C, wide_turns_up, RTS, X | Y)   { wide_turns_up(known_object(cpu.x), cpu.a); }

/* $B6C3EA: true = both are gone */
static bool wide_platform_leaves(u16 o)
{
    if (!leave_if_away()) return false;
    if (WIDE_OTHER(o) != 0) remove_known_object(WIDE_OTHER(o));
    return true;
}
static void wide_platform(u16 o, u16 state)
{
    switch (state) {
    case 3:                                                 /* is only there after another one was up */
        if (WidesBelow == 0) { OBJ_VISIBLE(o) = HIDDEN; OBJ_STATE(o)++; wide_platform_leaves(o); return; }
        OBJ_STATE(o) = 0;
        /* fall through */
    case 0:
        OBJ_68(o) = 0;
        platform_begins(o);
        spawn(SPAWN_WIDE_SECOND);
        WIDE_OTHER(o) = NewObject;
        wide_second_follows(o);
        /* fall through */
    case 1: {
        if (LOADED(o)) {
            OBJ_MOVEMENT(o) = 0x0D;
            wide_turns_down(o, OBJ_5E(o));
            play_sound(0x763);
            play_sound(0x565);
        }
        ASSUME((OBJ_MOVEMENT(o) & 0xFF) == 0 || (OBJ_MOVEMENT(o) & 0xFF) == 0x0D);            /* its scripts give 0 or none, here 0D and 0 are set */
        u16 end = OBJ_5C(o);
        if (OBJ_Y(ActiveKong) >= OBJ_Y(o)) wide_turns_up(o, OBJ_5C(o));
        else if (minus(OBJ_YTARGET(o))) end = OBJ_5E(o);
        if (goes_away_from(o, end) && OBJ_MOVEMENT(o) != 0) {               /* it is there */
            OBJ_MOVEMENT(o) = 0;
            OBJ_YSPEED(o) = 0;
            play_sound(0x764);
            if (minus(OBJ_YTARGET(o))) WidesBelow++;
        }
        move_split_place();
        platform_gives_way(o);
        wide_second_follows(o);
        if (!wide_platform_leaves(o)) defer_call(WIDE_CARRIES, THIS_BANK);
        return;
    }
    case 2:                                                 /* the second part */
        return;
    case 4:
        wide_platform_leaves(o);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6C33C, wide_platform, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    known_object(ActiveKong);
    if (state == 1) known_object(WIDE_OTHER(o));
    if (state == 4) other_object(WIDE_OTHER(o));
    wide_platform(o, state);
}
