/* The Kongs, 2: requests ($B88336-$B89C2B) and what other areas call at $B880C0-$B882A8. docs/kongs.md has the table.
 * $B882E6 carries the highest request of a frame out when all objects have run. It is not C: number $2D leaves the level there and never comes back. */
#include "kong.h"

enum { ANIM_ROLL_BOUNCE = 0x0C, ANIM_BOUNCE = 0x0D, ANIM_AIR = 0x09, ANIM_WALK = 0x0B, ANIM_ROPE = 0x16, ANIM_CLIMB = 0x1B, ANIM_ROPE_FALL = 0x1A, ANIM_FALLEN = 0x1F, ANIM_HURT = 0x21,
       ANIM_CARRY_AIR = 0x25, ANIM_CARRY = 0x26, ANIM_SWIM = 0x28, ANIM_TEAM_WAIT = 0x2A, ANIM_TEAM_WALK = 0x2B, ANIM_PUT_DOWN = 0x2E, ANIM_TEAM_AIR = 0x30, ANIM_TEAM_BOUNCE = 0x31,
       ANIM_ON_ROLLING = 0x36, ANIM_TUMBLE = 0x37 /* the partner flies to somewhere */, ANIM_IN_VEHICLE = 0x3B, ANIM_SWAP_1 = 0x3C, ANIM_SWAP_2 = 0x3E };
enum { RIDE_STAND = 0, RIDE_AIR = 5, RIDE_WALK = 7, RIDE_HURT = 8, RIDE_FALLEN = 9, RIDE_LEAVE = 0x0A };      /* animations of each animal, for ride_animation() */

static void state_and_animation(u16 state, u16 animation) { set_state(this_object(), state); kong_animation(animation); }
static void stop(u16 o) { OBJ_XSPEED(o) = 0; OBJ_XTARGET(o) = 0; }
static bool carries_partner(void) { return Carried == OtherKong; }
static void stop_camera_push(void) { PushX = 0; PushY = 0; }

/* ---- the numbers of the display ---- */

/* $B880C0 */
static void take_from_lives_shown(u8 n) { LivesShown -= n; }
NATIVE(0xB880C0, take_from_lives_shown, RTL, 0) { take_from_lives_shown(cpu.a); }

/* $B880DB: more lives, without the display counting */
static void add_lives(u16 n)
{
    Lives += n;
    if (LivesTime == 0) W16(0x18D9) = 0;
    LivesTime = 0x78;
}
NATIVE(0xB880DB, add_lives, RTL, X) { add_lives(cpu.a); }

/* $B880CE */
static void add_lives_shown(u16 n) { LivesShown += n; add_lives(n); }
NATIVE(0xB880CE, add_lives_shown, RTL, X) { add_lives_shown(cpu.a); }

/* $B880FA */
static void take_life(void) { Lives--; LivesTime = 0x78; LivesLost++; }
NATIVE(0xB880FA, take_life, RTL, 0) { take_life(); }

/* $B880F1: a life is lost, once in a level */
static void lose_life(void) { if (!(GameFlags & GF_LOST)) { GameFlags |= GF_LOST; take_life(); } }
NATIVE(0xB880F1, lose_life, RTL, 0) { lose_life(); }

/* $B8810B: the same with the music for it */
static void lose_life_with_music(void)
{
    bool plays = W16(0x044A) & 0x8000;
    W16(0x044A) |= 0x8000;
    if (!plays) music((LevelKind & 0xFF) == 3 ? 2 : 5);
    lose_life();
}
NATIVE(0xB8810B, lose_life_with_music, RTL, 0) { lose_life_with_music(); }

/* ---- landing: called by the animations' $B9A595 ---- */

static bool on_object_2d4(u16 k)                /* a thing of type $2D4 that throws the Kong up in its state 5 (probably) */
{
    u16 thing = other_object(OBJ_4C(k));
    return OBJ_TYPE(thing) == 0x2D4 && OBJ_STATE(thing) == 5;
}
static void half_yspeed(void) { u16 k = this_object(); OBJ_YSPEED(k) = asr(OBJ_YSPEED(k), 1); }
/* comes down on an object from at least 16 pixels above: in some levels the speed is lost */
static void brake_on_object(u16 k)
{
    if ((LevelFlags2 & 0x0400) && (u16)(OBJ_Y(k) - LastGroundY) >= 0x10) {
        OBJ_XTARGET(k) = 0;
        OBJ_XSPEED(k) = asr(OBJ_XSPEED(k), 2);
    }
}

/* $B8813B: on foot */
static void land_on_foot(u16 k)
{
    if (OBJ_CONTACT_WORD(k) & ON_OBJECT) {
        brake_on_object(k);
        if (OBJ_4C(k) == Kong2Object) {         /* on the partner that rolls after a throw */
            let_go_of_carried();
            OBJ_STATE(k) = STATE_ON_ROLLING;
            kong_animation(ANIM_ON_ROLLING);
            end_camera_lock();
            return;
        }
        if (on_object_2d4(k)) {
            if (carries_partner()) {
                apply_stomp_speed();
                gravity_falling();
                normal_fall_max();
                half_yspeed();
                kong_animation(ANIM_TEAM_BOUNCE);
                OBJ_STATE(this_object()) = STATE_TEAM_AIR;
            } else {
                let_go_of_carried();
                OBJ_STATE(k) = STATE_ON_2D4;
                kong_animation(0x06);
            }
            end_camera_lock();
            return;
        }
    }
    if (Carried == 0) {
        OBJ_STATE(k) = STATE_WALK;
        kong_animation(ANIM_WALK);
        if (KD_FLAGS(this_data()) & KD_RUNS) OBJ_ANIM_SPEED(this_object()) = 0x0200;
    } else if (carries_partner()) {
        OBJ_STATE(k) = STATE_TEAM_WALK;
        kong_animation(ANIM_TEAM_WALK);
    } else {
        OBJ_STATE(k) = STATE_CARRY;
        kong_animation(ANIM_CARRY);
    }
    end_camera_lock();
}
NATIVE(0xB8813B, land_on_foot, RTL, 0) { x_is_object(); land_on_foot(cpu.x); }

/* $B8821D: with an animal */
static void land_riding(u16 k)
{
    if (OBJ_CONTACT_WORD(k) & ON_OBJECT) {
        brake_on_object(k);
        if (on_object_2d4(k)) {
            apply_stomp_speed();
            half_yspeed();
            gravity_falling();
            normal_fall_max();
            ride_animation(RIDE_AIR);
            OBJ_STATE(this_object()) = MountType == TYPE_ELEPHANT ? STATE_RIDE_AIR : STATE_RIDE_68;
            return;
        }
    }
    OBJ_STATE(k) = MountType == TYPE_SPIDER ? STATE_RIDE_67 : Carried != 0 ? STATE_RIDE_CARRY : STATE_RIDE_WALK;
    ride_animation(RIDE_WALK);
}
NATIVE(0xB8821D, land_riding, RTL, 0) { x_is_object(); land_riding(cpu.x); }

/* ---- the level's end ------------------------------------------------------------------------------------------- */

/* $B8833B: number $2B: nothing, but it keeps lower ones away */
static void request_nothing(void) { }
NATIVE(0xB8833B, request_nothing, RTL, 0) { request_nothing(); }

/* $B88352 */
static void wait_for_end(void)
{
    set_state(active_kong(), STATE_WAIT_FADE);
    OBJ_5C(ActiveKong) = 0x4B;
    set_state(other_kong(), STATE_ABSENT);
}
NATIVE(0xB88352, wait_for_end, RTL, 0) { wait_for_end(); }

/* $B8833C: a bonus level is lost */
static void bonus_lost(void) { freeze(7, 0x0100); music(2); wait_for_end(); }
NATIVE(0xB8833C, bonus_lost, RTL, 0) { bonus_lost(); }
static bool in_bonus_level(void) { return LevelKind == 2; }

/* $B883E9: the active Kong flies to the partner, and both leave (probably; asked for by bit 2 of GameFlags2) */
void leave_after_glide(void)
{
    select_active_kong();
    state_and_animation(STATE_FLY_TO_LEAVER, ANIM_TUMBLE);
    GlideStep = 0;
    GlideSteps = 0x20;
    select_other_kong();
    u16 k = this_object();
    set_state(k, STATE_LEAVER_WAITS);
    stop(k);
    OBJ_YSPEED(k) = 0x0100;
}
NATIVE(0xB883E9, leave_after_glide, RTS, 0) { leave_after_glide(); }

/* $B8845C: on foot, swimming or with an animal, towards the way out */
void leave_swim_or_walk(void)
{
    u16 k = this_object();
    OBJ_60(k) = in_bonus_level() ? 0x78 : 0;
    if (MountType != 0) {
        set_state(k, MountType == TYPE_SWORDFISH || MountType == TYPE_BIRD ? STATE_LEAVE_SWIM : STATE_LEAVE_WALK);
        OBJ_MOVEMENT(k) = 0;
        ride_animation(RIDE_LEAVE);
        return;
    }
    bool swims = water_zone() != WATER_NONE;
    OBJ_MOVEMENT(k) = 0;
    state_and_animation(swims ? STATE_LEAVE_SWIM : STATE_LEAVE_WALK, swims ? 0x3A : 0x39);
    if (!swims) new_trail(0x1F, 2, 0, 0);
}
NATIVE(0xB8845C, leave_swim_or_walk, RTS, 0) { leave_swim_or_walk(); }

