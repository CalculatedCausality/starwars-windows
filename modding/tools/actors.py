"""List live characters in a RAM dump. usage: actors.py DUMP LEVEL"""
import sys,struct
r=open(sys.argv[1],'rb').read(); b=open(f'extracted/{sys.argv[2]}.LVL','rb').read(); B=0x80010000
u=lambda a:struct.unpack('<I',r[a-B:a-B+4])[0]; ok=lambda a:B<=a<B+len(r)-0x200 and a%4==0
h=struct.unpack('<110I',b[:440]); P=struct.unpack(f'<{h[8]}I',b[h[9]:h[9]+4*h[8]])
key={}   # script code bytes -> script index
for i,q in enumerate(P): key[b[q+12:q+44]]=i; 
loc={}
for k,i in key.items():
    j=r.find(k)
    if j>=0: loc[B+j-12]=i
print(len(loc),'of',len(P),'scripts found in memory')
out=[]
for a in range(B,B+len(r)-0x200,4):
    s=u(a+0x10)
    if s in loc:
        t=u(a+0x14)
        if t==0 or s<=t<s+0x3000:
            out.append((a,loc[s])); 
for a,i in out:
    f=struct.unpack('<128h',r[a-B:a-B+256]); print(hex(a),'type',f[6],'script',i,'label',b[P[i]+14:P[i]+16],'pos',f[0x40:0x44],'raw',[hex(x&0xffff) for x in f[:24]])
print(len(out))
