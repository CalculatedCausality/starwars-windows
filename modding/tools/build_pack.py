"""Build the mod pack. usage: build_pack.py EXTRACTED PACKDIR OUTDIR   (the disc itself is never changed)"""
import sys, struct, hashlib, os, shutil
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from characters import actors
from level import Level
import droids

ext, pack, out = sys.argv[1:]
VERSION = '0.4.0'
DISC = 'f5fcb2c83ccf2425c393bfc4f132b73f7e8c132aa2919b988d79170ef5d45d6c'
SHIP_SECTOR = 23 + 4389      # FEDSHIP.LVL on the disc
PADDING, PADDING_BYTES = 272687, 29360128   # ZANZIBAR.000: 28 MB of zeros, where longer levels go
FILE0, FILES, EXE_BASE = 23, 0x800715e4, 0x80010000 - 0x800
LEVELS = ['Trade Federation Ship', 'Naboo Swamp', 'Otoh Gunga', 'Theed Gardens', 'Queen Amidala Rescue',
          'Mos Espa', 'Mos Espa Arena', 'Maul Encounter', 'Coruscant', 'Assault on Theed', 'The Final Battle']
DROID_LEVELS = ['FEDSHIP', 'SWAMP', 'GARDEN', 'QUEEN', 'ASSAULT', 'FINAL']

shutil.rmtree(out, ignore_errors=True)
os.makedirs(out + '/assets')
exe = open(ext + '/../../port/disc/SLES_020.34', 'rb').read()
sha = lambda b: hashlib.sha256(b).hexdigest()
word = lambda x: struct.pack('<I', x).hex(' ')
read = lambda name: open(f'{ext}/{name}.LVL', 'rb').read()

M = f'''format_version = 10
id = "phantom.first-pack"
version = "{VERSION}"
name = "Phantom Menace First Pack"
author = "Matthew"
description = "Smarter droids in bigger numbers, new dialogue, a side quest, subtitles and level choice."
resolver = "declarative"
save_compatibility = "shared"

[[target]]
game_id = "SLES-02034"
disc_sha256 = "{DISC}"
'''


def feature(id_, name, description, group, on=True, needs=None):
    global M
    M += f'''
[[feature]]
id = "{id_}"
name = "{name}"
description = "{description}"
group = "{group}"
default_enabled = {'true' if on else 'false'}
'''
    if needs:
        M += f'''
[[constraint]]
kind = "requires_feature"
feature = "{id_}"
requires_feature = "{needs}"
'''


def patch(id_, address, new, when=None):
    """Replace one word of the game's program, guarded by what is there now."""
    global M
    old = struct.unpack('<I', exe[address - EXE_BASE:address - EXE_BASE + 4])[0]
    M += f'''
[[patch]]
feature = "{id_}"
target = "main_exe"
address = {address:#x}
expected = "{word(old)}"
replace = "{word(new(old) if callable(new) else new)}"
'''
    if when:
        M += f'when = {{ {when} }}\n'


def overlay(id_, offset, name, data, expected):
    global M
    open(f'{out}/assets/{name}', 'wb').write(data)
    M += f'''
[[overlay]]
feature = "{id_}"
target = "disc_user"
offset = {offset}
file = "assets/{name}"
sha256 = "{sha(data)}"
expected_sha256 = "{sha(expected)}"
'''


# --- subtitles
feature('subtitles', 'Subtitles on', 'Turns subtitles on when the game starts.', 'Story')
M += '''
[[patch]]
feature = "subtitles"
target = "main_exe"
address = 0x80077b6c
expected = "00"
replace = "01"
'''

# --- rewritten dialogue for the first level (same length, in place)
ship = read('FEDSHIP')
edits = {int(k): v.replace('\\r', '\r') for k, v in (l.rstrip('\n').split('\t') for l in open(pack + '/fedship.tsv'))}


def rewrite(b):
    n, t, x, end = struct.unpack('<6I', b[:24])[2:]
    tab, blob, seen, used = [], b'', {}, set()
    for i in range(n):
        id_, o = struct.unpack('<HH', b[t + 4 * i:t + 4 * i + 4])
        e = b[x + o:b.index(0, x + o + 1) + 1]
        if id_ in edits:
            used.add(id_)
            rows = edits[id_].split('\r')
            assert len(rows) <= 3 and all(len(r) <= 53 for r in rows), id_
            e = bytes([len(rows)]) + edits[id_].encode('latin1') + b'\0'
        if e not in seen:
            seen[e] = len(blob)
            blob += e
        tab.append(struct.pack('<HH', id_, seen[e]))
    assert used == set(edits) and len(blob) <= end - x
    return t, b''.join(tab) + blob.ljust(end - x, b'\0')


text_at, text = rewrite(ship)
feature('new-dialogue', 'New dialogue: Trade Federation ship',
        f'Rewrites {len(edits)} lines in the first level. The recorded voices are unchanged.', 'Story')
overlay('new-dialogue', SHIP_SECTOR * 2048 + text_at, 'fedship-text.bin', text, ship[text_at:text_at + len(text)])
ship_text = ship[:text_at] + text + ship[text_at + len(text):]

