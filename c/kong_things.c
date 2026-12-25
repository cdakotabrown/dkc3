/* The Kongs, 9: the objects that belong to them: the four animals ($B8E432-$B8EC87), what they shoot, the bird that comes along, the signs and crates for animals
 * ($B8E8E6-$B8EF53). docs/kongs.md. Which level has which: tools/objtypes.py B8 */
#include "kong.h"

static u16 me(void) { return this_object(); }
static bool leave(void) { return leave_if_away(); }

/* The object loop enters a type's routine with X = state * 2, and it jumps through a table. */
static void run_state(void (*const states[])(void), unsigned count) { ASSUME(cpu.x % 2 == 0 && cpu.x / 2 < count); states[cpu.x / 2](); }
#define RUN_STATE(table) run_state(table, sizeof table / sizeof table[0])


/* ---- the four animals: waiting to be mounted, or carrying the Kongs ------------------------------------------------------------------- */

/* $B8E522: moves with its program. True: it has gone through the surface of the water in this step, with a splash. */
static bool move_and_splash(void)
{
    u16 before = OBJ_Y(me());
    run_movement();
    u16 now = OBJ_Y(me());
    if ((before & 0x8000) || (now & 0x8000)) return false;
    bool under_before = before >= WaterY, under = now >= WaterY;
    Tmp3E = Tmp3E >> 1 | (under_before ? 0x8000 : 0);
    if (under == under_before) return false;
    make_object(0x0028);
    sound_effect(0x0766);
    return true;
}
NATIVE(0xB8E522, move_and_splash, RTS, 0) { move_and_splash(); }

/* $B8E551: the message 3 (from a sign for "no animal"): it goes up in smoke */
static bool vanishes(void)
{
    u16 o = me();
    if (OBJ_MESSAGE(o) != 3) return false;
    remove_object_one_slot();
    OBJ_TYPE(o)++;                              /* keeps the block, so that the three clouds take their place from it */
    OBJ_Y(o) -= 0x18;
    make_object(0x0048);
    make_object(0x004A);
    make_object(0x004C);
    OBJ_TYPE(o) = 0;
    return true;
}
NATIVE(0xB8E551, vanishes, RTS, C) { cpu.c = vanishes(); }

/* $B8E78F: puts the ridden animal under the active Kong */
void place_mount(u16 mount)
{
    u16 kong = active_kong();
    OBJ_ATTR(mount) = (OBJ_ATTR(mount) & 0x3FFF) | (OBJ_ATTR(kong) & (ATTR_FLIP_X | ATTR_FLIP_Y));
    OBJ_Y(mount) = OBJ_Y(kong) + MountY;
    OBJ_X(mount) = OBJ_X(kong) + mirrored(mount, MountX);
}
NATIVE(0xB8E78F, place_mount, RTS, 0)      { x_is_object(); place_mount(cpu.x); }
NATIVE(0xB8E78D, place_this_mount, RTS, 0) { place_mount(me()); }

/* $B8E7BF: ... and the partner on it. Not mirrored: the swordfish */
static void place_partner(void)
{
    if (!(GameFlags & GF_PARTNER)) return;
    u16 partner = other_kong(), mount = other_object(Mount);
    OBJ_X(partner) = OBJ_X(mount) + PartnerX;
    OBJ_Y(partner) = OBJ_Y(mount) + PartnerY;
}
NATIVE(0xB8E7BF, place_partner, RTS, 0) { place_partner(); }

