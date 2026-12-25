/* The object engine, part 4: making objects ($BB8F12-$BB9481, $BB9529, $BB95C8-$BB9721). docs/objects.md
 * A new object is written by a script: a list of "field, word" with commands in between (SPAWN_... in c/object.h). The scripts of the kinds are in
 * bank $FF and are numbered by their offset in the table $FF218C. */
#include "game.h"
#include "ram.h"
#include "object.h"
#include "engine.h"
#include "engine_spawn.h"
#include "engine_anim.h"

enum { SCRIPT_BANK = 0xFF, ENGINE_BANK = 0xBB };
enum { SPRITE_SLOTS = 0x06D8, PALETTE_HELD = 0x073C, PALETTE_USERS = 0x074C, PALETTE_COUNT = 8, PALETTE_QUEUE = 0x06FC };
enum { PICTURE_SETS = 0xC00000, FRAME_SETS = 0xB9B6E7 };

#define PaletteWanted      W16(0x04EF)      /* the number of the palette that take_palette() looks for */
#define PaletteSource      W16(0x04F1)      /* where its 15 colours are: address, bank */
#define PaletteSourceBank  W16(0x04F3)
#define SetupFlags         W16(0x0775)      /* bit 15: the level's palettes were copied to RAM ($7E3180); bit 1: new objects get priority 3 */
#define KongInFront        W16(0x05B5)
#define SlotCount          W16(0x003A)      /* scratch of take_sprite_slots() */
#define SlotsWanted        W16(0x003C)
#define SlotLowest         W16(0x003E)      /* also: the free palette that take_palette() found */
#define SourceShift        W16(0x0040)

static bool in_low_memory(u16 block) { return block < 0x1F00; }
static u16 swapped(u16 v) { return (u16)(v << 8 | v >> 8); }
static u16 merged(u16 old, u16 new, u16 bits) { return (old & ~bits) | (new & bits); }

/* $BB9441: a signed 16-bit value divided by 16 */
static u16 sixteenth(u16 v) { return (u16)((s16)v >> 4); }
NATIVE(0xBB9441, sixteenth, RTS, A | X | Y) { cpu.a = sixteenth(cpu.a); }

/* ---- places for tiles ---- */

/* $BB9529: `count` places in a row of the lower 13 for the object's tiles; the lowest is written into OBJ_ATTR. False: none. *end: where the search ended. */
bool take_sprite_slots(u16 object, u16 count, u16 *end)
{
    /* a block does not lie in the direct page: there its OBJ_ATTR could be the counters $3A/$3C themselves (seen invented: $001E) */
    ASSUME(object >= 0x0100 && in_low_memory(object) && count >= 1 && count <= 13);
    SlotCount = SlotsWanted = count;
    SlotLowest = 2 * count - 2;
    u16 slot = 0x18;
    for (;;) {
        if (W16(SPRITE_SLOTS + slot) == 0) {
            for (;;) {
                if (--SlotCount == 0) goto found;
                slot -= 2;
                if (W16(SPRITE_SLOTS + slot) != 0) { SlotCount = SlotsWanted; break; }
            }
        }
        slot -= 2;
        if ((s16)(slot - SlotLowest) < 0) { *end = slot; return false; }
    }
found:
    OBJ_ATTR(object) = merged(OBJ_ATTR(object), slot << 4, ATTR_TILE);
    for (;;) {
        W16(SPRITE_SLOTS + slot) = object;
        if (--SlotsWanted == 0) break;
        slot += 2;
    }
    *end = slot;
    return true;
}
NATIVE(0xBB9529, take_sprite_slots, RTS, X | Y | C) { u16 end; cpu.c = !take_sprite_slots(cpu.x, cpu.a, &end); cpu.y = end; }

/* ---- palettes ---- */

/* $BB9644: where the colours of palette PaletteWanted are -> PaletteSource. Table of addresses at $FD3201; when the level's palettes were copied to RAM
 * the same place there. The palettes 0-10 are the Kongs' and their things': they have further sets behind the first, chosen by the player whose turn it
 * is (+$3C, or half of it for 5-10) and, for 0-2, by words of the Kong's state ($1958, $195A). */
