"""Replays without accidental reads of the pad, for plays with readable C in place (used by playcheck.py, ccheck.py, culprit.py).

build/lockstep/<name>_1.replay holds one pad value for each time the original read $4218. Some of those are accidents: the upper half of a 16-bit read of a product at $4217.
C that does not make them would get later pads too early, and the play would differ though nothing is wrong. pads(exe, name) returns a copy without them (build/lockstep/pads/<name>.replay,
kept until the replay changes), to be played with env REPLAY_PADS=1. It is made by playing the original's code, and only accepted if the original's code plays the copy with
the same fingerprints as the replay."""
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
def _play(exe, path, **env):
    e = dict(os.environ, HASH_EVERY="10", FRAMES="99999", NATIVE="0", **env)
    for k in ("NATIVE_ONLY", "NATIVE_POISON", "REPLAY_PADS", "JOY_LOG"):
        if k not in env: e.pop(k, None)
    p = subprocess.run([exe, "--enhanced", os.path.join(game.DIR, game.ROM), path], env=e, capture_output=True, text=True, timeout=900)
    return p.returncode, [l for l in p.stdout.splitlines() if l.startswith("LS ")], p.stderr.strip()[-160:]
def pads(exe, name):
    src = os.path.join(game.ROOT, "build/lockstep/%s_1.replay" % name); d = os.path.join(game.ROOT, "build/lockstep/pads"); dst = os.path.join(d, name + ".replay")
    if not os.path.exists(src): sys.exit("no %s: run tools/pclockstep.py --scenario %s first" % (src, name))
    if os.path.exists(dst) and os.path.getmtime(dst) >= os.path.getmtime(src) and not any(l.startswith("POKE ") for l in open(dst)): return dst      # a copy with POKE is from before RPOKE: made anew
    os.makedirs(d, exist_ok=True); tmp = "%s.%d" % (dst, os.getpid()); log = tmp + ".log"
    code, right, err = _play(exe, src, JOY_LOG=log)
    if code: raise RuntimeError("the original's code alone: exit %d %s" % (code, err))
    if not os.path.exists(log): raise RuntimeError("the program does not know JOY_LOG: build it again")
    kinds = open(log).read(); os.remove(log)
    reads = {}                                               # a POKE by video frames becomes one by pad reads (pc/src/main.c, RPOKE): number of the POKE -> reads
    if os.path.exists(log + ".pokes"):
        reads = dict(map(int, l.split()) for l in open(log + ".pokes")); os.remove(log + ".pokes")
    lines = open(src).read().splitlines(); out = []; n = 0; poke = 0
    for l in lines:
        if l.startswith("POKE "):
            if poke in reads: out.append("RPOKE %d %s" % (reads[poke], l.split(None, 2)[2]))      # never applied: left out, as in the play
            poke += 1
        elif l.startswith("J "):
            if n >= len(kinds) or kinds[n] == "p": out.append(l)
            n += 1
        else: out.append(l)
    open(tmp, "w").write("\n".join(out) + "\n")
    code, again, err = _play(exe, tmp, REPLAY_PADS="1")
    if code or again != right: raise RuntimeError("%s: the original's code does not play the copy without accidental reads like the replay (%d of %d reads were accidents) %s" % (name, kinds.count("s"), len(kinds), err))
    os.replace(tmp, dst); return dst
if __name__ == "__main__":
    exe = os.path.abspath(sys.argv[1])
    for n in sys.argv[2:]:
        try:
            p = pads(exe, n); a, b = (sum(l.startswith("J ") for l in open(q)) for q in (os.path.join(game.ROOT, "build/lockstep/%s_1.replay" % n), p)); print("%-16s %6d reads, %5d of them accidents" % (n, a, a - b))
        except RuntimeError as e: print("%-16s FAIL %s" % (n, e))
