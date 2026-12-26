/* c/things*.c: bosses, the sideshow, things of the map, the shops and the end ($B58000-$B5FC78, $B2B000-$B2FBFF, $ACB000-$ACB29D). docs/things.md
 * Here: routines of other areas that these files call, and the small helpers they share (c/things_lib.c). */
#ifndef THINGS_H
#define THINGS_H
#include "object.h"
#include "engine.h"
#include "kernel.h"

/* ---- tables of the own banks. A pointer into them is 16 bits wide and read with the bank of the running code ---- */
static inline u16 b5w(u16 a) { return mem16(0xB50000 | a); }
static inline u8  b5b(u16 a) { return mem8(0xB50000 | a); }
/* `lda $000n,y`: word or byte n of a record of bank $B5. The operand's high byte, 0, was the last on the bus: that is what is read where nothing answers (only
 * records of invented numbers lie there) */
static inline u16 rec16(u16 record, u16 n) { return word_after(0x00, 0xB50000 + (u32)record + n); }
static inline u8  rec8(u16 record, u16 n)  { snes.open_bus = 0x00; return mem8(0xB50000 + (u32)record + n); }
static inline u16 b2w(u16 a) { return mem16(0xB20000 | a); }
static inline u8  b2b(u16 a) { return mem8(0xB20000 | a); }

enum { NO_OBJECT = OBJECTS_FIRST - OBJECT_SIZE };      /* what NewObject is when all blocks are in use: the original writes there, too */
/* an object whose address a variable or a field holds: set from an address like this, still 0, or NO_OBJECT after a spawn that failed */
static inline u16 held(u16 a) { ASSUME(a == 0 || a == NO_OBJECT || is_object(a)); return a; }
/* the loop enters every routine of a type with Y = the object being run; the states find it there or at $70 */
static inline void enter_state(void) { ASSUME(is_object(CurObject) && cpu.y == CurObject); }
/* states that others run on into: they take the object from $70 and do not look at Y */
static inline void enter_state_70(void) { ASSUME(is_object(CurObject)); }
/* X = state * 2 at the entry of a type: always even */
static inline u16 state_index(void) { ASSUME(!(cpu.x & 1)); return cpu.x / 2; }
/* $1864-$1866: the routine that compares two boxes: always one of these two ($BCE310, $BCE332, $BCE41E) */
static inline void boxes_ready(void) { ASSUME((W16(0x1864) == 0xE58E || W16(0x1864) == 0xE59E) && W8(0x1866) == 0xBC); }

static inline u16 negate(u16 v) { return -v; }
static inline u16 distance(u16 a, u16 b) { u16 d = a - b; return (s16)d < 0 ? -d : d; }
static inline u16 half(u16 v) { return (u16)((s16)v >> 1); }       /* cmp #$8000; ror */
static inline u16 swap_bytes(u16 v) { return v << 8 | v >> 8; }
static inline bool minus(u16 v) { return v >> 15; }
/* bits of `mask` from `from`, all others stay */
static inline u16 merge(u16 old, u16 from, u16 mask) { return (old & ~mask) | (from & mask); }

/* ---- the console's multiplier and divider: the writes are part of what the program does ---- */
static inline u16 hw_multiply(u8 a, u8 b) { reg8(0x4202, a); reg8(0x4203, b); return a * b; }
static inline u16 hw_multiply_halves(u16 v) { reg16(0x4202, v); return (v & 0xFF) * (v >> 8); }     /* sta WRMPYA with 16 bits */
static inline u16 hw_divide(u16 a, u8 b, u16 *rest)
{
    reg16(0x4204, a); reg8(0x4206, b);
    if (rest) *rest = b ? a % b : a;
    return b ? a / b : 0xFFFF;
}