/* $B8E7DF: does a Kong mount it now? True = the request is filed; it may have been refused. */
enum { CONST_ANIMAL_KIND = 6, CONST_ANIMAL_SPEED = 0x0C };              /* 0 elephant, 1 bird, 2 spider, 3 swordfish (probably) */
static bool is_mounted(void)
{
    if (MountWait != 0) { MountWait--; return false; }
    u16 o = me();
    if ((MountType | Carried) != 0 || (u16)(OBJ_Y(o) - CameraY) >= 0x0110) return false;
    ASSUME(constant(CONST_ANIMAL_KIND) < 4);   /* the table $B8E822 has 4 */
    load_box(constant(CONST_ANIMAL_KIND) + 7);
    if (!kong_in_box(0x0008) || (flags_of_active() & (SF_LEAVING | SF_NO_PARTNER))) return false;
    u16 kong = other_object(OtherObject), kind = constant(CONST_ANIMAL_KIND);
    if (kind == 2) {
        if (OBJ_CONTACT_WORD(kong) & STANDS) return false;
    } else {                                    /* the Kong comes from above */
        if (kind == 0 && SpeedOfWater >= 4) return false;
        if (kind != 1 && (OBJ_YSPEED(kong) & 0x8000)) return false;
        if (OBJ_Y(o) < OBJ_Y(kong) || (OBJ_CONTACT_WORD(kong) & 0x0100)) return false;
    }
    request(REQ_MOUNT);
    return true;
}
NATIVE(0xB8E7DF, is_mounted, RTS, C) { cpu.c = is_mounted(); }

/* $B8E4FF: walks to and fro (state 4): when its program has set the goal to 0 it turns round */
static void walk_and_turn(u16 speed)
{
    move_and_splash();
    run_movement_number(0x1D);
    u16 o = me();
    if (OBJ_XTARGET(o) != 0) return;
    OBJ_ATTR(o) ^= ATTR_FLIP_X;
    OBJ_XTARGET(o) = mirrored(o, speed);
}
NATIVE(0xB8E4FF, walk_and_turn, RTS, 0) { walk_and_turn(cpu.a); }

/* $B8E4D3: the elephant floats as soon as it touches the water */
static bool starts_to_float(void)
{
    if (water_zone() == WATER_NONE) return false;
    u16 o = me(), y = WaterY + 0x14;
    OBJ_YSPEED(o) = 0;
    OBJ_MOVEMENT(o) = 0x4B;
    if (y >= OBJ_Y(o)) OBJ_Y(o) = y;
    start_animation(start_bob(0, MountGroundY));
    return true;
}
NATIVE(0xB8E4D3, starts_to_float, RTS, X | C) { cpu.c = starts_to_float(); cpu.x = CurObject; }

static bool gone_or_mounted(void) { return vanishes() || is_mounted(); }

static void animal_waits(void)   { if (!gone_or_mounted()) { run_animation(); leave(); } }
static void animal_ridden(void)  { place_mount(me()); run_animation(); }
static void animal_poses(void)   { run_animation(); }
static void animal_walks(void)   { if (!gone_or_mounted()) { run_animation(); walk_and_turn(constant(CONST_ANIMAL_SPEED)); } }
static void animal_left(void)    { set_state(me(), 0); animal_waits(); }

/* $B8E432: type $234, the elephant */
static void elephant_floats(void) { set_state(me(), 5); OBJ_XTARGET(me()) = 0; }
static void elephant_waits(void)
{
    if (gone_or_mounted()) return;
    move_and_splash();
    if (starts_to_float()) { elephant_floats(); return; }
    run_animation();
    leave();
}
static void elephant_left(void) { set_state(me(), 0); elephant_waits(); }
static void elephant_walks(void)
{
    if (gone_or_mounted()) return;
    run_animation();
    walk_and_turn(constant(CONST_ANIMAL_SPEED));
    if (!starts_to_float()) { leave(); return; }
    if (OBJ_AWAY_TIME(me()) <= 0xC0FF) OBJ_AWAY_TIME(me()) = 0xC0FF;
    elephant_floats();
}
static void elephant_bobs(void)
{
    if (gone_or_mounted()) return;
    run_animation();
    bob(false);
    run_movement();
    leave();
}
static void (*const elephant_states[])(void) = { elephant_waits, animal_ridden, elephant_left, animal_poses, elephant_walks, elephant_bobs };
NATIVE(0xB8E432, elephant, OBJ, 0) { y_is_this(); RUN_STATE(elephant_states); }

/* $B8E73C: type $238, the bird */
static void (*const bird_states[])(void) = { animal_waits, animal_ridden, animal_left, animal_poses, animal_walks };
NATIVE(0xB8E73C, bird, OBJ, 0) { y_is_this(); RUN_STATE(bird_states); }

