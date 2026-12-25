/* c/map*.c: the map ($B4B087) with its nine areas, and the six screens inside places of it ($B4807B): shops, a cave with a save, the bears' cabins. docs/map.md */
#ifndef MAP_H
#define MAP_H
#include "scene.h"
#include "engine_spawn.h"
void set_active_kong(u16 who);                         /* $B89C62 (c/kong.c) */

/* The original's calls go to addresses in bank $B4 in tables; a pointer below $8000 would be memory: never the case. */
#define B4(address) (0xB40000 | (u16)(address))
#define OBJ_WAIT_ANIMATION(o) W16((o) + 0x68)
static inline u16 swapped(u16 v) { return v << 8 | v >> 8; }

/* ---- what both use ---- */
#define ScreenFlags   W16(0x1C35)
enum { SCREEN_BIT_0 = 0x0001, SCREEN_BIT_1 = 0x0002, SCREEN_CHOICE = 0x0004, SCREEN_LEAVES = 0x0040, SCREEN_NEW_TEXT = 0x0080, SCREEN_WAITS = 0x0100, SCREEN_TEXT_STAYS = 0x0400,
       SCREEN_KONGS_LEAVE = 0x0800, SCREEN_NO_INPUT = 0x4000 };
#define PlayerKind    W16(0x05B5)      /* which Kong is in front: 0, 1 */
#define MapArea       W16(0x05E5)      /* 0 = the whole map, 1..8 */
#define WholeMapPart  W16(0x05EB)      /* 0..3: which vehicle (probably) */
#define MapPlace      W16(0x05E7)      /* place on it that the Kongs stand on; 0 = under way */
#define ScreenNumber  W16(0x05E3)      /* low byte: which screen * 2, high byte: which bear */
#define MapFlags      W16(0x05FB)
#define MapFlags2     W16(0x05FD)
/* No palette of the map's screens is tinted: LevelFlags2 ($0775) has neither bit 3 nor bit 14 there (c/map_text.c, say_one_of(), says why and what happens otherwise:
 * the palette's loader leaves the data bank $8E, and what the screen then reads through it comes from another bank) */
#define PALETTES_ARE_PLAIN() ASSUME(!(W16(0x0775) & 0x4008))
#define PLACE_FLAGS(n) W16(0x0632 + (n))        /* bytes, read as words: one for each place: 1 = done (probably) */
#define BearCoins     W16(0x05C9)      /* (probably) */

/* ---- screens ---- */
#define ScreenRecord  W16(0x1C61)      /* of this screen: table $B4F638 of 6 addresses; for a bear afterwards one of 16 bytes at $B4F6AA */
#define BearNumber    W16(0x1C5F)
#define CoinObject    W16(0x1C6F)      /* the object that shows how many coins there are */
#define Speaker       W16(0x1C3D)      /* the object that talks */
#define ScreenWait    W16(0x1C39)      /* frames until the next step; 0 = none comes */
#define ScreenStep    W16(0x1C3B)      /* the next one; negative = none */
#define Choice        W16(0x1C49)
#define LastChoice    W16(0x1C4B)
#define ChoiceTexts   W16(0x1C4D)
#define ScreenTexts   W16(0x1C73)      /* the screen's list of texts */
#define ScreenSteps   W16(0x1C7F)
#define BigLetterTiles W16(0x1C4F)
static inline u16 screen_progress(void) { u16 at = W16(0x00B8); ASSUME(at >= 0x05FD && at < 0x0700); return at; }     /* the cave: MapFlags2 */
#define ScreenProgress W16(screen_progress())        /* flags of this place, kept in the save: 8000 = has said its first words */
#define TalkCount     W16(0x15E2)

/* ---- text: tiles in $7EF000.., 32 * 32 ---- */
#define TextAt        W16(0x0042)      /* 24-bit pointer to the next tile */
#define TextBank      W8(0x0044)
#define TextSlide     W16(0xA171)      /* negative: the lines are still that many away from their place */
enum { TEXT_MAP = 0xF000, TEXT_LINE = 0x40, TEXT_LISTS = 0xA7BA /* words: where each text begins, from: */, TEXTS = 0xA9DE };
void start_text(void);                                 /* $B4A6C0 */
void clear_text(u16 tile);                             /* $B4A6B6 */
void clear_text_part(u16 tile, u16 words);             /* $B4A6CE */
void fill_box(u16 tile, u16 columns, u16 rows);        /* $B4A498: at TextAt */
void begin_text_box(u16 tile);                         /* $B4A3DB */
void show_text(u16 text, u16 attributes, u16 animation);        /* $B4A063 */
void say_one_of(u16 list, u16 animation);              /* $B4A51D */
bool say_next(u16 list, u16 animation);                /* $B4A545: true = all of them have been said */
void stop_text(void);                                  /* $B4A80C */
void darken_text(void);                                /* $B4A812 */
void send_text(u16 vram);                              /* $B4A82A */
void start_text_upload(void);                          /* $B4A8C6 */
void set_channels(u16 list);                           /* $B4A7C9 */
void lay_out(u16 lists, u16 at);                       /* $B4A89E */
void slide_text(void);                                 /* $B4B00B */
bool skips_text(void);                                 /* $B4B043 */
bool button_let_go(u16 pads);                          /* $B4B063 */
void highlight_choice(u16 choice);                     /* $B4A5A1 */
u16  choice_record(void);                              /* $B490F8 */
void draw_big_text(u16 text);                          /* $B4A6DC */
void draw_frames(void);                                /* $B4A4B7 */
void set_digits(u16 text, u16 digits);                 /* $B4A0AC */
void set_digit(u16 text, u8 digit);                    /* $B4A0C4 */
void erase_text(void);                                 /* $80806F */
void draw_marker(u16 list, u16 attributes);            /* $B4B67A */
void send_four_palettes(void);                         /* $B4810B */

