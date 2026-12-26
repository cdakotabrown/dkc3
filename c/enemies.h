/* c/enemies*.c: enemies and what belongs to them ($B68000-$B6FFFF, 125 types of object). docs/enemies.md
 * Here: routines of other areas that these files call, as long as they are not published, and what the files share (c/enemies_shared.c). */
#ifndef ENEMIES_H
#define ENEMIES_H
#include "game.h"
#include "object.h"
#include "engine.h"
#include "engine_spawn.h"
#include "engine_away.h"
#include "engine_boxes.h"
#include "engine_contact.h"
#include "engine_ground.h"
#include "engine_programs.h"
#include "engine_anim.h"

/* Every type's routine: the loop enters it with Y = the object ($70) and X = A = its state * 2, and it ends with jml [$04F5]. In C: name(object, state). */
static inline u16 entered_object(void)                                  /* the loop at $BBB8CE does it for each */
{
    ASSUME(is_object(CurObject) && cpu.y == CurObject);
    return CurObject;
}
static inline u16 entered_state(void)  { ASSUME(cpu.x % 2 == 0); return cpu.x / 2; }                                 /* it doubles the state */
static inline u16 current_in_x(void)  { ASSUME(cpu.x == CurObject && is_object(CurObject)); return CurObject; }
#define NO_SUCH_STATE  ASSUME(!"a state that the table does not have")      /* only the type itself, its spawn script and its animation set the state */
/* an object that a field or a variable remembers */
static inline u16 known_object_at(u16 a, const char *file, int line) { if (!is_object(a)) native_assume("is_object(a)", file, line); return a; }
#define known_object(a) known_object_at((a), __FILE__, __LINE__)         /* the message names the place that uses it */

enum { THIS_BANK = 0xB6 };           /* for defer_call */

/* bank BB or another one goes on with this object's routine as with one of its own */
static inline void go_on_as(u32 routine, u16 o, u16 state) { cpu.a = cpu.x = state * 2; cpu.y = o; original(routine, OBJ); }

/* ---- memory (cfg/ram.d/enemies.txt) ---- */
#define KongRequest     W16(0x17C6)      /* what is asked of the Kong in this frame: c/kong.h */
#define EnemiesToBeat   W16(0x051D)      /* counted down for each enemy that is beaten; read by $BBD735 (probably: the task of a bonus stage) */
#define AimX            W16(0x1C15)      /* scratch of this bank */
#define AimY            W16(0x1C17)
#define CameraX         W16(0x196D)
#define CameraY         W16(0x1973)
#define NoContactEffect W16(0x1860)      /* not 0: the next contact makes no star; the search clears it (probably) */
#define KeepPlace       W16(0x1862)      /* not 0: a beaten enemy comes back when the level is entered again (probably) */
#define ContactKind     W16(0x185A)      /* what the last contact was: 4 = the Kong came from above and is thrown up (probably) */
#define FoundFlags      W16(0x1852)
#define ContactSearch   W16(0x1864)      /* 24 bits: who looks for the Kongs in the box */
#define AskedBy         W16(0x17C8)      /* what a request to the Kong brings with it */
#define AskedXSpeed     W16(0x17CA)
#define AskedYSpeed     W16(0x17CC)
#define AskedValue      W16(0x17CE)
#define LevelKind       W16(0x075C)      /* 1 = level, 2 = bonus room (bit 1 is tested here), 3 and 6 others: c/world.h, c/kong.h; set at $B7A8E9 (found by world) */
#define GroupTable      W16(0x1780)      /* bank $7E: for each group of the level the address of a list of places, 0 ends it */
#define LevelTheme      W16(0x0008)      /* kind of level: chooses sounds */

#define WaterY          W16(0x050F)      /* surface of the water in the level (probably) */

/* ---- not published yet: the engine (each goes when c/engine.h has it) ---- */
static inline void call_a(u32 address, u16 a)       { cpu.a = a; original(address, RTL); }
static inline bool call_y(u32 address, u16 y)       { cpu.y = y; original(address, RTL); return cpu.c; }
static inline void run_animation(void)              { animate(); }
static inline void start_animation(u16 n)           { set_animation(n); }
static inline void start_animation_of_new(u16 n)    { set_animation_of_new(n); }      /* of NewObject */
enum { MOVEMENT_PROGRAMS = 83 };     /* the table $B9E042; scripts and C set only numbers below that */
static inline bool run_movement(void)               { ASSUME((OBJ_MOVEMENT(CurObject) & 0xFF) < MOVEMENT_PROGRAMS); move_by_program(); return cpu.c; }      /* the program in OBJ_MOVEMENT; some say true when they are through */
static inline void run_movement_program(u16 n)      { move_by(n); }
static inline void suspend_place(void)              { original(0xBB85A9, RTL); }      /* its place is marked with $2000: nobody comes there for now (probably) */
static inline void set_palette_of(u16 object, u16 n) { cpu.x = object; call_a(0xBB85A0, n); }

