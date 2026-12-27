"""Disassembly helpers. usage: dis.py EXE refs ADDR | dis.py EXE at ADDR COUNT"""
import sys,struct
from capstone import *
d=open(sys.argv[1],'rb').read(); B=0x80010000-0x800; md=Cs(CS_ARCH_MIPS,CS_MODE_MIPS32|CS_MODE_LITTLE_ENDIAN); md.skipdata=True
w=lambda a:struct.unpack('<I',d[a-B:a-B+4])[0]
def show(a,n,mark=None):
    for i in md.disasm(d[a-B:a-B+4*n],a): print(('>' if i.address==mark else ' '),hex(i.address),i.mnemonic,i.op_str)
if sys.argv[2]=='at': show(int(sys.argv[3],16),int(sys.argv[4]))
else:
    t=int(sys.argv[3],16); lo=t&0xffff; hi=((t+0x8000)>>16)&0xffff; ctx=int(sys.argv[4]) if len(sys.argv)>4 else 4
    for a in range(0x80010000,0x80086000,4):
        x=w(a)
        if x&0xffff==lo and (x>>26) in(8,9,13,32,33,34,35,36,37,38,40,41,42,43,46):
            r=(x>>21)&31
            for k in range(1,14):
                y=w(a-4*k) if a-4*k>=0x80010000 else 0
                if y>>26==15 and (y>>16)&31==r and y&0xffff==hi: print('--'); show(a-4*ctx,2*ctx+1,a); break
