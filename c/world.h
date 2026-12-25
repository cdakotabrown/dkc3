/* The world of a level: ground, camera, map, pictures, bananas, loading. Owner: area world. docs/world.md
 *   world_ground.c   how high the ground is ($B7C766)          world_camera.c   the camera and its zones ($B7D4B1)
 *   world_draw.c     objects into the sprite buffer ($B78000)  world_map.c      strips of the map for VRAM ($B7B618) */
#ifndef WORLD_H
#define WORLD_H
#include "game.h"
#include "object.h"

/* ---- the level's header, copied from bank $FD ($BB97AE) ---- */
#define CameraWays       W8(0x078F)    /* low half: how it follows, sideways ($B7D97F) and up and down ($B7D98D) */

#define LevelVariant     W16(0x0793)   /* index for area scene ($B3869B), from the header */
#define LevelKind        W16(0x075C)   /* 1 = level, 2 = bonus, 3 and 6 others */

/* ---- pictures, world_draw.c ---- */
#define UploadQueueUsed  W16(0x155E)   /* bytes */
#define UploadUsed       W16(0x1560)   /* the vblank's time that is given away in this frame: bytes, and 50 for each start of a transfer */
#define UploadLimit      W16(0x0080)
enum { UPLOAD_QUEUE = 0x1562 /* 8 bytes each: size, place in VRAM, source, its bank | $8000; bank 0 = the end */, UPLOAD_QUEUE_FULL = 0x70 };
#define SpriteX          W16(0x0088)   /* where the next picture is drawn; scratch */
#define SpriteY          W16(0x008A)
enum { PICTURES = 0xBC8000 /* 5 bytes for each: address, bank, 2 bytes for the hit box (probably); the number is an offset in it */, FIRST_WITH_TILES = 0x0673 /* from here on they bring their tiles along */ };
enum { ORDER_COUNT = 29 };             /* of ORDER_LIST */
void sort_objects(void);
void begin_sprites(void);              /* once per frame, before all others */
void draw_level_sprites(void);         /* begin_sprites and everything a level shows */
void draw_screen_sprites(void);
void draw_all_objects(void);
void draw_sprite_at(u16 object, u16 x16, u16 y16);      /* on the screen, 1/16 pixels, + $1000; no object has to be in the list */
void draw_object_at(u16 object, u16 x, u16 y);          /* x, y in the level */
bool place_on_screen(u16 x, u16 y);                     /* sets SpriteX, SpriteY; false: outside */
bool sprite_position(u16 offsets, u16 *position);
bool queue_tiles_for_sprites(u16 tile);                 /* in Tmp1A, Tmp1C: address, bank, number of tiles; false: no time left in this frame */

/* ---- world_status.c, world_particles.c ---- */
void draw_status(u16 palette);
void mark_left_of_screen(u16 y);       /* the sprite at y of the buffer has a negative x */
void run_particles(void);              /* bubbles; each frame of a level with water */

/* ---- world_text.c ---- */
void unpack_texts(u16 number);

/* ---- unpacking and colours, world_unpack.c ---- */
u16  unpack(u16 source, u16 bank, u16 target);          /* to $7F; the length */
void unpack_tile_map(u16 source, u16 bank, u16 target);
void screen_off(void);
void load_registers(u16 set);
void load_tiles(u16 set);
void load_palette(u16 palette, u16 first_color, u16 groups);         /* groups of 4 colours */
void load_palette_2(u16 palette, u16 first_color, u16 groups);       /* from the other table */
void load_palette_from(u16 source, u16 first_color, u16 groups);
void make_sprite_colors(void);
void load_picture_set(u16 set);

/* ---- loading, world_load.c, world_things.c ---- */
enum { LEVEL_HEADER = 0x075C };
bool read_level_header(u16 entrance_and_level, u16 to);  /* false: no such level */
void load_level(void);
void save_checkpoint(void);
void start_level_music(void);
void play_music(u16 music);            /* 6 bits number, 2 bits part */
void sort_things(void);

/* ---- camera, world_camera.c ---- */
#define CameraYLessOne   W16(0x1975)
#define CameraStepY      W16(0x1985)   /* pixels in this frame */
#define CameraStepX      W16(0x1989)
void set_up_camera(void);              /* a level begins */
void update_camera(void);              /* each frame of a level */
void camera_normal(void);              /* the camera set for the Kong on foot, or with an animal */
void shake_sideways(u16 strength, bool negative);       /* 1/256 pixel per frame, halved every 4 frames */
void shake_up_down(u16 strength, bool negative);

/* ---- bananas, world_bananas.c ---- */
void place_bananas(void);              /* a level begins */
void update_bananas(void);             /* each frame: drawn, taken, on their way to the counter */
void banana_from_object(u16 shift);    /* CurObject gives one: it only flies to the counter. shift: x in the low byte, y in the high one, signed */
void show_banana_counter(void);        /* for two seconds at least */