void palette_source(void)
{
    u16 number = PaletteWanted;
    ASSUME(number < 0x4000);
    u16 address = rom16(0xFD3201 + 2 * number);
    if (!(SetupFlags & 0x8000)) { PaletteSource = address; PaletteSourceBank = 0x00FD; }
    else { PaletteSource = address - 0x341B + 0x3180; PaletteSourceBank = 0x007E; }
    if (number >= 11) return;
    bool second = TwoPlayerMode == 2 ? PlayersTurn != 0 : (W16(0x053B) & 0x0040) != 0;
    SourceShift = second ? 0x3C : 0;
    if (number >= 5) { PaletteSource += SourceShift >> 1; return; }
    if (number >= 3) { PaletteSource += SourceShift; return; }
    u16 state;
    if ((number == 1) == (KongInFront != 0)) {
        state = W16(0x195A) & 7;
        if (state == 0) { PaletteSource += 0x1E + SourceShift; return; }
    } else {
        if (W16(0x1958) & 0x8000) { PaletteSource += 0x78; return; }
        state = W16(0x1958) >> 8 & 7;
        if (state == 0) { PaletteSource += SourceShift; return; }
    }
    PaletteSource += state == 2 ? SourceShift : 0x96;
}
NATIVE(0xBB9644, palette_source, RTS, 0) { palette_source(); }

static void report_fault(u16 number) { u8 db = cpu.db; cpu.db = ENGINE_BANK; cpu.a = number; original(0x808027, RTL); cpu.db = db; }

/* $BB95C8: one of the 8 sprite palettes with the colours `number`. One that holds them already is shared; otherwise the first free one is taken and
 * the colours are queued for CGRAM. *bits = the palette as bits of OBJ_ATTR. False: all 8 are in use (fault $20; palette 0 is then used). */
static bool find_palette(u16 number, u16 *bits)
{
    u16 slot;
    PaletteWanted = number;
    for (slot = 0; slot != 2 * PALETTE_COUNT; slot += 2) {
        if (W16(PALETTE_HELD + slot) == 0) break;
        if (W16(PALETTE_HELD + slot) == number) goto share;
    }
    if (slot == 2 * PALETTE_COUNT) {
        report_fault(0x20);
        W16(0x1D4B) = PaletteWanted;
        W16(PALETTE_USERS)++;
        *bits = 0;
        return false;
    }
    SlotLowest = slot;
    for (slot += 2; slot < 2 * PALETTE_COUNT; slot += 2)
        if (W16(PALETTE_HELD + slot) == number) goto share;
    palette_source();
    ASSUME(PaletteAdded < 16);
    u16 entry = PALETTE_QUEUE + PaletteAdded * 4;
    W16(entry) = PaletteSource;
    W16(entry + 2) = swapped(SlotLowest * 8 + 0x81) | PaletteSourceBank;       /* the colour number in CGRAM; the bank */
    PaletteAdded = (PaletteAdded + 1) & 0x0F;
    slot = SlotLowest;
    W16(PALETTE_USERS + slot)++;
    W16(PALETTE_HELD + slot) = PaletteWanted;
    *bits = slot << 8;
    return true;
share:
    W16(PALETTE_USERS + slot)++;
    *bits = slot << 8;
    return true;
}
u16 take_palette(u16 number) { u16 bits; find_palette(number, &bits); return bits; }
NATIVE(0xBB95C8, take_palette, RTS, A | X | Y | C) { u16 bits; cpu.c = !find_palette(cpu.a, &bits); cpu.a = bits; cpu.x = bits >> 8; }
NATIVE(0xBB95C4, take_palette_far, RTL, A | X | Y | C) { native_take_palette(); }       /* `jsr TakePalette; rtl` for other banks */

/* ---- the scripts ---- */

typedef struct {
    u8  bank;       /* where the script is */
    u16 at;         /* the entry being read */
    u16 object;     /* the block that plain entries write to: the caller's X until the first command, NewObject after it; at the end what is left in X */
    u16 a;          /* what is left in A at the end */
} Script;

static u8  byte_at(const Script *s, int offset) { return rom8((u32)s->bank << 16 | (u16)(s->at + offset)); }
static u16 word_at(const Script *s, int offset) { return rom16((u32)s->bank << 16 | (u16)(s->at + offset)); }
static u16 signed_byte_at(const Script *s, int offset) { return (u16)(s8)byte_at(s, offset); }

