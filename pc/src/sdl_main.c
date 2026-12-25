/* Donkey Kong Country 3 in a window: start-up, picture, sound, pace, battery memory, checkpoints. The menu is ui_menu.c, keys and
 * controllers ui_input.c, settings settings.c, saved states ui_states.c, rewind rewind.c. How it works: docs/runtime.md ("The window program").
 * After umihara-kawase/pc/window.c and snes-libble/pc/src/sdl_main.c (same author).
 *
 *   dkc3 [ROM] [--fullscreen] [--folder PATH]        for developers also --enhanced (profile.h), with NATIVE=1 readable C (native.h)
 *
 * For tests (tools/check_window.py), environment variables: DKC3_ACTIONS="tick:action,..." (see script_action; a tick is one picture shown,
 * of the game or of the menu), DKC3_FAST=1 no waiting, DKC3_LOG=1 prints what the player is told, DKC3_TRACE=1 a line for each checkpoint,
 * DKC3_RANDOM=seed buttons that depend only on the frame's number, DKC3_LEVEL=n a new game goes to that level, DKC3_NO_DIALOG=1 opens no
 * other program, DKC3_DUMP (trace_dump_state), DKC3_SOUND_CLOCK=n an imagined sound card whose clock is n millionths fast. */
#define SDL_MAIN_HANDLED
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ui_api.h"
#include "settings.h"
#include "cpu.h"
#include "assets.h"
#include "snes.h"
#include "video.h"
#include "profile.h"
#include "native.h"
#include "savestate.h"
#include "rewind.h"

enum { LINES = 224 };
#define NAME "Donkey Kong Country 3"
static const double frame_rate = 21477270.0 / 357366;               /* 60.0988 pictures a second: frames of 357368 and 357364 clocks in turn */

SDL_Window *window;
SDL_Renderer *renderer;
static SDL_Texture *texture, *scaled;
static uint32_t shown[LINES * VIDEO_PITCH];           /* the last whole picture of the game */
static int shown_w = 256;
static bool testing_fast, test_log, test_trace;
static bool unfocused, minimised, playing, settings_changed, folder_ok;
static char message[256];
static uint32_t message_end;
static unsigned long now_tick;

void say(const char *format, ...) {
    va_list a;
    va_start(a, format);
    vsnprintf(message, sizeof message, format, a);
    va_end(a);
    size_t length = strlen(message);
    message_end = SDL_GetTicks() + 3000 + (length > 40 ? (uint32_t)(length - 40) * 50 : 0);
    if (test_log) { printf("%lu say: %s\n", now_tick, message); fflush(stdout); }
}
void window_test_note(const char *page, const char *item) {
    static char last[200];
    char now[200];
    snprintf(now, sizeof now, "%s / %s", page, item);
    if (!test_log || !strcmp(now, last)) return;
    strcpy(last, now);
    printf("%lu menu: %s\n", now_tick, now);
    fflush(stdout);
}

/* ================================================ battery memory ================================================ */

static uint8_t saved_battery[sizeof snes.sram], seen_battery[sizeof snes.sram];
static bool blank(const char *p, size_t n) { return n == 0 || (!memcmp(p, p + 1, n - 1) && (*p == 0 || *p == '\xFF')); }
static void battery_load(void) {
    static const char *const names[] = { "dkc3.srm", "dkc3.srm.bak" };
    for (int i = 0; i < 2; i++) {
        size_t size;
        char *data = player_read(player_path(names[i]), 1 << 16, &size);
        bool good = data && size == sizeof snes.sram && !blank(data, size);       /* empty: what a power cut can leave; the game's never is */
        if (data && !good && !i && !blank(data, size)) player_write(player_path("dkc3.srm.damaged"), data, size);      /* perhaps somebody can still use it */
        if (good) memcpy(snes.sram, data, size);
        free(data);
        if (!good) continue;
        if (i) say("dkc3.srm was missing or damaged; the copy from the last start is used");
        else player_write(player_path(names[1]), snes.sram, sizeof snes.sram);
        break;
    }
    memcpy(saved_battery, snes.sram, sizeof saved_battery);
    memcpy(seen_battery, snes.sram, sizeof seen_battery);
}
static void battery_save(bool now) {
    static uint32_t again;                            /* writing failed: when to try once more; 0 = it did not */
    bool still = !memcmp(seen_battery, snes.sram, sizeof seen_battery);           /* the game is not in the middle of writing */
    memcpy(seen_battery, snes.sram, sizeof seen_battery);
    if (!memcmp(saved_battery, snes.sram, sizeof saved_battery) || !(still || now)) return;
    if (again && !now && (int32_t)(SDL_GetTicks() - again) < 0) return;
    if (player_write(player_path("dkc3.srm"), snes.sram, sizeof snes.sram)) {
        if (again) say("What the game saved is safe now");
        again = 0;
        memcpy(saved_battery, snes.sram, sizeof saved_battery);
        if (test_log) printf("%lu battery: written %08X\n", now_tick, (unsigned)crc32_of(snes.sram, sizeof snes.sram));
    } else {
        if (!again) say("What the game saved cannot be written: dkc3.srm is not writable. I keep trying");
        again = (SDL_GetTicks() + 10000) | 1;
    }
}

/* ================================================ picture ================================================ */

const uint32_t *window_picture(int *w, int *pitch) { *w = shown_w; *pitch = VIDEO_PITCH; return shown; }

static void free_texture(SDL_Texture **t) { if (*t) SDL_DestroyTexture(*t); *t = NULL; }
static void have_texture(SDL_Texture **t, int access, int w, int h, SDL_ScaleMode mode) {
    int tw = 0, th = 0;
    if (*t) SDL_QueryTexture(*t, NULL, NULL, &tw, &th);
    if (tw != w || th != h) {
        free_texture(t);
        *t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, access, w, h);
    }
    if (*t) SDL_SetTextureScaleMode(*t, mode);
}
static double picture_shape(void) { return settings.square_pixels ? 256.0 / LINES : 4.0 / 3; }

