"""Step-by-step driver for the test build (Windows Python). State lives in the running game.
drive.py start [exe args...] | drive.py stop | drive.py word word ...
words: button[:frames]  N (seconds)  s:NAME (screenshot)  r:ADDR:LEN  w:ADDR:HEX  save:N  load:N  cmd:JSON  frame"""
import subprocess,socket,json,time,os,sys
R=r'C:\Users\mauco\Documents\GitHub\starwars-windows\game'; B=R+r'\build-tools\build-test'; T=R+r'\test'; EXE='Star_Wars_Episode_I__The_Phantom_Menace_Recompiled.exe'
def cmd(c,**k):
    s=socket.create_connection(('127.0.0.1',4370),timeout=30); s.sendall((json.dumps(dict(id=1,cmd=c,**k))+'\n').encode()); b=b''
    while not b.endswith(b'\n'):
        x=s.recv(1<<16)
        if not x: break
        b+=x
    s.close(); return b.decode('utf8','replace').strip()
BTN=dict(start=0xFFF7,select=0xFFFE,x=0xBFFF,o=0xDFFF,sq=0x7FFF,tri=0xEFFF,up=0xFFEF,right=0xFFDF,down=0xFFBF,left=0xFF7F,l1=0xFBFF,r1=0xF7FF,l2=0xFEFF,r2=0xFDFF,none=0xFFFF)
a=sys.argv[1:]
if a[0]=='start':
    os.makedirs(T+r'\saves',exist_ok=True); log=open(T+r'\run.log','wb'); env=dict(os.environ,PSX_NO_LAUNCHER='1')
    extra=a[1:] or ['--headless-opengl','--renderer','opengl']
    p=subprocess.Popen([B+'\\'+EXE,'--no-launcher','--game',B+r'\game.toml','--disc',R+r'\disc\Star Wars - Episode I - The Phantom Menace (Europe).cue','--memcard-dir',T+r'\saves','--debug-port','4370',*extra],cwd=B,env=env,stdout=log,stderr=log,stdin=subprocess.DEVNULL,creationflags=0x08000000|0x200|0x4000,close_fds=True)
    import ctypes; ctypes.windll.kernel32.SetProcessAffinityMask.argtypes=[ctypes.c_void_p,ctypes.c_size_t]; ctypes.windll.kernel32.SetProcessAffinityMask(int(p._handle),0xFFF)  # fast cores: Windows parks hidden programs on slow ones
    for i in range(60):
        time.sleep(.5)
        try: print(p.pid,cmd('ping')); break
        except OSError: pass
elif a[0]=='stop': subprocess.run(['taskkill','/F','/IM',EXE])
else:
    for w in a:
        k,_,f=w.partition(':')
        if w.startswith('cmd:'): q=json.loads(f); print(cmd(q.pop('cmd'),**q)[:3000])
        elif k=='s': r=cmd('screenshot',path='C:/Users/mauco/Documents/GitHub/starwars-windows/game/test/'+f+'.png'); print(f,'ok' if '"ok":true' in r else r)
        elif k=='r': x,n=f.split(':'); print(cmd('read_ram',addr=x,len=int(n)))
        elif k=='w': x,h=f.split(':'); print([cmd("write_ram",addr=hex(int(x,16)+i),val=h[2*i:2*i+2]) for i in range(len(h)//2)][-1])
        elif k in('save','load'): print(cmd('savestate',op=k,slot=int(f)))
        elif k=='frame': print(cmd('frame'))
        elif k in BTN: n=int(f or 6); cmd('press',buttons=BTN[k],frames=n); time.sleep(n/50+.15)
        else: time.sleep(float(k))
