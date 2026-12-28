import sys; src=open(r'C:\Users\mauco\Documents\GitHub\starwars-windows\game\test\drive.py').read().split("a=sys.argv[1:]")[0]; exec(src)
out=b''
for a in range(0x80010000,0x80200000,2048): out+=bytes.fromhex(json.loads(cmd('read_ram',addr=hex(a),len=2048))['hex'])
open('C:/Users/mauco/Documents/GitHub/starwars-windows/game/test/'+sys.argv[1],'wb').write(out); print(len(out))