void window_draw_game(void) {
    ui_begin(renderer);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    if (!playing) return;
    have_texture(&texture, SDL_TEXTUREACCESS_STREAMING, shown_w, LINES, SDL_ScaleModeNearest);
    if (!texture) return;
    SDL_UpdateTexture(texture, NULL, shown, VIDEO_PITCH * 4);
    double shape = picture_shape();
    int h = ui_h, w = (int)lround(h * shape);
    if (w > ui_w) { w = ui_w; h = (int)lround(w / shape); }
    if (settings.scaling == SCALE_INTEGER && h >= LINES) { h = h / LINES * LINES; w = (int)lround(h * shape); }
    SDL_Rect to = { (ui_w - w) / 2, (ui_h - h) / 2, w, h };
    if (settings.scaling == SCALE_SMOOTH) {
        SDL_SetTextureScaleMode(texture, SDL_ScaleModeLinear);
        SDL_RenderCopy(renderer, texture, NULL, &to);
        return;
    }
    /* enlarge by whole numbers with hard edges, then smoothly the rest of the way: every pixel looks the same size */
    int across = (w + shown_w - 1) / shown_w, down = (h + LINES - 1) / LINES;
    across = across < 1 ? 1 : across > 8 ? 8 : across;
    down = down < 1 ? 1 : down > 8 ? 8 : down;
    if (w == shown_w * across && h == LINES * down) { SDL_RenderCopy(renderer, texture, NULL, &to); return; }
    have_texture(&scaled, SDL_TEXTUREACCESS_TARGET, shown_w * across, LINES * down, SDL_ScaleModeLinear);
    if (scaled && !SDL_SetRenderTarget(renderer, scaled)) {
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_SetRenderTarget(renderer, NULL);
        SDL_RenderCopy(renderer, scaled, NULL, &to);
    } else SDL_RenderCopy(renderer, texture, NULL, &to);
}
static void tag(float y, const char *text, bool right) {
    float u = ui_unit, size = 15 * u, room = ui_w - 40 * u, w = ui_text_width(size, text);
    if (w > room) w = room;
    float x = right ? ui_w - w - 22 * u : 10 * u;
    ui_round(x, y, w + 12 * u, 24 * u, 6 * u, 0xC8101A26);
    ui_text(x + 6 * u, y + 2 * u, size, room, UI_LEFT, 0xFFF4F1E8, text);
}
const char *window_message(void) { return (int32_t)(message_end - SDL_GetTicks()) > 0 ? message : ""; }
void window_draw_message(void) {
    if (!*window_message()) return;
    float u = ui_unit, size = 15 * u, room = ui_w - 40 * u;
    if (ui_text_width(size, message) <= room) { tag(ui_h - 34 * u, message, false); return; }
    float h = ui_paragraph(0, 0, size, room, 0, message);
    ui_round(10 * u, ui_h - h - 14 * u, room + 12 * u, h + 4 * u, 6 * u, 0xC8101A26);
    ui_paragraph(16 * u, ui_h - h - 12 * u, size, room, 0xFFF4F1E8, message);
}
static char test_shot[1024];                          /* the next picture as the player sees it, into this file */
static void take_test_shot(void) {
    if (!*test_shot) return;
    uint32_t *p = malloc((size_t)ui_w * ui_h * 4);
    SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_XRGB8888, p, ui_w * 4);
    printf("%lu shot: %s %dx%d %s\n", now_tick, test_shot, ui_w, ui_h, picture_write(test_shot, p, ui_w, ui_h) ? "ok" : "FAILED");
    fflush(stdout);
    free(p);
    *test_shot = 0;
}
static void draw_picture(const char *note) {
    window_draw_game();
    if (note) tag(10 * ui_unit, note, true);
    window_draw_message();
}

/* ================================================ time ================================================ */

static double next_picture;                           /* in ticks of the clock */
static unsigned long late_pictures, pictures_dropped;

static double clock_now(void) { return (double)SDL_GetPerformanceCounter(); }
static double second(void) { return (double)SDL_GetPerformanceFrequency(); }
static void pace(void) {                              /* the console's clock sets the pace, never the display */
    double period = second() / frame_rate, now = clock_now();
    next_picture += period;
    if (testing_fast || now > next_picture + 4 * period) { next_picture = now; if (!testing_fast) late_pictures++; return; }     /* much too late: do not hurry after it */
    double ms = (next_picture - now) * 1000 / second();
    if (ms > 1.5) SDL_Delay((uint32_t)(ms - 1));
    while (clock_now() < next_picture) {}
}
static void present(bool of_game) {
    if (minimised) return;
    take_test_shot();
    /* With vsync a 60.0 Hz display is a little slower than the console and one of 50 Hz much: leave out a picture rather than slow down */
    if (of_game && settings.vsync && !testing_fast && clock_now() > next_picture + 1.5 * second() / frame_rate) { pictures_dropped++; return; }
    SDL_RenderPresent(renderer);
}
void window_show(void) { now_tick++; present(false); pace(); }

/* ================================================ sound ================================================ */

static SDL_AudioDeviceID audio;
static int audio_rate = 48000, audio_target;          /* frames that should be waiting when the next ones come */
static double audio_level, audio_stretch = 1;
static int16_t last_sample[2];
static bool audio_running;
static uint32_t audio_retry;
static unsigned long audio_gaps;
static int audio_most;

static bool sound_imagined;                           /* DKC3_SOUND_CLOCK. SDL's dummy driver is off by percents */
static double imagined_rate;
static int64_t imagined_put, imagined_taken;
static int sound_waiting(void) {
    static double begin;
    if (!sound_imagined) return (int)(SDL_GetQueuedAudioSize(audio) / 4);
    if (begin == 0) begin = clock_now();
    int64_t block = (int64_t)((clock_now() - begin) / second() * imagined_rate) / 512 * 512;
    if (block > imagined_taken) imagined_taken = block;
    if (imagined_put < imagined_taken) imagined_put = imagined_taken;       /* it played silence */
    return (int)(imagined_put - imagined_taken);
}
static void sound_put(const int16_t *s, int n) { if (sound_imagined) imagined_put += n; else SDL_QueueAudio(audio, s, (Uint32)n * 4); }