/* ---- the engine's spawn scripts (bank $FF): not in C yet. The new object is NewObject; false = there was no room ---- */
/* the spawn puts the new block into the list of all blocks by its OBJ_ORDER (engine.c). Only blocks stand there; an invented address would be read as one */
static inline void order_list_ready(void) { for (u16 at = ORDER_LIST; at < ORDER_LIST + 2 * (OBJECT_COUNT + 1); at += 2) ASSUME(W16(at) < 0x1F00 && (W16(at) == 0 || W16(at) >= OBJECTS_FIRST - OBJECT_SIZE)); }
static inline bool spawn(u16 number)            { order_list_ready(); cpu.y = number; original(0xBB8585, RTL); return !cpu.c; }
static inline bool spawn_two_slots(u16 number)  { order_list_ready(); cpu.y = number; original(0xBB8588, RTL); return !cpu.c; }
static inline bool spawn_slots(u16 slots, u16 number) { order_list_ready(); cpu.a = slots; cpu.y = number; original(0xBB85F7, RTL); return !cpu.c; }
static inline bool spawn_hidden(u16 number)     { order_list_ready(); cpu.y = number; original(0xBB85B5, RTL); return !cpu.c; }     /* no place in VRAM, not drawn */
static inline bool spawn_no_slot(u16 number)    { order_list_ready(); cpu.y = number; original(0xBB85B8, RTL); return !cpu.c; }     /* its pictures are in VRAM already */
static inline bool spawn_by_kind(u16 kind)      { order_list_ready(); cpu.y = kind; original(0xBB860C, RTL); return !cpu.c; }
static inline void give_palette(u16 object, u16 palette) { cpu.x = object; cpu.a = palette; original(0xBB85A0, RTL); }
static inline u16  take_palette(u16 palette)    { cpu.a = palette; original(0xBB859A, RTL); return cpu.a; }      /* its bits for OBJ_ATTR */
static inline void remove_other(u16 object)     { cpu.x = object; original(0xBB85E8, RTL); }                     /* CurObject stays */
static inline bool remove_if_away(void)         { original(0xBBAB52, RTL); return cpu.c; }
/* ---- animations and movement ---- */
void leave_by_reason(void);                     /* world's, $BBA211: the level is left as LeaveReason says; does not come back: nothing may follow it */
bool leave_when_dark(void);                     /* $B5F0FB, the same rule: the last thing a state does; true: left */
#define LeaveReason    W16(0x195B)
#include "engine_anim.h"
#include "engine_programs.h"
enum { ANIMATIONS = 0x36D };                          /* the list $F90100, 4 bytes each, up to the first script */
static inline u16 known_animation(u16 number)         { ASSUME(number < ANIMATIONS); return number; }
#define set_animation(number)        set_animation(known_animation(number))
#define set_animation_of_new(number) set_animation_of_new(known_animation(number))
/* for invented values: the object is in one of the scripts from `first` up to where `behind` begins (they lie one behind the other). Any other place is no script and runs anything */
static inline void in_scripts(u16 o, u16 first, u16 behind)
{
    ASSUME(OBJ_ANIM_SCRIPT(o) >= rom16(0xF90100 + 4 * first) && OBJ_ANIM_SCRIPT(o) < rom16(0xF90100 + 4 * behind));
}
enum { MOVEMENTS = 83 };                              /* the list at $B9E042 up to $B9E0E8 */
/* true: the program is through, probably. Some programs ($0B; they read tables of bank $B9) leave DBR at $B9: an object that reads its own tables afterwards cannot use them */
static inline bool run_movement(void)
{
    ASSUME((OBJ_MOVEMENT(this_object()) & 0xFF) < MOVEMENTS);
    u8 db = cpu.db;
    move_by_program();
    ASSUME(cpu.db == db);
    return cpu.c;
}
/* for callers that need neither its result nor DBR afterwards: also the programs that leave DBR at $B9 (on the map) */
static inline void just_move(void)                    { ASSUME((OBJ_MOVEMENT(this_object()) & 0xFF) < MOVEMENTS); move_by_program(); }
static inline bool run_movement_by(u16 program)               { move_by(program); return cpu.c; }
/* ---- sound ---- */
static inline void play_sound(u16 sound)        { cpu.a = sound; original(0xB28012, RTL); }        /* high byte: channel (probably) */
static inline void play_sound_now(u16 sound)    { cpu.a = sound; original(0xB28027, RTL); }
static inline void hold_sound(u16 sound)        { cpu.a = sound; original(0xB28024, RTL); }        /* goes on while it is asked for in every frame */
static inline void play_music(u16 number)       { cpu.a = number; original(0xB2800F, RTL); }       /* probably */
static inline void play_level_sound(u16 number) { cpu.a = number; original(0xBFF006, RTL); }       /* one that differs with the kind of level */
/* ---- contact ---- */
static inline void load_own_hit_box(void)               /* from the picture: an offset into a table with 5 bytes for each */
{
    u16 frame = OBJ_FRAME(this_object());
    ASSUME(frame % 5 == 0 || (frame & 0x8000));
    original(0xBCE425, RTL);
}
static inline void load_hit_box(u16 number)     { cpu.a = number; original(0xBCE43C, RTL); }       /* probably: a box from a list */
static inline bool touches(u16 other)           { boxes_ready(); cpu.y = other; original(0xBEC003, RTL); return cpu.c; }        /* -> OtherObject */
static inline bool struck_by(u16 mask)          { return was_struck(mask) != NOT_STRUCK; }
/* the box loaded last against the Kongs: false = no contact; *result 2 = the Kong is hurt (probably) */
static inline bool kong_contact(u16 beaten_by, u16 *result) { boxes_ready(); cpu.a = beaten_by; original(0xBEC009, RTL); if (result) *result = cpu.a; return cpu.c; }
static inline bool kong_contact3(u16 a, u16 x, u16 y, u16 *result) { boxes_ready(); cpu.a = a; cpu.x = x; cpu.y = y; original(0xBEC024, RTL); if (result) *result = cpu.a; return cpu.c; }
/* asks the Kong to do something (17C6 = number, 17C8 = the asker). False: more important things go on. Its details go to 17CA... */
static inline bool ask_kong(u16 number)         { cpu.a = number; original(0xB88069, RTL); return !cpu.c; }
#define AskKongBy        W16(0x17C8)
#define AskKongValue0    W16(0x17CA)
#define AskKongValue1    W16(0x17CC)
#define AskKongValue2    W16(0x17CE)