/* $B8E881: type $23C, the swordfish */
static void swordfish_ridden(void) { place_mount(me()); place_partner(); run_animation(); }
static void swordfish_swims_off(void) { run_movement(); run_animation(); remove_if_away(); }
static void (*const swordfish_states[])(void) = { animal_waits, swordfish_ridden, animal_left, animal_poses, animal_walks, swordfish_swims_off };
NATIVE(0xB8E881, swordfish, OBJ, 0) { y_is_this(); RUN_STATE(swordfish_states); }

/* $B8E961: type $240, the spider */
static void spider_waits(void)
{
    if (gone_or_mounted()) return;
    run_movement();
    run_animation();
    leave();
}
static void spider_left(void) { set_state(me(), 0); spider_waits(); }
static void spider_walks(void)
{
    u16 o = me();                               /* in two levels it vanishes when it gets into a certain place, as behind a sign */
    if (LevelNumber == 0x46) { if ((u16)(OBJ_Y(o) - 0x0400) < 0x00C0 && OBJ_X(o) < 0x0688) OBJ_MESSAGE(o) = 3; }
    else if (LevelNumber == 0x45) { if ((u16)(OBJ_Y(o) - 0x0240) < 0x00E0 && OBJ_X(o) >= 0x1F68) OBJ_MESSAGE(o) = 3; }
    if (gone_or_mounted()) return;
    run_animation();
    walk_and_turn(constant(CONST_ANIMAL_SPEED));
    leave();
}
static void (*const spider_states[])(void) = { spider_waits, animal_ridden, spider_left, animal_poses, spider_walks };
NATIVE(0xB8E961, spider, OBJ, 0) { y_is_this(); RUN_STATE(spider_states); }

/* ---- shots ------------------------------------------------------------------------------------------------------------------------------ */

/* $B8E6FF: types $078, $07C: what the elephant sprays (probably): goes when it hits something or falls into the water */
NATIVE(0xB8E6FF, sprayed, OBJ, 0)
{ y_is_this();
    load_own_box();
    W16(0x1860) = LevelFlags2 & 0x0100;
    u16 o = me();
    if (strike(0x0040, 0x0010) || (OBJ_CONTACT_WORD(o) & TOUCHES) || OBJ_Y(o) >= WaterY) { remove_object(); return; }
    run_movement();
    run_animation();
    remove_if_away();
}

/* $B8E8E6: type $080: something thrown (probably what the elephant spits): bounces off once, up and at half its speed, then falls out of the level */
enum { NUMBERS_OF_FALLING = 0xFF1BC8, NUMBERS_OF_LEAVING = 0xFF1BC2 };
static void ball_flies(void)
{
    load_own_box();
    bool hit = strike(0x0040, 0x0010), steep = W16(0x00D2) >= BoxTop;
    u16 o = me();
    if (hit || (OBJ_CONTACT_WORD(o) & TOUCHES)) {
        if (!hit) steep = OBJ_CONTACT_WORD(o) & WALLS;
        OBJ_XSPEED(o) = asr(steep ? -OBJ_XSPEED(o) : OBJ_XSPEED(o), 1);
        OBJ_YSPEED(o) = steep ? -0x0200 : -0x0400;
        OBJ_XTARGET(o) = 0;
        OBJ_STATE(o)++;
        OBJ_CONSTANTS(o) = Constants = rom16(NUMBERS_OF_FALLING);
        OBJ_MOVEMENT(o) = 0x15;
        OBJ_ORDER(o) = 0xF4;
        OBJ_ATTR(o) |= ATTR_PRIORITY;
    }
    u16 speed = OBJ_XSPEED(o);
    run_movement();
    OBJ_XSPEED(o) = speed;                      /* the program must not brake it */
    run_animation();
    leave();
}
static void ball_falls(void) { run_movement(); run_animation(); leave(); }
static void (*const ball_states[])(void) = { ball_flies, ball_falls };
NATIVE(0xB8E8E6, spat_ball, OBJ, 0) { y_is_this(); RUN_STATE(ball_states); }

/* $B8EA23: the spider's shot and web: OBJ_62 bends their way up or down, up to 6 pixels a frame */
static void bend(void)
{
    u16 o = me(), speed = OBJ_YSPEED(o) + OBJ_62(o);
    if (speed & 0x8000) { if (speed < 0xFA00) speed = 0xFA00; }
    else if (speed >= 0x0600) speed = 0x0600;
    OBJ_YSPEED(o) = speed;
}
NATIVE(0xB8EA23, bend, RTS, 0) { bend(); }

