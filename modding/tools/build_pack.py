"""Build the first mod pack. usage: build_pack.py EXTRACTED PACKDIR OUTDIR   (disc itself is never changed)"""
import sys,struct,hashlib,os,shutil
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from characters import actors; from script_compiler import compile_script
ext,pack,out=sys.argv[1:]; DISC='f5fcb2c83ccf2425c393bfc4f132b73f7e8c132aa2919b988d79170ef5d45d6c'
LBA={'FEDSHIP.LVL':23+4389}
LEVELS=[('Trade Federation Ship',0),('Naboo Swamp',1),('Otoh Gunga',2),('Theed Gardens',3),('Queen Amidala Rescue',4),('Mos Espa',5),('Mos Espa Arena',6),('Maul Encounter',7),('Coruscant',8),('Assault on Theed',9),('The Final Battle',10)]
shutil.rmtree(out,ignore_errors=True); os.makedirs(out+'/assets'); sha=lambda b:hashlib.sha256(b).hexdigest()
def text(level,edits):
    b=open(f'{ext}/{level}','rb').read(); n,t,x,end=struct.unpack('<6I',b[:24])[2:]
    tab=[];blob=b'';seen={};used=set()
    for i in range(n):
        id_,o=struct.unpack('<HH',b[t+4*i:t+4*i+4]); a=x+o; e=b[a:b.index(0,a+1)+1]
        if id_ in edits:
            s=edits[id_]; used.add(id_); lines=s.split('\r'); assert len(lines)<=3 and all(len(l)<=53 for l in lines),(id_,[len(l) for l in lines])
            e=bytes([len(lines)])+s.encode('latin1')+b'\0'
        if e not in seen: seen[e]=len(blob); blob+=e
        tab.append(struct.pack('<HH',id_,seen[e]))
    assert used==set(edits),set(edits)-used; assert len(blob)<=end-x,('too long by',len(blob)-(end-x))
    print(level,len(edits),'lines changed,',end-x-len(blob),'bytes spare'); new=b''.join(tab)+blob.ljust(end-x,b'\0')
    return t,b[t:end],new
edits={int(k):v.replace('\\r','\r') for k,v in (l.rstrip('\n').split('\t') for l in open(pack+'/fedship.tsv'))}
off,old,new=text('FEDSHIP.LVL',edits); open(out+'/assets/fedship-text.bin','wb').write(new)
b=open(ext+'/FEDSHIP.LVL','rb').read(); m=struct.unpack('<I',b[28:32])[0]
# Level change: tougher guards, and the ship's astromech patrols the opening room
B=bytearray(b); A=actors(b); tough=0
for a in A:
    if a['name'] in('baronsec','baroncom') and a['health']<=3: struct.pack_into('<h',B,a['at']+6,a['health']+3); tough+=1