static bool run_script(Script *s);
static void run_inner_script(const Script *s, u16 at)
{
    Script inner = { s->bank, at, NewObject, 0 };
    run_script(&inner);                        /* whether it failed is not looked at */
}

/* command $FA: the new object's animation (c/engine_anim.c); it does its first step at once, with the script's bank as data bank */
static void start_animation_of_new(const Script *s, u16 animation)
{
    u8 db = cpu.db;
    cpu.db = s->bank; cpu.a = animation; cpu.x = s->object; cpu.y = s->at;
    set_animation_of_new(animation);
    cpu.db = db;
}
static bool send_tiles(const Script *s, u16 tile)        /* $B78009, area world: true = no room in this frame's queue */
{
    u8 db = cpu.db;
    cpu.db = ENGINE_BANK; cpu.a = tile; cpu.x = NewObject; cpu.y = s->at;
    original(0xB78009, RTL);
    cpu.db = db;
    return cpu.c;
}

/* $BB9148: two palettes: the first (high byte) for the second part of the picture, into OBJ_VISIBLE with DRAW_TWO_PALETTES; the second (low byte)
 * as the object's own */
static void take_two_palettes(u16 both)
{
    u16 new = NewObject, bits;
    bits = take_palette(both >> 8);
    W16(0x42) = (bits & ATTR_PALETTE) | 0x8000 | DRAW_TWO_PALETTES;
    OBJ_VISIBLE(new) = merged(W16(0x42), OBJ_VISIBLE(new), 0x4000);
    bits = take_palette(both & 0xFF);
    OBJ_ATTR(new) = merged(OBJ_ATTR(new), bits, ATTR_PALETTE);
}
NATIVE(0xBB9148, take_two_palettes, RTS, X | Y) { ASSUME(in_low_memory(NewObject)); take_two_palettes(cpu.a); cpu.x = NewObject; }
NATIVE(0xBB9144, take_two_palettes_far, RTL, X | Y) { native_take_two_palettes(); }      /* never seen running */

static bool script_is_rom(u8 bank, u16 at) { return bank >= 0xC0 || (bank >= 0x80 && at >= 0x8000); }

/* command $F7: type, palette and pictures of a kind that shares its tiles: word type, word palette, byte set of pictures (table $C00000: address and
 * size of the tiles). If another object of that type lives, its tiles are used; otherwise places are taken and the tiles are sent.
 * False: no palette, no places or no room in the queue: the script ends there. */
static bool share_pictures(Script *s)
{
    u16 new = NewObject, bits, end;
    Tmp1E = word_at(s, 1);
    Tmp20 = word_at(s, 3);
    u32 set = PICTURE_SETS + byte_at(s, 5) * 4;
    Tmp1A = rom16(set);
    Tmp1C = rom16(set + 2);
    W16(0x24) = (rom8(set + 3) + 0x1F) >> 5;             /* places of 32 tiles */
    W16(0x22) = s->bank * 0x0101;
    if (!find_palette(Tmp20, &bits)) { s->object = 0; return false; }
    OBJ_ATTR(new) = merged(OBJ_ATTR(new), bits, ATTR_PALETTE);
    for (u16 other = OBJECTS_FIRST; other != OBJECTS_END; other += OBJECT_SIZE)
        if (OBJ_TYPE(other) == Tmp1E) {
            OBJ_ATTR(new) = merged(OBJ_ATTR(other), OBJ_ATTR(new), ATTR_PALETTE);
            goto done;
        }
    if (take_sprite_slots(new, W16(0x24), &end)) {
        if (!send_tiles(s, OBJ_ATTR(new) & ATTR_TILE)) goto done;
        u16 queue = W16(0x155E) -= 8;                    /* the entry is taken out of the queue again */
        /* The queue holds at most 14 entries ($70 bytes, c/world.h). The word is cleared through the data bank $BB with X: only below
         * $2000 that is memory (seen invented: $155E = $1200, the original then writes to $BB2760, where nothing is). */
        ASSUME((u16)(0x1568 + queue) < 0x2000 && (queue < 0x0A98 || queue >= 0xEA98));
        W16((u16)(0x1568 + queue)) = 0;
        ASSUME(queue < 0x1F00);
        s->at = (W16(queue + 0x1E) & 0x01E0) >> 4;      /* what the freeing leaves in Y */
        if (W16(0x24) == 1) free_sprite_slot(queue);     /* the original has the queue's offset in X here, not the object: kept */
        else free_sprite_slots(queue);
    }
    s->object = OBJ_ATTR(new) >> 8 & 0x000E;             /* what the giving back leaves in X */
    if (!give_palette_back(new)) PaletteAdded = (PaletteAdded - 1) & 0x0F;
    return false;
done:
    set_type(new, Tmp1E);
    OBJ_FRAME_SHOWN(new) = 0;
    OBJ_VISIBLE(new) = 0;
    OBJ_GROUND(new) = 0;
    s->bank = W8(0x23);                        /* the data bank comes back from $22-$23; sending the tiles must not have changed it */
    ASSUME(script_is_rom(s->bank, s->at));
    return true;
}

