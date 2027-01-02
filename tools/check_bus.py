#!/usr/bin/env python3
"""The console's bus where the game never goes, or goes without effect: our own 65816 code, not the game's, run by the original's side (Mesen2) and by the PC program.

  tools/check_bus.py [--exe build/pc/dkc3_headless] [--only reads,dma,hdma,nmi]      last line: "check_bus: 4 of 4 parts pass"

  reads   registers and addresses where nothing answers, or only some bits: absolute, long, indexed, indirect, 8 and 16 bits wide (the last byte on the bus is read)
  dma     DMA whose far side is the console's own registers or an address where nothing answers, in both directions; DMA between WRAM and the WRAM port $2180
  hdma    HDMA whose table or data lie there
  latch   where in a line the beam is ($2137, $213C, $213D), 320 looks spread over the whole line: the dots behind 323 and 327 are longer than the others

How: the file menu is reached with the pads, then the code is written into low WRAM and the pointer of the frame's routine ($4A) is set to it, all behind one logic frame.
From there on none of the game's routines run, except the NMI's head ($80CA49) and the end of a frame that sets the next frame's routine ($80803C -> $80839D, waits at
$8083C0), where the tools compare. What the code has read it writes to $1800-$1FFF; low WRAM is compared after every frame, VRAM, CGRAM and the rest every 30, the beam always
(tools/pclockstep.py). Its logs and recordings lie in build/lockstep_bus, apart from the game's: they are no plays. Taken from ../dkc1 (2026-12-25), the part latch is new here."""
import argparse, os, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pclockstep, mesen

CODE, OUT = 0x1000, 0x1800
FRAMES = 95
HEAD = """
.p816
.smart -
.a16
.i16
.org $1000
        rep #$30
        ldx #$01FF
        txs
        lda #$0000
        tcd
        phk
        plb
        inc $17FE               ; the number of the frame: some addresses and lengths change with it
        sep #$20
.a8
        stz $420C               ; the menu's HDMA goes on otherwise: it writes into the lengths of our transfers and switches the picture on in the middle of them (see TRAPS)
"""
TAIL = """
.a16
        rep #$30
        lda #$1000
        jmp $803C               ; $80803C: A is the next frame's routine, then `wai`
"""


def reads():
    out, s = OUT, []

    def keep(line, wide=False):
        nonlocal out
        s.append(("        rep #$20\n        .a16\n" if wide else "") + "        " + line + "\n        sta $%04X\n" % out + ("        sep #$20\n        .a8\n" if wide else ""))
        out += 2 if wide else 1
    for a in (0x2000, 0x20FF, 0x2100, 0x2105, 0x210D, 0x2119, 0x2122, 0x2133, 0x2134, 0x2137, 0x213E, 0x2100, 0x2104, 0x213F, 0x2106, 0x2181, 0x2183, 0x2184, 0x21FF, 0x2200, 0x3000, 0x3FFF,
              0x4000, 0x40FF, 0x4015, 0x4100, 0x4200, 0x4207, 0x420B, 0x420D, 0x420E, 0x4211, 0x4212, 0x4213, 0x421C, 0x421F, 0x4220, 0x42FF, 0x4300, 0x430A, 0x430B, 0x430C, 0x430E, 0x430F,
              0x4371, 0x437D, 0x4380, 0x43FF, 0x4400, 0x5000, 0x5FFF, 0x6000, 0x7FFC, 0x7FFF):
        keep("lda $%04X" % a)
    for a in (0x4016, 0x4017):          # the bits of the pads are the recording's business: only the others
        s.append("        lda $%04X\n        and #$%02X\n        sta $%04X\n" % (a, 0xFC if a == 0x4016 else 0xE0, out)); out += 1
    for a in (0x2000, 0x21FF, 0x2133, 0x40FF, 0x41FF, 0x42FF, 0x430B, 0x430E, 0x4FFF, 0x5FFE, 0x7FFE): keep("lda $%04X" % a, True)
    for a in (0x802000, 0x007FFC, 0x3F4400, 0x9F6000, 0x0F2101): keep("lda f:$%06X" % a); keep("lda f:$%06X" % a, True)
    s.append("        ldx #$0001\n        ldy #$00FF\n        lda #$FC\n        sta $10\n        lda #$7F\n        sta $11\n        lda #$80\n        sta $12\n")
    for l in ("lda $7FFB,x", "lda $7F00,y", "lda ($10)", "lda [$10]", "lda ($10),y", "lda f:$807F01,x"): keep(l); keep(l, True)
    # the two halves of the video chip each keep the last byte read from them
    s.append("        lda $2137\n")
    for a in (0x213C, 0x213C, 0x213D, 0x213D, 0x2138, 0x213B, 0x213B, 0x2124, 0x2126): keep("lda $%04X" % a)
    s.append("        lda #$55\n        sta $4201\n"); keep("lda $4213"); s.append("        lda #$FF\n        sta $4201\n"); keep("lda $4213")
    return "".join(s), out


