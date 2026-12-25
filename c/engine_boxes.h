/* c/engine_boxes.c: hit boxes. Not yet part of engine.h because c/enemies.h has wrappers of some of these names. */
#ifndef ENGINE_BOXES_H
#define ENGINE_BOXES_H
enum { KONG_TEST_ACTIVE = 0xE59E, KONG_TEST_OTHER = 0xE58E };     /* bank $BC: what the pointer at $1864 holds */
enum { BOX_COPIED, BOX_EMPTY, BOX_NONE };
void clear_hit_boxes(void);              /* $BCE2F5 */
void kong_fixed_box(u16 number);         /* $BCE321 ($BCE2CE) */
void kong_second_box(u16 number);        /* $BCE365 ($BCE2EF) */
void kong_box(u16 second);               /* $BCE376 ($BCE2D4) */
void carried_box(u16 object);            /* $BCE3B7 ($BCE2F2) */
void other_kong_box(void);               /* $BCE3FC ($BCE2D7) */
void load_hit_box(void);                 /* $BCE425: the object being run */
void fixed_hit_box(u16 number);          /* $BCE43C */
bool touches_active_kong(u16 mask);      /* $BCE59E: -> OtherObject, $1852 */
bool touches_a_kong(u16 mask);           /* $BCE58E */
bool touches_kong_only(u16 mask);        /* $BCE5AE */
bool touches_next_kong(void);            /* $BCE5BC: after a test that found a Kong: the next one to ask (the active Kong, then what it carries) */
bool find_touching(u16 mask);            /* $BCE75E: -> OtherObject, its box at $D8 */
bool find_next_touching(void);           /* $BCE779 */
int  found_is_kongs_whole_box(void);     /* $BCE837 ($BCE2DD) */
int  found_is_kongs_box(void);           /* $BCE83F ($BCE2E0) */
int  want_search_box(void);              /* $BCE84F ($BCE2E6) */
int  want_own_box(void);                 /* $BCE857 ($BCE2E9) */
void box_at(u16 frame, u16 x, u16 y, bool flipped);   /* $BCE8A3 ($BCE2EC) */
void kong_fixed_first_box(u16 number);    /* $BCE343: never seen running */
int  found_is_kongs_second_box(void);     /* $BCE82F: never seen running */
int  want_own_second_box(void);           /* $BCE847: never seen running */
#endif
