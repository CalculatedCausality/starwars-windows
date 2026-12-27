"""List every placed character. usage: characters.py EXTRACTED LEVEL   (imported by build_pack.py)
Actor record: s16 @6 health, u8 @0x40 script, u8 @0x41 model, s16[3] @0x44 position, u16 @0x62 waypoint count, then 8 bytes a waypoint."""
import sys,struct
def actors(b):
    h=struct.unpack('<110I',b[:440]); u=lambda n,o:struct.unpack(f'<{n}I',b[o:o+4*n])
    M=[b[q:b.index(0,q)].decode('latin1')[:-4] for q in u(h[6],h[7])]; S=u(h[8],h[9]); out=[]
    for i,q in enumerate(u(h[83],h[84])):
        s,m=b[q+0x40],b[q+0x41]; n=struct.unpack('<H',b[q+0x62:q+0x64])[0]
        out.append(dict(id=i,at=q,flags=struct.unpack('<I',b[q:q+4])[0],health=struct.unpack('<h',b[q+6:q+8])[0],script=s,label=(b[S[s]+14:S[s]+16].decode('latin1') if s<len(S) else '?'),model=m,name=M[m] if m<len(M) else '?',pos=struct.unpack('<3h',b[q+0x44:q+0x4a]),way=n))
    return out
if __name__=='__main__':
    for a in actors(open(f'{sys.argv[1]}/{sys.argv[2]}.LVL','rb').read()): print(a['id'],a['name'],'hp',a['health'],'script',a['script'],a['label'],a['pos'],'way',a['way'],hex(a['flags']))
