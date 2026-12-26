#!/usr/bin/env python3
"""The checks of the data tools. Each can fail, and each plants a fault of its own to show that it does. Needs the probe (tools/assets_probe.py build).

  tools/assets_check.py unpack      tools/unpack.py against the ROM's own routines: every packed block that the tables and the code name (run in the probe),
                                    every call of an unpacker that a watched play made (build/assets/calls.txt), every group of texts in every language
  tools/assets_check.py pack        tools/pack.py: from each block's record the ROM's bytes again; our own packer's blocks, put into a copy of the ROM, are
                                    unpacked by the ROM's routines into the same data
  tools/assets_check.py map         cfg/assets.d against a new run of tools/assets_map.py; sizes add up to the ROM; no two entries share a byte
  tools/assets_check.py extract     build/assets/files against the ROM: tools/assets_extract.py build gives every byte back
  tools/assets_check.py wav         the samples as the WAV files have them against the runtime's own decoder (pc/3rd/lakesnes/dsp.c)
  tools/assets_check.py all
The exit status is 0 only if nothing differs."""
import argparse, os, subprocess, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game, unpack, pack, assets, assets_probe

ROM = assets.ROM
SCRATCH_ROM = os.path.join(assets.OUT, "probe", "packed_again.sfc")
TEXT, TEXT_LINES = 0xA9DE, 0xA7BC


def crc(data): return zlib.crc32(bytes(data))


def parse(line):
    """a line U of the probe -> dict, or None if the routine did not return"""
    f = line.split()
    if len(f) < 13 or f[6] != "->": return None
    runs = [(int(r[:5], 16), int(r[6:11], 16), int(r[12:], 16)) for r in f[13:]]
    return dict(pc=int(f[1], 16), a=int(f[2], 16), x=int(f[3], 16), y=int(f[4], 16), out_x=int(f[8], 16), lo=int(f[10], 16), hi=int(f[11], 16), runs=runs)


def run_calls(lines, rom=None):
    exe = assets_probe.need()
    path = os.path.join(assets.OUT, "probe", "calls_%d.txt" % os.getpid())
    open(path, "w").write("\n".join(lines) + "\n")
    try: r = subprocess.run(["nice", exe, "--enhanced", rom or assets_probe.ROM], env=dict(os.environ, PROBE_CALLS=path), capture_output=True, text=True, timeout=540)
    finally: os.remove(path)
    if r.returncode: sys.exit("the probe ended with %d: %s" % (r.returncode, r.stderr[:500]))
    return [l for l in r.stdout.splitlines() if l.startswith("U ")]


def call_for(address, form):
    if form == "blocks": return "C BB8632 0000 %04X %04X 80 3" % (address & 0xFFFF, address >> 16)
    return "C BB8A6F %04X 0000 %04X 80 3" % (address & 0xFFFF, address >> 16)


def text_calls():
    out = []
    for language in range(unpack.LANGUAGES):
        for group in range(1, unpack.text_groups(ROM, language) + 1):
            out += ["Z", "W 6D6 %X" % language, "C B79D35 %04X 0000 0000 80 3" % group]
    return out


def same_block(got, data, packed, address, form):
    """does a line of the probe say what tools/unpack.py says? -> "" or what differs"""
    if got is None: return "the ROM's routine does not return"
    want = [(0x10000, 0x10000 + len(data), crc(data))]
    if got["runs"] != want: return "the ROM's routine wrote %s, tools/unpack.py has %d bytes with crc %08X" % (" ".join("%05X-%05X:%08X" % r for r in got["runs"]) or "nothing", len(data), crc(data))
    if form == "blocks" and got["out_x"] != len(data) & 0xFFFF: return "the routine's length is %d, ours %d" % (got["out_x"], len(data))
    if form == "blocks" and got["hi"] - (address & 0x3FFFFF) + 1 != packed: return "the routine read %d packed bytes, we %d" % (got["hi"] - (address & 0x3FFFFF) + 1, packed)
    return ""


