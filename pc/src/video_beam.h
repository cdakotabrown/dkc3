/* Between pc/src/ppu.c and pc/src/video_beam.c only. */
#ifndef VIDEO_BEAM_H
#define VIDEO_BEAM_H
#include <stdint.h>
void beam_line(int line);               /* the beam enters line 0-224: the line before is finished, this one begins */
void beam_catch_up(uint64_t clock);     /* everything the chip has done until then */
void beam_finish(void);                 /* the present line to its end */
int beam_dot(uint64_t clock);           /* 0-340 within the present line; 340 as well when the line is over */
void beam_mosaic_write(uint8_t v);      /* before $2106 changes */
#endif
