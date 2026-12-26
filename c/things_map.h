/* c/things_map.c, things_place.c, things_scene.c: what moves on the map and in the screens inside places of it. Memory: names as in c/map.h, which cannot be read here because
 * it has its own functions with the names of c/things.h. */
#ifndef THINGS_MAP_H
#define THINGS_MAP_H
#include "things.h"
#include "world.h"

#define ScreenFlags   W16(0x1C35)
enum { SCREEN_LEAVES_NOW = 0x0100 };           /* the map is being left: no more input */
#define ScreenWait    W16(0x1C39)
#define ScreenNumber  W16(0x05E3)
#define MapArea       W16(0x05E5)              /* 0 = the whole map, 1..8 */
#define MapPlace      W16(0x05E7)              /* place on it that the Kongs stand on; 0 = under way */
#define WholeMapPart  W16(0x05EB)              /* 0-3: which vehicle (probably); 3 flies */
#define StartX        W16(0x05ED)              /* where they come out again */
#define StartY        W16(0x05EF)
#define MapFlags      W16(0x05FB)
#define MapFlags2     W16(0x05FD)
#define BoatFlags     W16(0x0611)
#define DmaAndHdma    W16(0x04E4)
#define Fading        W16(0x04EC)              /* brightness, and in the high byte how it changes */
enum { FADE_OUT = 0x820F };
#define KongWasX      W16(0x1C41)
#define KongWasY      W16(0x1C57)
#define SecretStep    W16(0x1C45)              /* MenuRight elsewhere */
#define StateBefore   W16(0x1C71)
#define WantedAngle   W16(0x1C81)
#define BounceSpeed   W16(0x1C85)
#define ScreenSteps   W16(0x1C7F)
#define Wake          W16(0x1C8F)              /* object: the trail of foam */
#define TrailLeft     W16(0x1C9D)              /* how much of the first Kong's trail is only his first place: probably */
#define PlaceLeft     W16(0x04A6)
#define PlaceRight    W16(0x04A8)
/* $7EA222: the vehicle's place before the move; $7EA228: 8 dots of foam, X and Y; $7EA248: their pictures; $7EA258: where the first Kong was, 6 bytes for each of 41 frames:
 * angle, X, Y. The second one goes the same way */
#define BeforeX       W16(0xA222)
#define BeforeY       W16(0xA224)
enum { DOTS = 0xA228, DOT_LOOKS = 0xA248, TRAIL = 0xA258, TRAIL_STEP = 6, TRAIL_END = 0xA348 };

static inline u16 own(u16 at) { return word_after(ConstantsBank, ((u32)ConstantsBank << 16 | Constants) + (u32)at); }        /* lda [$6A],y: the numbers of its kind */
static inline bool active(u16 o) { return o == ActiveKong; }
static inline u16 signed_byte(u8 v) { return (s8)v; }
/* sounds through the other entries of bank $B2 */
static inline void play_sound_2(u16 sound)      { cpu.a = sound; original(0xB28018, RTL); }
static inline void change_sound(u16 sound)      { cpu.a = sound; original(0xB2801E, RTL); }    /* a running one gets faster or slower (probably) */
static inline void set_sound_speed(u16 n)       { cpu.a = n; original(0xB28021, RTL); }        /* probably */
/* the map (area scene) */
/* what these rely on (c/map_walk.c says the same of its routines): one of the nine records of an area, the two Kongs, a path that exists */
#define AreaRecord    W16(0x1C3F)
#define AreaPaths     W16(0x1C4F)
static inline void map_is_ready(void)
{
    ASSUME(AreaRecord >= 0xCFCB && AreaRecord <= 0xD01B && (AreaRecord - 0xCFCB) % 10 == 0 && MapArea <= 8);
    ASSUME(AreaPaths == rom16(0xB40000 | (u16)(AreaRecord + 8)));       /* set together with it */
    ASSUME((ActiveKong == 0x0878 && OtherKong == 0x08E6) || (ActiveKong == 0x08E6 && OtherKong == 0x0878));
}
static inline void path_is_there(u16 path)
{
    map_is_ready();
    ASSUME(AreaPaths >= 0xCF00 && (path & 0x3F) != 0 && (path & 0x3F) < 0x20);
    u8 end = rom8(0xB40000 + (u16)(AreaPaths + ((path & 0x3F) - 1) * 6 + (path >> 6 & 1)));
    ASSUME((end & 0x80) || (end & 0x3F) < 0x20);
}
static inline void go_direction_(u16 direction) { map_is_ready(); ASSUME(MapPlace < 0x20); cpu.a = direction; original(0xB4800F, RTL); }
static inline void take_path_(u16 path)         { path_is_there(path); cpu.a = path; original(0xB48012, RTL); }
static inline bool path_open(u16 path)          { path_is_there(path); cpu.a = path; original(0xB48015, RTL); return cpu.c; }
static inline void find_place_(u16 place)       { map_is_ready(); cpu.a = place; original(0xB48018, RTL); }
static inline void show_name_(u16 place)        { map_is_ready(); cpu.a = place; original(0xB4801B, RTL); }
void remove_and_clear(void);                           /* $B2E53B */
void leave_by_air(void);                               /* $B2CDFC, c/things_map.c */
void find_colors(u16 object);                          /* $B2DF5D: where its palette lies ($46) and where a copy goes to ($42) */
void copy_colors(void);                                /* $B2DF82 */
void set_sprite_size(u16 oam);                         /* $B2E329: large */
bool is_near(u16 o, u16 thing, u16 size);              /* $B2E3F2: in both directions */
u16  place_on_shelf(u16 o, u16 n);                     /* $B2D82F: Y; X in Tmp20 */
u16  map_tile(u16 x, u16 y);                           /* $B2D0EC: what kind of place it is on the whole map */
#endif
