/* The two Kongs, $B88000-$B8FA1D. docs/kongs.md
 * Kong 1 (type $22C, block $0878) and Kong 2 (type $230, block $08E6) are objects like all others (c/object.h). Beside the block each has a block of
 * $52 bytes more (KONG_DATA: $1480, $14D2). ActiveKong is the one that the pad steers, OtherKong follows. The two change roles, never their blocks. */
#ifndef KONG_H
#define KONG_H
#include "object.h"
#include "kernel.h"
#include "engine.h"

/* ---- the block beside the object ---- */
enum { KONG_1 = 0x0878, KONG_2 = 0x08E6, KONG_1_DATA = 0x1480, KONG_2_DATA = 0x14D2, DUMMY_OBJECT = 0x080A /* the block before the first object: a place to work out positions in */ };
#define KD_ANIMATION(d)   W16((d) + 0x00)   /* wanted animation; Kong 2 shows the one $87 further */
#define KD_PRESSED(d)     W16((d) + 0x02)   /* pad: new in this frame */
#define KD_HELD(d)        W16((d) + 0x04)
#define KD_FLAGS(d)       W16((d) + 0x06)   /* KD_RUNS */
#define KD_GRAVITY(d)     W16((d) + 0x08)   /* added to the Y speed each frame */
#define KD_FALL_MAX(d)    W16((d) + 0x0A)
#define KD_ROLL_SPEED(d)  W16((d) + 0x0E)
#define KD_ROLL_START(d)  W16((d) + 0x10)   /* FrameCount when the roll began */
#define KD_JUMP_START(d)  W16((d) + 0x12)
#define KD_BLINK(d)       W16((d) + 0x14)   /* frames that it still blinks */
#define KD_PROTECTED(d)   W16((d) + 0x16)   /* frames that nothing can hurt it */
#define KD_Y_BEFORE(d)    W16((d) + 0x18)   /* pad at the last change of button Y */
#define KD_Y_PRESSED(d)   W16((d) + 0x1A)   /* FrameCount at the last press of Y, */
#define KD_Y_PRESSED2(d)  W16((d) + 0x1C)   /* ... at the one before, */
#define KD_Y_RELEASED(d)  W16((d) + 0x1E)
#define KD_Y_RELEASED2(d) W16((d) + 0x20)
#define KD_B_PRESSED(d)   W16((d) + 0x22)
#define KD_X_PRESSED(d)   W16((d) + 0x24)
#define KD_ROLL_TIME(d)   W16((d) + 0x26)   /* so many frames after KD_ROLL_START a roll stays level, also over an edge */
#define KD_HANDLE(d, n)      W16((d) + 0x28 + 6 * (n))   /* n = 0, 1: objects near it that it can hang on to, filed anew in each frame, */
#define KD_HANDLE_CODE(d, n) W16((d) + 0x2A + 6 * (n))   /* ... and the routine that gives the box of the handle (24 bits) */
#define KD_HANDLE_BANK(d, n) W16((d) + 0x2C + 6 * (n))
enum { KD_RUNS = 0x0004 };

#define OtherKongData    W16(0x04FF)
static inline bool is_kong(u16 o) { return o == KONG_1 || o == KONG_2; }
static inline u16 active_kong(void) { ASSUME(is_kong(ActiveKong)); return ActiveKong; }     /* only $B89C62 and $B89CBD write it */
static inline u16 other_kong(void)  { ASSUME(is_kong(OtherKong)); return OtherKong; }
static inline bool is_data(u16 d)   { return d == KONG_1_DATA || d == KONG_2_DATA; }
static inline u16 active_data(void) { ASSUME(is_data(ActiveKongData)); return ActiveKongData; }
static inline u16 other_data(void)  { ASSUME(is_data(OtherKongData)); return OtherKongData; }
static inline u16 this_data(void)   { ASSUME(AnimKong == KONG_1_DATA || AnimKong == KONG_2_DATA); return AnimKong; }

/* All numbers of the Kongs and their animals lie in bank $FF ($FF1840 on; the animals' from $FF1BC2): the objects' loop sets the bank before each object ($6B-$6C = $FF1B, then
 * the word at $6A from OBJ_CONSTANTS), and nothing between the loop and a request changes it. A pointer that leaves the bank is an invented one: the original then reads where
 * nothing answers, and what comes back there is not the same in the C (mem16). A real call with another bank is a FAIL. */
static inline u16 number_in_bank_ff(int which) { ASSUME(ConstantsBank == 0xFF && (u32)Constants + (u16)which <= 0xFFFF); return constant(which); }
#define constant(which) number_in_bank_ff(which)

