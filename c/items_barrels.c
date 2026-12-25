/* Barrels and what belongs to them, $BEC873-$BEE9FF: the parts that are in C so far. docs/items.md
 * A barrel that bursts leaves five pieces (spawns $14-$1C) and is gone from the level for good (forget_place). */
#include "items_barrels.h"

/* the fixed box `number`; what it leaves in A is the message of the test that follows, as in the original */
static inline bool kong_takes_in_box(u16 number) { cpu.a = number; original(0xBCE43C, RTL); return kong_takes(cpu.a); }

/* $BEDAF7: the five pieces */
void barrel_pieces(void)
{
    spawn(0x0014);
    spawn_no_slot(0x0016);
    spawn_no_slot(0x0018);
    spawn_no_slot(0x001A);
    spawn_no_slot(0x001C);
}
NATIVE(0xBEDAF7, barrel_pieces, RTL, 0) { barrel_pieces(); }

/* $BEDADB: the barrel bursts. Its block is free already when the pieces are made; for that time its type is 1, so that the block is not taken */
void burst_barrel(void)
{
    forget_place();
    remove_object_one_slot();
    OBJ_TYPE(CurObject)++;
    play_sound(0x060C);
    barrel_pieces();
    OBJ_TYPE(CurObject) = 0;
}
NATIVE(0xBEDADB, burst_barrel, RTS, X) { burst_barrel(); cpu.x = CurObject; }

/* ---- type $2B8: what belongs to a barrel (its arrow, probably); +4A = the barrel, which clears it when it goes ---- */
static void barrel_part(u16 o)
{
    if (W16(o + 0x4A) == 0) { remove_object(); return; }
    if (W16(o + 0x40) != 0) animate();
}
NATIVE(0xBEC8C8, barrel_part, OBJ, 0) { barrel_part(entered_object()); }

/* ---- types $034, $2B0: something that only moves, something that only shows its animation ---- */
static void moving_picture(void) { animate(); move_by_program(); remove_if_away(); }
NATIVE(0xBED196, moving_barrel_picture, OBJ, 0) { entered_object(); moving_picture(); }
NATIVE(0xBEE17B, plain_barrel_picture, OBJ, 0) { entered_object(); animate(); }

/* ---- type $2E0: a barrel that makes the Kong flash for +5C frames (ShockTime: unhurt for that time, probably) ---- */
static void flash_barrel(u16 o)
{
    load_own_hit_box();
    if (!kong_takes(0)) { gone_when_away(); return; }
    ShockTime = OBJ_5C(o);
    play_sound(0x060C);
    barrel_pieces();
    remove_object_one_slot();
}
NATIVE(0xBED1A5, flash_barrel, OBJ, 0) { flash_barrel(entered_object()); }

/* ---- type $2E8: it strikes what touches it (mask $240, message $20) ---- */
static void striking_thing(void)
{
    load_own_hit_box();
    strike(0x0240, 0x0020);
    animate();
}
NATIVE(0xBED249, striking_thing, OBJ, 0) { entered_object(); striking_thing(); }

/* ---- a thing that moves by its program around a place of its own: +2C, +32 = that place, +54, +56 = where it was drawn last ---- */
/* $BED279, $BED25E (this one also sets the low bits of +26) */
void begin_own_place(u16 o)
{
    W16(o + 0x54) = OBJ_2C(o) = OBJ_X(o);
    W16(o + 0x56) = OBJ_32(o) = OBJ_Y(o);
    OBJ_58(o) = 0;
}
/* Y and the carry stay as they were, and callers go on with them ($BED711, $BED46A) */
NATIVE(0xBED279, begin_own_place, RTL, X | Y | C) { begin_own_place(this_object()); cpu.x = CurObject; }
NATIVE(0xBED25E, begin_own_place_marked, RTL, X | Y | C)
{
    u16 o = this_object();
    W16(o + 0x54) = OBJ_2C(o) = OBJ_X(o);
    W16(o + 0x56) = OBJ_32(o) = OBJ_Y(o);
    W16(o + 0x26) = (W16(o + 0x26) & 0xC000) | 0x8001;
    OBJ_58(o) = 0;
    cpu.x = o;
}
/* $BED28A: the program moves the place, the thing stays where it is drawn */
void move_own_place(u16 o)
{
    W16(o + 0x54) = OBJ_X(o);
    W16(o + 0x56) = OBJ_Y(o);
    OBJ_X(o) = OBJ_2C(o);
    OBJ_Y(o) = OBJ_32(o);
    move_by_program();
    u16 x = OBJ_X(o), y = OBJ_Y(o);
    OBJ_X(o) = OBJ_2C(o); OBJ_2C(o) = x;
    OBJ_Y(o) = OBJ_32(o); OBJ_32(o) = y;
}
NATIVE(0xBED28A, move_own_place, RTS, X) { move_own_place(CurObject); cpu.x = CurObject; }

/* ---- type $2C8: the barrel of the half-way point. Type $2C4: the barrel that holds the other Kong ---- */
static void halfway_barrel(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (Entrance != 1) { save_checkpoint(); OBJ_STATE(o)++; return; }
        /* the level began here: it goes on as type $2BC in state 3 ($BEDC07) */
        OBJ_ROUTINE(o) = 0xDC06;
        OBJ_STATE(o) = 3;
        start_barrel(o, 3);
        return;
    case 1:
        if (kong_takes_in_box(0x0012)) { free_partner_too(); burst_barrel(); return; }
        animate();
        gone_when_away();
        return;
    default: ASSUME(!"type $2C8 has states 0 and 1");
    }
}
NATIVE(0xBED2B3, halfway_barrel, OBJ, 0) { halfway_barrel(entered_object(), entered_state()); }

static void partner_barrel(u16 state)
{
    ASSUME(state == 0);                 /* its table has one entry */
    if (!(GameFlags & 0x4000)) {
        load_own_hit_box();
        if (kong_takes_it()) { free_partner_too(); burst_barrel(); return; }
    }
    animate();
    gone_when_away();
}
NATIVE(0xBED2FE, partner_barrel, OBJ, 0) { entered_object(); partner_barrel(entered_state()); }
