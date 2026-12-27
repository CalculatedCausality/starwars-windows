import subprocess,socket,json,time,os,sys
R=r'C:\PhantomMenace'; B=R+r'\build-tools\build-test'; T=R+r'\test'
env=dict(os.environ,PSX_NO_LAUNCHER='1',PATH=R+r'\build-tools\tc\bin;'+os.environ['PATH'])
log=open(T+r'\run.log','wb')
p=subprocess.Popen([B+r'\Star_Wars_Episode_I__The_Phantom_Menace_Recompiled.exe','--no-launcher',*(['--headless-opengl','--renderer','opengl'] if os.environ.get('GL') else ['--headless']),'--game',B+r'\game.toml','--disc',R+r'\disc\Star Wars - Episode I - The Phantom Menace (Europe).cue','--memcard-dir',T+r'\saves','--debug-port','4370'],cwd=B,env=env,stdout=log,stderr=log,creationflags=0x08000000|0x4000)
n=0
def cmd(c,**k):
    global n; n+=1
    s=socket.create_connection(('127.0.0.1',4370),timeout=20); s.sendall((json.dumps(dict(id=n,cmd=c,**k))+'\n').encode())
    b=b''
    while not b.endswith(b'\n'):
        x=s.recv(65536)
        if not x: break
        b+=x
    s.close(); return b.decode('utf8','replace')[:400].strip()
BTN=dict(start=0xFFF7,x=0xBFFF,o=0xDFFF,sq=0x7FFF,tri=0xEFFF,up=0xFFEF,right=0xFFDF,down=0xFFBF,left=0xFF7F)
# script words: a button name presses it for 8 frames, a number waits that many seconds, "s" takes a picture
k=0
try:
    for w in sys.argv[1:]:
        if p.poll() is not None: print('EXITED',hex(p.returncode&0xffffffff)); break
        w,_,f=w.partition(':')
        if w=='s': print(k,cmd('screenshot',path=T+rf'\m{k:02}.png')[-90:],flush=True); k+=1
        elif w=='pad': print(cmd('pad_status'))
        elif w=='frame': print(cmd('frame'))
        elif w in BTN: r=cmd('press',buttons=BTN[w],frames=int(f or 8)); print(w,r[:80]) if '"ok":true' not in r else None; time.sleep(.6)
        else: time.sleep(float(w))
    print('frame',cmd('frame'))
finally:
    if p.poll() is None: p.kill()
