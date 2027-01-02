/* The menu over the standing game, and the screen that asks for the ROM. Each page is a function that lists its rows; it runs
 * once per picture, draws them, and gets told when one of them is used. Works with keys, controller and mouse alike.
 * After umihara-kawase/pc/menu.c (same author). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ui_api.h"
#include "settings.h"
#include "ui_log.h"

enum { INK = 0xFFF4F1E8, SOFT = 0xFFA8B6C4, FAINT = 0xFF8799AA, ACCENT = 0xFFFFB454, PANEL = 0xF2131F2C, ROW = 0xFF29435A, WELL = 0xFF0C151F, WARN = 0xFFFFD166 };
#define U(n) ((n) * ui_unit)

static int page, focus[PAGE_COUNT];
static bool open;
static Nav nav;
static int rows, row_total;                           /* rows that can be chosen: so far, and on this page last time */
static float left_x, width, cursor_y, page_begin, view_top, view_bottom, scroll[PAGE_COUNT], focus_top, focus_bottom;
static const char *help;
static char focus_name[96];
static bool keep_focus_visible;

static void go(int to) { page = to; keep_focus_visible = true; memset(&nav, 0, sizeof nav); }

/* ================================================ rows ================================================ */

typedef struct { float x, y, w, h; bool hot, used, seen; } Row;       /* used: Enter, button or click */

static bool inside(float x, float y, float w, float h) { return mouse_x >= x && mouse_x < x + w && mouse_y >= y && mouse_y < y + h; }

static Row area(float x, float y, float w, float h) {
    Row r = { x, y, w, h, false, false, y + h > view_top && y < view_bottom };
    int n = rows++;
    bool over = inside(x, y, w, h) && mouse_y >= view_top && mouse_y < view_bottom;
    if (over && mouse_moved) focus[page] = n;
    r.hot = focus[page] == n;
    r.used = r.hot && (nav.ok || (over && mouse_clicked));
    if (r.hot) { focus_top = y; focus_bottom = y + h; }
    return r;
}
static Row row(const char *label, const char *about) {
    float step = page == PAGE_MAIN ? 31.5f : 34;      /* twelve entries: Quit should be seen without scrolling */
    Row r = area(left_x, cursor_y, width, U(step - 2));
    cursor_y += U(step);
    if (r.hot) { help = about; snprintf(focus_name, sizeof focus_name, "%s", label); }
    if (r.hot && r.seen) {
        ui_round(r.x, r.y, r.w, r.h, U(8), ROW);
        ui_round(r.x + U(5), r.y + U(8), U(4), r.h - U(16), U(2), ACCENT);
    }
    return r;
}
static void label(const Row *r, const char *text, float share) {
    if (r->seen) ui_text(r->x + U(18), r->y + U(4), U(17), r->w * share - U(18), UI_LEFT, r->hot ? 0xFFFFFFFF : INK, text);
}
static bool item(const char *text, const char *about) {
    Row r = row(text, about);
    label(&r, text, 1);
    return r.used;
}
static void heading(const char *text) {
    if (cursor_y > page_begin + U(2)) cursor_y += U(10);
    if (cursor_y + U(24) > view_top) ui_text(left_x + U(18), cursor_y, U(13), width, UI_LEFT, ACCENT, text);
    cursor_y += U(24);
}
static void note(const char *text, Colour c) { cursor_y += ui_paragraph(left_x + U(18), cursor_y, U(15), width - U(36), c, text) + U(6); }

