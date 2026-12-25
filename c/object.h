/* The game's things: 28 blocks of $6E bytes in bank 0, $0878-$147F. Owner: area engine. docs/objects.md
 * One is run at a time: its address is in CurObject ($70). The block itself holds the address of its routine (+2, +4), copied from the type
 * table at $BB8084 when the type is set. The first two blocks are the Kongs (types $22C and $230, probably always).
 * Positions: 24 bits, 1/256 pixel. Speeds: 1/256 pixel per frame, + is right and down. Times in frames.
 * "seen" = watched in Mesen2 (level 40); "read" = from the code that uses it; "probably" = a guess. */
#ifndef OBJECT_H
#define OBJECT_H
#include "game.h"

enum { OBJECT_SIZE = 0x6E, OBJECTS_FIRST = 0x0878, OBJECTS_END = 0x1480, OBJECT_COUNT = 28 };
enum { STATUS_BLOCK = 0x080A };      /* one block before the first object: no object for the loop, but the status display draws with it and the order list holds it */

/* ---- fields: OBJ_...(address of the object) ---- */
#define OBJ_TYPE(o)          W16((o) + 0x00)   /* 0 = free; byte offset (n * 4) into the type table $BB8084. seen */
#define OBJ_ROUTINE(o)       W16((o) + 0x02)   /* address - 1 of the type's routine: the loop pushes it and does rtl. seen */
#define OBJ_ROUTINE_BANK(o)  W16((o) + 0x04)   /* its bank, in both bytes (the loop pushes the word, pulls one byte as DB and leaves one for rtl). seen */
#define OBJ_CONSTANTS(o)     W16((o) + 0x06)   /* bank $FF: the numbers of this kind, CONST_...; the loop copies it to Constants ($6A). seen */
#define OBJ_PLACE(o)         W16((o) + 0x08)   /* 1 + index in the level's list, so that it can come back; 0 = made in play. seen */
#define OBJ_PLACE_FLAGS(o)   W16((o) + 0x0A)   /* word 0 of its entry in the level's list: bits 0-3 how it leaves when away (tables $BBA958, $BBA978), bits 4-7 how far away,
                                                  $1F00 its group; 5 when made in play. read */
#define OBJ_AWAY_TIME(o)     W16((o) + 0x0C)   /* high byte: frames left before it is given up when away. read ($BBAB52) */
#define OBJ_ORDER(o)         W16((o) + 0x0E)   /* drawing order, larger = nearer (the list is drawn from its start, $B78857); the list $1524 (29 words) is kept sorted by it ($BB90BC). seen: $C8-$E4 */
#define OBJ_X_FRACTION(o)    W16((o) + 0x10)   /* the high byte is the fraction of X; $8000 when placed from the level's list. seen */
#define OBJ_X_FINE(o)        W16((o) + 0x11)   /* fraction and low byte of X: what a speed is added to */
#define OBJ_X(o)             W16((o) + 0x12)   /* pixels in the level. seen */
#define OBJ_Y_FRACTION(o)    W16((o) + 0x14)
#define OBJ_Y_FINE(o)        W16((o) + 0x15)
#define OBJ_Y(o)             W16((o) + 0x16)   /* seen: equals OBJ_GROUND_Y while it stands, so it is the feet */
#define OBJ_GROUND_Y(o)      W16((o) + 0x18)   /* Y of the ground below, from the last move with ground ($B9EEA0); $7F00 = none. Own use of types that do not walk. seen */
#define OBJ_GROUND_BELOW(o)  W16((o) + 0x1A)   /* distance to that ground, 0 = on it; $8050 = none. read */
#define OBJ_GROUND(o)        W16((o) + 0x1C)   /* kind of ground: bits 0-2 slope, $1E00 from the map. read ($B9F119, $B9F683) */
#define OBJ_ATTR(o)          W16((o) + 0x1E)   /* as in OAM: $8000/$4000 flips ($4000 = looks left), $3000 priority, $0E00 palette, $01FF first tile (its place in VRAM). seen */
#define OBJ_FRAME_SHOWN(o)   W16((o) + 0x20)   /* picture whose tiles are in VRAM; 0 = none yet. seen: follows OBJ_FRAME (read by area world in $B78000) */
#define OBJ_FRAME_SENT(o)    W16((o) + 0x22)   /* picture drawn in this frame: OBJ_FRAME if there was time to send it, else OBJ_FRAME_SHOWN (read by area world) */
#define OBJ_FRAME(o)         W16((o) + 0x24)   /* picture wanted: offset (n * 5) into the table $BC8000 (24-bit address, then the address of its hit box, $BCE535); negative = a box in
                                                  RAM. 0 = none. seen */
