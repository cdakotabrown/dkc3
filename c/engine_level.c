/* The object engine, part 7: the level's list of things ($BBA647-$BBA8BD, tests $BBA9AC-$BBAA05). docs/objects.md
 * A level has a list in bank $FE (address by level number at $FE0000) of 8 bytes a thing: flags, x, y, kind. Things are numbered from 1 (the
 * "place"); a word for each at $7E6180 says what has become of it. The level is cut into squares of 256 pixels; for each square the table at
 * $15FE points to a list of places at $7E4180 (words, 0 ends it). Once a frame the square left of and above the camera's is looked through: a
 * thing that is not made yet, and whose test says that it is near enough, is made. */
#include "game.h"
#include "object.h"
#include "engine.h"
#include "engine_spawn.h"
#include "engine_away.h"
#include "engine_level.h"

enum { LEVEL_LISTS = 0xFE0000, KIND_SCRIPTS = 0xFF0040, SQUARE_LISTS = 0x4180, SPAWN_GROUP = 0x000E, TYPE_GROUP_OTHER = 0x0134 };
#define LevelNumber  W16(0x00C0)
#define ListFlags    W16(0x00EA)      /* addresses in bank $FE of the four columns of the level's list */
#define ListX        W16(0x00EC)
#define ListY        W16(0x00EE)
#define ListKind     W16(0x00F0)
#define Place        W16(0x00F2)      /* the place that is looked at */
#define TestX        W16(0x0088)
#define TestY        W16(0x008A)
#define CameraX      W16(0x196D)
#define CameraY      W16(0x1973)
#define GridColumns  W16(0x15FA)
/* $15FE: for each square the offset of its list. Read through the caller's data bank, as the original does: only a level's real squares are in RAM. */
#define SquareList(i) mem16(((u32)cpu.db << 16) + 0x15FE + (i))
#define GroupLists   W16(0x1780)      /* address of the table: for each group the address of its list of places */
#define PlaceWas     W16(0x1782)
#define SavedIndex   W16(0x1784)
#define GroupHolder(i) W16(0x1786 + (i))     /* for each group: the object that holds it, or 0 */
#define Tmp1A        W16(0x001A)

/* a word of the list: `column` is one of the four addresses, `index` = (place - 1) * 8 */
static u16 list_word(u16 column, u16 index)
{
    u32 at = (u32)column + index;                     /* no wrap at the bank's end: a place far too high reads bank $FF */
    ASSUME(at < 0x1FFFE);
    return rom16(LEVEL_LISTS + at);
}

/* $BBA9AE: is the thing's place within the margins that bits 4-7 of its flags choose? */
static bool place_in_range(u16 index)
{
    TestX = list_word(ListX, index);
    TestY = list_word(ListY, index);
    return in_range(list_word(ListFlags, index) & 0x00F0);
}

/* table $BBA93E: may the thing be made? By the low 4 bits of its flags (0-12). 0 and 5 never: such things are made by others. */
static bool may_be_made(u16 test, u16 index)
{
    switch (test) {
    case 0: case 5: return false;                                                   /* $BBA9AC */
    case 7:  return (W16(0x194F) & 0x0001) && place_in_range(index);              /* $BBA9BF */
    case 8:  return !(W16(0x053B) & 0x8000) && (W16(0x053B) & 0x4000) && place_in_range(index);      /* $BBA9CA: never seen running */
    case 9:  return !(W16(0x053B) & 0x8000) && place_in_range(index);             /* $BBA9DA */
    case 10: return (W16(0x053B) & 0x8000) && place_in_range(index);              /* $BBA9E5 */
    case 11: return !(W16(0x053B) & 0x0080) && place_in_range(index);             /* $BBA9F0 */
    case 12: return (W16(0x053B) & 0x0080) && place_in_range(index);              /* $BBA9FB */
    default: return place_in_range(index);                                          /* $BBA9AE: 1-4, 6 */
    }
}

/* the block is filled from the list and the kind's script is run; the place then points to the block */
static void fill_from_list(u16 new, u16 index, bool all)
{
    OBJ_X(new) = list_word(ListX, index);
    OBJ_Y(new) = list_word(ListY, index);
    OBJ_ORDER(new) = 0x00EC;
    OBJ_X_FRACTION(new) = 0x8000;
    W16(new + 0x14) = 0x8000;
    if (all) { W16(new + 0x26) = 0xC000; W16(new + 0x24) = 0; W16(new + 0x20) = 0; }
    W16(new + 0x36) = 0; W16(new + 0x3C) = 0; W16(new + 0x3A) = 0; W16(new + 0x28) = 0; W16(new + 0x0C) = 0;
    if (all) W16(new + 0x26) = 0;
    W16(new + 0x06) = 0;
    if (all) W16(new + 0x1E) = 0;
    OBJ_PLACE_FLAGS(new) = list_word(ListFlags, index);
    u16 kind = list_word(ListKind, index);
    ASSUME(kind < 0xFFBF);
    run_spawn_script(0xFF, rom16(KIND_SCRIPTS + kind));
    new = NewObject;
    ASSUME(new < 0x1F00);
    OBJ_PLACE(new) = Place;
    u16 state = Tmp1A = (u16)((Place - 1) * 2);
    W16(PLACE_STATE + state) = ((new ^ W16(PLACE_STATE + state)) & 0x1FFF) ^ W16(PLACE_STATE + state);
}

