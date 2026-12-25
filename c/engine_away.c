/* The object engine, part 5: objects that have gone too far from the screen ($BBA9AC-$BBABE3). docs/objects.md
 * Every type calls leave_if_away() once a frame. What "too far" means is chosen by the low 4 bits of OBJ_PLACE_FLAGS (the test) and bits 4-7 (the
 * margins: a row of the table $BBA8BE). */
#include "game.h"
#include "object.h"
#include "engine.h"
#include "engine_away.h"

enum { AWAY_MARGINS = 0xBBA8BE, BLOCK_BY_NUMBER = 0xBBAD64, LEVEL_LIST_BANK = 0xFE0000, TYPE_ASLEEP = 0x0260 };
#define TestX    W16(0x0088)      /* the point that is tested */
#define TestY    W16(0x008A)
#define CameraX  W16(0x196D)
#define CameraY  W16(0x1973)
#define ListX    W16(0x00EC)      /* addresses in bank $FE: the X and the Y of the first thing of the level's list (8 bytes each) */
#define ListY    W16(0x00EE)

/* $BBAAD4: is the point within the margins around the screen? Four words: how far left of the camera the range begins and how wide it is, how far
 * above and how high. */
bool in_range(u16 margins)
{
    u32 row = AWAY_MARGINS + margins;
    u16 left = CameraX - rom16(row), top = CameraY - rom16(row + 4);
    if (left >= TestX || (u16)(left + rom16(row + 2)) < TestX) return false;
    if (top >= TestY || (u16)(top + rom16(row + 6)) < TestY) return false;
    return true;
}

/* $BBAA06: the object itself, with the wider margins of its row */
static bool object_in_range(u16 object)
{
    TestX = OBJ_X(object); TestY = OBJ_Y(object);
    return in_range((OBJ_PLACE_FLAGS(object) & 0x00F0) + 8);
}

/* $BBAA32: the place in the level's list that it came from, with the narrower margins */
static bool home_in_range(u16 object)
{
    u16 place = OBJ_PLACE(object);
    ASSUME(place >= 1 && place <= 0x400 && ListX < 0xD000 && ListY < 0xD000);       /* a thing of the list; the lists are shorter */
    TestX = rom16(LEVEL_LIST_BANK + ListX + (place - 1) * 8);
    TestY = rom16(LEVEL_LIST_BANK + ListY + (place - 1) * 8);
    return in_range(OBJ_PLACE_FLAGS(object) & 0x00F0);
}

/* $BBAA53: an object that another one holds (its number is the high byte of the flags): in range itself, or inside the holder's region: bytes +2C,
 * +2D (left, right) and +32, +33 (up, down) of the holder in 8 pixels. If not, the holder forgets it (only the first four of its five are looked at). */
static bool held_in_range(u16 object)
{
    TestX = OBJ_X(object); TestY = OBJ_Y(object);
    if (in_range(8)) return true;
    u8 number = W8(object + 0x0B);
    ASSUME(number <= OBJECT_COUNT);
    u16 holder = rom16(BLOCK_BY_NUMBER + number * 2);
    if (W16(holder + 0x0C) != 0) {
        u16 edge = OBJ_X(holder) - W8(holder + 0x2C) * 8;
        if ((s16)edge < 0 || edge < OBJ_X(object)) {
            if ((u16)(OBJ_X(holder) + W8(holder + 0x2D) * 8) >= OBJ_X(object)) {
                edge = OBJ_Y(holder) - W8(holder + 0x32) * 8;
                if ((s16)edge < 0 || edge < OBJ_Y(object))
                    if ((u16)(OBJ_Y(holder) + W8(holder + 0x33) * 8) >= OBJ_Y(object)) return true;
            }
        }
    }
    for (int i = 0; i < 4; i++)
        if (W16(holder + 0x4C + 2 * i) == object) { W16(holder + 0x4C + 2 * i) = 0; break; }
    return false;
}

/* table $BBA958: the first test, by the low 4 bits of the flags. 0, 13 and 14 have none: such an object is always "away". */
static bool still_here(u16 object, u16 test)
{
    switch (test) {
    case 0: case 13: case 14: return false;
    case 2:  TestX = OBJ_X(object); TestY = OBJ_Y(object); return in_range(0x50);       /* $BBAA1C: the widest margins */
    case 5:  return object_in_range(object);
    case 15: return held_in_range(object);
    default: return object_in_range(object) || home_in_range(object);                  /* $BBAA2C */
    }
}

/* table $BBA978: the second test, when the time away is over: does the object stay as a sleeper (type $260) that wakes up again? */
/* *block: what the test leaves in Y: the object, but the test by regions may leave something else, and the place is then read from there */
static bool stays_asleep(u16 object, u16 test, u16 *block)
{
    *block = object;
    if (test == 2) return home_in_range(object);
    if (test < 14) return false;
    cpu.x = test * 2; cpu.y = object;
    original(0xBBA85F, RTS);                 /* by the level's regions: not C yet */
    *block = cpu.y;
    return cpu.c;
}

