"""Compile the portable MIS validator on Linux and exercise the local pack read-only."""
import ctypes as c
import os
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
from level_names import BATTLE_VARIANTS, CAMPAIGN, CUSTOM
from map import World

WRAPPER = r'''
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#include "validate_mis.h"
int check(const char *text,size_t length,const uint8_t *lvl,size_t size,
          int materials,int movers,const char *name,char error[160]){
    return edValidateMis(text,length,lvl,size,materials,movers,name,error);
}
'''


def run(check):
    check.argtypes = [c.c_char_p, c.c_size_t, c.c_char_p, c.c_size_t,
                      c.c_int, c.c_int, c.c_char_p, c.c_char_p]
    check.restype = c.c_int
    built = ROOT / 'modding/built'
    extracted = ROOT / 'modding/extracted'
    calls = 0

    def level(name):
        path = (extracted if name in CAMPAIGN else built) / (name + '.LVL')
        data = path.read_bytes()
        world = World(data)
        count = (world.rows - world.kinds) // 8
        states = world.base + world.word(world.base - 4)
        num = 0
        while world.word(states + 4*num):
            num += 1

        def validate(text, ok=True, *, line=None, movers=num, lvl=data, materials=count):
            nonlocal calls
            error = c.create_string_buffer(160)
            got = check(text, len(text), lvl, len(lvl), materials, movers, name.encode(), error)
            calls += 1
            expected = b'Line ' if line is None else f'Line {line}: '.encode()
            if got != int(ok) or (error.value if ok else not error.value.startswith(expected)):
                raise AssertionError((path, text[:100], got, error.value))
        return validate

    piece = b'piece p 0 1 0 1 0 1 1 1 0 0 0\n'
    for name in CAMPAIGN:
        original = level(name)
        original(b'')
        original(piece + b'when\nif stand p\ndo 0 hide p')
    for name in CUSTOM + BATTLE_VARIANTS:
        validate = level(name)
        source = 'BATTLE' if name in BATTLE_VARIANTS else name
        raw = (built / (source + '.MIS')).read_bytes()
        lf = raw.replace(b'\r\n', b'\n')
        for data in dict.fromkeys([raw, lf, lf.replace(b'\n', b'\r\n'), lf.rstrip(b'\n')]):
            validate(data)

    validate = level('CANYON')
    route = b'when\nif enter 0 1 0 1\ndo 10 exit '
    validate(route + b'BATTLE1024')
    validate(route + b'BATTLE2048')
    level('BATTLE2048')(route + b'BATTLE', False, line=3)
    level('BATTLE512')(route + b'BATTLE1024', False, line=3)
    level('GUNGA')(route + b'RELAY', False)
    validate(piece + b'button p', movers=253)
    validate(piece + b'button p', False, movers=254)
    button = piece + b'button p\n'
    validate(button + b'item 51 -32768 0 32767\nlock p 51\nwhen\nif press p\ndo 0 hide p')
    validate(button + b'lock p 84')  # An actor script can supply the key.
    validate(b''.join(f'item {flag} 1 2 3\n'.encode() for flag in range(51, 85)))
    for bad in (b'item 50 0 0 0', b'item 85 0 0 0', b'item 51 -32769 0 0',
                b'item 51 0 0 32768', b'item 77 1 2', b'item 78 0 1 2 extra',
                b'item 84 1 2 3\nitem 84 4 5 6', b'lock p 84\nlock p 75',
                b'lock nowhere 80', b'lock p 85', b'lock p 80 more',
                b'when\nif press p\ndo 0 hide p\nitem 51 0 0 0'):
        validate(button + bad, False)
    validate(piece + b'lock p 51\nbutton p', False, line=2)
    validate(piece, False, materials=1)
    validate(b' ' * 509 + b'\r\n')
    validate(b'when\nif start\ndo 2147483647 say ' + b'a'*63)
    validate(b'when\nif start\n' + b'do 0 shake 1\n'*256)
    for text in [
        b'\0', b'\r', b' '*510, b'overlay', b' overlay\n',
        piece*2, piece.replace(b'0 1 0 1', b'-32768 32767 -32768 32767'),
        piece + b'rock p\nbutton p', piece + b'shuttle p 32767 0 0 5 5 1',
        piece + b'when\nif press p\ndo 0 win', piece + b'when\nif hold p 0\ndo 0 win',
        b'floor -10\npit 0 1 0 1 -10', b'group g 27', b'group g' + b' 0'*25,
        b'when\nif start\ndo 2147483648 win', b'when\nif start\ndo 0 say ' + b'a'*64,
        b'when\nif start\n' + b'do 0 shake 1\n'*257, b'when\nif start\ndo 0 dust 0 0 0 513',
        b'when\nif start\ndo 0 exit RELAY', route+b'CANYON', route+b'FEDSHIP',
        route+b'RELAY\n'+route+b'BATTLE', route+b'RELAY\ndo 0 win',
    ]:
        validate(text, False)

    city = level('BIGCITY')
    for retired in (b'cityEscort\n', b'retain\n', b'endretain\n',
                    b'retain\nwhen\nif start\ndo 0 shake 1\nendretain\n'):
        for check_map in (city, validate):
            check_map(b'overlay\n' + retired, False, line=2)
    pickup = b'overlay\npickup 201 165 0 0 0\ngroup g 201'
    city(pickup)
    city(pickup.replace(b'201', b'200'), False, line=2)
    city(pickup.replace(b'165', b'201'), False, line=2)
    data = (extracted / 'BIGCITY.LVL').read_bytes()
    world = World(data)
    donor = world.word(world.word(0x150)+4*165)
    for offset, value in [(0x18, 16), (0x40, 1), (0x41, 255), (0x62, 2)]:
        bad = bytearray(data)
        bad[donor+offset] = value
        city(pickup, False, lvl=bytes(bad), line=2)
    bad = bytearray(data)
    struct.pack_into('<I', bad, world.kinds+8+4, 4095)
    city(piece, False, lvl=bytes(bad), line=1)
    for size in (0, 0x153, 0x154, world.word(0x150)+4*165, donor+0x64):
        city(pickup, False, lvl=data[:size])
    for size in (world.base-1, world.base, world.kinds+9):
        city(piece, False, lvl=data[:size])
    battle = level('BATTLE1024')
    marked = b'overlay\ngroup g 0\nwhen\nif marked g\ndo 1 win'
    battle(marked, False, line=4)
    battle(marked + b'\nwhen\nif start\ndo 0 bombard g')
    print(f'{calls} MIS checks passed, including {len(CAMPAIGN)} original levels and '
          f'{len(CUSTOM + BATTLE_VARIANTS)} bonus configurations.')


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        lib = Path(tmp) / 'mis.so'
        subprocess.run([os.getenv('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                        '-pedantic', '-shared', '-fPIC', '-I', ROOT / 'native/editor',
                        '-x', 'c', '-', '-o', lib], input=WRAPPER.encode(), check=True)
        run(c.CDLL(str(lib)).check)
