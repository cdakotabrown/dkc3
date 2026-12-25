#!/usr/bin/env python3
"""Static recompiler: 65816 game code -> C, for the PC program (pc/). After tools/recomp.py of snes-libble (same author, not published).

  tools/recomp.py      (reads build/disasm.json from `make disasm` and the user's ROM) -> build/pc/gen/

One emitter, two products:
  game_NN.c   every decoded instruction as one labelled C statement calling the helpers in pc/src/cpu.h. Static branches are gotos; anything
              computed (rts, jump tables, rti) returns to game_run() with g_pc set, which finds the chunk again.
  interp.c    the same statements as a switch over the opcode, with the operand fetched at run time: an interpreter. game_run() uses it for
              every address that was never decoded (it notes them: tools/recomp_missed) and for code in RAM, so the program does not stop there.
Because an NMI pushes the real return address, the C stack holds nothing of the game between two instructions: a saved state is registers and memory.

Widths follow the live M/X flags. An instruction with an immediate operand has its width fixed by its encoding; if it is reached with the other
width, that one instruction is interpreted.
The output holds the game's instructions (like src/bank*.s) and stays in build/. ROM data is read at run time from the user's ROM."""
import glob, json, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from disasm import OPS, MODE_LEN, cpu_addr, rom_off, ROM_PATH

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT, os.environ.get("RECOMP_OUT", "build/pc/gen"))      # RECOMP_OUT: a trial beside the shared one
NFILES = 24           # game_00.c ..: the Makefile lists them
CHUNK = 300           # instructions per C function, roughly
TERMINAL = {"jmp", "jml", "rts", "rtl", "rti", "bra", "brl", "jsr", "jsl", "brk", "cop", "stp", "wai"}

# places where something of the program hooks in: the statement runs as the instruction starts
HOOKS = {0x8083A1: "hook_mode_change();", 0x8083C9: "hook_mode_change();"}          # $4E/$50 (what the next frame runs) was just set: tools/lua/random_input.lua LEVEL

EA = {
    "dp": "EA_DP", "dpx": "EA_DPX", "dpy": "EA_DPY", "dpi": "EA_DPI", "dpix": "EA_DPIX", "dpiy": "EA_DPIY",
    "dpil": "EA_DPIL", "dpily": "EA_DPILY", "sr": "EA_SR", "sriy": "EA_SRIY", "abs": "EA_ABS",
    "absx": "EA_ABSX", "absy": "EA_ABSY", "long": "EA_LONG", "longx": "EA_LONGX",
}
COND = {"bpl": "!cpu.n", "bmi": "cpu.n", "bvc": "!cpu.v", "bvs": "cpu.v", "bcc": "!cpu.c", "bcs": "cpu.c",
        "bne": "!cpu.z", "beq": "cpu.z", "bra": "1", "brl": "1"}
