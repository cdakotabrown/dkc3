#!/usr/bin/env python3
"""The table of docs/anims.md: for each routine of c/anims_*.c the commands and animations that name it (tools/anim_sweep.py), who entered it
in play (the files of tools/anim_watch.sh) and what the comparison said.
Usage: tools/anim_map.py [--watch build/anims-watch/out] [--list] <output of tools/ccheck.py anims -v> ...      -> markdown on stdout, sums on stderr
Several ccheck outputs are added up: FAIL if any, else the best of PASS, WEAK, FORCED, THIN, NODATA. --list: instead of the table, one line for each
routine that no play entered, with the animations that name it and the kinds and levels they probably belong to (tools/anim_where.py).
Plays whose name has an_visit or an_animal count as "Kong placed" (its place is written), an_kong as "planted" (the animation is written)."""
import collections, glob, os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game, anim_where
os.chdir(game.ROOT)
args = sys.argv[1:]; watch = "build/anims-watch/out"; listing = False
if "--watch" in args: i = args.index("--watch"); watch = args[i + 1]; del args[i:i + 2]
if "--list" in args: args.remove("--list"); listing = True
FILES = ["walk", "kong", "carry", "hurt", "animals", "things", "enemies", "scenes", "steps"]
nat, files = {}, collections.OrderedDict()
for f in FILES:
    if not os.path.exists("c/anims_%s.c" % f): continue
    for l in open("c/anims_%s.c" % f):
        m = re.match(r"NATIVE\(0x([0-9A-F]{6}), *([a-z_0-9]+)", l)
        if m: nat[int(m.group(1), 16)] = m.group(2); files.setdefault(f, []).append(int(m.group(1), 16))
sweep = {}
for l in subprocess.run([sys.executable, "tools/anim_sweep.py"], capture_output=True, text=True, check=True).stdout.splitlines():
    a, rest = l.split(" ", 1); sweep[0xB90000 | int(a, 16)] = rest.strip()
def animations(rest): return sorted({int(re.sub(r"\(.*", "", y), 16) for part in rest.split("; ") for y in part.split(": ", 1)[1].split()})
def short(rest):
    out = []
    for part in rest.split("; "):
        c, ans = part.split(": ", 1); seen = []
        for x in ans.split():
            if x not in seen: seen.append(x)
        if len(seen) > 10: seen = seen[:10] + ["... (%d)" % len(set(ans.split()))]
        out.append(c + " " + " ".join(seen))
    return "; ".join(out)
lab = {}
for f in glob.glob("cfg/labels.d/*.txt"):
    for l in open(f):
        p = l.split()
        if len(p) >= 2 and re.fullmatch(r"[0-9A-Fa-f]{6}", p[0]): lab[int(p[0], 16)] = p[1]
tname = {}
for l in subprocess.run([sys.executable, "tools/objtypes.py"], capture_output=True, text=True).stdout.splitlines():
    p = l.split()
    if len(p) >= 2 and p[1].startswith("$") and re.fullmatch(r"[0-9A-F]{3}", p[0]): tname[int(p[0], 16)] = lab.get(int(p[1][1:], 16))
tname.update({0x22C: "Kong 1", 0x230: "Kong 2"})
cls = lambda f: "planted" if "an_kong" in f else "placed" if "an_visit" in f or "an_animal" in f else "play"
calls = {c: collections.Counter() for c in ("play", "placed", "planted")}; by = {c: collections.defaultdict(collections.Counter) for c in calls}; plays = 0
for f in glob.glob(watch + "/*.txt"):
    plays += 1
    for l in open(f):
        if l.startswith("#"): continue
        n, a, t, an, run = l.split(); a = int(a, 16); calls[cls(f)][a] += int(n); by[cls(f)][a][int(t, 16)] += int(n)
order = ["FAIL", "PASS", "WEAK", "FORCED", "THIN", "NODATA"]; best = {}; real = collections.Counter()
for f in args:
    for l in open(f):
        m = re.match(r"(PASS|FORCED|THIN|WEAK|FAIL|NODATA) +\S+ \$([0-9A-F]{6}) \w+: (\d+) calls, (\d+) compared", l)
        if not m: continue
        a = int(m.group(2), 16)
        if a not in best or order.index(m.group(1)) < order.index(best[a]): best[a] = m.group(1)
        real[a] += int(m.group(4))
def who(c, a):
    top = by[c][a].most_common(4)
    return "%d: %s" % (calls[c][a], ", ".join(tname.get(t) or "$%03X" % t for t, n in top)) + (" and %d more" % (len(by[c][a]) - 4) if len(by[c][a]) > 4 else "")
def entered(a):
    parts = [who("play", a)] if calls["play"][a] else []
    if calls["placed"][a]: parts.append("Kong placed: " + who("placed", a))
    if calls["planted"][a]: parts.append("planted: %d" % calls["planted"][a])
    return "; ".join(parts) or "not entered"
if listing:
    K = anim_where.kinds()
    for a in sorted(nat):
        if calls["play"][a] or calls["placed"][a] or real[a]: continue
        if a not in sweep: print("$%06X %s: no script names it" % (a, nat[a])); continue
        own = []
        for an in animations(sweep[a]):
            if an < 0x10E: own.append("%X: a Kong's" % an); continue
            first, ks = anim_where.owners(an, K)
            if first is None or an - first > 12: own.append("%X: no kind of a level's list begins near it" % an)
            else: own.append("%X: types %s, levels %s" % (an, " ".join(sorted({"%03X" % t for k in ks for t in K[k][0]})), " ".join(map(str, sorted({lv for k in ks for lv in K[k][2]})[:8]))))
        print("$%06X %s: %s" % (a, nat[a], "; ".join(own)))
else:
    for f, adds in files.items():
        print("\n### c/anims_%s.c\n| address | name in C | named by (command, animations) | entered in play: by | compared: result, real calls compared |\n|---|---|---|---|---|" % f)
        for a in sorted(adds):
            print("| $%06X | %s | %s | %s | %s |" % (a, nat[a], short(sweep[a]) if a in sweep else "no script; code", entered(a), ("%s %d" % (best[a], real[a])) if a in best else ""))
c = collections.Counter(best.get(a, "not compared") for a in nat)
print("%d plays; %d routines; entered by play %d, only with the Kong placed %d, by nothing %d; compared: %s" % (plays, len(nat), sum(1 for a in nat if calls["play"][a]),
      sum(1 for a in nat if calls["placed"][a] and not calls["play"][a]), sum(1 for a in nat if not calls["play"][a] and not calls["placed"][a]), ", ".join("%d %s" % (n, v) for v, n in c.most_common())), file=sys.stderr)