static void sound_open(void) {
    static const int block[] = { 256, 512, 1024 }, target[] = { 768, 1280, 3072 };
    SDL_AudioSpec want = { .freq = 48000, .format = AUDIO_S16SYS, .channels = 2, .samples = (Uint16)block[settings.latency] }, have;
    if (audio) SDL_CloseAudioDevice(audio);
    audio = 0;
    audio_running = false;
    audio_retry = SDL_GetTicks() + 2000;
    if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (!audio) return;
    audio_rate = have.freq;
    if (getenv("DKC3_SOUND_CLOCK")) { sound_imagined = true; imagined_rate = audio_rate * (1 + atof(getenv("DKC3_SOUND_CLOCK")) / 1e6); }
    audio_target = target[settings.latency] > have.samples * 3 / 2 ? target[settings.latency] : have.samples * 3 / 2;
    SDL_PauseAudioDevice(audio, 0);
}
static void sound_quiet(void) {                       /* stop without a click; the device goes on with silence */
    int16_t fade[2 * 256];
    if (!audio || !audio_running) return;
    for (int i = 0; i < 256; i++) for (int c = 0; c < 2; c++) fade[2 * i + c] = (int16_t)(last_sample[c] * (255 - i) / 256);
    sound_put(fade, 256);
    audio_running = false;
}
static void sound_queue(int16_t *s, int n) {
    double gain = settings.volume * settings.volume / 10000.0;
    int waiting = sound_waiting();
    static double last_put;                           /* for the log: was it this program or the computer that was late? */
    static clock_t last_work;
    if (audio_running && waiting > audio_most) audio_most = waiting;
    if (!n) return;
    if (audio_running && !waiting && !testing_fast) {
        audio_gaps++;
        if (audio_target < 3072) audio_target += 256;             /* this computer is often late: keep more in hand */
        if (test_log) printf("%lu gap in the sound: %.0f ms since the last piece, of which %.0f ms were our work\n", now_tick, (clock_now() - last_put) * 1000 / second(), (clock() - last_work) * 1000.0 / CLOCKS_PER_SEC);
    }
    if (!audio_running || !waiting) {                 /* begin, or begin again after a gap: fill up to the target and fade in */
        static const int16_t silence[2 * 4096];
        int missing = audio_target - waiting;
        if (missing > 0) sound_put(silence, missing < 4096 ? missing : 4096);
        for (int i = 0; i < 256 && i < n; i++) for (int c = 0; c < 2; c++) s[2 * i + c] = (int16_t)(s[2 * i + c] * i / 256);
        audio_level = audio_target;
        audio_running = true;
    } else if (waiting > audio_target * 4 + 4096) {   /* far too much: the computer slept, or we ran too fast */
        if (sound_imagined) imagined_put = imagined_taken; else SDL_ClearQueuedAudio(audio);
        audio_running = false;
    } else audio_level += (waiting - audio_level) * 0.02;
    if (gain < 1) for (int i = 0; i < 2 * n; i++) s[i] = (int16_t)(s[i] * gain);
    last_sample[0] = s[2 * n - 2]; last_sample[1] = s[2 * n - 1];
    sound_put(s, n);
    last_put = clock_now(); last_work = clock();
    /* The sound card's clock is never exactly ours: make up to half a percent more or less, which nobody hears */
    double error = (audio_target - audio_level) / (audio_target * 0.4);
    error = error > 1 ? 1 : error < -1 ? -1 : error;
    static double habit;                              /* what this device turned out to need all the time */
    habit += error * 0.00001;
    habit = habit > 0.004 ? 0.004 : habit < -0.004 ? -0.004 : habit;
    audio_stretch = 1 + habit + 0.005 * error;
}
/* What the console made since the last picture, at the device's rate: a cubic curve through the four samples around each point */
static int sound_take(int16_t *out, int most) {
    static int16_t in[2 * (3 + 1024)];                /* the last three samples of the time before stand in front */
    static double at;                                 /* between in[1] and in[2], and on */
    int n = apu_take_samples(in + 2 * 3, 1024), m = 0;
    if (test_trace && n) printf("SOUND %d %08X\n", n, (unsigned)crc32_of(in + 2 * 3, (size_t)n * 4));
    double step = 32040 / (audio_rate * audio_stretch);
    for (; at < n && m < most; at += step, m++) {
        int i = (int)at;
        double t = at - i;
        for (int c = 0; c < 2; c++) {
            double p0 = in[2 * i + c], p1 = in[2 * i + 2 + c], p2 = in[2 * i + 4 + c], p3 = in[2 * i + 6 + c];
            double v = p1 + 0.5 * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
            out[2 * m + c] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
    }
    at = at > n ? at - n : 0;
    if (n) memmove(in, in + 2 * n, 2 * 3 * sizeof *in);
    return m;
}
static void sound_frame(bool heard) {
    static int16_t buffer[2 * 8192];
    int n = sound_take(buffer, 8192);
    if (audio && SDL_GetAudioDeviceStatus(audio) == SDL_AUDIO_STOPPED) { SDL_CloseAudioDevice(audio); audio = 0; audio_retry = 0; }
    if (!audio && (int32_t)(SDL_GetTicks() - audio_retry) >= 0 && SDL_GetNumAudioDevices(0) != 0) sound_open();
    if (!audio) return;
    if (heard) sound_queue(buffer, n); else sound_quiet();
}

/* ================================================ the window ================================================ */

static bool is_fullscreen(void) { return SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP; }
static void multiple_size(int lines_times, int *w, int *h) { *h = LINES * lines_times; *w = (int)lround(*h * picture_shape()); }
void window_multiple(int lines_times) {
    int w, h;
    if (is_fullscreen()) window_toggle_fullscreen();
    multiple_size(lines_times, &w, &h);
    SDL_RestoreWindow(window);
    SDL_SetWindowSize(window, w, h);
    settings_changed = true;
}
int window_current_multiple(void) {
    int w, h, mw, mh;
    SDL_GetWindowSize(window, &w, &h);
    if (h % LINES || is_fullscreen()) return 0;
    multiple_size(h / LINES, &mw, &mh);
    return w == mw ? h / LINES : 0;
}
void window_toggle_fullscreen(void) {
    settings.fullscreen = !is_fullscreen();
    if (SDL_SetWindowFullscreen(window, settings.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0)) say("Fullscreen does not work here: %s", SDL_GetError());
    settings.fullscreen = is_fullscreen();
    settings_changed = true;
}
enum { REWIND_BYTES = 64 << 20 };
void window_setting_changed(const int *s) {
    settings_changed = true;
    if (s == &settings.fullscreen) {
        if (settings.fullscreen != is_fullscreen()) window_toggle_fullscreen();
    } else if (s == &settings.vsync) SDL_RenderSetVSync(renderer, settings.vsync);
    else if (s == &settings.latency) { if (audio) sound_open(); }
    else if (s == &settings.swap_pads) input_swap_pads();
    else if (s == &settings.rewind) rewind_open(settings.rewind ? REWIND_BYTES : 0);
    else if (s == &settings.square_pixels) {          /* a window of exactly the old shape follows the new one */
        settings.square_pixels ^= 1;
        int times = window_current_multiple();
        settings.square_pixels ^= 1;
        if (times) window_multiple(times);
    }
}
static void settings_write(void) {
    if (!settings_changed || !folder_ok) return;
    settings_changed = false;
    if (!settings_save(player_path("dkc3.ini"))) say("The settings cannot be saved: dkc3.ini is not writable");
}
static bool at_checkpoint, quitting;                  /* the window was closed at another moment */
static _Noreturn void leave(int code) {
    if (playing) { rewind_let_go(); battery_save(true); }
    settings_write();
    if (test_log) printf("%lu end: sound gaps %lu, waiting %.0f of %d, at most %d; late %lu, dropped %lu; rewind %zu frames, %zu bytes, wrong %lu\n", now_tick, audio_gaps, audio_level,
                         audio_target, audio_most, late_pictures, pictures_dropped, rewind_depth(), rewind_bytes(), rewind_wrong);
    fflush(stdout);
    SDL_Quit();
    exit(code);
}
void window_quit(void) { leave(0); }

double mouse_x, mouse_y, mouse_wheel;
bool mouse_moved, mouse_clicked, mouse_back, mouse_down;
char dropped_file[1024];
static uint32_t mouse_seen;

static void mouse_at(int x, int y) {
    int w, h, ow, oh;
    SDL_GetWindowSize(window, &w, &h);
    SDL_GetRendererOutputSize(renderer, &ow, &oh);
    mouse_x = (x + 0.5) * ow / (w ? w : 1); mouse_y = (y + 0.5) * oh / (h ? h : 1);
}
static void script(void);
void window_events(void) {
    SDL_Event e;
    script();
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT:
            if (!playing || at_checkpoint) leave(0);
            quitting = true;                          /* the frame ends first */
            break;
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) unfocused = true;
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) { unfocused = false; mouse_clicked = false; }
            if (e.window.event == SDL_WINDOWEVENT_MINIMIZED) minimised = true;
            if (e.window.event == SDL_WINDOWEVENT_RESTORED || e.window.event == SDL_WINDOWEVENT_MAXIMIZED || e.window.event == SDL_WINDOWEVENT_SHOWN) minimised = false;
            if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED && playing) {
                settings.fullscreen = is_fullscreen();
                if (!settings.fullscreen && !(SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED))
                    SDL_GetWindowSize(window, &settings.window_width, &settings.window_height);
                settings_changed = true;
            }
            break;
        case SDL_RENDER_TARGETS_RESET: free_texture(&scaled); break;
        case SDL_RENDER_DEVICE_RESET: free_texture(&texture); free_texture(&scaled); ui_draw_reset(); menu_draw_reset(); break;
        case SDL_AUDIODEVICEREMOVED:
            if (!e.adevice.iscapture && e.adevice.which == audio) { SDL_CloseAudioDevice(audio); audio = 0; audio_running = false; audio_retry = 0; }
            break;
        case SDL_AUDIODEVICEADDED: if (!e.adevice.iscapture && !audio) audio_retry = 0; break;
        case SDL_MOUSEMOTION: mouse_at(e.motion.x, e.motion.y); mouse_moved = true; mouse_seen = SDL_GetTicks(); break;
        case SDL_MOUSEBUTTONDOWN:
            mouse_at(e.button.x, e.button.y);
            mouse_seen = SDL_GetTicks();
            if (e.button.button == SDL_BUTTON_LEFT) mouse_clicked = mouse_down = mouse_moved = true;
            if (e.button.button == SDL_BUTTON_RIGHT) mouse_back = true;
            break;
        case SDL_MOUSEBUTTONUP: if (e.button.button == SDL_BUTTON_LEFT) mouse_down = false; break;
        case SDL_MOUSEWHEEL: mouse_wheel += e.wheel.preciseY; break;
        case SDL_DROPFILE: snprintf(dropped_file, sizeof dropped_file, "%s", e.drop.file); SDL_free(e.drop.file); break;
        case SDL_KEYDOWN:
            if (!e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_RETURN && e.key.keysym.mod & KMOD_ALT) window_toggle_fullscreen();
            else if (!e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_F11 && input_nav_mode) window_toggle_fullscreen();
            break;
        }
        input_event(&e);
    }
    bool show = (input_nav_mode && !input_last_was_pad()) || SDL_GetTicks() - mouse_seen < 2000;
    if (SDL_ShowCursor(SDL_QUERY) != show) SDL_ShowCursor(show);
}