/* objects by the number of their script; the address of the new one (or of the one before, if there was no room, as in the original) */
static inline u16 make_thing(u16 number)    { spawn(number); return NewObject; }
static inline u16 make_no_slot(u16 number)  { spawn_no_slot(number); return NewObject; }
static inline u16 make_hidden(u16 number)   { spawn_hidden(number); return NewObject; }
static inline void play_sound_2(u16 sound) { cpu.a = sound; original(0xB28018, RTL); }
static inline void unpack_to(u8 bank, u16 source, u16 to) { cpu.x = source; cpu.y = bank; cpu.a = to; original(0xBB85E5, RTL); }     /* to $7E:to */
/* ---- the map ---- c/map_walk.c */
#define AreaRecord    W16(0x1C3F)      /* $B4CFB9: +0 pictures, +2 registers, +4 palette, +6 places, +8 paths */
#define AreaPaths     W16(0x1C4F)
#define ShownPlace    W16(0x1C65)      /* flags of the place the Kongs go to */
#define PathTaken     W16(0x1C59)      /* number of the path, bit 6: backwards */
#define PathBefore    W16(0x1C55)
#define KongWasX      W16(0x1C41)
#define KongWasY      W16(0x1C57)
#define CameraYNext   W16(0x197B)
/* A place: 11 bytes. +0 number of its name (bit 7: none), +1 kind: which flags, +2 X, +4 Y, +6..+9 the path in each direction ($FF none, bit 7: a hidden one, bit 6: backwards),
 * +10 flags: 0-5 picture of its mark, 6: here is water (probably), 7: mark far behind */
enum { PLACE_NAME = 0, PLACE_KIND = 1, PLACE_X = 2, PLACE_Y = 4, PLACE_PATHS = 6, PLACE_MARK = 10, PLACE_SIZE = 11 };
enum { DONE = 0x02, OPEN = 0x01 };
/* A path: 6 bytes: the places at its two ends (bit 7: leaves the area), first point, end of the points */
enum { PATH_SIZE = 6 };
u16  place_record(u16 place);                          /* $B4B804 */
u16  place_flags(u16 record, u16 *index);              /* $B4B9F3 */
void go_direction(u16 direction);                      /* $B4B82E: 6..9 = PLACE_PATHS + which */
void take_path(u16 path);                              /* $B4B854 */
void show_place_name(u16 slots);                       /* $B4B89D */
void begin_walk_or_name(u16 direction);                /* $B4BCCD */
void show_place(void);                                 /* $B4BCE2 */
void place_kongs(void);                                /* $B4B6AE */
void hide_kongs(void);                                 /* $B4B726 */
void leave_name(u16 kong);                             /* $B4B87C */
void leave_map(u16 wait);                              /* $B4CC42 */
/* c/map_areas.c */
void prepare_marks(void);                              /* $B4CDDE */
/* c/map_steps.c */
void make_coin_counter(void);                          /* $B4AB1F */
void begin_leaving(void);                              /* $B486A9 */
bool pay(u16 price, u16 *left);                        /* $B490B5: bear coins; false = too expensive */
/* c/map_screens.c */
void begin_screen(void);                               /* $B48021 */
u16  make_objects(u16 list);                           /* $B4A159: the last one */
void flicker_light(void);                              /* $B49F63 */
/* c/map_areas.c */
void patch_map(u16 patch);                             /* $B4C9DD: a piece of the big map gets other blocks */
/* c/map_kongs.c: the Kongs in the screens */
u16  mirror_rows(u16 row, u16 rows);                   /* $BCF800 */
void hurry(void);                                      /* $BCF84D: a button: faster, once */
void show_kongs(void);                                 /* $BCF888 */
void walk_out_left(void);                              /* $BCF8AC */
void walk_out_right(void);                             /* $BCF8D6 */
void drive_off(void);                                  /* $BCF8F8 */
void run_out_left(void);                               /* $BCF91C */
void run_out_right(void);                              /* $BCF94E */
void both_fall_in(void);                               /* $BCF972 */
void one_falls_in(u16 kong, u16 to);                   /* $BCF982 */
void lift_other(void);                                 /* $BCF99E */
void go_to_game(void);                                 /* $BCF9A7 */
void put_kongs_in_layer(u16 priority);                 /* $BCF9CB */
void order_kongs(void);                                /* $BCF9E6 */
void kongs_come_back(void);                            /* $BCFA04 */
#endif
