#!/usr/bin/env python3
"""Random damage to the asset files, as if a stranger had made them (docs/assets.md, "The checks"): the program's reader and writer (pc/src/assets*.c) built with the address and
undefined-behaviour sanitizers, the rest of the program as it lies in build/pc (make pc first). Python standard library only.

  tools/fuzz_assets.py build                    the program into build/assets/fuzz (gcc or clang)
  tools/fuzz_assets.py run [seconds] [seed]     one or two files of the folder changed in each round (bits, cuts, pieces repeated or taken out, numbers in the .json and .txt files made
                                                large, small, negative; a PNG's parts with their sums right), the list with its own sum put right, so that it is believed
  PLANT=1 before both: the same with a fault in the reader of PNG files (a part may say it is longer than the file): the run must say BAD

Wanted in each round: exit status 0 or 1, no word of a sanitizer, not longer than 60 s. What was BAD is kept in build/assets/fuzz/bad<n>. Last line: fuzz: ... n BAD; exit status 1 if n is not 0."""
import os,random,re,shlex,shutil,subprocess,sys,time,zlib
T=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); O=T+'/build/assets/fuzz'+('_plant' if os.environ.get('PLANT') else ''); os.chdir(T); EXE=O+'/dkc3_asan'
if sys.argv[1:] not in (['build'],) and sys.argv[1:2]!=['run']: sys.exit(__doc__)
if sys.argv[1]=='build':
    shutil.rmtree(O,ignore_errors=True); os.makedirs(O)
    users=[c for c in sorted(os.listdir('pc/src')) if c.startswith('assets') and c.endswith('.c')]
    w=[]
    for u in users: w+=['-W','build/pc/s/pc/src/'+u]
    lines=[shlex.split(l) for l in subprocess.run(['make','-n','pc']+w,capture_output=True,text=True).stdout.splitlines() if ' -o ' in l]
    cmd={l[l.index('-o')+1]:l for l in lines}; swap={}
    shutil.copytree('build/pc/s/pc/src',O+'/src')
    if os.environ.get('PLANT'):                     # a fault for the test of this test: the PNG's parts may say they are longer than the file
        q=O+'/src/assets_png.c'; t=open(q).read(); b='if (n > file.n - at - 8 || file.n - at - 8 - n < 4) assets_fail('; assert t.count(b)==1; open(q,'w').write(t.replace(b,'if (0) assets_fail('))
    for u in users:
        o='build/pc/obj/'+u[:-2]+'.o'; swap[o]=O+'/'+u[:-2]+'.o'
        subprocess.run([swap.get(x,x.replace('build/pc/s/pc/src',O+'/src')) for x in cmd[o]]+['-fsanitize=address,undefined','-fno-sanitize-recover=undefined','-g'],check=True)
    l=cmd['build/pc/dkc3_headless']
    subprocess.run([{**swap,'build/pc/dkc3_headless':EXE}.get(x,x) for x in l]+['-fsanitize=address,undefined'],check=True)
    print('built',len(users),'files of the reader and writer with sanitizers'); sys.exit()
seconds=float(sys.argv[2]) if len(sys.argv)>2 else 60; R=random.Random(int(sys.argv[3]) if len(sys.argv)>3 else 1)
A=O+'/assets'; G=O+'/fresh'
env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0:allocator_may_return_null=1')
def go(*a): return subprocess.run(['nice',EXE,*a],capture_output=True,text=True,errors='replace',timeout=60,env=env)
shutil.rmtree(G,ignore_errors=True); p=go('--import','baserom/game.sfc',G); assert p.returncode==0 and not p.stderr.strip(),p.stderr[-2000:]
shutil.rmtree(A,ignore_errors=True); shutil.copytree(G,A)
p=go('--image',A,O+'/image'); assert p.returncode==0 and not p.stderr.strip(),p.stderr[-2000:]
names=sorted(os.path.relpath(os.path.join(d,f),A) for d,_,fs in os.walk(A) for f in fs)
by={}
for n in names: by.setdefault(n.split('/')[0]+os.path.splitext(n)[1],[]).append(n)
def number(m):
    v=R.choice([0,1,-1,7,255,256,65535,65536,0x7FFFFFFF,0x80000000,0xFFFFFFFF,1<<40,int(m[0])+1,int(m[0])*2,10**30]); return str(v).encode()
