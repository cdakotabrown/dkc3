/* c/scene*.c: a level's frame and what makes its scenery move: scroll registers, tables for HDMA, colours. docs/scene.md */
#ifndef SCENE_H
#define SCENE_H
#include "kernel.h"
#include "object.h"
#include "world.h"
#include "engine.h"

/* ---- the picture chip and the DMA channels ---- */
enum { INIDISP = 0x2100, BG1SC = 0x2107, BG12NBA = 0x210B, BG1HOFS = 0x210D, BG1VOFS = 0x210E, BG2HOFS = 0x210F, BG2VOFS = 0x2110, BG3HOFS = 0x2111, BG3VOFS = 0x2112,
       VMAIN = 0x2115, VMADDL = 0x2116, VMDATAL = 0x2118, M7A = 0x211B, M7B = 0x211C, CGADD = 0x2121, CGDATA = 0x2122, W12SEL = 0x2123, WH0 = 0x2126, WH1 = 0x2127, WH2 = 0x2128,
       WH3 = 0x2129, WBGLOG = 0x212A, TM = 0x212C, TS = 0x212D, TMW = 0x212E, CGWSEL = 0x2130, COLDATA = 0x2132, MPYM = 0x2135,
       WRMPYA = 0x4202, WRMPYB = 0x4203, WRDIVL = 0x4204, WRDIVB = 0x4206, MDMAEN = 0x420B, RDDIVL = 0x4214, RDMPYL = 0x4216 };
#define DMA_MODE(ch)   (u16)(0x4300 + (ch) * 16)        /* and the register that is written, in the high byte */
#define DMA_SOURCE(ch) (u16)(0x4302 + (ch) * 16)
#define DMA_BANK(ch)   (u16)(0x4304 + (ch) * 16)
#define DMA_SIZE(ch)   (u16)(0x4305 + (ch) * 16)
#define HDMA_BANK(ch)  (u16)(0x4307 + (ch) * 16)        /* of the values, when the table holds their addresses */
#define HDMA_NOW(ch)   (u16)(0x4308 + (ch) * 16)        /* a DMA needs it not; the original sets it all the same */
static inline u16 regr16(u16 r) { u8 low = regr8(r); return low | regr8(r + 1) << 8; }

/* ---- memory of the scenery (cfg/ram.d/scene.txt) ---- */
#define CameraX         W16(0x196D)
#define CameraY         W16(0x1973)
#define ScrollY         W16(0x1975)     /* CameraY - 1, as the scroll registers want it */
#define WaterLevel      W16(0x050F)     /* Y of the surface in the level; $8000 = no water here (probably) */
#define KongWaterSpeed  W16(0x0507)     /* a push that the level gives (probably); the scenery goes by faster with it */
#define DmaAndHdma      W16(0x04E4)     /* goes to $420B and $420C: channel 0 starts the sprites' DMA, the others are HDMA */
#define UploadTime      W16(0x1560)     /* how much of the next vertical blank is taken */
#define UploadTimeMax   W16(0x0080)     /* how much there is in this kind of level */
#define UploadQueueEnd  W16(0x155E)
/* own use of each kind of level: set by the level's things and its loader */
#define SceneTime       W16(0x15E2)
#define SceneNow        W16(0x15E4)
#define SceneWanted     W16(0x15E6)
#define SceneStart      W16(0x15E8)
#define SceneTask       W16(0x15EA)
#define SceneLine       W16(0x15EC)
#define BackX           W16(0x1B77)     /* place of the layer that moves by itself */
#define BackY           W16(0x1B79)
#define SpotX           W16(0x0088)     /* arguments of the round window */
#define SpotY           W16(0x008A)
#define LevelsKind      W16(0x075C)
#define SetupProgram    W16(0x0761)     /* index into $B38012 */
#define HdmaProgram     W16(0x0763)     /* index into $B38044 */
#define NmiCount        W8(0x005A)

enum { SINE = 0xB9F278 /* a full turn of 256 words, 256 = 1 */ };
static inline u16 sine(u16 byte_offset) { return rom16(SINE + (byte_offset & 0x1FE)); }

