/* The Kongs, 1: what their states, buttons and requests share: which Kong is worked on, requests, gravity, places, water, trail. docs/kongs.md */
#include "kong.h"

/* ---- the Kong that is worked on ---------------------------------------------------------------------------- */

static void work_on(u16 kong, u16 data)
{
    ASSUME(is_kong(kong) && (data == KONG_1_DATA || data == KONG_2_DATA));      /* the four words at $04F9 are written only below and at $B89CBD */
    AnimKong = data;
    CurObject = kong;
    Constants = OBJ_CONSTANTS(kong);
}
static void selected(void) { cpu.x = CurObject; cpu.y = AnimKong; cpu.a = Constants; }

/* $B89C4C */
void select_active_kong(void) { work_on(ActiveKong, ActiveKongData); }
NATIVE(0xB89C4C, select_active_kong, RTL, A | X | Y) { select_active_kong(); selected(); }

/* $B89C3C */
void select_other_kong(void) { work_on(OtherKong, OtherKongData); }
NATIVE(0xB89C3C, select_other_kong, RTL, A | X | Y) { select_other_kong(); selected(); }

/* $B89C37 */
void select_kong(u16 kong) { if (kong == ActiveKong) select_active_kong(); else select_other_kong(); }
NATIVE(0xB89C37, select_kong, RTL, A | X | Y) { select_kong(cpu.x); selected(); }

/* $B8829F, $B882A9: the drawing order; bit 6 (nearer than something of the level, probably) stays */
void set_order(u16 object, u16 order) { OBJ_ORDER(object) = (order & ~0x0040) | (OBJ_ORDER(object) & 0x0040); }
NATIVE(0xB8829F, set_order_x, RTS, X | Y | C) { x_is_object(); set_order(cpu.x, cpu.a); }
NATIVE(0xB882A9, set_order_y, RTS, X | Y | C) { y_is_object(); set_order(cpu.y, cpu.a); }

/* $B89C62: 0: Kong 1 is the active one, else Kong 2 */
void set_active_kong(u16 who)
{
    KongInFront = who;
    WhoLeads = who + 1;
    ActiveKong     = who == 0 ? KONG_1 : KONG_2;
    ActiveKongData = who == 0 ? KONG_1_DATA : KONG_2_DATA;
    OtherKong      = who == 0 ? KONG_2 : KONG_1;
    OtherKongData  = who == 0 ? KONG_2_DATA : KONG_1_DATA;
    OBJ_COLLIDES(ActiveKong) = COLLIDES_KONG;
    set_order(ActiveKong, ORDER_ACTIVE);
    OBJ_COLLIDES(OtherKong) = 0;
    set_order(OtherKong, ORDER_OTHER);
}
NATIVE(0xB89C62, set_active_kong, RTL, X | C) { set_active_kong(cpu.a); }

/* $B89C5C */
void swap_active_kong(void) { set_active_kong(KongInFront ^ 1); }
NATIVE(0xB89C5C, swap_active_kong, RTL, X) { swap_active_kong(); }

/* a number from the table of another object. The original puts the table's address into $42-$44. */
u16 constant_of(u16 object, u16 offset)
{
    Tmp42 = OBJ_CONSTANTS(object);
    Tmp44 = W16(0x006C);
    ASSUME(W8(0x44) == 0xFF && (u32)Tmp42 + offset <= 0xFFFF);          /* see number_in_bank_ff() in c/kong.h */
    return mem16(((u32)W8(0x44) << 16 | Tmp42) + offset);
}
NATIVE(0xB89C2C, constant_of, RTS, A | X | Y) { x_is_object(); cpu.a = constant_of(cpu.x, cpu.y); }

/* ---- flags of the states, requests ------------------------------------------------------------------------- */

/* the second word of each entry of the table $B8A191 */
u16 state_flags(u16 kong) { ASSUME(OBJ_STATE(kong) < STATE_COUNT); return rom16(STATE_TABLE + 2 + (u16)(OBJ_STATE(kong) << 2)); }

/* $B8A371 */
u16 flags_of_active(void) { return state_flags(active_kong()); }
NATIVE(0xB8A371, flags_of_active, RTS, A) { cpu.a = flags_of_active(); }

/* $B8E24E */
bool active_has_flag(u16 flags) { return flags_of_active() & flags; }
NATIVE(0xB8E24E, active_has_flag, RTS, A | Z) { cpu.a = flags_of_active() & cpu.a; cpu.z = cpu.a == 0; }

/* $B88307: true = the level is being left by the active Kong */
static bool active_leaves(void) { return active_has_flag(SF_LEFT); }
NATIVE(0xB88307, active_leaves, RTL, C) { cpu.c = active_leaves(); }

/* $B8831A: OtherObject is the partner, and it does not fly. False (carry clear) then: the caller lets it alone (probably) */
static bool not_the_partner(void) { return OtherObject != OtherKong || (state_flags(OtherKong) & SF_THROWN); }
NATIVE(0xB8831A, not_the_partner, RTL, X | Y | C) { cpu.c = not_the_partner(); }

/* $B8E22A: OtherObject is a Kong whose state has one of the flags. It may be anything else, too (level 58: a caller that has found nothing): then false; the original
 * reads that object's state before it asks, and does not use it. */
bool other_object_has_flag(u16 flags)
{
    return (OtherObject == ActiveKong || OtherObject == OtherKong) && (state_flags(OtherObject) & flags);
}
NATIVE(0xB8E22A, other_object_has_flag, RTL, X | Y | C) { cpu.c = other_object_has_flag(cpu.a); }

/* $B8E25D: true = the partner cannot come out of a barrel now */
static bool no_tag_now(void) { return partner_there() || !active_has_flag(SF_NO_PARTNER); }
NATIVE(0xB8E25D, no_tag_now, RTL, C) { cpu.c = no_tag_now(); }

/* $B882B6: files a request. The higher number of a frame wins; those below $2B are not taken while the active Kong is busy. */
bool request(u16 number)
{
    if (number <= Request) return false;
    if (number < REQ_NOTHING && active_has_flag(SF_BUSY)) return false;
    Request = number;
    RequestObject = CurObject;
    return true;
}
NATIVE(0xB882B6, request, RTL, X | Y | C) { cpu.c = !request(cpu.a); }