static inline void push_x(u16 o, u16 speed)         { cpu.x = o; call_a(0xB58024, speed); }     /* added to its speed and to the speed it aims at */
static inline void push_y(u16 o, u16 speed)         { cpu.x = o; call_a(0xB5800F, speed); }
static inline bool move_hidden_place(void)          { ASSUME((OBJ_MOVEMENT(CurObject) & 0xFF) < MOVEMENT_PROGRAMS); cpu.x = CurObject; original(0xB58027, RTL); return cpu.c; }      /* a movement whose place is kept apart from the picture's */
static inline void can_be_hit(u16 o)                { cpu.x = o; original(0xB5802A, RTL); }      /* bit 0 of OBJ_COLLIDES */
static inline void cannot_be_hit(u16 o)             { cpu.x = o; original(0xB5802D, RTL); }
static inline void spawn_splash(u16 at)             { cpu.y = at; original(0xB58039, RTL); }

/* ---- contact ---- */
/* The tests with the Kongs end in jml [$1864]. Only bank $BC writes it ($BCE313, $BCE421: one of two addresses; the bank with $1865). It is 0 until a Kong has got
 * its first box; a test at that time would jump to address 0, so none is made then (the engine's and the items' C say the same, and no play has broken it). */
static inline void test_is_known(void)              { ASSUME((ContactSearch == KONG_TEST_ACTIVE || ContactSearch == KONG_TEST_OTHER) && W8(0x1866) == 0xBC); }
/* For the few that go on with what the contact leaves in Y: the Kong, or the object itself when nobody touched it (and after some answers) */
static inline int kong_contact_who(u16 first, u16 others, u16 *who) { test_is_known(); cpu.x = others; call_a(0xBEC00C, first); *who = cpu.y; return cpu.c ? cpu.a : KONG_NOT_TOUCHED; }
static inline int touch_kong(u16 how)               { load_hit_box(); return kong_contact(how); }     /* the usual pair */
static inline int touch_kong_3(u16 a, u16 x, u16 y) { load_hit_box(); return kong_contact_3(a, x, y); }
static inline void carry_on_top(void)               { original(0xBEC048, RTL); }      /* the object is a platform for all who stand on it (probably) */
static inline bool kong_takes_it(void)              { test_is_known(); original(0xBCE425, RTL); original(0xBEC012, RTL); return cpu.c; }      /* load_hit_box(), kong_takes(): the original keeps in $3E what the first leaves in A */
static inline void distance_to(u16 o, u16 other)    { cpu.x = o; call_y(0xB5801E, other); }          /* -> Tmp1A sideways, Tmp1C up and down, Tmp1E: bit 0 it is to the left, bit 1 above */
bool request(u16 number);                                               /* $B882B6, c/kong.h (which has names of its own for what stands here) */
static inline bool ask_kong_action(u16 n)           { return request(n); }            /* true: it is taken; then it reads AskedXSpeed and so on */
static inline void answer_contact(void)             { original(0xBEC027, RTL); }      /* does to the Kong what ContactKind says */
static inline void contact_effect(void)             { original(0xBEC021, RTL); }

/* ---- sound, numbers (probably) ---- */
static inline void play_sound(u16 n)                { call_a(0xB28012, n); }
static inline void loop_sound(u16 n)                { call_a(0xB28024, n); }          /* has to be asked for in each frame */
static inline void play_level_sound(u16 n)          { call_a(0xBFF006, n); }          /* another one for each kind of level */
static inline void loop_level_sound(u16 n)          { call_a(0xBFF009, n); }
static inline u16  random_below(u16 n, bool carry)  { cpu.c = carry; call_a(0xB58006, n); return cpu.a; }      /* the carry flag that the caller happens to have gets into the number */
static inline u16  sign_extend(u16 v)               { call_a(0xB58021, v); return cpu.a; }

static inline void play_music(u16 n)                { call_a(0xB2800F, n); }          /* (probably) */
static inline void play_sound_at_once(u16 n)        { call_a(0xB28018, n); }          /* the high byte: which channel */
/* (probably) n: one of the six kinds of collect() (c/items_collect.c, table $BBD4B7: a routine for each; an invented $1203 jumped through what lies behind it).
 * It is a constant, or +6C of types 464 and 468, which only their spawn scripts set: 2 in the four of 464, 0 in the twelve of 468. */
static inline void win_prize(u16 n)                 { ASSUME(n < 6); call_a(0xBBC800, n); }
static inline bool taken_by_active_kong(void)       { original(0xB880B7, RTL); return cpu.c; }      /* it was not the other Kong that touched it */

/* the console's divider: the writes are part of what the program does */
static inline u16 hw_divide(u16 dividend, u8 divisor, u16 *rest)
{
    reg16(0x4204, dividend);
    reg8(0x4206, divisor);
    if (rest) *rest = divisor ? dividend % divisor : dividend;
    return divisor ? dividend / divisor : 0xFFFF;
}
/* v * v for v < $100, as the enemies do it (the low byte of both factors is the same then) */
static inline u16 square(u16 v) { u16 both = v << 8 | v >> 8 | v; reg16(0x4202, both); return (both & 0xFF) * (both >> 8); }
static inline u16 hw_multiply(u8 a, u8 b) { reg8(0x4202, a); reg8(0x4203, b); return a * b; }

