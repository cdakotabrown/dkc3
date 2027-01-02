/* What is not in this game yet (game_port.h: GAME_WIDE is 0). The shared files call these; each does nothing, so that no half of a
 * feature runs. When a feature is built for this game, its part here goes and its real file comes (video_wide*.c). */
#include <stddef.h>
#include "game_port.h"
#include "video_wide.h"

/* ---- the wide view: off, always ---- */
int wide_extra, wide_x, wide_y, wide_fault, wide_shift, wide_whole;
WideCounts wide_counts;
void wide_set(int extra) { (void)extra; }
void wide_set_view(int extra_x, int extra_y) { (void)extra_x; (void)extra_y; }
void wide_resize(int extra_x, int extra_y) { (void)extra_x; (void)extra_y; }
int wide_zoom_room(int *w, int *h) { (void)w; (void)h; return 0; }
int wide_zoom_kind(void) { return 0; }
void wide_logic_done(void) {}
void wide_restart(void) {}
const WidePicture *wide_picture(void) { return NULL; }
int wide_write_ppm(const char *path) { (void)path; return 0; }
void wide_keep(void) {}
void wide_put_back(void) {}
void wide_frame_begins(void) {}
void wide_line(int line) { (void)line; }
int wide_is_fixed(int sprite) { (void)sprite; return 0; }
int wide_fixed_lands(int line) { (void)line; return 0; }
void wide_fixed_pixels(int line, uint8_t *color, uint8_t *prio, uint8_t *which) { (void)line; (void)color; (void)prio; (void)which; }
void wide_under_fixed(int line, const uint8_t *there, const uint8_t *here, const uint32_t *with) { (void)line; (void)there; (void)here; (void)with; }