/* the time away: the high byte of OBJ_AWAY counts down from the low byte, a frame at a time. True: it is over. */
static bool away_too_long(u16 object, bool here)
{
    if (here) {
        if (OBJ_AWAY_TIME(object) != 0) W8(object + 0x0D) = W8(object + 0x0C);
        return false;
    }
    if (OBJ_AWAY_TIME(object) < 0x0100) return true;
    OBJ_AWAY_TIME(object) -= 0x0100;
    return false;
}

/* $BBAB52: removes the object being run when it has been away from the screen for longer than it may. True: it is gone (or asleep): the type's
 * routine must stop there.
 * An object of the level's list whose flags have bits $1F00 is only tested once its place is marked as gone ($8000). */
bool leave_if_away(void)
{
    u16 object = this_object(), flags = OBJ_PLACE_FLAGS(object), place = OBJ_PLACE(object);
    if (place == 0) {
        if (!away_too_long(object, still_here(object, flags & 0x000F))) return false;
        remove_object();
        return true;
    }
    if (flags & 0x1F00) {
        if (place & 0x8000) return false;
        if (!(W16(PLACE_STATE + (u16)((place - 1) * 2)) & 0x8000)) return false;
    }
    if (!away_too_long(object, still_here(object, flags & 0x000F))) return false;
    u16 block;
    if (stays_asleep(object, flags & 0x000F, &block)) {
        remove_object();
        set_type(object, TYPE_ASLEEP);
        OBJ_FRAME(object) = 0; OBJ_FRAME_SHOWN(object) = 0; OBJ_X(object) = 0; OBJ_Y(object) = 0; OBJ_STATE(object) = 0;
    } else {
        ASSUME(block < 0x1F00);
        place = OBJ_PLACE(block);
        W16(PLACE_STATE + (u16)((place - 1) * 2)) &= 0xE000;       /* the list no longer points to a block */
        remove_object();
    }
    return true;
}
NATIVE(0xBBAB52, leave_if_away, RTL, X | C) { cpu.c = leave_if_away(); cpu.x = CurObject; }

/* $BBAB2D: is the object being run outside the wider margins of its row? */
bool is_away(void) { return !object_in_range(this_object()); }
NATIVE(0xBBAB2D, is_away, RTS, X | Y | C) { cpu.c = is_away(); cpu.y = CurObject; cpu.x = (OBJ_PLACE_FLAGS(CurObject) & 0x00F0) + 8; }

/* $BBAB46: removes it at once if so */
bool remove_if_away(void)
{
    if (!is_away()) return false;
    remove_object();
    return true;
}
void native_remove_object(void);
NATIVE(0xBBAB46, remove_if_away, RTL, X | Y | C)
{
    cpu.c = is_away(); cpu.y = CurObject; cpu.x = (OBJ_PLACE_FLAGS(CurObject) & 0x00F0) + 8;
    if (cpu.c) { native_remove_object(); cpu.c = 1; }        /* with what removing leaves in X and Y */
}
NATIVE(0xBBAB29, is_away_far, RTL, X | Y | C) { cpu.c = is_away(); cpu.y = CurObject; cpu.x = (OBJ_PLACE_FLAGS(CurObject) & 0x00F0) + 8; }       /* `jsr IsAway; rtl` for other banks */

/* $BBAB3B (others would call $BB85A6; never seen running): is the object being run away, and its home in the level's list, too? */
bool is_away_with_home(void)
{
    u16 object = this_object();
    return !(object_in_range(object) || home_in_range(object));
}
NATIVE(0xBBAB3B, is_away_with_home, RTL, C) { cpu.c = is_away_with_home(); }

/* ---- things that leave the level's list ---- */

/* $BBAB04 (others call $BB85A3): the object being run is removed, and its place in the level's list no longer points to a block, so that the
 * list makes the thing again when the camera comes back. Not a member of a group (bits $1F00 of its flags): that one stays; false. */
bool remove_to_come_back(void)
{
    u16 object = this_object();
    if (OBJ_PLACE(object) != 0) {
        if (OBJ_PLACE_FLAGS(object) & 0x1F00) return false;             /* never seen running */
        W16(PLACE_STATE + (u16)((OBJ_PLACE(object) - 1) * 2)) &= 0xE000;
    }
    remove_object();
    return true;
}
NATIVE(0xBBAB04, remove_to_come_back, RTL, C)
{
    u16 object = this_object();
    if (OBJ_PLACE(object) != 0 && (OBJ_PLACE_FLAGS(object) & 0x1F00)) { cpu.c = 0; return; }
    if (OBJ_PLACE(object) != 0) W16(PLACE_STATE + (u16)((OBJ_PLACE(object) - 1) * 2)) &= 0xE000;
    native_remove_object();
    cpu.c = 1;
}

/* $BBADC1 (others call $BB85A9): the place of the object being run gets the mark $2000 in the level's list (what reads it: not looked at) */
void mark_place(void)
{
    u16 object = this_object();
    W16(PLACE_STATE + (u16)((OBJ_PLACE(object) - 1) * 2)) |= 0x2000;
}
NATIVE(0xBBADC1, mark_place, RTL, 0) { mark_place(); }