/* ---- the level is over ---- */

/* $B8837A: the picture goes dark, once */
void leave_level(void)
{
    if (GameFlags & GF_LEAVING) return;
    GameFlags |= GF_LEAVING;
    set_brightness(0x820F);
}
NATIVE(0xB8837A, leave_level, RTL, 0) { leave_level(); }

/* $B88368: the same from the pause and out of a barrel that leads away: no Kong is seen any more */
void leave_at_once(void)
{
    OBJ_STATE(active_kong()) = STATE_WAIT_FADE;
    OBJ_5C(ActiveKong) = 0;
    OBJ_STATE(other_kong()) = STATE_ABSENT;
    leave_level();
}
NATIVE(0xB88368, leave_at_once, RTL, 0) { leave_at_once(); }

/* ---- speeds -------------------------------------------------------------------------------------------------- */

/* The largest fall and the gravity of the Kong's block. Only the swordfish has numbers of its own, other ones with a rider than when a Kong has been
 * turned into it. */
static bool is_swordfish(void) { return MountType == TYPE_SWORDFISH; }
u16 rider_column(void) { return Mount != 0 ? KC_DIVE_RIDER : 0; }

/* $B8E15A */
void gravity_rising(void) { KD_GRAVITY(this_data()) = constant(is_swordfish() ? KC_DIVE_GRAVITY_RISING : KC_GRAVITY_RISING); }
NATIVE(0xB8E15A, gravity_rising, RTL, X | Y) { gravity_rising(); cpu.y = AnimKong; }
/* $B8E179 */
void gravity_falling(void) { KD_GRAVITY(this_data()) = constant(is_swordfish() ? KC_DIVE_GRAVITY : KC_GRAVITY); }
NATIVE(0xB8E179, gravity_falling, RTL, X | Y) { gravity_falling(); cpu.y = AnimKong; }
/* $B8E198 */
void normal_fall_max(void) { KD_FALL_MAX(this_data()) = constant(is_swordfish() ? KC_DIVE_FALL_MAX + rider_column() : KC_FALL_MAX); }
NATIVE(0xB8E198, normal_fall_max, RTL, X | Y) { normal_fall_max(); cpu.y = AnimKong; }
/* $B8E1BE */
void sinking_fall_max(void) { KD_FALL_MAX(this_data()) = constant(is_swordfish() ? KC_DIVE_SINK_MAX + rider_column() : KC_FALL_MAX_SINK); }
NATIVE(0xB8E1BE, sinking_fall_max, RTL, X | Y) { sinking_fall_max(); cpu.y = AnimKong; }
/* $B8E1E4, $B8E1EF: for the partner that jumps off the shoulders */
void put_down_gravity(void) { KD_GRAVITY(this_data()) = constant(KC_GRAVITY_PUT_DOWN); }
NATIVE(0xB8E1E4, put_down_gravity, RTL, X | Y) { put_down_gravity(); cpu.y = AnimKong; }
void put_down_fall_max(void) { KD_FALL_MAX(this_data()) = constant(KC_FALL_MAX_PUT_DOWN); }
NATIVE(0xB8E1EF, put_down_fall_max, RTL, X | Y) { put_down_fall_max(); cpu.y = AnimKong; }

/* $B8A035 */
void kong_gravity(void)
{
    u16 k = this_object(), d = this_data();
    u16 speed = OBJ_YSPEED(k) + KD_GRAVITY(d);
    if (!(speed & 0x8000) && speed >= KD_FALL_MAX(d)) speed = KD_FALL_MAX(d);
    OBJ_YSPEED(k) = speed;
}
NATIVE(0xB8A035, kong_gravity, RTS, X | Y) { kong_gravity(); cpu.x = CurObject; cpu.y = AnimKong; }

/* $B8A04C: OBJ_XSPEED goes a part of the way to its goal; on slippery ground a smaller part */
void approach_goal(void)
{
    u16 rate = KC_RATE;
    if (OBJ_CONTACT_WORD(this_object()) & STANDS) {
        if (LevelFlags & 0x0040) rate = KC_RATE_ICE_2;
        if (LevelFlags & 0x0020) rate += 8;
    }
    approach_x_target(constant(rate));
}
NATIVE(0xB8A04C, approach_goal, RTS, X | Y) { approach_goal(); cpu.x = cpu.y = CurObject; }

/* $B8E0AE: looks where it wants to go; without a goal nothing changes */
void face_goal(void) { u16 k = this_object(); if (OBJ_XTARGET(k) != 0) face(k, OBJ_XTARGET(k) >> 1); }
NATIVE(0xB8E0AE, face_goal, RTS, X) { face_goal(); cpu.x = CurObject; }

/* $B8E0BF */
void gravity_when_falling(void) { if (!(OBJ_YSPEED(this_object()) & 0x8000)) gravity_falling(); }
NATIVE(0xB8E0BF, gravity_when_falling, RTS, X) { gravity_when_falling(); cpu.x = CurObject; }

/* $B88643: for one who begins or ends riding: a quarter of the speeds is left */
void slow_to_quarter(u16 o)
{
    OBJ_XTARGET(o) = 0;
    OBJ_XSPEED(o) = asr(OBJ_XSPEED(o), 2);
    OBJ_YTARGET(o) = 0;
    OBJ_YSPEED(o) = asr(OBJ_YSPEED(o), 2);
}
NATIVE(0xB88643, slow_to_quarter, RTS, X) { x_is_object(); slow_to_quarter(cpu.x); }

/* $B8E2B4: the speed of the roll, forwards */
void set_roll_goal(void) { u16 k = this_object(); OBJ_XTARGET(k) = mirrored(k, KD_ROLL_SPEED(this_data())); }
NATIVE(0xB8E2B4, set_roll_goal, RTS, X) { x_is_this(); set_roll_goal(); }

/* ---- moving ---------------------------------------------------------------------------------------------------- */

