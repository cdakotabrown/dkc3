/* c/items_barrels.c, items_cannon.c, items_carried.c, items_gauge.c, items_fall.c: the barrels and what a Kong carries, $BEC873-$BEE9FF. docs/items.md
 * Here: the memory these files share, and what they call of each other. */
#ifndef ITEMS_BARRELS_H
#define ITEMS_BARRELS_H
#include "items.h"

#define MountType        W16(0x007E)          /* type of the animal, or 0; without Mount: the Kongs have been turned into it */
#define ShockTime        W16(0x00CA)          /* frames that the Kong flashes */
#define Entrance         W16(0x05B7)          /* how the level was entered; 1 = at the half-way point */
#define KongButtons(d)   W16((d) + 0x02)      /* of a Kong's data (ActiveKongData): the buttons pressed in this frame (probably); $8000 = B */
#define FoundFlags       W16(0x1852)          /* which box of the Kong the last search found */
#define FoundX           W16(0x1867)          /* the point of the last contact (contact_point) */
#define FoundY           W16(0x1869)
#define NoContactEffect  W16(0x1860)
#define Carried          W16(0x186B)          /* object in the hands, or 0 */
#define CarryX           W16(0x186D)          /* its place relative to the Kong's, mirrored when that looks left */
#define CarryY           W16(0x186F)
#define CarryOrder       W16(0x1871)
#define CarriedOrder     W16(0x1873)          /* the drawing order the object had before it was picked up */
#define CarriedCollides  W16(0x1875)
#define CarriedGroundY   W16(0x1881)          /* where a thrown thing was last on the ground: the water's surface for it when it swims */
#define WaterY           W16(0x050F)          /* height of the water, negative = none */
#define WaterRise        W16(0x0515)          /* added to it (probably the wave) */
#define Request          W16(0x17C6)
#define RequestObject    W16(0x17C8)
#define RequestRoutine   RequestArg(4)        /* what the Kong calls when it takes the request: address, and the bank in the next word */
#define RequestBank      RequestArg(5)
#define CameraFlags      W16(0x0474)          /* $C000: look ahead in this frame */
#define PlaceLeft        W16(0x04A6)          /* where on the picture the Kong stands, 1/256 pixel */
#define PlaceY           W16(0x04AC)
#define PushX            W16(0x04AA)          /* speeds of the picture ahead of the Kong (probably) */
#define PushY            W16(0x04AE)
#define GaugeLevel       W16(0x18E9)
#define GaugeRefill      W16(0x18EB)
#define Check1           W16(0x003E)          /* scratch, as the original names it elsewhere */
#define Check2           W16(0x0040)
#define TextAt           W16(0x0042)          /* scratch: a 24-bit pointer */
#define TextBank         W16(0x0044)          /* the original stores a word */

static inline u16 asr(u16 v) { return (u16)((s16)v >> 1); }                              /* cmp #$8000, ror */
static inline u16 swapped(u16 v) { return (u16)(v << 8 | v >> 8); }
static inline u16 sign_extended(u8 v) { return (u16)(s16)(s8)v; }
static inline u16 read_word_reg(u16 reg) { u16 low = regr8(reg); return low | regr8(reg + 1) << 8; }
/* the two Kongs' objects */
static inline u16 active_kong(void) { return named_object(ActiveKong); }
static inline u16 other_kong(void)  { return named_object(OtherKong); }
/* `lda ($00)` and `lda [$00]`: reads that only pass the time while the divider works; what they read is the frame counter's address */
static inline void wait_read(void)      { (void)mem16((u32)cpu.db << 16 | W16(0x0000)); }
static inline void wait_read_long(void) { (void)mem16((u32)W8(0x0002) << 16 | W16(0x0000)); }
/* the test with the Kongs' boxes that is set up at the moment (jml [$1864]): one of two routines of bank $BC */
static inline bool kong_in_box(u16 mask)
{
    ASSUME((W16(0x1864) == KONG_TEST_ACTIVE || W16(0x1864) == KONG_TEST_OTHER) && W8(0x1866) == 0xBC);      /* only $BCE313 and $BCE421 write it */
    return W16(0x1864) == KONG_TEST_ACTIVE ? touches_active_kong(mask) : touches_a_kong(mask);
}