/* command $F4: a thing that moves to and fro between two ends. word script, byte flags (into the constants' word: 4 hidden, $80 up and down), byte
 * (two nibbles), byte speed, bytes way back and way forth in 8 pixels, byte target speed, byte push, bytes into +18 and +1A */
static void set_up_path(Script *s)
{
    u16 new = NewObject;
    W16(new + 0x4C) = 0; OBJ_ANIM_FLAGS(new) = 0; OBJ_STATE(new) = 0; W16(new + 0x6C) = 0; OBJ_MOVEMENT(new) = 0; W16(new + 0x58) = 0;
    run_inner_script(s, word_at(s, 1));
    OBJ_CONSTANTS(new) |= byte_at(s, 3);
    if (OBJ_CONSTANTS(new) & 0x0004) OBJ_VISIBLE(new) = HIDDEN;
    W16(new + 0x48) = (word_at(s, 3) & 0x0F00) << 4;
    W16(new + 0x46) = W16(new + 0x6A) = swapped((word_at(s, 4) & 0x00F0) | W16(new + 0x48));
    W16(new + 0x44) = sixteenth(word_at(s, 4) & 0xFF00);
    W16(new + 0x5C) = ~(byte_at(s, 6) << 3);
    W16(new + 0x5E) = byte_at(s, 7) << 3;
    u16 speed = sixteenth(word_at(s, 7) & 0xFF00);
    if (!(OBJ_CONSTANTS(new) & 0x0080)) {
        W16(new + 0x5C) += 1 + OBJ_X(new);
        W16(new + 0x5E) += OBJ_X(new);
        OBJ_XTARGET(new) = speed;
        OBJ_XSPEED(new) = 0;
    } else {
        W16(new + 0x5C) += 1 + OBJ_Y(new);
        W16(new + 0x5E) += OBJ_Y(new);
        OBJ_YTARGET(new) = speed;
        OBJ_YSPEED(new) = 0;
    }
    OBJ_XPUSH(new) = (word_at(s, 8) & 0xFF00) >> 4;
    W16(new + 0x18) = byte_at(s, 10);
    W16(new + 0x1A) = byte_at(s, 11) + W16(new + 0x18);
}

/* command $F6: beside the object being run: two signed bytes, mirrored as that object is; drawn just in front of it, hidden if it is */
static void place_beside(Script *s)
{
    u16 new = NewObject, maker = this_object();
    u16 dx = signed_byte_at(s, 1), dy = signed_byte_at(s, 2);
    OBJ_X(new) = OBJ_X(maker) + (OBJ_ATTR(maker) & ATTR_FLIP_X ? -dx : dx);
    OBJ_Y(new) = OBJ_Y(maker) + (OBJ_ATTR(maker) & ATTR_FLIP_Y ? -dy : dy);
    OBJ_ORDER(new) = OBJ_ORDER(maker) + 1;
    u16 visible = OBJ_VISIBLE(maker);
    if ((visible & 0x800F) == (0x8000 | DRAW_TWO_PALETTES)) visible = (visible & HIDDEN) == HIDDEN ? HIDDEN : 0;
    OBJ_VISIBLE(new) = visible;
    W16(new + 0x10) = W16(maker + 0x10);
    W16(new + 0x14) = W16(maker + 0x14);
    OBJ_ATTR(new) = merged(OBJ_ATTR(new), OBJ_ATTR(maker), 0xF000);
    insert_in_order();
}

