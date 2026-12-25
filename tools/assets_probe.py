#!/usr/bin/env python3
"""Builds and runs the probe: the original's translated code with eyes on its data (tools/assets_probe.c).

  tools/assets_probe.py build            -> build/assets/probe/dkc3_probe (two compilers at a time; about four minutes the first time)

The probe is the headless program of pc/src with three changes that are made on copies, never in pc/src: bus.c tells the probe each byte of the ROM that
is read and each byte of work memory that is written; DMA and HDMA say who they are; the translated code names each instruction before it runs (-DPC_TRACE).
No readable C is linked. Used by tools/assets_map.py (who reads what) and tools/assets_check.py (the ROM's own unpackers)."""
import glob, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game

OUT = os.path.join(game.ROOT, "build/assets/probe")
EXE = os.path.join(OUT, "dkc3_probe")
ROM = os.path.join(game.DIR, game.ROM)


DECLARED = ("#include <stdint.h>\nconst uint8_t *probe_rom(const uint8_t *p); uint8_t probe_dma_read(uint32_t ea, uint8_t reg); uint8_t probe_hdma_read(uint32_t ea);"
            " void probe_wrote(uint32_t at);\n")


def patched(name, text):
    """A file of pc/src with the calls of the probe. Each place must be there exactly as expected, or the build stops."""
    def swap(old, new, count):
        nonlocal text
        if text.count(old) != count: sys.exit("assets_probe.py: pc/src/%s has changed: %d times %r, expected %d" % (name, text.count(old), old, count))
        text = text.replace(old, new)
    if name == "timing.c":
        swap("dma_bbus_read(b) : dma_bus_read(ea)", "dma_bbus_read(b) : probe_dma_read(ea, b)", 1)
        return DECLARED + text
    if name == "ppu.c":
        swap("dma_bus_read(", "probe_hdma_read(", 3)
        return DECLARED + text
    swap("return *rom_at(bank, lo);", "return *probe_rom(rom_at(bank, lo));", 2)
    swap("dma_bbus_write(b, dma_bus_read(ea))", "dma_bbus_write(b, probe_dma_read(ea, b))", 1)
    swap("void bus_write(uint32_t addr, uint8_t v)\n{\n    uint8_t bank = addr >> 16;\n    uint16_t lo = addr & 0xFFFF;\n",
         "void bus_write(uint32_t addr, uint8_t v)\n{\n    uint8_t bank = addr >> 16;\n    uint16_t lo = addr & 0xFFFF;\n"
         "    if (bank == 0x7E || bank == 0x7F) probe_wrote(addr & 0x1FFFF); else if (lo < 0x2000 && !(bank & 0x40)) probe_wrote(lo);\n", 1)
    return DECLARED + text


def build():
    os.makedirs(os.path.join(OUT, "obj"), exist_ok=True)
    src, gen, lake = os.path.join(game.ROOT, "pc/src"), os.path.join(game.ROOT, "build/pc/gen"), os.path.join(game.ROOT, "pc/3rd/lakesnes")
    copies = []
    for name in ("bus.c", "timing.c", "ppu.c"):
        copies.append(os.path.join(OUT, name))
        text = patched(name, open(os.path.join(src, name)).read())
        if not os.path.exists(copies[-1]) or open(copies[-1]).read() != text: open(copies[-1], "w").write(text)
    inc = ["-I" + src, "-I" + lake]
    fast, slow = ["-O2", "-w", "-fno-strict-aliasing", "-fwrapv"], ["-O1", "-w", "-fno-strict-aliasing", "-fwrapv"]
    jobs = [(p, slow + ["-DPC_TRACE"]) for p in sorted(glob.glob(os.path.join(gen, "*.c")))]
    jobs += [(os.path.join(src, n + ".c"), fast) for n in ("apu_glue", "profile", "savestate", "run")]
    jobs += [(p, fast) for p in sorted(glob.glob(os.path.join(src, "video*.c")) + glob.glob(os.path.join(lake, "*.c")))]
    jobs += [(c, fast) for c in copies] + [(os.path.join(src, "main.c"), fast + ["-Dmain=game_main"]), (os.path.join(game.ROOT, "tools/assets_probe.c"), fast)]
    headers = glob.glob(os.path.join(src, "*.h"))
    newest = max(os.path.getmtime(h) for h in headers)

    def one(job):
        path, flags = job
        obj = os.path.join(OUT, "obj", os.path.basename(path)[:-2] + ".o")
        if os.path.exists(obj) and os.path.getmtime(obj) > max(os.path.getmtime(path), newest): return obj, ""
        r = subprocess.run(["nice", "gcc"] + flags + inc + ["-c", "-o", obj, path], capture_output=True, text=True)
        return obj, r.stderr if r.returncode else ""
    with ThreadPoolExecutor(2) as ex: done = list(ex.map(one, jobs))
    bad = [e for _, e in done if e]
    if bad: sys.exit("assets_probe.py: does not compile:\n" + bad[0][:3000])
    r = subprocess.run(["gcc", "-o", EXE] + [o for o, _ in done] + ["-lm"], capture_output=True, text=True)
    if r.returncode: sys.exit("assets_probe.py: does not link:\n" + r.stderr[:3000])
    print("built %s from %d files" % (os.path.relpath(EXE, game.ROOT), len(done)))


def calls(script_lines, timeout=540):
    """runs the lines (tools/assets_probe.c, "Calls") and returns what the probe printed, line by line"""
    path = os.path.join(OUT, "calls_%d.txt" % os.getpid())
    open(path, "w").write("\n".join(script_lines) + "\n")
    try:
        r = subprocess.run(["nice", EXE, "--enhanced", ROM], env=dict(os.environ, PROBE_CALLS=path), capture_output=True, text=True, timeout=timeout)
    finally:
        os.remove(path)
    if r.returncode: sys.exit("assets_probe.py: the probe ended with %d: %s" % (r.returncode, r.stderr[:500]))
    return r.stdout.splitlines()


def need():
    if not os.path.exists(EXE): sys.exit("build/assets/probe/dkc3_probe is missing: tools/assets_probe.py build")
    return EXE


if __name__ == "__main__":
    if sys.argv[1:] == ["build"]: build()
    else: sys.exit(__doc__)