/* $B88417 */
void leave_through(void)
{
    if (GameFlags2 & GF2_CAN_LEAVE) { leave_after_glide(); return; }
    u16 k = this_object();
    OBJ_5E(k) = mirrored(k, 0x0200);
    if (water_zone() != WATER_NONE || (OBJ_CONTACT_WORD(k) & ON_GROUND) || MountType == TYPE_SWORDFISH) { leave_swim_or_walk(); return; }
    normal_fall_max();
    gravity_falling();
    land();
    set_state(k, STATE_LEAVE_FALL);             /* falls down first */
    stop(k);
}
NATIVE(0xB88417, leave_through, RTS, 0) { leave_through(); }

/* $B8838A: a bonus level is won: out of the picture, to the side that the first argument names */
static void bonus_won(void)
{
    if (KongsVehicle != 0) { music(3); set_state(active_kong(), STATE_VEHICLE_OUT); return; }
    send_partner_back();
    let_go_of_carried();
    music(3);
    select_active_kong();
    normal_look();
    LeaveHasPlace = 1;
    bool left = RequestArg(0) & ATTR_FLIP_X;
    face(this_object(), RequestArg(0));
    LeaveX = CameraX + (left ? 0x10 : 0xF0);
    leave_through();
}
NATIVE(0xB8838A, bonus_won, RTL, 0) { bonus_won(); }

/* $B884C1: leaves the level: arguments: how, X and Y of the way out */
static void leave_request(void)
{
    send_partner_back();
    let_go_of_carried();
    select_active_kong();
    LeaveReason = RequestArg(0);
    LeaveHasPlace = 1;
    LeaveX = RequestArg(1);
    LeaveY = RequestArg(2);
    face(this_object(), (u16)(LeaveX - OBJ_X(this_object())) >> 1);
    leave_through();
}
NATIVE(0xB884C1, leave_request, RTL, 0) { leave_request(); }

/* $B884F8: fallen out of the picture */
static void fell_out(void)
{
    select_active_kong();
    u16 k = this_object();
    OBJ_VISIBLE(k) = HIDDEN;
    OBJ_FRAME(k) = 0;
    OBJ_FRAME_SHOWN(k) = 0;
    OBJ_COLLIDES(k) = 0x0100;
    FreezeFlags = 3;
    set_state(k, STATE_WAIT_BONUS_END);
    OBJ_5C(k) = 0x78;
    if (!other_object_has_flag(0x0044)) lose_life_with_music();         /* 0040: it rides out of the picture with the level won, 0004: barrels, animals: no life is lost */
}
NATIVE(0xB884F8, fell_out, RTL, 0) { fell_out(); }

/* ---- animals ----------------------------------------------------------------------------------------------------- */

/* $B88721: the active Kong and the animal change places; the Kong keeps its flips but takes the rest of the animal's OBJ_ATTR */
static void exchange(u16 a, u16 b) { u16 kept = W16(a); W16(a) = W16(b); W16(b) = kept; }
void exchange_with_mount(void)
{
    u16 k = active_kong(), animal = other_object(Mount);
    u16 attr = OBJ_ATTR(k);
    OBJ_ATTR(k) = (attr & 0xC000) | (OBJ_ATTR(animal) & 0x3FFF);
    OBJ_ATTR(animal) = attr;
    exchange(k + 0x22, animal + 0x22);
    for (int field = 0x10; field <= 0x16; field += 2) exchange(k + field, animal + field);       /* X and Y with their fractions */
    OBJ_GROUND_Y(k) = OBJ_GROUND_Y(animal);
    OBJ_GROUND_BELOW(k) = OBJ_GROUND_BELOW(animal);
    OBJ_CONTACT_WORD(k) = OBJ_CONTACT_WORD(animal);
}
NATIVE(0xB88721, exchange_with_mount, RTS, 0) { exchange_with_mount(); }

/* $B885D5 */
static void mount_elephant(void)
{
    set_state(active_kong(), STATE_RIDE_WALK);
    SprayPower = 0;
    CameraGroundY = MountGroundY = OBJ_Y(other_object(RequestObject)) + (KongInFront == 0 ? -0x40 : -0x60);
}
/* $B885F8: the bird: half of a fall is left */
static void mount_bird(void)
{
    u16 k = active_kong();
    set_state(k, STATE_FLY);
    OBJ_YSPEED(k) = OBJ_YSPEED(k) & 0x8000 ? 0 : OBJ_YSPEED(k) >> 1;
}
/* $B8860B */
static void mount_swordfish(void)
{
    u16 k = active_kong();
    set_state(k, STATE_DIVE);
    stop(k);
    OBJ_YSPEED(k) = -0x0100;
    if (partner_there()) partner_follows(1, 0x64);
}
/* $B8863A */
static void mount_spider(void) { set_state(active_kong(), STATE_RIDE_67); }
NATIVE(0xB885D5, mount_elephant, RTS, 0)  { mount_elephant(); }
NATIVE(0xB885F8, mount_bird, RTS, 0)      { mount_bird(); }
NATIVE(0xB8860B, mount_swordfish, RTS, 0) { mount_swordfish(); }
NATIVE(0xB8863A, mount_spider, RTS, 0)    { mount_spider(); }

/* $B88557: the active Kong sits on the animal Mount. The table $B88783 has four words for each animal and Kong: its place on the animal. */
void mount_animal(void)
{
    u16 animal = mount_index();
    Tmp3E = animal;
    u32 active = 0xB88783 + animal + (KongInFront != 0 ? 0x10 : 0), other = 0xB88783 + animal + (KongInFront != 0 ? 0 : 0x10);
    RiderX = MountX = rom16(active);
    RiderY = MountY = rom16(active + 2);
    PartnerX = rom16(other) - RiderX;
    PartnerY = rom16(other + 2) - RiderY;
    set_order(other_object(Mount), ORDER_MOUNT);
    select_active_kong();
    slow_to_quarter(this_object());
    ride_animation(RIDE_STAND);
    exchange_with_mount();
    switch (MountType) {
    case TYPE_ELEPHANT:  mount_elephant(); break;
    case TYPE_BIRD:      mount_bird(); break;
    case TYPE_SWORDFISH: mount_swordfish(); break;
    case TYPE_SPIDER:    mount_spider(); break;
    }
    place_mount(other_object(Mount));
    mount_camera();
}
NATIVE(0xB88557, mount_animal, RTL, C) { mount_animal(); }

/* $B8852A: jumps on an animal */
static void mount_request(void)
{
    if (active_has_flag(SF_BUSY)) return;
    stop_camera_push();
    u16 animal = CurObject = Mount = RequestObject;
    MountType = OBJ_TYPE(other_object(animal));
    set_state(animal, 1);
    mount_animation(0);
    sound(0x0708);
    mount_animal();
}
NATIVE(0xB8852A, mount_request, RTL, 0) { mount_request(); }

static void jump_off(void)                      /* the Kong is in the air, as after a jump */
{
    gravity_rising();
    normal_fall_max();
    KD_JUMP_START(this_data()) = FrameCount;
    kong_animation(ANIM_AIR);
    set_state(this_object(), STATE_AIR);
}
static void no_animal(void) { MountType = 0; Mount = 0; }

/* $B88693: jumps off. The animal can be mounted again after 60 frames, after 15 when Up was held (not the bird). */
static void dismount(void)
{
    if (Mount == 0) return;
    MountWait = MountType != TYPE_BIRD && (PadHeld & PAD_UP) ? 0x0F : 0x3C;
    u16 animal = other_object(Mount);
    OBJ_Y(animal) = OBJ_Y(active_kong()) - 0x10;
    put_beside_kong(animal);
    exchange_with_mount();
    CurObject = animal;
    set_order(animal, ORDER_ANIMAL);
    set_state(animal, 2);
    start_animation(constant_of(animal, 8));
    stop(animal);
    OBJ_MOVEMENT(animal) = 0x4A;
    select_active_kong();
    slow_to_quarter(this_object());
    OBJ_YSPEED(this_object()) = constant_of(animal, 0x0A);
    jump_off();
    no_animal();
    mount_camera();
}
NATIVE(0xB88693, dismount, RTL, 0) { dismount(); }

/* $B88660: the animal is beaten: it flies away, the Kong falls off */
static void mount_beaten(void)
{
    u16 animal = other_object(Mount);
    if (animal == 0) return;
    dismount();
    OBJ_YSPEED(active_kong()) = 0;
    CurObject = animal;
    start_animation(0x011D);
    set_state(animal, 5);
    OBJ_ATTR(animal) |= ATTR_PRIORITY;
    slow_to_quarter(animal);
    OBJ_YTARGET(animal) = -0x0400;
    OBJ_MOVEMENT(animal) = 0x35;
}
NATIVE(0xB88660, mount_beaten, RTL, 0) { mount_beaten(); }

