"""State of one character. usage: who.py ID"""
import sys,struct; src=open(r'C:\Users\mauco\Documents\GitHub\starwars-windows\game\test\drive.py').read().split("a=sys.argv[1:]")[0]; exec(src)
r=bytes.fromhex(json.loads(cmd('read_ram',addr='0x8008afec',len=0x130*24))['hex'])
for i in range(24):
    q=r[0x130*i:0x130*(i+1)]
    if struct.unpack('<h',q[12:14])[0]==int(sys.argv[1]):
        h=lambda o:struct.unpack('<h',q[o:o+2])[0]
        print('slot',i,hex(0x8008afec+0x130*i),'state',h(0x4a),'vars',[h(0x34+2*k) for k in range(5)],'pos',struct.unpack('<3h',q[0x80:0x86]),'health',h(0x2c) , 'step', h(0x2e))