def change(name,d):
    b=bytearray(d); k=R.randrange(7)
    if k==0 or not b:
        for _ in range(R.choice([1,1,4,40])):
            if b: b[R.randrange(len(b))]=R.randrange(256)
    elif k==1: del b[R.randrange(len(b)):]
    elif k==2: i=R.randrange(len(b)); j=min(len(b),i+R.randrange(1,400)); b[i:i]=b[i:j]*R.choice([1,2,50])
    elif k==3: i=R.randrange(len(b)); del b[i:i+R.randrange(1,400)]
    elif name.endswith(('.json','.txt')):
        ms=list(re.finditer(rb'-?\d+',b))
        for m in sorted(R.sample(ms,min(len(ms),R.choice([1,1,3]))),key=lambda m:-m.start()): b[m.start():m.end()]=number(m)
    elif name.endswith('.png'):
        at=8; parts=[]
        while at+12<=len(b): n=int.from_bytes(b[at:at+4],'big'); parts.append((at,n)); at+=12+n
        at,n=R.choice(parts)
        if b[at+4:at+8]==b'IDAT' :
            raw=bytearray(zlib.decompress(bytes(b[at+8:at+8+n])))
            kk=R.randrange(3)
            if kk==0: raw=raw[:R.randrange(len(raw))]
            elif kk==1: raw+=bytes(R.randrange(1,100000))
            else:
                for _ in range(20): raw[R.randrange(len(raw))]=R.randrange(256)
            body=zlib.compress(bytes(raw),1)
        else:
            body=bytearray(b[at+8:at+8+n])
            if body: i=R.randrange(min(len(body),8)); body[i]=R.choice([0,1,255,R.randrange(256)])
            body=bytes(body)
        t=bytes(b[at+4:at+8]); b[at:at+12+n]=len(body).to_bytes(4,'big')+t+body+zlib.crc32(t+body).to_bytes(4,'big')
    else:
        for _ in range(8): i=R.randrange(len(b)); b[i]=R.choice([0,255,128,127])
    return bytes(b)
count={0:0,1:0}; bad=0; start=time.time(); rounds=0
while time.time()-start<seconds:
    picked=[R.choice(by[R.choice(sorted(by))]) for _ in range(R.choice([1,1,2]))]
    keep={n:open(A+'/'+n,'rb').read() for n in set(picked)|{'contents.txt'}}
    for n in set(picked):
        new=change(n,keep[n])
        if n=='contents.txt':
            e=new.rfind(b'\nend ')
            if e>0: new=new[:e]+b'\nend %08X\n'%zlib.crc32(new[:e])
        open(A+'/'+n,'wb').write(new)
    try: p=go('--image',A,O+'/image'); said=p.stderr; rc=p.returncode
    except subprocess.TimeoutExpired: said='TIMEOUT'; rc='hangs'
    rounds+=1
    if rc not in (0,1) or 'Sanitizer' in said or 'runtime error' in said:
        bad+=1; d=O+'/bad%d'%bad; os.makedirs(d,exist_ok=True); print('BAD',rc,picked,said[:600].replace('\n',' | '),flush=True)
        for n in set(picked): os.makedirs(os.path.dirname(d+'/'+n) or d,exist_ok=True); shutil.copy(A+'/'+n,d+'/'+n)
        if bad>=10: break
    else: count[rc]+=1
    for n,b in keep.items(): open(A+'/'+n,'wb').write(b)
print('fuzz: %d rounds, %d kinds of files: %d taken, %d refused, %d BAD'%(rounds,len(by),count[0],count[1],bad))
sys.exit(bad!=0)