/* $BB9005: the script. A byte below $EF is a field of the object and a word for it; the others are commands. True: it failed (command $F7 only). */
static bool run_script(Script *s)
{
    for (;;) {
        ASSUME(s->at < 0xFFF0);                  /* no script runs over the end of its bank */
        u8 command = byte_at(s, 0);
        if (command < SPAWN_END) {
            ASSUME(in_low_memory(s->object));
            W16((u16)(s->object + command)) = word_at(s, 1);
            s->at += 3;
            continue;
        }
        if (command == SPAWN_END) { s->a = 0; s->object = 2 * (0xFF - SPAWN_END); return false; }      /* X is left as the command's place in the table */
        ASSUME(in_low_memory(NewObject));
        u16 new = s->object = NewObject;
        switch (command) {
        case SPAWN_END_BEHIND:
            OBJ_ORDER(new) &= ~0x0040;
            s->a = OBJ_ATTR(new) = merged(OBJ_ATTR(new), 0x2000, ATTR_PRIORITY);
            return false;
        case SPAWN_TYPE: set_type(new, word_at(s, 1)); s->at += 3; break;
        case SPAWN_PRIORITY:
            OBJ_ATTR(new) = merged(OBJ_ATTR(new), word_at(s, 1), 0xF000);
            if (SetupFlags & 0x0002) OBJ_ATTR(new) |= ATTR_PRIORITY;
            s->at += 3; break;
        case SPAWN_PRIORITY_RAW: OBJ_ATTR(new) = merged(OBJ_ATTR(new), word_at(s, 1), 0xF000); s->at += 3; break;
        case SPAWN_PALETTE:
            OBJ_ATTR(new) = merged(OBJ_ATTR(new), take_palette(word_at(s, 1)), ATTR_PALETTE);
            s->at += 3; break;
        case SPAWN_PALETTE_2: take_two_palettes(word_at(s, 1)); s->at += 3; break;
        case SPAWN_ANIMATION: start_animation_of_new(s, word_at(s, 1)); s->at += 3; break;
        case SPAWN_FRAME: OBJ_FRAME(new) = byte_at(s, 2) * 5 + rom16(FRAME_SETS + byte_at(s, 1) * 2); W16(0x42) = byte_at(s, 2); s->at += 3; break;
        case SPAWN_ORDER: OBJ_ORDER(new) = word_at(s, 1); insert_in_order(); s->at += 3; break;
        case SPAWN_CALL: run_inner_script(s, word_at(s, 1)); s->at += 3; break;
        case SPAWN_IF: {
            u16 address = word_at(s, 1);
            ASSUME(address < 0x1F00);            /* a word of low memory */
            run_inner_script(s, word_at(s, 3) & W16(address) ? word_at(s, 7) : word_at(s, 5));
            s->at += 9; break;
        }
        case SPAWN_GRAPHICS: if (!share_pictures(s)) { s->a = 0; return true; } s->at += 6; break;
        case SPAWN_BESIDE: place_beside(s); s->at += 3; break;
        case SPAWN_AT_POINT: OBJ_X(new) = W16(0x1867); OBJ_Y(new) = W16(0x1869); OBJ_ORDER(new) = 0x00F8; s->at += 1; break;
        case SPAWN_PATH: set_up_path(s); s->at += 12; break;
        case SPAWN_FIELD_FACING: {
            u16 value = word_at(s, 2);
            if (OBJ_ATTR(this_object()) & ATTR_FLIP_X) value = -value;
            W16(new + byte_at(s, 1)) = value;
            s->at += 4; break;
        }
        }
    }
}


