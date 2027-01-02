/* The picture the program draws (pc/src/ppu.c, pc/src/video_beam.c). For the frontends:
 *
 *   video_on = 1;                                      draw at all (off: the game runs without pictures)
 *   const VideoPicture *p = video_picture();           in frontend_vblank(): the finished picture
 *
 * A picture has 224 rows of p->w pixels, w = 256, or 512 if any of its lines was hi-res (mode 5, or $2133 bit 3); then every row has 512, the
 * others doubled. A row starts every VIDEO_PITCH pixels, whatever w is. Pixels are 0xFFRRGGBB. A 512-wide picture has the same shape on the
 * screen as a 256-wide one: its pixels are half as wide. */
#ifndef VIDEO_H
#define VIDEO_H
#include <stddef.h>
#include <stdint.h>

#define VIDEO_H_LINES 224
#define VIDEO_PITCH 512

typedef struct {
    int w;                                  /* 256 or 512 */
    uint8_t hires[VIDEO_H_LINES];           /* which rows really were hi-res */
    uint32_t px[VIDEO_H_LINES][VIDEO_PITCH];
} VideoPicture;

extern int video_on;
const VideoPicture *video_picture(void);    /* valid until the next frame begins */
extern int video_all_sprites;           /* nonzero: also those that the console drops, more than 32 sprites or 34 tiles on a line. Nothing the game can read depends on it */
extern int video_dropped;               /* the last picture: 1 = the console drops sprites or tiles of them; 2 = one that is not empty was drawn all the same */
int video_write_ppm(const char *path);      /* that picture as a P6 file of w x 224; 0 = could not be written */

/* What is drawn follows the beam, so a state taken in the middle of a picture (parity mode only) has a line half done. These bytes may be
 * kept with a state; without them, the first picture after a load has old lines at the top. */
extern void *const video_state;
extern const size_t video_state_size;

/* pc/src/bus.c calls this before each write to $2100-$213F: the picture is drawn up to where the beam is, with the registers as they were */
void ppu_before_write(uint8_t reg, uint8_t v);

/* pc/src/video_stats.c, for docs/video.md: VIDEO_STATS=<file> writes down what the game asks of the picture chip */
extern int video_stats_on;
void video_stats_line(int line);
void video_stats_write(int line, int dot, uint8_t reg, uint8_t v, int by_hdma);
void video_stats_sprites(int found, int over, int tiles_cut);
#endif