/* returns -1, 0 or +1: the way the player turned the value; Enter and a click on the right half count as +1 */
static int choice(const char *name, const char *value, bool less, bool more, const char *about) {
    Row r = row(name, about);
    float field = r.w * 0.46f, x = r.x + r.w - field;
    label(&r, name, 0.54f);
    if (r.seen) {
        ui_text(x + U(22), r.y + U(4), U(17), field - U(44), UI_CENTRE, r.hot ? 0xFFFFFFFF : SOFT, value);
        if (r.hot) {
            ui_text(x + U(4), r.y + U(6), U(14), 0, UI_LEFT, less ? ACCENT : FAINT, "◀");
            ui_text(x + field - U(20), r.y + U(6), U(14), 0, UI_LEFT, more ? ACCENT : FAINT, "▶");
        }
    }
    if (!r.hot) return 0;
    if (mouse_clicked && r.used) return mouse_x < x + field / 2 && mouse_x >= x ? -1 : 1;
    return nav.right || nav.ok ? 1 : nav.left ? -1 : 0;
}
static void slider(const SettingInfo *s) {
    Row r = row(s->title, s->help);
    char text[32];
    float field = r.w * 0.46f, x = r.x + r.w - field, bar = field - U(74), y = r.y + r.h / 2;
    int was = *s->value;
    static const SettingInfo *dragged;
    if (r.used && mouse_clicked && mouse_x >= x) dragged = s;
    if (dragged == s) {                               /* also for a click that is over already */
        int v = s->low + lround((s->high - s->low) * (mouse_x - x - U(8)) / bar / s->step) * s->step;
        *s->value = v < s->low ? s->low : v > s->high ? s->high : v;
        if (!mouse_down) dragged = NULL;
    }
    if (r.hot && nav.left) *s->value -= s->step;
    if (r.hot && nav.right) *s->value += s->step;
    if (*s->value < s->low) *s->value = s->low;
    if (*s->value > s->high) *s->value = s->high;
    if (*s->value != was) window_setting_changed(s->value);
    label(&r, s->title, 0.54f);
    if (!r.seen) return;
    float part = (float)(*s->value - s->low) / (s->high - s->low);
    ui_round(x + U(8), y - U(3), bar, U(6), U(3), r.hot ? 0xFF16283A : 0xFF22323F);
    ui_round(x + U(8), y - U(3), bar * part, U(6), U(3), r.hot ? ACCENT : SOFT);
    ui_round(x + U(8) + bar * part - U(7), y - U(7), U(14), U(14), U(7), r.hot ? 0xFFFFFFFF : SOFT);
    snprintf(text, sizeof text, "%d%s", *s->value, s->unit);
    ui_text(x + field - U(60), r.y + U(4), U(16), U(52), UI_RIGHT, r.hot ? 0xFFFFFFFF : SOFT, text);
}
static void setting(int *value) {
    const SettingInfo *s = setting_find(value);
    char text[64];
    if (!s->names && s->high - s->low > 20) { slider(s); return; }
    if (s->names) snprintf(text, sizeof text, "%s", s->labels[*value]); else snprintf(text, sizeof text, "%d%s", *value, s->unit);
    int turn = choice(s->title, text, true, true, s->help), n = s->high - s->low + 1;
    if (!turn) return;
    *value = s->low + (*value - s->low + turn + n) % n;
    window_setting_changed(value);
}

/* ================================================ states ================================================ */

typedef struct { bool there; int64_t when; const char *trouble; SDL_Texture *picture; } Slot;
static Slot slots[SLOTS];
static bool slots_read;

static void slots_forget(void) {
    for (int i = 0; i < SLOTS; i++) if (slots[i].picture) SDL_DestroyTexture(slots[i].picture);
    memset(slots, 0, sizeof slots);
    slots_read = false;
}
static void slots_look(void) {
    static SlotInfo info;
    if (slots_read) return;
    slots_forget();
    slots_read = true;
    for (int i = 0; i < SLOTS; i++) {
        slot_look(i, &info);
        slots[i] = (Slot){ info.there, info.when, info.trouble, NULL };
        if (!info.there || info.trouble) continue;
        slots[i].picture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, THUMB_W, THUMB_H);
        if (!slots[i].picture) continue;
        SDL_UpdateTexture(slots[i].picture, NULL, info.picture, THUMB_W * 3);
        SDL_SetTextureScaleMode(slots[i].picture, SDL_ScaleModeLinear);
    }
}
void menu_draw_reset(void) { slots_forget(); }
void menu_slots_changed(void) { slots_read = false; }

/* ================================================ a question ================================================ */

enum { ASK_RESET, ASK_QUIT, ASK_REPLACE, ASK_DELETE, ASK_KEYS };
static int question, question_slot, asked_from;       /* asked_from: a page, -1 = the game */
static void ask(int what, int slot) { question = what; question_slot = slot; asked_from = page; focus[PAGE_ASK] = 0; go(PAGE_ASK); }

static void answered(void) { if (asked_from == -1) open = false; else go(asked_from); }

/* ================================================ pages ================================================ */

static int controls_player, controls_pad;             /* which list is shown */
static void page_main(void) {
    if (item("Resume", "Back to the game.")) open = false;
    if (play_can_retry() && item("Retry the level", "Back to where this attempt at the level began.")) { window_ask(ASKED_RETRY, 0); open = false; }
    if (item("Save state", "Keep this very moment, to come back to it at any time.")) go(PAGE_SAVE);
    if (item("Load state", "Go back to a moment you kept.")) go(PAGE_LOAD);
    if (item("Video", "Window, fullscreen, scaling.")) go(PAGE_VIDEO);
    if (item("Sound", GAME_VOLUMES ? "Volume, music and effects apart, and delay." : "Volume and delay.")) go(PAGE_SOUND);
    if (item("Controls", "Keys and controller buttons for two players.")) { controls_pad = input_last_was_pad(); go(PAGE_CONTROLS); }
    if (item("Game", GAME_RUMBLE ? "Saving by itself, rewind, fast forward, rumble, and what happens in the background." : "Saving by itself, rewind, fast forward, and what happens in the background.")) go(PAGE_GAME);
    if (item("Files", "Where your saves are, and where this program comes from.")) go(PAGE_FILES);
    if (item("Help", "The keys and buttons at a glance.")) go(PAGE_HELP);
    if (item("Reset", "Like switching the console off and on. What the game has saved is kept.")) ask(ASK_RESET, 0);
    if (item("Quit", "Close the program. What the game has saved is kept.")) ask(ASK_QUIT, 0);
}