def same_text(got, rom, language, group):
    if got is None: return "the ROM's routine does not return"
    chars = unpack.text(rom, language, group)[0]
    starts = unpack.text_starts(chars)
    table = b"".join(bytes((s & 0xFF, s >> 8)) for s in starts)
    want = ([(TEXT_LINES, TEXT_LINES + len(table), crc(table))] if table else []) + [(TEXT, TEXT + len(chars), crc(chars))]
    return "" if got["runs"] == want else "the ROM's routine wrote %s, tools/unpack.py %s" % (" ".join("%05X-%05X:%08X" % r for r in got["runs"]), " ".join("%05X-%05X:%08X" % r for r in want))


def check_unpack():
    bad = 0
    c = assets.claims()
    blocks = sorted((a, p[0]) for a, p in c.packed.items())
    for a, p in c.packed.items():
        if p[4] is None: bad += 1; print("  $%06X (%s; %s) does not unpack: %s" % (a, p[0], p[3][0], p[5]))
    got = run_calls([x for a, form in blocks if c.packed[a][4] is not None for x in ("Z", call_for(a, form))])
    live = [(a, form) for a, form in blocks if c.packed[a][4] is not None]
    if len(got) != len(live): sys.exit("the probe answered %d of %d calls" % (len(got), len(live)))
    size = 0
    for (a, form), line in zip(live, got):
        data, packed = c.packed[a][4], c.packed[a][1]
        size += len(data)
        why = same_block(parse(line), data, packed, a, form)
        if why: bad += 1; print("  $%06X %s: %s" % (a, form, why))
    print("blocks named by tables and code: %d compared with the ROM's routines ($BB8632, $BB8A6F), %d bytes unpacked, %d differ" % (len(live), size, bad))

    # every group of texts
    got, n, tbad = run_calls(text_calls()), 0, 0
    for language in range(unpack.LANGUAGES):
        for group in range(1, unpack.text_groups(ROM, language) + 1):
            why = same_text(parse(got[n]), ROM, language, group); n += 1
            if why: tbad += 1; print("  text, language %d group %d: %s" % (language, group, why))
    print("texts: %d groups compared with the ROM's routine ($B79D35), %d differ" % (n, tbad))
    bad += tbad

    # what the game itself did in the watched plays
    path = os.path.join(assets.OUT, "calls.txt")
    lines = [l for l in open(path).read().splitlines() if l.startswith("U ")] if os.path.exists(path) else []
    seen, pbad, new = 0, 0, set()
    for line in lines:
        g = parse(line)
        if g is None: pbad += 1; print("  a call in a play did not return: %s" % line[:60]); continue
        runs = g["runs"]
        if g["pc"] == 0xB79D35:
            main = [r for r in runs if r[0] >= TEXT]
            fits = False
            for language in range(unpack.LANGUAGES):
                if not 1 <= g["a"] <= unpack.text_groups(ROM, language): continue
                chars = unpack.text(ROM, language, g["a"])[0]
                if len(main) == 1 and main[0][1] - main[0][0] == len(chars) and main[0][2] == crc(chars): fits = True
            seen += 1
            if not fits: pbad += 1; print("  text group %d in a play: no language of ours gives what the game wrote (%s)" % (g["a"], line[40:120]))
            continue
        form = "tilemap" if g["pc"] in (0xBB8A6F, 0xBB8A73) else "blocks"
        address = (g["y"] & 0xFF) << 16 | (g["a"] if form == "tilemap" else g["x"])
        try: data, packed = (unpack.blocks if form == "blocks" else unpack.tilemap)(ROM, address)
        except (unpack.Bad, IndexError) as e: pbad += 1; print("  $%06X in a play: %s" % (address, e)); continue
        seen += 1
        if address not in c.packed: new.add(address)
        if len(runs) != 1 or runs[0][1] - runs[0][0] != len(data) or runs[0][2] != crc(data) or (form == "blocks" and g["out_x"] != len(data) & 0xFFFF):
            pbad += 1; print("  $%06X in a play: the game wrote %s, tools/unpack.py has %d bytes, crc %08X" % (address, " ".join("%05X-%05X:%08X" % r for r in runs), len(data), crc(data)))
    print("calls of the unpackers in watched plays: %d different ones compared, %d differ; %d of their blocks are not named by the tables we follow%s"
          % (seen, pbad, len(new), ": " + " ".join("$%06X" % a for a in sorted(new)) if new else ""))
    bad += pbad

    # is the check awake? one byte of a block's data and of a text changed in a copy of the ROM: the ROM's routine must then differ from what we expect
    a, form = next((a, f) for a, f in live if f == "blocks")
    t, _ = unpack.text_place(ROM, 0, 1)
    rom = bytearray(ROM)
    rom[(a & 0x3FFFFF) + unpack.HEAD + 2] ^= 0x10
    rom[t & 0x3FFFFF] ^= 0x40
    open(SCRATCH_ROM, "wb").write(rom)
    got = run_calls(["Z", call_for(a, form), "Z", "W 6D6 0", "C B79D35 0001 0000 0000 80 3"], SCRATCH_ROM)
    os.remove(SCRATCH_ROM)
    found = bool(same_block(parse(got[0]), c.packed[a][4], c.packed[a][1], a, form)) + bool(same_text(parse(got[1]), ROM, 0, 1))
    print("planted: one byte changed in a block and in a text of a copy of the ROM: %d of 2 found" % found)
    return bad + (found != 2)


