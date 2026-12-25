"""tools/show.py BANK FROM TO: lines of src/bank<BANK>.s between two addresses. Lines ending in ? never ran."""
import os
import sys,re
b=sys.argv[1]; a=int(sys.argv[2],16); e=int(sys.argv[3],16); on=False; buf=[]
for l in open(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),'src/bank%s.s'%b)):
    m=re.search(r'; ([0-9A-F]{6})',l)
    if not m:
        buf.append(l.rstrip()); continue
    ad=int(m.group(1),16)
    if a<=ad<=e:
        for x in buf:
            if x and not x.startswith(('    .a','    .i')): print(x)
        print(re.sub(r'\s+;',' ;',l.rstrip()).strip())
    buf=[]
