"""List and extract FILE.000 members from the European disc. Read-only on the disc image.
usage: extract.py IMAGE.bin SLES_020.34 OUTDIR"""
import sys,struct,re,os
img,exe,out=sys.argv[1:]
d=open(exe,'rb').read(); f=open(img,'rb')
bcd=lambda b:(b>>4)*10+(b&15)
def entry(o):
    m,s,fr,_,n=struct.unpack('<4BI',d[o:o+8]); return ((bcd(m)*60+bcd(s))*75+bcd(fr)-150,n,d[o+8:o+24])
ok=re.compile(rb'[A-Z0-9_]{1,12}\.[A-Z]{3}\0+$',re.I)
hits=[o for o in range(0x800,len(d)-24,4) if ok.match(d[o+8:o+24])]
start=next(o for o in hits if o+24 in hits and o+48 in hits); o=start; rows=[]
while ok.match(d[o+8:o+24]):
    l,n,nm=entry(o); rows.append((nm.rstrip(b'\0').decode(),l,n)); o+=24
print(f'table at {0x80010000+start-0x800:#x}, {len(rows)} files')
for nm,l,n in rows:
    b=bytearray()
    for i in range(23+l,23+l+(n+2047)//2048):
        f.seek(i*2352+24); b+=f.read(2048)
    b=bytes(b[:n]); open(os.path.join(out,os.path.basename(nm)),'wb').write(b)
    print(f'{nm:16} sector={l:6} size={n:8} {b[:24].hex(" ",4)}')