/* ---- the numbers of a Kong: constant(KC_...). The Kongs' table has 4 words for each number: Kong 1, Kong 2, then both under water; OBJ_CONSTANTS points to the right column ---- */
enum KongConstant {
    KC_GRAVITY = 0x000, KC_FALL_MAX = 0x008, KC_GRAVITY_RISING = 0x010 /* while B is held in a jump */, KC_FALL_MAX_SINK = 0x018, KC_GRAVITY_PUT_DOWN = 0x020, KC_FALL_MAX_PUT_DOWN = 0x028,
    KC_JUMP = 0x030, KC_SPIN_VY = 0x038, KC_SPIN_FALL_MAX = 0x040, KC_TEAM_JUMP = 0x048, KC_TEAM_WALK = 0x050,
    KC_THROWN_XSPEED = 0x068, KC_THROWN_GRAVITY = 0x078, KC_THROWN_RATE = 0x080, KC_BOUNCED_XSPEED = 0x088, KC_BOUNCED_TIME = 0x090,
    KC_WALK = 0x0A0, KC_WALK_CARRY = 0x0A8, KC_RUN = 0x0B0, KC_HURT_YSPEED = 0x0B8, KC_FLEE_SPEED = 0x0C0, KC_RATE = 0x0C8, KC_RATE_ICE = 0x0D0, KC_RATE_ICE_2 = 0x0D8,
    KC_FALLEN_GRAVITY = 0x0E8, KC_FALLEN_YSPEED = 0x0F0, KC_ROPE_SPEED = 0x100, KC_ROPE_SPEED_FAST = 0x108, KC_ROPE_UP = 0x110, KC_ROPE_UP_FAST = 0x118, KC_ROPE_DOWN = 0x120, KC_ROPE_DOWN_FAST = 0x128,
    KC_ROLL_FROM_STANDING = 0x150, KC_ROLL = 0x158, KC_ROLL_FAST = 0x160, KC_ROLL_TIME = 0x168, KC_SHOT_GRAVITY = 0x170, KC_SHOT_RATE = 0x178, KC_SWAP_YSPEED = 0x180,
    KC_ROCKET_PUSH_MAX = 0x188, KC_ROCKET_FALL_MAX = 0x190, KC_ROCKET_LAND_MAX = 0x198, KC_ROCKET_GRAVITY = 0x1A0, KC_ROCKET_GRAVITY_EMPTY = 0x1A8, KC_ROCKET_RISE_MAX = 0x1B0, KC_ROCKET_CRASH_UP = 0x1B8,
    KC_ROCKET_MAIN = 0x1C0, KC_ROCKET_SIDE_LIFT = 0x1C8, KC_ROCKET_SIDE_PUSH = 0x1D0, KC_ROCKET_XSPEED_MAX = 0x1D8,
    KC_SKIP_SLOW = 0x1E0, KC_SKIP = 0x1E8, KC_SKIP_FAST = 0x1F0, KC_SKIP_JUMP_1 = 0x1F8, KC_SKIP_JUMP_2 = 0x200, KC_DOWN_GRAVITY = 0x208,
    KC_STROKE = 0x210, KC_STROKE_UP = 0x218, KC_STROKE_DOWN = 0x220, KC_SWIM_GRAVITY = 0x228, KC_SWIM_FALL_MAX = 0x230, KC_SWIM_DOWN_MAX = 0x238, KC_SWIM = 0x240, KC_SWIM_FAST = 0x248,
    KC_SURFACE = 0x270, KC_SURFACE_FAST = 0x278, KC_RIDE_LEAP = 0x280, KC_UPDRAFT_JUMP = 0x288, KC_RIDE_WALK = 0x2C8 /* + 8 for each animal; fast: + $20 */, KC_RIDE_WALK_CARRY = 0x308,
    KC_DIVE_GRAVITY_RISING = 0x310, KC_DIVE_GRAVITY = 0x318, KC_DIVE_XSPEED = 0x320, KC_DIVE_STROKE = 0x330, KC_DIVE_SINK_MAX = 0x340, KC_DIVE_FALL_MAX = 0x348, KC_DIVE_RIDER = 0x030 /* added for the animal alone or with a rider */,
};

