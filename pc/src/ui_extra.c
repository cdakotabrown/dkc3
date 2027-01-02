/* What a player on a PC expects around the game: screenshots, the look of a TV, saving by itself, the window's place, no screen saver.
 * It looks at the game's memory through game_port.h and never writes there. After umihara-kawase/pc/window.c, menu.c and ui_enhanced.c (same author);
 * the window's place is new. docs/frontend.md */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"
#include "snes.h"
#include "ui_api.h"

enum { LINES = 224 };
static bool test_log(void) { static int on = -1; if (on < 0) on = getenv(GAME_ENV("LOG")) != NULL; return on; }

/* ================================================ screenshots ================================================ */

void extra_screenshot(void) {
    static int n = 1;
    char name[64];
    int w, pitch, lines = window_whole_lines();
    const uint32_t *p = window_whole_picture(&w, &pitch);
    uint32_t *own = malloc((size_t)w * (size_t)lines * 4);
    if (!own) return;
    for (int i = 0; i < w * lines; i++) own[i] = p[i / w * pitch + i % w];
    folder_create(player_path("screenshots"));
    for (; n < 100000; n++) {
        snprintf(name, sizeof name, "screenshots/" GAME_FILE "-%04d.png", n);
        if (!file_exists(player_path(name))) break;
    }
    if (picture_write(player_path(name), own, w, lines)) say("Saved %s", name);
    else say("The screenshot cannot be saved in %s", player_folder);
    free(own);
}

/* ================================================ the look of a TV ================================================ */

/* Dark gaps between the lines, and for the CRT look the red, green and blue stripes: two thin textures multiplied onto the picture */
static SDL_Texture *line_shade, *column_shade;
static SDL_Rect shaded;

void extra_draw_reset(void) {
    if (line_shade) SDL_DestroyTexture(line_shade);
    if (column_shade) SDL_DestroyTexture(column_shade);
    line_shade = column_shade = NULL;
}
static SDL_Texture *shade(int w, int h, const uint32_t *p) {
    SDL_Texture *t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t) return NULL;
    SDL_UpdateTexture(t, NULL, p, w * 4);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_MOD);
    return t;
}
void extra_draw_tv(SDL_Texture *picture, const SDL_Rect *to, bool crt) {
    static bool made_crt;
    if (to->h < LINES * 2) return;                    /* no room for gaps */
    if (!line_shade || !column_shade || shaded.w != to->w || shaded.h != to->h || made_crt != crt) {
        uint32_t *p = malloc((size_t)(to->w > to->h ? to->w : to->h) * 4);
        if (!p) return;
        extra_draw_reset();
        for (int y = 0; y < to->h; y++) {
            double at = (y + 1.0) * LINES / to->h, off = 2 * fabs(at - floor(at) - 0.5);     /* 0 in the middle of a line, 1 in its lowest row, also with two rows for a line */
            uint32_t v = (uint32_t)(255 * (1 - (crt ? 0.55 : 0.45) * off * off * off));
            p[y] = v << 16 | v << 8 | v;
        }
        line_shade = shade(1, to->h, p);
        int stripe = to->h / 700 + 1;
        for (int x = 0; x < to->w; x++) {
            static const uint32_t mask[3] = { 0xFFDCDC, 0xDCFFDC, 0xDCDCFF };
            p[x] = crt ? mask[x / stripe % 3] : 0xFFFFFF;
        }
        column_shade = shade(to->w, 1, p);
        free(p);
        shaded = *to; made_crt = crt;
    }
    if (crt && picture) {                             /* bright parts glow a little; this also makes up for the gaps */
        SDL_SetTextureScaleMode(picture, SDL_ScaleModeLinear);
        SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_ADD);
        SDL_SetTextureColorMod(picture, 60, 60, 60);
        SDL_RenderCopy(renderer, picture, NULL, to);
        SDL_SetTextureColorMod(picture, 255, 255, 255);
        SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_NONE);
    }
    if (line_shade) SDL_RenderCopy(renderer, line_shade, NULL, to);
    if (crt && column_shade) SDL_RenderCopy(renderer, column_shade, NULL, to);
}

/* ================================================ saving by itself ================================================ */

/* Where the game is, at a checkpoint: the game's own file says (game_port.h) */
int extra_where(void) { return game_where(); }

/* A level begins when one comes to it from the map or the title. Bonus rooms and other parts of a level are loaded without either. */
static bool arriving = true, fresh = true;
void extra_went_elsewhere(void) { arriving = fresh = false; }           /* loaded or rewound into the middle of something */
void extra_checkpoint(uint32_t resume_pc) {
    enum { LONG = 240 };
    static int last = -1, frames;
    int where = extra_where();
    if (where == WHERE_MAP || where == WHERE_NO_GAME) { arriving = fresh = true; frames = 0; return; }
    if (where == WHERE_BETWEEN && play_before_start()) arriving = fresh = true;
    if (where != WHERE_LEVEL || !(arriving || fresh) || !game_level_starts()) return;
    if (fresh) play_level_begins(resume_pc);
    fresh = false;
    if (!arriving) return;
    if (!game_picture_bright() && ++frames < LONG) return;      /* it comes out of the dark: the small picture should show something */
    arriving = false;
    if (!settings.autosave) return;
    int now = game_level_id();                        /* the level, and in a contest whose turn it is */
    static bool told;
    bool ok = state_autosave(SLOT_AUTO, now != last, resume_pc);     /* the same level again takes the place of the first try */
    if (ok) last = now;
    else if (!told) { say("The start of the level could not be saved in %sstates", player_folder); told = true; }
    if (test_log()) printf("autosave: level %X, %s\n", now & 0xFFFF, ok ? "ok" : "FAILED");
}
/* The program is closed. Is there a game to go on with? */
bool extra_stopped(uint32_t resume_pc) {
    int where = extra_where();
    bool kept = settings.autosave && (where == WHERE_LEVEL || where == WHERE_MAP) && state_autosave(SLOT_STOPPED, false, resume_pc);
    bool changed = settings.stopped != kept;
    settings.stopped = kept;
    if (test_log()) printf("stopped: where %d, %s\n", where, kept ? "kept" : "nothing to go on with");
    return changed;
}