/* $B888D9: what an animal is turned into at a "no animals" sign. Argument 0: which, negative = nothing; below 4 a letter (times 2, probably), which becomes
 * number 4 when that letter has been found. The other arguments go to the thing. The table $FF257C has three words for each: palette, animation, OBJ_5C. */
static void make_reward(void)
{
    u16 which = RequestArg(0);
    if (which & 0x8000) return;
    if (which < 4 && (rom16(0xB88970 + which) & FoundLetters)) which = 4;
    RequestArg(0) = which;
    ASSUME(which < 0x13);                       /* the table $FF257C has 19 rows; the signs' scripts have numbers up to $0E */
    make_object(0x006E);
    if (which == 0x11) {
        u16 thing = other_object(NewObject);
        release_picture_of(thing);
        OBJ_ATTR(thing) |= W16(0x18F7) & 0x01E0;
    }
    u16 thing = other_object(NewObject);
    u32 row = 0xFF257C + (u16)(which * 6);
    OBJ_5C(thing) = rom16(row + 4);
    OBJ_ANIMATION(thing) = rom16(row + 2);
    u16 palette = rom16(row);
    cpu.a = palette; cpu.x = which * 6; cpu.y = thing;
    if (palette >= 0x0100) original(0xBB8609, RTL);             /* a pair of palettes (probably) */
    else {
        cpu.y = palette;
        original(0xBB859A, RTL);                /* -> A: the bits for OBJ_ATTR */
        thing = NewObject;
        OBJ_ATTR(thing) = ((OBJ_ATTR(thing) & ~ATTR_PALETTE) | (cpu.a & ATTR_PALETTE)) & ~ATTR_FLIP_X;
    }
    start_new_animation(OBJ_ANIMATION(NewObject));
    thing = NewObject;
    OBJ_62(thing) = RequestArg(1);
    OBJ_64(thing) = RequestArg(2);
    OBJ_66(thing) = RequestArg(3);
    OBJ_6A(thing) = RequestArg(4);
}
NATIVE(0xB888D9, make_reward, RTL, 0) { make_reward(); }

static void puff_and_reward(void) { make_reward(); make_object(0x004A); make_object(0x004C); }

/* $B887A3: the bird that flies with the Kongs has to go */
static void companion_leaves(void)
{
    freeze(0x1C, 0x14);
    CurObject = other_object(Companion);
    puff_and_reward();
    remove_this(Companion);
    Companion = 0;
}
NATIVE(0xB887A3, companion_leaves, RTL, 0) { companion_leaves(); }

/* $B88860 */
static void thrown_off(void)
{
    select_active_kong();
    slow_to_quarter(this_object());
    OBJ_YSPEED(this_object()) = -0x0400;
    jump_off();
}
NATIVE(0xB88860, thrown_off, RTS, 0) { thrown_off(); }

/* $B88888 */
static void partner_is_back(void)
{
    if (!partner_there()) return;
    select_other_kong();
    partner_follows(1, ANIM_TUMBLE);
    kong_animation(ANIM_TUMBLE);
}
NATIVE(0xB88888, partner_is_back, RTS, 0) { partner_is_back(); }

/* the Kong gets its own picture and palettes back */
static void be_kongs_again(void)
{
    if (MountIcon != 0) remove_this(MountIcon);
    select_other_kong();
    cpu.x = CurObject;
    original(0xBB85EE, RTL);                    /* a place for its pictures: X becomes its owner */
    u16 k = active_kong(), partner = other_kong();
    set_palette(k, 2);
    if (KongInFront == 0) {
        u16 differ = (OBJ_ATTR(k) ^ OBJ_ATTR(partner)) & ATTR_PALETTE;
        OBJ_ATTR(partner) ^= differ;
        OBJ_ATTR(k) ^= differ;
    }
    restore_palettes();
    OBJ_Y(DUMMY_OBJECT) = OBJ_Y(k) - 0x10;
    OBJ_X(DUMMY_OBJECT) = OBJ_X(k);
    put_beside_kong(DUMMY_OBJECT);
    OBJ_X(k) = OBJ_X(partner) = OBJ_X(DUMMY_OBJECT);
    OBJ_Y(k) = OBJ_Y(partner) = OBJ_Y(DUMMY_OBJECT);
}

/* $B887CC: a sign that lets no animal past: it is gone; the reward for it stays */
static void no_animals(void)
{
    if (Mount != 0) {
        let_go_of_carried();
        exchange_with_mount();
        remove_this(other_object(Mount));
        thrown_off();
    } else {
        if (MountType == 0) return;
        let_go_of_carried();
        be_kongs_again();
        thrown_off();
        partner_is_back();
    }
    no_animal();
    freeze(0x1C, 0x14);
    CurObject = ActiveKong;
    show_kong();
    puff_and_reward();
}
NATIVE(0xB887CC, no_animals, RTL, 0) { no_animals(); }

/* $B88CBD: a barrel turns the Kongs into animal 1 (elephant) to 4 (spider) */
void turn_into_animal(u16 which)
{
    if (MountType == 0 || Mount != 0) {
        set_palette(other_kong(), 1);
        release_picture_of(OtherKong);
        if (Mount != 0) remove_this(other_object(Mount));
    }
    absent(other_kong());
    MountType = 0x0230 + (which << 2);
    Mount = 0;
    u16 palette = which + 0x15;
    if (palette == 0x18 && (LevelFlags2 & 0x0010)) palette = 0x1E;        /* the swordfish has another colour there */
    set_palette(active_kong(), palette);
    show_mount_icon();
}
NATIVE(0xB88CBD, turn_into_animal, RTS, 0) { ASSUME(cpu.a >= 1 && cpu.a <= 4); turn_into_animal(cpu.a); }

/* ---- barrels ------------------------------------------------------------------------------------------------------ */

/* $B88A0A */
void hide_kong_and_mount(void)
{
    u16 k = active_kong();
    OBJ_FRAME(k) = 0;
    OBJ_FRAME_SHOWN(k) = 0;
    OBJ_VISIBLE(k) |= HIDDEN;
    if (Mount == 0) return;
    u16 mount = other_object(Mount);
    OBJ_FRAME(mount) = 0;
    OBJ_FRAME_SHOWN(mount) = 0;
    OBJ_ANIM_SPEED(mount) = 0;
}
NATIVE(0xB88A0A, hide_kong_and_mount, RTS, 0) { hide_kong_and_mount(); }

static void come_to_rest(u16 k)
{
    OBJ_COLLIDES(k) = 0;
    OBJ_MESSAGE(k) = 0;
    stop(k);
    OBJ_YSPEED(k) = 0;
    OBJ_CONTACT_WORD(k) = 0;
    OBJ_ANIM_FLAGS(k) = 0;
}
/* The object that filed the request goes on: its routine is in the last two arguments. Its end is the end of the request. */
static void go_on_with_requester(void)
{
    CurObject = RequestObject;
    Tmp1A = RequestArg(4);
    Tmp1C = RequestArg(5);
    ASSUME((Tmp1C & 0xFF) == 0xBE && (Tmp1A == 0xD0C6 || Tmp1A == 0xD09F || Tmp1A == 0xDECA));       /* only $BED048, $BED077 and $BEDDAA write them */
    cpu.a = Tmp1C; cpu.x = CurObject;
    original((u32)(Tmp1C & 0xFF) << 16 | Tmp1A, RTL);
}
static void begin_barrel(void)
{
    let_go_of_carried();
    CurObject = RequestObject;
    W16(0x1867) = RequestArg(0);
    W16(0x1869) = RequestArg(1);
    make_object(0x000C);
}
static void into_barrel(u16 k)
{
    set_state(k, STATE_IN_BARREL);
    CollidesInBarrel = OBJ_COLLIDES(k);
    come_to_rest(k);
    hide_kong_and_mount();
}
static bool partner_beside(void) { return partner_there() && (MountType == 0 || Mount != 0); }      /* turned into an animal there is only one to be seen */

/* $B88978: into a barrel */
static void enter_barrel(void)
{
    begin_barrel();
    into_barrel(active_kong());
    if (KongsVehicle != 0) {                       /* out of the vehicle */
        u16 vehicle = other_object(KongsVehicle);
        OBJ_ANIM_SCRIPT(vehicle) |= 2;
        OBJ_5E(vehicle) = 0;                       /* who sits in front, */
        OBJ_60(vehicle) = 0;                       /* and behind */
        KongsVehicle = 0;
        new_trail(1, ANIM_TUMBLE, 0, 0);
    }
    if (partner_beside()) {
        set_state(other_kong(), STATE_FOLLOW_INTO);
        copy_layer(active_kong(), OtherKong);
    }
    go_on_with_requester();
}
NATIVE(0xB88978, enter_barrel, RTL, 0) { enter_barrel(); }

/* $B88A97: into a barrel at once, both */
static void enter_barrel_at_once(void)
{
    into_barrel(active_kong());
    if (!partner_beside()) return;
    u16 partner = other_kong();
    OBJ_5C(partner) = 0;
    set_state(partner, STATE_WITH_OTHER);
    OBJ_FRAME(partner) = 0;
    OBJ_FRAME_SHOWN(partner) = 0;
}
NATIVE(0xB88A97, enter_barrel_at_once, RTL, 0) { enter_barrel_at_once(); }