def channel(ch, mode, port, src, bank, n):
    r = 0x4300 + 16 * ch
    return "".join("        lda #$%02X\n        sta $%04X\n" % (v, r + i) for i, v in enumerate((mode, port, src & 255, src >> 8, bank, n & 255, n >> 8)))


def wram_port(a, bank=0):
    return "".join("        lda #$%02X\n        sta $%04X\n" % (v, 0x2181 + i) for i, v in enumerate((a & 255, a >> 8, bank)))


def go(ch): return "        lda #$%02X\n        sta $420B\n" % (1 << ch)


def dma():
    s, out = [], OUT
    # from registers, and from where nothing answers, through the WRAM port into WRAM
    for ch, src, n in ((0, 0x4300, 16), (1, 0x4200, 32), (2, 0x2100, 64), (3, 0x7FF0, 24), (4, 0x4308, 24), (5, 0x3FF0, 32), (6, 0x2134, 12), (7, 0x5FF8, 16)):
        s += [wram_port(out), channel(ch, 0x00, 0x80, src, 0x80, n), go(ch)]; out += n
    # the other way: the video chip's memory and its registers into registers of the console, which must not take them; then what these registers hold
    s += [channel(1, 0x00, 0x00, 0x1234, 0x56, 0x789A), "        lda #$80\n        sta $2115\n        ldx #$0100\n        stx $2116\n", channel(0, 0x80, 0x39, 0x4310, 0x80, 7), go(0)]
    for i in range(12): s.append("        lda $%04X\n        sta $%04X\n" % (0x4300 + i if i < 6 else 0x430A + i, out)); out += 1
    # video memory into WRAM, and from an address where nothing answers into video memory
    s += ["        ldx #$0100\n        stx $2116\n", channel(2, 0x81, 0x39, out, 0x7E, 16), go(2)]; out += 16
    s += ["        ldx #$7000\n        stx $2116\n", channel(3, 0x01, 0x18, 0x7FE0, 0x80, 16), go(3)]
    # WRAM and its own port: nothing gets there, and whether the port's place moves on shows in the byte after it
    s += [wram_port(out), channel(4, 0x00, 0x80, 0x1000, 0x7E, 8), go(4), "        lda #$A5\n        sta $2180\n"]; out += 16
    s += [wram_port(0x1000), channel(5, 0x80, 0x80, out, 0x7E, 8), go(5), "        lda $2180\n        sta $%04X\n" % (out + 15)]; out += 16
    s += [wram_port(0x1000), channel(6, 0x80, 0x80, out, 0x00, 8), go(6), "        lda $2180\n        sta $%04X\n" % (out + 15)]; out += 16
    # a byte sent to $420C, the switch of HDMA, which a DMA does not reach either: channel 7 stands ready, and if it began the colours and the beam would tell
    s += ["        lda #$%02X\n        sta $%04X\n" % (b, 0x1780 + i) for i, b in enumerate((0x80, 0x60, 0x1F, 0x1F, 0x7C, 0))]
    s += [channel(7, 0x02, 0x22, 0x1781, 0x7E, 0), wram_port(0x1780), channel(0, 0x80, 0x80, 0x420C, 0x00, 1), go(0)]
    return "".join(s), out


