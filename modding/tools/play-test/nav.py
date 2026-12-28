"""Walk the player to X,Y. usage: nav.py X Y [stop-distance]   (learns which button moves which way, goes round furniture)"""
import sys,time,struct,random; src=open(r'C:\Users\mauco\Documents\GitHub\starwars-windows\game\test\drive.py').read().split("a=sys.argv[1:]")[0]; exec(src)
def rd(a,n): return bytes.fromhex(json.loads(cmd('read_ram',addr=hex(a),len=n))['hex'])
def pos():
    p=struct.unpack('<I',rd(0x8007a7d4,4))[0]; body=struct.unpack('<I',rd(p+0xc,4))[0]; return struct.unpack('<3h',rd(body+0x20,6))
def state(): return struct.unpack('<h',rd(0x8008b3c6,2))[0]
tx,ty=int(sys.argv[1]),int(sys.argv[2]); near=int(sys.argv[3]) if len(sys.argv)>3 else 220
vec={}; blocked={}
def go(d,n=10):
    a=pos(); cmd('press',buttons=BTN[d],frames=n); time.sleep(n/50+.25); b=pos(); return (b[0]-a[0],b[1]-a[1])
t0=time.time()
while time.time()-t0<120:
    x,y,z=pos(); dist=((tx-x)**2+(ty-y)**2)**.5
    if dist<=near or state()!=0: break
    def score(d):
        v=vec.get(d); 
        if v is None: return 1e9
        return (v[0]*(tx-x)+v[1]*(ty-y))/(dist*(abs(v[0])+abs(v[1])+1)) - blocked.get(d,0)
    d=max(['up','left','down','right'],key=lambda d:(score(d),random.random()))
    v=go(d, 6 if dist<400 else 12)
    if abs(v[0])+abs(v[1])<15: blocked[d]=blocked.get(d,0)+1.5; vec.setdefault(d,(0,0))
    else: vec[d]=v; blocked={k:w*.6 for k,w in blocked.items()}
    print(d,pos(),int(dist),flush=True)
print('end',pos(),'state',state())