static u16 sign_word(u16 v) { return v & 0x8000 ? 0xFFFF : 0; }
static void add_fine(u16 at, u16 speed)         /* 24 bits: fraction, pixels */
{
    u32 sum = W16(at) + speed;
    W16(at) = sum;
    W8(at + 2) += (sign_word(speed) & 0xFF) + (sum >> 16);
}

/* $B8E0CA, $B8E0E4: by the speed, without looking at the map */
void move_x_freely(void) { u16 k = this_object(); Tmp3E = sign_word(OBJ_XSPEED(k)); add_fine(k + 0x11, OBJ_XSPEED(k)); }
NATIVE(0xB8E0CA, move_x_freely, RTS, X) { move_x_freely(); cpu.x = CurObject; }
void move_y_freely(void) { u16 k = this_object(); Tmp3E = sign_word(OBJ_YSPEED(k)); add_fine(k + 0x15, OBJ_YSPEED(k)); }
NATIVE(0xB8E0E4, move_y_freely, RTS, X) { move_y_freely(); cpu.x = CurObject; }

/* $B8E1FB: both. Result: what the original has in A then (body_box() wants it): the high bytes of the fine place and of Y */
u16 move_freely(void)
{
    u16 k = this_object();
    add_fine(k + 0x11, OBJ_XSPEED(k));
    add_fine(k + 0x15, OBJ_YSPEED(k));
    return (OBJ_Y_FINE(k) & 0xFF00) | W8(k + 0x17);
}
NATIVE(0xB8E1FB, move_freely, RTS, A | X) { cpu.a = move_freely(); cpu.x = CurObject; }

static void move_at_speed(u16 k, u16 speed)     /* one step at another speed; its own one is put back after it, whatever the move has made of it */
{
    u16 kept = OBJ_XSPEED(k);
    OBJ_XSPEED(k) = speed;
    walk_move();
    OBJ_XSPEED(CurObject) = kept;               /* the original takes X from the move here: MoveWithGround leaves the object being run in it */
}

/* $B8A0F7: with the ground, and in a current the more of it is felt the slower the Kong swims */
void move_with_current(void)
{
    u16 current = Current;
    if (current == 0) { walk_move(); return; }
    u16 k = this_object(), speed = OBJ_XSPEED(k);
    bool against = speed & 0x8000;              /* the current is taken to go to the right (probably) */
    if (MountType == 0) {
        if (against) { move_at_speed(k, speed + current); return; }
        u16 rest = speed - constant(KC_SWIM);
        if (rest & 0x8000) rest = 0;
        else {
            rest >>= 1;
            if (k != Kong2Object) { Tmp1A = rest; rest += rest >> 1; }
        }
        move_at_speed(k, speed + current - (rest >> 1));
    } else if (against || (speed == 0 && looks_left(k))) {
        u32 sum = (u16)(speed << 1) + current + (against ? 1 : 0);      /* the carry of the shift is added, too */
        move_at_speed(k, asr(sum, 1));
    } else {
        u16 above = speed - 0x0200;
        if (above & 0x8000) above = 0;
        move_at_speed(k, speed + asr(current - (above >> 1), 2));
    }
}
NATIVE(0xB8A0F7, move_with_current, RTS, X) { move_with_current(); cpu.x = CurObject; }

/* $B8E0FE: the active Kong stays 16 pixels inside the picture; both stay above and below what $C6 and $C8 say (0 = no limit) */
void keep_in_picture(void)
{
    cpu.db = 0xB8;
    u16 k = this_object();
    if (k != OtherKong) {
        bool narrow = LevelNumber == 0x60;
        u16 left = CameraX + (narrow ? 0x15 : 0x10), right = left + (narrow ? 0xD6 : 0xE0);
        if (left >= OBJ_X(k)) OBJ_X(k) = left;
        else if (right < OBJ_X(k)) OBJ_X(k) = right;
    }
    if (GameFlags & GF_LOST) return;
    u16 limit = W16(0x00C6);
    if (limit == 0 || limit >= OBJ_Y(k)) {
        limit = W16(0x00C8);
        if (limit == 0 || limit >= OBJ_Y(k)) return;
    }
    OBJ_Y(k) = limit;
    OBJ_CONTACT_WORD(k) |= ON_GROUND;
}
NATIVE(0xB8E0FE, keep_in_picture, RTS, X) { keep_in_picture(); cpu.x = CurObject; }

/* ---- the map ---- */

/* $B8C94F: the height that the map gives for a place in the level; negative = none. $6E remembers who asked. */
u16 map_height(u16 who, u16 x, u16 y)
{
    ASSUME(ground_routine_known() && map_loaded());
    Tmp1C = y;
    Tmp1A = x - 0x0100;
    cpu.x = who;
    GroundAnswer g = ask_ground(x, y, who, cpu.y);
    cpu.y = g.y; cpu.c = g.c;
    return cpu.a = g.height;
}
NATIVE(0xB8C94F, map_height, RTL, A | X | Y) { x_is_object(); map_height(cpu.x, cpu.a, Tmp1C); }
NATIVE(0xB8C94B, map_height_under, RTL, A | X | Y) { x_is_object(); map_height(cpu.x, OBJ_X(cpu.x), cpu.a); }
NATIVE(0xB8C949, map_height_at_feet, RTL, A | X | Y) { x_is_object(); map_height(cpu.x, OBJ_X(cpu.x), OBJ_Y(cpu.x)); }

/* $B8C936: the map counts upwards from $6300 */
static u16 to_level(u16 height) { return height & 0x8000 ? NO_GROUND_Y : 0x6300 - height; }
u16 height_at(u16 who, u16 x, u16 y) { return to_level(map_height(who, x, y)); }
static void height_result(u16 height) { cpu.a = to_level(height); cpu.c = height >> 15; }
NATIVE(0xB8C926, height_at, RTS, A | X | C) { x_is_object(); height_result(map_height(cpu.x, cpu.a, Tmp1C)); }
NATIVE(0xB8C92C, height_under, RTS, A | X | C) { x_is_object(); height_result(map_height(cpu.x, OBJ_X(cpu.x), cpu.a)); }
NATIVE(0xB8C932, height_at_feet, RTS, A | X | C) { x_is_object(); height_result(map_height(cpu.x, OBJ_X(cpu.x), OBJ_Y(cpu.x))); }
NATIVE(0xB8C91E, height_at_far, RTL, A | X | C) { height_result(map_height(cpu.x, cpu.a, Tmp1C)); }