/* ================================================ the window's place ================================================ */

/* The screens' usable parts. <GAME>_SCREENS=WxH+X+Y,... for tests: SDL's drivers without a display have one only. */
enum { SCREENS = 16 };
static int screens(SDL_Rect *s) {
    int n = 0;
    for (const char *at = getenv(GAME_ENV("SCREENS")); at && n < SCREENS; at = strchr(at, ',') ? strchr(at, ',') + 1 : NULL)
        n += sscanf(at, "%dx%d+%d+%d", &s[n].w, &s[n].h, &s[n].x, &s[n].y) == 4;
    for (int i = 0; !getenv(GAME_ENV("SCREENS")) && i < SDL_GetNumVideoDisplays() && n < SCREENS; i++) n += !SDL_GetDisplayUsableBounds(i, &s[n]);
    if (!n) s[n++] = (SDL_Rect){ 0, 0, 1280, 720 };
    return n;
}
/* the screen that shows most of it; -1 = none does */
static int best_screen(const SDL_Rect *s, int n, const SDL_Rect *w) {
    int best = -1;
    int64_t most = 0;
    for (int i = 0; i < n; i++) {
        SDL_Rect both;
        if (!SDL_IntersectRect(&s[i], w, &both) || (int64_t)both.w * both.h <= most) continue;
        most = (int64_t)both.w * both.h; best = i;
    }
    return best;
}
static int within(int at, int size, int from, int room) { return size >= room || at < from ? from : at + size > from + room ? from + room - size : at; }

/* The window as it was the last time, wholly on the screen it was on; on the first one if that is gone, or at the very first start. */
void extra_window_place(SDL_Rect *to) {
    SDL_Rect s[SCREENS], w = { settings.window_x, settings.window_y, settings.window_width, settings.window_height };
    int n = screens(s), i = -1;
    bool known = settings.window_x != PLACE_NONE && settings.window_y != PLACE_NONE;
    if (known) i = best_screen(s, n, &(SDL_Rect){ w.x, w.y, w.w > 0 ? w.w : 1, w.h > 0 ? w.h : 1 });
    if (i < 0) { i = 0; known = false; }
    if (w.w < 256 || w.h < LINES || w.w > s[i].w || w.h > s[i].h) {
        int times = s[i].h * 85 / 100 / LINES;
        for (times = times < 1 ? 1 : times; ; times--) { window_multiple_size(times, &w.w, &w.h); if (w.w <= s[i].w || times == 1) break; }
    }
    w.x = known ? within(w.x, w.w, s[i].x, s[i].w) : s[i].x + (s[i].w - w.w) / 2;
    w.y = known ? within(w.y, w.h, s[i].y, s[i].h) : s[i].y + (s[i].h - w.h) / 2;
    *to = w;
    if (test_log()) printf("window: %d,%d %dx%d on screen %d%s%s\n", w.x, w.y, w.w, w.h, i, settings.maximized ? ", maximized" : "", settings.fullscreen ? ", fullscreen" : "");
}
/* The title bar must be within reach, too. How high it is, is only known now. */
void extra_window_opened(void) {
    SDL_Rect s[SCREENS], w;
    int n = screens(s), top, i;
    if (settings.fullscreen || settings.maximized || SDL_GetWindowBordersSize(window, &top, NULL, NULL, NULL)) return;
    SDL_GetWindowPosition(window, &w.x, &w.y);
    SDL_GetWindowSize(window, &w.w, &w.h);
    if ((i = best_screen(s, n, &w)) >= 0 && w.y - top < s[i].y) SDL_SetWindowPosition(window, w.x, s[i].y + top);
}
/* Somebody moved it. `whole`: it fills a screen (fullscreen, maximized): then only the screen is worth remembering, for the next start.
 * The place the program itself asked for is not noted down again: some systems report it shifted by the frame, and the window would wander. */
bool extra_window_moved(int x, int y, bool whole) {
    SDL_Rect s[SCREENS], old = { settings.window_x, settings.window_y, settings.window_width > 0 ? settings.window_width : 1, settings.window_height > 0 ? settings.window_height : 1 };
    int n = screens(s), wx = settings.window_x, wy = settings.window_y;
    if (!whole) { settings.window_x = x; settings.window_y = y; return wx != x || wy != y; }
    int now = best_screen(s, n, &(SDL_Rect){ x + 32, y + 32, 64, 64 }), was = settings.window_x == PLACE_NONE ? 0 : best_screen(s, n, &old);
    if (now < 0 || now == was) return false;
    settings.window_x = s[now].x + (s[now].w - old.w) / 2;
    settings.window_y = s[now].y + (s[now].h - old.h) / 2;
    return true;
}

/* ================================================ the screen saver ================================================ */

/* With a controller in hand the system believes that nobody is there. While the game stands still it may do what it likes. */
void extra_screen_awake(bool playing) {
    static int now = -1;
    if (now == playing) return;
    now = playing;
    if (playing) SDL_DisableScreenSaver(); else SDL_EnableScreenSaver();
}
