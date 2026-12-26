/* The file menu, the saved games and the screens around them: $8090F4-$80C113. docs/menu.md
 * These screens use the memory of the map's screens ($1C35-$1CD0) for themselves: the names here are the menu's. */
#ifndef MENU_H
#define MENU_H
#include "game.h"
#include "kernel.h"
#include "object.h"
#include "engine_spawn.h"

/* ---- the battery memory, $B06000-$B067FF (2 KiB) ---- */
#define SRAM8(a) (snes.sram[(a) & 0x7FF])
enum { SRAM_LANGUAGE = 0x6008, SRAM_STEREO = 0x6009, SRAM_MARK = 0x600A /* 4 bytes */, SRAM_TIMES_SUM = 0x600E, SRAM_TIMES_XOR = 0x6010,
       SRAM_TIMES = 0x6012 /* 5 records of 16 bytes, best first */, SRAM_BANK = 0xB0 };
enum { SLOT_TABLE = 0x809171 /* addresses of the three files */, SAVE_SIZE = 0x28A, SAVE_COPY = 0x2AF4 /* $7E2AF4: the file that is played */ };
/* a file: */
enum { SAVE_SUM = 0, SAVE_XOR = 2, SAVE_MARK = 4 /* $52 | whose turn */, SAVE_PLAYERS = 5, SAVE_PLAYER_1 = 6, SAVE_PLAYER_2 = 0x148, SAVE_CHECKED_FROM = 6 };
/* a player's part: */
enum { PL_NAME = 0 /* 10 bytes: $05D9 */, PL_TIME = 0x0A, PL_PERCENT = 0x0E, PL_FLAGS = 0x0F, PL_FLAGS2 = 0x11, PL_BEAR_COINS = 0x13, PL_BONUS_COINS = 0x15,
       PL_BIRDS = 0x17, PL_DK_COINS = 0x19, PL_05D1 = 0x1B, PL_PROGRESS = 0x1D /* $C0 bytes: $05E3-$06A2 */, PL_KONG = 0xDD, PL_LANGUAGE = 0xDE, PL_STEREO = 0xDF };
/* a record of the best times (in memory at $7EA8DE): */
enum { TIMES_COPY = 0xA8DE, TIME_PLAYERS = 0, TIME_NAME = 1, TIME_TIME = 0x0B, TIME_PERCENT = 0x0F, TIME_SIZE = 0x10, TIME_COUNT = 5 };

/* ---- memory ---- */
#define Check1        W16(0x003E)      /* the two checksums as they are worked out; also scratch of the screens */
#define Check2        W16(0x0040)
#define TextAt        W16(0x0042)      /* 24-bit pointer */
#define TextBank      W16(0x0044)
#define SavePtr       W16(0x0084)      /* 24-bit pointer to a file */
#define SavePtrBank   W16(0x0086)
#define PlayerPtr     W16(0x00D0)      /* 24-bit pointer to a player's part of it */
#define PlayerPtrBank W16(0x00D2)
#define StereoMono    W16(0x0432)      /* the menu's third option (probably: 1 = mono) */
#define SaveSlot      W16(0x04C8)      /* 0-2: the file that is played */
#define DmaAndHdma    W16(0x04E4)
#define ModeFlags     W16(0x053B)      /* 0010: 50 lives; set by the codes */
#define TimesRank     W16(0x053F)      /* 5 = the game just ended is the best in the table ... 1 the last; 0 = not in it */
#define TextList      W16(0x0541)
#define KongInFront   W16(0x05B5)
#define BearCoins     W16(0x05C9)
#define BonusCoins    W16(0x05CB)
#define BirdsFound    W16(0x05CD)
#define DkCoins       W16(0x05CF)
#define Lives         W16(0x05D5)
#define PLAYER_NAME   0x05D9           /* 5 letters of player 1, 5 of player 2 */
#define ScreenNumber  W16(0x05E3)
#define Language      W16(0x06D6)
#define SWAP_BUFFER   0x2900           /* $7E2900: the variables of the player who waits; $FA bytes for each */

static inline u32 save_ptr(void)   { return (u32)(SavePtrBank & 0xFF) << 16 | SavePtr; }
/* Where nothing answers (only invented numbers and pointers lead there) a read gives the last byte that was on the bus. `lda $C322,y`: the operand's high
 * byte; `lda [$84],y`: the pointer's bank. The sum goes on into the next bank. */
static inline u16 tab16(u16 table, u16 x) { return word_after(table >> 8, 0x800000 + (u32)table + x); }
static inline u8  tab8(u16 table, u16 x)  { snes.open_bus = table >> 8; return mem8(0x800000 + (u32)table + x); }
static inline u16 save16(u16 at) { return word_after(SavePtrBank & 0xFF, save_ptr() + at); }
static inline u8  save8(u16 at)  { snes.open_bus = SavePtrBank & 0xFF; return mem8(save_ptr() + at); }
static inline u32 player_ptr(void) { return (u32)(PlayerPtrBank & 0xFF) << 16 | PlayerPtr; }
static inline void put8(u32 a, u8 v)   { bus_write(a & 0xFFFFFF, v); }
static inline void put16(u32 a, u16 v) { put8(a, v & 0xFF); put8(a + 1, v >> 8); }

/* c/menu_save.c */
void set_lives(void);                  /* $80912F */
void checksums(void);                  /* $809177: of the file at SavePtr, to Check1 and Check2 */
bool slot_is_valid(void);              /* $809141 */
void write_slot(void);                 /* $8091CB */
void read_slot(void);                  /* $8091EC */
void pack_game(void);                  /* $80920D */
void unpack_game(void);                /* $8092F2 */
void save_game(void);                  /* $8091A9 */
void save_both_players(void);          /* $8091B0 */
void swap_players(void);               /* $80939D */
void store_player(void);               /* $8093C7 */
void fetch_player(void);               /* $8093FF */
u16  count_percent(void);              /* $80B18E */
void checksum_times(void);             /* $80BBCB */
void default_times(void);              /* $80BC0B */
void reset_times(void);                /* $80BBF5 */
void load_times(void);                 /* $80BC55 */
void set_mode_flags(u16 flags);        /* $8099B3 */
void start_game(void);                 /* $8090F4: ends the frame */
void go_to_map(void);                  /* $8096C2: ends the frame */
#endif