/* $B88A23: the partner, thrown, has got into a barrel: the active Kong flies after it */
static void partner_enters_barrel(void)
{
    begin_barrel();
    u16 partner = other_kong();
    set_state(partner, STATE_WITH_OTHER);
    come_to_rest(partner);
    OBJ_5C(partner) = RequestObject;
    OBJ_VISIBLE(partner) = HIDDEN;
    OBJ_FRAME(partner) = 0;
    OBJ_FRAME_SHOWN(partner) = 0;
    select_active_kong();
    u16 k = this_object();
    set_state(k, STATE_FLY_TO_THROWN);
    CollidesInBarrel = OBJ_COLLIDES(k);
    OBJ_COLLIDES(k) = 0x0100;
    kong_animation(ANIM_TUMBLE);
    GlideStep = 0;
    GlideSteps = 0x10;
    copy_layer(OtherKong, ActiveKong);
    go_on_with_requester();
}
NATIVE(0xB88A23, partner_enters_barrel, RTL, 0) { partner_enters_barrel(); }

/* $B88D72: part (1/256, with sign) of the speed in the high byte of $1A */
static u16 part_of_speed(u16 part, bool negative)
{
    u16 factors = (negative ? -part : part) | Tmp1A;
    reg16(0x4202, factors);
    u16 product = (factors & 0xFF) * (factors >> 8);
    return negative ? -product : product;
}
NATIVE(0xB88D72, part_of_speed, RTS, A | Y | Z | N) { cpu.a = part_of_speed(cpu.a, cpu.n); set_nz(cpu.a); }
static u16 along(u16 angle)  { u16 part = wave_x(angle); return part_of_speed(part, cpu.n); }
static u16 across(u16 angle) { u16 part = wave_y(angle); return part_of_speed(part, cpu.n); }

/* $B88D13: the speed that the barrel gives: angle in +$49, speed in the high byte of +$36. Straight up the pad picks the side it looks to, else the barrel. */
static void aim_shot(void)
{
    u16 barrel = other_object(RequestObject), k = active_kong();
    Tmp1A = OBJ_XPUSH(barrel) & 0xFF00;
    u16 speed = -along(W16(barrel + 0x49));
    OBJ_XSPEED(k) = speed;
    OBJ_XTARGET(k) = speed;
    bool left;
    if (speed != 0) left = speed & 0x8000;
    else if (PadHeld & PAD_LEFT) left = true;
    else if (PadHeld & PAD_RIGHT) left = false;
    else left = OBJ_CONSTANTS(barrel) & 1;
    face(k, left ? ATTR_FLIP_X : 0);
    speed = across(W16(barrel + 0x49));
    OBJ_YSPEED(k) = speed;
    OBJ_YTARGET(k) = speed;
}
NATIVE(0xB88D13, aim_shot, RTS, 0) { aim_shot(); }

/* the two animations of each animal when it is shot: its own at +0, the one of the ridden animal at +2 */
static u16 shot_animation(u16 animal, int which) { return rom16(0xB88CAD + animal + which); }

/* $B88BD8: out of the barrel */
static void leave_barrel(void)
{
    select_active_kong();
    u16 k = this_object();
    CameraGroundY = OBJ_Y(k);
    normal_fall_max();
    gravity_falling();
    if (KD_PROTECTED(this_data()) == 0) CollidesInBarrel &= ~0x0100;        /* the protection has run out inside */
    if ((OBJ_62(k) & 0xFF) == 0) OBJ_COLLIDES(k) = CollidesInBarrel;
    set_state(k, STATE_BARREL_SHOT);
    OBJ_VISIBLE(k) &= ~HIDDEN;
    u8 animal = W8(k + 0x63);
    if (animal != 0) { turn_into_animal(animal); mount_camera(); }
    if (OBJ_Y(this_object()) >= WaterY) stop_camera_push();
    if (MountType == 0) {
        set_order(other_kong(), ORDER_OTHER);
        set_order(active_kong(), ORDER_ACTIVE);
        kong_animation(ANIM_TUMBLE);
    } else {
        u16 which = mount_index();
        if (which != 0 && which != TYPE_SPIDER - TYPE_ELEPHANT) stop_camera_push();
        ride_animation(shot_animation(which, 0));
        if (Mount == 0) return;
        CurObject = other_object(Mount);
        mount_animation(shot_animation(which, 2));
    }
    if (!partner_there()) return;
    select_other_kong();
    u16 partner = this_object();
    OBJ_X(partner) = OBJ_X(active_kong());
    OBJ_Y(partner) = OBJ_Y(ActiveKong);
    OBJ_VISIBLE(partner) = 0;
    partner_follows(1, ANIM_TUMBLE);
    kong_animation(ANIM_TUMBLE);
}
NATIVE(0xB88BD8, leave_barrel, RTS, 0) { leave_barrel(); }

/* $B88B5F: 1/16 of the speed that the smoke gets is how far from the barrel's middle it begins (24 pixels at most) */
static u16 smoke_offset(u16 speed) { return ((u16)(speed + 0x0180) >> 4 & 0xFF) - 0x18; }
NATIVE(0xB88B5F, smoke_offset, RTS, A | Y) { cpu.a = smoke_offset(cpu.a); }

/* $B88AD4 */
static void barrel_fires(void)
{
    aim_shot();
    u16 barrel = other_object(RequestObject), k = active_kong();
    OBJ_60(k) = OBJ_XTARGET(k);
    OBJ_5C(k) = OBJ_GROUND_Y(barrel);           /* own use of a barrel's +$18, +$1A, +$4C: how long it flies straight, and what then (state $1D) */
    OBJ_5E(k) = OBJ_GROUND_BELOW(barrel);
    OBJ_64(k) = OBJ_CONSTANTS(barrel);
    OBJ_62(k) = OBJ_4C(barrel);
    if (OBJ_62(k) & 0xFF) freeze(3, 0x0280);
    CurObject = barrel;
    make_object(0x0078);
    u16 smoke = other_object(NewObject), angle = W16(barrel + 0x49);
    Tmp1A = wave_x(angle);
    OBJ_XSPEED(smoke) = -asr(Tmp1A * 3, 1);
    OBJ_X(smoke) += smoke_offset(OBJ_XSPEED(smoke));
    Tmp1A = wave_y(angle);
    OBJ_YSPEED(smoke) = asr(Tmp1A * 3, 1);
    OBJ_Y(smoke) += smoke_offset(OBJ_YSPEED(smoke));
    sound_effect(0x060D);
    leave_barrel();
}
NATIVE(0xB88AD4, barrel_fires, RTL, 0) { barrel_fires(); }

/* $B88B6F: a barrel whose numbers are constants of its kind: straight up (probably)
 * Bug of the original: it wants to clear +$62 and +$64 of the Kong with the wrong index register (it still holds $000C) and clears $6E and $70 instead.
 * $70 is set again right behind it, and nobody misses $6E; but the two fields keep what an earlier shot or state left there. */
static void barrel_fires_up(void)
{
    u16 barrel = other_object(RequestObject), k = active_kong();
    Constants = OBJ_CONSTANTS(barrel);
    OBJ_60(k) = OBJ_XTARGET(k) = constant(0x06);
    OBJ_XSPEED(k) = 0;
    OBJ_YSPEED(k) = constant(0x08);
    OBJ_5C(k) = constant(0x0A);
    OBJ_5E(k) = constant(0x0C);
    W16(0x006E) = 0;
    CurObject = barrel;
    make_object(0x0078);
    OBJ_Y(other_object(NewObject)) -= 0x28;
    OBJ_Y(k) -= 0x20;
    OBJ_Y(other_kong()) = OBJ_Y(k);
    sound_effect(0x060D);
    leave_barrel();
}
NATIVE(0xB88B6F, barrel_fires_up, RTL, 0) { barrel_fires_up(); }

/* ---- ropes and other things to hang on to ---------------------------------------------------------------------------- */

enum { CAMERA_LOCK = 0x2000 };                  /* bit of $0474 */
static void hang(void)
{
    GameFlags |= GF_ROPE;
    W16(0x0474) |= CAMERA_LOCK;
}
void hang_with_camera(void) { end_camera_lock(); hang(); W16(0x04AC) = 0x7000; }
static void camera_for_climbing(void)
{
    W16(0x04A6) = W16(0x04A8) = 0x8000;
    stop_camera_push();
    W16(0x04AC) = 0xAC00;
}

