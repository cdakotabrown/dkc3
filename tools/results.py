#!/usr/bin/env python3
"""Has a routine in C forgotten to name a result? For every NATIVE line: which registers and flags does the original's code still read after a call, in any of its callers, before it
writes them? One that is read and not named in the NATIVE line is a FAIL: `ccheck.py` compares only what is named.

From the disassembly (build/disasm.json), so code that no play reaches counts, too. Calls and jumps through tables are followed where the disassembly knows the table; where it does not,
nothing is assumed to be read (the number of such places is printed, NATIVE_POISON of tools/playcheck.py covers part of them).
"pushed": the register is only saved on the stack, which may or may not matter. Named is right there as well: ccheck then makes sure that the C keeps it.
"high byte": only the upper half of A.

Usage: tools/results.py [area ...] [--pushed]     areas as in cfg/owners.txt; --pushed prints those, too
"""
import collections, fnmatch, glob, json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
from disasm import OPS

os.chdir(game.DIR)
AL, AH, X, Y, C, Z, N, V = (1 << i for i in range(8))
ZN, A, ALL = Z | N, AL | AH, 255
CONTACT_TESTS = (0xBCFCB5, 0xBCFCA5)          # what the pointer $09F9 can be (docs/loader.md)
LETTER = {"A": AL | AH, "X": X, "Y": Y, "C": C, "Z": Z, "N": N, "V": V}


