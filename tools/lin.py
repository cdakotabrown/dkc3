"""tools/lin.py ADDR N [m8] [x8]: disassembles N instructions from an address, decoded before or not. Run in the project folder."""
import sys; sys.path.insert(0,'tools')
import disasm as D
rom=open('baserom/game.sfc','rb').read()
def dis(addr,m8,x8,n=60,stop=True):
    off=D.rom_off(addr)
    for _ in range(n):
        i=D.decode(rom,off,m8,x8); t=D.branch_target(i)
        print('%06X %-12s %s %-5s %s'%(D.cpu_addr(off),rom[off:off+i.size].hex(' '),i.name,i.mode,'-> %06X'%t if t is not None else '%X'%i.operand if i.size>1 else ''))
        if i.name=='rep': m8,x8=m8 and not i.operand&0x20, x8 and not i.operand&0x10
        if i.name=='sep': m8,x8=m8 or bool(i.operand&0x20), x8 or bool(i.operand&0x10)
        off+=i.size
        if stop and i.name in('rti','stp','rtl','rts','jmp','jml'): break
if __name__=='__main__':
    dis(int(sys.argv[1],16),'m8' in sys.argv,'x8' in sys.argv,int(sys.argv[2]))
