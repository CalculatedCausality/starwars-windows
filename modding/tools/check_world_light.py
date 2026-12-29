"""nice -n 10 python3 -IB modding/tools/check_world_light.py"""
import ctypes as ct
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'modding/tools'))
from map import World

wrapper = '''
#include "world_light.h"
void decode(unsigned *out, const unsigned char *world, size_t n,
            const unsigned char *lights, size_t m, unsigned a, unsigned b, int layer){
    worldColors(out,world,n,lights,m,a,b,layer);
}
'''

# FEDSHIP sloped window panels at y=5888, lower and upper blocks.
windows = {
    (-2048, -22016): [51,51,57,57,56,51,56,57],
    (-2048, -21760): [56,51,56,57,0,0,0,0],
    (-1792, -22016): [51,51,57,57]*2,
    (-1792, -21760): [51,51,57,57,0,0,0,0],
}


def check(decode, name):
    w = World((root / 'modding/extracted' / (name+'.LVL')).read_bytes())
    world = w.data[w.base:w.textures]
    lights = w.data[w.lights:w.base+w.word(w.base-4)]
    assert len(lights) >= 512
    palette = [int.from_bytes(bytes(min(255, 2*c) for c in lights[i:i+3])+b'\xff', 'little')
               for i in range(0, 512, 4)]
    out = (ct.c_uint * 32)()
    blocks = shaded = total = clipped = extras = 0
    seen = set()
    turns = set()
    for x, y, z, start, count in w.columns():
        cell = 8*((y//256+128-w.first)*256+x//256+128)
        a = w.word(w.base+cell)
        key = a & 0x3ffff
        for layer in range(count):
            b = w.word(start+4*layer)
            if not b:
                continue
            blocks += 1
            decode(out, world, len(world), lights, len(lights), a, b, layer)
            indices = [key]*8
            if key >= 128:
                shaded += 1
                turns.add(b >> 29)
                pos = 4*(key-128+layer)
                indices = list(world[pos:pos+8])
                assert len(indices) == 8 and max(indices) < 128
            # Transform local point coordinates as viewer.c does.
            expected = {}
            for i in range(8):
                u, v = i & 1, (i >> 1) & 1
                if b & 0x40000000:
                    u = 1-u
                if b & 0x80000000:
                    v = 1-v
                if b & 0x20000000:
                    u, v = v, u
                index = indices[(i & 4)+2*v+u]
                expected[i+1] = palette[index]
                assert out[i+1] == palette[index], (name, x, y, layer, i, index)
                total += sum(out[i+1] >> shift & 255 for shift in (0,8,16))
                clipped += sum(c > 128 for c in lights[4*index:4*index+3])
            window = (x, z+256*layer)
            report = name == 'FEDSHIP' and y == 5888 and window in windows
            if report:
                assert indices == windows[window]
                seen.add(window)
                print('window', window, indices, [f'{v:08x}' for v in out[1:9]])
            p = w.base + ((b >> 9) & 0xffffc)
            while True:
                head = w.word(p)
                p += 4
                for _ in range(head & 31):
                    word = w.word(p)
                    p += 4
                    i = word >> 27
                    assert 9 <= i <= 31
                    out[i] = out[1+(word & 7)]
                    expected[i] = expected[1+(word & 7)]
                    extras += 1
                for _ in range(1+((head >> 6) & 63)):
                    face = w.word(p)
                    p += 4
                    kind = face & 4095
                    if not kind:
                        kind = w.word(p)
                        p += 4
                    if not face >> 27:
                        p += 4
                        continue
                    ids = [(face >> s) & 31 for s in (27,22,17,12)]
                    assert all(out[i] == expected[i] for i in ids)
                    if report:
                        tex = w.word(w.kinds+8*kind+4) & 4095
                        page = w.word(w.textures+24*tex)
                        if page & 0x30:
                            print('  texture', tex, 'raw', bool(page & 0x4000), 'points', ids)
                if not head & 32:
                    break
    if name == 'FEDSHIP':
        assert seen == windows.keys()
    print(f'{name}: {blocks} blocks, {shaded} shaded, {extras} extra points, '
          f'mean corner channel {total/(24*blocks):.2f}/255, above neutral {clipped/(24*blocks):.2%}')
    return turns


with TemporaryDirectory() as tmp:
    lib = Path(tmp) / 'light.so'
    subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC',
                    '-I', root/'native', '-x', 'c', '-', '-o', lib], input=wrapper.encode(), check=True)
    decode = ct.CDLL(str(lib)).decode
    decode.restype = None
    decode.argtypes = [ct.POINTER(ct.c_uint), ct.c_char_p, ct.c_size_t, ct.c_char_p,
                       ct.c_size_t, ct.c_uint, ct.c_uint, ct.c_int]
    out = (ct.c_uint * 32)(*range(32))
    for data, layer in [(bytes(7), 0), (bytes(8), -1), (bytes(8), 1), (bytes(7)+b'\x80', 0)]:
        decode(out, data, len(data), bytes(4), 4, 128, 0, layer)
        assert out[1:9] == [0xffffffff]*8
    decode(out, b'', 0, b'\x01\x7f\x80\x2c', 4, 0, 0, 0)
    assert out[:] == [0]+[0xfffffe02]*8+list(range(9,32))
    turns = set()
    for name in 'ASSAULT BIGCITY ESPA FEDSHIP FINAL GARDEN GUNGA MAUL QUEEN RACE SWAMP'.split():
        turns.update(check(decode, name))
    assert turns == set(range(8)), turns