/* ---- what a Kong does: low byte of OBJ_STATE, index into the table $B8A191 (address, flags). docs/kongs.md says which level showed it ---- */
enum KongState {
    STATE_FREE_FLIGHT = 0x00 /* left over from development */, STATE_WALK = 0x01, STATE_AIR = 0x02, STATE_ROLL = 0x03, STATE_ROLL_FAST = 0x04, STATE_05 = 0x05, STATE_ABSENT = 0x06, STATE_AIR_2 = 0x07,
    STATE_ROPE_ACROSS = 0x08, STATE_ROPE_ACROSS_END = 0x09, STATE_0A = 0x0A, STATE_ROPE_UP = 0x0B, STATE_ROPE_UP_END = 0x0C, STATE_FALLEN = 0x0D, STATE_ROLL_HIT = 0x0E, STATE_BOUNCE = 0x0F,
    STATE_CARRY = 0x10, STATE_CARRY_AIR = 0x11, STATE_SET_DOWN = 0x12, STATE_THROW = 0x13, STATE_HOOK = 0x14, STATE_15 = 0x15, STATE_HANDLE_UP = 0x16, STATE_HANDLE_UP_END = 0x17,
    STATE_SWIM = 0x18, STATE_SKIP_WATER = 0x19, STATE_LEAVE_FALL = 0x1A, STATE_LEAVE_WALK = 0x1B, STATE_IN_BARREL = 0x1C, STATE_BARREL_SHOT = 0x1D, STATE_LEAVE_SWIM = 0x1E, STATE_WAIT_FADE = 0x1F,
    STATE_WAIT_BONUS_END = 0x20, STATE_PUSHED = 0x21, STATE_HANDLE_LIFT = 0x22, STATE_RIDE_WALK = 0x23, STATE_RIDE_AIR = 0x24, STATE_RIDE_SURFACE = 0x25, STATE_RIDE_CARRY = 0x26,
    STATE_RIDE_CARRY_AIR = 0x27, STATE_RIDE_DUCK = 0x28, STATE_RIDE_THROW = 0x29, STATE_RIDE_SUCK = 0x2A, STATE_RIDE_CRY = 0x2B, STATE_RIDE_CHARGE = 0x2C, STATE_FLY = 0x2D, STATE_FLY_STRIKE = 0x2E,
    STATE_FLY_TURN = 0x2F, STATE_FLY_PUSHED = 0x30, STATE_FLY_HURT = 0x31, STATE_RIDE_FALLEN = 0x32, STATE_FOLLOW = 0x33, STATE_FOLLOW_INTO = 0x34, STATE_WITH_OTHER = 0x35,
    STATE_HURT = 0x36, STATE_HURT_RUN = 0x37, STATE_HURT_FLEE = 0x38, STATE_TAKEOVER_WAIT = 0x39, STATE_TAKEOVER = 0x3A, STATE_TAG_ARC = 0x3B, STATE_ROCKET = 0x3C, STATE_TEAM_WAIT = 0x3D,
    STATE_CLIMB_SHOULDERS = 0x3E, STATE_TEAM_WALK = 0x3F, STATE_ON_SHOULDERS = 0x40, STATE_PUT_DOWN = 0x41, STATE_GET_DOWN = 0x42, STATE_TEAM_CATCH = 0x43, STATE_TEAM_AIR = 0x44,
    STATE_TEAM_THROW = 0x45, STATE_46 = 0x46, STATE_THROWN_AWAY = 0x47, STATE_THROWER_WAITS = 0x48, STATE_THROWN = 0x49, STATE_THROWN_LANDED = 0x4A, STATE_CATCH_UP = 0x4B, STATE_THROWN_FETCHED = 0x4C,
    STATE_THROWN_STANDS = 0x4D, STATE_FLY_TO_THROWN = 0x4E, STATE_THROWN_HEAVY = 0x4F, STATE_THROWN_FELL = 0x50, STATE_THROWN_ROLLS = 0x51, STATE_ON_ROLLING = 0x52 /* stands on the partner that rolls */, STATE_THROWN_HOLDS = 0x53,
    STATE_FLY_TO_LEAVER = 0x54, STATE_LEAVER_WAITS = 0x55, STATE_STILL = 0x56, STATE_ON_2D4 = 0x57 /* on a thing of type $2D4 */, STATE_IN_VEHICLE = 0x58, STATE_IN_VEHICLE_OTHER = 0x59, STATE_WAIT_START = 0x5A, STATE_WAIT_START_2 = 0x5B,
    STATE_VEHICLE_OUT = 0x5C, STATE_VEHICLE_GONE = 0x5D, STATE_MOUNT_LOST = 0x5E, STATE_HANDLE_OTHER = 0x5F, STATE_UPDRAFT = 0x60, STATE_SWAP_1 = 0x61, STATE_SWAP_2 = 0x62, STATE_DIVE = 0x63,
    STATE_DIVE_PICK = 0x64, STATE_DIVE_CARRY = 0x65, STATE_DIVE_TURN = 0x66, STATE_RIDE_67 = 0x67, STATE_RIDE_68 = 0x68, STATE_RIDE_BUTTONS_OFF = 0x69, STATE_DUCK = 0x6A,
    STATE_6B = 0x6B, STATE_6C = 0x6C, STATE_6D = 0x6D, STATE_SWAP_WATER_1 = 0x6E, STATE_SWAP_WATER_2 = 0x6F, STATE_SCRIPT_HIDDEN = 0x70, STATE_SCRIPT_STAND = 0x71, STATE_SCRIPT_FLOAT = 0x72,
    STATE_SCRIPT_WALK = 0x73, STATE_SCRIPT_OTHER = 0x74, STATE_SCRIPT_START = 0x75, STATE_SCRIPT_JUMP = 0x76, STATE_SCRIPT_CHEER = 0x77, STATE_COUNT = 120
};
enum { STATE_TABLE = 0xB8A191 };
enum { SF_BUSY = 0x0001 /* no requests below $2B, no team */, SF_LEAVING = 0x0002 /* read at $B8E80E */, SF_NO_PARTNER = 0x0004 /* no tag barrel */, SF_LEFT = 0x0008, SF_NO_TEAM = 0x0010,
       SF_FOLLOWS = 0x0020 /* the partner may change places */, SF_THROWN = 0x0080, SF_THROWN_2 = 0x0100 };