/* ground that hurts. True: a hit was filed, with its sound and picture */
static bool hurt_by_ground(u16 k)
{
    if (!(OBJ_GROUND(k) & 0x0100)) return false;
    if ((OBJ_CONTACT_WORD(k) & 0x1001) != ON_GROUND) return false;          /* on the ground itself, not on an object */
    if (OBJ_COLLIDES(k) & 0x0100) return false;                             /* protected */
    if (!request(REQ_HIT)) return false;
    sound_effect(0x0768);
    make_object(0x0074);
    return true;
}

/* $B8C56B: the thrown partner asks */
bool check_deadly_ground(void) { return hurt_by_ground(this_object()); }
NATIVE(0xB8C56B, check_deadly_ground, RTS, C) { cpu.c = !check_deadly_ground(); }

/* $B8C4F8: hurt by the ground, or fallen out of the picture ($120 pixels below its top): that costs a life, in a bonus level only the bonus.
 * Result: X, which the state $1D goes on with. It is the Kong's, but not after a hit: there it is what make_object() left. */
u16 check_ground_below(void)
{
    u16 k = this_object();
    if ((u16)(OBJ_Y(k) - CameraY - 0x0120) & 0x8000) return hurt_by_ground(k) ? cpu.x : k;
    if (k == OtherKong) { absent(k); return k; }
    if (OBJ_STATE(k) == STATE_BARREL_SHOT && (OBJ_62(k) & 0xFF)) return k;  /* shot out of the level */
    if (LevelKind == 2) { request(REQ_BONUS_LOST); FreezeFlags = 3; }
    else request(REQ_FELL);
    return k;
}
NATIVE(0xB8C4F8, check_ground_below, RTS, X) { cpu.x = check_ground_below(); }

/* ---- protection, blinking ------------------------------------------------------------------------------------- */

/* $B8C5A0: after a hit: 112 frames, 96 of them blinking; in deep water half as long again */
void protect(void)
{
    u16 d = this_data();
    OBJ_COLLIDES(this_object()) = COLLIDES_PROTECTED;
    KD_BLINK(d)     = DeepWater == 0 ? 0x60 : 0x90;
    KD_PROTECTED(d) = DeepWater == 0 ? 0x70 : 0xA8;
}
NATIVE(0xB8C5A0, protect, RTS, X | Y) { protect(); cpu.x = CurObject; cpu.y = AnimKong; }

/* $B8C5C7: without blinking; a longer protection stays */
void protect_for(u16 frames)
{
    u16 d = this_data();
    if ((u16)(frames - KD_PROTECTED(d)) & 0x8000) return;
    KD_PROTECTED(d) = frames;
    OBJ_COLLIDES(this_object()) = COLLIDES_PROTECTED;
}
NATIVE(0xB8C5C7, protect_for, RTS, 0) { protect_for(cpu.a); }

/* $B8C616: the active Kong flashes for ShockTime frames */
static void shock(void)
{
    if (this_object() != ActiveKong || ShockTime == 0) return;
    sound_loop(0x0509);
    ShockTime--;
    if (ShockTime & 2) W16(0x1959) |= 0x0080; else W16(0x1959) &= ~0x0080;
    original(0xBB8600, RTL);                    /* the palette, probably */
}
NATIVE(0xB8C616, shock, RTS, 0) { shock(); }

/* $B8C647 */
static void count_protection(void)
{
    u16 d = this_data();
    if (KD_PROTECTED(d) == 0) return;
    OBJ_COLLIDES(this_object()) = --KD_PROTECTED(d) != 0 ? COLLIDES_PROTECTED : COLLIDES_KONG;
}
NATIVE(0xB8C647, count_protection, RTS, X | Y) { count_protection(); cpu.x = CurObject; cpu.y = AnimKong; }

/* $B8C607: seen again. The special ways of drawing (low bits) need bit 15. */
void show_kong(void)
{
    u16 k = this_object(), look = OBJ_VISIBLE(k) & ~HIDDEN;
    OBJ_VISIBLE(k) = look != 0 ? look | 0x8000 : 0;
}
NATIVE(0xB8C607, show_kong, RTS, 0) { show_kong(); }

/* $B8C5D9: each frame: two frames seen, two not */
void blink(void)
{
    shock();
    count_protection();
    u16 d = this_data(), k = this_object();
    if (KD_BLINK(d) == 0) return;
    if (--KD_BLINK(d) != 0 && !(FrameCount & 2)) OBJ_VISIBLE(k) |= HIDDEN;
    else show_kong();
}
NATIVE(0xB8C5D9, blink, RTS, X | Y) { blink(); cpu.x = CurObject; cpu.y = AnimKong; }

/* $B8F285: no special way of drawing (but a second palette stays), and seen, unless it was hidden */
void normal_look(void)
{
    u16 k = this_object(), look = OBJ_VISIBLE(k) & 0xCFF0;
    OBJ_VISIBLE(k) = look >= 0xCFF0 ? look : look & 0x4FF0;
    OBJ_58(k) = 0;
}
NATIVE(0xB8F285, normal_look, RTS, X) { normal_look(); cpu.x = CurObject; }

/* $B8EC88: takes over priority and bit 6 of the drawing order */
void copy_layer(u16 from, u16 to)
{
    OBJ_ATTR(to) = (OBJ_ATTR(to) & ~ATTR_PRIORITY) | (OBJ_ATTR(from) & ATTR_PRIORITY);
    OBJ_ORDER(to) = (OBJ_ORDER(to) & ~0x0040) | (OBJ_ORDER(from) & 0x0040);
}
NATIVE(0xB8EC88, copy_layer, RTS, X | Y | C) { x_is_object(); y_is_object(); copy_layer(cpu.x, cpu.y); }