r2=A[89]; assert r2['name']=='r2blk' and r2['way']==6; q=r2['at']
route=[(-1664,8450,-22004),(-1664,7600,-22004),(-1664,6800,-22004),(-1150,6800,-22004),(-1150,7600,-22004),(-1150,8450,-22004)]
struct.pack_into('<I',B,q,r2['flags']|1)  # bit 0: present from the start
struct.pack_into('<3h',B,q+0x44,*route[0])
for k,w in enumerate(route): struct.pack_into('<3h',B,q+0x64+8*k,*w)
lo,hi=min(a['at'] for a in A),struct.unpack('<I',b[36:40])[0]; lold,lnew=b[lo:hi],bytes(B[lo:hi]); open(out+'/assets/fedship-characters.bin','wb').write(lnew); print(tough,'guards toughened')
word=lambda x:struct.pack('<I',x).hex(' ')
M=f'''format_version = 10
id = "phantom.first-pack"
version = "0.3.0"
name = "Phantom Menace First Pack"
author = "Matthew"
description = "Subtitles, level choice and rewritten dialogue for the first level."
resolver = "declarative"
save_compatibility = "shared"

[[target]]
game_id = "SLES-02034"
disc_sha256 = "{DISC}"

[[feature]]
id = "subtitles"
name = "Subtitles on"
description = "Turns subtitles on when the game starts."
group = "Story"
default_enabled = true

[[patch]]
feature = "subtitles"
target = "main_exe"
address = 0x80077b6c
expected = "00"
replace = "01"

[[feature]]
id = "new-dialogue"
name = "New dialogue: Trade Federation ship"
description = "Rewrites {len(edits)} lines in the first level. The recorded voices are unchanged."
group = "Story"
default_enabled = true

[[overlay]]
feature = "new-dialogue"
target = "disc_user"
offset = {LBA['FEDSHIP.LVL']*2048+off}
file = "assets/fedship-text.bin"
sha256 = "{sha(new)}"
expected_sha256 = "{sha(old)}"

[[feature]]
id = "tougher-ship"
name = "Tougher Trade Federation ship"
description = "{tough} droid guards take more hits, and an astromech patrols the opening room."
group = "Gameplay"
default_enabled = true

[[overlay]]
feature = "tougher-ship"
target = "disc_user"
offset = {LBA['FEDSHIP.LVL']*2048+lo}
file = "assets/fedship-characters.bin"
sha256 = "{sha(lnew)}"
expected_sha256 = "{sha(lold)}"

[[feature]]
id = "level-select"
name = "Start at any level"
description = "New Game starts at the level you choose."
group = "Gameplay"
default_enabled = false

[[option]]
feature = "level-select"
id = "level"
label = "Start at"
type = "choice"
default = "l0"
'''
for n,i in LEVELS: M+=f'\n[[option.choice]]\nvalue = "l{i}"\nlabel = "{n}"\n'
# Title menu result (0x80030be0): keep the level number in a1 for a new game; a loaded game still overwrites it.
CODE=[(0x80030bf8,0x24856b30,0x24050000),(0x80030c04,0xac836b30,0xac856b30),(0x80030c18,0xaca30004,0xac836b34)]
for n,i in LEVELS[1:]:
    for adr,old_,new_ in CODE: M+=f'''
[[patch]]
feature = "level-select"
target = "main_exe"
address = {adr:#x}
expected = "{word(old_)}"
replace = "{word(new_+(i if adr==0x80030bf8 else 0))}"
when = {{ level = "l{i}" }}
'''
# Bigger memory: load the level at 0x80200000 instead of after the program, and end the free space at the top of the 8 MB.
M+='''
[[feature]]
id = "big-memory"
name = "Levels in extra memory"
description = "Loads each level into the added memory, so levels can grow."
group = "Advanced"
default_enabled = true

[[requirement]]
feature = "big-memory"
package = "psx.enhancement.8mb-ram"
requires_feature = "8mb-ram"

[[plugin]]
feature = "big-memory"
id = "psx.data-ram"
'''
# move a1,s2 -> lui a1,0x8020 ; sw s2,g_level -> sw a1,g_level ; lui a2,0x801f -> lui a2,0x807f
for adr,old_,new_ in [(0x80012b3c,0x02402821,0x3c058020),(0x80012b50,0xae12a9fc,0xae05a9fc),(0x80012bc8,0x3c06801f,0x3c06807f)]: M+=f'''
[[patch]]
feature = "big-memory"
target = "main_exe"
address = {adr:#x}
expected = "{word(old_)}"
replace = "{word(new_)}"
'''
# Bigger level: a longer FEDSHIP.LVL goes in the disc's empty padding (ZANZIBAR.000) and the file table points at it.
PAD=272687; FILE0=23; EXE=0x800715e4
G=bytearray(B); struct.pack_into(f'<{len(new)}s',G,off,new); s0=A[89]          # start from the edited level
orig=b[s0['at']:s0['at']+100+8*s0['way']]; G[s0['at']:s0['at']+len(orig)]=orig    # astromech 89 goes back to its own corridor
n,t=struct.unpack('<2I',G[83*4:83*4+8]); table=list(struct.unpack(f'<{n}I',G[t:t+4*n]))
def pad():
    while len(G)%4: G.append(0)
def add(src,route,script=None,others=(),here=True,facing=None):
    r=bytearray(b[A[src]['at']:A[src]['at']+100]); struct.pack_into('<I',r,0,(A[src]['flags']|1) if here else A[src]['flags']&~1)   # bit 0: comes when the player is near; else a script must MAKE it
    struct.pack_into('<3h',r,0x44,*route[0]); struct.pack_into('<H',r,0x62,len(route))
    if script is not None: r[0x40]=script
    for k,o in enumerate(others): r[0x24+k]=o
    if facing is not None: struct.pack_into('<h',r,0x12,facing)
    pad(); table.append(len(G)); G.extend(r); [G.extend(struct.pack('<4h',*w,0)) for w in route]; return len(table)-1