def check_pack():
    c = assets.claims()
    live = sorted((a, p[0]) for a, p in c.packed.items() if p[4] is not None)
    exact = own_same = bad = nib = makers = alone = maps = maps_same = 0
    wrong_head = False
    rom = bytearray(ROM)
    at, placed, rom_size, own_size = 0x010000, [], 0, 0
    for a, form in live:
        data, n = c.packed[a][4], c.packed[a][1]
        o = a & 0x3FFFFF
        record = []
        (unpack.blocks if form == "blocks" else unpack.tilemap)(ROM, a, record=record)
        try:
            if form == "blocks": again = pack.blocks_from_record(data, ROM[o:o + unpack.HEAD], record, ROM[o + n - 1] & 15)
            else: again = pack.tilemap_from_record(data, ROM[o], ROM[o + 1] | ROM[o + 2] << 8, record, ROM[o + n - 1])
        except pack.Bad as e: again = b""; print("  $%06X: %s" % (a, e))
        if again == ROM[o:o + n]: exact += 1
        else: bad += 1; print("  $%06X %s: the record does not give the ROM's %d bytes" % (a, form, n))
        mine = pack.blocks(data) if form == "blocks" else pack.tilemap(data)
        own_same += mine == ROM[o:o + n]
        if form == "blocks":                             # the makers' rule, with the ROM's head and without
            nib += 1
            rule = pack.blocks_makers(data, ROM[o:o + unpack.HEAD], ROM[o + n - 1] & 15)
            makers += rule == ROM[o:o + n]
            if rule != ROM[o:o + n]: print("  $%06X: the makers' rule with the ROM's head gives %d bytes, not the ROM's %d" % (a, len(rule), n))
            alone += pack.blocks_makers(data, None, ROM[o + n - 1] & 15) == ROM[o:o + n]
            if nib == 1:                                 # awake? with another head it must not be the ROM's bytes
                other = bytearray(ROM[o:o + unpack.HEAD]); other[5:7], other[7:9] = other[7:9], other[5:7]
                wrong_head = pack.blocks_makers(data, bytes(other), ROM[o + n - 1] & 15) != ROM[o:o + n]
        else: maps += 1; maps_same += mine == ROM[o:o + n]
        rom_size += n; own_size += len(mine)
        if (at & 0xFFFF) + len(mine) + 2 > 0x10000: at = (at | 0xFFFF) + 1          # a block does not leave its bank
        if at + len(mine) > 0x300000: sys.exit("no room in the copy of the ROM")
        rom[at:at + len(mine)] = mine
        placed.append((0xC00000 | at, form, data, len(mine)))
        at += len(mine) + 2
    # texts: our packer writes the same place again (zeros behind the last character)
    text_same = text_n = 0
    text_starts = sorted(unpack.text_place(ROM, l, g)[0] & 0x3FFFFF for l in range(unpack.LANGUAGES) for g in range(1, unpack.text_groups(ROM, l) + 1))
    for language in range(unpack.LANGUAGES):
        for group in range(1, unpack.text_groups(ROM, language) + 1):
            chars, n, used = unpack.text(ROM, language, group)
            t = unpack.text_place(ROM, language, group)[0] & 0x3FFFFF
            mine = pack.text(ROM, language, chars)
            text_n += 1; text_same += mine == ROM[t:t + len(mine)]
            if len(mine) != n: bad += 1; print("  text %d/%d: %d packed bytes, the ROM's routine reads %d" % (language, group, len(mine), n))
            later = [x for x in text_starts if x > t]    # the last word that is read may be the next group's first: that one stays the other group's
            own = min(len(mine), later[0] - t) if later else len(mine)
            rom[t:t + own] = mine[:own]
            # with the bits the ROM has behind the last character: the ROM's bytes
            total = used + 1 + (-(used + 1) % 16)
            tail = int.from_bytes(b"".join(ROM[t + i + 1:t + i + 2] + ROM[t + i:t + i + 1] for i in range(0, n, 2)), "big") & ((1 << (total - used)) - 1)
            if pack.text(ROM, language, chars, tail) != ROM[t:t + n]: bad += 1; print("  text %d/%d: not the ROM's bytes even with its last bits" % (language, group))
    open(SCRATCH_ROM, "wb").write(rom)
    got = run_calls([x for a, form, _, _ in placed for x in ("Z", call_for(a, form))] + text_calls(), SCRATCH_ROM)
    back = 0
    for (a, form, data, n), line in zip(placed, got):
        why = same_block(parse(line), data, n, a, form)
        if why: bad += 1; print("  our block for %s data of %d bytes: %s" % (form, len(data), why))
        else: back += 1
    k, tback = len(placed), 0
    for language in range(unpack.LANGUAGES):
        for group in range(1, unpack.text_groups(ROM, language) + 1):
            why = same_text(parse(got[k]), ROM, language, group); k += 1
            if why: bad += 1; print("  our text %d/%d: %s" % (language, group, why))
            else: tback += 1
    # awake? a block of ours with one nibble changed must not come back as the data
    a, form, data, n = placed[0]
    rom[(a & 0x3FFFFF) + unpack.HEAD + 1] ^= 0x01
    open(SCRATCH_ROM, "wb").write(rom)
    found = bool(same_block(parse(run_calls(["Z", call_for(a, form)], SCRATCH_ROM)[0]), data, n, a, form))
    os.remove(SCRATCH_ROM)
    print("from the records: %d of %d blocks give the ROM's packed bytes again" % (exact, len(live)))
    print("our own packer: %d of %d blocks come back from the ROM's routines as the same data; %d of them are the ROM's bytes exactly; %d bytes packed, the ROM has %d"
          % (back, len(placed), own_same, own_size, rom_size))
    print("the makers' rule (docs/compression.md): nibble blocks with the ROM's head: %d of %d are the ROM's bytes exactly; with a head we choose from the data: %d of %d; tile maps: %d of %d"
          % (makers, nib, alone, nib, maps_same, maps))
    print("planted: the first word of a head swapped with the second: %s" % ("other bytes" if wrong_head else "NOT noticed"))
    bad += (makers != nib) + (not wrong_head)
    print("texts: %d of %d groups come back from the ROM's routine; %d are the ROM's bytes exactly with zeros behind the last character, all %d with the ROM's last bits"
          % (tback, text_n, text_same, text_n))
    print("planted: one nibble of a block of ours changed: %s" % ("found" if found else "NOT found"))
    return bad + (not found)


