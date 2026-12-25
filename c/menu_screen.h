/* What the screens of c/menu*.c share: the tilemap buffer, their variables (the map's screens use the same memory for other things), the helpers. */
#ifndef MENU_SCREEN_H
#define MENU_SCREEN_H
#include "menu.h"
#include "object.h"
#include "sound.h"

enum { TILEMAP = 0xF000 /* $7EF000: 32 x 32 tiles, sent to VRAM $7C00 or $7400 */, SPRITE_TEXTS = 0x1C41, NAME_TEXT = 0x1C97, HDMA = 0xA15A /* $7EA15A: the tables of the screen's HDMA */ };
#define TextShift     W16(0x0036)      /* added to the offsets of numbers and large letters */
#define TextAttr      W16(0x0038)      /* palette and priority of the letters put into the tilemap */
#define MenuFlags     W16(0x1C35)
#define Cursor        W16(0x1C37)      /* 0-2 a file, 3-6 the row below: copy, erase, stereo or mono, language */
#define CursorMax     W16(0x1C39)      /* how far down it may go */
#define MenuTask      W16(0x1C3B)      /* 0 choosing; 7 erase: which file; 10 copy: which file; 13 copy: where to. In the panel: the choice shown */
#define Blink         W16(0x1C3D)      /* the cursor's row: 0 lit, negative blinks, else frames that it still blinks */
#define SpriteTextEnd W16(0x1C3F)      /* end of the list at $1C41 */
#define SpriteAttrA   W16(0x1C81)      /* palette of the sprite letters */
#define MenuCount     W16(0x1C83)      /* counts whatever is being done */
#define FileUsed      W16(0x1C85)
#define LockTime      W16(0x1C87)      /* frames until the pad is read again */
#define CopySource    W16(0x1C89)
#define SpriteAttrB   W16(0x1C8D)      /* palette of the sprite digits */
#define PanelChoice   W16(0x1C8F)      /* 0 one player, 1 two as a team, 2 two by turns */
#define NamePos       W16(0x1C91)      /* letter of the name that is being chosen, 5 = END; for the panel: where it slides to */
#define NameCursorY   W16(0x1C93)
#define TextRow       W16(0x1C95)      /* offset of the cursor's file in the tilemap */
#define NameLimit     W8(0x1C9E)       /* letters to choose from, + 1 */
#define NAME_LETTERS  0x1CA0           /* six bytes: the number of each letter chosen */
#define LargeAttr     W16(0x1CAE)
#define OptionBits    W16(0x1CB0)      /* which pieces of the lower row are drawn into VRAM in the next frame */
#define ChosenPanel   W16(0x1CB2)
#define TEXT_BUFFER   0x1CB4
#define TextBufferPos W16(0x1CC8)
#define ListPos       W16(0x1CCA)
#define ListLine      W16(0x1CCC)
#define CodeStep      W16(0x1CCE)
#define FilePlayers   W16(0x1CD0)
#define RepeatWait    W16(0x1D81)
#define RepeatPad     W16(0x1D83)
enum { MENU_CODE = 0x0002, MENU_BUSY = 0x0004, MENU_TO_TITLE = 0x0008, MENU_TO_TOTALS = 0x0020, MENU_NAME_DONE = 0x0040, MENU_NAME = 0x0080, MENU_REDRAW = 0x0100,
       MENU_CHOSEN = 0x0200, MENU_PANEL = 0x1000, MENU_TO_MAP = 0x2000, MENU_LOCKED = 0x4000, MENU_ERASED = 0x8000, MENU_TO_MUSIC = 0x0001 };

static inline void leave_fading(void)      { original(0xB8807E, RTL); }

