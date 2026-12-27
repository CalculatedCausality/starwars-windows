"""Dump every dialogue line from the levels' own text tables. usage: dialogue.py EXTRACTED OUT.tsv
Level header (u32): [2]=line count, [3]=table offset, [4]=text offset. Table: u16 id, u16 offset into text.
Text entry: one unknown byte, then text ending in NUL; CR is a line break."""
import sys,struct,glob,os
rows=[]; kinds={}
for p in sorted(glob.glob(sys.argv[1]+'/*.LVL')):
    b=open(p,'rb').read(); h=struct.unpack('<6I',b[:24]); n,t,x,end=h[2:6]
    assert x-t==n*4,(p,n,x-t); words=0; prev=-1
    for i in range(n):
        id_,o=struct.unpack('<HH',b[t+4*i:t+4*i+4]); assert id_>prev; prev=id_
        a=x+o; e=b.index(0,a+1); assert e<end
        s=b[a+1:e].decode('latin1'); kinds[b[a]]=kinds.get(b[a],0)+1; words+=len(s.split())
        rows.append((os.path.basename(p),str(id_),hex(a),str(b[a]),s.replace('\r','\\r').replace('\n','\\n')))
    print(os.path.basename(p),n,'lines',words,'words, text block',end-x)
open(sys.argv[2],'w').write('level\tid\toffset\tfirst_byte\ttext\n'+''.join('\t'.join(r)+'\n' for r in rows)); print(len(rows),'total', 'unique',len({r[4] for r in rows}),'first bytes',kinds)
