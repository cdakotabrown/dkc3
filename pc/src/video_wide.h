/* The wide view (docs/wide.md): what lies left and right of the console's 256 pixels and above and below its 224 lines, drawn from the level's map, the list of its things and the
 * console's memory as it is. Nothing here writes to the console's memory, and nothing of the game asks for anything here: with the view on or off a play is the same, frame by frame.
 *
 *   wide_set_view(43, 0);                              pixels more on each side (0 to WIDE_MOST) and lines more above and below (0 to TALL_MOST); 0, 0 = off
 *   wide_logic_done();                                 in hook_logic_done(): what this logic frame leaves will be on the screen with the next picture
 *   const WidePicture *p = wide_picture();             in frontend_vblank(), instead of video_picture()
 *   wide_restart();                                    a saved state was loaded (or time was turned back): what was noted about the time before does not hold
 *
 * The view stops at the edges of the room the camera is in. The console's picture then does not stand in the middle. Where there is nothing to show (title, map, shops, rooms of
 * 256 x 224 pixels) the rest is black. */
#ifndef VIDEO_WIDE_H
#define VIDEO_WIDE_H
#include <stddef.h>
#include <stdint.h>
#include "video.h"

#ifndef WIDE_MOST_N             /* 192 since "Zoom out" (docs/wide.md): 640 pixels at most. "Fill the window" keeps to WIDE_FILL */
#define WIDE_MOST_N 192
#endif
#ifndef TALL_MOST_N
#define TALL_MOST_N 72
#endif
enum { WIDE_TV = 43, WIDE_SQUARE = 71, WIDE_FILL = 71, WIDE_MOST = WIDE_MOST_N, TALL_MOST = TALL_MOST_N, WIDE_ROW = 2 * (256 + 2 * WIDE_MOST), WIDE_LINES = VIDEO_H_LINES + 2 * TALL_MOST };

typedef struct {
    int w, h;                                   /* 256 + 2 * wide_x (twice as many if the console's picture is 512 wide), 224 + 2 * wide_y */
    int left, top;                              /* where the console's picture begins, in pixels of 256 and in lines; wide_x, wide_y = in the middle */
    uint32_t px[WIDE_LINES][WIDE_ROW];          /* 0xFFRRGGBB */
} WidePicture;

extern int wide_extra;                          /* not 0: the view is on. To be changed by wide_set_view() between two pictures */
extern int wide_x, wide_y;                      /* so many pixels more on each side, so many lines more above and below */
void wide_set_view(int extra_x, int extra_y);
void wide_resize(int extra_x, int extra_y);     /* the same in a level, a little larger or smaller, without forgetting what is known */
int wide_zoom_room(int *w, int *h);             /* the size of the room the camera is in; 0 = not known now */
double wide_back_c(int l, int line);
extern unsigned long wide_torn;                 /* for a test: lines of one piece of backdrop that were drawn back by different amounts */
extern int wide_as_index;                      /* for a test: wide_layer_alone() gives palette and number instead of colours */
extern int wide_whole;                          /* for a test: the console's own lines are drawn by the view's code (as with wide_shift 2 where a backdrop stands elsewhere) */
int wide_zoom_kind(void);                       /* for "Zoom out", from the game's memory as it is now: 0 not in a level with a map, 1 in one, 2 in one whose kind grows upward and downward */
void wide_corners(int y, int *l, int *r);       /* for a test: line y of the console's picture (also above and below it) is shown from x = *l to *r - 1 at most */
extern int wide_shift;                          /* for a test: as it was, the view goes on at the other side where a room ends (video_wide.c, place_one()) */
extern int wide_hold;                           /* for a test: so many of the console's upper and lower lines are drawn as if they lay beyond the picture, and compared (video_wide.c, hold_out()) */
void wide_set(int extra);                       /* only the sides */
void wide_logic_done(void);
void wide_restart(void);
const WidePicture *wide_picture(void);          /* valid until the next frame begins */
int wide_write_ppm(const char *path);

/* A picture of a time that will not have been (less button delay): what is noted here is kept aside before and put back after, as the machine is */
void wide_keep(void);
void wide_put_back(void);

/* for video_beam.c */
void wide_frame_begins(void);                   /* line 0: from now on the memory of the last logic frame that vblank has seen */
void wide_line(int line);                       /* line 1-224 of the console's picture is drawn; the registers are the ones it was drawn with */
int wide_is_fixed(int sprite);                  /* number in OAM: 0, or 1 + the number if it is a counter or something else with a place on the screen that stands elsewhere in the view */
int wide_fixed_lands(int line);                 /* such a sprite is drawn in this line of the view, inside the console's picture or beside it */
void wide_fixed_pixels(int line, uint8_t *color, uint8_t *prio, uint8_t *which);      /* 256 each: adds them to a line of sprites (palette << 4 | colour; priority) where they stand in the view; which: 1 + number */
void wide_under_fixed(int line, const uint8_t *there, const uint8_t *here, const uint32_t *with);      /* 256 each: where the console has such sprites, where the view has them, and the line as it is with them there */

/* for the tests (tools/check_wide.py, main.c) */
typedef struct {
    unsigned long shown, frames, wide, shifted, narrow, slides;     /* logic frames shown; those in levels; with sides; view not in the middle; room narrower than the view; view on its way */
    unsigned long hold_lines, hold_pixels, hold_differ, hold_bad, hold_not, hold_apart;     /* the test wide_hold: lines drawn both ways, their pixels, pixels and lines that differ, lines the view would not draw */
    unsigned long tall, low, held;                                  /* with lines above or below; room less high than the view; an effect of the level keeps the view from growing up or down */
    unsigned long oam_known, oam_unknown;                           /* frames whose sprites could be told apart, or not */
    unsigned long alive, standins, ghosts, bananas;         /* drawn beside the picture, counted in each frame */
    unsigned long cone_lines, cone_other;       /* lines with the lantern's light; of them where its edge is not the one in the console's registers */
} WideCounts;
extern WideCounts wide_counts;
extern int wide_fault;                          /* a fault planted by a test, 0 = none */
extern int wide_mark_all;                       /* for a test: every sprite with a place on the screen is taken out and put back, also where it stays */
#endif
