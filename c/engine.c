/* The object engine, part 1: the loop over the objects, types, freezing, deferred calls, the Kong's trail, making room for an object and removing
 * it ($BB8EFD-$BB97AD, $BBB880-$BBBAAD). docs/objects.md, c/object.h
 * Not in C: the spawn scripts ($BB8FE3-$BB9473) and the things of the level's list ($BBA647), see docs/objects.md. */
#include "game.h"
#include "object.h"
#include "engine.h"
#include "engine_spawn.h"

/* ---- types ---- */

/* $BBB884: gives an object its type: the routine's address and bank come from the type table */
void set_type(u16 object, u16 type)
{
    ASSUME(is_object(object) && type < 4 * TYPE_COUNT && type % 4 == 0);     /* callers pass a block and a number of the table */
    OBJ_TYPE(object) = type;
    OBJ_ROUTINE(object) = type_routine(type);
    W8(object + 4) = W8(object + 5) = type_bank(type);
}
NATIVE(0xBBB884, set_type, RTS, X | Y) { u16 object = cpu.x; set_type(object, cpu.a); cpu.x = object; }
NATIVE(0xBBB880, set_type_far, RTL, X | Y) { native_set_type(); }      /* `jsr SetType; rtl` for other banks */

/* ---- freezing ---- */

/* $BBB9DD: FREEZE_... for so many frames */
void freeze(u16 flags, u16 frames) { FreezeFlags = flags; FreezeTime = frames; }
NATIVE(0xBBB9DD, freeze, RTL, 0) { freeze(cpu.a, cpu.y); }

/* $BBB9E4 */
void unfreeze(void) { FreezeFlags = 0; FreezeTime = 0; }
NATIVE(0xBBB9E4, unfreeze, RTL, 0) { unfreeze(); }

/* ---- calls put off until all objects have run ---- */

/* $BBBA95: the routine at `address` in the caller's bank will be called for the object that runs now. The bank is read from the return address on the
 * stack; the original writes a word there, whose second byte is then covered by the object. Nothing checks whether the list is full. */
void defer_call(u16 address, u8 bank)
{
    ASSUME(DeferredEnd % DEFERRED_SIZE == 0 && DeferredEnd < OBJECT_COUNT * DEFERRED_SIZE);     /* only this and run_deferred_calls() change it; a call for each object at most (probably) */
    u16 entry = DEFERRED_LIST + DeferredEnd;
    W16(entry) = address;
    W8(entry + 2) = bank;
    W16(entry + 3) = this_object();
    DeferredEnd += DEFERRED_SIZE;
}
NATIVE(0xBBBA95, defer_call, RTL, X) { defer_call(cpu.a, W8(cpu.s + 3)); }

/* The 21 routines that the listing hands to DeferCall, each with a constant just before the call (build/scratch/engine/deferred.py): bank
 * of the caller and address. An entry that is none of them is not a routine (seen invented: code that reads its own return address). */
static bool is_deferred_routine(u32 routine)
{
    static const u32 known[] = {
        0xACB1C2, 0xB68356, 0xB68360, 0xB69668, 0xB6A48C, 0xB6AFF0, 0xB6BB10, 0xB6BD63, 0xB6BD81, 0xB6C3FF, 0xB6D859, 0xB6E686, 0xB6EE09,
        0xB8BE24, 0xB8EAEC, 0xBED4B9, 0xBED7C3, 0xBED843, 0xBEDABC, 0xBEE264, 0xBEE5D7,
    };
    for (unsigned i = 0; i < sizeof known / sizeof known[0]; i++) if (known[i] == routine) return true;
    return false;
}

/* $BBBA8F: the last one first. Each runs with CurObject set to its object; nobody sets it back afterwards. */
void run_deferred_calls(void)
{
    ASSUME(DeferredEnd % DEFERRED_SIZE == 0 && DeferredEnd <= OBJECT_COUNT * DEFERRED_SIZE);     /* as in defer_call(): only these two change it */
    while (DeferredEnd != 0) {
        DeferredEnd -= DEFERRED_SIZE;
        u16 entry = DEFERRED_LIST + DeferredEnd;
        Tmp1A = W16(entry);                      /* the original jumps through $1A-$1C */
        Tmp1C = W16(entry + 2);
        ASSUME(is_object(W16(entry + 3)));         /* defer_call() stores the object being run */
        ASSUME(is_deferred_routine((u32)(Tmp1C & 0xFF) << 16 | Tmp1A));
        CurObject = W16(entry + 3);
        cpu.a = Tmp1C; cpu.x = CurObject; cpu.y = DeferredEnd;
        cpu.c = 1; cpu.v = 0; set_nz(cpu.x);     /* of `sbc #5` and `ldx`: a called routine adds without `clc` (seen with invented values: a sprite one pixel off) */
        original((u32)(Tmp1C & 0xFF) << 16 | Tmp1A, RTL);
    }
}
NATIVE(0xBBBA8F, run_deferred_calls, RTS, 0) { run_deferred_calls(); }