/* $B8EA41: moves as if there were no water; true: a wall */
static bool fly_to_wall(void)
{
    u16 water = WaterY;
    WaterY = 0;
    walk_move();
    WaterY = water;
    return OBJ_CONTACT_WORD(me()) & WALLS;
}
NATIVE(0xB8EA41, fly_to_wall, RTS, C) { cpu.c = fly_to_wall(); }

/* $B8E9F4: type $248: the shot */
NATIVE(0xB8E9F4, spider_shot, OBJ, 0)
{ y_is_this();
    load_own_box();
    bool over = strike(0x0040, 0x1010);
    if (!over) { bend(); over = fly_to_wall(); }
    if (over) remove_object_one_slot();
    else {
        run_animation();
        over = remove_if_away();
    }
    if (over) ShotsOut--;
}

/* $B8EA5B: type $24C: the web: flies (0), opens (1; an animation sets that), stands and carries the Kongs for 350 frames (2), closes (3).
 * OBJ_5C: frames that nobody stood on it (probably), OBJ_5E: 1 = close now, OBJ_60: FrameCount when it opened */
static void web_flies(void)
{
    bend();
    if (fly_to_wall()) { KongFlags &= ~0x0002; run_animation(); return; }
    if (remove_if_away()) KongFlags &= ~0x0006; else run_animation();
}
static void web_opens(void)
{
    run_animation();
    u16 o = me();
    OBJ_X_BEFORE(o) = OBJ_2C(o) = OBJ_X(o);
    OBJ_Y_BEFORE(o) = OBJ_32(o) = OBJ_Y(o);
    OBJ_58(o) = 0;
    OBJ_ORDER(o) = 0xC4;
    OBJ_60(o) = FrameCount;
    OBJ_STATE(o)++;
}
static void web_carries(void) { run_animation(); if (OBJ_TYPE(me()) != 0) defer_call(0xEAEC, 0xB8); }
static void web_stands(void)
{
    u16 o = me();
    if (OBJ_5E(o) == 0 && (u16)(FrameCount - OBJ_60(o)) >= 0x015E) OBJ_5E(o)++;
    if (OBJ_5E(o) == 1) {
        OBJ_5E(o)++;
        KongFlags &= ~0x0004;
        start_animation(0x0123);
    }
    web_carries();
}
static void (*const web_states[])(void) = { web_flies, web_opens, web_stands, web_carries };
NATIVE(0xB8EA5B, web, OBJ, 0) { y_is_this(); RUN_STATE(web_states); }

/* $B8EAEC: called when all objects have run: is somebody on it? */
NATIVE(0xB8EAEC, web_as_ground, RTL, 0)
{
    original(0xBEC018, RTL);
    u16 o = me(), result = cpu.a;
    bool somebody = cpu.c;
    if (somebody) OBJ_5C(o) = 0;
    OBJ_68(o) = result << 1 | somebody;
    if (!(OBJ_5C(o) & 0x8000)) OBJ_5C(o)++;
}

/* ---- $B8EB00: type $244: the bird that comes along ------------------------------------------------------------------------------------------ */

/* $B8EC24: the active Kong's place, 32 bits: X -> $1C/$1A, Y -> $20/$1E; held above the water, and in level $29 inside a part of it */
static void where_to_fly(void)
{
    u16 o = me(), kong = active_kong();
    Tmp1A = OBJ_X_FRACTION(kong);
    Tmp1C = OBJ_X(kong);
    Tmp1E = OBJ_Y_FRACTION(kong);
    Tmp20 = OBJ_Y(kong);
    if (LevelNumber == 0x29) {
        if (Tmp1C <= 0x0580) { Tmp1A = 0; Tmp1C = 0x0580; }
        if (Tmp20 <= 0x0B38) { Tmp1E = 0; Tmp20 = 0x0B38; }
        return;
    }
    if (WaterY & 0x8000) return;
    u16 lowest = WaterY + OBJ_64(o);
    if (lowest < Tmp20) { Tmp1E = 0; Tmp20 = lowest; }
}
NATIVE(0xB8EC24, where_to_fly, RTS, X) { x_is_this(); where_to_fly(); }