ALU = {"adc", "sbc", "and", "ora", "eor", "cmp", "cpx", "cpy"}
RMW = {"asl", "lsr", "rol", "ror", "inc", "dec"}
SIMPLE = {
    "clc": "cpu.c = 0;", "sec": "cpu.c = 1;", "cli": "cpu.i = 0;", "sei": "cpu.i = 1;", "cld": "cpu.dec = 0;",
    "sed": "cpu.dec = 1;", "clv": "cpu.v = 0;", "xce": "op_xce();", "nop": "", "wdm": "",
    "inx": "op_inx();", "iny": "op_iny();", "dex": "op_dex();", "dey": "op_dey();",
    "tax": "op_tax();", "tay": "op_tay();", "txa": "op_txa();", "tya": "op_tya();", "txy": "op_txy();",
    "tyx": "op_tyx();", "tsx": "op_tsx();", "txs": "op_txs();", "tcs": "op_tcs();", "tsc": "op_tsc();",
    "tcd": "op_tcd();", "tdc": "op_tdc();", "xba": "op_xba();",
    "pha": "op_pha();", "phx": "op_phx();", "phy": "op_phy();", "pla": "op_pla();", "plx": "op_plx();",
    "ply": "op_ply();", "php": "push8(get_p());", "plp": "op_plp();", "phb": "push8(cpu.db);",
    "plb": "op_plb();", "phd": "push16(cpu.d);", "pld": "op_pld();", "phk": "push8(cpu.k);",
}
# Internal cycles per instruction, 6 master clocks each. Memory accesses are charged by rd8/wr8, opcode and operand fetches by FETCH().
IO_IMPLIED = {
    "clc": 1, "sec": 1, "cli": 1, "sei": 1, "cld": 1, "sed": 1, "clv": 1, "nop": 1, "xce": 1, "wdm": 0,
    "inx": 1, "iny": 1, "dex": 1, "dey": 1, "tax": 1, "tay": 1, "txa": 1, "tya": 1, "txy": 1, "tyx": 1,
    "tsx": 1, "txs": 1, "tcs": 1, "tsc": 1, "tcd": 1, "tdc": 1, "xba": 2,
    "pha": 1, "phx": 1, "phy": 1, "php": 1, "phb": 1, "phd": 1, "phk": 1,
    "pla": 2, "plx": 2, "ply": 2, "plp": 2, "plb": 2, "pld": 2,
    "rep": 1, "sep": 1, "jsr": 1, "jsl": 0, "rts": 2, "rtl": 2, "rti": 2, "brl": 1, "per": 1, "pea": 0,
}
# jsl, rts, jsr (abs,x) and the read-modify-writes place some cycles in the middle, in Mesen2's order: rts pulls, then idles once more; jsl
# pushes K and idles before it fetches the bank byte; jsr (abs,x) pushes before it fetches its high operand byte.
WRITES = {"sta", "stx", "sty", "stz"}


# instructions whose first internal cycle reads the next opcode when an interrupt is about to be taken (pc/src/snes.h, IOR)
IDLE_OR_READ = {"clc", "sec", "cli", "sei", "cld", "sed", "clv", "xce", "nop", "inx", "iny", "dex", "dey", "tax", "tay", "txa", "tya", "txy", "tyx",
                "tsx", "txs", "tcs", "tsc", "tcd", "tdc", "xba"}


def io_cost(name, mode, V, IOR="IO(1);"):
    """C statements charging the internal cycles of one instruction (branches charge when taken). IOR: the statement for a cycle that may read the next opcode."""
    if name in IDLE_OR_READ and mode == "imp":
        return IOR + (" IO(%d);" % (IO_IMPLIED[name] - 1) if IO_IMPLIED[name] > 1 else "")
    if name == "jmp" and mode == "absix":
        return "IO(1);"
    if name in IO_IMPLIED and mode in ("imp", "imm8", "abs", "long", "rel16", "absix", "sig") and name != "pea":
        n = IO_IMPLIED[name]
        return "IO(%d);" % n if n else ""
    if mode == "acc":
        return IOR
    parts = []
    if mode in ("dp", "dpx", "dpy", "dpi", "dpix", "dpiy", "dpil", "dpily") or name == "pei":
        parts.append("DLPEN();")
    if mode in ("dpx", "dpy", "dpix", "sr", "sriy"):    # (sr),y: the second idle comes after the pointer (ea_sriy)
        parts.append("IO(1);")
    if mode in ("absx", "absy"):                        # (dp),y takes its index cycle after the pointer (ea_dpiy)
        parts.append("IO(1);" if name in WRITES or name in RMW else "XPEN(%s, %s);" % (V, "cpu.x" if mode == "absx" else "cpu.y"))
    return " ".join(parts)


# The generated code also compiles with a pc/src from before 2026-12-25 (the areas build with the published one): there fetches leave no byte on the bus
# and brk and cop stop the program.
COMPAT = ["#ifndef FETCHB", "#define FETCHB(n, w) FETCH(n)", "#define NEXT_OP(b) ((void)0)", "#endif", "#ifndef IOR", "#define IOR(b) IO(1)", "#define IOR_DO(speed, read) IO(1)", "#endif",
          "#ifndef OP_SOFT_INTERRUPT", '#define op_soft_interrupt(name, pc, next) cpu_fail(name " executed", pc)', "#endif", ""]


