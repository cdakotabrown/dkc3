/* A level is loaded: its header, the steps of loading, what is special about some levels, checkpoints, music. $BB97AE-$BBA3D5. docs/world.md */
#include "world.h"
#include "kernel.h"
#include "scene.h"

/* ---- the header, a copy of what stands in bank $FD ---- */
enum { HEADER = LEVEL_HEADER, HEADERS = 0xFD0000 };
#define KIND_LEVEL 1
#define KIND_BONUS 2
#define Entrance         W16(0x05B7)   /* 0 = the beginning, 1 = the checkpoint, others by exits */
#define StepsByStart     W16(0x0767)   /* index into $BB9B60: who stands at the beginning */
#define Speciality       W16(0x0760)   /* index into $BB9C06; bit 7: before the scenery is made, not after it */
#define GameProgress     W16(0x05E5)   /* probably */
#define ModeFlags        W16(0x053B)   /* 1 the harder game (probably), 8000 ... */
#define TransparentSet   W16(0x1B57)

static u16 entrance_and_level(void) { return Entrance << 8 | LevelNumber; }

/* $BB97AE, $BB97B1 (to another place than HEADER): `which` is entrance << 8 | level. False: there is no such level.
 * First part: kind, two more bytes for a bonus level, address of the shared part, ..., then 5 bytes for each entrance ($FF = the end), then for kind 1 a list of words up to one
 * with bit 15: the exits. */
bool read_level_header(u16 which, u16 to)
{
#define TO16(field) W16((u16)(to + (field)))
#define TO8(field)  W8((u16)(to + (field)))
#define NEXT8       rom8(HEADERS + y++)
#define NEXT16      (y += 2, rom16(HEADERS + (u16)(y - 2)))
    ASSUME(to >= 0x0100 && to < 0x1F00);                /* a place in the main memory, not in the scratch used here. Nobody seems to ask for another than HEADER */
    Tmp1C = which;
    Tmp1A = which >> 8;
    u16 y = rom16(HEADERS + (which & 0xFF) * 2);
    u16 kind = TO16(0x00) = NEXT16;
    if (kind == 0) return false;
    if (kind == KIND_BONUS) TO16(0x02) = NEXT16;
    TO16(0x09) = NEXT8;
    if (kind == KIND_BONUS && (ModeFlags & 1)) TO16(0x09) += 0x2A;
    u16 shared = Tmp1E = NEXT16;
    Tmp20 = NEXT8;
    TransparentSet = NEXT8;
    TO8(0x33) = NEXT8;                                  /* CameraWays */
    TO16(0x34) = NEXT16;
    TO8(0x04) = NEXT8;                                  /* Speciality */
    TO16(0x37) = NEXT16;                                /* LevelVariant */
    TO16(0x1B) = NEXT16;                                /* LevelFlags2 */
    TO16(0x1D) = y;                                     /* the entrances */

    TO16(0x27) = 0;                                     /* number of the last entrance */
    while (rom8(HEADERS + (u16)(y + 5)) != 0xFF && !(--Tmp1A & 0x8000)) { TO16(0x27)++; y += 5; }

    TO16(0x13) = W8(0x20);
    static const u8 shared_bytes[] = { 0x05, 0x07, 0x0D, 0x0B, 0x25, 0x23, 0x15, 0x17, 0x11 };         /* the order in which the fields come; $11 is the layout */
    for (unsigned i = 0; i < sizeof shared_bytes; i++) TO16(shared_bytes[i]) = rom8(HEADERS + (u16)(shared + i));
    TO16(0x19) = rom16(HEADERS + (u16)(shared + 9));    /* LevelFlags */

    TO8(0x36) = rom8(HEADERS + y);
    TO16(0x1F) = rom16(HEADERS + (u16)(y + 1));
    TO16(0x21) = rom16(HEADERS + (u16)(y + 3));
    for (y += 5; rom8(HEADERS + y) != 0xFF; y += 5) TO16(0x27)++;
    y++;

    for (int i = 0x29; i <= 0x31; i += 2) TO16(i) = 0;
    if (kind == KIND_LEVEL)
        for (u16 field = 0x29; !(rom16(HEADERS + y) & 0x8000); field += 2, y += 2) TO16(field) = rom16(HEADERS + y);

    if (GameProgress == 8 && (W16(0x05FD) & 0x0100) && (u16)(W16(0x05E7) - 3) < 6) {
        TransparentSet = rom8(0xFD54E3 + W16(0x05E7) - 3);
        TO16(0x19) |= 0x8000;
    }
    return true;
#undef TO16
#undef TO8
#undef NEXT8
#undef NEXT16
}
NATIVE(0xBB97B1, read_level_header_to, RTL, C) { cpu.c = !read_level_header(cpu.a, cpu.x); }
NATIVE(0xBB97AE, read_level_header, RTL, C) { cpu.c = !read_level_header(cpu.a, HEADER); }