/* Speed that keeps up with the Kong's last step and makes up 1/2^shift of the distance. */
static u16 follow_speed(u32 goal, u32 goal_before, u32 place, u16 above, int shift)
{
    u32 step = goal - goal_before, way = goal_before - place - ((u32)above << 16);
    Tmp2A = step;
    Tmp2C = step >> 16;
    u32 speed = step + (u32)((s32)way >> shift);
    Tmp2E = speed;
    Tmp30 = speed >> 16;
    return speed >> 8;
}
static u32 both(u16 high, u16 low) { return (u32)high << 16 | low; }
/* $B8EBA9 */
static void companion_speed(void)
{
    u16 o = me();
    where_to_fly();
    OBJ_XTARGET(o) = follow_speed(both(Tmp1C, Tmp1A), both(OBJ_5E(o), OBJ_5C(o)), both(OBJ_X(o), OBJ_X_FRACTION(o)), 0, 5);
    OBJ_YTARGET(o) = follow_speed(both(Tmp20, Tmp1E), both(OBJ_62(o), OBJ_60(o)), both(OBJ_Y(o), OBJ_Y_FRACTION(o)), OBJ_64(o), 4);
    OBJ_5C(o) = Tmp1A;
    OBJ_5E(o) = Tmp1C;
    OBJ_60(o) = Tmp1E;
    OBJ_62(o) = Tmp20;
}
NATIVE(0xB8EBA9, companion_speed, RTS, 0) { companion_speed(); }

/* $B8EC6A: in front of the level when the Kong is; always in the two worlds 2 and $11 (probably) */
static void companion_layer(u16 bird)
{
    if (W16(0x076D) == 2 || W16(0x076D) == 0x11) OBJ_ATTR(bird) |= ATTR_PRIORITY;
    else copy_layer(active_kong(), bird);
}
NATIVE(0xB8EC6A, companion_layer, RTS, 0) { y_is_object(); companion_layer(cpu.y); }

static void companion_flies(void)
{
    u16 o = me();
    if (Companion == 0) {                       /* somebody has sent it away */
        start_animation(0x0120);
        original(0xB68021, RTL);
        OBJ_STATE(o)++;
        OBJ_ATTR(o) |= ATTR_PRIORITY;
        OBJ_ORDER(o) = 0xF4;
        OBJ_COLLIDES(o) = 0;
        Companion = 0;
        return;
    }
    companion_layer(other_object(Companion));
    companion_speed();
    approach_x_target(9);
    approach_y_target(0x0C);
    move_freely();
    run_animation();
    if (!out_of_picture()) { OBJ_66(o) = 0x00F0; return; }
    u16 left = OBJ_66(o) - 1;                   /* it is given up after 240 frames */
    if (!(left & 0x8000)) { OBJ_66(o) = left; return; }
    remove_object();
    Companion = 0;
}
static void companion_comes(void)
{
    u16 o = Companion = me();
    OBJ_STATE(o)++;
    where_to_fly();
    OBJ_5C(o) = Tmp1A;
    OBJ_5E(o) = Tmp1C;
    OBJ_60(o) = Tmp1E;
    OBJ_62(o) = Tmp20;
    OBJ_66(o) = 0x00F0;
    companion_flies();
}
static void companion_leaves(void)
{
    run_movement();
    run_animation();
    OBJ_CONSTANTS(me()) = rom16(NUMBERS_OF_LEAVING);
    if ((u16)(CameraY + 0x00E0) < OBJ_Y(me()) && out_of_picture()) remove_object_one_slot();
}
static void (*const companion_states[])(void) = { companion_comes, companion_flies, companion_leaves };
NATIVE(0xB8EB00, companion, OBJ, 0) { y_is_this(); RUN_STATE(companion_states); }

/* ---- the picture of the animal at the edge of the screen, the signs, the crates ------------------------------------------------------------------ */