/* $BB8FF9: a script at `at` in `bank` goes on writing; plain entries before its first command go to `object`. *s: what the original leaves in A, X, Y. */
static bool run_script_from(u8 bank, u16 at, u16 object, Script *s)
{
    ASSUME(script_is_rom(bank, at));
    *s = (Script){ bank, at, object, 0 };
    return !run_script(s);
}
bool run_spawn_script(u8 bank, u16 at) { Script s; return run_script_from(bank, at, NewObject, &s); }
static void leave(const Script *s, bool ok) { cpu.c = !ok; cpu.a = s->a; cpu.x = s->object; cpu.y = s->at; set_nz(cpu.a); }
NATIVE(0xBB8FF9, run_spawn_script, RTL, A | X | Y | C)
{
    ASSUME(cpu.x == NewObject);                /* every caller has the new object in X; a script of invented bytes that writes elsewhere is no case */
    Script s; bool ok = run_script_from(cpu.db, cpu.y, cpu.x, &s); leave(&s, ok);
}

/* $BB8FF1 (others call $BB858E): the script at Y in the scripts' bank writes the object in X */
NATIVE(0xBB8FF1, run_spawn_script_at, RTL, A | X | Y | C) { Script s; bool ok = run_script_from(SCRIPT_BANK, cpu.y, cpu.x, &s); leave(&s, ok); }
NATIVE(0xBB858E, enter_run_spawn_script_at, RTL, A | X | Y | C) { native_run_spawn_script_at(); }

/* $BB8FE3: the script of a kind writes NewObject from the start */
static bool write_new_object(u16 at, Script *s)
{
    u16 new = NewObject;
    ASSUME(in_low_memory(new));
    W16(new + 0x28) = 0; OBJ_COLLIDES(new) = 0; OBJ_XPUSH(new) = 0; OBJ_CONSTANTS(new) = 0; OBJ_PLACE(new) = 0; OBJ_MESSAGE(new) = 0;
    return run_script_from(SCRIPT_BANK, at, new, s);
}
static u16 script_of(u16 number) { ASSUME(number < 0xDE00); return rom16(SPAWN_TABLE + number); }
static u16 script_of_kind(u16 kind) { ASSUME(kind < 0xFF00); return rom16(SPAWN_BY_KIND + kind); }

/* $BB8FDD: the script `number` writes NewObject once more */
bool run_spawn_script_by_number(u16 number) { Script s; return write_new_object(script_of(number), &s); }
NATIVE(0xBB8FDD, run_spawn_script_by_number, RTL, A | X | Y | C) { Script s; bool ok = write_new_object(script_of(cpu.y), &s); leave(&s, ok); }

static void made_in_play(u16 new) { OBJ_PLACE(new) = 0; OBJ_PLACE_FLAGS(new) = 5; }
static bool not_made(u16 at, Script *s) { *s = (Script){ SCRIPT_BANK, at, NewObject, 0 }; return false; }
static void leave_spawn(const Script *s, bool ok) { cpu.c = !ok; cpu.x = s->object; cpu.y = s->at; }

/* $BB8F12: a new object without a place for tiles of its own. False: no free block (NewObject = $080A then) or the script failed. */
static bool spawn_no_slot_at(u16 at, Script *s)
{
    if (!find_free_object()) return not_made(at, s);
    made_in_play(NewObject);
    OBJ_VISIBLE(NewObject) = 0;
    return write_new_object(at, s);
}
bool spawn_no_slot(u16 number) { Script s; return spawn_no_slot_at(script_of(number), &s); }
NATIVE(0xBB8F12, spawn_no_slot, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_no_slot_at(script_of(cpu.y), &s)); }
/* $BB8F18 (others call $BB85CA): the same with the script's place in Y instead of its number */
NATIVE(0xBB8F18, spawn_no_slot_from, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_no_slot_at(cpu.y, &s)); }
NATIVE(0xBB85CA, enter_spawn_no_slot_from, RTL, X | Y | C) { native_spawn_no_slot_from(); }

/* $BB8F34: a new object that is not drawn and has no picture */
static bool spawn_hidden_at(u16 at, Script *s)
{
    if (!find_free_object()) return not_made(at, s);
    u16 new = NewObject;
    made_in_play(new);
    OBJ_FRAME_SHOWN(new) = 0; OBJ_FRAME(new) = 0; OBJ_VISIBLE(new) = HIDDEN; OBJ_GROUND(new) = 0; OBJ_ATTR(new) = 0;
    return write_new_object(at, s);
}
bool spawn_hidden(u16 number) { Script s; return spawn_hidden_at(script_of(number), &s); }
NATIVE(0xBB8F34, spawn_hidden, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_hidden_at(script_of(cpu.y), &s)); }
/* $BB8F3A (others call $BB8603): by the script's place */
NATIVE(0xBB8F3A, spawn_hidden_from, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_hidden_at(cpu.y, &s)); }
NATIVE(0xBB8603, enter_spawn_hidden_from, RTL, X | Y | C) { native_spawn_hidden_from(); }
/* $BB8F2C: the same by the kind of the levels' lists (never seen running) */
NATIVE(0xBB8F2C, spawn_hidden_kind, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_hidden_at(script_of_kind(cpu.y), &s)); }