static void page_slots(bool saving) {
    int columns = width < U(400) ? 2 : width < U(520) ? 3 : 4;
    float gap = U(10), w = (width - gap * (columns - 1)) / columns, picture = w * 3 / 4, h = picture + U(44), top = cursor_y;
    slots_look();
    int shown = saving ? SLOT_BEFORE : SLOTS;         /* those that come by themselves cannot be written to */
    int *f = &focus[page];
    bool moved = nav.left || nav.right || nav.up || nav.down;
    if (nav.left) *f = (*f + shown - 1) % shown;
    if (nav.right) *f = (*f + 1) % shown;
    if (nav.up && *f >= columns) *f -= columns;       /* the general up and down are switched off for this page */
    if (nav.down && *f + columns < shown) *f += columns;
    if (moved) keep_focus_visible = true;
    for (int i = 0; i < shown; i++) {
        float x = left_x + i % columns * (w + gap), y = top + i / columns * (h + gap);
        Row r = area(x, y, w, h);
        Slot *s = &slots[i];
        if (r.seen) {
            ui_round(x, y, w, h, U(8), r.hot ? ACCENT : 0xFF22323F);
            ui_fill(x + U(3), y + U(3), w - U(6), picture - U(6), WELL);
            if (s->picture) SDL_RenderCopy(renderer, s->picture, NULL, &(SDL_Rect){ lround(x + U(3)), lround(y + U(3)), lround(w - U(6)), lround(picture - U(6)) });
            else ui_text(x, y + picture / 2 - U(12), U(15), w, UI_CENTRE, FAINT, s->trouble ? "Damaged" : s->there ? "No picture" : "Empty");
            char when[48] = "";
            time_t t = s->when;
            if (s->there && !s->trouble) strftime(when, sizeof when, "%Y-%m-%d  %H:%M", localtime(&t));
            ui_text(x + U(8), y + picture - U(1), U(15), w - U(16), UI_LEFT, r.hot ? 0xFF101A26 : INK, slot_name(i));
            ui_text(x + U(8), y + picture + U(19), U(13), w - U(16), UI_LEFT, r.hot ? 0xFF3A2418 : SOFT, when);
        }
        if (r.hot) {
            help = s->trouble ? s->trouble : s->there ? saving ? "Enter saves here and replaces what is there. Delete removes it." : "Enter goes back to this moment. Delete removes it."
                            : saving ? "Enter saves here." : "Nothing is saved here yet.";
            snprintf(focus_name, sizeof focus_name, "%s, %s", slot_name(i), s->there ? "used" : "empty");
        }
        if (r.hot && nav.del && s->there) { ask(ASK_DELETE, i); return; }
        if (!r.used) continue;
        if (!saving) { if (s->trouble) say("Not loaded. %s", s->trouble); else if (s->there) { window_ask(ASKED_LOAD, i); open = false; } }
        else if (s->there && i) { ask(ASK_REPLACE, i); return; }
        else window_save(i);
    }
    cursor_y = top + (shown + columns - 1) / columns * (h + gap);
}

static void page_video(void) {
    int times = window_current_multiple(), turn;
    char text[48];
    setting(&settings.fullscreen);
    if (times) snprintf(text, sizeof text, "%d times", times);
    else if (settings.fullscreen) snprintf(text, sizeof text, "Fullscreen");
    else { int w, h; SDL_GetWindowSize(window, &w, &h); snprintf(text, sizeof text, "%d × %d", w, h); }
    if ((turn = choice("Window size", text, times != 1, true, "Multiples of the console's picture. Any other size: drag the edge of the window."))) {
        int w, h;
        SDL_GetWindowSize(window, &w, &h);
        int to = times ? times + turn : turn > 0 ? h / 224 + 1 : (h - 1) / 224;
        window_multiple(to < 1 ? 1 : to > 12 ? 12 : to);
    }
    setting(&settings.scaling);
    setting(&settings.square_pixels);
    if (GAME_WIDE) setting(&settings.wide_view);
    setting(&settings.all_sprites);
    setting(&settings.vsync);
    setting(&settings.frame_pacing);
    setting(&settings.fullscreen_rate);
    note(pace_status(), SOFT);
}
static void page_sound(void) {
    setting(&settings.volume);
    if (GAME_VOLUMES) { setting(&settings.music_volume); setting(&settings.effects_volume); }
    setting(&settings.latency);
}
static void page_game(void) {
    setting(&settings.autosave);
    setting(&settings.rewind);
    setting(&settings.fast_speed);
    if (GAME_RUMBLE) setting(&settings.rumble);
    setting(&settings.pause_unfocused);
    setting(&settings.timing_log);
    setting(&settings.less_delay);
}