/* $B8ECA5: type $254: the picture: flies to its place (0), stays as long as there is a partner and the animal is the same (1), blinks and goes (2) */
static void icon_goes(void) { remove_object_one_slot(); MountIcon = 0; }
static void icon_comes(void)
{
    u16 o = me();
    if (!(--OBJ_5E(o) & 0x8000)) return;
    original(0xBBC809, RTL);                    /* one step to its place; negative: it is there */
    if (cpu.n) OBJ_STATE(o)++;
}
static void icon_stays(void)
{
    u16 o = me();
    if (GameFlags & GF_PARTNER) { if (MountType != OBJ_60(o)) icon_goes(); return; }
    OBJ_STATE(o)++;
    OBJ_5E(o) = 0x40;
}
static void icon_blinks(void)
{
    u16 o = me(), left = --OBJ_5E(o);
    if (left & 0x8000) { icon_goes(); return; }
    if (left < 0x0A || (left < 0x20 ? FrameCount % 2 == 0 : FrameCount % 4 == 0)) OBJ_VISIBLE(o) ^= 0x4000;
}
static void (*const icon_states[])(void) = { icon_comes, icon_stays, icon_blinks };
NATIVE(0xB8ECA5, mount_icon, OBJ, 0) { y_is_this(); RUN_STATE(icon_states); }

/* $B8ED11: makes it, when both Kongs are in one animal */
void show_mount_icon(void)
{
    if (!(GameFlags & GF_PARTNER) || MountType == 0) return;
    if (MountIcon != 0) remove_this(other_object(MountIcon));
    make_object((mount_index() >> 1) + 0x40);
    u16 icon = MountIcon = NewObject;
    OBJ_FRAME(icon) = rom16(0xB9B658 + OBJ_FRAME(icon));
    cpu.x = icon;
    call_with(0xBBC806, OBJ_5C(icon));
}
NATIVE(0xB8ED11, show_mount_icon, RTL, 0) { show_mount_icon(); }

/* $B8ED9A: is it at the sign: at most 16 pixels beside it and not more than 8 below */
static bool at_sign(u16 sign, u16 o)
{
    return !((u16)(OBJ_Y(sign) + 8 - OBJ_Y(o)) & 0x8000) && (u16)(OBJ_X(sign) - OBJ_X(o) + 0x10) < 0x20;
}
/* $B8EDF1: what the request needs to know: a prize (probably) and its place, two signed bytes from the sign, mirrored with the Kong */
static u16 signed_byte(u16 b) { return (u16)(s16)(s8)b; }
static void sign_arguments(void)
{
    sound(0x0429); sound(0x052A); sound(0x062B); sound(0x072C);
    u16 sign = me();
    RequestArg(0) = OBJ_5E(sign);
    RequestArg(1) = OBJ_X(sign) + mirrored(active_kong(), signed_byte(OBJ_64(sign)));
    RequestArg(2) = OBJ_Y(sign) + signed_byte(OBJ_64(sign) >> 8);
    RequestArg(3) = OBJ_60(sign);
    RequestArg(4) = OBJ_62(sign);
}
NATIVE(0xB8EDF1, sign_arguments, RTS, 0) { sign_arguments(); }

/* $B8ED4B: type $258: the sign "no such animal": OBJ_5C is the type that it stops. A ridden one: request, one that walks alone: message 3 */
NATIVE(0xB8ED4B, no_animal_sign, OBJ, 0)
{ y_is_this();
    u16 sign = me(), only_for = OBJ_CONSTANTS(sign);
    if (only_for != 0) {
        OBJ_CONSTANTS(sign) = 0;
        if (only_for != W16(0x05B7)) { remove_object(); return; }
    }
    u16 type = OBJ_5C(sign);
    if (Companion != 0 && type == OBJ_TYPE(companion())) {
        if (at_sign(sign, Companion) && request(REQ_COMPANION_LEAVES)) sign_arguments();
        leave();
        return;
    }
    Tmp1A = type;
    u16 animal = active_kong();
    if (MountType != type) {
        for (animal = OBJECTS_FIRST + 2 * OBJECT_SIZE; animal != OBJECTS_END && OBJ_TYPE(animal) != type; animal += OBJECT_SIZE) { }
        if (animal == OBJECTS_END) { leave(); return; }
    }
    if (at_sign(sign, animal)) {
        if (MountType == 0) OBJ_MESSAGE(animal) = 3;
        else if (request(REQ_NO_ANIMALS)) sign_arguments();
    }
    leave();
}