/* ---- the trail of the active Kong, for the one who follows ---- */

enum { TRAIL_X = 0x4080, TRAIL_Y = 0x40C0, TRAIL_FACING = 0x4100, TRAIL_ANIMATION = 0x4140, TRAIL_MASK = 0x3F };      /* $7E4080...: 32 steps of a word each */
#define TrailLastX   W16(0x1917)
#define TrailLastY   W16(0x1919)
#define TrailYOffset W16(0x1921)      /* added to Y; cleared unless bit $10 of $1927 asked to keep it (probably: while riding) */
#define TrailHead    W16(0x1923)      /* where the next step is written */
#define TrailTail    W16(0x1925)      /* the oldest step */
#define TrailFlags   W16(0x1927)
enum { FLAG_NO_TRAIL = 0x0002, FLAG_TRAIL_ONCE = 0x0004 };      /* GameFlags */

/* $BBB9EB: a new step when the Kong has moved, is in the air, or FLAG_TRAIL_ONCE asks for one. When the ring is full the oldest step is given up. */
void record_trail(void)
{
    u16 kong = ActiveKong;
    ASSUME(kong < 0x1F00 && ActiveKongData < 0x1F00);       /* an object and the Kong's data, or still 0 outside the levels: read through the data bank, which shows low memory */
    bool record = false;
    if (!(GameFlags & FLAG_NO_TRAIL)) {
        if (TrailLastX != OBJ_X(kong) || TrailLastY != OBJ_Y(kong) || (OBJ_CONTACT_WORD(kong) & 0x1010)) record = true;
        else if (GameFlags & FLAG_TRAIL_ONCE) { GameFlags &= ~FLAG_TRAIL_ONCE; record = true; }
    }
    if (!record) { GameFlags &= ~(FLAG_NO_TRAIL | FLAG_TRAIL_ONCE); return; }

    bool keep_offset = TrailFlags & 0x0010;
    TrailFlags &= ~0x0010;
    if (!keep_offset) TrailYOffset = 0;
    u16 head = TrailHead;
    ASSUME(head < 0x40);                         /* only this routine writes it, always & $3F */
    TrailLastX = OBJ_X(kong);
    W16(TRAIL_X + head) = TrailLastX;
    TrailLastY = OBJ_Y(kong);
    W16(TRAIL_Y + head) = TrailLastY + TrailYOffset;
    W16(TRAIL_FACING + head) = OBJ_ATTR(kong) & ATTR_FLIP_X;
    W16(TRAIL_ANIMATION + head) = W16(ActiveKongData);
    TrailHead = (head + 2) & TRAIL_MASK;
    if (TrailHead == TrailTail) TrailTail = (TrailTail + 2) & TRAIL_MASK;
}
NATIVE(0xBBB9EB, record_trail, RTS, 0) { record_trail(); }

/* ---- the loop ---- */
/* $BBB8A5 (RunObjects) and $BBB90A (while frozen) stay the original's: a type's routine may leave the level from inside the loop (it then never comes
 * back through `jml [$04F5]`), which a C loop cannot follow. Seen in tools/ccheck.py with a C version: with invented states the frame counter ran on
 * inside the call. What the loop does is written in docs/objects.md, "A frame". */

/* ---- a block, a place in VRAM, a palette ---- */

/* Not only objects have a place in VRAM and a palette: level 149 passes a block at $188D with the same fields +$1E and +$26 */
static bool in_low_memory(u16 block) { return block < 0x1F00; }

/* $BB8EFD: the list for drawing gets all blocks in their order in memory. It has 29 words: the first is $080A, one block before the first object, and
 * never moves (insert_in_order() stops before it). */
void clear_order_list(void)
{
    for (int i = 0; i <= OBJECT_COUNT; i++) W16(ORDER_LIST + 2 * i) = OBJECTS_FIRST - OBJECT_SIZE + i * OBJECT_SIZE;
}
NATIVE(0xBB8EFD, clear_order_list, RTL, 0) { clear_order_list(); }

