#!/usr/bin/env python3
"""The leak check: is anything in a package that must not be passed on?   tools/package_check.py [--rom FILE] [--run 32] package...
                                                                           tools/package_check.py --plant    (test of this script)

For every file inside each package (.tar.gz, .zip; a plain file is looked at as it is) this fails, exit status 1, if
  a. RUN bytes in a row (32 as the kit asks; 64 was asked for and is covered by it) also occur in the ROM. Files are also looked
     at as if their bytes were spread out to 16 or 32 bits (a table of the ROM as C ints). Runs that are blank but for fewer
     than 8 bytes, a few repeated bytes or patterns, or count up or down in even steps are nobody's data and are allowed;
  b. this computer's user name as part of a path, its home path, the project's path or the host's name is inside, or any path
     into somebody's home folder (under /home/, /Users/, C:\\Users\\, /mnt/<letter>/), as text of 8 or of 16 bits a letter;
  c. an email address is inside (the licences of other people's code aside: they name their authors), or the name or address git
     or the system know for this user. tools/package_public_names.txt lists the names the user publishes under; they are no secret;
  d. a file is not on the list of what a package may hold (LIST), or is empty.

What this cannot see: data that was compressed or converted. The translated program is such a case: the game's code as machine
code of the PC has no 32 bytes in common with the ROM and is the game's code all the same. docs/release.md says what follows
from that; package.py therefore names such a package "-translated" and this script says so for each one it meets.

After ../dkc2/packaging/rom_check.py and make_packages.py (same author, MIT), which are after umihara-kawase/packaging."""
import argparse, functools, hashlib, io, os, re, socket, subprocess, sys, tarfile, zipfile, zlib
try:
    import numpy as np
except ImportError:
    np = None

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(HERE)
ROM_SHA1 = "d737e90d91dba8620fd5c2985eb6ff2cda7f23f9"
RUN = 32
BLANK = 8            # fewer bytes than this that differ from the commonest one: as good as blank (zeros between two numbers)
PLAIN = 10           # deflates to this or less: FF 00 FF 00..., 4 4 4 4 5 5 5 5...
BREAKS = 2           # a ramp may break its step this often: 0 2 4 ... 252 255, or 16-bit numbers whose low byte carries (../dkc2 met
                     # SDL2's lookup_7, an exe's relocation table and gcc's constant 1, 2 ... 31, 0)
PIECE = 4 << 20
LIST = r"(dkc3|dkc3_headless|dkc3\.exe|dkc3_headless\.exe|README\.txt|licences/[\w.-]+\.txt)"


# ---------------------------------------------------------------- a. bytes of the ROM
@functools.lru_cache(maxsize=1 << 18)                 # programs are full of the same few runs: zeros, padding
def trivial(run):
    if len(run) - max(map(run.count, set(run))) < BLANK or len(zlib.compress(run, 9)) - 8 <= PLAIN:
        return True
    for k in (1, 2, 4):                               # ramps of bytes, words...: every lane counts in even steps,
        breaks = 0                                    # but for at most BREAKS places in all (a carry, a wrap, a limit)
        for start in range(k):
            lane = run[start::k]
            steps = [(b - a) & 0xFF for a, b in zip(lane, lane[1:])]
            breaks += len(steps) - max(map(steps.count, set(steps)))
        if breaks <= BREAKS:
            return True
    return after_blank(run) or after_blank(run[::-1])


def after_blank(run):
    """4 or more equal bytes, and all that follows counts in even steps without any break: a blank stretch that runs into a ramp, or a ramp
    that ends in one. Met in the Linux programs: zeros, then the 16-bit numbers 0 1 2 ... 31 (a constant of the compiler's); the ROM has
    zeros and then 0 1 2 ... 20 at offset $297FAF (2026-12-25)"""
    same = len(run) - len(run.lstrip(run[:1]))
    for cut in range(4, same + 1):
        rest = run[cut:]
        for k in (1, 2, 4):
            if len(rest) >= 4 * k and all(len({(b - a) & 0xFF for a, b in zip(rest[i::k], rest[i + k::k])}) == 1 for i in range(k)):
                return True
    return False


