import sys,time,json,subprocess
src=open(r'C:\Users\mauco\Documents\GitHub\starwars-windows\game\test\drive.py').read().split("a=sys.argv[1:]")[0]; exec(src)
def lvl(): h=json.loads(cmd('read_ram',addr='0x800b6b30',len=8))['hex']; return int(h[0:2],16),int(h[8:10],16)
def wb(a,v): cmd('write_ram',addr=hex(a),val='%02x'%v)
def shot(n): return '"ok":true' in cmd('screenshot',path=f'C:/Users/mauco/Documents/GitHub/starwars-windows/game/test/{n}.png')
def fr(): return json.loads(cmd('frame'))['frame']
a,b=int(sys.argv[1]),int(sys.argv[2])
for n in range(a,b+1):
    cur,st=lvl()
    if cur!=n: wb(0x800b6b30,n-1); wb(0x800b6b34,3)
    t=time.time(); ok=False
    while time.time()-t<150:
        time.sleep(1.0); c,s=lvl()
        if c==n and s==2: ok=True; break
        cmd('press',buttons=0xBFFF,frames=5)
    t1=time.time()-t; time.sleep(6)
    for k in range(5): cmd('press',buttons=0xBFFF,frames=5); time.sleep(1.2)
    shot(f'L{n:02}a'); cmd('press',buttons=0xFFEF,frames=60); time.sleep(3); f0=fr(); time.sleep(4); f1=fr(); shot(f'L{n:02}b')
    print(n,'loaded' if ok else 'NOT LOADED','%.0fs'%t1,'level/state',lvl(),'fps %.1f'%((f1-f0)/4),flush=True); 
    h=json.loads(cmd('read_ram',addr='0x80088a78',len=4))['hex']; print('   level ends at 0x'+''.join(reversed([h[i:i+2] for i in range(0,8,2)])))