/* ---- checkpoints ---- */
#define TimeLow          W16(0x0535)   /* the clock of the level, three bytes */
#define TimeHigh         W16(0x0536)
#define SavedEntrance    W16(0x05BB)
#define SavedLevel       W16(0x05BD)
#define SavedStart       W16(0x05BF)
#define SavedAnimal      W16(0x05C1)
#define SavedLetters     W16(0x05C3)   /* of the word KONG, probably */
#define Letters          W16(0x05D7)
#define SavedTimeLow     W16(0x05C5)
#define SavedTimeHigh    W16(0x05C6)
#define AnimalToBe       W16(0x007E)   /* the type of the animal that the Kong is */
#define AnimalRidden     W16(0x007C)

/* $BB9AD3: the level begins again where the checkpoint was */
static void return_to_checkpoint(void)
{
    if (LevelNumber != SavedLevel || Entrance != 0) return;
    Entrance = SavedEntrance;
    AnimalToBe = SavedAnimal;
    AnimalRidden = W16(0x007A) = 0;
    Letters = SavedLetters;
    TimeHigh = SavedTimeHigh;
    TimeLow = SavedTimeLow;
}
NATIVE(0xBB9AD3, return_to_checkpoint, RTS, 0) { return_to_checkpoint(); }

/* $BB9B06 */
void save_checkpoint(void)
{
    W16(0x18E5) = 0x0100;                               /* the clock is shown (probably) */
    Entrance = W16(0x0533) = SavedEntrance = 1;
    SavedLevel = LevelNumber;
    SavedStart = StartLevel;
    SavedAnimal = AnimalRidden == 0 ? AnimalToBe : 0;
    SavedLetters = Letters;
    SavedTimeHigh = TimeHigh;
    SavedTimeLow = TimeLow;
}
NATIVE(0xBB9B06, save_checkpoint, RTL, X | Y) { save_checkpoint(); }

/* ---- other areas' routines ---- */
static void call(u32 address)               { original(address, RTL); }
static u16  spawn_hidden(u16 number)        { cpu.y = number; original(0xBB8F34, RTL); return NewObject; }
static u16  spawn_without_slot(u16 number)  { cpu.y = number; original(0xBB8F12, RTL); return NewObject; }
static u16  spawn_object(u16 number)        { cpu.y = number; original(0xBB8F61, RTL); return NewObject; }
static u16  spawn_with_slots(u16 slots, u16 number) { cpu.a = slots; cpu.y = number; original(0xBB8FA4, RTL); return NewObject; }
static u16  take_palette(u16 palette)       { cpu.a = palette; original(0xBB95C4, RTL); return cpu.a; }
static void take_slot(u16 object)           { cpu.x = object; original(0xBB9503, RTL); }
static void run_object_now(u16 object)      { cpu.y = object; original(0xBBB9B0, RTL); }           /* DB is then the bank of its routine */
static void set_up_kongs(void)              { original(0xB8805D, RTL); }

/* ---- water and wind ---- */
#define WaterMotion      W16(0x0505)   /* 0-4 */
#define WaterLevel       W16(0x050F)   /* Y of the surface; 8000 = no water */
enum { WATER_LEVELS = 0xBBB7BC /* 3 bytes for each level with water: level, index into the next, motion */, WATER_SURFACES = 0xBBB831 };

/* $BBA154: a place in VRAM and the tiles for the particles */
static void load_particle_tiles(void)
{
    clear_memory(0x9882, 0x7E, 0x50);
    W16(0x18AB) = 0;
    take_slot(0x188D);                                  /* no object: the slot's attributes arrive at $18AB */
    reg16(0x4305, 0x00E0);
    reg16(0x2116, W16(0x18AB) << 4);
    reg16(0x4302, rom16(0xC00004));
    reg8(0x4304, rom8(0xC00006));
    reg8(0x4301, 0x18);
    reg8(0x4300, 1);
    reg8(0x420B, 1);
}
NATIVE(0xBBA154, load_particle_tiles, RTS, 0) { load_particle_tiles(); }

