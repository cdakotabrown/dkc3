/* Under water: the big fish that follows the Kong, eats and gets angry; the spiny ball; the big fish of the deep ($B68969-$B68D2B, $B6C491-$B6C6F9). docs/enemies.md */
#include "enemies.h"

/* ---- $B68969: type 384, the hungry fish ----
 * It goes after what offers itself (FishPrey, offer_to_fish()), else it keeps beside the Kong. When it has not eaten for +5E frames, or has eaten a spiny one, it gets
 * angrier (FishAnger); from 3 on it attacks the Kong. +5C this object, +68 a second object that is drawn at the same place, +4C frames until the sound +4E. */
#define FishFlagsBefore W16(0x1B71)      /* GameFlags of the frame before */
#define FISH_SECOND(o)  OBJ_68(o)
enum { SPAWN_FISH_SECOND = 0xC0, FLAG_4000 = 0x4000 };
enum { FISH_STARTS, FISH_FOLLOWS, FISH_BITES, FISH_ATTACKS };
#define FISH_PALETTES 0x8B83             /* four words, by FishAnger */

/* $B68B5A: its palette tells how angry it is; the second object gets the same */
void fish_show_anger(u16 o)
{
    ASSUME(FishAnger <= 3);                                 /* 0 when the level begins; what raises it stops at 3: $B68BBC runs below 3 only, $B6F659 sets it back to 3 */
    set_palette_of(o, b6w(FISH_PALETTES + FishAnger * 2));
    u16 second = FISH_SECOND(o);
    Tmp1A = OBJ_ATTR(second) & ATTR_TILE;
    OBJ_ATTR(second) = Tmp1A | (OBJ_ATTR(o) & ~ATTR_TILE);
}
NATIVE(0xB68B5A, fish_show_anger, RTS, X | Y) { u8 db = cpu.db; known_object(FISH_SECOND(this_object())); fish_show_anger(CurObject); cpu.x = CurObject; cpu.y = FISH_SECOND(CurObject); cpu.db = db; }

static void fish_mood(u16 o) { start_animation(0x1B9 + FishAnger); fish_show_anger(o); }           /* $B6F6D2 */

/* $B68B8B: near enough to bite? */
static bool fish_bites(u16 o, u16 prey)
{
    if (!touches_object(prey)) return false;
    OBJ_STATE(o) = FISH_BITES;
    u16 animation = 0x1B5;
    if (facing_differs(OBJ_X(o) - OBJ_X(prey), OBJ_ATTR(o))) animation = OBJ_ANIMATION(o) == 0x1B4 ? 0x1BD : 0x1B3;
    start_animation(animation);
    return true;
}
NATIVE(0xB68B8B, fish_bites, RTS, X | C) { this_object(); cpu.c = fish_bites(CurObject, known_object(cpu.y)); cpu.x = CurObject; }

/* $B68BBC: hungry again */
static void fish_gets_hungry(u16 o)
{
    u16 kong_state = OBJ_STATE(ActiveKong);
    if (kong_state == 0x1C || kong_state == 0x1D || (LevelKind & 2)) return;         /* not in a bonus room */
    if (--FishTimer != 0) return;
    FishAnger++;
    FishTimer = OBJ_5E(o);
    fish_mood(o);
}
NATIVE(0xB68BBC, fish_gets_hungry, RTS, 0)
{
    known_object(ActiveKong); ASSUME(FishAnger < 3);                /* only called while it follows */
    known_object(FISH_SECOND(this_object())); ASSUME(cpu.x == CurObject);
    fish_gets_hungry(CurObject);
}

/* $B68BE4: the further it is from AimX and `y`, the faster it may be: 8 for each pixel of the longer side, up to 128 pixels. -> Tmp1E */
static void fish_speed_by_distance(u16 o, u16 y)
{
    Tmp1A = magnitude(y - OBJ_Y(o));
    u16 distance = magnitude(AimX - OBJ_X(o));
    if (distance < Tmp1A) distance = Tmp1A;
    if (distance >= 0x80) distance = 0x80;
    Tmp1E = distance << 3;
}
NATIVE(0xB68BE4, fish_speed_by_distance, RTS, X) { fish_speed_by_distance(this_object(), cpu.a); cpu.x = CurObject; }

