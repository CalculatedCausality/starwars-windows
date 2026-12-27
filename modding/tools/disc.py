import sys,struct,hashlib
img,out=sys.argv[1:]
f=open(img,'rb')
def sec(n,cnt=1):
    r=b''
    for i in range(n,n+cnt):
        f.seek(i*2352); s=f.read(2352); r+=s[24:24+2048] if s[15]==2 else s[16:16+2048]
    return r
f.seek(16*2352); print('raw',f.read(24).hex())
p=sec(16); print(p[:8],p[8:40],p[40:72],'vol sectors',struct.unpack('<I',p[80:84])[0],'pub',p[318:446].strip(),'date',p[813:830])
print('license',sec(4)[:80])
def walk(l,n,path,d=0):
    b=sec(l,(n+2047)//2048); o=0; k=0
    while o<len(b):
        L=b[o]
        if L==0:
            o=(o//2048+1)*2048; continue
        r=b[o:o+L]; e,s=struct.unpack('<I',r[2:6])[0],struct.unpack('<I',r[10:14])[0]; nm=r[33:33+r[32]]
        if nm not in(b'\0',b'\1'):
            name=nm.decode('latin1'); print(f'{path}{name}  lba={e} size={s} dir={bool(r[25]&2)}')
            if r[25]&2 and d<8: walk(e,s,path+name+'/',d+1)
            base=name.split(';')[0]
            if s<4_000_000 and d==0 and not r[25]&2 and (base=='SYSTEM.CNF' or base.startswith(('SLES','SCES','PSX')) or base.endswith('.EXE')):
                assert '/' not in base and '..' not in base
                data=sec(e,(s+2047)//2048)[:s]; open(out+'/'+base,'wb').write(data); print('  saved',hashlib.sha256(data).hexdigest(),data[:80])
        o+=L
r=p[156:190]; walk(struct.unpack('<I',r[2:6])[0],struct.unpack('<I',r[10:14])[0],'/')