/* ---- small things all of them use ---- */
static inline void scroll(u16 r, u16 v)       { reg8(r, v & 0xFF); reg8(r, v >> 8); }
static inline void scroll_low(u16 r, u16 v)   { reg8(r, v & 0xFF); reg8(r, 0); }         /* the picture is 256 lines or points wide here: the high byte does not matter */
static inline void scroll_twice(u16 r, u16 v) { reg8(r, v & 0xFF); reg8(r, v & 0xFF); }  /* the same, with the low byte in place of a 0 */
static inline void picture_on(void)           { reg8(INIDISP, Brightness); }
static inline void start_dma(void)            { ASSUME(!(DmaAndHdma & 0xFE)); reg16(MDMAEN, DmaAndHdma); }      /* only channel 0 is prepared; the others belong to HDMA */
/* an entry of an HDMA table that holds addresses: lines, address of the values */
static inline void lines_at(u16 table, u8 lines, u16 values) { W8(table) = lines; W16(table + 1) = values; }
static inline void fill(u16 at, int words, u16 v) { for (; words > 0; words--, at += 2) W16(at) = v; }
/* size bytes to VRAM, now */
static inline void dma_to_vram(u16 vram, u16 source, u8 bank, u16 size)
{
    reg16(VMADDL, vram);
    reg16(DMA_SOURCE(0), source); reg16(HDMA_NOW(0), source);
    reg16(DMA_SIZE(0), size);
    reg16(DMA_MODE(0), 0x1801);
    reg8(DMA_BANK(0), bank);
    reg8(MDMAEN, 1);
}

/* ---- the world's ---- */
/* $B78012: size bytes to VRAM in the next vertical blank. False = no room in it, try again in the next frame.
 * Quirk: the original counts the carry its caller happens to have as time taken; so it is an argument here. */
static inline bool queue_upload(u16 source, u16 bank, u16 size, u16 vram, bool carry)
{
    ASSUME(UploadQueueEnd <= 0x78 && !(UploadQueueEnd & 7));
    Tmp1A = source; Tmp1C = bank; W16(0x1D) = size;
    cpu.a = vram; cpu.c = carry;
    original(0xB78012, RTL);
    return !cpu.c;
}
static inline void play_sound(u16 sound) { cpu.a = sound; original(0xB28012, RTL); }

/* c/scene_upload.c */
void send_uploads(void);                /* $B3D843 */
void scroll_lake(void);                 /* $B38158: the lake's three layers */
u16  spot_sides(void);                  /* left and right side of the round window around SpotX, as $2126/$2127 want them */
bool place_spot(void);                  /* $B3D257: the round window at SpotX, SpotY; the carry it leaves */
/* c/scene_setup.c */
void make_scene(void);                  /* $B3E0C6 */
void upload_now(u16 source, u16 bank, u16 size);        /* $B38093 */
/* what the loader and a level's frame call */
void set_up_scene(void);                /* $B38000: setup program, the level's map to $7F0000 */
void begin_scene(void);                 /* $B38003: first picture, HDMA program */
void find_map_size(void);               /* $B38009: -> $15FA, $15FC */
void begin_trunk(void);                 /* $B3800C */
bool send_waterfall_column(void);       /* $B38609; true: the original leaves DB = $B3 */
/* the scenery of one kind of level, called by its frame in c/scene_frames.c. carry: see queue_upload() */
void watch_surface(void);               /* $B3CADC: a Kong falls into the water or comes out */
void ripple_lake(void), ripple_river(void), ripple_pool(void), bend_woods(void), run_waterfall(void);
void change_block(void), open_tree(void), open_door(void), run_belts(void), run_pipes(void), run_tree_house(void);
bool fade_mill(bool carry);             /* true: DB has become $B3 */
void find_weather(u16 x);
void run_snow(bool carry);
void run_reef_light(void), choose_lamp(void), swing_lamp(void);
bool spot_on_boss(void);                /* $B3D23C: place_spot() around BackX, BackY; the carry it leaves */
void bend_stem(bool carry);
void run_laboratory(void), run_liquid(void), draw_beam(void), run_castle(void), run_floor(void);
bool draw_reef_boss(void);
/* The engine's loop over the objects ($BB85C1) stays the original's code. What it may rely on, asked here where the objects are run and not at a frame's head (there
 * the comparison's junk lies in what the frame writes before it reads):
 * - each object that is alive has a routine that the game gives to a block, and its bank in both bytes (the loop pushes them and "returns" there):
 *   object_routine_exists() of c/engine.h;
 * - where that routine is its type's, the state (+38) is one that the routine has: screen_object_is_sane() of c/screens.h reads the number of states from the routine's
 *   `jmp (list,x)`; for the types without such a start it asks nothing.
 * With another value the loop runs what is no code, and the original's code and the C then differ by what lies on the stack below them. */