/* $BBA0D1 */
static void set_up_water(void)
{
    u32 e = WATER_LEVELS;
    if (LevelNumber != 0) {
        u8 before = LevelNumber - 1;
        while (before >= rom8(e)) e += 3;               /* sorted */
        if (rom8(e) == (u8)(before + 1)) {
            WaterMotion = rom8(e + 2);
            W16(0x0513) = rom16(WATER_SURFACES + rom8(e + 1) * 2);
            W16(0x0515) = rom16(0xBBB7B2 + WaterMotion * 2);
            ASSUME(WaterMotion < 5);                    /* the table's five ways */
            WaterLevel = W16(0x0513);
            load_particle_tiles();
            if (WaterMotion == 4) { W16(0x0507) = 0xFF80; W16(0x0509) = 0xFFFE; }          /* it flows to the left */
            else W16(0x0507) = W16(0x050D) = 0;
            return;
        }
    }
    WaterLevel = 0x8000;
    W16(0x050B) = W16(0x050D) = 0;
}
NATIVE(0xBBA0D1, set_up_water, RTS, Y) { set_up_water(); }

/* ---- music: a number of 6 bits, and in bits 6-7 which part of it ---- */
/* $BBA1F3 */
void play_music(u16 music)
{
    W16(0x3E) = music;
    u8 number = music & 0x3F, part = music >> 6 & 3;
    if (number == W8(0x0008)) { cpu.a = number << 8 | part; original(0xB2800F, RTL); }     /* is playing: only the part */
    else { cpu.a = part << 8 | number; original(0xB2800C, RTL); }
}
NATIVE(0xBBA1F3, play_music, RTL, 0) { play_music(cpu.a); }

/* $BBA19F: a level's: each time the same level music starts again at an entrance, another part of it */
void start_level_music(void)
{
    W16(0x044A) = GameFlags & 0x8000;
    if (GameFlags & 0x8000) return;
    if (LevelKind == KIND_BONUS || LevelKind == 6) return;
    if (LevelKind != KIND_LEVEL) { play_music(W16(0x0765)); return; }
    u16 number = W16(0x0765) & 0x3F, part = 0;
    if (number == W16(0x044C) && Entrance != 0) {
        part = W16(0x044E) + 0x40;
        if (part >= 0x0100) part = 0x40;
    }
    W16(0x044C) = number;
    W16(0x044E) = part;
    play_music(part | number);
}
NATIVE(0xBBA19F, start_level_music, RTL, 0) { start_level_music(); }

/* ---- a hook for each Kong in each frame: whether one is before or behind the scenery ---- */
#define KongHook         W16(0x18B1)
#define KongHookBank     W16(0x18B3)
static void set_hook(u16 address) { KongHook = address; KongHookBank = 0x00BB; }
static void in_front_of_all(u16 o) { OBJ_ATTR(o) |= 0x3000; }
static void behind_some(u16 o)     { OBJ_ATTR(o) = (OBJ_ATTR(o) & 0xCFFF) | 0x2000; }

/* The hooks are the end of a movement program ($B9EE0D), too, and those answer with the carry flag and Y: so both are kept here as the original leaves them. */
static void answer(HookAnswer a) { cpu.y = a.y; cpu.c = a.c; }
HookAnswer no_hook(u16 y, bool c) { return (HookAnswer){ y, c }; }
NATIVE(0xBB9A86, no_hook, RTL, A | X | Y | C) { answer(no_hook(cpu.y, cpu.c)); }

/* $BB9F1F: by X, from a list: before the first number in front, up to the second behind, and so on */
HookAnswer hook_by_x(void)
{
    u32 list = StartLevel != 0x31 ? 0xBB9F68 : LevelNumber == 0x31 ? 0xBB9F72 : LevelNumber == 0x97 ? 0xBB9F7C : 0xBB9F82;
    u16 o = this_object();
    for (; ; list += 4) {
        ASSUME(list < 0xBBA000);                        /* each list ends with a number that is larger than every X */
        if (OBJ_X(o) < rom16(list)) { in_front_of_all(o); break; }
        if (OBJ_X(o) < rom16(list + 2)) { behind_some(o); break; }
    }
    cpu.db = 0xBB;
    return (HookAnswer){ list, 0 };
}
NATIVE(0xBB9F1F, hook_by_x, RTL, Y | C) { answer(hook_by_x()); }