/* ================================================ the game's frames ================================================ */

static bool half_picture;                             /* a state was loaded in the middle of a picture: that one is not shown */
static bool logic_waits = true;                       /* the logic has not begun with the buttons of the next read yet */
static uint32_t random_seed;

void frontend_vblank(void) {                          /* line 225: a picture is complete */
    static unsigned long frames, closing;
    const VideoPicture *p = video_picture();
    if (!half_picture && !minimised && p) { memcpy(shown, p->px, sizeof shown); shown_w = p->w; }
    if (test_trace && !half_picture && p) {
        uint32_t c = 0;
        for (int y = 0; y < LINES; y++) c = c * 31 + crc32_of(p->px[y], (size_t)p->w * 4);
        printf("PICTURE %lu %d %08X\n", snes.frame, p->w, (unsigned)c);
    }
    half_picture = false;
    if (rewind_running()) { static int16_t unheard[2 * 1024]; apu_take_samples(unheard, 1024); return; }       /* on the way to an older frame */
    now_tick++;
    if (quitting && ++closing > 120) leave(0);        /* the game does not get to the end of a frame */
    sound_frame(true);
    if (++frames % 10 == 0) battery_save(false);
    if (!minimised) { draw_picture(NULL); present(true); }
    pace();
    window_events();                                  /* as late as possible, the game reads the pads right after this */
    video_on = !minimised;
}

void frontend_joypad(void) {
    static uint16_t last[2];
    if (rewind_replay(snes.joy)) return;
    snes_pad2 = input_player_2();
    if ((unfocused && settings.pause_unfocused) || input_pad_going()) {      /* this frame still runs, its checkpoint stops the game */
        memcpy(snes.joy, last, sizeof last);
    } else {
        for (int p = 0; p < 2; p++) last[p] = snes.joy[p] = input_pad(p);
        if (logic_waits) input_pads_used();           /* a press during a frame that takes long is kept for the next one */
        logic_waits = false;
    }
    if (random_seed) {
        uint32_t r = (uint32_t)(snes.frame / 9) * 2654435761u + random_seed * 40503u;
        r ^= r >> 15; r *= 2246822519u; r ^= r >> 13;
        snes.joy[0] = (uint16_t)(r & (r >> 16) & 0xCFF0);
        if ((snes.joy[0] & 0x0300) == 0x0300) snes.joy[0] &= ~0x0200;
        if ((snes.joy[0] & 0x0C00) == 0x0C00) snes.joy[0] &= ~0x0400;
        if (snes.frame % 150 < 3) snes.joy[0] |= 0x1000;
        snes.joy[1] = snes_pad2 ? (uint16_t)(r >> 8 & 0xCFF0 & ~0x0600) : 0;
    }
    rewind_pad(snes.joy);
}