#define OBJ_VISIBLE(o)       W16((o) + 0x26)   /* 0 = drawn; $C000 = not drawn; $8000 | n: a way of drawing, DRAW_... (read by area world, not run yet). seen: 0, $C000, $8802, $8C02 */
#define OBJ_CONTACT(o)       W8((o) + 0x28)    /* what the last move with ground ran into: 1 = stands on ground, 2 = wall (probably), 4 = was below the ground and lifted, $80 ...;
                                                  bits 4-7 of the frame before are moved to bits 0-3 first (probably) */
#define OBJ_CONTACT_BEFORE(o) W8((o) + 0x29)   /* OBJ_CONTACT of the frame before, unshifted. seen: $0101 while walking */
#define OBJ_CONTACT_WORD(o)  W16((o) + 0x28)
#define OBJ_XSPEED(o)        W16((o) + 0x2A)   /* seen: $FF00 moves it one pixel left a frame */
#define OBJ_2C(o)            W16((o) + 0x2C)   /* own use (probably) */
#define OBJ_YSPEED(o)        W16((o) + 0x2E)   /* seen: $0300 while standing (gravity keeps pushing) */
#define OBJ_XTARGET(o)       W16((o) + 0x30)   /* speed that OBJ_XSPEED goes to ($B9F4B0). seen */
#define OBJ_32(o)            W16((o) + 0x32)   /* own use (probably) */
#define OBJ_YTARGET(o)       W16((o) + 0x34)   /* speed that OBJ_YSPEED goes to ($B9F478). read */
#define OBJ_XPUSH(o)         W16((o) + 0x36)   /* added to the X target: slopes ($B9F62E). read */
#define OBJ_STATE(o)         W16((o) + 0x38)   /* low byte: state; the loop enters the routine with X = state * 2, most routines begin with jmp (table,x). Bit 15: set by movement program $B9E2A8 (probably "done") */
#define OBJ_COLLIDES(o)      W16((o) + 0x3A)   /* what may touch it: found by a search with mask m when (m & this) is not 0 ($BCE8EA). seen: Kong $BC, a walking enemy $240 */
#define OBJ_MESSAGE(o)       W16((o) + 0x3C)   /* what happened to it: bits set by others ($BEC1C2), taken and cleared by its routine ($BEC2A3) */
#define OBJ_SENDER(o)        W16((o) + 0x3E)   /* who did it: (address - $080A) & $3FFF, bits 14-15 from the sender's direction ($BEC1C8). Not always: the Kongs' code also stores a plain
                                                  address here ($B8AD7A, $B8DABF: from area kongs, read) */
#define OBJ_ANIMATION(o)     W16((o) + 0x40)   /* number, index (n * 4) into $F90100. seen */
#define OBJ_ANIM_TIME(o)     W16((o) + 0x42)   /* until the next picture, 1/256 frame. seen: counts down by OBJ_ANIM_SPEED */
#define OBJ_ANIM_SPEED(o)    W16((o) + 0x44)   /* $100 = normal. seen */
#define OBJ_ANIM_SCRIPT(o)   W16((o) + 0x46)   /* where it goes on, bank $F9. seen */
#define OBJ_ANIM_ROUTINE(o)  W16((o) + 0x48)   /* bank $B9, called after each step of the animation; 0 = none. seen: Kongs $A65D, $AA24; an enemy $BA96 */
#define OBJ_ANIM_FLAGS(o)    W16((o) + 0x4A)   /* low 15 bits from the animation's entry ($F90102); for the Kongs what they do: bits 8-10 and 11-13 kind of attack ($BEC34B, $BEC3A5); low bits what the state forbids: 1 jump, 2 roll,
                                                  4 throw, $10 cry, $20 charge (from area kongs, read). Bit 15 is kept and picks the second
                                                  picture of some script commands ($B9A324) */
#define OBJ_4C(o)            W16((o) + 0x4C)   /* $4C-$52: own use of each type. Of a Kong: the object it hangs on or holds on to ($B8CBAC; seen: $0A9E). Of an object that holds others
                                                  made in play: +$4C-+$54 are those five objects (forget_place()) */