u16 state_flags(u16 kong);

/* ---- requests: whoever wants to change the Kongs files one; after all objects have run the highest number of the frame is carried out ($B882E6) ---- */
enum KongRequest {
    REQ_TEAM_UP = 0x01, REQ_CATCH_THROWN = 0x02, REQ_THROWN_FETCHED = 0x03, REQ_PUT_DOWN = 0x04, REQ_SWAP = 0x05, REQ_SWAP_WATER = 0x06, REQ_HOOK = 0x07, REQ_HANDLE_UP = 0x08, REQ_ROPE_ACROSS = 0x09,
    REQ_ROPE_UP = 0x0A, REQ_ROPE_ACROSS_FROM_UP = 0x0B, REQ_ROPE_UP_FROM_ACROSS = 0x0C, REQ_ROPE_FALL = 0x0D, REQ_JUMP_WITH = 0x0E, REQ_PUSH = 0x0F, REQ_THROWER_STUNNED = 0x10, REQ_STOMP = 0x11, REQ_ROLL_HIT = 0x12,
    REQ_BOUNCE_OFF = 0x13, REQ_THROWN_LOST_15 = 0x14, REQ_THROWN_LOST = 0x15, REQ_UPDRAFT = 0x16, REQ_CARRIED_AWAY = 0x17, REQ_GET_IN_VEHICLE = 0x18, REQ_OTHER_IN_BARREL = 0x19, REQ_IN_BARREL = 0x1A,
    REQ_BARREL_FIRES = 0x1B, REQ_BARREL_FIRES_2 = 0x1C, REQ_LEAVE = 0x1D, REQ_MOUNT = 0x1E, REQ_DISMOUNT = 0x1F, REQ_COMPANION_LEAVES = 0x20, REQ_NO_ANIMALS = 0x21, REQ_MOUNT_BEATEN = 0x22, REQ_HIT = 0x23,
    REQ_CRASH_IN_VEHICLE = 0x24, REQ_DIE = 0x25, REQ_LOST = 0x26, REQ_BONUS_LOST = 0x27, REQ_BONUS_WON = 0x28, REQ_WALK_SCRIPT = 0x29, REQ_BOSS_BEATEN = 0x2A, REQ_NOTHING = 0x2B, REQ_FELL = 0x2C, REQ_LEFT = 0x2D
};
#define Request          W16(0x17C6)          /* 0 = none */
#define RequestObject    W16(0x17C8)          /* who filed it */
#define RequestArg(n)    W16(0x17CA + 2 * (n))          /* n = 0..5; written by the one whose request was taken */

