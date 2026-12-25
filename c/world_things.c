/* A level's things: the list in ROM is sorted into squares of 256 pixels when the level is loaded; SpawnFromLevel ($BBA647, area engine) then looks only at the square the camera is in.
 * $BBA3D6-$BBA646. docs/world.md */
#include "world.h"
#include "scene.h"

/* An entry of the list (bank $FE, the level's address from the table at $FE0000), 8 bytes: word 0, x, y, script. Entries are numbered from 1.
 * Word 0: low 4 bits = how it leaves; low byte 0 = end of the list; bits 4-7 margins, bits 8-12 group (OBJ_PLACE_FLAGS). */
#define GridColumns      W16(0x15FA)            /* squares of 256 pixels */
#define GridRows         W16(0x15FC)
#define SQUARE(c)        W16(0x15FE + (c) * 2)  /* 192 squares: where in $7E4180 the square's list of entries begins; 0 = none */
#define SortedEntry      W16(0x177E)
#define GroupLists       W16(0x1780)            /* address in $7E of 32 words: address of each group's list of entries, 0 = none */
#define NextNode         W16(LEVEL_BUFFER)      /* free space for list nodes of 4 bytes: next, entry. The last node of a list is empty. */
enum { LISTS = 0x4180, GROUPS = 0x6580, LEVEL_BUFFER = 0x10000 };
#define MARGINS(w)       ((w) & 0x00F0)
#define GROUP(w)         ((w) >> 8 & 0x1F)

/* $BBA523 */
static void add_to_square(u16 column, u16 row)
{
    reg16(0x4202, (row & 0xFF) << 8 | (GridColumns & 0xFF) | (row >> 8));
    u16 square = (u8)(GridColumns | row >> 8) * (u8)row + column, node = SQUARE(square);
    if (node == 0) {
        node = NextNode;
        SQUARE(square) = node;
        W16(LEVEL_BUFFER + node + 2) = SortedEntry;
        W16(LEVEL_BUFFER + node) = node + 4;            /* the empty node */
        NextNode = node + 8;
    } else {
        while (W16(LEVEL_BUFFER + node) != 0) node = W16(LEVEL_BUFFER + node);
        W16(LEVEL_BUFFER + node) = NextNode;            /* the empty node takes the entry, a new empty one comes behind it */
        NextNode = W16(LEVEL_BUFFER + node) + 4;
        W16(LEVEL_BUFFER + node + 2) = SortedEntry;
    }
}

/* $BBA47A: into all squares from which it can be seen. SpawnFromLevel ($BBA647) looks at the square one to the left of and above the camera's. */
static void sort_entry(u16 x, u16 y, u16 margins)
{
    u32 m = 0xBBA8BE + margins;
    u16 at = x - 0x200 - rom16(m);
    W16(0x15F0) = 0;
    if (at & 0x8000) at = 0;
    W16(0x1E) = at;
    u16 left = at >> 8;
    if (left >= GridColumns) return;
    W16(0x15F0) = left;
    u16 right = (u16)(at + rom16(m + 2)) >> 8;
    if (right >= GridColumns) right = GridColumns - 1;
    W16(0x15F2) = right;

    W16(0x15F6) = 0;
    at = y - 0x100 - 0xE0 - rom16(m + 4);
    if (at & 0x8000) at = 0;
    W16(0x1E) = at;
    u16 top = at >> 8;
    if (top >= GridRows) return;
    W16(0x15F6) = top;
    u16 bottom = (u16)(at + rom16(0xBBA8C4)) >> 8;      /* the original forgets the index: always the height of the first size, $140 */
    if (bottom >= GridRows) bottom = GridRows - 1;
    W16(0x15F8) = bottom;

    for (u16 row = top; ; row++) {
        for (u16 column = left; ; column++) { add_to_square(column, row); if (column == right) break; }
        if (row == bottom) break;
    }
    W16(0x15EE) = right; W16(0x15F4) = bottom;
}

/* $BBA581: 8 entries of a group at most (not checked) */
static void sort_into_group(u16 group)
{
    u16 at = GROUPS + (group - 1) * 16;
    while (W16(at) != 0) at += 2;
    W16(at) = SortedEntry;
}

/* $BBA604: the nodes become plain lists, one behind the other, each with a 0 at its end; the first word is the length of all */
static void pack_squares(void)
{
    for (int i = 0; i < 0x2000; i += 2) W16(LISTS + i) = 0;
    u16 at = 2;
    for (int square = 0xBF; square >= 0; square--) {
        u16 node = SQUARE(square);
        if (node == 0) continue;
        SQUARE(square) = at;
        do {
            W16(LISTS + at) = W16(LEVEL_BUFFER + node + 2);
            at += 2;
            node = W16(LEVEL_BUFFER + node);
        } while (node != 0);
    }
    W16(LISTS) = at;
}
/* $BBA59B: the same for the groups, with a table of 32 addresses in front */
static void pack_groups(void)
{
    u16 table = LISTS + W16(LISTS), at = table + 0x40;
    GroupLists = table;
    for (int group = 0; group < 32; group++, table += 2) {
        u16 from = GROUPS + group * 16;
        if (W16(from) == 0) { W16(table) = 0; continue; }
        W16(table) = at;
        for (int i = 0; i < 8 && W16(from) != 0; i++, from += 2, at += 2) W16(at) = W16(from);
        W16(at) = 0;
        at += 2;
    }
    Tmp1A = table; Tmp1C = at;
    W16(LISTS) = at - LISTS;
}

/* $BBA3D6. The buffer in $7F is used for the nodes; the bananas and the pictures use it later. */
void sort_things(void)
{
    ASSUME(LayoutTiles < 0xC000);                       /* the layouts' lists all lie in $B7B06F-$B7B617 */
    find_map_size();                                    /* GridColumns, GridRows */
    for (int i = 0; i < 0xA000; i += 2) W16(LEVEL_BUFFER + i) = 0;
    for (int i = 0; i < 192; i++) SQUARE(i) = 0;
    for (int i = 0; i < 0x200; i += 2) W16(GROUPS + i) = 0;
    NextNode = 4;
    SortedEntry = 1;
    u16 entry = rom16(0xFE0000 + (u16)(LevelNumber * 2));
    if (entry == 0) return;
    for (;; entry += 8, SortedEntry++) {
        u32 e = 0xFE0000 + entry;
        u16 what = rom16(e);
        if ((what & 0xFF) == 0) break;
        Tmp1A = MARGINS(what);
        W16(0x15EE) = rom16(e + 2) - 0x100;
        W16(0x15F4) = rom16(e + 4) - 0x100;
        sort_entry(rom16(e + 2), rom16(e + 4), MARGINS(what));
        if (GROUP(what) != 0) sort_into_group(GROUP(what));
    }
    pack_squares();
    pack_groups();
}
NATIVE(0xBBA3D6, sort_things, RTS, 0) { sort_things(); }