/* $B8E2DD: the camera follows as usual again */
void end_camera_lock(void) { W16(0x0474) &= ~0x2000; mount_camera(); }
NATIVE(0xB8E2DD, end_camera_lock, RTS, 0) { end_camera_lock(); }

/* ---- water ----------------------------------------------------------------------------------------------------- */

/* $B8C73A: where the feet are. The surface reaches from 8 to 20 pixels below WaterY. */
u16 water_zone(void)
{
    u16 water = WaterY;
    if (water & 0x8000) return WATER_NONE;
    u16 above = water - OBJ_Y(this_object());
    if ((u16)(above + 20) & 0x8000) return WATER_UNDER;
    return (u16)(above + 8) & 0x8000 ? WATER_SURFACE : WATER_NONE;
}
NATIVE(0xB8C73A, water_zone, RTS, A | X | Z) { cpu.a = water_zone(); cpu.x = CurObject; set_nz(cpu.a); }

/* $B8C6DE: gravity and largest fall in the water */
static void water_gravity(void)
{
    KD_GRAVITY(this_data()) = constant(KC_SWIM_GRAVITY);
    KD_FALL_MAX(this_data()) = constant(KC_SWIM_FALL_MAX);
}
NATIVE(0xB8C6DE, water_gravity, RTS, Y) { water_gravity(); cpu.y = AnimKong; }

/* $B8E587: begins to bob on the water: one of six kinds (table $FF1C18, kind * 2), y = where it was before it fell in */
u16 start_bob(u16 kind, u16 y)
{
    Tmp44 = W16(0x006C);
    Tmp42 = rom16(0xFF1C18 + kind);
    u16 o = this_object();
    OBJ_62(o) = 0;                              /* step */
    OBJ_64(o) = Tmp42;
    OBJ_66(o) = y;
    OBJ_COLLIDES(o) &= ~0x8000;
    return mem16(((u32)W8(0x44) << 16 | Tmp42) + 0x0E);         /* its animation */
}
NATIVE(0xB8E587, start_bob, RTL, A | X | C) { ASSUME(cpu.x % 2 == 0 && cpu.x <= 10); cpu.a = start_bob(cpu.x, cpu.y); cpu.x = CurObject; }

/* $B8E5A6: it is gone from the water in a moment (probably) */
static void end_bob(u16 o) { if (OBJ_62(o) >= 3) OBJ_62(o) = 5; }
NATIVE(0xB8E5A6, end_bob, RTL, X | Y) { x_is_object(); end_bob(cpu.x); }

/* The steps of bobbing. t = the numbers of its kind (bank $FF, 16 bytes; the second set $10 further is for one that carries more):
 * +0 speed upwards, +2 and the depth of the fall: added to it each frame, +4 largest speed up, +6 height, relative to the water, +8/+9 how far it goes up and
 * down later, +A its speed then, +C/+D pauses. */
static u16 bob_word(u16 t, int at) { return mem16((0xFF0000 | t) + at); }
static void bob_next(u16 o) { OBJ_62(o)++; OBJ_YSPEED(o) = 0; }

/* $B8E5E1: falls in: the deeper the higher it fell */
static void bob_fall_in(u16 o, u16 t)
{
    u16 level = WaterY + bob_word(t, 6);
    if (level < OBJ_66(o)) { OBJ_YSPEED(o) = 0; OBJ_62(o) = 2; OBJ_66(o) = 0; return; }
    u16 fell = level - OBJ_66(o);
    u16 more = fell >= 0x100 ? 0xC0 : fell >= 0x40 ? fell - 0x40 : 0;
    OBJ_68(o) = more * 2 + bob_word(t, 2);
    OBJ_YSPEED(o) = bob_word(t, 0);
    OBJ_62(o)++;
}
/* $B8E618: sinks */
static void bob_sink(u16 o, u16 t)
{
    if ((OBJ_CONTACT_WORD(o) & STANDS) == STANDS) { bob_next(o); return; }
    u16 speed = OBJ_YSPEED(o) + OBJ_68(o);
    if (speed & 0x8000) {
        if ((u16)(WaterY + bob_word(t, 6) + 1) < OBJ_Y(o)) { bob_next(o); return; }
        speed = 0x0100;
    }
    OBJ_YSPEED(o) = speed;
}
/* $B8E642: comes up */
static void bob_rise(u16 o, u16 t)
{
    if ((u16)(WaterY + bob_word(t, 6)) >= OBJ_Y(o)) {
        OBJ_YSPEED(o) += 0x0040;
        if (!(OBJ_YSPEED(o) & 0x8000)) { OBJ_62(o)++; OBJ_66(o) = 0; }
        return;
    }
    u16 speed = OBJ_YSPEED(o) - 0x0020;
    OBJ_YSPEED(o) = speed >= bob_word(t, 4) ? speed : bob_word(t, 4);
}
static u16 bob_pause(u16 mask, u16 least)       /* random; the carry of the random number is added, too */
{
    bool top = Random1 >> 15;
    return ((next_random() & mask) + least + top) & 0xFF;
}
/* $B8E670: goes down a little, */
static void bob_down(u16 o, u16 t)
{
    if (!((--OBJ_66(o)) & 0x8000)) return;
    OBJ_YSPEED(o) = bob_word(t, 0x0A);
    if ((u16)((bob_word(t, 9) & 0xFF) + WaterY + bob_word(t, 6)) >= OBJ_Y(o)) return;
    bob_next(o);
    OBJ_66(o) = bob_pause(0x0F, bob_word(t, 0x0D));
}
/* $B8E6A2: ... and up again */
static void bob_up(u16 o, u16 t)
{
    if (!((--OBJ_66(o)) & 0x8000)) return;
    OBJ_YSPEED(o) = -bob_word(t, 0x0A);
    if ((u16)(WaterY - (bob_word(t, 8) & 0xFF) + bob_word(t, 6)) < OBJ_Y(o)) return;
    OBJ_62(o)--;
    OBJ_YSPEED(o) = 0;
    OBJ_66(o) = bob_pause(0x3F, bob_word(t, 0x0C));
}
/* $B8E6D9: pushed under */
static void bob_pushed(u16 o, u16 t)
{
    OBJ_YSPEED(o) = bob_word(t, 0x0A) << 2;
    if ((u16)((bob_word(t, 9) & 0xFF) + WaterY + 1 + bob_word(t, 6) + 1) >= OBJ_Y(o)) return;
    OBJ_62(o)--;
    OBJ_YSPEED(o) = 0;
    OBJ_66(o) = 6;
}
NATIVE(0xB8E5E1, bob_fall_in, RTS, 0) { y_is_this(); ASSUME(cpu.db == 0xFF); bob_fall_in(cpu.y, cpu.a); }
NATIVE(0xB8E618, bob_sink, RTS, 0)    { y_is_this(); ASSUME(cpu.db == 0xFF); bob_sink(cpu.y, cpu.a); }
NATIVE(0xB8E642, bob_rise, RTS, 0)    { y_is_this(); ASSUME(cpu.db == 0xFF); bob_rise(cpu.y, cpu.a); }
NATIVE(0xB8E670, bob_down, RTS, 0)    { y_is_this(); ASSUME(cpu.db == 0xFF); bob_down(cpu.y, cpu.a); }
NATIVE(0xB8E6A2, bob_up, RTS, 0)      { y_is_this(); ASSUME(cpu.db == 0xFF); bob_up(cpu.y, cpu.a); }
NATIVE(0xB8E6D9, bob_pushed, RTS, 0)  { y_is_this(); ASSUME(cpu.db == 0xFF); bob_pushed(cpu.y, cpu.a); }