# --- start at any level. The title menu's result (0x80030be0) keeps the number for a new game; a loaded game overwrites it.
feature('level-select', 'Start at any level', 'New Game starts at the level you choose.', 'Gameplay', on=False)
M += '''
[[option]]
feature = "level-select"
id = "level"
label = "Start at"
type = "choice"
default = "l0"
'''
for i, n in enumerate(LEVELS):
    M += f'\n[[option.choice]]\nvalue = "l{i}"\nlabel = "{n}"\n'
for i in range(1, len(LEVELS)):
    when = f'level = "l{i}"'
    patch('level-select', 0x80030bf8, 0x24050000 | i, when)
    patch('level-select', 0x80030c04, 0xac856b30, when)
    patch('level-select', 0x80030c18, 0xac836b34, when)

# --- bigger memory: levels load at 0x80200000, free space ends at the top of the 8 MB
feature('big-memory', 'Levels in extra memory', 'Loads each level into the added memory, so levels can grow.', 'Advanced')
M += '''
[[requirement]]
feature = "big-memory"
package = "psx.enhancement.8mb-ram"
requires_feature = "8mb-ram"

[[plugin]]
feature = "big-memory"
id = "psx.data-ram"
'''
patch('big-memory', 0x80012b3c, 0x3c058020)
patch('big-memory', 0x80012b50, 0xae05a9fc)
patch('big-memory', 0x80012bc8, 0x3c06807f)

# --- room for bigger fights
feature('big-battles', 'Room for bigger battles', '72 characters at once instead of 40.',
        'Advanced', needs='big-memory')
# The pool that characters, bodies and skeletons come from moves to 0x80600000 and grows from 56 KB to 128 KB.
HEAP_WORDS = 0x7ff0
for address in (0x80011ca8, 0x80011d10, 0x80011db8, 0x80011dc8):
    patch('big-battles', address, lambda old: (old & 0xffff0000) | 0x8060)
patch('big-battles', 0x80011cb4, lambda old: old & 0xffff0000)
patch('big-battles', 0x80011d18, lambda old: old & 0xffff0000)
patch('big-battles', 0x80011dbc, lambda old: (old & 0xffff0000) | 4)
patch('big-battles', 0x80011dcc, lambda old: old & 0xffff0000)
for address in (0x80011cac, 0x80011d44, 0x80011d54, 0x80011da0, 0x80011e10, 0x80011e58):
    patch('big-battles', address, lambda old: (old & 0xffff0000) | HEAP_WORDS)
patch('big-battles', 0x80031074, 0x24050000 | 72)     # characters at once (was 40)
patch('big-battles', 0x80029ed4, 0x24050000 | 112)    # bodies at once (was 64)
# The drawing buffers stay at the game's size: 0x60000 (table 0x80077a84) garbled the whole screen.

# --- longer levels: smarter droids, more of them, and the ship's side quest
feature('droid-army', 'Droid army', 'More battle droids and droidekas that shout to each other, dodge, flank and hunt.',
        'Gameplay', needs='big-battles')
brain = droids.brain_source(pack)
next_sector = PADDING


def relocate(name, level, original):
    """Write a longer level into the padding and point the game's file table at it."""
    global next_sector, M
    size, data = level.finish()
    assert (next_sector - PADDING) * 2048 + len(data) <= PADDING_BYTES
    overlay('droid-army', next_sector * 2048, f'{name.lower()}-bigger.bin', data, bytes(len(data)))
    row = next(FILES + 24 * k for k in range(107)
               if exe[FILES + 24 * k + 8 - EXE_BASE:][:12].rstrip(b'\0') == f'{name}.LVL'.encode())
    bcd = lambda v: (v // 10 << 4) | v % 10
    f = next_sector - FILE0 + 150
    msf = bytes([bcd(f // 75 // 60), bcd(f // 75 % 60), bcd(f % 75), 0])
    M += f'''
[[patch]]
feature = "droid-army"
target = "main_exe"
address = {row:#x}
expected = "{exe[row - EXE_BASE:row - EXE_BASE + 8].hex(' ')}"
replace = "{(msf + struct.pack('<I', size)).hex(' ')}"
'''
    next_sector += len(data) // 2048
    print(f'  {name}: {len(original)} -> {size} bytes, {len(level.actors)} -> {len(level.table)} characters')


def quest(level):
    """The stranded astromech: a new character with a choice to make and a reward. Also an astromech by the wall."""
    t = level.add_texts(['(It whistles sadly and rolls closer.)\rI know where the guards keep their supplies!',
                         'Then show me, little one.', 'Not now. Stay out of trouble.',
                         '(It gives a happy whistle.)\rHere! And please... get me off this ship!'])
    script = level.add_script(open(pack + '/stranded-droid.script').read(), dict(ask=t[0], yes=t[1], later=t[2], thanks=t[3]))
    assert level.actors[89]['name'] == 'r2blk'
    supplies = level.add(73, [(-1750, 6900, -22016)], here=False)
    level.add(89, [(-1600, 6800, -22004)], script=script, others=[supplies], facing=2048)
    level.add(89, [(-1900, 7150, -22004), (-1900, 7000, -22004), (-1900, 7400, -22004)])


for name in DROID_LEVELS:
    original = ship_text if name == 'FEDSHIP' else read(name)
    level = Level(original)
    report = droids.upgrade(level, original, brain)
    if name == 'FEDSHIP':
        quest(level)
    print(name, report)
    relocate(name, level, original)

open(out + '/manifest.toml', 'w').write(M)
