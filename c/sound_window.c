/* $B29BCA-$B29CEC (others call $B284D3): a round window. For each line of the screen the table at $7EA45A holds the window's left and right edge (HDMA
 * sends it); this draws a circle of radius A around the point 128, 128 into it: the midpoint algorithm, eight points at a time. docs/sound.md */
#include "game.h"
#include "screens.h"

enum { EDGES = 0x7EA45A, CENTRE = 0x80, LAST_LINE = 0x1E0 /* as a place in the table: line 240 */ };

/* place in the table of a line; lines outside the screen all land on the first or the last one */
static u16 place_of(u16 line)
{
    u16 place = line * 2;
    if (place & 0x8000) return 0;
    return place >= LAST_LINE ? LAST_LINE : place;
}
static void set_edges(u16 line, u16 half_width)
{
    u16 place = place_of(line);
    u16 right = half_width + CENTRE, left = CENTRE - half_width;
    W8(EDGES + 1 + place) = right >= 0x100 ? 0xFF : right;
    W8(EDGES + place) = left & 0x8000 ? 0 : left;
}
static void set_eight_points(u16 x, u16 y)
{
    set_edges(y + CENTRE, x);
    set_edges(CENTRE - y, x);
    set_edges(x + CENTRE, y);
    set_edges(CENTRE - x, y);
}
/* the lines just above and below the circle are closed (left edge 255, right 0), two each */
static void close_outside(u16 radius)
{
    u16 place = place_of(radius + CENTRE + 1);
    W16(EDGES + place) = 0x00FF;
    W16(EDGES + 2 + place) = 0x00FF;
    place = place_of(CENTRE - 1 - radius);
    W16(EDGES + place) = 0x00FF;
    W16(EDGES - 2 + place) = 0x00FF;            /* for the first line this is the word in front of the table, as in the original */
}
void window_circle(u16 radius)
{
    u16 x = 0, y = radius;
    s16 error = 1 - radius;
    W16(0x1C) = radius;
    close_outside(radius);
    set_eight_points(x, y);
    do {
        if (error < 0) error += 2 * x + 3;
        else { error += 2 * (x - y) + 5; y--; }
        x++;
        set_eight_points(x, y);
    } while (x <= y);
    W16(0x1A) = x; W16(0x1C) = y; W16(0x1E) = error;            /* scratch */
}
/* radius 0 draws nothing; the original tests the flag its caller left */
NATIVE(0xB29BCE, window_circle, RTS, 0) { if (!cpu.z) window_circle(cpu.a); }
NATIVE(0xB29BCA, window_circle_far, RTL, 0) { if (!cpu.z) window_circle(cpu.a); }