/* $B88DA1: grabs a level rope: arguments: its place */
static void grab_level_rope(u16 wait)
{
    select_active_kong();
    u16 k = this_object();
    OBJ_5E(k) = wait;                           /* so many frames it does not look for another rope (probably) */
    set_state(k, STATE_ROPE_ACROSS);
    OBJ_Y(k) = RequestArg(1) + 0x28;
    OBJ_X(k) = RequestArg(0);
    kong_animation(ANIM_ROPE);
    OBJ_YSPEED(k) = 0;
    OBJ_YTARGET(k) = 0;
    OBJ_XPUSH(k) = 0;
    end_camera_lock();
    hang();
    W16(0x04AC) = 0x7000;
}
NATIVE(0xB88DA1, grab_level_rope, RTL, 0) { grab_level_rope(0); }
/* $B88D94: from an upright one */
static void grab_level_rope_from_upright(void) { OBJ_XSPEED(active_kong()) = 0; grab_level_rope(0x10); }
NATIVE(0xB88D94, grab_level_rope_from_upright, RTL, 0) { grab_level_rope_from_upright(); }

/* $B88DDD: a hook or another thing, which is the third argument */
static void grab_hook(void)
{
    select_active_kong();
    u16 k = this_object();
    set_state(k, STATE_HOOK);
    OBJ_4C(k) = RequestArg(2);
    OBJ_Y(k) = RequestArg(1) + 0x2A;
    OBJ_X(k) = RequestArg(0);
    stop(k);
    OBJ_YSPEED(k) = 0;
    OBJ_YTARGET(k) = 0;
    kong_animation(ANIM_ROPE);
    hang_with_camera();
}
NATIVE(0xB88DDD, grab_hook, RTL, 0) { grab_hook(); }

/* $B88E3A: an upright rope */
static void grab_upright_rope(u16 wait)
{
    select_active_kong();
    u16 k = this_object();
    OBJ_5E(k) = wait;
    set_state(k, STATE_ROPE_UP);
    OBJ_X(k) = RequestArg(0);
    OBJ_Y(k) = RequestArg(1);
    kong_animation(ANIM_CLIMB);
    OBJ_YSPEED(k) = 0;
    OBJ_YTARGET(k) = 0;
    OBJ_58(k) = 0;
    OBJ_VISIBLE(k) = 0;
    hang();
    camera_for_climbing();
}
NATIVE(0xB88E3A, grab_upright_rope, RTL, 0) { grab_upright_rope(0); }
/* $B88E1E: from a level one; Kong 1 a little higher */
static void grab_upright_rope_from_level(void)
{
    if (ActiveKongData == KONG_1_DATA) RequestArg(1) -= 8;
    grab_upright_rope(0x10);
}
NATIVE(0xB88E1E, grab_upright_rope_from_level, RTL, 0) { grab_upright_rope_from_level(); }

/* $B8A7CB: X of a hanging rope or chain at the Kong's height -> $3E, its ends -> $3A, $3C */
void rope_object_place(void);

/* $B88E80: climbs on an object: a rope that hangs (probably), or one of type $124, whose handle has a box of its own */
static void grab_rope_object(void)
{
    select_active_kong();
    u16 k = this_object(), thing = other_object(RequestObject);
    OBJ_4C(k) = thing;
    if (OBJ_TYPE(thing) == 0x0124) {
        box_of_handle(thing);
        OBJ_COLLIDES(k) = 0;
        OBJ_X(k) = BoxLeft + 3;
        OBJ_Y(k) = BoxTop + 0x6A - OBJ_ANIM_SCRIPT(thing);
        OBJ_GROUND_BELOW(k) = 0;
        set_state(k, STATE_HANDLE_LIFT);
    } else {
        OBJ_4E(k) = RequestArg(0);
        OBJ_50(k) = RequestArg(1);
        rope_object_place();
        OBJ_X(k) = Tmp3E;
        if (Tmp3A >= OBJ_Y(k)) OBJ_Y(k) = Tmp3A;
        else if (Tmp3C < OBJ_Y(k)) OBJ_Y(k) = Tmp3C;
        set_state(k, STATE_HANDLE_UP);
    }
    stop(k);
    OBJ_YSPEED(k) = 0;
    OBJ_YTARGET(k) = 0;
    kong_animation(ANIM_CLIMB);
    hang();
    camera_for_climbing();
}
NATIVE(0xB88E80, grab_rope_object, RTL, 0) { grab_rope_object(); }

/* $B88F10: the rope is gone */
static void rope_falls(void)
{
    if (!(GameFlags & GF_ROPE)) return;
    GameFlags &= ~GF_ROPE;
    select_active_kong();
    kong_animation(ANIM_ROPE_FALL);
    end_camera_lock();
    normal_fall_max();
    gravity_rising();
}
NATIVE(0xB88F10, rope_falls, RTL, 0) { rope_falls(); }

/* ---- pushed, jumps off something ---------------------------------------------------------------------------------------- */

/* $B89071, $B8906D: jumps off an enemy: the speed upwards for this Kong, with the partner on the shoulders, or for this animal */
void apply_stomp_speed(void)
{
    u16 k = this_object();
    ASSUME(mount_known());                      /* the type picks the number: only 0 and the four animals are ever written to MountType ($B8852A, $B89CBD) */
    OBJ_YSPEED(k) = constant(MountType != 0 ? (u16)((MountType - 0xE0) << 1) : carries_partner() ? KC_TEAM_JUMP : KC_JUMP);
}
NATIVE(0xB89071, apply_stomp_speed, RTS, X) { apply_stomp_speed(); cpu.x = CurObject; }
NATIVE(0xB8906D, apply_stomp_speed_far, RTL, X) { apply_stomp_speed(); cpu.x = CurObject; }

/* $B89243: a partner that stands about after a throw comes back; then the active Kong is selected */
static void call_partner_back(void)
{
    select_other_kong();
    if (OBJ_STATE(this_object()) == STATE_THROWN_STANDS) send_catch_up();
    select_active_kong();
}
NATIVE(0xB89243, call_partner_back, RTS, X | Y) { call_partner_back(); cpu.x = CurObject; cpu.y = AnimKong; }

static void team_bounce(void) { kong_animation(ANIM_TEAM_BOUNCE); set_state(this_object(), STATE_TEAM_AIR); }

/* $B88F2F: pushed: arguments: the speeds */
static void push_request(void)
{
    u16 k = other_object(RequestObject);
    bool active = k == ActiveKong;
    if (active) {
        call_partner_back();
        if (OBJ_ANIM_FLAGS(k) & 1) return;      /* its animation lets it not */
    }
    OBJ_XSPEED(k) = RequestArg(0);
    OBJ_XTARGET(k) = 0;
    OBJ_YSPEED(k) = RequestArg(1);
    if (!active) return;
    stop_camera_push();
    gravity_rising();
    normal_fall_max();
    KD_JUMP_START(this_data()) = FrameCount;
    if (MountType != 0) {
        set_state(k, MountType == TYPE_SPIDER ? STATE_RIDE_68 : STATE_RIDE_AIR);
        ride_animation(RIDE_AIR);
    } else if (Carried == 0) state_and_animation(STATE_AIR, ANIM_AIR);
    else if (carries_partner()) state_and_animation(STATE_TEAM_AIR, ANIM_TEAM_AIR);
    else state_and_animation(STATE_CARRY_AIR, ANIM_CARRY_AIR);
}
NATIVE(0xB88F2F, push_request, RTL, 0) { push_request(); }

/* $B88FB7: thrown up by something: argument: the speed */
static void jump_with(void)
{
    stop_camera_push();
    freeze(0x1C, 2);
    select_active_kong();
    OBJ_YSPEED(this_object()) = RequestArg(0);
    gravity_falling();
    normal_fall_max();
    if (carries_partner()) { team_bounce(); return; }
    let_go_of_carried();
    kong_animation(ANIM_BOUNCE);
    set_state(this_object(), STATE_BOUNCE);
    call_partner_back();
}
NATIVE(0xB88FB7, jump_with, RTL, 0) { jump_with(); }

/* $B89001: has jumped on an enemy */
static void stomp(void)
{
    stop_camera_push();
    freeze(0x1C, 2);
    select_active_kong();
    apply_stomp_speed();
    gravity_falling();
    normal_fall_max();
    if (carries_partner()) { team_bounce(); return; }
    if (MountType != 0) {
        let_go_of_carried();
        if (KongFlags & 0x4000) return;
        ride_animation(RIDE_AIR);
        set_state(this_object(), MountType == TYPE_ELEPHANT ? STATE_RIDE_AIR : STATE_RIDE_68);
        return;
    }
    let_go_of_carried();
    kong_animation(ANIM_BOUNCE);
    set_state(this_object(), STATE_BOUNCE);
}
NATIVE(0xB89001, stomp, RTL, 0) { stomp(); }

/* $B8909A: has rolled into an enemy: with Y held the roll goes on, a pixel a frame faster, and for a time without falling */
static void roll_hit(void)
{
    freeze(0x1C, 2);
    if (MountType != 0) return;
    select_active_kong();
    u16 k = this_object(), d = this_data();
    if (!(KD_HELD(d) & PAD_Y) || (OBJ_ANIM_FLAGS(k) & 0x3800) != 0x1000) return;
    u16 speed = KD_ROLL_SPEED(d) + 0x0100;
    if (!((u16)(speed - 0x0680) & 0x8000)) speed = 0x0680;
    KD_ROLL_SPEED(d) = speed;
    set_roll_goal();
    KD_ROLL_TIME(d) = constant(KC_ROLL_TIME);
    OBJ_YSPEED(k) = 1;
    set_state(k, STATE_ROLL_HIT);
    KongFlags |= 0x0001;
}
NATIVE(0xB8909A, roll_hit, RTL, 0) { roll_hit(); }