/* $BB8F78: a free block and one place for its tiles -> NewObject. False: none; a block that was found stays free. */
bool find_object_with_slot(void)
{
    if (!find_free_object() || !take_sprite_slot(NewObject)) return false;
    OBJ_FRAME_SHOWN(NewObject) = 0; OBJ_VISIBLE(NewObject) = 0; OBJ_GROUND(NewObject) = 0;
    return true;
}
NATIVE(0xBB8F78, find_object_with_slot, RTS, X | C) { cpu.c = !find_object_with_slot(); cpu.x = NewObject; }

/* $BB8FC8: the same with `count` places in a row */
bool find_object_with_slots(u16 count)
{
    u16 end;
    if (!find_free_object() || !take_sprite_slots(NewObject, count, &end)) return false;
    OBJ_FRAME_SHOWN(NewObject) = 0; OBJ_VISIBLE(NewObject) = 0; OBJ_GROUND(NewObject) = 0;
    return true;
}
NATIVE(0xBB8FC8, find_object_with_slots, RTS, X | C) { cpu.c = !find_object_with_slots(cpu.a); cpu.x = NewObject; }

/* $BB8F61: the usual way: a new object with one place for tiles, written by script `number` */
static bool spawn_at(u16 at, Script *s)
{
    if (!find_object_with_slot()) return not_made(at, s);
    made_in_play(NewObject);
    return write_new_object(at, s);
}
bool spawn(u16 number) { Script s; return spawn_at(script_of(number), &s); }
/* the same for a caller that goes on with the original's X and Y: *x = the block that the script wrote to last, *y = where the script ended */
bool spawn_leaving(u16 number, u16 *x, u16 *y) { Script s; bool ok = spawn_at(script_of(number), &s); *x = s.object; *y = s.at; return ok; }
NATIVE(0xBB8F61, spawn, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_at(script_of(cpu.y), &s)); }
/* $BB8F67 (others call $BB85CD): by the script's place */
NATIVE(0xBB8F67, spawn_from, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_at(cpu.y, &s)); }
NATIVE(0xBB85CD, enter_spawn_from, RTL, X | Y | C) { native_spawn_from(); }
/* $BB8F59: the same for a kind of the levels' lists (table $FF0040) */
bool spawn_kind(u16 kind) { Script s; return spawn_at(script_of_kind(kind), &s); }
NATIVE(0xBB8F59, spawn_kind, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_at(script_of_kind(cpu.y), &s)); }

/* $BB8FA4: with `count` places in a row; $BB8FAE: with two */
static bool spawn_with_slots_at(u16 at, u16 count, Script *s)
{
    if (!find_object_with_slots(count)) return not_made(at, s);
    made_in_play(NewObject);
    return write_new_object(at, s);
}
bool spawn_with_slots(u16 number, u16 count) { Script s; return spawn_with_slots_at(script_of(number), count, &s); }
NATIVE(0xBB8FA4, spawn_with_slots, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_with_slots_at(script_of(cpu.y), cpu.a, &s)); }
bool spawn_two_slots(u16 number) { return spawn_with_slots(number, 2); }
NATIVE(0xBB8FAE, spawn_two_slots, RTL, X | Y | C) { Script s; leave_spawn(&s, spawn_with_slots_at(script_of(cpu.y), 2, &s)); }

/* $BB9474: removes another object than the one being run */
void remove_other_object(u16 object)
{
    u16 running = CurObject;
    CurObject = object;
    remove_object();
    CurObject = running;
}
NATIVE(0xBB9474, remove_other_object, RTL, X) { remove_other_object(cpu.x); cpu.x = CurObject; }
