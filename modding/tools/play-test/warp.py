"""Place the player at X,Y (test build only). usage: warp.py X Y [shot-name]"""
import sys,time,struct; src=open(r'C:\Users\mauco\Documents\GitHub\starwars-windows\game\test\nav.py').read().split("tx,ty=")[0]; exec(src)
p=struct.unpack('<I',rd(0x8007a7d4,4))[0]; body=struct.unpack('<I',rd(p+0xc,4))[0]
for base,off in [(body,0x18),(body,0x20),(p,0xf8),(p,0x100),(p,0x238)]:
    for i,v in enumerate(struct.pack('<2h',int(sys.argv[1]),int(sys.argv[2]))): cmd("write_ram",addr=hex(base+off+i),val='%02x'%v)
time.sleep(1.5); print('now',pos(),'droid state',state())
cmd('screenshot',path=f'C:/Users/mauco/Documents/GitHub/starwars-windows/game/test/{sys.argv[3] if len(sys.argv)>3 else "wp"}.png')