def hdma():
    s, tab = [], 0x1700
    # a table in WRAM with its data given by an address: registers, and places where nothing answers; two colours a line
    rows = [(0x20, 0x4300), (0x82, 0x7FF0), (0x10, 0x4210), (0x84, 0x2138), (0x10, 0x5000), (0x01, 0x3000)]
    t = b"".join(bytes([n, a & 255, a >> 8]) for n, a in rows) + b"\0"
    s += ["        lda #$%02X\n        sta $%04X\n" % (b, tab + i) for i, b in enumerate(t)]
    s += ["        stz $420C\n        stz $2121\n", channel(2, 0x42, 0x22, tab, 0x7E, 0), "        lda #$80\n        sta $4327\n        lda #$04\n        sta $420C\n"]
    return "".join(s), OUT


def latch():
    # 160 looks a frame, each a little later in its line than the one before; the frame's number shifts them all by a cycle or two
    return """        lda $17FE
        and #$07
        tax
:       dex
        bpl :-
        rep #$10
        ldy #$0000
@look:  lda $2137
        lda $213C
        sta $1800,y
        lda $213C
        and #$01
        sta $1900,y
        lda $213D
        sta $1A00,y
        lda $213D
        and #$01
        sta $1B00,y
        lda $213F
        tya
        and #$03
        tax
@wait:  dex
        bpl @wait
        iny
        cpy #$00A0
        bne @look
""", 0x1C00


PARTS = {"reads": reads, "dma": dma, "hdma": hdma, "latch": latch}


def assemble(text):
    tool = lambda n: next(p for p in (os.path.join(mesen.ROOT, "tools/bin", n), os.path.join(mesen.ROOT, "tools/bin/cc65", n), n) if os.path.exists(p) or p == n)
    with tempfile.TemporaryDirectory(dir=os.path.join(mesen.ROOT, "build")) as d:
        f = lambda n: os.path.join(d, n)
        open(f("t.s"), "w").write(HEAD + text + TAIL); open(f("t.cfg"), "w").write("MEMORY { M: start = $1000, size = $F000, file = %O; }\nSEGMENTS { CODE: load = M, type = rw; }\n")
        subprocess.run([tool("ca65"), f("t.s"), "-o", f("t.o")], check=True); subprocess.run([tool("ld65"), "-C", f("t.cfg"), f("t.o"), "-o", f("t.bin")], check=True)
        return open(f("t.bin"), "rb").read()


def scenario(part):
    text, end = PARTS[part]()
    code = assemble(text)
    if CODE + len(code) > 0x1700 or end > 0x2000: sys.exit("check_bus: %s is too long: code to $%04X, results to $%04X" % (part, CODE + len(code), end))
    code += b"\0" * (len(code) & 1)
    words = ["%04X=%04X" % (CODE + i, code[i] | code[i + 1] << 8) for i in range(0, len(code), 2)] + ["%04X=0000" % a for a in range(0x17F0, 0x2000, 2)]
    return {"STEPS": "until 4E=8E05&50=B2;wait 60;press start;until 4E=9586&50=80;wait 70;poke %s 004A=1000;wait %d; say %d bytes of our own code" % (" ".join(words), FRAMES, len(code))}


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("--exe", default=os.path.join(mesen.ROOT, "build/pc/dkc3_headless")); ap.add_argument("--only", default=",".join(PARTS))
    a = ap.parse_args()
    mesen.ensure_controller()
    pclockstep.LOGS = os.path.join(mesen.ROOT, "build/lockstep_bus")
    good, names = 0, a.only.split(",")
    for n in names:
        pclockstep.SCENARIOS["bus_" + n] = scenario(n)
        ok, msg = pclockstep.compare("bus_" + n, 1, 4000, "", os.path.abspath(a.exe))
        good += ok; print(msg, flush=True)
    print("check_bus: %d of %d parts pass" % (good, len(names)))
    sys.exit(good != len(names))


if __name__ == "__main__":
    main()