enum { GROUND_LEVEL_MIRRORED = 0x8000 };             /* OBJ_GROUND: flat, but from a mirrored block */

/* ---- small things ---- */
static inline u16  negate(u16 v)                    { return -v; }
static inline bool on_ground_now(u16 o)             { return (OBJ_CONTACT_WORD(o) & 0x0101) == 1; }      /* it was in the air in the frame before */
static inline u16  magnitude(u16 v)                 { return (s16)v < 0 ? -v : v; }
static inline bool minus(u16 v)                     { return v >> 15; }
static inline u16  half(u16 v)                      { return (u16)((s16)v >> 1); }    /* cmp #$8000; ror */
static inline u16  swap_bytes(u16 v)                { return v << 8 | v >> 8; }
static inline bool looks_left(u16 o)                { return OBJ_ATTR(o) & ATTR_FLIP_X; }
static inline bool facing_differs(u16 a, u16 b)     { return (a ^ b) & 0x4000; }      /* attributes and speeds: bit 14 is the side, as long as a speed is small */
static inline u16  b6w(u16 a)                       { return mem16(0xB60000 | a); }   /* a table of this bank */
static inline u8   b6b(u16 a)                       { return mem8(0xB60000 | a); }

/* ---- c/enemies_shared.c ---- */
void leave_or_animate(void);                           /* $B6F231 */
void begin_defeat(u16 animation);                      /* $B68085 */
void throw_off(void);                                  /* $B680A9 */
void fall_away(void);                                  /* $B680C9 */
void beaten_flies(void);                               /* $B696A0 */
void be_beaten(u16 state, u16 animation);              /* $B6878B */
void remove_or_animate(void);                          /* $B6BF79 */
void split_place(void);                                /* $B6840E */
void move_split_place(void);                           /* $B68429 */
void move_split_place_keep(void);                      /* $B68450 */
bool on_screen(u16 o);                                 /* $B6F186 */
bool find_kong_in_box(void);                           /* $B6F1BD */
void ask_kong_2A(void);                                /* $B6F1A3 */
void put_at_same_place(u16 o, u16 other);              /* $B6F272 */
bool touches_with_box(u16 other, u16 box);             /* $B6F1EA */
void set_priority(u16 o, u16 priority);                /* $B6F23E */
void target_follows_facing(u16 o);                     /* $B6F262 */
void look_at_kong(u16 o);                              /* $B6F284 */
void flip_x(u16 o);                                    /* $B6F29D */
void flip_y(u16 o);                                    /* $B6F2A5 */
void limit_x_speed(u16 o, u16 limit);                  /* $B6F2B1 */
void limit_y_speed(u16 o, u16 limit);                  /* $B6F2C9 */
u16  group_index(u16 o);                               /* $B6F2DD */
u16  find_in_group(u16 type);                          /* $B6F2E8 */
bool far_from_point(u16 o, u16 point);                 /* $B6F327 */
u16  bit_of(u16 n, u16 *byte);                         /* $B6F348 */
void start_spawn_timer(u16 o);                         /* $B6F371 */
bool spawn_timer(u16 o);                               /* $B6F381 */
bool object_in_box(u16 box, u16 other);                /* $B6F3AB */
void remove_known_object(u16 other);                   /* $B6F3EB */
void fish_show_anger(u16 o);                                 /* $B68B5A */
void animate_with_y_speed(u16 o);                    /* $B68CE0 */
u16  jumper_of_pair(u16 pair);                         /* $B69C91 */
void offer_to_fish(u16 o);                             /* $B68CF3 */
void spawn_shot(u16 o);                                /* $B6BD17 */

bool goes_way(u16 o, u16 step);                        /* $B6AFB9 */

void bomb_bursts(void);                                /* $B6B3A4 */
/* ---- c/enemies_parts.c ---- */
void palette_begins(u16 o);                            /* $B6F0C6 */
void queue_scaled_palette(u16 o);

void platform_begins(u16 o);                           /* $B6834B */
void platform_gives_way(u16 o);                        /* $B683B3 */
void aim_light(u16 place);                             /* $B6930B */

/* ---- c/enemies_carried.c ---- */
void becomes_burst(u16 o);                             /* $B6B3C6 */

/* ---- c/enemies_item.c ---- */
void item_moves(u16 o);                                /* $B6C70A */

/* ---- c/enemies_koin.c ---- */
u16  level_prize(void);                                /* $B6A5DC */
void set_level_prize(u16 what);                        /* $B6A604 */

/* the second picture as a light that follows something (probably): c/enemies_wheels.c */
#define LightWidth   W16(0x04A6)
#define LightX       W16(0x04AA)
#define LightHeight  W16(0x04AC)
#define LightY       W16(0x04AE)
#define LightFlags   W16(0x0474)

/* ---- c/enemies_fish.c: the fish that follows the Kong and eats ---- */
#define FishObject  W16(0x1B6B)
#define FishPrey    W16(0x1B6F)      /* what it goes for, 0 = the Kong */
#define FishTimer   W16(0x054F)      /* frames until it gets angrier */
#define FishAnger   W16(0x0551)      /* 0-3 */
#endif