def body(name, mode, V, PC, NEXT, BANK, goto, rel, FB=lambda b: "FETCHB(1, %s);" % b, NEXTOP=None):
    """The C statements of one instruction after its first fetches. V: the operand, PC: its address, NEXT: the low 16 bits after it, BANK: K << 16
    (all C expressions). goto(target expression, new K or None) -> statement that jumps; rel(name) -> the target of a relative branch.
    FB: the statement for one more fetch, of the byte given. NEXTOP: the opcode behind this instruction (a C expression), named before a write:
    a DMA that the write starts begins with that byte on the bus (pc/src/snes.h, next_op)."""
    s = []
    if NEXTOP and (name in WRITES or name in ("tsb", "trb") or (name in RMW and mode != "acc")):
        s.append("NEXT_OP(%s);" % NEXTOP)
    if mode == "dpiy":
        ea = "ea_dpiy(%s, %d)" % (V, 1 if name in WRITES else 0)
    elif mode == "sriy":
        ea = "ea_sriy(%s)" % V
    elif mode in EA:
        ea = "%s(%s)" % (EA[mode], V)
    imm = mode in ("immM", "immX")
    if name in ("lda", "ldx", "ldy"):
        s.append("%s_v(%s);" % (name, V if imm else "%s(%s)" % ("rdm" if name == "lda" else "rdx", ea)))
    elif name in WRITES:
        reg = {"sta": "cpu.a", "stx": "cpu.x", "sty": "cpu.y", "stz": "0"}[name]
        s.append("%s(%s, %s);" % ("wrx" if name in ("stx", "sty") else "wrm", ea, reg))
    elif name in ALU:
        s.append("op_%s(%s);" % (name, V if imm else "%s(%s)" % ("rdx" if name in ("cpx", "cpy") else "rdm", ea)))
    elif name == "bit":
        s.append("op_bit(%s, 1);" % V if imm else "op_bit(rdm(%s), 0);" % ea)
    elif name in RMW:
        s.append("rmw_acc(f_%s);" % name if mode == "acc" else "rmw_mem(%s, f_%s);" % (ea, name))
    elif name in ("tsb", "trb"):
        s.append("op_%s(%s);" % (name, ea))
    elif name in COND:
        t = goto(rel(name), None)
        s.append(t if name == "brl" else "IO(1); " + t if name == "bra" else "if (%s) { IO(1); %s }" % (COND[name], t))
    elif name == "jmp":
        if mode == "abs":
            s.append(goto("%s | %s" % (BANK, V), None))
        elif mode == "absi":
            s.append("g_pc = %s | rd16_0(%s); return;" % (BANK, V))
        else:                                           # the pointer is read from the program bank
            s.append("g_pc = %s | rd16(%s | (uint16_t)(%s + cpu.x)); return;" % (BANK, BANK, V))
    elif name == "jml":
        if mode == "long":
            s.append(goto(V, 1))
        else:
            s.append("g_pc = rd24_0(%s); cpu.k = g_pc >> 16; return;" % V)
    elif name == "jsr":
        s.append("push16((uint16_t)(%s - 1));" % NEXT)
        if mode == "abs":
            s.append(goto("%s | %s" % (BANK, V), None))
        else:
            s.append(FB("(%s) >> 8" % V) + " IO(1); g_pc = %s | rd16(%s | (uint16_t)(%s + cpu.x)); return;" % (BANK, BANK, V))
    elif name == "jsl":
        s.append("push8(cpu.k); IO(1); " + FB("(%s) >> 16" % V) + " push16((uint16_t)(%s - 1));" % NEXT)
        s.append(goto(V, 1))
    elif name == "rts":
        s.append("{ uint16_t r = pull16(); IO(1); g_pc = %s | (uint16_t)(r + 1); } return;" % BANK)
    elif name == "rtl":
        s.append("{ uint16_t r = pull16(); cpu.k = pull8(); g_pc = (uint32_t)cpu.k << 16 | (uint16_t)(r + 1); } return;")
    elif name == "rti":
        s.append("op_plp(); { uint16_t r = pull16(); cpu.k = pull8(); g_pc = (uint32_t)cpu.k << 16 | r; } return;")
    elif name in ("rep", "sep"):
        s.append("op_%s(%s);" % (name, V))
    elif name in ("mvn", "mvp"):                        # an interrupt between two bytes comes back to the same instruction
        s.append("if (op_%s((uint8_t)(%s), (uint8_t)((%s) >> 8), %s)) return;" % (name, V, V, PC))
    elif name == "pea":
        s.append("push16(%s);" % V)
    elif name == "pei":
        s.append("push16(rd16_0(EA_DP(%s)));" % V)
    elif name == "per":
        s.append("push16((uint16_t)(%s + %s));" % (NEXT, V))
    elif name in SIMPLE:
        s.append(SIMPLE[name])
    elif name == "wai":
        s.append("op_wai(%s | %s); return;" % (BANK, NEXT))
    elif name in ("brk", "cop"):                        # the CPU goes on through the vector (pc/src/bus.c)
        s.append('op_soft_interrupt("%s", %s, %s); return;' % (name, PC, NEXT))
    else:                                               # stp: the CPU stands still until the reset
        s.append('cpu_fail("%s executed", %s);' % (name, PC))
    return " ".join(x for x in s if x)