/* $BB8F8B: the first block without a type becomes NewObject. None: false, and NewObject = $080A. */
bool find_free_object(void)
{
    for (u16 object = OBJECTS_FIRST; object < OBJECTS_END; object += OBJECT_SIZE)
        if (OBJ_TYPE(object) == 0) { NewObject = object; return true; }
    NewObject = OBJECTS_FIRST - OBJECT_SIZE;
    return false;
}
NATIVE(0xBB8F8B, find_free_object, RTS, X | C) { cpu.c = !find_free_object(); cpu.x = NewObject; }

/* The places for pictures in VRAM: 14 words at $06D8, each 0 or the object that has it. A place is 32 tiles; its number is in bits 5-8 of OBJ_ATTR. */
enum { SPRITE_SLOTS = 0x06D8, SPRITE_SLOT_COUNT = 14 };
static u16 slot_of(u16 object) { return (OBJ_ATTR(object) & 0x01E0) >> 4; }      /* offset into SPRITE_SLOTS */

/* $BB9507: the highest free place goes to the object. False: none is free. */
bool take_sprite_slot(u16 object)
{
    ASSUME(in_low_memory(object));
    for (int slot = 2 * (SPRITE_SLOT_COUNT - 1); slot >= 0; slot -= 2) {
        if (W16(SPRITE_SLOTS + slot) != 0) continue;
        W16(SPRITE_SLOTS + slot) = object;
        OBJ_ATTR(object) = (OBJ_ATTR(object) & ~ATTR_TILE) | slot << 4;
        return true;
    }
    return false;
}
NATIVE(0xBB9507, take_sprite_slot, RTS, X | C) { cpu.c = !take_sprite_slot(cpu.x); }
NATIVE(0xBB9503, take_sprite_slot_far, RTL, X | C) { native_take_sprite_slot(); }

/* What the original leaves in Y and in the carry. Callers of the removing routines read them ($80A872, $BECABA: tools/results.py), so the C hands them on. */
typedef struct { u16 y; bool carry; } Leftover;

/* $BB9577 */
static void free_slot(u16 object, Leftover *left)
{
    ASSUME(in_low_memory(object));
    u16 slot = slot_of(object);              /* read once: an invented block may lie on the table itself */
    W16(SPRITE_SLOTS + slot) = 0;
    left->y = slot; left->carry = false;
}
void free_sprite_slot(u16 object) { Leftover left; free_slot(object, &left); }
NATIVE(0xBB9577, free_sprite_slot, RTS, X | Y | C) { Leftover left; free_slot(cpu.x, &left); cpu.y = left.y; cpu.c = left.carry; }
NATIVE(0xBB9573, free_sprite_slot_far, RTL, X | Y | C) { native_free_sprite_slot(); }

/* $BB9596: an object with two or three places in a row (take_sprite_slots, $BB9529): those that hold the same owner as the first are freed with it.
 * The carry is that of the last comparison of owners. */
static void free_slots(u16 object, Leftover *left)
{
    ASSUME(in_low_memory(object));
    u16 slot = SPRITE_SLOTS + slot_of(object), owner = W16(slot);
    left->y = slot_of(object);
    if (owner == W16(slot + 2)) {
        left->carry = owner >= W16(slot + 4);
        if (owner == W16(slot + 4)) W16(slot + 4) = 0;
        W16(slot + 2) = 0;
    } else left->carry = owner >= W16(slot + 2);
    W16(slot) = 0;
}
void free_sprite_slots(u16 object) { Leftover left; free_slots(object, &left); }
NATIVE(0xBB9596, free_sprite_slots, RTS, Y | C) { Leftover left; free_slots(cpu.x, &left); cpu.y = left.y; cpu.c = left.carry; }

/* The 8 sprite palettes: which one is loaded at $073C (0 = free), and how many objects use it at $074C. The palette's number * 2 is bits 9-11 of OBJ_ATTR. */
enum { PALETTE_LOADED = 0x073C, PALETTE_USERS = 0x074C };
static bool release_palette(u16 index)
{
    s16 users = --W16(PALETTE_USERS + index);
    if (users > 0) return true;
    W16(PALETTE_LOADED + index) = 0;
    W16(PALETTE_USERS + index) = 0;
    return false;
}

/* $BB9726: the object does not use its palette any more, nor the second one of the special way of drawing (OBJ_VISIBLE = $8xx2: bits 9-11 there).
 * True: others still use the first. */
bool give_palette_back(u16 object)
{
    ASSUME(in_low_memory(object));
    if ((OBJ_VISIBLE(object) & 0x800F) == 0x8002) release_palette(W16(object + 0x27) & 0x000E);
    return release_palette(OBJ_ATTR(object) >> 8 & 0x000E);
}
NATIVE(0xBB9726, give_palette_back, RTS, Y | C) { cpu.c = give_palette_back(cpu.x); }

