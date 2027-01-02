#!/usr/bin/env python3
"""Checks the player's ROM and puts it where the tools look for it (baserom/game.sfc, which git ignores).

  packaging/take_rom.py [FILE]      without FILE: checks baserom/game.sfc

Wanted is the one version this source was made for: its SHA-1 is in baserom/game.sha1. A copier's header of 512 bytes
is taken off. Nothing of the file is printed or kept anywhere else."""
import hashlib, os, sys

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOME = os.path.join(TOP, "baserom", "game.sfc")
SIZE, HEADER = 0x400000, 512


def main():
    wanted = open(os.path.join(TOP, "baserom", "game.sha1")).read().split()[0]
    path = sys.argv[1] if len(sys.argv) > 1 else HOME
    try: data = open(path, "rb").read()
    except OSError as e: sys.exit("build.sh: %s cannot be read (%s)" % (path, e.strerror))
    name = os.path.basename(path)
    if data[:4] in (b"PK\3\4", b"7z\xbc\xaf", b"Rar!"): sys.exit("build.sh: %s is a packed archive: unpack it and give me the .sfc or .smc file inside" % name)
    if len(data) == SIZE + HEADER: data = data[HEADER:]
    if len(data) != SIZE: sys.exit("build.sh: %s is not the ROM: it has %d bytes, the ROM has %d (or %d with a copier's header)" % (name, len(data), SIZE, SIZE + HEADER))
    if hashlib.sha1(data).hexdigest() != wanted:
        sys.exit("build.sh: %s is another version or a changed file. Wanted: Donkey Kong Country 3, USA (English and French), version 1.0, SHA-1 %s" % (name, wanted))
    if os.path.exists(HOME) and open(HOME, "rb").read() == data: return
    if os.path.lexists(HOME): os.remove(HOME)
    with open(HOME + ".new", "wb") as f: f.write(data)
    os.replace(HOME + ".new", HOME)


if __name__ == "__main__":
    main()