/* ---- controls ---- */
static int waiting_action = -1;                       /* a key is being caught for this action */
static char *binding_text(int player, bool pad, int action) {
    static char text[160];
    *text = 0;
    const int *list = pad ? settings.pad[player][action] : settings.key[player][action];
    for (int i = 0; i < (pad ? PAD_INPUTS : KEYS); i++) {
        if (!list[i]) continue;
        size_t n = strlen(text);
        snprintf(text + n, sizeof text - n, "%s%s", n ? ", " : "", pad ? input_button_label(list[i], player) : input_key_label(list[i]));
    }
    return *text ? text : "–";
}
static void bind(int player, bool pad, int action, int code) {
    int max = pad ? PAD_INPUTS : KEYS;
    if (code > 0)                                     /* one key, one meaning: take it away from the others (both players share the keyboard) */
        for (int p = 0; p < PLAYERS; p++) {
            if (pad && p != player) continue;
            for (int a = 0; a < ACT_COUNT; a++) {
                int *list = pad ? settings.pad[p][a] : settings.key[p][a], n = 0;
                if (p == player && a == action) continue;
                for (int i = 0; i < max; i++) if (list[i] != code) list[n++] = list[i];
                if (n < max) say("%s\"%s\" no longer has this %s", p != player ? "The other player's " : "", action_info[a].title, pad ? "button" : "key");
                while (n < max) list[n++] = 0;
            }
        }
    int *list = pad ? settings.pad[player][action] : settings.key[player][action];
    memset(list, 0, max * sizeof *list);
    if (code > 0) list[0] = code;
    window_setting_changed(list);
}
static void page_controls(void) {
    char text[160];
    if (waiting_action >= 0) {
        int code = input_captured();
        if (code) {
            if (code != -1) bind(controls_player, controls_pad, waiting_action, code == -2 ? 0 : code);
            waiting_action = -1;
        }
        memset(&nav, 0, sizeof nav);
        mouse_clicked = mouse_moved = false;
    }
    if (choice("Player", controls_player ? "2" : "1", true, true, "Whose keys and buttons the list below shows. Player 2 is there with a second controller, or as soon as one key is set.")) controls_player ^= 1;
    const char *pad = input_pad_name(controls_player);
    snprintf(text, sizeof text, "%s", !controls_pad ? "Keyboard" : pad ? pad : "Controller (none connected)");
    if (choice("Device", text, true, true, "Keys or controller buttons in the list below.")) controls_pad ^= 1;
    setting(&settings.swap_pads);
    for (int a = 0; a < (controls_player ? ACT_GAME_COUNT : ACT_COUNT); a++) {
        if (a == 0) heading("THE GAME");
        if (a == ACT_GAME_COUNT) heading("THE PROGRAM");
        if (!action_exists(a)) continue;
        bool waits = waiting_action == a;
        Row r = row(action_info[a].title, "Enter, then the new key or button. Delete takes it away.");
        label(&r, action_info[a].title, 0.5f);
        if (r.seen) ui_text(r.x + r.w * 0.5f, r.y + U(4), U(17), r.w * 0.5f - U(12), UI_RIGHT, waits ? WARN : r.hot ? 0xFFFFFFFF : SOFT,
                            waits ? controls_pad ? "Press a button..." : "Press a key..." : binding_text(controls_player, controls_pad, a));
        if (waits) help = controls_pad ? "Press the button for it on the controller. Wait 8 seconds, or press Esc: it stays as it is." : "Press the key for it. Esc: leave it as it is. Delete: none.";
        if (waiting_action >= 0) continue;
        if (r.hot && nav.del) bind(controls_player, controls_pad, a, 0);
        if (r.used) { waiting_action = a; input_capture(controls_pad, controls_player); }
    }
    heading("CONTROLLER");
    setting(&settings.stick);
    setting(&settings.dead_zone);
    heading("");
    if (item("Back to normal", "Set all keys and buttons of this player as they were at first.")) ask(ASK_KEYS, 0);
}

#if GAME_ASSETS
#define ROM_NOTE "assets has the game's pictures, sounds and levels, made from your ROM: the program needs all of it, and the ROM no more."
#else
#define ROM_NOTE GAME_FILE ".sfc is a copy of your ROM, which the program needs at every start."
#endif
static void page_files(void) {
    if (item("Open the folder with your files", GAME_ASSETS ? "Saved states, what the game saves, the settings and the game's pictures, sounds and levels are in there." : "Saved states, what the game saves and the settings are in there.")) {
        char url[1300];
        snprintf(url, sizeof url, "file://%s%s", *player_folder == '/' ? "" : "/", player_folder);
        if (getenv(GAME_ENV("NO_DIALOG")) || SDL_OpenURL(url)) say("It is %s", player_folder);
    }
    if (item("About", "Where this comes from.")) go(PAGE_ABOUT);
    heading("YOUR FILES ARE IN");
    note(player_folder, SOFT);
    note(GAME_FILE ".srm is the cartridge's battery memory: the game's own saves. " GAME_FILE ".srm.bak is how it was at the last start. "
         "states has the saved states, screenshots the pictures you took, " GAME_FILE ".ini the settings. " ROM_NOTE, FAINT);
}

