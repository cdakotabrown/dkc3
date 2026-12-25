/* Routines of the animation scripts, part 9: the doors into the numbered steps of the enemies' own code (area enemies, $B6F54C)
 * and into the things' numbered calls ($B5F358): `lda #n : jmp $B9BC42`, 45 times, and their like. docs/anims.md
 *
 * All that this C does is call the other area's routine. It does so with original_from(), which leaves on the stack the return
 * address that the original's own `jsl` leaves ($B9BC45, $B9BCA3): a step that does not suit the object reads the object's fields as
 * pointers, and one that points into the stack finds that address (docs/anims.md, "Not in C" tells how this was found). */
#include "anims.h"

/* area enemies: step `number` of the list at $B6F553 for the object being run; what it leaves in X is the callers' business.
 * The step works on the object being run: that must be a block. */
static void enemy_step(u16 number) { ASSUME(has_block(CurObject)); cpu.a = number; original_from(0xB6F54C, RTL, 0xB9BC46); }
/* area things: call `number` of the list at $B5F358 */
static void thing_call(u16 number) { ASSUME(has_block(CurObject)); cpu.a = number; original_from(0xB5F358, RTL, 0xB9BCA4); }

/* $B9BB7E, $B9BB8A: a step of the enemies' code first (`jsr $B9BC42`, so that door's return address lies on the stack, too); the
 * turn is then asked of the object that the step leaves in X */
static void step_and_turn(u16 step, u16 animation, u32 back)
{
    ASSUME(has_block(CurObject)); cpu.a = step; original_from(0xB9BC42, RTS, back);
    turn_to_wanted(object_left_in_x(), animation);
}
NATIVE(0xB9BB7E, step_38_and_turn, RTS, 0) { step_and_turn(0x38, 0x026F, 0xB9BB84); }
NATIVE(0xB9BB8A, step_35_and_turn, RTS, 0) { step_and_turn(0x35, 0x022D, 0xB9BB90); }

/* ---- the enemies' numbered steps, mostly after each step of an animation. $B9BC42 takes the number from the script (command $84). ---- */
/* $B9BC42: the number is in A, from the script's word or from one of the routines below. 91 numbers, 2 and 78 are empty. */
NATIVE(0xB9BC42, script_enemy_step, RTS, X) { ASSUME(cpu.a < 91 && cpu.a != 2 && cpu.a != 78); enemy_step(cpu.a); }
NATIVE(0xB9BBE5, enemy_step_58, RTS, 0) { enemy_step(0x58); }      /* no script names it */
NATIVE(0xB9BBEA, enemy_step_00, RTS, 0) { enemy_step(0x00); }
NATIVE(0xB9BBEF, enemy_step_4c, RTS, 0) { enemy_step(0x4C); }
NATIVE(0xB9BBF4, enemy_step_42, RTS, 0) { enemy_step(0x42); }
NATIVE(0xB9BBF9, enemy_step_41, RTS, 0) { enemy_step(0x41); }
NATIVE(0xB9BBFE, enemy_step_3e, RTS, 0) { enemy_step(0x3E); }
NATIVE(0xB9BC03, enemy_step_39, RTS, 0) { enemy_step(0x39); }
NATIVE(0xB9BC08, enemy_step_2c, RTS, 0) { enemy_step(0x2C); }
NATIVE(0xB9BC0D, enemy_step_2a, RTS, 0) { enemy_step(0x2A); }
NATIVE(0xB9BC12, enemy_step_29, RTS, 0) { enemy_step(0x29); }      /* no script names it */
NATIVE(0xB9BC17, enemy_step_27, RTS, 0) { enemy_step(0x27); }
NATIVE(0xB9BC1C, enemy_step_26, RTS, 0) { enemy_step(0x26); }
NATIVE(0xB9BC21, enemy_step_21, RTS, 0) { enemy_step(0x21); }
NATIVE(0xB9BC26, enemy_step_20, RTS, 0) { enemy_step(0x20); }
NATIVE(0xB9BC2B, enemy_step_1f, RTS, 0) { enemy_step(0x1F); }      /* no script names it */
NATIVE(0xB9BC30, enemy_step_01, RTS, 0) { enemy_step(0x01); }
NATIVE(0xB9BC35, enemy_step_0c, RTS, 0) { enemy_step(0x0C); }
NATIVE(0xB9BC3A, enemy_step_0a, RTS, 0) { enemy_step(0x0A); }
NATIVE(0xB9BC3F, enemy_step_06, RTS, 0) { enemy_step(0x06); }
NATIVE(0xB9BC47, enemy_step_07, RTS, 0) { enemy_step(0x07); }
NATIVE(0xB9BC4C, enemy_step_08, RTS, 0) { enemy_step(0x08); }
NATIVE(0xB9BC51, enemy_step_11, RTS, 0) { enemy_step(0x11); }
NATIVE(0xB9BC56, enemy_step_12, RTS, 0) { enemy_step(0x12); }      /* no script names it */
NATIVE(0xB9BC5B, enemy_step_13, RTS, 0) { enemy_step(0x13); }
NATIVE(0xB9BC60, enemy_step_15, RTS, 0) { enemy_step(0x15); }
NATIVE(0xB9BC65, enemy_step_18, RTS, 0) { enemy_step(0x18); }      /* no script names it */
NATIVE(0xB9BC6A, enemy_step_1c, RTS, 0) { enemy_step(0x1C); }
NATIVE(0xB9BC6F, enemy_step_52, RTS, 0) { enemy_step(0x52); }
NATIVE(0xB9BC74, enemy_step_53, RTS, 0) { enemy_step(0x53); }

/* ---- the things' numbered calls. $B9BCA0 takes the number from the script. ---- */
/* The list $B5F35F has 47 words; 7, 9, 0B, 0F, 10, 11 are 0. */
NATIVE(0xB9BC98, thing_call_2a, RTS, 0) { thing_call(0x2A); }
NATIVE(0xB9BC9D, thing_call_1a, RTS, 0) { thing_call(0x1A); }

/* $B9BCA0 (`jsl $B5F358 : rts`): the number is in A, from the script's word */
NATIVE(0xB9BCA0, script_thing_call, RTS, 0)
{
    u16 n = cpu.a;
    ASSUME(n < 47 && n != 7 && n != 9 && n != 0x0B && n != 0x0F && n != 0x10 && n != 0x11);
    thing_call(n);
}
