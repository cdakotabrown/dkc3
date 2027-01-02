/* The SNES hardware the recompiled game talks to (pc/src/bus.c): memory map (HiROM 4 MiB, 2 KiB SRAM), PPU ports, DMA, maths registers,
 * WRAM port, joypads. After snes-libble (same author). */
#ifndef SNES_H
#define SNES_H
#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint8_t wram[0x20000];
    uint8_t vram[0x10000];
    uint8_t cgram[0x200];
    uint8_t oam[0x220];
    uint8_t sram[0x800];
    const uint8_t *rom;
    size_t rom_size;

    /* PPU ports */
    uint8_t ppureg[0x40];          /* last value written to $2100-$213F */
    uint16_t vram_addr;            /* word address */
    uint8_t vmain;
    uint16_t oam_addr;             /* byte address */
    uint8_t oam_latch;
    uint16_t oam_reload;           /* OAMADD as written: the address goes back there at vblank */
    uint16_t vram_latch;           /* $2139/$213A read ahead */
    int16_t m7[6];                 /* M7A-M7D, M7X, M7Y */
    int16_t m7hofs, m7vofs;        /* $210D/$210E as mode 7 sees them (13 bits, signed) */
    uint8_t m7_latch;
    uint16_t hv_h, hv_v; uint8_t hv_latched, hv_hi_h, hv_hi_v;    /* $2137, $213C/$213D */
    uint16_t cg_addr;              /* byte address */
    uint8_t cg_latch;
    uint32_t wram_port;            /* $2181-$2183 */
    uint16_t hofs[4], vofs[4];     /* BG scroll (write-twice registers) */
    uint8_t scroll_prev, hofs_prev;
    uint8_t fixed_r, fixed_g, fixed_b;   /* COLDATA */

    /* HDMA state per channel (pc/src/ppu.c) */
    uint8_t hdma_done[8], hdma_do[8];   /* the rest is in the registers: $43x8/9 table address, $43xA line counter, $43x5/6 indirect address */

    /* CPU-side registers */
    uint8_t nmitimen, hdmaen, memsel;
    uint8_t wrmpya, wrdivb;
    uint16_t wrdiv, rddiv, rdmpy;
    uint8_t dmareg[8][16];
    uint16_t joy[2];               /* auto-read joypad values ($4218/$421A) */
    /* What a read gets where nothing answers (docs/runtime.md, "The bus"): the byte that was last on the bus, as Mesen2 keeps it. */
    uint8_t open_bus;              /* set by each read of the CPU (code, too) except those of $4000-$4FFF, and by each byte a DMA or HDMA reads or writes; not by the CPU's writes */
    uint8_t ppu1_bus, ppu2_bus;    /* the picture chips' own last bytes: $2134-$2136, $2138-$213A, $213E / $213B-$213D, $213F */
    uint8_t next_op;               /* the opcode behind the instruction that writes: on the bus when a transfer started by that write begins. C that starts a DMA whose source
                                    * may be a place where nothing answers sets it first: snes.next_op = code_byte(<address of the instruction behind the write to $420B>) */
    uint8_t wrio;                  /* $4201 as written; read back at $4213 */

    /* video timing (pc/src/timing.c) */
    int line;                      /* scanline 0-261; 225-261 is vblank */
    uint64_t line_start;           /* mclk at the start of the current line */
    uint64_t autojoy_start, autojoy_end;   /* the automatic joypad read is busy between these clocks */
    uint8_t nmi_flag;              /* RDNMI bit 7 */
    uint8_t irq_flag;              /* TIMEUP bit 7 */
    uint16_t htime, vtime;         /* $4207-$420A */
    unsigned long frame;

} Snes;

extern Snes snes;