/* $BB9F88: by Y, both Kongs */
HookAnswer hook_by_y(u16 y)
{
    u16 kongs[2] = { ActiveKong, OtherKong };
    ASSUME(is_object(kongs[0]) && is_object(kongs[1]));
    for (int i = 0; i < 2; i++) if (OBJ_Y(kongs[i]) <= 0x02B8) behind_some(kongs[i]); else in_front_of_all(kongs[i]);
    return (HookAnswer){ y, OBJ_Y(OtherKong) <= 0x02B8 };
}
NATIVE(0xBB9F88, hook_by_y, RTL, Y | C) { answer(hook_by_y(cpu.y)); }

/* $BB9FAF: walls with openings. The level has a list ($18AD) of pairs of edges, 4 bytes for each edge: its X, and the address of a list of the Ys of openings (0 = end).
 * Within 72 pixels outside of an edge and at an opening the Kong is drawn behind the wall for one half of the way and before it for the other. */
#define WallList         W16(0x18AD)
#define WallBank         W16(0x18AF)
#define WallFlags        W16(0x18B5)   /* 8000 ground is asked for, 4000 openings everywhere, 2000 does not hold the Kong */
#define WALL_LEFT(i)     W16(0x18B7 + (i) * 2)
#define WALL_RIGHT(i)    W16(0x18C1 + (i) * 2)
/* `lda [$42],y`: the last byte on the bus before the data is the pointer's bank byte from $44. With a list where nothing answers (invented: $B646xx) the original reads
 * that byte twice, here $B6B6, which ends the list (docs/runtime.md, open bus) */
static u16 wall_word(u16 at) { snes.open_bus = W8(0x44); return mem16(((u32)W8(0x44) << 16 | W16(0x42)) + at); }

/* the height at which openings are looked for; false: none. *left: Y and the carry flag as the original leaves them, here and below. */
static bool opening_height(u16 o, u16 *y, HookAnswer *left)
{
    left->c = 0;
    if (WallFlags & 0x8000) {
        /* $B9E027 -> $B9F136 (engine): Y of the ground below the object; the ground leaves the data bank at $B7, and nobody puts it back */
        GroundAnswer g = ask_ground(OBJ_X(o), OBJ_Y(o), o, left->y);
        left->y = g.y;
        if (g.height & 0x8000) { *y = OBJ_Y(o) + 0x50; return true; }
        *y = 0x6300 - g.height;
        return *y >= OBJ_Y(o);
    }
    u16 below = OBJ_GROUND_BELOW(o);
    if (below == 0x8050) { *y = OBJ_Y(o) + 0x50; return true; }
    *y = OBJ_GROUND_Y(o);
    left->c = 1;
    return below < 0x8050 && below != 0x4000;
}
/* true: the Kong is in front, and that is all */
static bool pass_through_opening(u16 o, HookAnswer *left)
{
    u16 x = OBJ_X(o), at = 0, edge, outside;
    if (!(WallFlags & 0x4000)) {
        u16 y;
        if (!opening_height(o, &y, left)) return false;
        W16(0x3E) = y - 0x20;
        W16(0x40) = W16(0x3E) + 0xA0;
        left->c = W16(0x3E) > 0xFF5F;
    }
    /* The list's bank is a constant of the only code that sets this hook: $BB9C75 writes $9FAF to $18B1 and $00FD to $18AF (read_walls()). With another
     * one (invented: $89) the openings are read where nothing answers. WallList itself is not asked: the game's own lists lie below $8000, too. */
    ASSUME(WallBank == 0x00FD);
    W16(0x42) = WallList; W16(0x44) = WallBank;
    for (;; at += 4) {
        left->y = at;
        edge = wall_word(at);                           /* left */
        if (edge & 0x8000) return false;
        left->c = 1;
        if (edge >= x) { outside = edge - 0x48; if (outside >= x) return false; left->c = 0; break; }
        left->y = at += 4;
        edge = wall_word(at);
        if (edge >= x) return false;                    /* inside */
        outside = edge + 0x48;
        if (outside >= x) break;
        left->c = 0;
    }
    Tmp1A = outside; Tmp1C = edge;
    if (!(WallFlags & 0x4000)) {
        W16(0x42) = wall_word(at + 2);
        for (u16 i = 0; ; i += 2) {
            left->y = i;
            u16 opening = wall_word(i);
            if (opening == 0) return false;
            left->c = opening >= W16(0x3E);
            if (!left->c) return false;
            if (opening < W16(0x40)) break;
        }
    }
    bool before_middle = (u16)(outside + edge) >> 1 >= x;
    W16(0x3A) = W16(0x3A) >> 1 | before_middle << 15;
    left->c = edge >= outside;
    if (((u16)(edge - outside) ^ W16(0x3A)) & 0x8000) { in_front_of_all(o); OBJ_ORDER(o) |= 0x0040; return true; }
    behind_some(o);
    OBJ_ORDER(o) &= ~0x0040;
    return false;
}
/* a Kong behind the wall that is in the air stays between its edges */
static void stay_between_walls(u16 o, HookAnswer *left)
{
    if (WallFlags & 0x2000) return;
    left->c = 1;
    if ((OBJ_ATTR(o) & 0x3000) == 0x3000) return;
    if (OBJ_GROUND_BELOW(o) < 0x4000) { left->c = 0; return; }
    if (o == W16(0x186B)) return;
    u16 before = OBJ_X_BEFORE(o), limit;
    int i = 0;
    while (before >= WALL_RIGHT(i)) { i++; ASSUME(i < 5); }     /* what is left of the five is filled with FFFF */
    left->y = 2 * i;
    left->c = 0;
    if (before < WALL_LEFT(i)) return;
    limit = WALL_RIGHT(i) - 0x24;
    if (limit < OBJ_X(o)) {
        if (limit < before) { OBJ_X(o)--; return; }
        left->c = 1;
    } else {
        limit = WALL_LEFT(i) + 0x24;
        if (limit < OBJ_X(o)) return;
        left->c = limit >= before;
        if (limit > before) { OBJ_X(o)++; return; }
    }
    OBJ_X(o) = limit;
    OBJ_XSPEED(o) = 0;
}
HookAnswer hook_walls(u16 y, bool c)
{
    u16 o = this_object();
    HookAnswer left = { y, c };
    if (!pass_through_opening(o, &left)) stay_between_walls(o, &left);
    return left;
}
NATIVE(0xBB9FAF, hook_walls, RTL, Y | C) { answer(hook_walls(cpu.y, cpu.c)); }