/* ---- memory of this area (cfg/ram.d/kongs.txt) ---- */
#define Companion        W16(0x007A)          /* object of the bird that flies with the Kongs (type $244), or 0 */
#define Mount            W16(0x007C)          /* object of the animal that is ridden, or 0 */
#define MountType        W16(0x007E)          /* its type, or 0; without Mount: the Kongs have been turned into it */
enum { TYPE_ELEPHANT = 0x234, TYPE_BIRD = 0x238, TYPE_SWORDFISH = 0x23C, TYPE_SPIDER = 0x240, TYPE_COMPANION = 0x244, TYPE_SHOT = 0x248, TYPE_WEB = 0x24C };
#define TileHere         W16(0x00A0)          /* what the last look at the map found: at the place, */
#define TileBelow        W16(0x00A2)          /* ... and in the tile that gives the height (probably) */
#define SteepestSlope    W16(0x00AC)
#define DeepWater        W16(0x00F8)          /* not 0: slower (docs/objects.md) */
#define ShockTime        W16(0x00CA)          /* frames that the Kong flashes */
#define SpeedOfWater     W16(0x0517)
#define WaterY           W16(0x050F)          /* height of the water, negative = none */
#define Current          W16(0x0507)          /* speed of a current, added to the Kong's */
#define RopeLeft         W16(0x0519)          /* where a rope's tile begins and ends, relative to it */
#define RopeRight        W16(0x051B)
#define Kong1Object      W16(0x0501)         /* blocks of Kong 1 and Kong 2 */
#define Kong2Object      W16(0x0503)
#define KongInFront      W16(0x05B5)          /* 0 = Kong 1 is the active one, 1 = Kong 2 */
#define Lives            W16(0x05D5)
#define LivesShown       W8(0x18D3)           /* what the display of the lives still has to add (probably), */
#define LivesLost        W8(0x18D4)           /* ... to take away, */
#define LivesTime        W16(0x18D5)          /* ... and how long it is seen */
#define FoundLetters     W16(0x05D7)          /* bits */
#define LevelKind        W16(0x075C)          /* 2 = a bonus level */
#define LevelHook        W16(0x18B1)          /* routine that the level wants called for each Kong at the end of its turn; bank in $18B3 */
#define LevelHookArg     W16(0x18B5)
#define Carried          W16(0x186B)          /* object in the hands; the other Kong when it sits on the shoulders; 0 */
#define CarryX           W16(0x186D)          /* its place relative to the Kong's, mirrored when that looks left */
#define CarryY           W16(0x186F)
#define CarryOrder       W16(0x1871)          /* its drawing order relative to the Kong's */
#define CarriedOrder     W16(0x1873)          /* what the object had before it was picked up */
#define CarriedCollides  W16(0x1875)
#define CarryFlags       W16(0x1877)
#define SuckTarget       W16(0x1879)          /* object that the elephant draws near */
#define SuckTime         W16(0x187B)          /* frames it has stood still with Y held */
#define CameraGroundY    W16(0x187D)          /* where the Kong stood last, for the camera (probably) */
#define MountGroundY     W16(0x187F)
#define CarriedGroundY   W16(0x1881)
#define LastGroundY      W16(0x1883)
#define RiderX           W16(0x1885)          /* where the Kong that steers sits on the animal, from the table $B88783; */
#define PartnerX         W16(0x1887)          /* ... where the partner sits, relative to that Kong */
#define RiderY           W16(0x1889)
#define PartnerY         W16(0x188B)
#define MountX           W16(0x188D)          /* begins as RiderX, RiderY; the animations change it (probably) */
#define MountY           W16(0x188F)
#define SprayPower       W16(0x1891)
#define ShotTime         W16(0x1893)          /* FrameCount of the spider's last shot */
#define WebTime          W16(0x1895)
#define MountWait        W16(0x1899)          /* frames in which no animal can be mounted */
#define MountIcon        W16(0x189B)
#define StateBeforeWait  W16(0x189D)
#define TrailLastX       W16(0x1917)
#define TrailAnimation   W16(0x191B)          /* what the present step of the trail says */
#define TrailFacing      W16(0x191D)
#define GlideX           W16(0x191F)          /* glide_to(): added to the goal */
#define GlideY           W16(0x1921)
#define TrailHead        W16(0x1923)
#define TrailTail        W16(0x1925)
#define TrailFlags       W16(0x1927)          /* 0001 go on in any case, 0002 the same and two steps, 0004 turn round, 0008 stop */
#define GlideStep        W16(0x1929)          /* also a time */
#define GlideSteps       W16(0x192B)
#define GlideFromX       W16(0x192D)
#define GlideFromY       W16(0x192F)
#define SavedX           W16(0x1931)          /* places to go to: the hurt Kong's, or the active one's for the change of places */
#define SavedX2          W16(0x1933)
#define SavedY           W16(0x1935)
#define SavedY2          W16(0x1937)
#define SavedXSpeed      W16(0x1939)
#define ScriptNumber     W16(0x193B)          /* the walk scripts, c/kong_script.c */
#define ScriptPos        W16(0x193D)
#define ScriptTime       W16(0x193F)
#define ScriptGoalX      W16(0x1941)
#define ScriptFromX      W16(0x1943)
#define ScriptUntilLanded W16(0x1945)
#define GrabWait         W16(0x1955)          /* frames in which nothing is grabbed */
#define KongFlags        W16(0x1957)          /* 0001 cry of protest asked for, 0002/0004 webs, 2000 has stomped, 4000 in an updraft */
#define LeaveReason      W16(0x195B)
#define LeaveHasPlace    W16(0x195D)
#define LeaveX           W16(0x195F)
#define LeaveY           W16(0x1961)
#define CameraX          W16(0x196D)
#define CameraY          W16(0x1973)
#define KongsVehicle        W16(0x1B63)          /* the vehicle (type $220, "the ride" in c/things_ride.c) once all Kongs have got in, else 0 */
#define CollidesInBarrel W16(0x1B55)
#define PushX            W16(0x04AA)          /* speeds of the picture ahead of the Kong (probably) */
#define PushY            W16(0x04AE)
#define ActionSet        W16(0x04DE)          /* set of button actions * 2 */
#define ActionHeld       W16(0x04E0)          /* copies of the pad for the actions; they may take buttons away */
#define ActionNew        W16(0x04E2)
#define ShotsOut         W16(0x1897)          /* the spider's shots that are out */
#define Tmp22            W16(0x0022)
#define Tmp24            W16(0x0024)
#define Tmp26            W16(0x0026)
#define Tmp28            W16(0x0028)
#define Tmp2A            W16(0x002A)
#define Tmp2C            W16(0x002C)
#define Tmp2E            W16(0x002E)
#define Tmp30            W16(0x0030)
#define Tmp32            W16(0x0032)
#define Tmp3A            W16(0x003A)
#define Tmp3C            W16(0x003C)
#define Tmp3E            W16(0x003E)
#define Tmp40            W16(0x0040)
#define Tmp42            W16(0x0042)
#define Tmp44            W16(0x0044)
enum { GF_LEAVING = 0x0001, GF_NO_TRAIL = 0x0002, GF_HANGS = 0x0004, GF_ROPE = 0x0020, GF_WAIT_START = 0x0100, GF_LOST = 0x2000, GF_PARTNER = 0x4000 };      /* GameFlags */
enum { GF2_STATE_CHANGED = 0x0001, GF2_CAN_LEAVE = 0x0004 };                                              /* GameFlags2 */
enum { COLLIDES_KONG = 0x00BC, COLLIDES_PROTECTED = 0x01BC };                                              /* OBJ_COLLIDES of an active Kong */
enum { ORDER_ACTIVE = 0xE4, ORDER_OTHER = 0xD8, ORDER_MOUNT = 0xE6 /* an animal that is ridden */, ORDER_ANIMAL = 0xD0 };                 /* OBJ_ORDER */
enum { STANDS = 0x0101, ON_OBJECT = 0x1010 };                                                             /* OBJ_CONTACT_WORD: ground now and before; stands on an object now, before */
enum { WALLS = 0x0202, TOUCHES = 0x0303 };