/* $B8EE58: type $25C: moves to its place, then becomes the animal itself: the spawn number is in the level's table, at OBJ_5C */
NATIVE(0xB8EE58, animal_to_be, OBJ, 0)
{ y_is_this();
    run_movement();
    if (!cpu.c) return;
    u16 o = NewObject = me();
    give_palette_back(o);
    u16 palette = OBJ_ATTR(o) & 0x01E0;
    if (palette == 0x01E0) OBJ_ATTR(o) = 0;     /* else nothing: the original computes the difference and drops it */
    ASSUME(OBJ_5C(o) < 0x0C8A && OBJ_5C(o) % 2 == 0);      /* the table of kinds ends there, at its first script ($FF0CC9) */
    cpu.x = OBJ_5C(o);
    cpu.y = rom16(SPAWN_BY_KIND + OBJ_5C(o));
    cpu.a = cpu.y;
    original(0xBB858E, RTL);
}

/* $B8EF45: makes the animal `type` (or the companion): spawn numbers $60, $62, ... */
void make_thing(u16 type) { make_object(((u16)(type - TYPE_ELEPHANT) >> 1) + 0x60); }
NATIVE(0xB8EF45, make_thing, RTS, 0) { ASSUME(cpu.a >= TYPE_ELEPHANT && cpu.a <= TYPE_COMPANION && cpu.a % 4 == 0); make_thing(cpu.a); }

void native_kong_takes(void);                   /* $BEC176, $BEC2F9: engine's, which know the two tests that $1864 can hold */
void native_kong_contact(void);
/* $B8EE88: type $250: the crate with an animal's picture. OBJ_60: 1 = that animal is about already */
static void crate_stays(void)
{
    u16 o = me();
    bool open = was_struck(0x0038) != NOT_STRUCK;
    if (!open) {
        load_own_box();
        cpu.a = OBJ_5E(o) != 0 ? OBJ_5E(o) : 0x08FB;          /* has a Kong got into it? */
        if (OBJ_5E(o) != 0) native_kong_takes(); else native_kong_contact();
        open = cpu.c;
    }
    if (!open) { leave(); return; }
    OBJ_FRAME(o) = rom16(0xB9B6E7 + 0x60);
    OBJ_STATE(o)++;
    OBJ_5E(o) = 4;
    make_object(0x0014);
    sound(0x041D); sound(0x071E); sound(0x051F); sound(0x0620);
}
static void crate_begins(void)
{
    u16 o = me(), other = OBJECTS_FIRST;
    OBJ_STATE(o)++;
    while (other < OBJECTS_END && OBJ_TYPE(other) != OBJ_5C(o)) other += OBJECT_SIZE;
    OBJ_60(o) = other < OBJECTS_END;
    if (OBJ_60(o) && (LevelFlags2 & 0x0200)) { remove_object_one_slot(); return; }
    crate_stays();
}
static void crate_opens(void)
{
    u16 o = me();
    if (!(--OBJ_5E(o) & 0x8000)) return;
    remove_object_one_slot();
    if (OBJ_60(o) != 0) return;
    OBJ_TYPE(o)++;                              /* keeps the block while the animal is made */
    make_thing(OBJ_5C(o));
    OBJ_TYPE(o) = 0;
    OBJ_X(NewObject) = OBJ_X(o);
    OBJ_Y(NewObject) = OBJ_Y(o);
}
static void (*const crate_states[])(void) = { crate_begins, crate_stays, crate_opens };
NATIVE(0xB8EE88, animal_crate, OBJ, 0) { y_is_this(); RUN_STATE(crate_states); }

/* ---- the place where a level begins or ends ($B8E2E8-$B8E368), and level $49's walk ($B8F299) ------------------------------------------------------------ */

NATIVE(0xB8E2E8, place_marker, OBJ, 0) { y_is_this(); if (PlaceFlags & 0x0180) leave(); else original(0xBB85A3, RTL); }