/* $B68C12: speeds up towards AimX, AimY, by Tmp1A and Tmp1C a frame. +30 only says which way */
static void swim_to_aim(u16 o)
{
    bool right = OBJ_X(o) < AimX, down = OBJ_Y(o) < AimY;
    OBJ_XTARGET(o) = right ? 1 : -1;
    OBJ_XSPEED(o) += right ? Tmp1A : negate(Tmp1A);
    OBJ_YSPEED(o) += down ? Tmp1C : negate(Tmp1C);
}
NATIVE(0xB68C12, swim_to_aim, RTS, X) { swim_to_aim(known_object(cpu.x)); }

/* $B6C6EA: the second object is drawn at the same place */
static void fish_moves_second(u16 o) { put_at_same_place(o, FISH_SECOND(o)); }
NATIVE(0xB6C6EA, fish_moves_second, RTS, X) { known_object(FISH_SECOND(this_object())); fish_moves_second(CurObject); cpu.x = CurObject; }

/* $B6C5DC: another end, of the fish of the deep; the hungry fish uses it once by jumping there */
static void fish_ends(u16 o)
{
    fish_moves_second(o);
    run_animation();
    FishPrey = 0;
}

static void fish_calms_down(u16 o)
{
    FishTimer = OBJ_5E(o);
    if (OBJ_STATE(o) == FISH_ATTACKS) OBJ_STATE(o) = FISH_FOLLOWS;
}
/* $B68AE9 */
static void hungry_fish_ends(u16 o)
{
    fish_moves_second(o);
    run_animation();
    FishPrey = 0;
    if (OBJ_X(o) <= 0x80) { OBJ_X(o) = 0x80; OBJ_XSPEED(o) = 0; }
    if (OBJ_Y(o) <= 0x80) { OBJ_Y(o) = 0x80; OBJ_YSPEED(o) = 0; }
    if (!(GameFlags & FLAG_4000) && (FishFlagsBefore & FLAG_4000)) {        /* when that flag goes off it calms down a little */
        if (minus(--FishAnger)) FishAnger = 0;
        fish_calms_down(o);
    }
    FishFlagsBefore = GameFlags;
    /* Probably meant: only while one of the four swimming pictures ($1B9-$1BC) runs. The original compares the difference with $1BC, so nearly every one passes. */
    if ((u16)(OBJ_ANIMATION(o) - 0x1B9) < 0x1BC && 0x1B9 + FishAnger != OBJ_ANIMATION(o)) fish_mood(o);
}