def interpreter():
    w = ['/* generated by tools/recomp.py: do not edit. One instruction at g_pc, from memory. */', '#include "cpu.h"', '#include "snes.h"', ""] + COMPAT + [
         "/* what the interpreted code compares and masks, for tools/ccheck.py (native.c): register, operand, 0 = compared / 1 = masked, 8 bits wide, where (the next instruction) */",
         "int cmp_watch, cmp_n; uint16_t cmp_log[512][5];",
         "static void cmp_note(uint16_t r, uint16_t v, int kind, int w8)", "{",
         "    if (w8) { r &= 0xFF; v &= 0xFF; }",
         "    for (int i = 0; i < cmp_n; i++) if (cmp_log[i][0] == r && cmp_log[i][1] == v && cmp_log[i][2] == kind && cmp_log[i][4] == (uint16_t)g_pc) return;",
         "    if (cmp_n < 512) { uint16_t *c = cmp_log[cmp_n++]; c[0] = r; c[1] = v; c[2] = kind; c[3] = w8; c[4] = g_pc; }", "}",
         "static void noted_cmp(uint16_t v) { if (cmp_watch) cmp_note(cpu.a, v, 0, cpu.m); op_cmp(v); }",
         "static void noted_cpx(uint16_t v) { if (cmp_watch) cmp_note(cpu.x, v, 0, cpu.xf); op_cpx(v); }",
         "static void noted_cpy(uint16_t v) { if (cmp_watch) cmp_note(cpu.y, v, 0, cpu.xf); op_cpy(v); }",
         "static void noted_and(uint16_t v) { if (cmp_watch) cmp_note(cpu.a, v, 1, cpu.m); op_and(v); }",
         "static void noted_bit(uint16_t v, int imm) { if (cmp_watch) cmp_note(cpu.a, v, 1, cpu.m); op_bit(v, imm); }",
         "static void noted_sbc(uint16_t v) { if (cmp_watch) cmp_note(cpu.a, v, 0, cpu.m); op_sbc(v); }          /* `sbc`, then `bmi` or `bcc` */",
         "static void noted_adc(uint16_t v) { op_adc(v); if (cmp_watch) cmp_note(cpu.a, 0, 0, cpu.m); }          /* `adc`, then `bmi`: the sum against 0 */",
         "#define op_adc noted_adc", "#define op_sbc noted_sbc", "#define op_cmp noted_cmp", "#define op_cpx noted_cpx", "#define op_cpy noted_cpy", "#define op_and noted_and", "#define op_bit noted_bit", "",
         "static inline uint8_t fetch_byte(uint32_t a)", "{", "#ifdef OP_SOFT_INTERRUPT", "    tick(code_speed_at(a)); return fetch_at(a);",
         "#else", "    tick(code_speed()); return code_byte(a);", "#endif", "}", "",
         "void interp_one(void)", "{",
         "    const uint32_t pc = g_pc, bank = pc & 0xFF0000;", "    EV(pc);", "    PRE(pc);",
         "    /* Code may lie where nothing answers (after a brk: this ROM's vector points to $5003): each byte is then what the bus holds when its cycle comes, the byte",
         "     * fetched before it or what an HDMA left since. So each byte is read in its own cycle. */",
         "    const uint8_t op = fetch_byte(pc);", "    uint16_t next = (uint16_t)pc; uint32_t v = 0;",
         "#define OPERAND(n, all) do { for (int k_ = 0; k_ < (n); k_++) v |= (uint32_t)fetch_byte(bank | (uint16_t)(pc + 1 + k_)) << (8 * k_); "
         "next = (uint16_t)(pc + 1 + (all)); g_pc = bank | next; } while (0)", "    switch (op) {"]
    for op in range(256):
        name, mode = OPS[op]
        n = MODE_LEN[mode]
        ln = "(cpu.m ? 1 : 2)" if mode == "immM" else "(cpu.xf ? 1 : 2)" if mode == "immX" else str(n)
        late = name == "jsl" or (name == "jsr" and mode == "absix")       # their last operand byte is fetched after a push
        s = ["OPERAND(%s, %s);" % ("%d" % (n - 1) if late else ln, ln)]
        if not (name == "jsr" and mode == "absix"):
            s.append(io_cost(name, mode, "v", "IOR_DO(code_speed_at(bank | next), fetch_at(bank | next));"))
        rel = lambda nm: "bank | (uint16_t)(next + %s)" % ("(int8_t)v" if mode == "rel8" else "v")
        goto = lambda t, k: ("cpu.k = (uint8_t)((%s) >> 16); " % t if k else "") + "g_pc = %s; return;" % t
        s.append(body(name, mode, "v", "pc", "next", "bank", goto, rel, lambda b: "v |= (uint32_t)fetch_byte(bank | (uint16_t)(pc + %d)) << %d;" % (n, 8 * (n - 1)), "code_byte(bank | next)"))
        w.append("    case 0x%02X: /* %s %s */ %s break;" % (op, name, mode, " ".join(x for x in s if x)))
    w += ["    }", "}"]
    return "\n".join(w) + "\n"


