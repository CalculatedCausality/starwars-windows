"""Build the first mod pack. usage: build_pack.py EXTRACTED PACKDIR OUTDIR   (disc itself is never changed)"""
import sys,struct,hashlib,os,shutil
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from characters import actors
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
version = "0.1.0"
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
open(out+'/manifest.toml','w').write(M)