/* $B8E5B3 */
void bob(bool second)
{
    u16 o = this_object();
    Tmp3A = second ? 0x10 : 0;
    u16 t = OBJ_64(o) + Tmp3A;
    ASSUME(OBJ_62(o) < 6);                      /* start_bob() begins with 0, and the steps go only from one to the next */
    static void (*const step[6])(u16, u16) = { bob_fall_in, bob_sink, bob_rise, bob_down, bob_up, bob_pushed };
    step[OBJ_62(o)](o, t);
}
NATIVE(0xB8E5B3, bob, RTL, 0) { bob(cpu.c); }

/* $B8C6F3: into the water with an animal: it swims */
static void start_riding_water(void)
{
    u16 k = this_object();
    OBJ_COLLIDES(k) &= ~0x0004;
    set_state(k, STATE_RIDE_SURFACE);
    ride_animation(0x0B);
    KD_GRAVITY(this_data()) = 0;
    k = this_object();
    OBJ_XTARGET(k) = 0;
    OBJ_YSPEED(k) = 0;
    if ((u16)(WaterY + 0x14) >= OBJ_Y(k)) {
        OBJ_Y(k) = WaterY + 0x14;
        W16(0x04A2) = WaterY - W8(0x04AD);      /* camera, probably */
    }
    cpu.a = start_bob(0, CameraGroundY);        /* for the box that comes next, see body_box() */
}

/* $B8C6BF */
void start_swimming(void)
{
    PushX = 0;
    PushY = 0;
    if (MountType != 0) { start_riding_water(); return; }
    water_gravity();
    set_state(this_object(), STATE_SWIM);
    kong_animation(0x28);
}
NATIVE(0xB8C6BF, start_swimming, RTS, A | X) { start_swimming(); cpu.x = CurObject; }

/* $B8C687: true = it is in the water now. On its surface only the elephant swims. A is left as in the original: some states hand it to body_box(). */
bool enter_water(void)
{
    cpu.a = WaterY;
    if (WaterY & 0x8000) return false;
    u16 zone = cpu.a = water_zone();
    if (zone == WATER_NONE || (zone == WATER_SURFACE && (cpu.a = MountType) != TYPE_ELEPHANT)) return false;
    u16 k = this_object();
    if ((OBJ_STATE(k) == STATE_RIDE_AIR || OBJ_STATE(k) == STATE_RIDE_BUTTONS_OFF) && ((cpu.a = OBJ_YSPEED(k) + 0x0400) & 0x8000)) return false;     /* jumps out of it */
    send_partner_back();
    let_go_of_carried();
    start_swimming();
    return true;
}
static void enter_water_results(void) { bool there = !(WaterY & 0x8000); cpu.c = enter_water(); if (there) cpu.x = CurObject; }
NATIVE(0xB8C687, enter_water, RTS, A | X | C) { enter_water_results(); }
NATIVE(0xB8C681, enter_water_too, RTS, A | X | C) { enter_water_results(); }

/* ---- the partner and what is carried ----------------------------------------------------------------------------- */

bool partner_there(void) { return GameFlags & GF_PARTNER; }

/* $B8F0AE: how far one of the steps goes, 1/256 pixel; distances above 255 pixels count as 255 */
static u16 trail_step(u16 distance)
{
    bool back = distance & 0x8000;
    if (back) distance = -distance;
    if (distance >= 0x100) distance = 0xFF;
    u16 dividend = distance << 8;
    u8 divisor = Tmp22 - 1;
    reg16(0x4204, dividend);
    reg8(0x4206, divisor);
    u16 step = divisor != 0 ? dividend / divisor : 0xFFFF;
    return back ? -step : step;
}
NATIVE(0xB8F0AE, trail_step, RTS, A | X | Y) { flags_are_of_a(); bool back = cpu.a & 0x8000; cpu.a = trail_step(cpu.a); cpu.y = back ? 0xFFFF : 0; }

/* $B8F02A: a new trail from the partner to the active Kong (`up` = added to its height), a straight line in `steps` steps, all with the same animation
 * and facing */