static int test_level = -1;
static bool test_room;                                /* DKC3_LEVEL names a room and level 41 is being loaded for it */
static void test_level_to_room(void);
void hook_logic_done(uint32_t pc) {
    if (bus_watch) return;                                   /* a call that native.c compares, not the game: the level's jump would be used up, a frame counted */
    extern uint8_t logic_fresh;
    (void)pc;
    logic_fresh = 1;
    native_force();
    test_level_to_room();
    static unsigned long frames;
    if (test_trace) printf("LOGIC %lu %08X\n", ++frames, (unsigned)crc32_of(snes.wram, sizeof snes.wram));
}
void hook_mode_change(void) {                         /* DKC3_LEVEL, as LEVEL in main.c: a new game goes to that level instead of the map */
    uint8_t *w = snes.wram;
    /* when the map has loaded and is about to run ($B4B179), as in main.c: at $B48009, before the load, the sound driver goes astray and the next upload waits for ever (docs/TRAPS.md) */
    if (test_level < 0 || w[0x523] || w[0x4E] != 0x79 || w[0x4F] != 0xB1 || w[0x50] != 0xB4) return;
    /* a room (kinds 2, 5, 6 in the level's record, bank $FD) has no song of its own: a level with one first (41; for 26-28 the level that leads there, 53-55) and, before its
     * first frame, the room, as main.c (where the reasons are) and tools/lua/random_input.lua */
    const uint8_t *fd = snes.rom + 0x3D0000, *rec = fd + (fd[2 * (test_level & 0xFF)] | fd[2 * (test_level & 0xFF) + 1] << 8);
    int first = test_level >= 256 || rec[1] ? 0 : rec[0] == 6 ? test_level + 27 : rec[0] == 2 || rec[0] == 5 ? 41 : 0;
    test_room = first != 0;
    if (!first) first = test_level;
    w[0xC0] = first & 0xFF; w[0xC1] = first >> 8 & 0xFF; w[0x4E] = 0x93; w[0x4F] = 0x84; w[0x50] = 0x80;       /* each time: a moment played again after rewinding must go the same way */
}
static void test_level_to_room(void) {                /* hook_logic_done: level 41 has loaded */
    uint8_t *w = snes.wram;
    if (!test_room || w[0x4E] != 0x76 || w[0x4F] != 0x80 || w[0x50] != 0xB3) return;
    test_room = false;
    w[0xC0] = test_level & 0xFF; w[0xC1] = test_level >> 8 & 0xFF; w[0x4E] = 0x93; w[0x4F] = 0x84; w[0x50] = 0x80;
}

/* ---- between two frames of logic: the only moment for states, rewinding and the menu ---- */
static uint32_t resume_pc;
static int asked, asked_slot;                         /* by the menu; done here when it is closed */
static int test_save = -1;
void window_ask(int what, int slot) { asked = what; asked_slot = slot; }
bool window_save(int slot) { return state_save_slot(slot, resume_pc); }

static int hotkeys(void) {                            /* returns the menu page to open, -1 = none */
    if (test_save >= 0) { window_save(test_save); test_save = -1; }
    if (input_pressed(ACT_QUICK_SAVE)) window_save(SLOT_QUICK);
    if (input_pressed(ACT_QUICK_LOAD)) window_ask(ASKED_LOAD, SLOT_QUICK);
    if (input_pressed(ACT_FULLSCREEN)) window_toggle_fullscreen();
    if (input_pressed(ACT_RESET)) return PAGE_ASK;
    if (input_pressed(ACT_HELP)) return PAGE_HELP;
    if (input_pressed(ACT_MENU) || input_menu_chord() || input_pad_lost()) return PAGE_MAIN;
    return -1;
}
static void go_elsewhere(void) {                      /* before anything that jumps back into the game */
    at_checkpoint = false;
    logic_waits = half_picture = true;
    next_picture = clock_now();
}
static void do_asked(void) {
    int what = asked;
    asked = ASKED_NOTHING;
    if (!what) return;
    sound_quiet();
    if (what == ASKED_LOAD) {
        go_elsewhere();
        state_load_slot(asked_slot, resume_pc);       /* comes back only if it went wrong */
    } else {
        say("Reset");
        go_elsewhere();
        rewind_open(settings.rewind ? REWIND_BYTES : 0);
        state_reset();
    }
    at_checkpoint = true;
    half_picture = false;
}
/* DKC3_DUMP=frame:file: the state at the checkpoint of that frame goes into the file; if there is one already, it is compared */
static void trace_dump_state(void) {
    const char *what = getenv("DKC3_DUMP"), *path = what ? strchr(what, ':') : NULL;
    if (!path++ || strtoul(what, NULL, 10) != snes.frame) return;
    uint8_t *b;
    size_t n = state_save(&b, resume_pc), m;
    uint8_t *old = (uint8_t *)player_read(path, 4 << 20, &m);
    const char *difference = old && m == n ? state_difference(old, b, n) : NULL;
    if (!old) player_write(path, b, n);
    printf("DUMP %lu: %s\n", snes.frame, !old ? "written" : m != n ? "another size" : difference ? difference : "the same");
    free(b); free(old);
}
static void trace_line(void) {
    uint8_t *b;
    size_t n = state_save(&b, resume_pc);
    static uint8_t none[sizeof snes.sram], keep[sizeof snes.sram];
    free(b);
    memcpy(keep, snes.sram, sizeof keep);             /* the battery memory is not part of a state's life */
    memcpy(snes.sram, none, sizeof none);
    n = state_save(&b, resume_pc);
    memcpy(snes.sram, keep, sizeof keep);
    printf("CHECK %lu %08X level %d pads %04X %04X held %02X%02X %02X%02X new %02X%02X mode %02X%02X\n", snes.frame, (unsigned)crc32_of(b, n), snes.wram[0xC0], snes.joy[0], snes.joy[1],      /* level $C0; Pad1Held $04CA, Pad2Held $04CC, Pad2New $04D0 (cfg/ram.d/kernel.txt, read_pads $8089xx); the mode's routine $4E */
           snes.wram[0x4CB], snes.wram[0x4CA], snes.wram[0x4CD], snes.wram[0x4CC], snes.wram[0x4D1], snes.wram[0x4D0], snes.wram[0x4F], snes.wram[0x4E]);
    free(b);
}
static void checkpoint(uint32_t pc) {
    static bool reached_end;
    bool in_past = false, stopped = false;
    if (settings.rewind && !rewind_is_open()) rewind_open(REWIND_BYTES);      /* after a load */
    resume_pc = pc;
    at_checkpoint = logic_waits = true;
    if (rewind_running()) {
        if (!rewind_arrived(pc)) { at_checkpoint = false; if (quitting) leave(0); return; }
        in_past = stopped = true;
    } else rewind_push(pc);
    if (quitting) leave(0);
    if (test_trace) { trace_line(); trace_dump_state(); }
    for (;;) {
        bool back = settings.rewind && input_held(ACT_REWIND), wait = unfocused && settings.pause_unfocused;
        if (in_past && !back) { rewind_let_go(); in_past = false; }
        int page = back ? -1 : hotkeys();
        if (page >= 0) {
            sound_quiet();
            menu_run(page);
            settings_write();
            stopped = true;
        }
        do_asked();
        if (!back) reached_end = false;
        if (!back && !wait) break;
        stopped = true;
        sound_quiet();
        draw_picture(wait ? "Paused: the window is in the background" : "\u25C0\u25C0");
        window_show();
        window_events();
        if (wait) { SDL_Delay(testing_fast ? 0 : 30); continue; }
        if (!input_held(ACT_REWIND)) continue;
        double due = next_picture;
        go_elsewhere();
        next_picture = due;
        rewind_step();                                /* comes back only if there is nothing older */
        at_checkpoint = true;
        half_picture = false;
        if (!reached_end) say("This is as far back as it goes");
        reached_end = true;
    }
    if (stopped) next_picture = clock_now();
    at_checkpoint = false;
}