def effect(nm, mode, m8, x8, imm):
    """registers read, only pushed, written"""
    a = AL if m8 else A
    r = X if mode in ("dpx", "absx", "dpix", "longx", "absix", "absxi", "aix") else Y if mode in ("dpy", "absy", "dpiy", "dpily", "sriy") else 0
    t = {"adc": (a | C, a | ZN | C | V), "sbc": (a | C, a | ZN | C | V), "and": (a, a | ZN), "ora": (a, a | ZN), "eor": (a, a | ZN), "cmp": (a, ZN | C), "cpx": (X, ZN | C),
         "cpy": (Y, ZN | C), "bit": (a, Z if mode.startswith("imm") else ZN | V), "lda": (0, a | ZN), "ldx": (0, X | ZN), "ldy": (0, Y | ZN), "sta": (a, 0), "stx": (X, 0),
         "sty": (Y, 0), "inx": (X, X | ZN), "dex": (X, X | ZN), "iny": (Y, Y | ZN), "dey": (Y, Y | ZN), "tax": (AL if x8 else A, X | ZN), "tay": (AL if x8 else A, Y | ZN),
         "txa": (X, a | ZN), "tya": (Y, a | ZN), "txy": (X, Y | ZN), "tyx": (Y, X | ZN), "tcd": (A, ZN), "tcs": (A, 0), "tdc": (0, A | ZN), "tsc": (0, A | ZN), "tsx": (0, X | ZN),
         "txs": (X, 0), "xba": (A, A | ZN), "trb": (a, Z), "tsb": (a, Z), "clc": (0, C), "sec": (0, C), "clv": (0, V), "xce": (C, C), "mvn": (A | X | Y, A | X | Y),
         "mvp": (A | X | Y, A | X | Y), "bcc": (C, 0), "bcs": (C, 0), "beq": (Z, 0), "bne": (Z, 0), "bmi": (N, 0), "bpl": (N, 0), "bvc": (V, 0), "bvs": (V, 0),
         "pla": (0, a | ZN), "plx": (0, X | ZN), "ply": (0, Y | ZN), "plp": (0, ZN | C | V), "plb": (0, ZN), "pld": (0, ZN)}
    if nm in ("asl", "lsr", "rol", "ror", "inc", "dec"):
        in_a = mode in ("acc", "imp")
        c = C if nm in ("asl", "lsr", "rol", "ror") else 0
        return r | (a if in_a else 0) | (C if nm in ("rol", "ror") else 0), 0, (a if in_a else 0) | ZN | c
    if nm in ("sep", "rep"): return 0, 0, (C if imm & 1 else 0) | (Z if imm & 2 else 0) | (V if imm & 0x40 else 0) | (N if imm & 0x80 else 0)
    push = {"pha": a, "phx": X, "phy": Y, "php": ZN | C | V}.get(nm, 0)
    rd, wr = t.get(nm, (0, 0))
    return r | rd, push, wr


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    show_pushed = "--pushed" in sys.argv
    rom = open(game.ROM, "rb").read()
    d = json.load(open("build/disasm.json"))
    ins = {i[0]: i for i in d["insns"]}
    tables = {int(k): v[1] for k, v in d["tables"].items()}
    canon = lambda a: a & 0x3FFFFF
    reads, pushes, writes, succ, call, ends = {}, {}, {}, {}, {}, set()
    unknown = collections.Counter()
    for o, (_, n, m8, x8, _inferred) in ins.items():
        nm, mode = OPS[rom[o]][:2]
        v = int.from_bytes(rom[o + 1:o + n], "little")
        reads[o], pushes[o], writes[o] = effect(nm, mode, m8, x8, v)
        nxt, bank, s = o + n, o & ~0xFFFF, None
        if nm in ("jsr", "jsl"):
            if mode in ("abs", "long"): call[o] = [canon(v) if nm == "jsl" else bank | v]
            else:
                reads[o] |= X
                call[o] = [canon(t) for t in tables.get(o, [])]
                if not call[o]: unknown["calls"] += 1
            s = [nxt]
        elif nm in ("jmp", "jml"):
            if mode == "abs": s = [bank | v]
            elif mode == "long": s = [canon(v)]
            else:
                if o in tables: s = [canon(t) for t in tables[o]]
                else:
                    s, back = [], None
                    if o - 3 in ins and rom[o - 3] == 0xF4: back = bank | (int.from_bytes(rom[o - 2:o], "little") + 1) & 0xFFFF     # phk; pea <return - 1>; jml [pointer]: a call
                    if back not in ins: unknown["jumps"] += 1
                    else:
                        s = [back]
                        call[o] = [canon(t) for t in CONTACT_TESTS] if v == 0x09F9 else []
                        if not call[o]: unknown["calls"] += 1
                if "x" in mode: reads[o] |= X
        elif nm in ("rts", "rtl", "rti"): ends.add(o); s = []
        elif nm in ("wai", "stp", "brk", "cop"): s = []
        elif nm in ("bra", "brl"): s = [bank | (nxt + ((v ^ 0x80) - 0x80 if nm == "bra" else v)) & 0xFFFF]
        elif mode == "rel8": s = [nxt, bank | (nxt + (v ^ 0x80) - 0x80) & 0xFFFF]
        else: s = [nxt]
        succ[o] = [t for t in s if t in ins]
    # (read, pushed, kept) of the code from an instruction to the end of its routine
    val = {o: ((0, 0, ALL) if o in ends else (0, 0, 0)) for o in ins}
    users = collections.defaultdict(list)
    for o in ins:
        for t in succ[o]: users[t].append(o)
        for t in call.get(o, []): users[t].append(o)
    work, inq = collections.deque(sorted(ins, reverse=True)), set(ins)
    while work:
        o = work.popleft(); inq.discard(o)
        if o in ends: continue
        u = p = k = 0
        for t in succ[o]: a = val[t]; u |= a[0]; p |= a[1]; k |= a[2]
        if o in call:
            cu = cp = ck = 0
            for t in call[o]:
                a = val.get(t, (0, 0, ALL)); cu |= a[0]; cp |= a[1]; ck |= a[2]
            if not call[o]: ck = ALL
            u, p, k = cu | u & ck, cp | p & ck, k & ck
        w = writes[o]
        new = (reads[o] | u & ~w, pushes[o] | p & ~w, k & ~w)
        if new != val[o]:
            val[o] = new
            for t in users[o]:
                if t not in inq: inq.add(t); work.append(t)
    # which routines (called addresses) does an instruction belong to
    sites = collections.defaultdict(list)
    for o, ts in call.items():
        for t in ts: sites[t].append(o)
    belongs = collections.defaultdict(set)
    for f in sites:
        st = [f]
        while st:
            o = st.pop()
            if f in belongs[o] or o not in ins: continue
            belongs[o].add(f); st += succ[o]
    after = {f: (0, 0) for f in sites}

    def site_live(s):
        u, p, k = val.get(s + ins[s][1], (0, 0, 0))
        for f in belongs[s]: a = after[f]; u |= a[0] & k; p |= a[1] & k
        return u, p
    changed = True
    while changed:
        changed = False
        for f in sites:
            u = p = 0
            for s in sites[f]: a = site_live(s); u |= a[0]; p |= a[1]
            if (u, p) != after[f]: after[f] = (u, p); changed = True

    own = {}
    for l in open("cfg/owners.txt"):
        w = l.split("#")[0].split()
        if w: own.setdefault(w[0], []).extend(w[1:])
    pats = [p for a in args for p in own.get(a, [a])]
    bad = total = 0
    alone = []
    for path in sorted(glob.glob("c/*.c")):
        if pats and not any(fnmatch.fnmatch(path, p) or fnmatch.fnmatch(os.path.basename(path)[:-2], p) for p in pats): continue
        for m in re.finditer(r"^NATIVE\(0x([0-9A-Fa-f]+), *(\w+), *(\w+), *([^)]*)\)", open(path).read(), re.M):
            total += 1
            o = canon(int(m.group(1), 16))
            named = 0
            for w in re.findall(r"\w+", m.group(4)): named |= AL if w in ("A8", "AL") else LETTER.get(w, 0)
            if m.group(3) in ("OBJ", "LEAVE", "GO", "IRQ"): continue          # GO, IRQ: all registers are compared by ccheck. LEAVE: A and X are compared by ccheck when named, and poison finds it when they are not
            if not any(sites[f] for f in belongs[o]): alone.append(m.group(2))
            need, why = [0, 0], {}
            for f in belongs[o] | ({o} if o in sites else set()):
                for s in sites[f]:
                    for i, a in enumerate(site_live(s)):
                        for b in range(8):
                            if a & ~named & 1 << b: why.setdefault((i, b), []).append(s); need[i] |= 1 << b
            need[1] &= ~need[0]
            for i, word in enumerate(("read", "pushed")):
                if not need[i] or i and not show_pushed: continue
                if i == 0: bad += 1
                txt = ", ".join("%s (after $%06X%s)" % (("A low", "A high byte", "X", "Y", "C", "Z", "N", "V")[b], why[i, b][0] | 0x800000, " and %d more" % (len(why[i, b]) - 1) if len(why[i, b]) > 1 else "")
                                for b in range(8) if need[i] >> b & 1)
                print("%s %s %s $%s: %s: %s" % ("FAIL" if i == 0 else "note", path, m.group(2), m.group(1), word, txt))
    print("results: %d of %d routines with a register or flag that callers read and the NATIVE line does not name; not followed: %d calls and %d jumps through pointers" % (bad, total, unknown["calls"], unknown["jumps"]))
    if alone: print("no caller known, so nothing checked here: %d: %s" % (len(alone), " ".join(alone)))
    return bad > 0


sys.exit(main())