/* c/menu_text.c */
void text_to_tilemap(void);                            /* $809FED */
u16  put_text(u16 string, u16 offset);                 /* $80A41D */
u16  put_text_row(u16 string, u16 offset);             /* $80A417 */
u16  put_text_z(u16 string, u16 offset);               /* $80A439 */
void add_sprite_text(u16 place, u16 string);           /* $80A453 */
void draw_sprite_texts(void);                          /* $80A465 */
void sprite_text_z(u16 string, u16 place);             /* $80A52C */
void sprite_number(u16 value, u16 count, u16 place);   /* $80A4B2 */
void text_number(u16 value, u16 count, u16 offset);    /* $80A64A */
void large_number(u16 value, u16 count, u16 offset);   /* $80A4DC */
void large_text(u16 string, u16 offset);               /* $80A547 */
void large_text_at(u16 text);                          /* $80A59E */
void large_text_number(u16 number, u16 offset);        /* $80A58C */
u16  centre_text_at(u16 text, u16 row);                /* $80A5F3 */
u16  centre_text(u16 number, u16 row);                 /* $80A5DE */
u16  copy_text(u16 number, u16 to);                    /* $809F29 */
void fill_tilemap(u16 tile);                           /* $80B040 */
void upload_font(void);                                /* $80A7AA */
void font_to_buffer(void);                             /* $80BD0C */
void split_time(void);                                 /* $80A6A9 */
void split_time_of_file(void);                         /* $80A697 */
/* c/menu_file.c */
void start_screen(void);                               /* $809437 */
void unpack_menu_texts(void);                          /* $80957A */
bool fade_is_over(void);                               /* $809741 */
void lock_pad(u16 frames);                             /* $80A3E9 */
void refuse(void);                                     /* $80A3D8 */
void dim_row(u16 row);                                 /* $809DB7 */
void light_row(u16 row);                               /* $809DD0 */
void option_window(u16 option);                        /* $809DEE */
void new_headline(u16 text);                           /* $809E0F */
void reset_menu(void);                                 /* $809709 */
void back_to_choosing(u16 row);                        /* $809700 */
void point_to_file(u16 file);                          /* $809734 */
void show_file(void);                                  /* $80A1AA */
void empty_file_text(void);                            /* $80A188 */
void put_name(void);                                   /* $80A2A5 */
void arrows_one(void);                                 /* $80A257 */
void arrows_two(void);                                 /* $80A26D */
void next_row(void);                                   /* $80A369 */
void row_of_cursor(void);                              /* $80A35A */
void panel_words(void);                                /* $80A2DE */
void copy_names(void);                                 /* $809FA3 */
void erase_names(void);                                /* $809FBF */
bool erase_file(void);                                 /* $80A3C3 */
void copy_file(void);                                  /* $80A3F4 */
void auto_repeat(void);                                /* $80B28E (c/menu_file_obj.c) */
void end_frame(void);
void next_mode(u16 routine, u8 bank);
/* The frames here run the objects ($BB85C1). The loop jumps to the routine that each object carries; spawn() takes it from the table of types and
 * nothing in these screens changes it. An invented routine is no state of the game: it leads into the middle of other code, and so does a state behind a type's table:
 * what happens then depends on what old calls left below the stack, which the C does not keep. */
static inline bool objects_have_their_routines(void)
{
    /* the Kong that the objects' and the sprites' code looks at ($04F9: an object, or what an earlier screen left) is not in the stack page: fields
     * of an object there are the original's return addresses (seen with an invented $01xx: two bytes written through it differed) */
    if (W16(0x04F9) >= 0x0100 - OBJECT_SIZE && W16(0x04F9) < 0x0200) return false;
    for (u16 o = OBJECTS_FIRST; o < OBJECTS_END; o += OBJECT_SIZE) {
        u16 type = OBJ_TYPE(o);
        if (type == 0) continue;
        if (type >= 4 * TYPE_COUNT || type % 4 || OBJ_ROUTINE(o) != type_routine(type) || W8(o + 4) != type_bank(type) || W8(o + 5) != type_bank(type)) return false;
        if ((OBJ_STATE(o) & 0xFF) >= 0x40) return false;        /* other areas' types in these screens (no Kongs here): probably none has so many states; play reports it if one does */
        static const u16 states[][2] = { { 0x01A4, 16 }, { 0x01A8, 5 }, { 0x01B0, 2 }, { 0x0330, 8 }, { 0x0068, 2 }, { 0x01E4, 3 }, { 0x0110, 4 } };
        for (int i = 0; i < 7; i++)                     /* the types of this range go through a table by their state, and set it themselves */
            if (type == states[i][0] && (OBJ_STATE(o) & 0xFF) >= states[i][1]) return false;
    }
    return true;
}

#endif
