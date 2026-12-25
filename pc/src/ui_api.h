/* What the parts of the window program share: drawing, input, files, states, menu. The game itself never includes this.
 * After umihara-kawase/pc/ui.h (same author). */
#ifndef UI_API_H
#define UI_API_H
#include <SDL.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- ui_draw.c: text and shapes at the window's own resolution. All measures are output pixels. ---- */
typedef uint32_t Colour;                              /* 0xAARRGGBB */
enum { UI_LEFT, UI_CENTRE, UI_RIGHT };
extern int ui_w, ui_h;                                /* size of the output */
extern float ui_unit;                                 /* 1/540 of a normal window's height; sizes are given in it */
void ui_begin(SDL_Renderer *renderer);                /* before drawing: measures the output */
void ui_draw_reset(void);                             /* the renderer has lost its textures */
void ui_fill(float x, float y, float w, float h, Colour c);
void ui_round(float x, float y, float w, float h, float radius, Colour c);
float ui_text_width(float size, const char *text);
/* one line, y = its top, a line is 1.4 * size high; longer than `width` (0 = any) is cut with an ellipsis */
void ui_text(float x, float y, float size, float width, int align, Colour c, const char *text);
bool ui_text_known(const char *text);                 /* the font has all of it */
float ui_paragraph(float x, float y, float size, float width, Colour c, const char *text);   /* returns its height; colour 0 = only measure */

/* ---- ui_font.c: the letters, drawn for this program as strokes of a pen. Units: 70 = a capital's height, y up from the line ---- */
typedef struct { float x0, y0, x1, y1; } Stroke;
enum { FONT_DISC = 0xFFFF, FONT_STROKES = 160 };
extern const float font_pen, font_side, font_units;   /* the pen's width; the space left and right of a character; units to the text size */
int font_glyph(unsigned code, Stroke *out, float *advance);   /* returns the strokes, -1 = there is no such character */

/* ---- ui_input.c ---- */
typedef struct { bool up, down, left, right, ok, back, del, tab_left, tab_right, help; } Nav;
void input_event(const SDL_Event *e);
void input_open_pads(const char *program_folder, const char *folder);  /* also reads gamecontrollerdb.txt from both */
void input_swap_pads(void);                           /* the setting "swap controllers" has changed */
void input_release_all(void);                         /* what is held now counts for nothing until it is let go */
bool input_held(int action);
bool input_pressed(int action);                       /* since the last time this was asked */
void input_menu_begins(void);
void input_menu_ends(void);                           /* the same, but what was held all along is still held */
uint16_t input_pad(int player);                       /* as in $4218 */
void input_pads_used(void);                           /* the game has got them: a short press has counted now */
bool input_player_2(void);                            /* there is something player 2 could play with */
bool input_menu_chord(void);                          /* Select and Start were held long enough */
Nav input_nav(void);
void input_nav_clear(void);
void input_capture(bool from_pad, int player);        /* the next key or button is for the controls page... */
int input_captured(void);                             /* ...0 = still waiting, -1 = given up, -2 = clear it, else its code */
bool input_last_was_pad(void);
const char *input_button_label(int pad_input, int player);    /* as printed on this player's pad */
const char *input_key_label(int scancode);            /* as printed on this keyboard */
const char *input_pad_name(int player);               /* NULL = none connected */
bool input_any_pad(void);
bool input_pad_lost(void);                            /* once, when the controller somebody was playing with has gone */
bool input_pad_going(void);                           /* the same, without taking note */
extern bool input_nav_mode;                           /* a menu is open: keys and buttons mean moving about */

/* ---- ui_files.c: names are UTF-8 ---- */
extern char program_folder[1024], player_folder[1024];                 /* both end in a slash, or are empty */
bool files_choose_folder(const char *forced);         /* sets both; false = nowhere to write */
char *player_path(const char *name);                  /* in the player's folder; one of a few static buffers */
char *player_read(const char *path, size_t limit, size_t *size);       /* malloc'ed, a 0 behind it; NULL = cannot be read */
bool player_write(const char *path, const void *data, size_t size);    /* the old file stays until the new one is complete */
bool file_exists(const char *path);
bool file_rename(const char *from, const char *to);   /* replaces */
void file_remove(const char *path);
void folder_create(const char *path);
bool files_find_roms(const char *folder, bool (*each)(const char *path));      /* .sfc and .smc files of the right size, until one is taken */
void dialog_start(void);                              /* the platform's own "open file", without stopping the window */
enum { DIALOG_NONE, DIALOG_OPEN, DIALOG_CHOSEN, DIALOG_CANCELLED, DIALOG_MISSING };
int dialog_result(char *path, size_t n);
bool picture_write(const char *path, const uint32_t *xrgb, int w, int h);      /* PNG, for the tests */
void sha1_text(const void *data, size_t n, char text[41]);
uint32_t crc32_of(const void *data, size_t n);

/* ---- ui_states.c: the saved states of the player ---- */
enum { SLOT_QUICK = 0, SLOT_BEFORE = 7, SLOTS, THUMB_W = 128, THUMB_H = 112 };     /* 1 to 6 are the player's */
typedef struct { bool there; int64_t when; const char *trouble; uint8_t picture[THUMB_W * THUMB_H * 3]; } SlotInfo;    /* red, green, blue */
const char *slot_name(int slot);
void slot_look(int slot, SlotInfo *to);
void slot_remove(int slot);
/* Menu and keys only ask; it is done at the end of the checkpoint they were asked in (window_do_it). */
bool state_save_slot(int slot, uint32_t resume_pc);   /* both tell the player how it went */
void state_load_slot(int slot, uint32_t resume_pc);   /* returns if it went wrong */

/* ---- ui_menu.c ---- */
enum MenuPage { PAGE_MAIN, PAGE_SAVE, PAGE_LOAD, PAGE_VIDEO, PAGE_SOUND, PAGE_CONTROLS, PAGE_GAME, PAGE_FILES, PAGE_HELP, PAGE_ABOUT, PAGE_ASK, PAGE_COUNT };
void menu_run(int page);                              /* returns when the game goes on; only from the checkpoint. PAGE_ASK: reset? */
bool menu_start_screen(char *path, size_t n, const char *trouble);     /* asks for the ROM; false = the player gave up */
void menu_draw_reset(void);
void menu_slots_changed(void);

/* ---- sdl_main.c, for the menu ---- */
extern SDL_Renderer *renderer;
extern SDL_Window *window;
extern double mouse_x, mouse_y, mouse_wheel;          /* output pixels */
extern bool mouse_moved, mouse_clicked, mouse_back, mouse_down;
extern char dropped_file[1024];                       /* a file dropped on the window; the reader empties it */
void say(const char *format, ...) SDL_PRINTF_VARARG_FUNC(1);    /* a line at the bottom of the picture for a few seconds */
void window_events(void);
void window_draw_game(void);
void window_draw_message(void);
const char *window_message(void);                     /* the line `say` left, or "" */
void window_show(void);                               /* a picture of the menu: present, wait for the next one's time */
void window_setting_changed(const int *setting);
void window_toggle_fullscreen(void);
void window_multiple(int lines_times);                /* window size = 224 * this lines */
int window_current_multiple(void);                    /* 0 = none */
enum { ASKED_NOTHING, ASKED_LOAD, ASKED_RESET };
bool window_save(int slot);
void window_ask(int what, int slot);                  /* load or reset, when the menu is closed */
void window_quit(void);
const uint32_t *window_picture(int *w, int *pitch);   /* the last whole picture, 224 lines */
void window_test_note(const char *page, const char *item);
#endif