#define OBJ_4E(o)            W16((o) + 0x4E)
#define OBJ_50(o)            W16((o) + 0x50)
#define OBJ_52(o)            W16((o) + 0x52)
#define OBJ_X_BEFORE(o)      W16((o) + 0x54)   /* X and Y before the last move with ground ($B9EEB1). seen */
#define OBJ_Y_BEFORE(o)      W16((o) + 0x56)
#define OBJ_58(o)            W16((o) + 0x58)   /* own use; with DRAW_SHIFTED two signed bytes: the picture's shift in x and y. Animation command $8A stores its word here and sets
                                                  OBJ_VISIBLE to $8001 */
#define OBJ_MOVEMENT(o)      W16((o) + 0x5A)   /* low byte: movement program (table $B9E042, 83 of them); high byte: its step. seen: $42 */
#define OBJ_MOVEMENT_STEP(o) W8((o) + 0x5B)
#define OBJ_5C(o)            W16((o) + 0x5C)   /* $5C-$6C: own use of each type and of the movement programs; from the level's list: +$5C = the group ($BBA73F) */
#define OBJ_5E(o)            W16((o) + 0x5E)
#define OBJ_60(o)            W16((o) + 0x60)
#define OBJ_62(o)            W16((o) + 0x62)
#define OBJ_64(o)            W16((o) + 0x64)
#define OBJ_66(o)            W16((o) + 0x66)
#define OBJ_68(o)            W16((o) + 0x68)
#define OBJ_6A(o)            W16((o) + 0x6A)
#define OBJ_6C(o)            W16((o) + 0x6C)

enum { ATTR_FLIP_Y = 0x8000, ATTR_FLIP_X = 0x4000 /* looks left */, ATTR_PRIORITY = 0x3000, ATTR_PALETTE = 0x0E00, ATTR_TILE = 0x01FF };
enum { HIDDEN = 0xC000 };
/* OBJ_VISIBLE = $8000 | one of these (from area world's reading of $B78000-$B79BFF; the palette or priority of a second part is in bits 9-13) */
enum { DRAW_ON_SCREEN = 0 /* X and Y are places on the screen */, DRAW_SHIFTED = 1, DRAW_TWO_PALETTES = 2, DRAW_ROPES_8 = 3, DRAW_COMPOSED = 4, DRAW_BUTTONS = 5,
       DRAW_COLUMN = 6, DRAW_TWO_PRIORITIES = 7, DRAW_RING = 8, DRAW_CIRCLE = 9, DRAW_ROPES_16 = 10 };
enum { ON_GROUND = 0x01, LIFTED = 0x04, CONTACT_NOW = 0x0F };       /* OBJ_CONTACT */
enum { TYPE_KONG_1 = 0x22C, TYPE_KONG_2 = 0x230 };                    /* seen in the first two blocks */

/* the type table: 312 entries of 4 bytes */
enum { TYPE_TABLE = 0xBB8084, TYPE_COUNT = 312, TYPE_RUNS_WHEN_FROZEN = 1 /* flag in byte 3 */ };
static inline u16 type_routine(u16 type) { return rom16(TYPE_TABLE + type); }       /* address - 1 */
static inline u8  type_bank(u16 type)    { return rom8(TYPE_TABLE + 2 + type); }
static inline u8  type_flags(u16 type)   { return rom8(TYPE_TABLE + 3 + type); }

static inline bool is_object(u16 a) { return a >= OBJECTS_FIRST && a < OBJECTS_END && (a - OBJECTS_FIRST) % OBJECT_SIZE == 0; }
/* the object being run: the loop ($BBB8CE) goes through the 28 blocks and puts each address there */
static inline u16 this_object(void) { ASSUME(is_object(CurObject)); return CurObject; }
/* an object that another one remembers: its field was set from an address like this, or is still 0 */
static inline u16 other_object(u16 a) { ASSUME(a == 0 || is_object(a)); return a; }

/* ---- the numbers of a kind: bank $FF, address in OBJ_CONSTANTS; constant(CONST_...) for the object being run ---- */
#define Constants        W16(0x006A)          /* 24-bit pointer; the loop sets $6B-$6C to $FF1B first, then the word at $6A: so the bank is $FF */
#define ConstantsBank    W8(0x006C)
enum { CONST_GRAVITY = 0 /* added to OBJ_YSPEED each frame ($B9EE78) */, CONST_FALL_MAX = 2 /* largest falling speed */,
       CONST_TURN = 4 /* how fast OBJ_XSPEED goes to its target: index into the table of rates $B9F4F0 ($B9EE6E) */ };