static void hungry_fish_attacks(u16 o)
{
    if (FishPrey != 0 && fish_bites(o, FishPrey)) { hungry_fish_ends(o); return; }
    if (touch_kong_3(0, 0, 0x300) != KONG_NOT_TOUCHED) {
        FishAnger--;
        OBJ_STATE(o) = FISH_FOLLOWS;
        FishTimer = OBJ_5E(o);
        fish_ends(o);
        return;
    }
    AimX = OBJ_X(ActiveKong);
    AimY = OBJ_Y(ActiveKong) - 10;
    Tmp1A = 0x30;
    Tmp1C = 0x29;
    swim_to_aim(o);
    limit_x_speed(o, 0x400);
    limit_y_speed(o, 0x400);
    run_movement_program(1);
    hungry_fish_ends(o);
}
/* A fault of the original: in its first frame `whose` is the second object ($B6F6D2 leaves it in Y), so a fish that starts angry changes the state of that one, not its own */
static void hungry_fish_follows(u16 o, u16 whose)
{
    if (FishAnger >= 3) { OBJ_STATE(whose) = FISH_ATTACKS; hungry_fish_attacks(o); return; }
    u16 prey = FishPrey;
    if (prey == 0 || !fish_bites(o, prey)) {
        if (prey != 0) {
            AimX = OBJ_X(prey);
            AimY = OBJ_Y(prey);
            Tmp1A = 0x20;
            Tmp1C = 0x1C;
        } else {                                                    /* 50 pixels behind the Kong */
            u16 kong = ActiveKong;
            AimX = OBJ_X(kong) + (looks_left(kong) ? 0x32 : -0x32);
            AimY = OBJ_Y(kong) - 20;
            fish_speed_by_distance(o, AimY);
            Tmp1A = 0x30;
            Tmp1C = 0x2A;
        }
        swim_to_aim(o);
        limit_x_speed(o, Tmp1E + 0x140);                            /* Tmp1E is still 0 when it goes for prey */
        limit_y_speed(o, Tmp1E + 0x140);
        run_movement_program(1);
    }
    fish_gets_hungry(o);
    hungry_fish_ends(o);
}
static void hungry_fish(u16 o, u16 state)
{
    if (OBJ_4C(o) != 0 && --OBJ_4C(o) == 0) play_level_sound(OBJ_4E(o));
    Tmp1E = 0;
    switch (state) {
    case FISH_STARTS:
        if (FishObject != 0) { suspend_place(); remove_object(); return; }      /* there is one already */
        OBJ_STATE(o)++;
        FishFlagsBefore = GameFlags;
        FishObject = o;
        spawn(SPAWN_FISH_SECOND);
        FISH_SECOND(o) = NewObject;
        OBJ_5C(NewObject) = o;
        FishTimer = OBJ_5E(o);
        fish_mood(o);
        hungry_fish_follows(o, FISH_SECOND(o));
        return;
    case FISH_FOLLOWS:
        hungry_fish_follows(o, o);
        return;
    case FISH_BITES:                                                /* until the animation goes back to state 1 ($B6F659) */
        AimX = OBJ_X(FishPrey);                                     /* the original adds and subtracts 0 here, by the side */
        AimY = OBJ_Y(FishPrey) - 13;
        fish_speed_by_distance(o, AimY);
        Tmp1A = 0x20;
        Tmp1C = 0x1C;
        swim_to_aim(o);
        limit_x_speed(o, Tmp1E + 0x100);
        limit_y_speed(o, Tmp1E + 0x100);
        run_movement_program(1);
        hungry_fish_ends(o);
        return;
    case FISH_ATTACKS:
        hungry_fish_attacks(o);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB68969, hungry_fish, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    known_object(ActiveKong);
    other_object(FishPrey);                                         /* set by offer_to_fish() in this frame or the one before */
    ASSUME(FishAnger <= 3 || state == FISH_STARTS);
    if (state != FISH_STARTS) known_object(FISH_SECOND(o));
    hungry_fish(o, state);
}

/* $B68C3B, $B6C6F9: types 388, 460: the second object of a fish */
NATIVE(0xB68C3B, hungry_fish_second, OBJ, 0) { entered_object(); run_animation(); }
NATIVE(0xB6C6F9, deep_fish_second, OBJ, 0) { entered_object(); run_animation(); }

/* $B68CF3: in level $36 whatever can be eaten asks for it here: when the fish is in a box around it and has nothing else in mind */
enum { FISH_LEVEL = 0x36 };
void offer_to_fish(u16 o)
{
    if (StartLevel != FISH_LEVEL) return;
    Tmp1A = OBJ_X(o) - 0x3C;
    Tmp1C = Tmp1A + 0x78;
    Tmp1E = OBJ_Y(o) - 0x28;
    Tmp20 = Tmp1E + 0x6E;
    if (object_in_box(0x1A, other_object(FishObject)) && FishPrey == 0) FishPrey = CurObject;
}
NATIVE(0xB68CF3, offer_to_fish, RTS, X) { ASSUME(cpu.x == this_object()); offer_to_fish(cpu.x); }

/* ---- $B68C3E: type 3B4, a spiny ball that opens and closes: pictures from $315B on are the open ones (probably) ---- */

/* $B68C9A: true = it is beaten and its routine is over */
enum { SPINY_BEATEN = 5, SPINY_OPEN_PICTURE = 0x315B };
static bool spiny_contact(u16 o)
{
    load_hit_box();
    KeepPlace++;
    if (kong_contact_3(0, 0, OBJ_FRAME(o) >= SPINY_OPEN_PICTURE ? 0x3A0 : 0x300) != KONG_BEAT_IT) return false;
    play_sound(0x651);
    forget_place();
    be_beaten(SPINY_BEATEN, 0x249);
    return true;
}
/* $B68CD8: the low byte of +68 starts again from the high byte. (The original ors the two, so the low byte must be 0 by now, and keeps the high one.) */
static void spiny_restarts_timer(u16 o) { OBJ_68(o) |= swap_bytes(OBJ_68(o)); }
NATIVE(0xB68CD8, spiny_restarts_timer, RTS, X) { spiny_restarts_timer(known_object(cpu.x)); }

/* $B68CE0: the animation runs as fast as it goes up and down; $B68CED: ... as +6A says */
void animate_with_y_speed(u16 o) { OBJ_ANIM_SPEED(o) = magnitude(OBJ_YSPEED(o)); }
NATIVE(0xB68CE0, animate_with_y_speed, RTS, 0) { animate_with_y_speed(this_object()); }
static void animate_with_6A(u16 o) { OBJ_ANIM_SPEED(o) = magnitude(OBJ_6A(o)); }
NATIVE(0xB68CED, animate_with_6A, RTS, 0) { animate_with_6A(this_object()); }

static void spiny(u16 o, u16 state)
{
    switch (state) {
    case 0:                                                         /* goes up and down, see $B6FD3D */
        OBJ_60(o) = OBJ_Y(o);
        OBJ_STATE(o)++;
        start_animation(minus(OBJ_YSPEED(o)) ? 0x1C2 : 0x1C3);
        animate_with_y_speed(o);
        /* fall through */
    case 1:
        if (spiny_contact(o)) return;
        offer_to_fish(o);
        leave_or_animate();
        return;
    case 2:                                                         /* opens and closes */
        spiny_restarts_timer(o);
        OBJ_STATE(o)++;
        animate_with_6A(o);
        /* fall through */
    case 3:
        if (spiny_contact(o)) return;
        offer_to_fish(o);
        leave_or_animate();
        return;
    case 4:                                                         /* waits, without its animation */
        if (spiny_contact(o)) return;
        offer_to_fish(o);
        if ((--OBJ_68(o) & 0xFF) == 0) { spiny_restarts_timer(o); OBJ_STATE(o)--; }
        return;
    case SPINY_BEATEN:
        beaten_flies();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB68C3E, spiny, OBJ, 0) { spiny(entered_object(), entered_state()); }

/* ---- $B6C491: type 200, the room of the fish of the deep; $B6C541: type 45C, the fish ----
 * The room: +5E, +60 left and right, +62 how deep it swims. The fish: +6A, +6C left and right, +5C, +5E where it goes to. */
enum { SPAWN_DEEP_FISH = 0x154, SPAWN_DEEP_FISH_SECOND = 0x156 };
static void deep_fish_room(u16 o)
{
    u16 kong = ActiveKong, room = o;
    if (FishObject == 0) {
        spawn(SPAWN_DEEP_FISH);
        u16 fish = FishObject = NewObject;
        OBJ_Y(fish) = OBJ_5E(fish) = OBJ_62(o);
        OBJ_6A(fish) = OBJ_5E(o);
        OBJ_6C(fish) = OBJ_60(o);
        OBJ_X(fish) = OBJ_X(kong) >= OBJ_5E(o) && OBJ_X(kong) >= OBJ_60(o) ? CameraX - 0x10 : CameraX + 0x110;      /* from the side he does not come from */
        OBJ_CONSTANTS(fish) = OBJ_CONSTANTS(o);
        if (facing_differs(OBJ_X(fish) - OBJ_X(kong), OBJ_ATTR(fish))) { flip_x(fish); OBJ_XTARGET(fish) = negate(OBJ_XTARGET(fish)); }
        room = fish;                                        /* by mistake (Y at the `tyx`): in this frame +5E and +60 of the fish are taken for the room's sides */
    }
    if (OBJ_X(kong) >= OBJ_5E(room) && OBJ_X(kong) < OBJ_60(room)) return;
    if (!is_away()) return;
    u16 fish = CurObject = FishObject;
    if (!is_away()) { CurObject = o; return; }
    remove_known_object(known_object(FISH_SECOND(fish)));
    remove_object();
    CurObject = o;
    FishObject = 0;
    leave_if_away();
}
NATIVE(0xB6C491, deep_fish_room, OBJ, 0)
{
    entered_object(); known_object(ActiveKong);
    other_object(FishObject);
    deep_fish_room(CurObject);
}

enum { CONST_FISH_X_UP = 6, CONST_FISH_Y_UP = 8, CONST_FISH_AWAY = 0x0A, CONST_FISH_Y = 0x0C, CONST_FISH_X_MAX = 0x0E, CONST_FISH_Y_MAX = 0x10, CONST_FISH_BELOW = 0x12 };

/* $B6C6AA: not out of the water, not to the bottom, and back at the ends of its room */
static void deep_fish_stays_in_room(u16 o)
{
    if (OBJ_Y(o) < WaterY) OBJ_YSPEED(o) = 0x80;
    else if (OBJ_Y(o) >= 0x2F0) OBJ_YSPEED(o) = -0x80;
    bool turns;
    if (OBJ_X(o) < OBJ_6A(o)) { OBJ_X(o) = OBJ_6A(o); turns = minus(OBJ_XTARGET(o)); }
    else if (OBJ_X(o) >= OBJ_6C(o)) { OBJ_X(o) = OBJ_6C(o) - 1; turns = !minus(OBJ_XTARGET(o)); }
    else return;
    OBJ_XSPEED(o) = 0;
    if (turns) OBJ_62(o) = OBJ_XTARGET(o) = negate(OBJ_XTARGET(o));
}
NATIVE(0xB6C6AA, deep_fish_stays_in_room, RTS, X) { deep_fish_stays_in_room(known_object(cpu.x)); }

/* $B6C698 */
static void deep_fish_contact(void) { touch_kong_3(0, 0, 0x300); }
NATIVE(0xB6C698, deep_fish_contact, RTS, X) { this_object(); deep_fish_contact(); cpu.x = CurObject; }

/* $B6C583: while the Kong is not in the water it swims below him or waits at the end that is nearer */
static void deep_fish_waits(u16 o)
{
    u16 x = OBJ_X(ActiveKong), rates, speed = CONST_FISH_AWAY;
    if (x < OBJ_6A(o)) { x = OBJ_6A(o); rates = 0x0030; }
    else if (x >= OBJ_6C(o)) { x = OBJ_6C(o); rates = 0x3000; }
    else { rates = 0x2020; speed = CONST_FISH_BELOW; }
    OBJ_5C(o) = x;
    OBJ_64(o) = 0x0404;
    OBJ_60(o) = rates;                                              /* for its movement program */
    OBJ_62(o) = OBJ_XTARGET(o) = minus(OBJ_XTARGET(o)) ? negate(constant(speed)) : constant(speed);
    OBJ_66(o) = OBJ_YTARGET(o) = minus(OBJ_YTARGET(o)) ? negate(constant(CONST_FISH_Y)) : constant(CONST_FISH_Y);
    deep_fish_stays_in_room(o);
    run_movement();
    fish_ends(o);
}
static void deep_fish_hunts(u16 o)
{
    u16 kong = ActiveKong;
    if (OBJ_Y(kong) < WaterY || (OBJ_COLLIDES(kong) & 0x100)) { OBJ_STATE(o)--; deep_fish_waits(o); return; }
    deep_fish_contact();
    Tmp1A = OBJ_X(o) + (looks_left(o) ? 1 : -0x37);                 /* the 55 pixels in front of its mouth */
    Tmp1C = OBJ_X(o) + (looks_left(o) ? 0x37 : -1);
    Tmp1E = OBJ_Y(o) - 14;
    Tmp20 = OBJ_Y(o) + 40;
    if (object_in_box(0x1A, kong) && OBJ_ANIMATION(o) != 0x1B8 && OBJ_ANIMATION(o) != 0x1B7) start_animation(0x1B7);
    AimX = OBJ_X(kong);
    AimY = OBJ_Y(kong) - 10;
    Tmp1A = constant(CONST_FISH_X_UP);
    Tmp1C = constant(CONST_FISH_Y_UP);
    swim_to_aim(o);
    deep_fish_stays_in_room(o);
    limit_x_speed(o, constant(CONST_FISH_X_MAX));
    limit_y_speed(o, constant(CONST_FISH_Y_MAX));
    run_movement_program(1);
    fish_ends(o);
}
static void deep_fish(u16 o, u16 state)
{
    switch (state) {
    case 0:
        spawn(SPAWN_DEEP_FISH_SECOND);
        FISH_SECOND(o) = NewObject;
        OBJ_5C(NewObject) = o;
        OBJ_CONSTANTS(NewObject) = OBJ_CONSTANTS(o);
        OBJ_ATTR(NewObject) = (OBJ_ATTR(NewObject) & ~ATTR_FLIP_X) | (OBJ_ATTR(o) & ATTR_FLIP_X);
        OBJ_STATE(o)++;
        /* fall through */
    case 1:
        if (OBJ_Y(ActiveKong) >= WaterY) { OBJ_STATE(o)++; deep_fish_hunts(o); }
        else deep_fish_waits(o);
        return;
    case 2:
        deep_fish_hunts(o);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6C541, deep_fish, OBJ, 0)
{
    u16 o = entered_object();
    known_object(ActiveKong);
    if (entered_state() != 0) known_object(FISH_SECOND(o));
    deep_fish(o, entered_state());
}
