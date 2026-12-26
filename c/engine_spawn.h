/* c/engine_spawn.c: making objects. Not yet part of engine.h because c/enemies.h has wrappers of the same names; it will be once those are gone. */
#ifndef ENGINE_SPAWN_H
#define ENGINE_SPAWN_H
#include "object.h"
/* c/engine_spawn.c: `number` = offset into the table of scripts $FF218C. All return false when nothing was made. */
bool spawn(u16 number);                                /* $BB8F61 (others call $BB8585): one place for tiles; -> NewObject */
bool spawn_leaving(u16 number, u16 *x, u16 *y);        /* spawn(), and what the original leaves in X and Y */
bool spawn_kind(u16 kind);                             /* $BB8F59: by the kind of the levels' lists */
bool spawn_no_slot(u16 number);                        /* $BB8F12 ($BB85B8) */
bool spawn_hidden(u16 number);                         /* $BB8F34 ($BB85B5) */
bool spawn_two_slots(u16 number);                      /* $BB8FAE ($BB8588) */
bool spawn_with_slots(u16 number, u16 count);          /* $BB8FA4 */
bool run_spawn_script_by_number(u16 number);           /* $BB8FDD: writes NewObject once more */
bool run_spawn_script(u8 bank, u16 at);                /* $BB8FF9: a script anywhere in the ROM goes on writing NewObject */
bool find_object_with_slot(void);                      /* $BB8F78 */
bool find_object_with_slots(u16 count);                /* $BB8FC8 */
bool take_sprite_slots(u16 object, u16 count, u16 *end);   /* $BB9529 */
u16  take_palette(u16 number);                         /* $BB95C8 ($BB859A): its bits for OBJ_ATTR; 0 also when all 8 are in use */
bool find_palette(u16 number, u16 *bits);               /* the same; false: none was free */
void palette_source(void);                             /* $BB9644 */
void remove_other_object(u16 object);                  /* $BB9474 */
#endif