/* table $BBA992: how the thing is made, by the same 4 bits. False: no free block (or no place for its tiles). */
static bool make_thing(u16 how, u16 index)
{
    ASSUME(how <= 12);
    switch (how) {
    case 0: case 5: return false;                                      /* $BBA9AC */
    case 6:                                                            /* $BBA786: without a place for tiles */
        if (!find_free_object()) return false;
        fill_from_list(NewObject, index, false);
        return true;
    case 4:                                                            /* $BBA7E7: the same, with more fields cleared */
        if (!find_free_object()) return false;
        fill_from_list(NewObject, index, true);
        return true;
    case 3:                                                            /* $BBA853: with two places for tiles in a row */
        if (!find_object_with_slots(2)) return false;
        fill_from_list(NewObject, index, false);
        return true;
    default:                                                           /* $BBA85F: with one place for tiles */
        if (!find_object_with_slot()) return false;
        fill_from_list(NewObject, index, false);
        return true;
    }
}

/* $BBA6B2: one place of a square's list */
static void look_at_place(u16 place)
{
    Place = place;
    u16 state = (u16)((place - 1) * 2), index = (u16)(state * 4);
    u16 group = list_word(ListFlags, index) & 0x1F00;
    if (group != 0) Tmp1A = group;
    if (group == 0 || (W16(PLACE_STATE + state) & 0x8000)) {             /* a thing of its own (or a member whose state says so) */
        PlaceWas = W16(PLACE_STATE + state);
        if (PlaceWas & 0x3FFF) return;                                   /* made already */
        u16 test = list_word(ListFlags, index) & 0x000F;
        ASSUME(test <= 12);
        if (may_be_made(test, index)) make_thing(test, index);
        return;
    }
    /* a member of a group (bits 8-12 of the flags): the first that comes near makes the group's holder (spawn $0E), then all members */
    PlaceWas = W16(PLACE_STATE + state);
    u16 slot = (u16)((Tmp1A >> 8) - 1) * 2;
    ASSUME(slot < 0x40);
    if (GroupHolder(slot) != 0) return;
    u16 test = list_word(ListFlags, index) & 0x000F;
    ASSUME(test <= 12);
    if (!may_be_made(test, index)) return;
    SavedIndex = index;
    if (!find_free_object()) return;
    run_spawn_script_by_number(SPAWN_GROUP);
    if (W16(0x059B) & 0x0100) set_type(NewObject, TYPE_GROUP_OTHER);
    u16 holder = NewObject;
    ASSUME(holder < 0x1F00);
    index = SavedIndex;
    u16 flags = list_word(ListFlags, index);
    OBJ_PLACE_FLAGS(holder) = flags;
    W16(holder + 0x5C) = (flags & 0x1F00) >> 8;
    slot = (u16)(((flags & 0x1F00) >> 8) - 1) * 2;
    ASSUME(slot < 0x40);
    GroupHolder(slot) = NewObject;
    ASSUME(group_table_exists());
    u16 list = W16((u16)(slot + GroupLists));
    for (;; list += 2) {
        ASSUME(list < 0xFFFE);
        u16 member = W16(list);
        if (member == 0) return;
        Place = member;
        state = (u16)((member - 1) * 2); index = (u16)(state * 4);
        PlaceWas = W16(PLACE_STATE + state);
        if (PlaceWas & 0x3FFF) continue;
        u16 how = list_word(ListFlags, index) & 0x000F;
        make_thing(how, index);
    }
}

/* $BBA647 */
void spawn_from_level(void)
{
    u16 list = rom16(LEVEL_LISTS + (u16)(LevelNumber * 2));
    if (list == 0) return;
    ListFlags = list; ListX = list + 2; ListY = list + 4; ListKind = list + 6;
    u16 column = (CameraX >> 8) - 1;
    if (column & 0x8000) column++;
    Tmp1A = column;
    u16 row = (CameraY & 0xFF00) - 0x0100;
    if (row & 0x8000) row += 0x0100;
    reg16(0x4202, row | GridColumns);                 /* the hardware multiplies the level's width in squares by the row */
    regr8(0x4216); regr8(0x4217);
    u16 square = (u16)(((regr8(0x4216) | regr8(0x4217) << 8) + Tmp1A) * 2);
    /* The grid: 192 words at $15FE, a square each (c/world_things.c sorts the level's list into them). The loading sets $15FA and $15FC
     * to the level's width and height in squares of 256 pixels, both below $100 (their product is the squares used), and the camera stays
     * inside the level. With an invented high byte in $15FA (seen: $15FB = $16; it is ORed into the row) the word is none of them. */
    ASSUME(GridColumns < 0x0100 && square < 2 * 192);
    u16 at = SquareList(square);
    if (at == 0) return;
    for (;; at += 2) {
        u16 place = W16(SQUARE_LISTS + at);
        if (place == 0) return;
        look_at_place(place);
    }
}
NATIVE(0xBBA647, spawn_from_level, RTL, 0) { spawn_from_level(); }