/* ================================================ scripted players, for tests ================================================ */

static SDL_Joystick *test_pads[2], *test_pad;          /* test_pad: the one the actions are about, see "pad=2" */
static int test_pad_now;
static struct { unsigned long at; SDL_Scancode key; int button; } releases[32];

static void push_key(SDL_Scancode key, bool down) {
    SDL_Event e = { .type = down ? SDL_KEYDOWN : SDL_KEYUP };
    e.key.state = down; e.key.keysym.scancode = key; e.key.keysym.sym = SDL_GetKeyFromScancode(key);
    SDL_PushEvent(&e);
}
static void push_mouse(int type, const char *at, int button) {
    SDL_Event e = { .type = (Uint32)type };
    int x = 0, y = 0;
    sscanf(at, "%dx%d", &x, &y);
    if (type == SDL_MOUSEMOTION) { e.motion.x = x; e.motion.y = y; } else { e.button.x = x; e.button.y = y; e.button.button = (Uint8)button; }
    SDL_PushEvent(&e);
}
static void push_window(int what) { SDL_Event e = { .type = SDL_WINDOWEVENT }; e.window.event = (Uint8)what; SDL_PushEvent(&e); }
static void release_later(SDL_Scancode key, int button) {
    for (int i = 0; i < 32; i++) if (!releases[i].at) { releases[i].at = now_tick + 3; releases[i].key = key; releases[i].button = button; return; }
}
/* key=NAME (tap) key+NAME key-NAME   pad+ pad- (plug in, pull out)   button=NAME button+NAME button-NAME   axis=NAME:-100..100
 * pad=1 pad=2 (the pad all of these are about)   tap=NAME (a button, down and up within one frame)   pads (prints what the game has)
 * mouse=XxY click=XxY rightclick=XxY wheel=N   shot=FILE size=WxH drop=FILE   focus- focus+ minimise restore   noaudio   memory   quit
 * save=SLOT load=SLOT reset (at the next checkpoint, without the menu)
 * battery=N (as if the game saved: fills the battery memory)   random=SEED (0 = the player's own buttons again) */