/* turns against the way it is thrown to; no speed: stays */
static void face_away(u16 k, u16 speed) { if (speed != 0) face(k, (speed >> 1) ^ ATTR_FLIP_X); }

/* $B8910F: has run into something hard or strong: thrown back. Arguments: X speed, Y speed, the side it looks to is against the third.
 * In an updraft it bounces off instead; the same (with a short protection) from the second time on, out of the water, in some levels. */
static void bounce_off(void)
{
    if (KongFlags & 0x4000) { stomp(); return; }
    bool again = KongFlags & 0x2000;
    KongFlags |= 0x2000;
    if (again && !(LevelFlags2 & 0x0800) && OBJ_Y(active_kong()) < WaterY) {
        if (MountType == TYPE_SWORDFISH) return;
        protect_for(0x18);
        stomp();
        return;
    }
    stop_camera_push();
    select_active_kong();
    freeze(0x1C, 2);
    protect_for(8);
    u16 k = this_object(), x_speed = RequestArg(0), y_speed = RequestArg(1);
    if (OBJ_STATE(k) == STATE_ROCKET) { OBJ_XSPEED(k) = x_speed & 0x8000 ? -0x0100 : 0x0100; return; }
    if (!carries_partner() && MountType == TYPE_BIRD) {
        OBJ_XSPEED(k) = x_speed;
        OBJ_XTARGET(k) = x_speed;
        OBJ_YSPEED(k) = asr(-OBJ_YSPEED(k), 1);
        OBJ_YTARGET(k) = 0;
        set_state(k, STATE_FLY_HURT);
        ride_animation(RIDE_WALK);
        return;
    }
    if (!carries_partner()) let_go_of_carried();
    gravity_falling();
    normal_fall_max();
    if (!carries_partner() && MountType == 0) call_partner_back();
    OBJ_XSPEED(k) = x_speed;
    OBJ_XTARGET(k) = 0;
    OBJ_YSPEED(k) = y_speed;
    face_away(k, RequestArg(2));
    if (carries_partner()) team_bounce();
    else if (MountType == 0) { kong_animation(ANIM_ROLL_BOUNCE); set_state(k, STATE_PUSHED); }
}
NATIVE(0xB8910F, bounce_off, RTL, 0) { bounce_off(); }

/* ---- hits ------------------------------------------------------------------------------------------------------------------- */

/* $B89422: falls out of the level */
static void start_fallen(void)
{
    normal_fall_max();
    u16 k = this_object();
    KD_GRAVITY(this_data()) = constant(KC_FALLEN_GRAVITY);
    OBJ_YSPEED(k) = constant(KC_FALLEN_YSPEED);
    OBJ_XSPEED(k) = OBJ_XTARGET(k) = looks_left(k) ? 0x0100 : -0x0100;
    OBJ_COLLIDES(k) = 0x0100;
    if (!(LevelFlags & 0x0004) && MountType != 0) OBJ_ATTR(k) |= ATTR_PRIORITY;
}
NATIVE(0xB89422, start_fallen, RTS, X) { start_fallen(); cpu.x = CurObject; }

/* $B895E0: falls off the beaten swordfish */
static void start_fallen_in_water(void)
{
    u16 d = this_data();
    KD_GRAVITY(d) = constant(KC_FALLEN_GRAVITY);
    KD_FALL_MAX(d) = constant(KC_FALL_MAX);
    OBJ_YSPEED(this_object()) = constant(KC_FALLEN_YSPEED);
}
NATIVE(0xB895E0, start_fallen_in_water, RTS, X) { start_fallen_in_water(); cpu.x = CurObject; }

/* the selected Kong is hurt and runs away */
static void start_hurt(void)
{
    u16 k = this_object();
    stop(k);
    OBJ_COLLIDES(k) = 0;
    gravity_falling();
    normal_fall_max();
    OBJ_ATTR(k) &= ~ATTR_FLIP_X;
    OBJ_YSPEED(k) = constant(KC_HURT_YSPEED);
    set_state(k, STATE_HURT);
    kong_animation(ANIM_HURT);
}
static void fall_alone(void) { set_state(this_object(), STATE_FALLEN); start_fallen(); kong_animation(ANIM_FALLEN); }
static bool take_partner(void) { bool there = partner_there(); GameFlags &= ~GF_PARTNER; return there; }

/* two players together: the one who takes over has to press Start first */
static void wait_for_start(void)
{
    u16 k = active_kong();
    StateBeforeWait = OBJ_STATE(k);
    set_state(k, STATE_WAIT_START_2);
}

/* the partner is brought to within 288 by 256 pixels of the hurt Kong, whose place it will take */
static void bring_near(u16 partner, u16 k)
{
    u16 way = OBJ_X(k) - OBJ_X(partner);
    face(partner, way >> 1);
    if (way & 0x8000) { if (way < (u16)-0x0120) OBJ_X(partner) = OBJ_X(k) + 0x0120; }
    else if (way >= 0x0120) OBJ_X(partner) = OBJ_X(k) - 0x0120;
    way = OBJ_Y(partner) - OBJ_Y(k);
    if (way & 0x8000) { if (way < (u16)-0x0100) OBJ_Y(partner) = OBJ_Y(k) - 0x0100; }
    else if (way >= 0x0100) OBJ_Y(partner) = OBJ_Y(k) + 0x0100;
}

static void mount_leaves(u16 state, u16 more)   /* the animal without its rider; its animation is a constant of its kind */
{
    exchange_with_mount();
    u16 animal = CurObject = Mount;
    set_order(animal, ORDER_ANIMAL);
    set_state(animal, state);
    start_animation(constant_of(animal, 8) + more);
}

/* $B894A1: with an animal: it runs away frightened; the Kong keeps its partner and is protected for a while */
static void hit_with_mount(void)
{
    freeze(0x80, 0x14);
    MountWait = 0x3C;
    protect();
    u16 animal = other_object(Mount);
    OBJ_Y(animal) = OBJ_Y(active_kong()) - 0x10;
    put_beside_kong(animal);
    mount_leaves(3, 1);
    OBJ_YTARGET(animal) = 0;
    OBJ_YSPEED(animal) = 0;
    OBJ_MOVEMENT(animal) = 0x4A;
    select_active_kong();
    u16 k = this_object();
    OBJ_YSPEED(k) = constant_of(animal, 0x0A);
    stop(k);
    jump_off();
    no_animal();
    mount_camera();
}
static void swordfish_sound(void) { cpu.a = 0x0012; original(0xBFF006, RTL); }

/* $B8952E: with the swordfish: the one who steered is lost; the partner takes over, still riding */
static void hit_with_swordfish(void)
{
    if (!take_partner()) {
        freeze(3, 0xF0);
        swordfish_sound();
        mount_leaves(2, 0);
        stop(other_object(Mount));
        OBJ_MOVEMENT(Mount) = 0;
        select_active_kong();
        set_state(this_object(), STATE_MOUNT_LOST);
        stop(this_object());
        start_fallen_in_water();
        kong_animation(ANIM_FALLEN);
        no_animal();
        return;
    }
    freeze(0x80, 0x14);
    swordfish_sound();
    exchange_with_mount();
    swap_active_kong();
    restore_palettes();
    select_other_kong();
    set_state(this_object(), STATE_MOUNT_LOST);
    stop(this_object());
    start_fallen_in_water();
    kong_animation(0x23);
    mount_animation(0);
    select_active_kong();
    mount_animal();
    protect();
    if (TwoPlayerMode == 1) wait_for_start();
}

/* $B895FA: turned into an animal: with a partner left the same animal goes on, the other Kong in it */
static void hit_as_animal(void)
{
    if (!take_partner()) {
        u16 k = this_object();
        OBJ_CONTACT_WORD(k) = 0;
        set_state(k, STATE_RIDE_FALLEN);
        ride_animation(RIDE_FALLEN);
        freeze(3, 0xF0);
        start_fallen();
        return;
    }
    freeze(0x1F, 0x14);
    for (int field = 0x0E; field < OBJECT_SIZE; field += 2) exchange(active_kong() + field, other_kong() + field);
    Tmp1A = 0xFFFF;                             /* the original counts there */
    swap_active_kong();
    select_active_kong();
    ride_animation(RIDE_HURT);
    protect();
    OBJ_COLLIDES(this_object()) = 0x0100;
    if (TwoPlayerMode == 1) { wait_for_start(); FreezeFlags &= ~(FREEZE_ACTIVE_KONG | FREEZE_OTHER_KONG); }
}