/* ---- area kongs, still called by address: what they leave in the registers goes on into the next call as in the original ---- */
static inline void free_partner_too(void)        { original(0xB8809C, RTL); }                      /* the other Kong comes out of the barrel */
static inline u16  start_bob(u16 kind, u16 y)    { cpu.x = kind; cpu.y = y; original(0xB88096, RTL); return cpu.a; }    /* -> the animation */
/* Bob ($B8E5B3) jumps through a table of six by the step in +62 of the object being run (`jsr (table,x)`). With 6 it would run the word
 * that follows the table as an address ($B8A8BB, the middle of other code), with 7 and more memory as code, and does not come back to its
 * caller in order: that cannot be written in C, so it is an ASSUME. Why the step is below 6 whenever bob() runs (docs/items.md, "The
 * step of the bobbing"):
 * - bob() runs only in the swimming states: the shared 5 and 6 (types $2C0, $2CC, $2D0), 7 and 8 of the steel keg ($2D4), 7 of the
 *   sinking barrel ($2D8). States 5 (keg: 7) call start_bob() first, which writes 0.
 * - These types' routines put an object into 6 (keg 8; sinking barrel 6, then 7) only in begins_to_swim() and begins_in_water(), both
 *   after start_bob(). No spawn script of the five types (kind table and spawn table, read by build/scratch/items/script_fields.py)
 *   starts in such a state or writes +61 to +63; the state after a throw or a drop (constants +$1A, +$32) is 4, the keg's $A or 4.
 * - From then on +62 is written by the steps themselves (0 -> 1 or 2, 1 -> 2, 2 -> 3, 3 -> 4, 4 -> 3, 5 -> 4), by end_bob() (5 if it was
 *   3 or more) and by begins_in_water() (4). Nothing else in these types' states does.
 * - All 203 instructions of the game that write +61 to +63 of an object (build/scratch/items/w62.py; nine of them are the bobbing
 *   itself): 76 + 36 use the register the routine was entered with and 42 CurObject: they stand in the routines of other types (banks
 *   $80, $B2, $B4-$B6, $B9, $BB), of the Kongs and in these; 22 write into NewObject, which is in its first state; the other 27 go
 *   through a Kong, a pair's partner (+5E, +60), the gauge barrel (+5C), the coin counter, the speaker, objects of scenes, or a fixed
 *   address that is no object. For the 112 with the entered register not every caller was read: that part is not shown, only probable.
 * - In all plays so far the ASSUME never failed in the game itself (tools/playcheck.py reports that). */
static inline void bob(bool second)              { ASSUME(W16(CurObject + 0x62) < 6); cpu.c = second; original(0xB88099, RTL); }
static inline void end_bob(u16 o)                { cpu.x = o; original(0xB880AE, RTL); }
static inline u16  select_active_kong(void)      { original(0xB8809F, RTL); return cpu.x; }        /* CurObject, AnimKong, Constants are the active Kong's; -> that Kong */
static inline void leave_at_once(void)           { original(0xB880A8, RTL); }
static inline void enter_barrel_at_once(void)    { original(0xB880AB, RTL); }
static inline bool spawn_script(u16 at)          { cpu.y = at; original(0xBB85CD, RTL); return !cpu.c; }      /* $BB8F67: spawn() with the script's address */
static inline bool spawn_script_no_slot(u16 at)  { cpu.y = at; original(0xBB85CA, RTL); return !cpu.c; }      /* $BB8F18 */
static inline void sleep_until_near(void)        { original(0xBB85A3, RTL); }                      /* $BBAB04: removed, and the level's list may make it again */
static inline u16  wave_x(u16 angle)             { cpu.a = angle; original(0xB9E009, RTL); return cpu.a; }
static inline u16  wave_y(u16 angle)             { cpu.a = angle; original(0xB9E00C, RTL); return cpu.a; }

/* ---- c/items_barrels.c ---- */
static inline void gone_when_away(void) { leave_if_away(); }     /* $BEE182: the end of most of them */
void barrel_pieces(void);                            /* $BEDAF7 */
void burst_barrel(void);                             /* $BEDADB */
void begin_own_place(u16 o);                         /* $BED279 */
void move_own_place(u16 o);                          /* $BED28A */
/* ---- c/items_cannon.c ---- */
void kong_to_barrel(u16 o);                          /* $BECEF0 */
void shake_before_shot(u16 o, u16 time);             /* $BEDD39 */
bool kong_enters(void);                              /* $BED010 */
void push_picture(u16 o);                            /* $BECF10 */
/* ---- c/items_carried.c ---- */
void start_barrel(u16 o, u16 state);                 /* $BEDC07: type $2BC */
#endif
