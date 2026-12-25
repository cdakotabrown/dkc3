/* The engine: the way in for other banks: jumps at $B9A000-$B9A01D, $B9E000-$B9E023, $BB8585-$BB8614, $BCE2D1-$BCE2EE and $BEC000-$BEC04D that lead to this area's
 * routines, three bytes each, in the order of the ROM. Where a jump leads into the middle of a routine the C stands with that one ($B9E009, $B9E00C: engine_programs_c.c;
 * $BB858E, $BB85CA, $BB85CD, $BB8603: engine_spawn.c; $BB85A0: engine.c; $BEC027: engine_contact.c). docs/objects.md
 * Other banks call these with jsl (or jml, those marked OBJ and LEAVE); each is the routine of its name and leaves what that one leaves. */
#include "game.h"

#define SAME_AS(routine) { void native_##routine(void); native_##routine(); }

NATIVE(0xB9A000, enter_set_animation, RTL, A | X | Y | C)              SAME_AS(set_animation)               /* $B9A0BA */
NATIVE(0xB9A01B, enter_set_other_kong_animation, RTL, A | X | Y | C)   SAME_AS(set_other_kong_animation)    /* $B9A091 */
NATIVE(0xB9E000, enter_move_by_program, RTL, X | Y | C)                SAME_AS(move_by_program)             /* $B9E02A */
NATIVE(0xB9E003, enter_move_by, RTL, X | Y | C)                        SAME_AS(move_by)                     /* $B9E02E */
NATIVE(0xB9E006, enter_move_with_ground, RTL, X | Y | C)               SAME_AS(move_with_ground)            /* $B9EEA0 */
NATIVE(0xB9E021, enter_put_beside_kong, RTL, X)                        SAME_AS(put_beside_kong)             /* $B9F7CA */
NATIVE(0xBB8585, enter_spawn, RTL, X | Y | C)                          SAME_AS(spawn)                       /* $BB8F61 */
NATIVE(0xBB8588, enter_spawn_two_slots, RTL, X | Y | C)                SAME_AS(spawn_two_slots)             /* $BB8FAE */
NATIVE(0xBB858B, enter_run_spawn_script_by_number, RTL, A | X | Y | C) SAME_AS(run_spawn_script_by_number)  /* $BB8FDD */
NATIVE(0xBB8597, enter_remove_object_one_slot, RTL, X | Y | C)         SAME_AS(remove_object_one_slot)      /* $BB948D */
NATIVE(0xBB859A, enter_take_palette_far, RTL, A | X | Y | C)           SAME_AS(take_palette_far)            /* $BB95C4 */
NATIVE(0xBB85A3, enter_remove_to_come_back, RTL, C)                    SAME_AS(remove_to_come_back)         /* $BBAB04 */
NATIVE(0xBB85A6, enter_is_away_with_home, RTL, C)                      SAME_AS(is_away_with_home)           /* $BBAB3B */
NATIVE(0xBB85A9, enter_mark_place, RTL, 0)                             SAME_AS(mark_place)                  /* $BBADC1 */
NATIVE(0xBB85AF, enter_leave_group, RTL, 0)                            SAME_AS(leave_group)                 /* $BBAC30 */
NATIVE(0xBB85B2, enter_leave_group_if_away, RTL, 0)                    SAME_AS(leave_group_if_away)         /* $BBAC47 */
NATIVE(0xBB85B5, enter_spawn_hidden, RTL, X | Y | C)                   SAME_AS(spawn_hidden)                /* $BB8F34 */
NATIVE(0xBB85B8, enter_spawn_no_slot, RTL, X | Y | C)                  SAME_AS(spawn_no_slot)               /* $BB8F12 */
NATIVE(0xBB85C1, enter_run_objects, RTL, 0)                            SAME_AS(run_objects)                 /* $BBB8A5 */
NATIVE(0xBB85C4, enter_set_type_far, RTL, X | Y)                       SAME_AS(set_type_far)                /* $BBB880 */
NATIVE(0xBB85E8, enter_remove_other_object, RTL, X)                    SAME_AS(remove_other_object)         /* $BB9474 */
NATIVE(0xBB85EB, enter_free_sprite_slot_far, RTL, X | Y | C)           SAME_AS(free_sprite_slot_far)        /* $BB9573 */
NATIVE(0xBB85EE, enter_take_sprite_slot_far, RTL, X | C)               SAME_AS(take_sprite_slot_far)        /* $BB9503 */
NATIVE(0xBB85F7, enter_spawn_with_slots, RTL, X | Y | C)               SAME_AS(spawn_with_slots)            /* $BB8FA4 */
NATIVE(0xBB85FD, enter_renew_kong_palettes, RTL, A | X | Y)            SAME_AS(renew_kong_palettes)         /* $BB9772 */
NATIVE(0xBB8600, enter_renew_active_kong_palette, RTL, A | X | Y)      SAME_AS(renew_active_kong_palette)   /* $BB9776 */
NATIVE(0xBB8609, enter_take_two_palettes_far, RTL, X | Y)              SAME_AS(take_two_palettes_far)       /* $BB9144 */
NATIVE(0xBB860C, enter_spawn_kind, RTL, X | Y | C)                     SAME_AS(spawn_kind)                  /* $BB8F59 */
NATIVE(0xBB860F, enter_renew_other_kong_palette, RTL, A | X | Y)       SAME_AS(renew_other_kong_palette)    /* $BB975F */
NATIVE(0xBB8612, enter_spawn_hidden_kind, RTL, X | Y | C)              SAME_AS(spawn_hidden_kind)           /* $BB8F2C */
NATIVE(0xBCE2D1, enter_kong_fixed_first_box, RTL, 0)                   SAME_AS(kong_fixed_first_box)        /* $BCE343 */
NATIVE(0xBCE2DA, enter_found_is_kongs_second_box, RTL, C)              SAME_AS(found_is_kongs_second_box)   /* $BCE82F */
NATIVE(0xBCE2E3, enter_want_own_second_box, RTL, C)                    SAME_AS(want_own_second_box)         /* $BCE847 */
NATIVE(0xBCE2EC, enter_box_at, RTL, 0)                                 SAME_AS(box_at)                      /* $BCE8A3 */
NATIVE(0xBEC000, enter_strike, RTL, X | Y | C)                         SAME_AS(strike)                      /* $BEC1B1 */
NATIVE(0xBEC003, enter_touches_object, RTL, X | Y | C)                 SAME_AS(touches_object)              /* $BEC25E */
NATIVE(0xBEC009, enter_kong_contact, RTL, A | X | Y | C | Z)           SAME_AS(kong_contact)                /* $BEC2F9 */
NATIVE(0xBEC012, enter_kong_takes, RTL, X | Y | C)                     SAME_AS(kong_takes)                  /* $BEC176 */
NATIVE(0xBEC018, enter_stand_on_box, RTL, A | C | Z)                   SAME_AS(stand_on_box)                /* $BEC04E */
NATIVE(0xBEC021, enter_contact_puff_far, RTL, X)                       SAME_AS(contact_puff_far)            /* $BEC1E0 */
NATIVE(0xBEC024, enter_kong_contact_3, RTL, A | X | Y | C | Z)         SAME_AS(kong_contact_3)              /* $BEC2FB */
NATIVE(0xBEC042, enter_carry_rider_far, RTL, A | X | Y | Z | N)        SAME_AS(carry_rider_far)             /* $BEC0CB */
NATIVE(0xBEC04B, enter_active_kong_is_out_of_reach, RTL, C)            SAME_AS(active_kong_is_out_of_reach) /* $BEC2DD */
