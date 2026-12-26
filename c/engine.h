/* c/engine*.c: the object engine, what everybody calls. docs/objects.md; the fields are in c/object.h */
#ifndef ENGINE_H
#define ENGINE_H
#include "object.h"
enum { DEFERRED_SIZE = 5 };
void set_type(u16 object, u16 type);                   /* $BBB884 */
void freeze(u16 flags, u16 frames);                    /* $BBB9DD: FREEZE_... */
void unfreeze(void);                                   /* $BBB9E4 */
void defer_call(u16 address, u8 bank);                 /* $BBBA95: called for the object being run when all have run */
void run_deferred_calls(void);                         /* $BBBA8F */
void record_trail(void);                               /* $BBB9EB */
void clear_order_list(void);                           /* $BB8EFD */
bool find_free_object(void);                           /* $BB8F8B: -> NewObject; false = none */
bool take_sprite_slot(u16 object);                     /* $BB9507: false = none free */
void free_sprite_slot(u16 object);                     /* $BB9577 */
void free_sprite_slots(u16 object);                    /* $BB9596 */
bool give_palette_back(u16 object);                    /* $BB9726: true = others still use it */
void insert_in_order(void);                            /* $BB90BC: NewObject, after its OBJ_ORDER was changed */
void free_object(void);                                /* $BB9497: the object being run */
void remove_object_one_slot(void);                     /* $BB948D */
void remove_object(void);                              /* $BB9482: the object being run, with what it holds */
void forget_place(void);                               /* $BBAD15: the object being run will not come back */
/* c/engine_run.c */
bool run_all_objects(u32 back);                        /* $BBB8A5 for the C of a frame that has `jsl $BB85C1`; back: the address behind that jsl. false: the level was left, do nothing more (c/engine_run.c) */
bool end_objects_loop(void);                            /* for the Kongs' state $4E, which ends run_objects() from inside: true = the loop stops behind this object, false = run the original's `rtl` (c/engine_run.c) */
bool object_routine_exists(u16 routine, u8 bank);          /* a routine that the game gives to a block (address - 1 and bank): a type's, or one of three written directly */
/* The table of the groups' lists ($1780): only the loading of a level sets it ($BBA5A9, c/world_things.c), to a place in the lists'
 * area $7E4180-$7E617F, 32 words long. With an invented address the original reads something else, perhaps on into $7F. */
static inline bool group_table_exists(void) { return W16(0x1780) >= 0x4180 && W16(0x1780) <= 0x6140; }
/* c/engine_contact.c */
enum { NOT_STRUCK, STRUCK, STRUCK_OTHERWISE };
int  was_struck(u16 mask);                             /* $BEC2A3 (others call $BEC006) */
bool find_object_in_box(u16 mask, u16 *last);          /* $BCE8EA: -> OtherObject */
bool find_next_object_in_box(u16 *last);               /* $BCE905 */
/* c/engine_move.c */
void add_x_speed(u16 object);                          /* $B9E0EC */
void add_y_speed(u16 object);                          /* $B9E108 */
void add_speeds(u16 object);                           /* $B9E0E9 */
void apply_gravity(void);                              /* $B9EE78: the object being run */
void approach_x_target(u16 rate);                      /* $B9F4B0: rate = 0..25, see approach_step() */
void approach_y_target(u16 rate);                      /* $B9F478 */
bool turn_to_x_target(void);                           /* $B9EE6E: with the rate of the object's kind; the result is the carry the original leaves */
bool turn_to_y_target(void);                           /* $B9EE64 */
#endif