/* $BB9785: the object gives its palette back and takes the colours `number` again. If nobody else used the palette, the colours are queued
 * for CGRAM once more (and the first free palette may be another one). A palette that holds the colours $38CB only loses a user (never seen
 * running). False: no palette was free (the callers read it as the carry). */
static bool renew_palette(u16 object, u16 number)
{
    ASSUME(in_low_memory(object));
    u16 index = OBJ_ATTR(object) >> 8 & 0x000E;
    if (W16(PALETTE_LOADED + index) == 0x38CB) W16(PALETTE_USERS + index)--;
    else release_palette(index);
    u16 bits;
    bool found = find_palette(number, &bits);
    OBJ_ATTR(object) = (OBJ_ATTR(object) & ~0x0E00) | (bits & 0x0E00);
    return found;
}
NATIVE(0xBB9785, renew_palette, RTL, A | X | Y | C) { u16 object = cpu.x; ASSUME(object == 0x080A || is_object(object)); /* every caller has a block in X, the empty one when a spawning failed */ cpu.c = !renew_palette(object, cpu.a); cpu.a = OBJ_ATTR(object); cpu.x = cpu.y = object; }
NATIVE(0xBB85A0, enter_renew_palette, RTL, A | X | Y | C) { native_renew_palette(); }
static u16 palette_of(u16 object) { ASSUME(in_low_memory(object)); return W16(PALETTE_LOADED + (OBJ_ATTR(object) >> 8 & 0x000E)); }

/* $BB975F (others call $BB860F), $BB9776 ($BB8600), $BB9772 ($BB85FD): the colours of the other Kong, of the active Kong, of both are sent again */
u16 renew_other_kong_palette(void)  { renew_palette(OtherKong, palette_of(OtherKong)); return OBJ_ATTR(OtherKong); }
u16 renew_active_kong_palette(void) { renew_palette(ActiveKong, palette_of(ActiveKong)); return OBJ_ATTR(ActiveKong); }
u16 renew_kong_palettes(void)       { renew_other_kong_palette(); return renew_active_kong_palette(); }
NATIVE(0xBB975F, renew_other_kong_palette, RTL, A | X | Y)  { cpu.a = renew_other_kong_palette(); cpu.x = cpu.y = OtherKong; }
NATIVE(0xBB9776, renew_active_kong_palette, RTL, A | X | Y) { cpu.a = renew_active_kong_palette(); cpu.x = cpu.y = ActiveKong; }
NATIVE(0xBB9772, renew_kong_palettes, RTL, A | X | Y)       { cpu.a = renew_kong_palettes(); cpu.x = cpu.y = ActiveKong; }

/* what stands in the list: the 29 blocks from clear_order_list(), which are only ever exchanged */
static bool is_listed(u16 a) { return is_object(a) || a == OBJECTS_FIRST - OBJECT_SIZE; }

/* $BB90BC: NewObject has a new drawing order: it is moved in the list until it stands right again. Towards the front while its order is not smaller than
 * that of the one before (the first word of the list is never compared); otherwise towards the back while it is smaller than that of the next. */
void insert_in_order(void)
{
    ASSUME(is_object(NewObject));
    u16 object = NewObject, order = OBJ_ORDER(object);
    Tmp1A = order;
    u16 at = ORDER_LIST;
    while (W16(at) != object) { at += 2; ASSUME(at <= ORDER_LIST + 2 * OBJECT_COUNT); }       /* every block is in the list (clear_order_list) */
    ASSUME(at >= ORDER_LIST + 2 * OBJECT_COUNT || is_listed(W16(at + 2)));
    bool back = at == ORDER_LIST || (at < ORDER_LIST + 2 * OBJECT_COUNT && order < OBJ_ORDER(W16(at + 2)));
    if (back) {
        do {
            u16 next = W16(at + 2);
            ASSUME(is_listed(next));
            if (order >= OBJ_ORDER(next)) break;
            W16(at) = next;
            W16(at + 2) = object;
            at += 2;
        } while (at < ORDER_LIST + 2 * OBJECT_COUNT);
    } else {
        for (;;) {
            at -= 2;
            if (at == ORDER_LIST) break;
            u16 before = W16(at);
            ASSUME(is_listed(before));
            if (order < OBJ_ORDER(before)) break;
            W16(at + 2) = before;
            W16(at) = object;
        }
    }
}
NATIVE(0xBB90BC, insert_in_order, RTS, X | Y) { insert_in_order(); }

/* ---- removing ---- */

/* $BB9497: the block of the object being run is free again; nothing else is given back */
void free_object(void) { OBJ_TYPE(this_object()) = 0; }
NATIVE(0xBB9497, free_object, RTL, X | Y | C) { free_object(); cpu.x = CurObject; }