# new lines: the text table and block move to the end, where they can grow. 223 is the game's shortest recording, as good as silent.
SILENT=223
def add_texts(lines):
    n,t,x,end=struct.unpack('<4I',G[8:24]); tab=bytearray(G[t:t+4*n]); blob=bytearray(G[x:end]).rstrip(b'\0')+b'\0'; first=n
    for l in lines:
        r=l.split('\r'); assert len(r)<=3 and all(len(y)<=53 for y in r),l
        tab+=struct.pack('<HH',SILENT,len(blob)); blob+=bytes([len(r)])+l.encode('latin1')+b'\0'
    assert len(blob)<65536; pad(); struct.pack_into('<I',G,12,len(G)); G.extend(tab); struct.pack_into('<I',G,16,len(G)); G.extend(blob); pad(); struct.pack_into('<I',G,8,n+len(lines))
    return range(first,first+len(lines))
def add_script(name,names):
    n,t=struct.unpack('<2I',G[32:40]); tab=list(struct.unpack(f'<{n}I',G[t:t+4*n])); pad(); at=len(G)
    G.extend(compile_script(open(pack+'/'+name).read(),names)(at)); tab.append(at); pad(); struct.pack_into('<2I',G,32,len(tab),len(G)); G.extend(struct.pack(f'<{len(tab)}I',*tab)); assert len(tab)<=256; return n
T=add_texts(['(It whistles sadly and rolls closer.)\rI know where the guards keep their supplies!','Then show me, little one.','Not now. Stay out of trouble.','(It gives a happy whistle.)\rHere! And please... get me off this ship!'])
quest=add_script('stranded-droid.script',dict(ask=T[0],yes=T[1],later=T[2],thanks=T[3]))
supplies=add(73,[(-1750,6900,-22016)],here=False)
helper=add(89,[(-1600,6800,-22004)],script=quest,others=[supplies],facing=2048)
add(89,[(-1900,7150,-22004),(-1900,7000,-22004),(-1900,7400,-22004),(-1900,7150,-22004)])   # another by the wall (TC-14 walks here; some spots are refused)
print('quest: script',quest,'droid',helper,'supplies',supplies,'texts',list(T))
while len(G)%4: G.append(0)
struct.pack_into('<2I',G,83*4,len(table),len(G)); G.extend(struct.pack(f'<{len(table)}I',*table)); size=len(G); G.extend(bytes(-size%2048))
assert len(G)<=29360128; open(out+'/assets/fedship-bigger.bin','wb').write(G)
print('bigger level:',len(b),'->',size,'bytes,',n,'->',len(table),'characters')
exe=open(ext+'/../../port/disc/SLES_020.34','rb').read(); i=next(k for k in range(107) if exe[EXE-0x80010000+0x800+24*k+8:][:12].rstrip(b'\0')==b'FEDSHIP.LVL'); adr=EXE+24*i; o=adr-0x80010000+0x800
bcd=lambda v:(v//10<<4)|v%10; f=PAD-FILE0+150; msf=bytes([bcd(f//75//60),bcd(f//75%60),bcd(f%75),0])
M+=f'''
[[feature]]
id = "bigger-ship"
name = "Bigger Trade Federation ship"
description = "Loads a longer version of the first level with new characters and a small quest."
group = "Gameplay"
default_enabled = true

[[constraint]]
kind = "requires_feature"
feature = "bigger-ship"
requires_feature = "big-memory"

[[overlay]]
feature = "bigger-ship"
target = "disc_user"
offset = {PAD*2048}
file = "assets/fedship-bigger.bin"
sha256 = "{sha(bytes(G))}"
expected_sha256 = "{sha(bytes(len(G)))}"

[[patch]]
feature = "bigger-ship"
target = "main_exe"
address = {adr:#x}
expected = "{exe[o:o+8].hex(' ')}"
replace = "{(msf+struct.pack('<I',size)).hex(' ')}"
'''
open(out+'/manifest.toml','w').write(M)