HookAnswer run_level_hook(u16 y, bool c)
{
    switch (KongHook) {
    case 0x9A86: return no_hook(y, c);
    case 0x9F1F: return hook_by_x();
    case 0x9F88: return hook_by_y(y);
    case 0x9FAF: return hook_walls(y, c);
    }
    ASSUME(!"set_hook() sets only these four");
    return no_hook(y, c);
}

/* ---- who stands at the beginning, $BB9B60 ---- */
static void kong_comes(u16 how)
{
    set_up_kongs();
    u16 o = ActiveKong;
    OBJ_5C(o) = how + Entrance;
    OBJ_STATE(o) = 0x75;
    run_object_now(o);
}
static void set_up_players(u16 step)
{
    switch (step) {
    case 0: break;
    case 1: set_up_kongs(); break;
    case 2: call(0x808057); break;
    case 3: ActiveKong = spawn_hidden(0x031C); break;
    case 4: W16(0x1C4D) = spawn_with_slots(5, 0x0336); ActiveKong = spawn_object(0x0332); break;
    case 5: AnimalToBe = 0x0234; AnimalRidden = 0; set_up_kongs(); break;
    case 6: kong_comes(0x08); break;
    case 7: kong_comes(0x0B); break;
    case 8: kong_comes(0x0D); break;
    default: ASSUME(!"a step of the table");
    }
}

/* ---- what is special, $BB9C06 ---- */
static void water_and_music(void) { set_up_water(); start_level_music(); }
static void copy_to_layer(u16 vram, u32 source, u16 size)
{
    reg16(0x2116, vram);
    for (u16 i = 0; i < size; i += 2) reg16(0x2118, rom16(source + i));
}
static void read_walls(void)
{
    WallList = W16(0x42) = rom16(0xFD16C1 + LevelVariant);
    WallBank = W16(0x44) = 0x00FD;
    int i = 0;
    u16 at = 0, left;
    for (; !((left = wall_word(at)) & 0x8000); at += 8, i++) {
        ASSUME(i < 5);                                  /* so many the table has room for */
        WALL_LEFT(i) = left;
        WALL_RIGHT(i) = wall_word(at + 4);
    }
    do { WALL_LEFT(i) = WALL_RIGHT(i) = left; i++; } while (i < 5);
}
static void object_of_variant(void) { if (rom16(0xFF5F52 + LevelVariant) != 0) run_object_now(spawn_hidden(0x0070)); }