/* What routines take in registers. All callers load them with an object's address; anything else cannot happen in the game, only in an invented call. */
static inline bool has_block(u16 a) { return a == DUMMY_OBJECT || is_object(a); }
static inline u16 companion(void)    { ASSUME(is_object(Companion)); return Companion; }       /* only where Companion is not 0 */
static inline void x_is_object(void) { ASSUME(has_block(cpu.x)); }
static inline void y_is_object(void) { ASSUME(has_block(cpu.y)); }
static inline void x_is_this(void)   { ASSUME(cpu.x == CurObject && is_object(CurObject)); }
static inline void y_is_this(void)   { ASSUME(cpu.y == CurObject && is_object(CurObject)); }        /* also the entry of an object's routine: the loop and the Kongs' dispatcher ($B89F2C) load Y with it */
static inline void flags_are_of_a(void) { ASSUME(cpu.n == cpu.a >> 15 && cpu.z == (cpu.a == 0)); }        /* the routine begins with a branch on what the caller has just loaded */

/* 0, 4, 8, 12: which animal is ridden; also the index into tables with two words for each. Only called when there is one. */
static inline bool mount_known(void) { u16 i = MountType - 0x0234; return MountType == 0 || (i <= 12 && i % 4 == 0); }
static inline u16 mount_index(void) { u16 i = MountType - TYPE_ELEPHANT; ASSUME(i <= TYPE_SPIDER - TYPE_ELEPHANT && i % 4 == 0); return i; }

/* who gives the box of a handle: only these two are ever filed ($BBDD1D, $BEC153) */
static inline u32 handle_box_routine(u16 code, u16 bank)
{
    ASSUME((code == 0xC161 && (bank & 0xFF) == 0xBE) || (code == 0xDD25 && (bank & 0xFF) == 0xBB));
    return (u32)(bank & 0xFF) << 16 | code;
}
/* the map's routine that says where the ground is (docs/world.md), set when a level is loaded ($B7F28D): one of the table $B7B01B (21 layouts, its first record
 * follows it at $B7B06F), or one of two others */