/* $BB948D: palette, one place in VRAM, the block */
static void remove_one_slot(Leftover *left)
{
    give_palette_back(this_object());
    free_slot(CurObject, left);
    free_object();
}
void remove_object_one_slot(void) { Leftover left; remove_one_slot(&left); }
NATIVE(0xBB948D, remove_object_one_slot, RTL, X | Y | C) { Leftover left; remove_one_slot(&left); cpu.x = CurObject; cpu.y = left.y; cpu.c = left.carry; }

/* $BB9482: removes the object being run. What it gives back depends on its type:
 *   from $210: palette and one place; $128-$20F: nothing; $F0-$127: palette and its places in a row;
 *   below $F0: these types share their pictures. If another object of the same type lives, the places are written over to it and only the palette is
 *   given back; if not, as $F0-$127 for types from $D0, as from $210 for those below. */
static void remove_with(Leftover *left)
{
    u16 object = this_object(), type = OBJ_TYPE(object);
    if (type == 0) return;
    if (type >= 0x210) { remove_one_slot(left); return; }
    if (type >= 0x128) { free_object(); left->carry = true; return; }
    if (type < 0xF0) {
        Tmp1A = type;
        for (u16 other = OBJECTS_FIRST; other != OBJECTS_END; other += OBJECT_SIZE) {
            if (OBJ_TYPE(other) != type || other == object) continue;
            u16 slot = SPRITE_SLOTS + slot_of(other);
            if (W16(slot + 2) == W16(slot)) {
                if (W16(slot + 4) == W16(slot)) W16(slot + 4) = other;
                W16(slot + 2) = other;
            }
            W16(slot) = other;
            left->y = slot_of(other);
            left->carry = give_palette_back(object);
            free_object();
            return;
        }
        if (type < 0xD0) { remove_one_slot(left); return; }
    }
    give_palette_back(object);
    free_slots(object, left);
    free_object();
}
void remove_object(void) { Leftover left; remove_with(&left); }
NATIVE(0xBB9482, remove_object, RTL, X | Y | C)
{
    Leftover left = { cpu.y, cpu.c };
    remove_with(&left);
    cpu.x = CurObject; cpu.y = left.y; cpu.c = left.carry;
}

/* ---- a thing that is gone for good ---- */

/* $BBAD15: the object being run will not come back.
 *   From the level's list (OBJ_PLACE not 0): if bits $1F00 of its flags are set they are cleared and the place is marked ($8000 in PLACE_STATE);
 *   without those bits nothing happens.
 *   Made in play: the low 4 bits of the flags are cleared. If they were 15, another object holds this one: the high byte of the flags is that
 *   object's number (1 = the first block; table of the 29 block addresses at $BBAD64), and it has five words at +$4C for those it holds: the one that
 *   names this object is cleared, and so are the flags. */
enum { BLOCK_BY_NUMBER = 0xBBAD64, PLACE_GONE = 0x8000, HELD_COUNT = 5 };
static void forget(bool *carry)                  /* the carry is read by a caller at $B68089 (tools/results.py) */
{
    u16 object = this_object(), flags = OBJ_PLACE_FLAGS(object);
    if (OBJ_PLACE(object) != 0) {
        if (!(flags & 0x1F00)) return;
        OBJ_PLACE_FLAGS(object) = flags & ~0x1F00;
        ASSUME(OBJ_PLACE(object) <= 0x400);      /* the level's lists are shorter; the words are at $7E6180 */
        W16(PLACE_STATE + (u16)(OBJ_PLACE(object) - 1) * 2) |= PLACE_GONE;
        *carry = false;
        return;
    }
    *carry = (flags & 0x000F) == 0x000F;
    if (!*carry) { OBJ_PLACE_FLAGS(object) = flags & ~0x000F; return; }
    OBJ_PLACE_FLAGS(object) = 0;
    ASSUME(!(flags & 0x00F0) && flags >> 8 <= OBJECT_COUNT);        /* the number of a block */
    u16 holder = rom16(BLOCK_BY_NUMBER + (flags >> 8) * 2);
    for (int i = 0; i < HELD_COUNT; i++) {
        *carry = object >= W16(holder + 0x4C + 2 * i);
        if (W16(holder + 0x4C + 2 * i) == object) { W16(holder + 0x4C + 2 * i) = 0; break; }
    }
}
void forget_place(void) { bool carry = false; forget(&carry); }
NATIVE(0xBBAD15, forget_place, RTL, C) { bool carry = cpu.c; forget(&carry); cpu.c = carry; }