/* $BB9E2C: the tiles of one object, 2 rows, with nothing in between */
static u16 words_to_vram(u16 from, int count) { for (; count > 0; count--, from += 2) reg16(0x2118, rom16(0xC079A6 + from)); return from; }
static void zeros_to_vram(int count) { for (; count > 0; count--) reg16(0x2118, 0); }
static void load_large_tiles(u16 attributes)
{
    u16 vram = W16(0x42) = (attributes & 0x01E0) << 4;
    reg16(0x2116, vram);
    u16 from = words_to_vram(0, 0x30);
    zeros_to_vram(0x10);
    from = words_to_vram(from, 0x10);
    reg16(0x2116, vram + 0x0100);
    words_to_vram(from, 0x20);
    words_to_vram(0x40, 0x10);
    zeros_to_vram(0x10);
}
NATIVE(0xBB9E2C, load_large_tiles, RTS, 0) { load_large_tiles(cpu.a); }

/* $BB9D92: something follows the Kongs up a level (probably): the camera begins at a height from the object's list, by the entrance */
static void set_up_chase(void)
{
    u16 o = spawn_hidden(0x002A + (LevelVariant & 0xFF) * 2);
    take_slot(o);
    OBJ_ATTR(NewObject) = (OBJ_ATTR(NewObject) & ~ATTR_PALETTE) | (take_palette(0x1C) & ATTR_PALETTE);
    load_large_tiles(OBJ_ATTR(NewObject));
    CameraX = OBJ_X(ActiveKong) - 0x80;
    o = NewObject;
    Tmp1A = OBJ_4E(o); Tmp1C = 0x00FF;
    W16(0x189F) = CameraY = rom16(0xFF0000 | (u16)(OBJ_4E(o) + Entrance * 2)) - 0xE0;
    W16(0x18A1) = 0;
    run_object_now(o);
    o = NewObject;
    u16 distance = W16(0x189F) - OBJ_Y(o) + 0x0100;
    if (distance < OBJ_5E(o)) OBJ_5E(o) = distance;
    OBJ_64(o) = 0x3C;
    GameFlags |= 0x0020;
    W16(0x0474) |= 0x2000;
    W16(0x04A6) = W16(0x04A8) = 0x7C00;
    W16(0x04AA) = W16(0x04AE) = 0;
    W16(0x04AC) = 0xAC00;
}
static void set_up_race(void)
{
    W16(0x06D8) = 0xFFFF;                               /* the first place in VRAM is taken */
    copy_to_layer(0x0000, 0xFC3720, 0x01E0);
    spawn_hidden(0x028A);
    W16(0x0533) = 0;
    if (Entrance > 1) { TimeHigh = W16(0x0539); TimeLow = W16(0x0538); }        /* the clock goes on */
    else {
        if (Entrance == 0) TimeLow = TimeHigh = 0;
        W16(0x18E5) = 0x0100;
    }
    if (Entrance == 4) TimeHigh = 0x0959;
}
static void set_up_speciality(u16 number)
{
    switch (number) {
    case 0x00: break;
    case 0x01:
        load_picture_set(W16(0x054B) != 0 ? 3 : W16(0x05B5) != 0 ? 2 : 1);
        set_up_water();
        cpu.a = 0x057C; original(0xB28018, RTL);
        return;                                         /* the only one with other music */
    case 0x02: load_picture_set(4); break;
    case 0x03: if (Entrance < 2) W16(0x04C2) = 0xFFFF; W16(0x054F) = Entrance >> 1; break;
    case 0x04: set_hook(0x9FAF); read_walls(); object_of_variant(); break;
    case 0x05: set_hook(0x9F88); spawn_hidden(0x0382); break;
    case 0x06: set_up_race(); break;
    case 0x07:
        run_object_now(spawn_hidden(LevelNumber == 0x2E ? 0x5A : LevelNumber == 0x72 ? 0x5C : 0x5E));
        begin_trunk();
        /* fall through */
    case 0x12: W16(0x00AC) = 4; set_hook(0x9F1F); break;
    case 0x08: case 0x11: if (Entrance < 2) W16(0x054F) = 0; break;
    case 0x09: copy_to_layer(0x0400, 0xFC3020, 0x0800); break;
    case 0x0A: set_up_chase(); break;
    case 0x0B: W16(0x00AC) = 4; break;
    case 0x0C: W16(0x051F) = 4; break;
    case 0x0D: object_of_variant(); break;
    case 0x0E: spawn_hidden(0x0304); OBJ_X(NewObject) = OBJ_X(ActiveKong) + 0x0380; break;
    case 0x0F: spawn_hidden(0x031E); OBJ_X(NewObject) = OBJ_X(ActiveKong) + 0x0100; break;
    case 0x10: if (Entrance < 2) W16(0x054F) = W16(0x0551) = 0; break;
    case 0x13: load_picture_set(0x0B); spawn_without_slot(0x01BC); break;
    case 0x14: load_picture_set(0x0B); spawn_with_slots(3, 0x01BE); break;
    case 0x15: spawn_without_slot(0x01CE); break;
    default: ASSUME(!"a step of the table");
    }
    water_and_music();
}

