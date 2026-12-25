/* c/items*.c: what is collected, the things of the bonus rooms and other small things of a level ($BBC800-$BBDFFF, $BEC873-$BEE9FF), the routines that
 * animation scripts call ($B9A641-$B9BFFF) and the sounds that differ with the kind of level ($BFF000-$BFF09D). docs/items.md
 * Here: routines of other areas that these files call, and the helpers they share. */
#ifndef ITEMS_H
#define ITEMS_H
#include "object.h"
#include "kernel.h"
#include "engine.h"
#include "engine_anim.h"
#include "engine_away.h"
#include "engine_boxes.h"
#include "engine_contact.h"
#include "engine_spawn.h"
#include "engine_programs.h"
#include "world.h"

/* ---- memory of others that the items read and write (names as in cfg/ram.d) ---- */
#define OtherKongData    W16(0x04FF)
#define KongInFront      W16(0x05B5)          /* 0 = Kong 1 is the active one, 1 = Kong 2 */
#define Mount            W16(0x007C)          /* object of the animal that is ridden, or 0 */
#define FoundLetters     W16(0x05D7)          /* bits 0-3: the four letters; bit 4: the balloon of type $29C's state 1 */
#define Bananas          W16(0x05D3)          /* decimal */
#define ModeFlags        W16(0x053B)
#define RaceState        W16(0x0533)
#define LivesTime        W16(0x18D5)          /* frames the display of the lives is still seen */
#define LeaveReason      W16(0x195B)
#define LeaveX           W16(0x195F)
#define LeaveY           W16(0x1961)
#define RequestArg(n)    W16(0x17CA + 2 * (n))
#define EnemiesToBeat    W16(0x051D)
#define SceneTime        W16(0x15E2)
#define SceneStart       W16(0x15E8)
#define CameraMaxY       W16(0x04BE)
#define SinkingMaxY      W16(0x189F)
#define CounterShown     W16(0x18CB)
#define CounterGoal      W16(0x18CD)
#define CounterTime      W16(0x18CF)
#define LettersObject    W16(0x18DD)          /* the letter that owns the row of letters at the top */
#define CounterObject    W16(0x18DF)          /* the collected thing whose number is shown at the top: +5C place, +5E its two digits */
#define PairObject       W16(0x18E1)
#define BananaWorthLess1 W16(0x18EF)          /* decimal */
#define LevelRecord(l)   W16((u16)(0x0632 + (l)))    /* what has been done in a level, a byte for each; the original works on words */
#define TimeLow          W16(0x0535)
#define TimeHigh         W16(0x0536)          /* the two upper bytes of the level's clock */
#define LevelFeatures    W16(0x0775)          /* = LevelFlags */

#define SUBSTATE(o)      W8((o) + 0x39)       /* the upper byte of OBJ_STATE: a step inside a state */
#define SUBSTATE_WORD(o) W16((o) + 0x39)      /* the original counts it as a word */
#define BananaAttr       W16(0x18F7)          /* tiles and palette of the bananas' pictures, as in OBJ_ATTR (probably) */

static inline bool minus(u16 v) { return v >> 15; }
static inline u16 negate(u16 v) { return -v; }

/* the loop enters every routine of a type with Y = the object being run and X = its state * 2 */
static inline u16 entered_object(void) { ASSUME(is_object(CurObject) && cpu.y == CurObject); return CurObject; }
static inline u16 entered_state(void)  { ASSUME(!(cpu.x & 1)); return cpu.x / 2; }
/* an object that a field or a variable names: set from a block's address */
static inline u16 named_object(u16 a) { ASSUME(is_object(a)); return a; }