void new_trail(u16 steps, u16 animation, u16 facing, u16 up)
{
    ASSUME(steps != 0);                         /* all callers give a constant */
    u16 from = other_kong(), to = active_kong();
    Tmp32 = up;
    Tmp22 = steps; Tmp24 = animation; Tmp26 = facing;
    u32 x = (u32)OBJ_X(from) << 16, y = (u32)OBJ_Y(from) << 16;
    u16 way = OBJ_X(to) - OBJ_X(from);
    u32 x_step = (u32)trail_step(way) << 8 | (way & 0x8000 ? 0xFF000000 : 0);
    way = OBJ_Y(to) + up - OBJ_Y(from);
    u32 y_step = (u32)trail_step(way) << 8 | (way & 0x8000 ? 0xFF000000 : 0);
    u16 at = 0;
    do {
        W16(0x4080 + at) = x >> 16;
        W16(0x40C0 + at) = y >> 16;
        W16(0x4140 + at) = animation;
        W16(0x4100 + at) = facing;
        x += x_step;
        y += y_step;
        at = (at + 2) & 0x3F;
    } while (--Tmp22 != 0);
    TrailHead = at;
    TrailTail = 0;
    GameFlags |= GF_NO_TRAIL;
    Tmp1A = x; Tmp1C = x >> 16; Tmp1E = y; Tmp20 = y >> 16;                    /* the original works in $1A-$2F */
    Tmp28 = x_step; Tmp2A = x_step >> 16; Tmp2C = y_step; Tmp2E = y_step >> 16;
}
NATIVE(0xB8F02A, new_trail_up, RTL, 0) { new_trail(cpu.a, cpu.x, cpu.y, Tmp32); }
NATIVE(0xB8F028, new_trail, RTL, 0) { new_trail(cpu.a, cpu.x, cpu.y, 0); }

void partner_follows(u16 steps, u16 animation)
{
    set_state(other_kong(), STATE_FOLLOW);
    new_trail(steps, animation, 0, 0);
}

/* $B898AB: a partner that is carried or flies goes back behind the active Kong */
void send_partner_back(void)
{
    u16 partner = other_kong();
    if (Carried != partner && !(state_flags(partner) & (SF_THROWN | SF_THROWN_2))) return;
    Carried = 0;
    set_state(partner, STATE_FOLLOW);
    set_order(partner, ORDER_OTHER);
    new_trail(0x1F, 0x37, 0, 0);
    set_order(active_kong(), ORDER_ACTIVE);
}
NATIVE(0xB898AB, send_partner_back, RTS, X) { send_partner_back(); cpu.x = ActiveKong; }

/* $B89C01: what is carried falls down in front of the Kong */
void let_go_of_carried(void)
{
    u16 thing = other_object(Carried);
    if (thing == 0) return;
    OBJ_MESSAGE(thing) = 2;
    OBJ_XTARGET(thing) = OBJ_XSPEED(thing) = mirrored(thing, 0x0100);
    OBJ_YSPEED(thing) = 0x0400;
    put_beside_kong(thing);
    Carried = 0;
}
NATIVE(0xB89C01, let_go_of_carried, RTL, X) { u16 kept = cpu.x; let_go_of_carried(); cpu.x = kept; }

/* $B8EFE7: the partner on the shoulders goes with the active Kong */
void carry_partner(void)
{
    u16 partner = OtherKong, k = ActiveKong;
    if (partner != Carried) return;
    ASSUME(is_kong(partner) && is_kong(k));
    OBJ_ORDER(partner) = OBJ_ORDER(k) + CarryOrder;
    OBJ_Y(partner) = OBJ_Y(k) + CarryY;
    OBJ_ATTR(partner) = (OBJ_ATTR(partner) & ~0x7000) | (OBJ_ATTR(k) & 0x7000);
    OBJ_X(partner) = OBJ_X(k) + mirrored(k, CarryX);
}
NATIVE(0xB8EFE7, carry_partner, RTL, A) { carry_partner(); if (Carried == OtherKong) cpu.a = OBJ_X(OtherKong); }

/* $B89F20: not in the level */
void absent(u16 kong)
{
    set_state(kong, STATE_ABSENT);
    OBJ_FRAME(kong) = 0;
    OBJ_FRAME_SHOWN(kong) = 0;
    OBJ_COLLIDES(kong) = 0;
}
NATIVE(0xB89F20, absent, RTS, X) { x_is_object(); absent(cpu.x); }
NATIVE(0xB89F1E, absent_this, RTS, X) { absent(this_object()); cpu.x = CurObject; }

/* ---- the trail: how the partner walks where the active Kong has walked ------------------------------------------------ */

static bool trail_forward(void)                 /* false: that is where it ends */
{
    u16 next = (TrailTail + 2) & 0x3F;
    if (next == TrailHead) return false;
    TrailTail = next;
    return true;
}

/* $B8F179: does the partner have to turn round? Towards the active Kong, and when that is less than 4 pixels away, as that one looks */
static void ask_to_turn(void)
{
    u16 partner = other_kong(), k = active_kong();
    u16 way = OBJ_X(k) - OBJ_X(partner) + 4 + (OBJ_X(k) >= OBJ_X(partner));
    u16 facing = way < 8 ? OBJ_ATTR(k) : way >> 1;
    if ((facing ^ OBJ_ATTR(partner)) & ATTR_FLIP_X) TrailFlags |= 4;
}
NATIVE(0xB8F179, ask_to_turn, RTS, 0) { ask_to_turn(); }

/* $B8F0E0: takes the present step and goes on to the next one. On level ground it waits while the active Kong is nearer than 28 pixels. */
void step_on_trail(void)
{
    u16 k = this_object(), step = TrailTail & 0x3F;
    OBJ_X_BEFORE(k) = OBJ_X(k);
    OBJ_Y_BEFORE(k) = OBJ_Y(k);
    OBJ_X(k) = W16(0x4080 + step);
    OBJ_Y(k) = W16(0x40C0 + step);
    TrailAnimation = W16(0x4140 + step);
    TrailFacing = W16(0x4100 + step);
    if (TrailLastX != OBJ_X(k)) ask_to_turn();
    u16 asked = TrailFlags & 3;
    if (asked != 0) {
        TrailFlags &= ~asked;
        if ((asked & 2) && !trail_forward()) return;
    } else {
        u16 ground = map_height(k, OBJ_X(k), OBJ_Y(k));
        if (!(ground & 0x8000)) {
            u16 below = OBJ_GROUND_BELOW(k) = to_level(ground) - OBJ_Y(k);
            u16 way = TrailLastX >= OBJ_X(k) ? TrailLastX - OBJ_X(k) : OBJ_X(k) - TrailLastX;
            if (below == 0 && (TileHere & 7) < 5 && way < 0x1C) return;
        }
    }
    trail_forward();
}
NATIVE(0xB8F0E0, step_on_trail, RTS, 0) { step_on_trail(); }