static void help_line(const char *what, const char *keys) {
    ui_text(left_x + U(18), cursor_y, U(15), width * 0.42f - U(26), UI_LEFT, INK, what);
    ui_text(left_x + width * 0.42f, cursor_y, U(15), width * 0.58f - U(12), UI_LEFT, SOFT, keys);
    cursor_y += U(23);
}
static void help_action(const char *what, int action) {
    char text[330];
    snprintf(text, sizeof text, "%s", binding_text(0, false, action));
    if (input_pad_name(0) && settings.pad[0][action][0]) { strcat(text, "  /  "); strcat(text, binding_text(0, true, action)); }
    help_line(what, text);
}
static void page_help(void) {
    if (item("Back", "")) { if (asked_from == -1) open = false; else go(PAGE_MAIN); return; }
    heading("THE CONSOLE'S BUTTONS");
    char walk[400] = "";
    static const int ways[] = { ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT };
    for (int i = 0; i < 4; i++) { size_t n = strlen(walk); snprintf(walk + n, sizeof walk - n, "%s%.90s", i ? " " : "", binding_text(0, false, ways[i])); }
    if (!strcmp(walk, "Up Down Left Right")) strcpy(walk, "↑ ↓ ← →");
    if (input_pad_name(0)) strcat(walk, settings.stick ? "  /  D-pad, left stick" : "  /  D-pad");
    help_line("Directions", walk);
    for (int a = ACT_B; a < ACT_GAME_COUNT; a++) help_action(action_info[a].title, a);
    heading("THE PROGRAM");
    help_action("This menu", ACT_MENU);
    if (input_any_pad()) help_line("", "or hold Select and Start");
    help_action("Quick save", ACT_QUICK_SAVE);
    help_action("Quick load", ACT_QUICK_LOAD);
    if (settings.rewind) help_action("Rewind (hold)", ACT_REWIND);
    if (GAME_RETRY) help_action("Retry the level", ACT_RETRY);
    help_action("Fast forward (hold)", ACT_FAST);
    help_action("Freeze", ACT_FREEZE);
    help_action("Next picture, when frozen", ACT_ADVANCE);
    help_action("Screenshot", ACT_SCREENSHOT);
    help_action("Fullscreen", ACT_FULLSCREEN);
    help_action("Reset", ACT_RESET);
    heading("TWO PLAYERS");
    note("Connect a second controller, or give player 2 keys under Controls. With one controller for two: Controls, Swap the controllers.", INK);
    heading("SAVING");
    note("The game saves in its own way, as on the console, and this program writes that to a file at once. A saved state is a moment you keep "
         "yourself. Loading one never changes what the game has saved.", INK);
    if (settings.autosave) note("By itself the program keeps the start of the last three levels, and the moment when you quit in the middle of a game: the next start offers "
                                "to go on there. All of them are under Load state.", INK);
}
static void page_about(void) {
    if (item("Back", "")) { go(PAGE_FILES); return; }
    cursor_y += U(8);
    note(GAME_ABOUT " Its pictures, music and levels belong "
         "to their owners and come from your own cartridge; this program contains none of them.", INK);
    note("The program runs the game's own logic, translated from your ROM's code, with the timing of the console. It is not made or approved by the "
         "game's owners.", INK);
    note("Uses SDL2 (zlib licence) and LakeSnes for the sound chip (MIT licence). The lettering was drawn for this program.", SOFT);
}

static void page_welcome(void) {                       /* before the game: it was closed in the middle the last time */
    float high = U(150), wide = high * THUMB_W / THUMB_H;
    char text[120], when[48] = "";
    slots_look();
    Slot *s = &slots[SLOT_STOPPED];
    time_t t = s->when;
    strftime(when, sizeof when, "%Y-%m-%d  %H:%M", localtime(&t));
    snprintf(text, sizeof text, "You quit in the middle of a game (%s). Go on from there?", when);
    note(text, INK);
    cursor_y += U(4);
    if (s->picture) {
        SDL_RenderCopy(renderer, s->picture, NULL, &(SDL_Rect){ lround(left_x + (width - wide) / 2), lround(cursor_y), lround(wide), lround(high) });
        cursor_y += high + U(10);
    }
    if (item("Go on", "Right where you were.")) { window_ask(ASKED_LOAD, SLOT_STOPPED); open = false; }
    if (item("Start from the title", "The other game stays under Load state, until you quit in the middle of a game again.")) open = false;
}

static void page_ask(void) {
    static const char *const text[] = { "Start over, as if the console was switched off and on? What the game has not saved will be gone.", "Quit? What the game has not saved will be gone, unless you save a state.",
                                        "Replace what is saved here?", "Remove this saved state?", "Set all keys and buttons of this player back to normal?" };
    static const char *const yes[] = { "Reset", "Quit", "Replace", "Remove", "Back to normal" };
    int where = extra_where();
    bool kept = question == ASK_QUIT && settings.autosave && (where == WHERE_LEVEL || where == WHERE_MAP);
    note(kept ? "Quit? This moment is kept, and the next start offers to go on from here." : text[question], INK);
    cursor_y += U(10);
    if (item("No, go back", "")) { answered(); return; }
    if (!item(yes[question], "")) return;
    int slot = question_slot;
    switch (question) {
    case ASK_RESET: window_ask(ASKED_RESET, 0); open = false; return;
    case ASK_QUIT: window_quit(); break;
    case ASK_REPLACE: window_save(slot); break;
    case ASK_DELETE: slot_remove(slot); slots_read = false; break;
    case ASK_KEYS: bindings_defaults(controls_player); window_setting_changed(NULL); break;
    }
    answered();
}