void snes_init(const uint8_t *rom, size_t size);
void snes_interrupt(uint32_t pc, uint16_t vector);   /* enter a handler: pushes K, pc, P; g_pc = the handler */
void game_run(uint32_t pc);
void bbus_write(uint8_t reg, uint8_t v);
uint8_t bus_read(uint32_t addr);   /* untimed (DMA, HDMA, tools) */
void bus_write(uint32_t addr, uint8_t v);
uint8_t dma_bus_read(uint32_t ea);          /* a transfer's side of the A bus: not everything the CPU reaches */
void dma_bus_write(uint32_t ea, uint8_t v);
static inline uint8_t code_byte(uint32_t a) { return bus_read(a); }
uint8_t dma_bbus_read(uint8_t reg);         /* a transfer's side of the B bus */
void dma_bbus_write(uint8_t reg, uint8_t v);
int dma_wram_port(uint32_t ea, uint8_t reg);   /* a transfer between the work RAM and its own port $2180: nothing is read; into the RAM $FF is written, into the port nothing */
uint8_t fetch_at(uint32_t a);               /* a code byte, wherever it lies, put on the bus as a read of the CPU puts it there: not from $4000-$4FFF */
unsigned code_speed_at(uint32_t pc);        /* master clocks of a fetch at pc, wherever that is (the interpreter; an interrupt's wasted fetch) */
/* The fetches of an instruction: n bytes, w holds them (the first one lowest). Each is on the bus after its cycle. */
#define FETCHB(n, w) do { unsigned sp_ = code_speed(); uint32_t w_ = (w); for (int f_ = 0; f_ < (n); f_++) { tick(sp_); snes.open_bus = (uint8_t)w_; w_ >>= 8; } } while (0)
#define NEXT_OP(b) (snes.next_op = (b))
/* The second cycle of an instruction without operand (inx, asl a, clc, tax, ...): 6 clocks in which nothing is read, unless an interrupt will be taken behind the
 * instruction: then the CPU reads the next opcode in it, at the speed of that memory (Mesen2: IdleOrRead). With fast ROM that is 6 clocks, too; it shows only while
 * the ROM is slow ($420D) or the code is in RAM. b: that byte, looked at only when it is read. */
extern uint8_t cycle_locked;                /* timing.c: a transfer ran in the cycle before (kept current only while the IRQ line is on) */
#define IOR_DO(speed, read) do { if (nmi_count == 1 || nmi_ready || (irq_line && !cpu.i && !cycle_locked)) { tick(speed); read; } else tick(6); } while (0)
#define IOR(b) IOR_DO(code_speed(), snes.open_bus = (b))
/* brk and cop as the CPU does them: K, the address behind the two bytes and P are pushed, then on through the vector (bus.c) */
void op_soft_interrupt(const char *name, uint32_t pc, uint16_t next);
#define OP_SOFT_INTERRUPT 1
/* front: what this runtime keeps outside snes and cpu and the sisters' does not: early.c (less button delay) copies it with the machine and puts it back */
extern uint8_t interrupt_entered; extern uint16_t interrupt_handler; extern uint64_t interrupt_at, product_read;       /* timing.c, bus.c */
extern int joy_side;
#define RUNTIME_EARLY_PARTS ONE(cycle_locked), ONE(interrupt_entered), ONE(interrupt_handler), ONE(interrupt_at), ONE(product_read), ONE(joy_side),
extern uint8_t snes_pad2;             /* a pad is in port 2: set by the front end; 0 = none, as in the comparisons with Mesen2 */
extern void (*joy_read_hook)(void);   /* called when the game reads JOY1L (replay mode) */

/* pc/src/apu_glue.c: the SPC700 + DSP (LakeSnes), caught up to mclk on every port access */
void apu_glue_init(void);
uint8_t apu_port_read(int port);
uint8_t apu_port_peek(int port);
void apu_port_write(int port, uint8_t v);
int apu_take_samples(int16_t *out, int max_frames);   /* new 32 kHz stereo frames since the last call */

/* pc/src/timing.c */
void timing_set_mode(int cycle_timing);
void timing_irq_ack(void);         /* $4211 read, or the IRQ switched off */
extern void (*frame_start_hook)(void);

/* frontends implement these (pc/src/sdl_main.c, pc/src/main.c) */
void frontend_vblank(void);        /* line 225: the frame is complete (present, pace, poll input) */
void frontend_joypad(void);        /* auto-joypad read: set snes.joy[] */
extern uint32_t *ppu_fb;           /* 256x224 XRGB framebuffer to draw into, or NULL to skip drawing */
uint8_t bbus_read(uint8_t reg);

/* pc/src/ppu.c: HDMA and drawing, driven line by line by the scheduler */
void ppu_frame_start(void);        /* line 0: ppu_frame_begin + ppu_hdma_init */
void ppu_frame_begin(void);        /* line 0: the PPU's per-frame resets */
void ppu_hdma_init(void);          /* HDMA set-up for the frame */
extern unsigned hdma_cpu_speed;    /* speed of the CPU cycle HDMA interrupts (its end sync) */
unsigned ppu_line(int line);       /* lines 1-224: run HDMA, draw the line; returns HDMA bytes moved */
unsigned ppu_hdma(void);           /* one line of HDMA (for the next line) */
void ppu_draw(int line);           /* draw line 1-224 */
unsigned ppu_take_hdma_cost(void); /* master clocks HDMA has taken since the last call */        /* generated: run recompiled code from pc until the NMI sentinel */

/* called by the generated code at the instruction before every wai, where the game waits for the next frame */
void hook_logic_done(uint32_t pc); /* the frame's logic is finished */

#endif