static inline bool ground_routine_known(void)
{
    u16 r = W16(0x1963), map = W16(0x1965);     /* $1965: the map's own, written together with $1963 */
    if (r != map && r != 0xC840 && r != 0xC76D) return false;
    for (int i = 0; i < 21; i++) if (rom16(0xB7B01D + 4 * i) == map) return true;
    return false;
}

/* what set_layout ($B7F28D, area world) leaves behind once the map is unpacked: the map at $7F0000 and the terrain of one of the 21 layouts. The two rooms ($C8AC, $C8D2) never read
 * the map (only $B7CF6C-$B7CFA2 does); there these bytes serve something else, as in level 35. */
static inline bool map_loaded(void)
{
    if (W16(0x1965) == 0xC8AC || W16(0x1965) == 0xC8D2) return true;
    if (W16(0x008C) != 0 || W8(0x008E) != 0x7F) return false;
    for (int i = 0; i < 21; i++) {
        u32 terrain = rom24(rom24(0xB70000 | rom16(0xB7B01B + 4 * i)) + 3);
        if ((u16)terrain == W16(0x0090) && ((terrain >> 16) | 0x80) == W8(0x0092)) return true;
    }
    return false;
}

bool animation_known(void);         /* c/kong.c: the object's animation goes on at a place where a script has a command */
static inline u16 asr(u16 v, int n) { return (s16)v >> n; }
static inline bool looks_left(u16 o) { return OBJ_ATTR(o) & ATTR_FLIP_X; }
static inline u16 mirrored(u16 o, u16 v) { return looks_left(o) ? -v : v; }
static inline void face(u16 o, u16 bit) { OBJ_ATTR(o) = (OBJ_ATTR(o) & ~ATTR_FLIP_X) | (bit & ATTR_FLIP_X); }      /* only bit $4000 of `bit` counts */
static inline void set_state(u16 o, u16 state) { OBJ_STATE(o) = state; }

/* ---- c/kong.c: what all parts share ---- */
void select_active_kong(void);                /* $B89C4C: CurObject, AnimKong, Constants */
void select_other_kong(void);                 /* $B89C3C */
void select_kong(u16 kong);                   /* $B89C37 */
void set_active_kong(u16 who);                /* $B89C62: 0 or 1 */
void swap_active_kong(void);                  /* $B89C5C */
void set_order(u16 object, u16 order);        /* $B8829F: bit 6 stays */
bool request(u16 number);                     /* $B882B6: true = taken */
u16  flags_of_active(void);                   /* $B8A371 */
bool active_has_flag(u16 flags);              /* $B8E24E */
bool other_object_has_flag(u16 flags);         /* $B8E22A */
u16  constant_of(u16 object, u16 offset);     /* $B89C2C */
void let_go_of_carried(void);                 /* $B89C01 */
void slow_to_quarter(u16 object);             /* $B88643 */
u16  rider_column(void);                      /* the swordfish with a rider has other numbers */
void gravity_rising(void);                    /* $B8E15A */
void gravity_falling(void);                   /* $B8E179 */
void normal_fall_max(void);                   /* $B8E198 */
void sinking_fall_max(void);                  /* $B8E1BE */
void put_down_gravity(void);                  /* $B8E1E4 */
void put_down_fall_max(void);                 /* $B8E1EF */
void kong_gravity(void);                      /* $B8A035 */
void approach_goal(void);                     /* $B8A04C */
void move_x_freely(void);                     /* $B8E0CA */
void move_y_freely(void);                     /* $B8E0E4 */
u16  move_freely(void);                       /* $B8E1FB; result: what the original leaves in A */
void move_with_current(void);                 /* $B8A0F7 */
void keep_in_picture(void);                   /* $B8E0FE */
u16  check_ground_below(void);                /* $B8C4F8; result: X */
bool check_deadly_ground(void);               /* $B8C56B: true = it hurts */
void protect(void);                           /* $B8C5A0 */
void protect_for(u16 frames);                 /* $B8C5C7 */
void blink(void);                             /* $B8C5D9 */
void show_kong(void);                         /* $B8C607 */
void normal_look(void);                       /* $B8F285 */
enum WaterZone { WATER_NONE = 0, WATER_SURFACE = 1, WATER_UNDER = 2 };
u16  water_zone(void);                        /* $B8C73A */
bool enter_water(void);                       /* $B8C687 */
void start_swimming(void);                    /* $B8C6BF */
void send_partner_back(void);                 /* $B898AB */
void face_goal(void);                         /* $B8E0AE */
void gravity_when_falling(void);              /* $B8E0BF */
void copy_layer(u16 from, u16 to);            /* $B8EC88 */
void end_camera_lock(void);                   /* $B8E2DD */
void new_trail(u16 steps, u16 animation, u16 facing, u16 up);        /* $B8F02A */
void step_on_trail(void);                     /* $B8F0E0 */
void show_trail_step(void);                   /* $B8F1A2 */
void carry_partner(void);                     /* $B8EFE7 */
void set_roll_goal(void);                     /* $B8E2B4 */
u16  start_bob(u16 kind, u16 y);              /* $B8E587 */
void bob(bool second);                        /* $B8E5B3 */
void absent(u16 kong);                        /* $B89F20 */
void leave_level(void);                       /* $B8837A */
u16  map_height(u16 who, u16 x, u16 y);       /* $B8C94F: as the map gives it; who = X, the object that asks */
u16  height_at(u16 who, u16 x, u16 y);        /* $B8C926: Y of the ground, NO_GROUND_Y = none */
enum { NO_GROUND_Y = 0x7F00 };
bool partner_there(void);
void partner_follows(u16 steps, u16 animation);       /* the other Kong goes back to its place behind the active one, in so many steps */