/* ================================================ the frame around a page ================================================ */

static const struct { const char *title; int back; } page_info[PAGE_COUNT] = {
    [PAGE_MAIN] = { GAME_NAME, -1 }, [PAGE_SAVE] = { "Save state", PAGE_MAIN }, [PAGE_LOAD] = { "Load state", PAGE_MAIN },
    [PAGE_VIDEO] = { "Video", PAGE_MAIN }, [PAGE_SOUND] = { "Sound", PAGE_MAIN }, [PAGE_CONTROLS] = { "Controls", PAGE_MAIN },
    [PAGE_GAME] = { "Game", PAGE_MAIN }, [PAGE_FILES] = { "Files", PAGE_MAIN }, [PAGE_HELP] = { "Help", PAGE_MAIN },
    [PAGE_ABOUT] = { "About", PAGE_FILES }, [PAGE_ASK] = { "One moment", -2 },
    [PAGE_WELCOME] = { "Welcome back", -1 },
};
static void hints(float x, float y, float w) {
    char text[200];
    if (*window_message()) { ui_text(x, y - U(1), U(14), w, UI_LEFT, WARN, window_message()); return; }
    bool slots_page = page == PAGE_SAVE || page == PAGE_LOAD;
    if (input_last_was_pad())
        snprintf(text, sizeof text, "%s choose    %s back%s%s", input_button_label(PAD_BUTTON(SDL_CONTROLLER_BUTTON_A), 0),
                 input_button_label(PAD_BUTTON(SDL_CONTROLLER_BUTTON_B), 0), slots_page || page == PAGE_CONTROLS ? "    remove: " : "",
                 slots_page || page == PAGE_CONTROLS ? input_button_label(PAD_BUTTON(SDL_CONTROLLER_BUTTON_Y), 0) : "");
    else snprintf(text, sizeof text, "↑ ↓ ← → move    Enter choose    Esc back%s", slots_page || page == PAGE_CONTROLS ? "    Delete remove" : "");
    ui_text(x, y, U(13), w, UI_LEFT, FAINT, text);
}
/* the help lines speak of keys; with a controller in hand they name its buttons */
static void for_device(char *to, size_t n, const char *from) {
    static const struct { const char *key; int button; } word[] = { { "Enter", SDL_CONTROLLER_BUTTON_A }, { "Delete", SDL_CONTROLLER_BUTTON_Y } };
    size_t at = 0;
    while (*from && at + 1 < n) {
        const char *put = NULL;
        for (int i = 0; i < 2 && input_last_was_pad(); i++)
            if (!strncmp(from, word[i].key, strlen(word[i].key))) { put = input_button_label(PAD_BUTTON(word[i].button), 0); from += strlen(word[i].key); }
        if (put) at += snprintf(to + at, n - at, "%s", put); else to[at++] = *from++;
        if (at >= n) at = n - 1;
    }
    to[at] = 0;
}
static void one_picture(void) {
    static void (*const draw[PAGE_COUNT])(void) = {
        [PAGE_MAIN] = page_main, [PAGE_VIDEO] = page_video, [PAGE_SOUND] = page_sound, [PAGE_CONTROLS] = page_controls, [PAGE_GAME] = page_game,
        [PAGE_FILES] = page_files, [PAGE_HELP] = page_help, [PAGE_ABOUT] = page_about, [PAGE_ASK] = page_ask, [PAGE_WELCOME] = page_welcome,
    };
    int now = page;
    bool slots_page = page == PAGE_SAVE || page == PAGE_LOAD;
    window_draw_game();
    ui_fill(0, 0, ui_w, ui_h, 0x90060C12);
    float w = fminf(U(620), ui_w - U(16)), h = fminf(U(520), ui_h - U(12)), x = (ui_w - w) / 2, y = (ui_h - h) / 2;
    ui_round(x, y, w, h, U(14), PANEL);
    ui_text(x + U(28), y + U(14), U(25), w - U(56), UI_LEFT, 0xFFFFFFFF, page_info[page].title);
    ui_fill(x + U(28), y + U(54), w - U(56), fmaxf(1, U(1)), 0xFF2B4052);
    left_x = x + U(12); width = w - U(24);
    view_top = y + U(62); view_bottom = y + h - U(68);

    /* moving about; the page itself uses what is left of `nav` */
    bool text_page = page == PAGE_HELP || page == PAGE_ABOUT;
    if (waiting_action < 0 && !slots_page && !text_page && row_total) {
        if (nav.down) { focus[page] = (focus[page] + 1) % row_total; keep_focus_visible = true; }
        if (nav.up) { focus[page] = (focus[page] + row_total - 1) % row_total; keep_focus_visible = true; }
        if (nav.tab_right) { focus[page] = focus[page] + 8 < row_total ? focus[page] + 8 : row_total - 1; keep_focus_visible = true; }
        if (nav.tab_left) { focus[page] = focus[page] > 8 ? focus[page] - 8 : 0; keep_focus_visible = true; }
    }
    if (mouse_wheel) scroll[page] -= mouse_wheel * U(60);
    mouse_wheel = 0;
    if (waiting_action < 0 && (nav.back || mouse_back)) {
        int to = page_info[page].back;
        if (page == PAGE_HELP && asked_from == -1) to = -1;
        if (to == -2) to = asked_from;
        mouse_back = false;
        if (to == -1) { open = false; return; }
        go(to);
        return;                                       /* drawn anew next time; this picture shows the empty frame for no longer than that */
    }

    if (nav.help && waiting_action < 0 && page != PAGE_ASK && page != PAGE_WELCOME) {
        if (page == PAGE_HELP) open = false; else go(PAGE_HELP);
        return;
    }

    help = ""; *focus_name = 0;
    rows = 0;
    cursor_y = view_top - scroll[page];
    SDL_Rect clip = { lround(x), lround(view_top), lround(w), lround(view_bottom - view_top) };
    SDL_RenderSetClipRect(renderer, &clip);
    float start = page_begin = cursor_y;
    if (slots_page) page_slots(page == PAGE_SAVE); else draw[page]();
    SDL_RenderSetClipRect(renderer, NULL);

    float content = cursor_y - start, room = view_bottom - view_top, most = fmaxf(0, content - room);
    if (now == page) {
        row_total = rows;
        if (focus[page] >= rows) focus[page] = rows ? rows - 1 : 0;
        if (keep_focus_visible) {
            if (focus[page] == 0) scroll[page] = 0;
            else if (focus_top < view_top) scroll[page] -= view_top - focus_top + U(26);
            else if (focus_bottom > view_bottom) scroll[page] += focus_bottom - view_bottom + U(6);
            keep_focus_visible = false;
        }
        /* pages of text have nothing to choose further down: up and down scroll */
        if (text_page) scroll[page] += (nav.down - nav.up) * U(60) + (nav.tab_right - nav.tab_left) * room * 0.8f;
        scroll[page] = fmaxf(0, fminf(scroll[page], most));
        if (most > 0) {
            float bar = room * room / content;
            ui_round(x + w - U(9), view_top + (room - bar) * scroll[page] / most, U(4), bar, U(2), 0xFF3B566E);
        }
        window_test_note(page_info[page].title, focus_name);
    }
    const char *told = window_message();
    if (*told && ui_text_width(U(14), told) > w - U(56)) {       /* too long for the last line: it gets the room of the help too */
        ui_paragraph(x + U(28), view_bottom + U(5), U(13), w - U(56), WARN, told);
        return;
    }
    char about[300];
    for_device(about, sizeof about, help);
    help = about;
    if (ui_paragraph(0, 0, U(14), w - U(56), 0, help) > U(30)) ui_paragraph(x + U(28), view_bottom + U(4), U(12.5f), w - U(56), SOFT, help);
    else ui_paragraph(x + U(28), view_bottom + U(6), U(14), w - U(56), SOFT, help);
    hints(x + U(28), y + h - U(25), w - U(56));
}