static inline void set_animation_of(u16 object, u16 number) { NewObject = object; set_animation_of_new(number); }     /* the way the original does it */
/* area enemies ($B6): is the object's place inside this box? */
static inline bool is_in_tmp_box(u16 object) { cpu.a = 0x1A; cpu.y = object; original(0xB68012, RTL); return cpu.c; }      /* Tmp1A left, 1C right, 1E top, 20 bottom */
static inline bool is_inside(u16 object, u16 left, u16 right, u16 top, u16 bottom)
{
    Tmp1A = left; Tmp1C = right; Tmp1E = top; Tmp20 = bottom;
    return is_in_tmp_box(object);
}
static inline bool gone_when_away(void)        { original(0xBBAB46, RTL); return cpu.c; }        /* true: it was too far away and has been removed */
static inline void struck_and_falls(u16 state, u16 animation)          /* the end of a thing that was hit: OBJ */
{
    OBJ_STATE(this_object()) = state;
    cpu.a = animation; original(0xB6801E, RTL);
    original(0xB68021, RTL);
    original(0xB68024, OBJ);
}
static inline void limit_x_speed(u16 most)      { cpu.x = CurObject; cpu.a = most; original(0xB6802D, RTL); }
static inline void limit_y_speed(u16 most)      { cpu.x = CurObject; cpu.a = most; original(0xB68030, RTL); }
static inline bool is_out_of_sight(void)        { cpu.x = CurObject; original(0xB68051, RTL); return cpu.c; }   /* of the picture, 16 pixels around it */
static inline void remove_object_y(u16 object)  { cpu.y = object; original(0xB6800C, RTL); }
static inline void burst(void)                  { original(0xBEC030, RTL); }                       /* pieces fly (probably) */
/* ---- memory of the level and of the map ---- */
#define Constants       W16(0x006A)           /* the numbers of the object's kind, bank $FF */
#define ActiveKongData  W16(0x04FB)
#define Kong1Object     W16(0x0501)
#define Kong2Object     W16(0x0503)
#define LevelKind       W16(0x075C)
#define FreezeFlags     W16(0x194B)
#define KongsVehicle       W16(0x1B63)              /* the vehicle (type $220) once all Kongs have got in, else 0 */
#define Platform1       W16(0x00CC)
#define Platform2       W16(0x00CE)
#define TileHere        W16(0x00A0)
#define Entrance        W16(0x05B7)
#define CameraX  W16(0x196D)                  /* left and upper edge of what is seen */
#define CameraY  W16(0x1973)

/* the ends that most routines share: the original jumps there */
static inline void animate_and_end(void)        { animate(); }                 /* $B5F164 */
static inline void remove_and_end(void)         { remove_object(); }           /* $B5F16B */