/* `lda [$6A],y`: the three bytes at $6A-$6C plus Y as a 24-bit sum (it goes on into the next bank), then two reads. The last byte on the bus
 * before them is the pointer's bank byte, read from $6C: where nothing answers, the low byte is that bank byte and the high byte is the low
 * byte just read. Only invented pointers get there (found by kongs: $6C = $16, level 35, "W14DA:16/42"); a real one is in bank $FF. */
static inline u16 word_after(u8 last, u32 at)      /* a 16-bit read by the CPU after `last` was the byte on the bus */
{
    at &= 0xFFFFFF; snes.open_bus = last;
    u8 lo = mem8(at);                  if ((at & 0x40F000) != 0x004000) snes.open_bus = lo;         /* as rd8() in pc/src/bus.c: not for $4000-$4FFF */
    u8 hi = mem8((at + 1) & 0xFFFFFF); if (((at + 1) & 0x40F000) != 0x004000) snes.open_bus = hi;
    return (u16)(lo | hi << 8);
}
static inline u16 constant(int which) { return word_after(ConstantsBank, ((u32)ConstantsBank << 16 | Constants) + (u16)which); }

/* ---- memory of the engine (cfg/ram.d/engine.txt) ---- */
#define AnimKong         W16(0x0072)          /* where the wanted animation of the Kong being run is kept ($B9A0AC); $1480 or $14D2 (probably one block for each Kong) */
#define NewObject        W16(0x0076)          /* the one just made, or the free block found */
#define OtherObject      W16(0x0078)          /* who touched or who sent the message, found by the last search */
#define ActiveKong       W16(0x04F9)          /* object of the Kong that is steered. seen: $0878 */
#define ActiveKongData   W16(0x04FB)          /* seen: $1480 */
#define OtherKong        W16(0x04FD)          /* seen: $08E6 */
#define ObjectReturn     W16(0x04F5)          /* where a type's routine ends: jml [$04F5]; $BBB8EC, or $BBB976 while frozen. Bank in $04F7 */
#define ObjectReturnBank W16(0x04F7)
#define FreezeFlags      W16(0x194B)          /* FREEZE_...: who stands still; 0 = nobody */
#define FreezeTime       W16(0x194D)          /* frames left */
#define DeferredEnd      W16(0x17D6)          /* bytes used in the list of deferred calls at $17D8, 5 bytes each: address, bank, object */
#define DEFERRED_LIST    0x17D8
#define ORDER_LIST       0x1524               /* 29 words, $1524-$155D: the blocks sorted by OBJ_ORDER, larger first, for drawing. The first word is $080A, the block before the first
                                                 object, and never moves ($BB8EFD fills the list, $BB90BC keeps it sorted) */
#define PLACE_STATE      0x6180               /* $7E6180: a word for each place of the level's list: $8000 gone for good, $2000 ..., low 13 bits the object that it is now */

enum { FREEZE_ALL = 0x80 /* no object runs */, FREEZE_THINGS = 0x24 /* either bit: only types with TYPE_RUNS_WHEN_FROZEN run */,
       FREEZE_ACTIVE_KONG = 0x08, FREEZE_OTHER_KONG = 0x10 };

/* ---- spawn scripts (bank $FF): bytes; see docs/objects.md ---- */
enum { SPAWN_TABLE = 0xFF218C /* a word for each spawn number: address of its script */, SPAWN_BY_KIND = 0xFF0040 /* the same for the level's list */ };
enum { SPAWN_END = 0xEF /* below it: a field's offset, then the word for it */, SPAWN_END_BEHIND = 0xF0, SPAWN_FIELD_FACING = 0xF1, SPAWN_ORDER = 0xF2, SPAWN_FRAME = 0xF3,
       SPAWN_PATH = 0xF4 /* a thing that goes to and fro */, SPAWN_AT_POINT = 0xF5, SPAWN_BESIDE = 0xF6, SPAWN_GRAPHICS = 0xF7, SPAWN_IF = 0xF8, SPAWN_CALL = 0xF9, SPAWN_ANIMATION = 0xFA,
       SPAWN_PALETTE_2 = 0xFB, SPAWN_PALETTE = 0xFC, SPAWN_PRIORITY_RAW = 0xFD, SPAWN_PRIORITY = 0xFE, SPAWN_TYPE = 0xFF };
/* c/engine_anim.c: is `a` one of the 96 routines of bank $B9 that command $85 of the animation scripts names (what OBJ_ANIM_ROUTINE, +48, may hold
 * besides 0)? Animate calls it after every step; any other address is no routine. */
bool is_after_step_routine(u16 a);

#endif