void menu_run(int first) {
    open = true;
    page = first;
    asked_from = first == PAGE_HELP || first == PAGE_ASK ? -1 : PAGE_MAIN;
    question = ASK_RESET;
    focus[PAGE_ASK] = 0;
    focus[PAGE_MAIN] = focus[PAGE_WELCOME] = 0;
    memset(scroll, 0, sizeof scroll);
    slots_read = false;
    keep_focus_visible = true;
    row_total = 0;
    input_nav_mode = true;
    input_menu_begins();
    input_nav_clear();
    memset(&nav, 0, sizeof nav);
    mouse_clicked = mouse_back = mouse_moved = mouse_down = false;
    mouse_wheel = 0;
    window_test_note("open", "");
    while (open) {
        int before = page;
        one_picture();
        if (page != before) row_total = 0;
        mouse_clicked = mouse_back = mouse_moved = false;
        if (!open) break;
        window_show();
        window_events();
        nav = input_nav();
    }
    if (waiting_action >= 0) waiting_action = -1;
    slots_forget();
    input_nav_mode = false;
    input_menu_ends();
    window_test_note("closed", "");
}

/* ================================================ the first start ================================================ */

static void barrel(float x, float y, float h) {       /* a barrel, drawn here from plain shapes */
    enum { WOOD = 0xFFB5793A, DARK = 0xFF7A4A1E, IRON = 0xFF9FB0BF };
    float w = h * 0.8f;
    for (int i = 0; i < 24; i++) {                    /* bulging: 24 slices, the middle ones widest */
        float t = (i + 0.5f) / 12 - 1, wide = w * (0.8f + 0.2f * sqrtf(1 - t * t));
        ui_fill(x - wide / 2, y + h * i / 24, wide, h / 24 + 1, i == 4 || i == 5 || i == 18 || i == 19 ? IRON : WOOD);
        if (i == 4 || i == 5 || i == 18 || i == 19) continue;
        for (int k = -1; k <= 1; k++) ui_fill(x + k * wide / 4 - h * 0.008f, y + h * i / 24, h * 0.016f, h / 24 + 1, DARK);
    }
}