static void script_action(char *a) {
    static const char *const names[] = { "key", "button" };
    for (int i = 0; i < 2; i++) {
        size_t n = strlen(names[i]);
        if (strncmp(a, names[i], n) || !a[n] || !strchr("=+-", a[n])) continue;
        SDL_Scancode key = i ? 0 : SDL_GetScancodeFromName(a + n + 1);
        int button = i ? (int)SDL_GameControllerGetButtonFromString(a + n + 1) : -1;
        if (i ? button < 0 || !test_pad : !key) { printf("%lu script: cannot do %s\n", now_tick, a); return; }
        if (i) SDL_JoystickSetVirtualButton(test_pad, button, a[n] != '-'); else push_key(key, a[n] != '-');
        if (a[n] == '=') release_later(key, button);
        return;
    }
    char *value = strchr(a, '=');
    if (value) value++;
    if (!strcmp(a, "pad=1") || !strcmp(a, "pad=2")) { test_pads[test_pad_now] = test_pad; test_pad = test_pads[test_pad_now = value[0] - '1']; }
    else if (!strcmp(a, "pads")) printf("%lu pads: %04X %04X, port 2 %d, game %02X%02X %02X%02X\n", now_tick, snes.joy[0], snes.joy[1], snes_pad2,
                                        snes.wram[0x4CB], snes.wram[0x4CA], snes.wram[0x4CD], snes.wram[0x4CC]);
    else if (!strncmp(a, "battery=", 8)) for (int i = 0; i < (int)sizeof snes.sram; i++) snes.sram[i] = (uint8_t)(atoi(value) + i * 7);
    else if (!strncmp(a, "random=", 7)) random_seed = (uint32_t)atoi(value);
    else if (!strncmp(a, "save=", 5)) test_save = atoi(value);
    else if (!strncmp(a, "load=", 5)) window_ask(ASKED_LOAD, atoi(value));
    else if (!strcmp(a, "reset")) window_ask(ASKED_RESET, 0);
    else if (!strcmp(a, "pad+")) {
#if SDL_VERSION_ATLEAST(2, 24, 0)
        SDL_VirtualJoystickDesc d = { .version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION, .type = SDL_JOYSTICK_TYPE_GAMECONTROLLER, .naxes = 6, .nbuttons = 15,
                                      .button_mask = 0x7FFF, .axis_mask = 0x3F, .name = "Test pad" };
        int index = SDL_JoystickAttachVirtualEx(&d);
        test_pad = SDL_JoystickOpen(index);
        if (!test_pad) printf("%lu script: no virtual pad: %s\n", now_tick, SDL_GetError());
        else { SDL_JoystickSetVirtualAxis(test_pad, 4, -32768); SDL_JoystickSetVirtualAxis(test_pad, 5, -32768); }
#else
        printf("%lu script: %s needs SDL 2.24\n", now_tick, a);
#endif
    } else if (!strcmp(a, "pad-") && test_pad) {
        SDL_JoystickID id = SDL_JoystickInstanceID(test_pad);
        for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_JoystickGetDeviceInstanceID(i) == id) { SDL_JoystickDetachVirtual(i); break; }
        SDL_JoystickClose(test_pad);
        test_pad = NULL;
    } else if (!strncmp(a, "tap=", 4) && test_pad) {
        for (int down = 1; down >= 0; down--) { SDL_JoystickSetVirtualButton(test_pad, SDL_GameControllerGetButtonFromString(value), (Uint8)down); SDL_JoystickUpdate(); }
    } else if (!strncmp(a, "axis=", 5) && test_pad) {
        char *amount = strchr(value, ':');
        if (amount) { *amount++ = 0; SDL_JoystickSetVirtualAxis(test_pad, SDL_GameControllerGetAxisFromString(value), (Sint16)(atoi(amount) * 327)); }
    }
    else if (!strncmp(a, "mouse=", 6)) push_mouse(SDL_MOUSEMOTION, value, 0);
    else if (!strncmp(a, "click=", 6)) { push_mouse(SDL_MOUSEBUTTONDOWN, value, SDL_BUTTON_LEFT); push_mouse(SDL_MOUSEBUTTONUP, value, SDL_BUTTON_LEFT); }
    else if (!strncmp(a, "rightclick=", 11)) push_mouse(SDL_MOUSEBUTTONDOWN, value, SDL_BUTTON_RIGHT);
    else if (!strncmp(a, "wheel=", 6)) { SDL_Event e = { .type = SDL_MOUSEWHEEL }; e.wheel.preciseY = (float)atof(value); SDL_PushEvent(&e); }
    else if (!strncmp(a, "shot=", 5)) snprintf(test_shot, sizeof test_shot, "%s", value);
    else if (!strncmp(a, "size=", 5)) { int w = 0, h = 0; sscanf(value, "%dx%d", &w, &h); SDL_SetWindowSize(window, w, h); }
    else if (!strncmp(a, "drop=", 5)) { SDL_Event e = { .type = SDL_DROPFILE }; e.drop.file = SDL_strdup(value); SDL_PushEvent(&e); }
    else if (!strcmp(a, "focus-")) push_window(SDL_WINDOWEVENT_FOCUS_LOST);
    else if (!strcmp(a, "focus+")) push_window(SDL_WINDOWEVENT_FOCUS_GAINED);
    else if (!strcmp(a, "minimise")) push_window(SDL_WINDOWEVENT_MINIMIZED);
    else if (!strcmp(a, "restore")) push_window(SDL_WINDOWEVENT_RESTORED);
    else if (!strcmp(a, "noaudio")) { SDL_Event e = { .type = SDL_AUDIODEVICEREMOVED }; e.adevice.which = audio; SDL_PushEvent(&e); }
    else if (!strcmp(a, "memory"))
        printf("%lu memory: %08X, frame %lu, sound %s, clock %.4f\n", now_tick, (unsigned)crc32_of(snes.wram, sizeof snes.wram), snes.frame, audio ? "on" : "off", clock_now() / second());
    else if (!strcmp(a, "quit")) { SDL_Event e = { .type = SDL_QUIT }; SDL_PushEvent(&e); }
    else printf("%lu script: unknown action %s\n", now_tick, a);
}
static void script(void) {
    static const char *at;
    static bool begun;
    if (!begun) { at = getenv("DKC3_ACTIONS"); begun = true; }
    for (int i = 0; i < 32; i++) {
        if (!releases[i].at || releases[i].at > now_tick) continue;
        if (releases[i].key) push_key(releases[i].key, false);
        else if (test_pad) SDL_JoystickSetVirtualButton(test_pad, releases[i].button, 0);
        releases[i].at = 0;
    }
    while (at && *at) {
        char *action, one[1200];
        unsigned long when = strtoul(at, &action, 10);
        if (*action != ':' || when > now_tick) break;
        size_t n = strcspn(++action, ",");
        snprintf(one, sizeof one, "%.*s", (int)n, action);
        at = action + n + (action[n] == ',');
        script_action(one);
        fflush(stdout);
    }
}

/* ================================================ start ================================================ */

enum { ROM_SIZE = 0x400000, COPIER_HEADER = 512 };
static uint8_t rom[ROM_SIZE];
static bool from_assets;                               /* rom[] was made from a folder of asset files: it is not kept as the player's ROM */
static char trouble[1400];                             /* why there is no game yet, for the start screen */

/* The user's ROM and nothing else: the program is this very version, translated. Leaves the reason in `trouble` if it is another file. */
static bool take_rom(const char *path) {
    size_t size;
    const char *name = path;
    for (const char *p = path; *p; p++) if (*p == '/' || *p == '\\') name = p + 1;
    if (assets_is_folder(path)) {                      /* a folder of asset files in place of the ROM (docs/runtime.md): changed files are what it is for, so no sum */
        char list[1100]; snprintf(list, sizeof list, "%s/contents.txt", path);
        FILE *f = fopen(list, "rb");                   /* any other folder: the sentence that a file which is no ROM gets */
        if (!f) { snprintf(trouble, sizeof trouble, "%s cannot be read: it is a folder, and not one of asset files (it has no contents.txt).", path); return false; }
        fclose(f);
        from_assets = assets_load(path, rom);
        if (!from_assets) snprintf(trouble, sizeof trouble, "The asset files in %s cannot be used. %s", path, assets_error());
        return from_assets;
    }
    uint8_t *data = (uint8_t *)player_read(path, 64 << 20, &size), *p = data;
    if (!data) { snprintf(trouble, sizeof trouble, "%s cannot be read.", path); return false; }
    if (size == ROM_SIZE + COPIER_HEADER) { p += COPIER_HEADER; size = ROM_SIZE; }
    char sum[41];
    sha1_text(p, size, sum);
    bool ours = size == ROM_SIZE && !strcmp(sum, "d737e90d91dba8620fd5c2985eb6ff2cda7f23f9");
    if (ours) memcpy(rom, p, ROM_SIZE);
    else if (size >= 4 && (!memcmp(data, "PK\3\4", 4) || !memcmp(data, "7z\xBC\xAF", 4) || !memcmp(data, "Rar!", 4)))
        snprintf(trouble, sizeof trouble, "%s is a packed archive. Please unpack it first and give me the .sfc or .smc file inside.", name);
    else if (size != ROM_SIZE)
        snprintf(trouble, sizeof trouble, "%s is not the ROM: it has %zu bytes, the ROM has %d (or %d with a copier's header).", name, size, ROM_SIZE, ROM_SIZE + COPIER_HEADER);
    else if (memcmp(p + 0xFFC0, "DONKEY KONG COUNTRY 3", 21))
        snprintf(trouble, sizeof trouble, "%s has the right size but is another game.", name);
    else if (p[0xFFD9] != 1 || p[0xFFDB] != 0)
        snprintf(trouble, sizeof trouble, "%s is another edition of the game (%s, version 1.%d). I need the American one, version 1.0.", name, p[0xFFD9] == 1 ? "American" : p[0xFFD9] == 0 ? "Japanese" : "not American", p[0xFFDB]);
    else snprintf(trouble, sizeof trouble, "%s is the right game, but some bytes of it were changed. I need an unchanged copy (SHA-1 d737e90d...).", name);
    free(data);
    return ours;
}
static void get_the_game(const char *given) {
    char kept[1200];
    snprintf(kept, sizeof kept, "%s", player_path("dkc3.sfc"));
    if (given) { if (take_rom(given)) goto have_it; }
    else {
        if (file_exists(kept)) {
            if (take_rom(kept)) return;
            snprintf(trouble, sizeof trouble, "The copy of your ROM in %s is damaged. Please give me the ROM once more.", player_folder);
        }
        char before[sizeof trouble];
        strcpy(before, trouble);
        if (files_find_roms(program_folder, take_rom) || files_find_roms(player_folder, take_rom)) goto have_it;
        strcpy(trouble, before);                       /* some other game's ROM lying there is not the player's mistake */
    }
    for (;;) {
        char path[1024];
        if (test_log && *trouble) printf("%lu trouble: %s\n", now_tick, trouble);
        if (!menu_start_screen(path, sizeof path, trouble)) leave(0);
        *trouble = 0;
        if (take_rom(path)) break;
    }
have_it:
    if (from_assets) return;
    if (folder_ok && !player_write(kept, rom, sizeof rom)) say("The ROM could not be copied to %s: I will ask again next time", player_folder);
}

