/* The player's settings and dkc3.ini. One table (setting_info) describes every plain setting: the file and the menu both use it.
 * After umihara-kawase/pc/settings.h (same author). */
#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdbool.h>
#include <stddef.h>

enum Action {
    ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_B, ACT_Y, ACT_A, ACT_X, ACT_L, ACT_R, ACT_START, ACT_SELECT, ACT_GAME_COUNT,
    ACT_REWIND = ACT_GAME_COUNT, ACT_QUICK_SAVE, ACT_QUICK_LOAD, ACT_FULLSCREEN, ACT_RESET, ACT_HELP, ACT_MENU, ACT_COUNT,      /* from ACT_REWIND on only player 1's bindings count */
};
enum { PLAYERS = 2, KEYS = 3, PAD_INPUTS = 2 };

enum { SCALE_SHARP, SCALE_INTEGER, SCALE_SMOOTH };
enum { LATENCY_LOW, LATENCY_NORMAL, LATENCY_SAFE };

struct Settings {
    int window_width, window_height;                  /* 0 = choose by the size of the screen */
    int fullscreen, vsync, scaling, square_pixels;
    int volume, latency;
    int rewind, pause_unfocused, stick, dead_zone, swap_pads;
    int key[PLAYERS][ACT_COUNT][KEYS];                /* SDL scancodes, 0 = none */
    int pad[PLAYERS][ACT_COUNT][PAD_INPUTS];          /* see PAD_BUTTON, 0 = none */
};
extern struct Settings settings;

/* a pad's button or half an axis as one number */
#define PAD_BUTTON(button)      (1 + (button))
#define PAD_AXIS(axis, high)    (100 + 2 * (axis) + (high))

typedef struct {
    const char *key;                                  /* in the file */
    int *value;
    int normal, low, high, step;
    const char *const *names;                         /* for the file, one per value from 0; NULL = a number */
    const char *const *labels;                        /* for the menu */
    const char *unit, *title, *help;                  /* menu: after a number, name, one or two sentences */
} SettingInfo;
extern const SettingInfo setting_info[];
extern const int setting_count;
const SettingInfo *setting_find(const int *value);

typedef struct { const char *key, *title; } ActionInfo;       /* key_<key> and pad_<key> in the file, p2_... for player 2 */
extern const ActionInfo action_info[ACT_COUNT];

void settings_defaults(void);
void bindings_defaults(int player);
bool settings_load(const char *path);                 /* false: there was something wrong, see settings_problem; the rest counts */
bool settings_save(const char *path);                 /* keeps comments and lines it does not know */
extern char settings_problem[256];

const char *key_name(int scancode);
const char *pad_input_name(int input);                /* as in the file: a, b, dpup, -lefty, righttrigger... */
#endif