/* ---- c/kong_buttons.c, c/kong_grab.c ---- */
bool read_buttons(u16 set);                   /* $B8CC29: runs the actions of the set; true: one has changed the state; A for body_box() is in cpu.a */
void grab_handles(void);                      /* $B8C75A */
void fall_off(void);                          /* $B8CBCB: in the air, without a jump */
void check_edge(void);                        /* $B8CBB2: falls when there is no ground */
void rope_at_hands(void);                     /* $B8C959 */
bool upright_rope_here(void);                 /* $B8CA0D: true = the rope goes on */
bool handle_in_reach(void);                   /* $B8CB19 */
void walk_left(void);                         /* $B8D3C2 */
void walk_right(void);                        /* $B8D448 */
bool strike_from_flight(void);                /* $B8ADF5 */
void rocket_left(void);                       /* $B8DE36 */
void rocket_right(void);                      /* $B8DE55 */
void rocket_main(void);                       /* $B8DE74 */

/* ---- c/kong_states.c: the parts of a turn ---- */
void end_turn(void);                          /* $B8A075 */
void end_turn_short(void);                    /* $B8A09B */
void box_as_is(void);                         /* $B89FC6 */
void show_and_box(void);
void finish_move(void);                       /* $B89FBC */
void move_on_ground(void);                    /* $B89FB4 */
void move_to_goal(void);                      /* $B89FB1 */
void fall_and_move(void);                     /* $B89FAE */
void roll_gravity(void);                      /* $B8A3F2 */
void stay(void);                              /* $B89FCB */
void fall_without_box(void);                  /* $B89FED */
void leave_falling(void);                     /* $B8A011 */
void swim_move(void);                         /* $B89F76 */
void leave_at_once(void);                     /* $B88368 */

/* ---- c/kong_requests.c ---- */
void mount_animal(void);                      /* $B88557 */
void exchange_with_mount(void);               /* $B88721 */
void turn_into_animal(u16 which);             /* $B88CBD */

void leave_through(void);                     /* $B88417 */
void leave_after_glide(void);                 /* $B883E9 */
void leave_swim_or_walk(void);                /* $B8845C */
void apply_stomp_speed(void);                 /* $B89071 */
void after_boss(void);                        /* $B89BC3 */
void hide_kong_and_mount(void);               /* $B88A0A */
void hang_with_camera(void);                  /* on a hook or handle: the camera and GF_ROPE */

/* ---- c/kong_team.c ---- */
void send_catch_up(void);                     /* $B8B946 */
bool glide(u16 object, u16 to);               /* $B8BA01: true = there */

/* ---- c/kong_things.c ---- */
void make_thing(u16 type);                    /* $B8EF45: -> NewObject */
void free_flight(void);                       /* $B8E3A3 */
enum { PLACE_FREE_FLIGHT = 0x0200 };          /* PlaceFlags: state 00 is on */
#define PlaceFlags       W16(0x059B)          /* 0180: the Kongs are at a place that place_marker() and its kin show (probably) */
void place_mount(u16 mount);                  /* $B8E78F */
void show_mount_icon(void);                   /* $B8ED11 */

/* ---- c/kong_script.c ---- */
void start_script(u16 number);                /* $B8F39B */
void run_script(void);                        /* $B8F35B */

#include "kong_calls.h"
#endif