static void show_failure(const char *text) {
    if (test_log || getenv("DKC3_NO_DIALOG")) { printf("%lu failure: %s\n", now_tick, text); fflush(stdout); }
    else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, NAME, text, window);
}
static void show_fatal(const char *what) {
    char text[600];
    if (playing) { rewind_let_go(); battery_save(false); }
    snprintf(text, sizeof text, "The game got to a place this program cannot handle. Your saves and saved states are untouched. Please report this line:\n\n%s", what);
    show_failure(text);
}

static void set_icon(void) {                          /* a barrel, drawn here */
    enum { N = 64 };
    static uint32_t p[N * N];
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            double t = (y - 31.5) / 29, off = fabs(x - 31.5), wide = fabs(t) < 1 ? 24 * (0.8 + 0.2 * sqrt(1 - t * t)) : 0;
            bool hoop = (y >= 12 && y < 17) || (y >= 47 && y < 52), gap = fabs(fmod(off * 24 / (wide > 0 ? wide : 1) + 6, 12) - 6) < 0.8;
            uint32_t c = hoop ? 0xFF9FB0BF : gap ? 0xFF7A4A1E : 0xFFB5793A;
            p[y * N + x] = off > wide ? 0 : off > wide - 2 ? 0xFF4A2C10 : c;
        }
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(p, N, N, 32, N * 4, SDL_PIXELFORMAT_ARGB8888);
    if (s) { SDL_SetWindowIcon(window, s); SDL_FreeSurface(s); }
}
static bool open_window(void) {
    int w = settings.window_width, h = settings.window_height;
    SDL_Rect screen;
    if (SDL_GetDisplayUsableBounds(0, &screen)) screen = (SDL_Rect){ 0, 0, 1280, 720 };
    if (w < 256 || h < LINES || w > screen.w || h > screen.h) {
        int times = screen.h * 85 / 100 / LINES;
        for (times = times < 1 ? 1 : times; ; times--) { multiple_size(times, &w, &h); if (w <= screen.w || times == 1) break; }
    }
    window = SDL_CreateWindow(NAME, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                              SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (settings.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (!window) return false;
    SDL_SetWindowMinimumSize(window, 299, 224);
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    if (!renderer) return false;
    if (settings.vsync) SDL_RenderSetVSync(renderer, 1);
    set_icon();
    return true;
}

int main(int argc, char **argv) {
    extern void (*fatal_hook)(const char *msg);
    const char *given = NULL, *folder = getenv("DKC3_FOLDER");
    bool fullscreen = false;
    profile_init(&argc, argv, 0);                     /* players get the original's timing */
    test_log = getenv("DKC3_LOG"); testing_fast = getenv("DKC3_FAST"); test_trace = getenv("DKC3_TRACE");
    if (getenv("DKC3_RANDOM")) random_seed = (uint32_t)atoi(getenv("DKC3_RANDOM"));
    if (getenv("DKC3_LEVEL")) test_level = atoi(getenv("DKC3_LEVEL"));
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--folder") && i + 1 < argc) folder = argv[++i];
        else if (!strcmp(argv[i], "--fullscreen")) fullscreen = true;
        else if (argv[i][0] == '-') { fprintf(stderr, "usage: dkc3 [ROM] [--fullscreen] [--folder PATH]\n"); return 1; }
        else given = argv[i];
    }
    native_init();
    if (native_mode && sw[SW_CYCLE_TIMING]) { fprintf(stderr, "NATIVE needs --enhanced: readable C takes no console time\n"); return 1; }
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");       /* buttons by position, whatever is printed on them */
#ifdef SDL_HINT_WINDOWS_DPI_AWARENESS
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    fatal_hook = show_fatal;
    folder_ok = files_choose_folder(folder);

    settings_defaults();
    const char *ini = player_path("dkc3.ini");
    bool ini_ok = settings_load(ini);
    settings_changed = !file_exists(ini);
    if (fullscreen) settings.fullscreen = 1;
    if (!open_window()) { show_failure(SDL_GetError()); return 1; }
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
    if (!ini_ok) say("%s", settings_problem);
    else if (!folder_ok) say("Nothing can be saved, not writable: %s", player_folder);
    input_open_pads(program_folder, player_folder);
    next_picture = clock_now();
    get_the_game(given);
    settings_write();

    sound_open();
    if (settings.rewind) rewind_open(REWIND_BYTES);
    checkpoint_hook = checkpoint;
    video_on = 1;
    snes_init(rom, sizeof rom);
    timing_set_mode(sw[SW_CYCLE_TIMING]);
    uint32_t reset_pc = rom[0xFFFC] | rom[0xFFFD] << 8;
    state_power_on(reset_pc);
    battery_load();
    if (test_log) printf("%lu state: %s\n", now_tick, state_unlisted() ? state_unlisted() : "complete");
    if (!*window_message()) {
        if (input_any_pad()) say("Hold Select and Start for the menu, or press Esc");
        else say("Esc: menu    F1: help");
    }
    input_release_all();
    playing = true;
    next_picture = clock_now();
    game_top(reset_pc);
    leave(0);
}