def check_wav():
    """the samples as tools/assets_forms.py decodes them for the WAV files against the runtime's own decoder (pc/3rd/lakesnes/dsp.c, built into build/assets/probe/assets_brr)"""
    import struct, assets_forms
    exe = os.path.join(assets.OUT, "probe", "assets_brr")
    src = os.path.join(game.ROOT, "tools/assets_brr.c")
    lake = os.path.join(game.ROOT, "pc/3rd/lakesnes")
    if not os.path.exists(exe) or os.path.getmtime(exe) < max(os.path.getmtime(src), os.path.getmtime(os.path.join(lake, "dsp.c"))):
        subprocess.run(["gcc", "-O1", "-w", "-I" + lake, "-o", exe, src] + [os.path.join(lake, x) for x in ("apu.c", "spc.c", "statehandler.c")] + ["-lm"], check=True)
    items, there = [], set()
    for i in range(assets.sample_count()):
        a = assets.l(assets.SAMPLES + 3 * i)
        if a in there: continue
        there.add(a); items.append((i, assets.off(a) + 4, assets.w(a + 2)))

    def theirs(rom_path):
        out = subprocess.run([exe, rom_path], input="".join("%X %d\n" % (o, n) for _, o, n in items).encode(), capture_output=True, check=True).stdout
        at, got = 0, []
        for _ in items:
            n = struct.unpack_from("<I", out, at)[0]
            got.append(struct.unpack_from("<%dh" % n, out, at + 4)); at += 4 + 2 * n
        return got
    differ = total = 0
    for (i, o, n), t in zip(items, theirs(os.path.join(game.DIR, game.ROM) if hasattr(game, "DIR") else assets_probe.ROM)):
        mine = tuple(assets_forms.brr_decode(ROM[o:o + n]))
        total += len(mine)
        if mine != t:
            differ += 1
            k = next((j for j in range(min(len(mine), len(t))) if mine[j] != t[j]), None)
            if differ <= 5: print("  sample %d: %d and %d samples, first difference at %s: ours %s, the runtime's %s; %d samples differ"
                                  % (i, len(mine), len(t), k, mine[k] if k is not None else "-", t[k] if k is not None else "-", sum(x != y for x, y in zip(mine, t))))
    print("samples: %d decoded as for the WAV files and by the runtime's decoder, %d sound samples; %d differ" % (len(items), total, differ))
    # awake? a sample changed in a copy of the ROM must give another sound from the runtime's decoder
    rom = bytearray(ROM)
    rom[items[0][1] + 10] ^= 0x10
    open(SCRATCH_ROM, "wb").write(rom)
    found = theirs(SCRATCH_ROM)[0] != tuple(assets_forms.brr_decode(ROM[items[0][1]:items[0][1] + items[0][2]]))
    print("planted: one nibble of a sample changed in a copy of the ROM: %s" % ("found" if found else "NOT found"))
    return differ + (not found)


def main():
    ap = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description=__doc__)
    ap.add_argument("what", choices=["unpack", "pack", "map", "extract", "wav", "all"])
    a = ap.parse_args()
    bad = 0
    if a.what in ("unpack", "all"): bad += check_unpack()
    if a.what in ("pack", "all"): bad += check_pack()
    if a.what in ("map", "all"):
        import assets_account
        bad += assets_account.check()
    if a.what in ("extract", "all"):
        import assets_extract
        bad += assets_extract.check()
    if a.what in ("wav", "all"): bad += check_wav()
    print("assets_check %s: %s" % (a.what, "OK" if not bad else "%d FAILED" % bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