def sums(data):
    """a 64-bit checksum of each run of RUN bytes (all of them enter it, whatever RUN is)"""
    a = np.frombuffer(data, dtype=np.uint8)
    n = len(a) - RUN + 1
    h = np.zeros(n, dtype=np.uint64)
    for k in range(RUN):
        h *= np.uint64(0x9E3779B97F4A7C15)
        h ^= h >> np.uint64(29)
        h += a[k:k + n].astype(np.uint64)
    return h


class Rom:
    def __init__(self, data):
        self.data = data
        if np is None:
            self.runs = {data[i:i + RUN] for i in range(len(data) - RUN + 1)}
        else:
            self.sums = np.unique(np.concatenate([sums(data[i:i + PIECE + RUN - 1]) for i in range(0, len(data) - RUN + 1, PIECE)]))

    def places(self, data):
        """where a run of data may be one of the ROM, in rising order"""
        if np is None:
            runs = self.runs
            return (i for i in range(len(data) - RUN + 1) if data[i:i + RUN] in runs)
        def some():
            for start in range(0, len(data) - RUN + 1, PIECE):
                h = sums(data[start:start + PIECE + RUN - 1])
                at = np.searchsorted(self.sums, h)
                at[at == len(self.sums)] = 0
                for i in np.nonzero(self.sums[at] == h)[0]:
                    yield start + int(i)
        return some()

    def find(self, data, spread=False):
        """offsets (in data, in the ROM, length) of common runs that count"""
        found, end = [], 0
        for i in self.places(data):
            if i < end:
                continue
            run = bytes(data[i:i + RUN])
            if trivial(run) or spread and len(set(run)) <= 2:
                continue                              # only in the spread-out views, only runs of two values: every 4th byte of machine code (the top
                                                      # bytes of jump distances are 00 or FF: ../dkc2) and of a table of the program's own addresses
                                                      # (the 4th byte of each is 00 or 01; dkc3 translated, .data.rel.ro, met a striped stretch of
                                                      # the ROM at $33AC31, 2026-12-25). 32 such bytes are 32 bits: nobody's table
            at = self.data.find(run)
            if at < 0:                                # two runs with one checksum
                continue
            end = i + RUN
            while end < len(data) and data[i:end + 1] == self.data[at:at + end + 1 - i]:
                end += 1
            found.append((i, at, end - i))
        return found


def views(data):
    yield "", data
    for phase in range(2):
        yield " (every 2nd byte from %d)" % phase, data[phase::2]
    for phase in range(4):
        yield " (every 4th byte from %d)" % phase, data[phase::4]
    for phase in range(0, 4, 2):
        n = len(data[phase + 1::4])
        words = bytearray(2 * n)
        words[0::2], words[1::2] = data[phase::4][:n], data[phase + 1::4]
        yield " (every 2nd word from %d)" % phase, bytes(words)


def rom_bytes(rom, name, data):
    out = []
    for how, view in views(data):
        if len(view) >= RUN:
            for a, b, n in rom.find(view, spread=bool(how))[:20]:
                out.append("ROM DATA in %s%s: %d bytes at $%X are ROM offset $%X: %s..." % (name, how, n, a, b, view[a:a + 16].hex(" ")))
    return out


