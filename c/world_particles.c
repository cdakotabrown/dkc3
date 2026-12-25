/* Bubbles and what else rises in the water of a level: 8 at a time. $BBB426-$BBB7A6. docs/world.md
 * Eight arrays of 8 words at $7E9882; positions in 1/4 pixel. */
#include "world.h"
#include "kernel.h"

enum { SLOTS = 8, DRIFTS = 0xBBB506 /* pairs: pixels/4 per frame (signed), number of frames; ends with a pair whose number is 0 */,
       KINDS_OF_PARTICLES = 0xBBB649 /* 8 bytes each: highest place, how far below the water it ends, tile, speed; rows of 8, one row is picked by chance */ };
#define TILE(i)          W16(0x9882 + (i) * 2)  /* and attributes; 0 = free */
#define X4(i)            W16(0x9892 + (i) * 2)
#define Y4(i)            W16(0x98A2 + (i) * 2)
#define DRIFT(i)         W16(0x98B2 + (i) * 2)  /* low byte frames left, high byte which pair; bit 15: a push from outside, the low byte is what is left of it (signed) */
#define DRIFT_STEP(i)    W8(0x98B3 + (i) * 2)
#define RISE(i)          W16(0x98C2 + (i) * 2)
#define DEPTH(i)         W16(0x98D2 + (i) * 2)
#define WaterMotion      W16(0x0505)
#define WaterLevel       W16(0x050F)

static u16 sign_extended(u16 v) { return v & 0x80 ? v | 0xFF00 : v & 0xFF; }

/* $BBB440 */
static void move_particle(int i)
{
    if (TILE(i) == 0) return;
    Y4(i) -= RISE(i);
    u16 y = Y4(i) >> 2, line = y - CameraY + 0x10;
    if ((u16)(y - DEPTH(i)) < WaterLevel || line >= 0x0100) { TILE(i) = 0; return; }
    X4(i) += W16(0x0509);                                   /* the water flows */
    u16 x = X4(i) >> 2, column = x - CameraX;
    if (x < CameraX ? column < 0xFFE0 : column >= 0x0120) { TILE(i) = 0; return; }

    u16 drift = DRIFT(i);
    if (drift & 0x8000) {
        u16 push = sign_extended(drift);
        if (push != 0) {
            X4(i) += push;
            DRIFT(i) = push & 0x8000 ? drift + 1 : drift - 1;
            return;
        }
        drift = DRIFT(i) = 0;
    }
    if (drift == 0) { if ((line & 7) == 0) DRIFT(i) = 0x0100; return; }
    u8 frames = drift - 1, step = drift >> 8;
    if (frames & 0x80) {
        step += 2;
        frames = rom8(DRIFTS + 1 + step);
        if (frames == 0) step = 0;                          /* from the beginning, one frame in place */
        DRIFT_STEP(i) = step;
    }
    W8(0x98B2 + i * 2) = frames;
    X4(i) += sign_extended(rom8(DRIFTS + step));
}

/* $BBB59C-$BBB647: the first slot to look at: the less water is to be seen, the fewer particles. -1: none now */
static int first_slot(void)
{
    static const u8 rows[5] = { 0x00, 0x40, 0x80, 0xC0, 0x00 };
    ASSUME(WaterMotion < 5);                                /* as many as the table at $BBB592 has */
    if ((FrameCount & 3) != 0) return -1;
    u16 dry = WaterLevel - CameraY;                         /* lines of the picture above the water */
    int slot = 0;
    if (WaterLevel >= CameraY) {
        if (dry >= 0x0100) return -1;
        if (WaterMotion == 2 || WaterMotion == 3) slot = (dry >> 5) + 1;
        else if (dry > 0x80) slot = ((dry - 0x81) >> 4) + 1;
    }
    W16(0x42) = rows[WaterMotion];
    return slot;
}

/* $BBB51E */
static void add_particle(void)
{
    int i = first_slot();
    if (i < 0) return;
    while (TILE(i) != 0) if (++i >= SLOTS - 1) return;     /* the last one is never used, unless the search begins there */
    u16 chance = next_random(), x = Tmp1A = chance & 0x01FF;
    X4(i) = ((x * 3 >> 2) - 0x20 + CameraX) << 2;
    u32 kind = KINDS_OF_PARTICLES + (chance >> 8 & 0x38) + W16(0x42);
    u16 bottom = CameraY + 0xE8, highest = rom16(kind), y = bottom;
    if (bottom >= highest) {
        Tmp1A = bottom;
        if (highest >= CameraY) y = highest;
    }
    Y4(i) = y << 2;
    DEPTH(i) = rom16(kind + 2);
    TILE(i) = W16(0x18AB) + rom16(kind + 4);
    RISE(i) = rom16(kind + 6);
    DRIFT(i) = 0;
}

/* $BBB42D */
static void move_particles(void)
{
    cpu.db = 0xBB;
    add_particle();
    for (int i = 0; i < SLOTS; i++) move_particle(i);
}
NATIVE(0xBBB42D, move_particles, RTS, 0) { move_particles(); }

/* $BBB75A */
static void draw_particles(void)
{
    cpu.db = 0xBB;
    u16 y = OamPos;
    for (int i = 0; i < SLOTS && y < OAM_BUFFER_END; i++) {
        if (TILE(i) == 0) continue;
        u16 x = (X4(i) >> 2) - CameraX;
        W16(y + 1) = (Y4(i) >> 2) - CameraY;
        W16(y + 2) = TILE(i);
        W8(y) = x;
        if (x >> 8) mark_left_of_screen(y);
        y += 4;
    }
    OamPos = y;
}
NATIVE(0xBBB75A, draw_particles, RTS, 0) { draw_particles(); }

void run_particles(void) { move_particles(); draw_particles(); }
NATIVE(0xBBB426, run_particles, RTL, 0) { run_particles(); }