/* ---- decimal mode: adc and sbc of the 65816 with the D flag, 16 bits, also for digits above 9 ---- */
static inline u16 decimal_add(u16 a, u16 b, bool *carry)
{
    u32 r = (a & 0x000F) + (b & 0x000F) + *carry;
    if (r > 0x0009) r += 0x0006;
    r = (a & 0x00F0) + (b & 0x00F0) + (r > 0x000F ? 0x0010 : 0) + (r & 0x000F);
    if (r > 0x009F) r += 0x0060;
    r = (a & 0x0F00) + (b & 0x0F00) + (r > 0x00FF ? 0x0100 : 0) + (r & 0x00FF);
    if (r > 0x09FF) r += 0x0600;
    r = (a & 0xF000) + (b & 0xF000) + (r > 0x0FFF ? 0x1000 : 0) + (r & 0x0FFF);
    if (r > 0x9FFF) r += 0x6000;
    *carry = r > 0xFFFF;
    return r;
}
static inline u16 decimal_sub(u16 a, u16 b, bool *carry)
{
    s32 r;
    b = ~b;
    r = (a & 0x000F) + (b & 0x000F) + *carry;
    if (r <= 0x000F) r -= 0x0006;
    r = (a & 0x00F0) + (b & 0x00F0) + (r > 0x000F ? 0x0010 : 0) + (r & 0x000F);
    if (r <= 0x00FF) r -= 0x0060;
    r = (a & 0x0F00) + (b & 0x0F00) + (r > 0x00FF ? 0x0100 : 0) + (r & 0x00FF);
    if (r <= 0x0FFF) r -= 0x0600;
    r = (a & 0xF000) + (b & 0xF000) + (r > 0x0FFF ? 0x1000 : 0) + (r & 0x0FFF);
    if (r <= 0xFFFF) r -= 0x6000;
    *carry = r > 0xFFFF;
    return r;
}

/* ---- other areas, still the original's ---- */
static inline void play_sound(u16 sound)         { cpu.a = sound; original(0xB28012, RTL); }       /* with the sounds of this frame; high byte: channel */
static inline void play_sound_at_once(u16 sound) { cpu.a = sound; original(0xB28018, RTL); }
static inline void hold_sound(u16 sound)         { cpu.a = sound; original(0xB28024, RTL); }       /* goes on while it is asked for in every frame */
static inline void play_tune(u16 number)         { cpu.a = number; original(0xB2800F, RTL); }
static inline bool ask_kong(u16 number)          { cpu.a = number; original(0xB88069, RTL); return !cpu.c; }      /* a request to the Kongs; false: not taken */
static inline void add_lives_shown(u16 n)        { cpu.a = n; original(0xB88084, RTL); }
static inline void take_from_lives_shown(u16 n)  { cpu.a = n; original(0xB88087, RTL); }
static inline void leave_the_level(void)         { original(0xB8807E, RTL); }
static inline void free_picture_of(u16 object)   { cpu.x = object; original(0xBB85EB, RTL); }
/* the box of the object's picture; what the routine leaves in A and Y goes into the next call as it stands (kong_takes keeps A in $3E, strike sends Y as the message) */
/* With a picture that is none (invented) the shape may lie in the stack page: the box is then made of return addresses, which the C does
 * not have. (The engine's C says the same in shape16(); the original is called here because A and Y are wanted as it leaves them.) */
static inline void load_own_hit_box(void)
{
    u16 frame = OBJ_FRAME(CurObject), shape = 0x0200;
    if (frame != 0 && !(frame & 0x8000)) shape = mem16((0xBC8003 + (u32)frame) & 0xFFFFFF);
    else if (frame & 0x8000) shape = mem16(0x7F0003 + (u16)((frame & 0x7FFF) + mem16(0x7FFFFE)));
    ASSUME(shape >= 0x0200 || shape < 0x00F9);
    original(0xBCE425, RTL);
}
static inline bool kong_takes_it(void)           { return kong_takes(cpu.a); }
/* flags of a Kong's state: 4 bytes for each at $B8A193 (area kongs); $0080 = it can take things while it follows */
static inline u16 kong_state_flags(u16 kong)     { return rom16(0xB8A193 + (u16)(OBJ_STATE(kong) * 4)); }

/* ---- c/items_collect.c ---- */
void fly_to_screen_point(u16 object, u16 point);      /* $BBD650 ($BBC806; $BBD64E for the object being run) */
bool approach_screen_point(void);                     /* $BBD68C ($BBC809): true = there */
void collect(u16 what);                               /* $BBD42A ($BBC800) */
/* ---- c/items_sound.c ---- */
u16  level_sound(u16 number);                         /* $BFF00C ($BFF000) */
void play_level_sound(u16 number);                    /* $BFF053 ($BFF006) */
void hold_level_sound(u16 number);                    /* $BFF078 ($BFF009) */
#endif
