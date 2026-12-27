"""Split FILE.003 (movies) into raw-sector STR files. Read-only on the disc image.
usage: movies.py IMAGE.bin OUTDIR"""
import sys,struct,os
f=open(sys.argv[1],'rb'); out=sys.argv[2]; S,N=164563,220948480//2048
segs=[]; last=None; start=S
for i in range(S,S+N):
    f.seek(i*2352); h=f.read(24+32)
    if h[24:28]==b'\x60\x01\x01\x80':
        fr=struct.unpack('<I',h[32:36])[0]; w,hh=struct.unpack('<HH',h[40:44])
        if last is None or fr<last: segs.append([i,i,fr,w,hh])
        segs[-1][1]=i; segs[-1][2]=max(segs[-1][2],fr); last=fr
for k,(a,b,fr,w,h) in enumerate(segs):
    e=segs[k+1][0] if k+1<len(segs) else b+1
    print(k,'sector',a,'sectors',e-a,'frames',fr,f'{w}x{h}')
    f.seek(a*2352); open(f'{out}/movie{k:02}.str','wb').write(f.read((e-a)*2352))