/* The partner's animations: the ones it needs behind the active Kong. */
enum { ANIM_STAND = 0x01, ANIM_JUMP_UP = 0x1D, ANIM_SWIM = 0x28, ANIM_FOLLOW_WALK = 0x7D, ANIM_FOLLOW_RUN = 0x7E, ANIM_FOLLOW_TURN = 0x7F, ANIM_FOLLOW_80 = 0x80, ANIM_FOLLOW_81 = 0x81,
       ANIM_FOLLOW_82 = 0x82, ANIM_FOLLOW_83 = 0x83 };

/* $B8F271 */
static void face_as_trail(void) { face(this_object(), TrailFacing); }
NATIVE(0xB8F271, face_as_trail, RTS, X) { face_as_trail(); cpu.x = CurObject; }

/* $B8F245: true = it turns round or stops, nothing else to show */
static bool turns_or_stops(void)
{
    u16 asked = TrailFlags;
    if (asked & 4) { TrailFlags = asked & ~4; kong_animation_once(ANIM_FOLLOW_TURN); return true; }
    if (asked & 8) { TrailFlags = asked & ~8; kong_animation_once(ANIM_STAND); return true; }
    return KD_ANIMATION(this_data()) == ANIM_FOLLOW_TURN;
}
NATIVE(0xB8F245, turns_or_stops, RTS, C) { cpu.c = turns_or_stops(); }

static void show_walk(void) { if (!turns_or_stops()) kong_animation_once(ANIM_FOLLOW_WALK); }

/* $B8F1A2: which animation goes with the present step: the table $F90000 sorts what the active Kong did there into ten kinds */
void show_trail_step(void)
{
    u8 kind = rom8(0xF90000 + TrailAnimation);
    ASSUME(kind < 10);                          /* the table has nothing else for the animations of a Kong */
    switch (kind) {
    case 0: case 1: show_walk(); return;
    case 2: if (!turns_or_stops()) kong_animation_once(ANIM_FOLLOW_RUN); return;
    case 3:
        if (OBJ_GROUND_BELOW(this_object()) == 0) { show_walk(); return; }
        normal_look();
        face_as_trail();
        kong_animation_once(ANIM_FOLLOW_80);
        return;
    case 4: face_as_trail(); normal_look(); kong_animation_once(ANIM_FOLLOW_81); return;
    case 5: face_as_trail(); kong_animation_once(ANIM_FOLLOW_82); return;
    case 6:                                     /* in the air: only turns, unless the active one does something else there */
        if (KD_ANIMATION(this_data()) == ANIM_JUMP_UP) return;
        if ((OBJ_ATTR(this_object()) ^ TrailFacing) & ATTR_FLIP_X) kong_animation_once(ANIM_JUMP_UP);
        else if (TrailAnimation != ANIM_JUMP_UP) kong_animation_once(TrailAnimation);
        return;
    case 7: face_as_trail(); kong_animation_once(TrailAnimation); return;
    case 8: face_as_trail(); kong_animation_once(ANIM_SWIM); return;
    case 9: face_as_trail(); kong_animation_once(ANIM_FOLLOW_83); return;
    }
}
NATIVE(0xB8F1A2, show_trail_step, RTS, 0) { show_trail_step(); }

/* Only for invented calls: can a Kong's animation go on at this place of the scripts in bank $F9? The scripts of all 512 numbers are swept once, straight on
 * and not along their jumps, since some go on behind an endless loop. Nothing else of the object is looked at: the original often only writes the number of
 * its animation and the routine after a step, and engine checks that routine where it is called (c/engine_anim.c). */
static bool in_a_script(u16 place)
{
    static const u8 length[] = { 3, 5, 3, 3, 5, 3, 5, 3, 5, 3, 4, 4, 4, 2, 3, 3, 6, 5, 6, 6, 7, 8, 10, 8, 12, 1, 1 };     /* $80-$9A */
    enum { SCRIPTS = 0xF90000, SPAN = 0x8000, FAR = 0x0400 };
    static u8 seen[SPAN / 8];
    static bool swept;
    for (u16 number = 0; !swept && number < 0x0200; number++) {
        u16 todo[64]; int left = 1;
        todo[0] = rom16(SCRIPTS + 0x100 + 4 * number);
        while (left > 0) {
            u16 at = todo[--left], end = at + FAR;
            while (at < end && at < SPAN && !(seen[at >> 3] & 1 << (at & 7))) {
                u8 c = rom8(SCRIPTS + at);
                seen[at >> 3] |= 1 << (at & 7);
                if (c > 0x9A) break;
                int to = c == 0x82 ? 1 : c == 0x81 ? 3 : c == 0x8C ? 2 : 0;         /* go to; a routine decides; a part */
                if (to != 0 && left < 64) todo[left++] = rom16(SCRIPTS + at + to);
                at += c < 0x80 ? 3 : length[c - 0x80];                              /* below $80: a picture */
            }
        }
    }
    swept = true;
    return place < SPAN && (seen[place >> 3] & 1 << (place & 7));
}
bool animation_known(void)
{
    u16 k = CurObject;
    if (!is_kong(k)) return is_object(k);
    if (OBJ_ANIM_ROUTINE(k) == 0xBD33 && OBJ_MESSAGE(k) > 877 - 5) return false;     /* animate_by_angle() of anims takes +3C as a row of animations, of which there are 877 */
    u16 speed = DeepWater != 0 ? OBJ_ANIM_SPEED(k) - (OBJ_ANIM_SPEED(k) >> 2) : OBJ_ANIM_SPEED(k), left = OBJ_ANIM_TIME(k) - speed;
    if (left != 0 && !(left & 0x8000)) return true;                             /* no step in this frame: the place is not read */
    return in_a_script(OBJ_ANIM_SCRIPT(k));
}
