import sys; src=open(r'C:\Users\mauco\Documents\GitHub\starwars-windows\game\test\drive.py').read().split("a=sys.argv[1:]")[0]; exec(src); import struct
r=bytes.fromhex(json.loads(cmd('read_ram',addr='0x8008afec',len=0x130*24))['hex'])
for i in range(24):
    q=r[0x130*i:]; f=struct.unpack('<128h',q[:256]); rec=struct.unpack('<I',q[4:8])[0]
    if rec>>28==8: print(i,'id',f[6],'script',f[0]&255,'record',hex(rec),'pos',f[0x40:0x43])