/* ---- the map ---- */
#define CameraX          W16(0x196D)   /* the picture's corner in the level; fraction in the byte before */
#define CameraY          W16(0x1973)
#define MapAddress       W16(0x008C)   /* 24 bits: a word for each block of 32 x 32 pixels: 3FFF its number, 4000 mirrored, 8000 upside down */
#define MapBank          W8(0x008E)
#define MapBankAfter     W8(0x008F)    /* the bank that is set after reading from the map: one with the main memory in its lower half */
#define BlockTiles       W16(0x1967)   /* in MapBank: 32 bytes for each block: 4 x 4 tiles, row after row */
#define LayerVram        W16(0x1969)   /* place of the map's layer */
#define LayoutTiles      W16(0x1B59)   /* bank $B7: list of the layout's tile sets */
#define MapDataBank      W8(0x1B5B)
#define BlockTilesBank   W8(0x1B5C)
#define BlockTerrain     W16(0x0090)   /* 24 bits: 4 bytes for each block, a word for its left and one for its right half */
#define BlockTerrainBank W8(0x0092)
#define BlockCount       W16(0x0094)   /* blocks from this number on are never solid */
#define MapFormat        W16(0x0470)   /* low nibble picks how the map lies, see docs/world.md */

void set_layout(u16 number);
void draw_first_screen(void);          /* and update_camera */
void update_layer(void);               /* each frame: makes the column and the row that come into sight ... */
void update_layer_sideways(void), update_layer_high(void), update_layer_32(void), update_layer_80(void), update_layer_96(void);     /* the same for one format; $B7C731, $B7BE2C, $B7C726, $B7C2A3, $B7C4EA */
void fetch_top_column(void);                    /* $B7B75E */
void leave_by_reason(void);                     /* $BBA211: the level is left as LeaveReason ($195B) says. The last act of a routine: it ends in leave_to() */
void send_layer_column(void);          /* ... and in vblank */
void send_layer_row(void);
void send_top_column(void);

/* ---- ground ----
 * Heights count upwards: height = $6300 - y of the level. So "higher" is larger, and no ground at all is NO_GROUND, which is negative. */
#define PointX           W16(0x001A)   /* the place that is asked for: pixels in the map (level x - $100) */
#define PointY           W16(0x001C)   /* ... y in the level */
#define AskingObject     W16(0x006E)   /* X of the caller, given back at the end */
#define GroundX          W16(0x0096)   /* x in the block, 0-31, mirrored if the block or the shape is */
#define GroundRow        W16(0x0098)   /* height of the block's lower edge, - $6200 */
#define PointBlockX      W16(0x009A)   /* x in the block, 0-31 */
#define GroundWord       W16(0x009C)   /* the word of the map */
#define GroundShape      W16(0x009E)   /* address of the shape's routine */
#define GroundKind       W16(0x00A0)   /* what was found, GROUND_... */
#define GroundKindFirst  W16(0x00A2)   /* the same for the block at the place itself, before looking further down */
#define UndersideY       W16(0x00A4)   /* y of the lower edge of what one is inside of; only some shapes have one, the caller clears it */
#define UndersideKind    W16(0x00A6)   /* its steepness, 8000 = mirrored */
#define GroundRoutine    W16(0x1963)   /* who answers for this level, in bank $B7 */
#define MapGroundRoutine W16(0x1965)   /* ... for the map alone, when GroundRoutine adds platforms or priority */
#define Platform1        W16(0x00CC)   /* objects that are ground: +4C, +4E left and right edge, +50, +52 upper and lower */
#define Platform2        W16(0x00CE)
#define KongsVehicle     W16(0x1B63)   /* the vehicle (type $220) once all Kongs have got in, else 0: a platform carries it, too */
enum { NO_GROUND = 0xFFC0 };
enum {
    GROUND_STEEPNESS = 0x001F,         /* 0 flat - 6 */
    GROUND_STICKY    = 0x0200,         /* probably, as in the game before */
    GROUND_ROPE_END  = 0x0400,
    GROUND_ROPE_ACROSS = 0x0800,       /* a rope one hangs on, probably */
    GROUND_ROPE      = 0x1000,         /* upright */
    GROUND_PLATFORM  = 0x2000,         /* GROUND_OPEN_BELOW and flat */
    GROUND_OPEN_BELOW = 0x4000,        /* one can jump through it from below */
    GROUND_MIRRORED  = 0x8000,         /* goes down to the right */
};
u16 ground_below(u16 x, u16 y, u16 object);     /* x, y in the level; the height or NO_GROUND */
typedef struct { u16 height, y; bool c; } GroundAnswer;        /* all that $B7C766 leaves for its callers: A, Y, the carry */
GroundAnswer ask_ground(u16 x, u16 y, u16 object, u16 y_register);      /* the same with all of it; y_register: what is in Y at the call (some ways leave it there) */
/* The level's hook at $18B1, once a frame for a Kong ($70, LevelHookArg). y, c: Y and the carry before it; the answer: after it. Movement programs hand both on. */
typedef struct { u16 y; bool c; } HookAnswer;
HookAnswer run_level_hook(u16 y, bool c);       /* the one that is set */
HookAnswer no_hook(u16 y, bool c), hook_by_x(void), hook_by_y(u16 y), hook_walls(u16 y, bool c);
#endif