/* ---- c/things_lib.c: helpers in $B5F0C0-$B5F350 ---- */
u16  random_step(bool carry);                          /* $B5F2F6 */
u16  random_below(u16 n, bool carry);                  /* $B5F2B9: 0..n-1. The caller's carry flag gets into the number: see there */
u16  sign_extend(u16 v);                               /* $B5F1B2: the low byte with its sign */
bool compare_places(u16 a, u16 b);                     /* $B5F1BF: Tmp1A, Tmp1C = distances, Tmp1E = bit 0 a left of b, bit 1 a above b; true = a is not above */
u16  tmp_times(u8 factor);                             /* $B5F1E4: Tmp1A * factor / 256 */
u16  direction_to(u16 object);                         /* $B5F1F8: 0..7 from the object to the place Tmp1E, Tmp20 */
void put_priority(u16 object, u16 priority);           /* $B5A150 */
void turn_x(u16 object);                               /* $B5F30C */
void turn_y(u16 object);                               /* $B5F314 */
void clear_boss_flags(void);                           /* $B5F0F0 */
void spawn_level_prize(u16 number);                    /* $B5F11F */
void spawn_level_prize_slot(u16 number);               /* $B5F13A */
void ask_kong_23(void);                                /* $B5F0E0 */
bool move_hidden_place(void);                          /* $B5F183 */
void fall_and_end(void);                               /* $B5F172 */
void fall_out_and_end(void);                           /* $B680C9, area enemies: falls until it is gone (probably) */

/* ---- c/things_machine.c: also used by the boss of level $23 ---- */
bool boss_swings(void);                                   /* one step of the swing up or down begun by boss_begin_swing(); true = done */
bool boss_begin_swing(u16 record);                          /* $B5C5AC: numbers in bank $B5 or at $1C15 */
void push_boss(u16 force, u16 limit);                  /* it bobs */
void boss_push_after_up(void);                              /* $B5C0E9 */
void boss_bobs(void);                                        /* $B5C535 */
u16  spawn_counter(u16 kind);                          /* $B5C08D: a hidden object that is gone when something is over (probably) */
u16  boss_from_kong(void);                                  /* $B5C4C2: X - Kong's X */
void sideshow_score(bool second);                      /* $B5824C, $B582D2, $B582DD, things_sideshow.c: a target was hit */
u16  sideshow_part(u16 value);                         /* $B584F9, things_sideshow.c: * $1B6F / 256 */
void spawn_thrower(void);                              /* $B59F28, things_snowman.c */
void snowman_run_in(void);                             /* $B5A2CC */
void show_pupils(u16 visible);                         /* $B5ADB0, things_sea.c */
#define SWING_WAY(o)     OBJ_60(o)                     /* +-1: down or up; the next boss_begin_swing() goes the other way */
#define BobAt            W16(0x1B95)                   /* place * 256, force, limit */
#define BobForce         W16(0x1B97)
#define BobLimit         W16(0x1B99)
#define Bob              W16(0x1B9B)                   /* pixels; the object's Y contains it */

#define BossObject       W16(0x1B6B)                   /* every boss keeps its own object here */
#define HitsLeft         W16(0x1B75)                   /* what is left of the boss: counts down with every hit, chooses what it does */
#define BossPictureX     W16(0x1B77)                   /* the boss is drawn as a background: where it lies in the picture */
#define BossPictureY     W16(0x1B79)
#define BossFlags        W16(0x1C33)                   /* 0010 it cannot be hurt now or its helper is out (by boss); others: own use */
enum { LEVEL_WON = 2 };                                /* in LevelState */
#define LevelState(level) W16(0x0632 + (level))
/* the level's map lies in bank $7F ($B3D8E5, $B3D917 set $8C-$8E when the level is loaded);
 * the ground routines jump through $1963 and $1965; set when the level is loaded, one of ten entries in bank $B7 (c/world_ground.c) */
static inline bool is_ground_routine(u16 a)
{
    return a == 0xC76D || a == 0xC81B || a == 0xC840 || a == 0xC8AC || a == 0xC8D2 || a == 0xC942 || a == 0xCB2B || a == 0xCC25 || a == 0xCD1F || a == 0xCE43;
}
static inline void ground_is_ready(void) { ASSUME(W8(0x8E) == 0x7F && (W16(0x8C) == 0 || W16(0x8C) == 0x1000) && is_ground_routine(W16(0x1963)) && (is_ground_routine(W16(0x1965)) || W16(0x1965) == 0)); }
#endif
