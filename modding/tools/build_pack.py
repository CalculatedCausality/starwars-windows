"""Build the first mod pack. usage: build_pack.py EXTRACTED PACKDIR OUTDIR   (disc itself is never changed)"""
import sys,struct,hashlib,os,shutil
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
for n,i in LEVELS[1:]:
    # lui t0,0x800b -> addiu t0,zero,LEVEL ; sw zero,0x6b30(t0) -> sw t0,0x6b30(s5)   (s5 already holds 0x800b0000)
    M+=f'''
[[patch]]
feature = "level-select"
target = "main_exe"
address = 0x80023784
expected = "{word(0x3c08800b)}"
replace = "{word(0x24080000|i)}"
when = {{ level = "l{i}" }}

[[patch]]
feature = "level-select"
target = "main_exe"
address = 0x8002378c
expected = "{word(0xad006b30)}"
replace = "{word(0xaea86b30)}"
when = {{ level = "l{i}" }}
'''
open(out+'/manifest.toml','w').write(M)