/* ---- loading ---- */

/* $BB9A87: colours of the bonus level's barrel (probably) */
static void choose_bonus_palette(void)
{
    u16 attributes = W16(0x00B6), kind = W16(0x075E) & 7;
    bool harder = ModeFlags & 1;
    if (LevelKind == KIND_BONUS && (kind > 3 || (kind == 3 && harder)))
        attributes = (take_palette(kind == 3 ? 0x37 : harder ? 0x36 : 0x24) & ATTR_PALETTE) | 0x01E0;
    W16(0x18F7) = W16(0x18F9) = W16(0x18FB) = W16(0x18FD) = attributes;
}
NATIVE(0xBB9A87, choose_bonus_palette, RTS, 0) { choose_bonus_palette(); }

/* $BB9BE6 */
static void choose_wind(void)
{
    if (!(LevelFlags2 & 2)) return;
    bool slow = LevelFlags2 & 8;
    W16(0x0519) = slow ? 8 : 1;
    W16(0x051B) = slow ? 4 : 0x0E;
}
NATIVE(0xBB9BE6, choose_wind, RTS, 0) { choose_wind(); }

/* $BB9957: LevelNumber and Entrance say which. The picture is off, and nothing here waits for a frame. */
void load_level(void)
{
    screen_off();
    call(0x808009);
    call(0x80801B);                                     /* VRAM (probably) */
    call(0x80800C);
    FrameCount = 0;
    clear_memory(0xA15A, 0x7E, 0x0660);
    call(0xB2802A);
    GameFlags &= 0xD080;
    GameFlags2 &= ~0x0006;
    W16(0x06F4) = W16(0x06F6) = 0xFFFF;
    W16(0x00AA) = 0xFFF9;
    W16(0x00AC) = 5;
    set_hook(0x9A86);
    if (GameFlags & 0x8000) { W16(0x18CB) = 0; W16(0x05D5) = 5; }           /* a demonstration has its own bananas and lives */
    return_to_checkpoint();
    read_level_header(entrance_and_level(), HEADER);
    set_layout(W16(0x076D));
    sort_things();
    set_up_scene();
    place_bananas();
    bool counts = LevelKind == KIND_LEVEL || LevelKind == 3;
    if (counts) {
        StartLevel = LevelNumber;
        if (Entrance == 0 && (ModeFlags & 0x8000)) GameFlags |= 0x4000;
    }
    make_sprite_colors();
    W16(0x00B4) = (take_palette(0x000F) | 0x3000) + 0x01E0;      /* attributes of the status display: the last tiles */
    W16(0x00B6) = (W16(0x00B4) & 0x0E00) | 0x01E0;
    choose_bonus_palette();
    W16(0x18D1) = W16(0x05D5);
    W16(0x18D3) = 0;
    if (counts) W16(0x18D5) = W16(0x18CF) = 0x78;       /* shown for two seconds */
    call(0xBB8EFD);
    cpu.a = W16(0x05B5); call(0xB8805A);
    set_up_players(StepsByStart);
    set_up_camera();
    if (Speciality & 0x80) set_up_speciality(Speciality & 0x7F);
    begin_scene();
    send_uploads();
    choose_wind();
    if (!(Speciality & 0x80)) set_up_speciality(Speciality & 0xFF);
    W16(0x00F8) = LevelFlags & 0x0800;
    call(0x80808A);
}
NATIVE(0xBB9957, load_level, RTL, 0) { load_level(); }