#include "screens.h"
static inline bool object_can_run(u16 o)
{
    if (OBJ_TYPE(o) == 0) return true;
    if (W8(o + 4) != W8(o + 5) || !object_routine_exists(OBJ_ROUTINE(o), W8(o + 5))) return false;
    u16 type = OBJ_TYPE(o);
    if (type % 4 || type >= 4 * TYPE_COUNT || OBJ_ROUTINE(o) != type_routine(type) || W8(o + 5) != type_bank(type)) return true;
    return screen_object_is_sane(o);
}
static inline bool objects_have_routines(void)
{
    for (u16 o = OBJECTS_FIRST; o < OBJECTS_END; o += OBJECT_SIZE)
        if (OBJ_TYPE(o) != 0 && (W8(o + 4) != W8(o + 5) || !object_routine_exists(OBJ_ROUTINE(o), W8(o + 5)))) return false;
    return true;
}
/* for the map and its screens. In a level the question about the state is wrong in real calls of the comparison and never in play (levels 31, 34, 75: blocks of
 * types $0054 and $03C4 with states like $73B9 and $A3ED): the comparison's junk in the state of a thing that the level has just made. So a level's frame asks
 * for the routines only; the state is asked at the object's turn, in engine's loop. */
static inline void ask_objects(void) { for (u16 o = OBJECTS_FIRST; o < OBJECTS_END; o += OBJECT_SIZE) ASSUME(object_can_run(o)); }
/* The loop is engine's C (run_all_objects(), c/engine_run.c), which asks for each object at its turn. Called as original(0xBB85C1) the frame's side of a comparison had
 * none of those questions, and an invented state then ran what is no code. back: the address behind the frame's own `jsl $BB85C1`; it lies on the stack while the
 * objects run, and what is no code reads it. false: the level was left from in there; its C has said where the frame ends (leave_to()), and the frame must do nothing more. */
static inline bool run_objects_checked(u32 back)  { ask_objects(); return run_all_objects(back); }
static inline bool run_objects_of_level(u32 back) { ASSUME(objects_have_routines()); return run_all_objects(back); }

/* What a level's frame may rely on besides. Each line is here because an invented value made the original's code and the C differ, in code that the frame calls and that
 * is not this area's; where the C of that code has the same ASSUME it is named. All of it holds in every real call (docs/scene.md, Checked by).
 * - The level's grid has at most 192 squares: find_map_size() (c/scene_setup.c) takes columns and rows from the ten shapes of $B3DB31, which give 120, 128 or 192.
 *   spawn_from_level() (c/engine_level.c) reads the square's list at $15FE + 2 * square through the data bank. Seen: $1600 columns, level 71, another place in $F2.
 * - The table of the groups' lists lies where pack_groups() (c/world_things.c) puts it, between $4180 and $6580 of bank $7E (0: no level was sorted yet). Seen: $FFEC,
 *   level 47: the original reads on in bank $7F, the C of c/engine_level.c at the start of $7E.
 * NOT asked here. With these values the objects' code reads the stack page or runs what is no code. engine's loop asks for the first at each object's turn
 * (run_all_objects() above), and with the frame's true return address on the stack the rest reads the same bytes on both sides. The first three were asked here, at the
 * frame's head: wrong in real calls of the comparison (levels 35 and 71; 47 and 56; 30) and never in play with all C in place (the same levels). Probably the
 * comparison's junk: it is planted where the original writes before it reads, and the frame's code writes all three.
 * - A state (+38) that the object's type does not have: the jump through the type's table of states leaves the table. Seen: a Kong's $78 and $0236 (120 states,
 *   c/kong.h), levels 56 and 43, "brk executed at $B80007"; state $0B in level 34.
 *   Asked before the loop instead (as ask_objects()) it is wrong in real calls, too: levels 31, 34, 75 (see run_objects_of_level()).
 * - The routine after an animation's step (+48) that is none of bank $B9's (is_after_step_routine(), c/engine_anim.c). Seen: $B96B for $B960, level 43: "more
 *   hardware writes than can be kept at $B62023".
 * - The Kong's data ($04FB, $04FF) outside low memory (is_data(), c/kong.h): the original reads them through the data bank $80. Seen: $2114, a register there,
 *   levels 26 and 37.
 * - A pointer to an object that points into the stack page (not tried here: one thing's own variable). Seen: the thrower of the throwing game, $1BB9 = $0178, level 33. */
#define LEVEL_IS_SANE() do { \
    ASSUME(objects_have_routines()); \
    ASSUME(W16(0x15FA) < 0x100 && W16(0x15FC) < 0x100 && W16(0x15FA) * W16(0x15FC) <= 192); \
    ASSUME(W16(0x1780) == 0 || (W16(0x1780) >= 0x4180 && W16(0x1780) <= 0x6580 - 0x40)); \
} while (0)

#endif