# ---------------------------------------------------------------- b. and c. this computer, this person
def private_words():
    user = os.environ.get("USER") or os.path.basename(os.path.expanduser("~"))
    words = {os.path.expanduser("~"), TOP, socket.gethostname(), "home/" + user, "Users/" + user, "Users\\" + user}
    for scope in "--local", "--global", "--system":
        for key in "user.name", "user.email":
            value = subprocess.run(["git", "config", scope, key], cwd=TOP, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout.strip()
            words |= {value, value.split("@")[0]} if "@" in value else {value}
    try:
        import pwd
        words.add(pwd.getpwnam(user).pw_gecos.split(",")[0])
    except (ImportError, KeyError):
        pass
    public = os.path.join(HERE, "package_public_names.txt")
    words -= set(open(public).read().split()) if os.path.exists(public) else set()
    return {w for w in words if len(w) > 3}           # a user name of three letters is part of too many words: it is looked for as home/<name>


PATHS = re.compile(rb"(?:/home/|/Users/|[A-Za-z]:\\Users\\|/mnt/[a-z]/)[A-Za-z0-9_.-]+")           # somebody's folder, whoever it is
WIDE = re.compile(rb"(?:[\x20-\x7e]\x00){6,}")
EMAIL = re.compile(rb"[A-Za-z0-9][A-Za-z0-9._%+-]*@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}(?![A-Za-z0-9])")


def private(name, data, words):
    out = []
    low = data.lower()
    for word in sorted(words):
        for form in {word.encode(), word.encode("utf-16-le")}:
            if form.lower() in low:
                out.append("PRIVATE in %s: it mentions this computer or its user (%d letters, beginning %s...)" % (name, len(word), word[:2]))
                break
    wide = b"\n".join(w.replace(b"\0", b"") for w in WIDE.findall(data))      # text as Windows keeps it, 16 bits a letter
    found = PATHS.search(data) or PATHS.search(wide)
    if found:
        out.append("PATH in %s: a path of somebody's computer: %s" % (name, found.group().decode(errors="replace")))
    if not name.startswith("licences/"):              # other people's licences name their authors
        found = EMAIL.search(data) or EMAIL.search(wide)
        if found:
            out.append("EMAIL in %s: %s" % (name, found.group().decode(errors="replace")))
    return out


# ---------------------------------------------------------------- packages
def contents(path):
    """(name inside without the top folder, bytes)"""
    if path.endswith(".zip"):
        with zipfile.ZipFile(path) as z:
            for n in z.namelist():
                if not n.endswith("/"):
                    yield n.split("/", 1)[-1], z.read(n)
    elif path.endswith((".tar.gz", ".tgz")):
        with tarfile.open(path) as t:
            for m in t:
                if m.isfile():
                    yield m.name.split("/", 1)[-1], t.extractfile(m).read()
                elif not m.isdir():
                    yield m.name.split("/", 1)[-1], b""        # a link or a device: reported as empty, so refused
    else:
        yield os.path.basename(path), open(path, "rb").read()


def check_files(rom, files, words=None, listed=True, tell=print):
    """files: name -> bytes. True if nothing was found."""
    words = private_words() if words is None else words
    found = []
    for name, data in sorted(files.items()):
        if listed and not re.fullmatch(LIST, name):
            found.append("NOT ON THE LIST: %s does not belong into a package" % name)
        if not data.strip():
            found.append("EMPTY: %s" % name)
        found += private(name, data, words)
        found += rom_bytes(rom, name, data)
    for line in found:
        tell(line)
    return not found


def check(rom, path, tell=print):
    files = dict(contents(path))
    ok = check_files(rom, files, listed=path.endswith((".zip", ".tar.gz", ".tgz")), tell=tell)
    if "translated" in os.path.basename(path):
        tell("NOTE %s: this package's programs hold the game's code translated to machine code; no check of bytes can see that "
             "(docs/release.md, \"The game's code\")" % os.path.basename(path))
    tell("%s: %d files, %d bytes inside: %s" % (os.path.basename(path), len(files), sum(map(len, files.values())), "nothing found" if ok else "FOUND, see above"))
    return ok


def load_rom(path):
    if not os.path.exists(path):
        sys.exit("no ROM at %s, so it cannot be checked that the packages contain nothing of it" % path)
    data = open(path, "rb").read()
    if hashlib.sha1(data).hexdigest() != ROM_SHA1:
        sys.exit("%s is not the ROM (SHA-1 %s)" % (path, ROM_SHA1))
    return data


def plant(rom_data):
    """one spoiled file of each kind; every one must be found, and the clean one must not"""
    rom = Rom(rom_data)
    at = next(i for i in range(0x200000, len(rom_data), 97) if not trivial(rom_data[i:i + RUN]) and not trivial(rom_data[i + 8:i + 8 + RUN]))
    user = os.environ.get("USER") or os.path.basename(os.path.expanduser("~"))
    clean = b"A program for playing the game from your own ROM.\n" * 20
    spread = bytearray(4 * (RUN + 8))
    spread[0::4] = rom_data[at:at + RUN + 8]
    words = private_words()
    address = [w for w in words if "@" in w]
    cases = [
        ("clean file", "README.txt", clean, True),
        ("%d bytes of the ROM in the README" % (RUN + 8), "README.txt", clean + rom_data[at:at + RUN + 8], False),
        ("%d bytes of the ROM, one in each 32-bit number, in a program" % (RUN + 8), "dkc3", clean + bytes(spread), False),
        ("%d bytes of the ROM (one short of a run)" % (RUN - 1), "README.txt", clean + rom_data[at:at + RUN - 1] + b"\n", True),
        ("12 zeros, then 16-bit numbers that count up (the ROM has such a run, too: nobody's data)", "dkc3", clean + bytes(12) + b"".join(bytes([i, 0]) for i in range(1, 40)), True),
        ("8 zeros, then 32 bytes of the ROM", "dkc3", clean + bytes(8) + rom_data[at:at + RUN], False),
        ("a table of addresses whose 4th bytes are the ROM's stripe of 00 and 01 at $33AC31 (chance: two values only)", "dkc3",
         clean + b"".join(bytes([0x40, 0x82, 0xE9, v]) for v in rom_data[0x33AC31:0x33AC31 + 37]), True),
        ("this computer's home path in a program", "dkc3", clean + os.path.expanduser("~").encode() + b"/x.c", False),
        ("the user name in a Windows path, 16 bits a letter", "dkc3.exe", clean + ("C:\\Users\\%s\\x" % user).encode("utf-16-le"), False),
        ("the project's path in a program", "dkc3_headless", clean + (TOP + "/pc/src/main.c").encode(), False),
        ("the host's name in the README", "README.txt", clean + socket.gethostname().encode(), False),
        ("an email address in the README", "README.txt", clean + b"Questions to someone" + b"@" + b"example.org\n", False),
        ("an email address in a licence (allowed: licences name their authors)", "licences/SDL2.txt", clean + b"someone" + b"@" + b"example.org\n", True),
        ("a file that is not on the list", "notes/todo.txt", clean, False),
        ("an empty file", "licences/SDL2.txt", b"", False),
    ]
    if address:
        cases.append(("the address git knows for this user, in a licence", "licences/own.txt", clean + address[0].encode(), False))
        before = address[0].split("@")[0]                 # allowed if it is a name the user publishes under (package_public_names.txt)
        cases.append(("the name before the @ of that address, in the README", "README.txt", clean + before.encode(), before not in words))
    else:
        print("git knows no address for this user: that plant is left out")
    wrong = 0
    for what, name, data, good in cases:
        said = []
        ok = check_files(rom, {name: data}, words=words, tell=said.append)
        verdict = "as it should be" if ok == good else "WRONG"
        wrong += ok != good
        print("PLANTED %s: %s (%s)" % (what, "passes" if ok else "FAILS", verdict))
        for line in said:
            print("    " + re.sub(r"(/home/|Users.)[A-Za-z0-9_.-]+", r"\1<cut>", line)[:170])
    print("plants: %d of %d as they should be" % (len(cases) - wrong, len(cases)))
    return not wrong


def main():
    global RUN
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom", default=os.path.join(TOP, "baserom/game.sfc"))
    ap.add_argument("--run", type=int, default=RUN, help="bytes in a row that count (32)")
    ap.add_argument("--plant", action="store_true", help="test of this script: spoiled files of each kind must fail")
    ap.add_argument("packages", nargs="*")
    a = ap.parse_args()
    RUN = a.run
    data = load_rom(a.rom)
    if a.plant:
        sys.exit(0 if plant(data) else 1)
    if not a.packages:
        sys.exit(__doc__)
    rom = Rom(data)
    good = True
    for p in a.packages:
        good &= check(rom, p)
    print("leak check: %s" % ("nothing found" if good else "FAILED"))
    sys.exit(0 if good else 1)


if __name__ == "__main__":
    main()
