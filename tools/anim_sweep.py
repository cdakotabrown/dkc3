#!/usr/bin/env python3
"""Which routines of bank $B9 do the animation scripts (bank $F9, table $F90100) name: for each routine the commands ($80 wait, $81 question,
$83/$84 call, $85 after each step, $86 call then animation) and the numbers of the animations whose script names it; $84 with its word.
Usage: tools/anim_sweep.py [first last]      addresses in bank $B9, hexadecimal; default A641 BFFF (docs/anims.md)
Every script is read from its start to the next script's start, command after command, also behind jumps and ends."""
import sys
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game
ROM=open(os.path.join(game.ROOT,'baserom/game.sfc'),'rb').read()
b=lambda a:ROM[(0xF90000|a)&0x3FFFFF]; w=lambda a:b(a)|b(a+1)<<8
LEN={0x80:3,0x81:5,0x82:3,0x83:3,0x84:5,0x85:3,0x86:5,0x87:3,0x88:5,0x89:3,0x8A:4,0x8B:4,0x8C:4,0x8D:2,0x8E:3,0x8F:3,0x90:6,0x91:5,0x92:6,0x93:6,0x94:7,0x95:8,0x96:10,0x97:8,0x98:12,0x99:1,0x9A:1}
n=877
first={}
for i in range(n):
    s=w(0x100+4*i)
    if s: first.setdefault(s,[]).append(i)
starts=sorted(first)
ends=starts[1:]+[starts[-1]+400]
found={}
for s,e in zip(starts,ends):
    a=s
    while a<e:
        c=b(a)
        if c<0x80: a+=3; continue
        if c>0x9A: break
        if c in(0x80,0x81,0x83,0x84,0x85,0x86,0x88):
            arg = w(a+3) if c==0x84 else None
            found.setdefault(w(a+1),{}).setdefault(c,[]).append((first[s][0],a,arg))
        a+=LEN[c]
lo,hi=(int(sys.argv[1],16),int(sys.argv[2],16)) if len(sys.argv)>2 else (0xA641,0xBFFF)
for r in sorted(found):
    if not lo<=r<=hi: continue
    print('%04X'%r, '; '.join('$%02X: '%c+' '.join(('%X'%an)+('(A=%X)'%arg if arg is not None else '') for an,a,arg in v) for c,v in sorted(found[r].items())))