def main():
    os.chdir(ROOT)
    rom = open(ROM_PATH, "rb").read()
    dis = json.load(open("build/disasm.json"))
    insns = {off: (size, m8, x8) for off, size, m8, x8, _ in dis["insns"]}
    labels = {int(k): v for k, v in dis["labels"].items()}
    # chunks: one C function each, cut where control does not fall through
    offs = sorted(insns)
    chunk_of, chunks = {}, [[]]
    for off in offs:
        cur = chunks[-1]
        if len(cur) >= CHUNK:
            prev = cur[-1]
            if OPS[rom[prev]][0] in TERMINAL or len(cur) >= 2 * CHUNK or prev + insns[prev][0] != off:
                chunks.append([])
        chunks[-1].append(off)
        chunk_of[off] = len(chunks) - 1

    # the end of a frame's logic: the instruction before each wai (Mesen calls a hook on the wai itself for every cycle of the sleep), and each
    # branch to a wai from elsewhere (many frame routines share one, $808D1C; $809C90 goes there as long as the screen stays) - not the branch behind the wai, where the title spins
    ends = lambda a: rom[a] == 0xCB or (rom[a] in (0x80, 0x82) and a - 1 in insns and rom[a - 1] == 0xCB)
    wai = []
    for a in offs:
        n = a + insns[a][0]
        if ends(a): continue
        if OPS[rom[a]][1] in ("rel8", "rel16") and n + int.from_bytes(rom[a + 1:n], "little", signed=True) in insns \
                and rom[n + int.from_bytes(rom[a + 1:n], "little", signed=True)] == 0xCB:
            wai.append(cpu_addr(a))
        elif OPS[rom[a]][0] not in TERMINAL - {"jsr", "jsl"} and n in insns and rom[n] == 0xCB:
            wai.append(cpu_addr(a))

    header = ["/* generated by tools/recomp.py from build/disasm.json: do not edit */", '#include "cpu.h"', '#include "snes.h"', ""] + COMPAT
    bodies = []
    for c, offs_c in enumerate(chunks):
        w = ["static void chunk_%03d(void)" % c, "{", "    switch (rom_key(g_pc)) {"]
        w += ["    case 0x%06X: goto L_%06X;" % (off, off) for off in offs_c]
        w += ["    default: interp_note(g_pc); interp_one(); return;", "    }"]
        for off in offs_c:
            size, m8, x8 = insns[off]
            pc = cpu_addr(off)
            name, mode = OPS[rom[off]]
            v = int.from_bytes(rom[off + 1:off + size], "little")
            V, bank = "0x%X" % v, pc & 0xFF0000

            def goto(t, k):
                t = eval(t)
                o = rom_off(t)
                # the same bytes may run in two banks ($00 and $80): a goto keeps K, so the bank must be the live one
                ks = "cpu.k = 0x%02X; " % (t >> 16) if k else ""
                if o in insns and chunk_of[o] == c and cpu_addr(o) == t:
                    return ks + "goto L_%06X;" % o
                return ks + "g_pc = 0x%06X; return;" % t
            rel = lambda nm: "0x%X" % (bank | (pc + size + ((v ^ 0x80) - 0x80 if mode == "rel8" else v)) & 0xFFFF)
            lab = labels.get(off)
            w.append("L_%06X: /* %06X %s%s */" % (off, pc, name, " " + lab if lab else ""))
            s = ["EV(0x%06X); PRE(0x%06X);" % (pc, pc)]
            if pc in wai:
                s.append("hook_logic_done(0x%06X);" % pc)
            if pc in HOOKS:
                s.append(HOOKS[pc])
            if off in labels:                   # a routine may exist as readable C (c/): decided at run time, so new C does not regenerate this
                s.append("if (native_mode && native_call(0x%06X)) return;" % pc)
            if mode in ("immM", "immX"):
                s.append("if (cpu.%s != %d) { g_pc = 0x%06X; interp_one(); return; }" % (("m", m8, pc) if mode == "immM" else ("xf", x8, pc)))
            nf = 3 if name == "jsl" else 2 if name == "jsr" and mode == "absix" else size
            s.append("FETCHB(%d, 0x%X);" % (nf, int.from_bytes(rom[off:off + nf], "little")))
            if not (name == "jsr" and mode == "absix"):
                s.append(io_cost(name, mode, V, "IOR(0x%02X);" % rom[(off + size) % len(rom)]))
            s.append(body(name, mode, V, "0x%06X" % pc, "0x%04X" % ((pc + size) & 0xFFFF), "0x%06X" % bank, goto, rel,
                          NEXTOP="0x%02X" % rom[(off + size) % len(rom)]))
            nxt = off + size
            if name not in TERMINAL and (nxt not in insns or chunk_of[nxt] != c):
                s.append("g_pc = 0x%06X; return;" % cpu_addr(nxt) if nxt < len(rom) else 'cpu_fail("end of ROM", 0);')
            w.append("    " + " ".join(x for x in s if x))
        w.append("}")
        bodies.append("\n".join(w))

    os.makedirs(OUT_DIR, exist_ok=True)

    def write(name, text):                              # only what changed, so that make compiles only that
        path = os.path.join(OUT_DIR, name)
        if not os.path.exists(path) or open(path).read() != text:
            open(path, "w").write(text)
    per = (len(chunks) + NFILES - 1) // NFILES
    for f in range(NFILES):
        r = range(f * per, min(len(chunks), (f + 1) * per))
        write("game_%02d.c" % f, "\n".join(header + [bodies[c] + "\n" for c in r]
              + ["const chunk_fn chunk_fns_%02d[%d] = {%s};" % (f, per, ", ".join("chunk_%03d" % c for c in r)), ""]))
    write("game_table.c", "\n".join(header + ["extern const chunk_fn chunk_fns_%02d[%d];" % (f, per) for f in range(NFILES)]
          + ["const chunk_fn *const chunk_files[%d] = {%s};" % (NFILES, ", ".join("chunk_fns_%02d" % f for f in range(NFILES))),
             "const int chunks_per_file = %d, chunk_count = %d;" % (per, len(chunks)),
             "const uint32_t chunk_start[%d] = {%s};" % (len(chunks), ", ".join("0x%06X" % ch[0] for ch in chunks)), ""]))
    write("interp.c", interpreter())
    open(os.path.join(OUT_DIR, "stamp"), "w").write("")
    t = os.stat(os.path.join(OUT_DIR, "stamp")).st_mtime_ns                       # the same time for all, or make takes the .c files for older than the stamp
    for f in os.listdir(OUT_DIR): os.utime(os.path.join(OUT_DIR, f), ns=(t, t))
    if "RECOMP_OUT" not in os.environ: json.dump(wai, open("build/logic_done.json", "w"))
    print("%s: %d instructions in %d chunks, %d files; %d ends of logic" % (os.path.relpath(OUT_DIR), len(offs), len(chunks), NFILES, len(wai)))


if __name__ == "__main__":
    main()