/* $B89687: the vehicle runs against a wall, or a Kong is hit in it: it is told so. The partner takes over there. */
static void crash_in_vehicle_now(void)
{
    if (KongsVehicle != 0) OBJ_ANIM_SCRIPT(other_object(KongsVehicle)) |= 8;
    if (!take_partner()) { select_active_kong(); fall_alone(); KongsVehicle = 0; return; }
    swap_active_kong();
    select_other_kong();
    start_hurt();
    select_active_kong();
    kong_animation(ANIM_IN_VEHICLE);
    u16 k = this_object();
    set_state(k, STATE_IN_VEHICLE);
    if (TwoPlayerMode == 1) wait_for_start();
    OBJ_XSPEED(k) = 0;
    OBJ_YSPEED(k) = 0x0100;
    OBJ_Y(k) = OBJ_Y(other_object(KongsVehicle)) - 1;
    protect();
    OBJ_VISIBLE(k) |= HIDDEN;
    restore_palettes();
    freeze(7, 0x2D);
}
/* $B8967C */
static void crash_in_vehicle(void) { if (in_bonus_level()) bonus_lost(); else crash_in_vehicle_now(); }
NATIVE(0xB8967C, crash_in_vehicle, RTL, 0) { crash_in_vehicle(); }

/* $B89318: the active Kong is hit */
static void active_is_hit(void)
{
    if (KongsVehicle != 0) { crash_in_vehicle_now(); return; }
    let_go_of_carried();
    end_camera_lock();
    GameFlags &= ~GF_ROPE;
    select_active_kong();
    normal_look();
    if (MountType != 0) {
        if (Mount == 0) hit_as_animal();
        else if (MountType == TYPE_SWORDFISH) hit_with_swordfish();
        else hit_with_mount();
        return;
    }
    if (!take_partner()) { fall_alone(); freeze(3, 0x01E0); return; }
    freeze(7, 0xF0);
    u16 k = this_object();
    SavedX = OBJ_X(k);
    SavedY = OBJ_Y(k);
    SavedXSpeed = OBJ_XSPEED(k);
    start_hurt();
    select_other_kong();
    normal_look();
    u16 partner = this_object();
    set_state(partner, STATE_TAKEOVER_WAIT);
    OBJ_5C(partner) = 0x2D;
    OBJ_COLLIDES(partner) = 0x0100;
    bring_near(partner, k);
    copy_layer(k, partner);
}
/* $B89461: the partner is hit, thrown or on its own */
static void partner_is_hit(void)
{
    if (in_bonus_level()) { bonus_lost(); return; }
    GameFlags &= ~GF_PARTNER;
    select_other_kong();
    start_hurt();
}

/* $B89302 */
static void hit(void)
{
    if (in_bonus_level()) bonus_lost();
    else if (RequestObject == ActiveKong) active_is_hit();
    else partner_is_hit();
}
NATIVE(0xB89302, hit, RTL, 0) { hit(); }

/* $B892DD: the same, but the hurt one does not come back (probably) */
static void die(void)
{
    if (in_bonus_level()) bonus_lost();
    else if (RequestObject == ActiveKong) { KongFlags |= 0x8000; active_is_hit(); }
    else { TrailFlags |= 0x8000; partner_is_hit(); }
}
NATIVE(0xB892DD, die, RTL, 0) { die(); }

/* $B8926B: both are lost at once */
static void both_lost(void)
{
    if ((LevelKind & 0xFF) == 2) { bonus_lost(); return; }
    select_active_kong();
    normal_look();
    u16 k = this_object();
    OBJ_VISIBLE(k) = 0;
    OBJ_FRAME(k) = 0;
    OBJ_FRAME_SHOWN(k) = 0;
    fall_alone();
    if (partner_there()) {
        select_other_kong();
        u16 partner = this_object();
        OBJ_X(partner) = OBJ_X(k);
        OBJ_Y(partner) = OBJ_Y(k);
        OBJ_VISIBLE(partner) = 0;
        OBJ_FRAME(partner) = 0;
        OBJ_FRAME_SHOWN(partner) = 0;
        face(partner, OBJ_ATTR(k) ^ ATTR_FLIP_X);
        fall_alone();
    }
    freeze(3, 0xF0);
}
NATIVE(0xB8926B, both_lost, RTL, 0) { both_lost(); }

/* $B89107, $B890F2: a partner that lies there after a throw is touched: it goes back; in $B890F2 one that is dazed is hit */
static void partner_back_request(void) { select_other_kong(); send_catch_up(); }
NATIVE(0xB89107, partner_back_request, RTL, 0) { partner_back_request(); }
static void dazed_partner_touched(void)
{
    select_other_kong();
    if (OBJ_STATE(this_object()) != STATE_THROWN_LANDED) { send_catch_up(); return; }
    RequestObject = this_object();
    hit();
}
NATIVE(0xB890F2, dazed_partner_touched, RTL, 0) { dazed_partner_touched(); }

/* $B89256 */
static void partner_fetched(void)
{
    select_other_kong();
    set_state(this_object(), STATE_THROWN_FETCHED);
    GlideStep = 0;
    GlideSteps = 0x14;
}
NATIVE(0xB89256, partner_fetched, RTL, 0) { partner_fetched(); }

/* ---- the two as a team ------------------------------------------------------------------------------------------------------------ */

bool team_up_refused(void);                     /* $B8DD20, c/kong_buttons.c */

static void take_on_shoulders(void)
{
    Carried = OtherKong;
    CarryX = 0;
    CarryY = 0;
    CarryOrder = 1;
    select_active_kong();
}
static void walk_not_run(void) { KD_FLAGS(this_data()) &= ~KD_RUNS; }

/* $B8972D: the partner climbs on the shoulders */
static void team_up(void)
{
    if (team_up_refused()) return;
    freeze(7, 0xF0);
    take_on_shoulders();
    set_state(this_object(), STATE_TEAM_WAIT);
    stop(this_object());
    walk_not_run();
    kong_animation(ANIM_TEAM_WAIT);
    select_other_kong();
    set_state(this_object(), STATE_CLIMB_SHOULDERS);
    new_trail(0x1F, ANIM_TUMBLE, 0, this_object() == Kong2Object ? -0x1A : -0x20);
    OBJ_COLLIDES(this_object()) = 0;
    kong_animation(ANIM_TUMBLE);
}
NATIVE(0xB8972D, team_up, RTL, 0) { team_up(); }

static void catch_partner(void)
{
    take_on_shoulders();
    set_state(this_object(), STATE_TEAM_CATCH);
    walk_not_run();
    kong_animation(ANIM_TEAM_BOUNCE);
}
static void partner_sits(void)
{
    select_other_kong();
    set_state(this_object(), STATE_ON_SHOULDERS);
    OBJ_COLLIDES(this_object()) = 0;
}

/* $B8979C: the active Kong has reached the partner that it threw: up on the shoulders, or, when it carries something, back behind it */
static void thrown_reached(void)
{
    u16 refused = flags_of_active() & (SF_BUSY | SF_NO_TEAM);
    if (refused & SF_BUSY) return;
    if (refused || Carried != 0) {
        select_other_kong();
        partner_follows(4, 2);
        TrailFlags &= ~0x0010;
        return;
    }
    catch_partner();
    normal_fall_max();
    gravity_rising();
    partner_sits();
    unfreeze();
    carry_partner();
}
NATIVE(0xB8979C, thrown_reached, RTL, 0) { thrown_reached(); }

/* $B89812 */
static void catch_thrown(void)
{
    if (active_has_flag(SF_BUSY | SF_NO_TEAM) || Carried != 0) return;
    catch_partner();
    partner_sits();
    carry_partner();
}
NATIVE(0xB89812, catch_thrown, RTL, 0) { catch_thrown(); }

/* $B8985A: the partner gets off */
static void put_partner_down(void)
{
    if (active_has_flag(SF_BUSY)) return;
    Carried = 0;
    select_active_kong();
    state_and_animation(STATE_PUT_DOWN, ANIM_PUT_DOWN);
    select_other_kong();
    put_down_fall_max();
    put_down_gravity();
    u16 partner = this_object();
    stop(partner);
    OBJ_YSPEED(partner) = -0x0500;
    OBJ_Y(partner) = OBJ_Y(active_kong()) + (partner == Kong2Object ? -0x10 : -0x18);
    state_and_animation(STATE_GET_DOWN, ANIM_TUMBLE);
}
NATIVE(0xB8985A, put_partner_down, RTL, 0) { put_partner_down(); }

/* $B898ED: a Kong gets into the vehicle ($220): arguments: the vehicle, which Kong */
static void get_in_vehicle(void)
{
    send_partner_back();
    select_kong(RequestArg(1));
    let_go_of_carried();
    stop_camera_push();
    u16 k = this_object();
    OBJ_5C(k) = RequestArg(0);
    kong_animation(ANIM_IN_VEHICLE);
    if (k != ActiveKong) {
        set_state(k, STATE_IN_VEHICLE_OTHER);
        if (!(OBJ_COLLIDES(k) & 0x0010)) return;
        select_active_kong();
        state_and_animation(STATE_FLY_TO_THROWN, ANIM_TUMBLE);
        GlideStep = 0;
        GlideSteps = 0x20;
        return;
    }
    set_state(k, STATE_IN_VEHICLE);
    if (!partner_there()) return;
    select_other_kong();
    if (OBJ_STATE(this_object()) == STATE_IN_VEHICLE_OTHER) return;
    OBJ_COLLIDES(this_object()) = 0;
    send_catch_up();
}
NATIVE(0xB898ED, get_in_vehicle, RTL, 0) { get_in_vehicle(); }