void menu_busy(int done, int of) {                    /* the asset files are being written */
    window_draw_game();
    ui_fill(0, 0, ui_w, ui_h, 0xFF132433);
    float w = fminf(U(420), ui_w - U(32)), x = (ui_w - w) / 2, y = ui_h / 2 - U(20);
    ui_text(x, y - U(30), U(17), w, UI_CENTRE, INK, "Taking the pictures, sounds and levels out of your ROM");
    ui_round(x, y + U(8), w, U(14), U(7), 0xFF29435A);
    ui_round(x, y + U(8), w * done / of, U(14), U(7), ACCENT);
    window_test_note("busy", "");
    SDL_RenderPresent(renderer);
}

bool menu_start_screen(char *path, size_t n, const char *trouble) {
    bool chosen = false, gone = false;
    const char *remark = "";
    int at = 0;
    input_nav_mode = true;
    input_nav_clear();
    *dropped_file = 0;
    mouse_clicked = mouse_back = false;
    while (!chosen && !gone) {
        window_draw_game();
        ui_fill(0, 0, ui_w, ui_h, 0xFF132433);
        float w = fminf(U(560), ui_w - U(32)), x = (ui_w - w) / 2, y = fmaxf(U(10), ui_h / 2 - U(225));
        const char *text = *remark ? remark : trouble;
        if (y + U(150 + 134 + 100) + (*text ? ui_paragraph(0, 0, U(15), w - U(16), 0, text) : 0) > ui_h) {      /* a small window: rather the buttons than the picture */
            ui_text(x, U(6), U(22), w, UI_CENTRE, 0xFFFFFFFF, GAME_NAME);
            y = U(44);
        } else {
            barrel(ui_w / 2.0f, y, U(88));
            ui_text(x, y + U(98), U(26), w, UI_CENTRE, 0xFFFFFFFF, GAME_NAME);
            y += U(150);
        }
        ui_round(x, y, w, U(118), U(14), 0xFF3B566E);
        ui_round(x + U(2), y + U(2), w - U(4), U(114), U(12), 0xFF1A3144);
        ui_text(x + U(8), y + U(18), U(19), w - U(16), UI_CENTRE, INK, "Drop your " GAME_NAME);
        ui_text(x + U(8), y + U(46), U(19), w - U(16), UI_CENTRE, INK, GAME_EDITION " ROM on this window");
        ui_text(x + U(8), y + U(82), U(14), w - U(16), UI_CENTRE, SOFT, "a .sfc or .smc file of 4 MiB, needed only this once");
        y += U(134);
        if (*text) y += ui_paragraph(x + U(8), y, U(15), w - U(16), WARN, text) + U(10);

        Nav k = input_nav();
        static const char *const button[] = { "Choose a file...", "Quit" };
        if (k.up || k.down || k.left || k.right) at ^= 1;
        bool use = k.ok;
        for (int i = 0; i < 2; i++) {
            float bw = i ? U(110) : U(200), bx = ui_w / 2.0f - U(160) + (i ? U(210) : 0);
            if (inside(bx, y, bw, U(38))) { if (mouse_moved) at = i; if (mouse_clicked) { at = i; use = true; } }
            ui_round(bx, y, bw, U(38), U(10), at == i ? ACCENT : 0xFF29435A);
            ui_text(bx, y + U(7), U(17), bw, UI_CENTRE, at == i ? 0xFF101A26 : INK, button[i]);
        }
        y += U(50);
        ui_paragraph(x + U(8), y, U(13), w - U(16), FAINT, GAME_ASSETS ? "The program takes the pictures, sounds and levels out of it into a folder \"assets\". After that it does not need the ROM any more. Nothing is sent anywhere."
                                                                           : "The program keeps a copy of it with your other files and reads it at every start. Nothing is sent anywhere.");
        mouse_clicked = mouse_moved = mouse_back = false;
        window_draw_message();
        window_test_note("start screen", button[at]);
        window_show();
        window_events();

        if (k.back || (use && at == 1)) gone = true;
        else if (use) { dialog_start(); remark = ""; }
        switch (dialog_result(path, n)) {
        case DIALOG_CHOSEN: chosen = true; break;
        case DIALOG_MISSING: remark = "This system has no file dialog I know of. Drop the file on this window, or start the program with its path."; break;
        }
        if (*dropped_file) { snprintf(path, n, "%s", dropped_file); *dropped_file = 0; chosen = true; }
    }
    input_nav_mode = false;
    input_release_all();
    return chosen;
}
