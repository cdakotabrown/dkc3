#!/bin/sh
# Who enters the routines that animation scripts name (area anims), in one plain play with that area's C in place.
# Usage: tools/anim_watch.sh <name> [ENV=value ...] [replay file]     e.g. tools/anim_watch.sh level58 LEVEL=58 SEED=1 RIGHT=1 FRAMES=3400
#        tools/anim_watch.sh -r <scenario>                             the replay build/lockstep/<scenario>_1.replay (through tools/pads.py)
# First, once: make pc PCB=build/anims-watch AREA=anims PC_DEFS=-DANIMS_WATCH   (c/anims.h then prints a line for each entry)
# Result: build/anims-watch/out/<name>.txt: count, address, type of the object in X, its animation, type of the object being run. tools/anim_map.py adds them up.
cd "$(dirname "$0")/.." || exit 1
if [ "$1" = -r ]; then
  f=$(python3 -c "
import sys; sys.path.insert(0,'tools')
from pads import pads
print(pads('build/anims-watch/dkc3_headless','$2'))") || exit 1
  set -- "replay_$2" FRAMES=99999 REPLAY_PADS=1 "$f"
fi
name=$1; shift
mkdir -p build/anims-watch/out
envs=""; file=""
for a in "$@"; do case "$a" in *=*) envs="$envs $a";; *) file="$a";; esac; done
env NATIVE=1 "NATIVE_ONLY=anims*" SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy $envs timeout 600 nice build/anims-watch/dkc3_headless --enhanced baserom/game.sfc $file 2>&1 >/dev/null \
  | awk '$1=="AW"{c[$2" "$3" "$4" "$5]++} $1!="AW"{print "#", $0} END{for(k in c) print c[k], k}' | sort -k2 > build/anims-watch/out/$name.txt
echo "$name $(grep -vc '^#' build/anims-watch/out/$name.txt) kinds of entry, other lines: $(grep -c '^#' build/anims-watch/out/$name.txt)"