/* $B8995F: into an updraft (probably): argument: X where it is */
static void into_updraft(void)
{
    select_active_kong();
    let_go_of_carried();
    u16 k = this_object();
    state_and_animation(STATE_UPDRAFT, 0x55);
    OBJ_YSPEED(k) = constant(KC_UPDRAFT_JUMP);
    stop(k);
    OBJ_5C(k) = 0x0A;
    OBJ_5E(k) = RequestArg(0);
    OBJ_MOVEMENT(k) = 0;
    protect_for(0x14);
}
NATIVE(0xB8995F, into_updraft, RTL, 0) { into_updraft(); }

/* $B89995 */
static void carried_away(void)
{
    select_active_kong();
    kong_animation(0x56);
    W16(0x04A6) = W16(0x04A8) = 0x8000;
    PushX = 0;
    KongFlags |= 0x4000;
}
NATIVE(0xB89995, carried_away, RTL, 0) { carried_away(); }

/* ---- the two change their roles ---- */

/* $B89A13: a speed that brings the selected Kong to the other one in 32 frames */
static void swim_towards(u16 other)
{
    u16 k = this_object();
    OBJ_XSPEED(k) = (OBJ_X(other) - OBJ_X(k)) << 3;
    OBJ_XTARGET(k) = 0;
    OBJ_YSPEED(k) = (OBJ_Y(other) - OBJ_Y(k)) << 3;
}
NATIVE(0xB89A13, swim_towards, RTS, X) { x_is_this(); y_is_object(); swim_towards(cpu.y); }

/* $B899B3: under water */
static void swap_in_water(void)
{
    if ((GameFlags2 & 2) || OBJ_Y(other_kong()) < WaterY) return;
    GlideStep = 0x20;
    select_active_kong();
    u16 k = this_object();
    swim_towards(OtherKong);
    SavedX = OBJ_X(k);
    SavedY = OBJ_Y(k);
    state_and_animation(STATE_SWAP_WATER_1, ANIM_SWIM);
    select_other_kong();
    swim_towards(ActiveKong);
    state_and_animation(STATE_SWAP_WATER_2, ANIM_SWIM);
    sound(0x0707);
    freeze(7, 0x78);
}
NATIVE(0xB899B3, swap_in_water, RTL, 0) { swap_in_water(); }

/* $B89B7B: goes along the ground from WayX, WayY, pixel by pixel. False: a step of more than 8 pixels, or no ground */
#define WayLeft W16(0x005E)
#define WayStep W16(0x0060)
#define WayX    W16(0x0088)
#define WayY    W16(0x008A)
static bool way_is_free(void)
{
    WayStep = WayLeft & 0x8000 ? -1 : 1;
    if (WayLeft & 0x8000) WayLeft = -WayLeft;
    do {
        WayX += WayStep;
        u16 height = map_height(cpu.x, WayX, WayY);
        if (height & 0x8000) return false;
        u16 y = 0x6300 - height;
        if ((u16)(y - WayY + 8) >= 0x10) return false;
        WayY = y;
    } while (--WayLeft != 0);
    return true;
}
NATIVE(0xB89B7B, way_is_free, RTS, X | C) { cpu.c = !way_is_free(); }

static bool level_way(u16 k, u16 y) { return (u16)(OBJ_Y(k) - y + 0x10) < 0x20; }

/* $B89A2C: on land. The two stand 36 pixels apart then (28 when Kong 2 is the partner, and 13 more must be free): the ground must go on that far. */
static void swap_on_land(void)
{
    u16 k = active_kong(), partner = other_kong();
    WayX = OBJ_X(k);
    WayY = OBJ_Y(k);
    bool right = OBJ_X(partner) >= OBJ_X(k);
    cpu.x = k;
    if (partner != Kong2Object) {
        WayLeft = right ? 0x24 : -0x24;
        if (!way_is_free() || !level_way(k, WayY)) return;
    } else {
        WayLeft = right ? 0x1C : -0x1C;
        if (!way_is_free()) return;
        Tmp3A = WayX;
        Tmp3C = WayY;
        WayLeft = WayStep & 0x8000 ? -0x0D : 0x0D;
        if (!way_is_free() || !level_way(k, Tmp3C)) return;
        WayX = Tmp3A;
        WayY = Tmp3C;
    }
    OBJ_X(partner) = SavedX2 = WayX;
    OBJ_Y(partner) = SavedY2 = WayY;
    OBJ_VISIBLE(partner) = 0;
    SavedX = OBJ_X(k);
    SavedY = OBJ_Y(k);
    OBJ_VISIBLE(k) = 0;
    OBJ_Y_FRACTION(k) = 0;
    u16 protected = KD_PROTECTED(active_data());
    swap_active_kong();
    KD_PROTECTED(active_data()) = protected;
    k = active_kong(); partner = other_kong();
    face(k, (u16)(OBJ_X(partner) - OBJ_X(k)) >> 1);
    OBJ_GROUND_Y(k) = OBJ_GROUND_Y(partner);
    OBJ_GROUND_BELOW(k) = OBJ_GROUND_BELOW(partner);
    CarryX = mirrored(k, SavedX - SavedX2);
    CarryY = SavedY - SavedY2;
    CarryOrder = -1;
    Carried = partner;
    select_other_kong();
    set_state(partner, STATE_SWAP_2);
    OBJ_MOVEMENT(partner) = partner == Kong2Object ? 3 : 0;
    stop(partner);
    OBJ_YSPEED(partner) = 0;
    kong_animation(ANIM_SWAP_2);
    select_active_kong();
    set_state(k, STATE_SWAP_1);
    OBJ_MOVEMENT(k) = 0;
    stop(k);
    OBJ_YSPEED(k) = 0;
    kong_animation(ANIM_SWAP_1);
    restore_palettes();
    sound(0x0707);
    freeze(7, 0x78);
}
NATIVE(0xB89A2C, swap_on_land, RTL, 0) { swap_on_land(); }

/* ---- walk scripts ---- */

static void run_script_from_now(u16 number)
{
    send_partner_back();
    let_go_of_carried();
    select_active_kong();
    set_state(this_object(), STATE_SCRIPT_HIDDEN);
    start_script(number);
}
/* $B89BC3: the boss is beaten: the script of this level */
void after_boss(void)
{
    if (GameFlags2 & GF2_CAN_LEAVE) leave_after_glide();
    else run_script_from_now(StartLevel - 0x1D);
}
NATIVE(0xB89BC3, after_boss, RTL, 0) { after_boss(); }
/* $B89BEA */
static void walk_script(void) { run_script_from_now(RequestArg(0)); }
NATIVE(0xB89BEA, walk_script, RTL, 0) { walk_script(); }

/* ---- $B882E6 (others call $B8806C): after all objects have run, the request that is left is carried out -------------------------------------------- */

static void grab_level_rope_request(void)   { grab_level_rope(0); }
static void grab_upright_rope_request(void) { grab_upright_rope(0); }
/* In the order of the table $B88000, REQ_TEAM_UP first. The last one, REQ_LEFT ($B88336), is the leaving itself. */
static void (*const requests[])(void) = {
    team_up, catch_thrown, thrown_reached, put_partner_down, swap_on_land, swap_in_water, grab_hook, grab_rope_object, grab_level_rope_request, grab_upright_rope_request,
    grab_level_rope_from_upright, grab_upright_rope_from_level, rope_falls, jump_with, push_request, partner_fetched, stomp, roll_hit, bounce_off, dazed_partner_touched,
    partner_back_request, into_updraft, carried_away, get_in_vehicle, partner_enters_barrel, enter_barrel, barrel_fires, barrel_fires_up, leave_request, mount_request,
    dismount, companion_leaves, no_animals, mount_beaten, hit, crash_in_vehicle, die, both_lost, bonus_lost, bonus_won, walk_script, after_boss, request_nothing, fell_out,
};

/* $B88336: REQ_LEFT, and where run_request() goes when the picture is dark */
static void level_left(void) { cpu.s -= 3; leave_by_reason(); }      /* called with jsl, and does not come back */

/* When the level is being left and the picture has gone dark, nothing else happens any more: the level ends as LeaveReason says, and this does not come back. */
static void run_request(void)
{
    if ((GameFlags & GF_LEAVING) && W16(0x04EC) == 0) { level_left(); return; }
    cpu.db = 0xB8;
    u16 number = Request;
    if (number == 0) return;
    Request = 0;
    ASSUME(number <= REQ_LEFT);                 /* request() is only ever called with one of the 45 numbers: constants in all its callers */
    if (number == REQ_LEFT) { level_left(); return; }
    cpu.a = cpu.x = (number - 1) * 2;           /* what the jump through the table leaves; no request reads it */
    requests[number - 1]();
}
NATIVE(0xB882E6, run_request, RTL, 0) { run_request(); }
NATIVE(0xB88336, level_left, LEAVE, A | X) { level_left(); }