/* ---- the holder of a group ---- */
/* Things of the level's list with the same bits 8-12 in their flags are a group: they are made together, with an object that holds the
 * group (c/engine_level.c, look_at_place()). The holder's +5C is the group's number; $1780 points to a table with the address of each
 * group's list of places (words, 0 ends it), $1786 has the holder of each group. */
#define GroupLists      W16(0x1780)
#define GroupList       W16(0x1782)      /* the list that is looked through */
#define GroupHolder(i)  W16(0x1786 + (i))
enum { TYPE_GROUP_OTHER = 0x0134 };

static u16 list_of_group(u16 holder)
{
    /* Groups are numbered from 1. The holder's word is written at $001786 + 2 * (number - 1) with a long address, so a number that is none
     * leaves the low memory (seen with an invented one: $011784). The table at $1780 has 32 words (cfg/ram.d/world.txt). */
    ASSUME((u16)(W16(holder + 0x5C) - 1) < 0x20);
    ASSUME(group_table_exists());
    u16 list = W16((u16)((u16)((W16(holder + 0x5C) - 1) * 2) + GroupLists));
    GroupList = list;
    return list;
}

/* the block that a place of the list is now; false: the place is marked $8000 (it has no block any more). A place that was never made
 * gives block 0, and the original tests that, too: the words of the direct page. */
static bool block_of_place(u16 place, u16 *block)
{
    u16 state = W16(PLACE_STATE + (u16)((place - 1) * 2));
    *block = state & 0x1FFF;
    return !(state & 0x8000);
}

/* $BBACC7: every member that has a block is removed and its place points to no block any more; then the holder itself goes */
static void remove_group(u16 holder)
{
    for (u16 at = GroupList; W16(at) != 0; at += 2) {
        ASSUME(at < 0xFFFE);
        u16 place = W16(at), block;
        if (!block_of_place(place, &block)) continue;
        CurObject = block;
        if (block == 0) continue;
        ASSUME(is_object(block));
        OBJ_PLACE_FLAGS(block) = 0;
        W16(PLACE_STATE + (u16)((place - 1) * 2)) &= 0xE000;
        remove_object();
    }
    CurObject = holder;
    OBJ_PLACE_FLAGS(holder) = 0;
    GroupHolder((u16)((W16(holder + 0x5C) - 1) * 2)) = 0;
    free_object();
}

/* $BBAC47 (others call $BB85B2): once a frame for the holder being run. While one member is still in its range, or (second test) would
 * stay as a sleeper, nothing happens; false. Otherwise the whole group is removed, and the list makes it again when the camera comes back.
 * With bit 8 of $059B only a holder of type $134 asks; any other removes its group at once. */
bool leave_group_if_away(void)
{
    u16 holder = this_object();
    u16 list = list_of_group(holder);
    if (!(W16(0x059B) & 0x0100) || OBJ_TYPE(holder) == TYPE_GROUP_OTHER) {
        for (u16 at = list; W16(at) != 0; at += 2) {
            ASSUME(at < 0xFFFE);
            u16 block;
            if (!block_of_place(W16(at), &block)) continue;
            ASSUME(block < 0x1F00);
            if (still_here(block, OBJ_PLACE_FLAGS(block) & 0x000F)) return false;
        }
        for (u16 at = GroupList; W16(at) != 0; at += 2) {
            u16 block, left;
            if (!block_of_place(W16(at), &block)) continue;
            ASSUME(block < 0x1F00);
            if (stays_asleep(block, OBJ_PLACE_FLAGS(block) & 0x000F, &left)) return false;         /* never seen running */
        }
    }
    remove_group(holder);
    return true;
}
NATIVE(0xBBAC47, leave_group_if_away, RTL, 0) { leave_group_if_away(); }

/* $BBAC30 (others call $BB85AF; never seen running): the group of the holder being run is removed without asking */
void leave_group(void)
{
    u16 holder = this_object();
    list_of_group(holder);
    remove_group(holder);
}
NATIVE(0xBBAC30, leave_group, RTL, 0) { leave_group(); }

/* $BBABFC: type $260, the sleeper that leave_if_away() leaves behind (never seen running). In state 1 it counts +5C down first, then
 * state 0: when the second test of its flags no longer holds, the place points to no block any more and the block is free. */
static void sleeper(void)
{
    u16 object = this_object(), left;
    if (OBJ_STATE(object) != 0) {
        if (--W16(object + 0x5C) != 0) return;
        OBJ_STATE(object) = 0;
    }
    if (stays_asleep(object, OBJ_PLACE_FLAGS(object) & 0x000F, &left)) return;
    object = this_object();
    W16(PLACE_STATE + (u16)((OBJ_PLACE(object) - 1) * 2)) &= 0xE000;
    free_object();
}
NATIVE(0xBBABFC, sleeper, OBJ, 0) { sleeper(); }
