"""Live characters. usage: live.py [id]   (finds the list through the game's own pointer)"""
import sys,struct,collections; src=open(r'C:\Users\mauco\Documents\GitHub\starwars-windows\game\test\drive.py').read().split("a=sys.argv[1:]")[0]; exec(src)
def rd(a,n): 
    out=b''
    while len(out)<n: out+=bytes.fromhex(json.loads(cmd('read_ram',addr=hex(a+len(out)),len=min(2048,n-len(out))))['hex'])
    return out
u=lambda b,o=0:struct.unpack('<I',b[o:o+4])[0]
base=u(rd(0x8007a170,4)); r=rd(base,0x130*74+64)
def actor(q):
    if len(q)<0x90: return None
    rec=u(q,4); 
    return rec if 0x80200000<=rec<0x80600000 and u(q,0x10)>>24==0x80 else None
off=max(range(0,64,4),key=lambda o:sum(actor(r[o+0x130*i:o+0x130*(i+1)]) is not None for i in range(72)))
nxt=[r[off+0x130*i:off+0x130*(i+1)] for i in range(72)]
def h(q,o): return struct.unpack('<h',q[o:o+2])[0]
live=[(i,q) for i,q in enumerate(nxt) if actor(q) is not None]
print('list',hex(base),'offset',off,'slots used',len(live))
for i,q in live:
    if len(sys.argv)>1 and str(h(q,12))!=sys.argv[1]: continue
    print(i,'id',h(q,12),'script',q[0],'state',h(q,0x4a),'label',h(q,0x4a),'vars',[h(q,0x34+2*k) for k in range(5)],'health',h(q,0x2c),'pos',struct.unpack('<3h',q[0x80:0x86]))