/* $B8E334: blinks when it is the one that is meant ($05A3) */
static void show_or_hide_place(void)
{
    u16 o = me(), hidden = OBJ_VISIBLE(o) & HIDDEN;
    if (hidden != 0 && hidden != HIDDEN) return;
    bool blinks = o == W16(0x05A3) || (W16(0x1D53) != 0 && W16(0x04A4) == 0);
    if (blinks && FrameCount % 4 == 0) OBJ_VISIBLE(o) |= HIDDEN; else OBJ_VISIBLE(o) &= ~HIDDEN;
}
NATIVE(0xB8E334, show_or_hide_place, RTS, 0) { show_or_hide_place(); }
NATIVE(0xB8E2FE, blinking_place, OBJ, 0)
{ y_is_this();
    if (!(PlaceFlags & 0x0180)) { original(0xBB85A3, RTL); return; }
    show_or_hide_place();
    if (me() != W16(0x05A3)) leave();
}
/* the object stands for a group of the level's things: OBJ_5C, 1-32; $1780 = address in $7E of the table of the groups' lists */
static bool group_known(void)
{
    u16 table = W16(0x1780), group = OBJ_5C(me()) - 1;
    return table >= 0x2000 && table < 0xFFC0 && group < 32 && W16(table + group * 2) >= 0x2000;          /* the list, in $7E, too: an invented one lies in the stack */
}
bool leave_group_if_away(void);                 /* $BBAC47, $BBAC30: engine's, c/engine_away.c */
void leave_group(void);
static void place_b(void) { ASSUME(group_known()); leave_group_if_away(); }
NATIVE(0xB8E31E, place_a, OBJ, 0) { y_is_this(); if (PlaceFlags & 0x0180) place_b(); else { ASSUME(group_known()); leave_group(); } }
NATIVE(0xB8E32D, place_b, OBJ, 0) { y_is_this(); place_b(); }

/* $B8F299: type $13C: who comes past it is carried away */
NATIVE(0xB8F299, carries_away, OBJ, 0)
{ y_is_this();
    ASSUME(cpu.x == 0);                         /* one state */
    if (OBJ_X(active_kong()) >= OBJ_X(me()) && request(REQ_CARRIED_AWAY)) remove_object(); else leave();
}

/* ---- left over from development: $B8E369, $B8E3A3 ------------------------------------------------------------------------------------------------ */

/* $B8E369: the active Kong flies about, state 00 */
NATIVE(0xB8E369, begin_free_flight, RTL, 0)
{
    PlaceFlags = PLACE_FREE_FLIGHT;
    u16 k = CurObject = active_kong();
    AnimKong = ActiveKongData;
    OBJ_STATE(k) = OBJ_XSPEED(k) = OBJ_XTARGET(k) = OBJ_YSPEED(k) = OBJ_YTARGET(k) = 0;
    OBJ_VISIBLE(k) &= ~HIDDEN;
    OBJ_COLLIDES(k) = COLLIDES_KONG;
    if (!(Pad1Held & PAD_L) && MountType == 0) kong_animation(0x01);
}

/* $B8E3A3: with B held it moves by whole pixels through everything, else with a speed; Y: fast, X: one step for each press */
void free_flight(void)
{
    u16 k = me(), pad = Pad1Held, speed = 2;
    if (pad & (PAD_X | PAD_Y)) { speed = 7; if (!(pad & PAD_Y)) { speed = 1; pad = Pad1New; } }
    Tmp1C = pad;
    if (Pad1Held & PAD_B) {
        Tmp1A = speed;
        if (pad & (PAD_LEFT | PAD_RIGHT)) OBJ_X(k) += pad & PAD_LEFT ? -speed : speed;
        if (pad & (PAD_UP | PAD_DOWN)) OBJ_Y(k) += pad & PAD_UP ? -speed : speed;
        return;
    }
    speed = Tmp1A = speed << 8;
    OBJ_XSPEED(k) = !(pad & (PAD_LEFT | PAD_RIGHT)) ? 0 : pad & PAD_LEFT ? -speed : speed;
    OBJ_YSPEED(k) = !(pad & (PAD_UP | PAD_DOWN)) ? 0 : pad & PAD_UP ? -speed : speed;
    walk_move();
}
NATIVE(0xB8E3A3, free_flight, RTL, 0) { free_flight(); }
