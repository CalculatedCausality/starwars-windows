"""nice -n 10 python3 -IB modding/tools/check_world_light.py"""
import ctypes as ct
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'modding/tools'))
from map import World

wrapper = r'''
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define CHECK assert
typedef struct {short x,y,z,pad;} SVec;
#include "world_light.h"
#include "weapon_light.h"
void exercise(const unsigned char *falloff){
    memcpy(weaponLight.falloff,falloff,64);
    assert(falloff[0]==128 && falloff[16]==64 && falloff[63]==1);
    unsigned c[]={0xff302010,0xff302010,0xff302010,0xff302010,0xffffffff,0xff302010};
    unsigned base[6];memcpy(base,c,sizeof c);
    SVec at={-256,256,-24576,0};
    resetLightMap(1);
    lightVertex(0,2,-1,1,-96,c[0]);
    lightVertex(1,2,0,1,-96,c[1]);
    lightVertex(2,6,1,1,-96,c[2]);
    lightVertex(3,6,255,1,-96,c[3]); // same bucket as -1
    lightVertex(4,6,-1,1,-96,c[4]);  // raw page
    lightVertex(5,6,-1,1,100,c[5]);  // other storey, beyond signed square
    addWorldLight(&at,0x80,4096,0);
    addWorldLight(&at,0x3f1000,4096,1500);
    for(int repaint=0;repaint<2;repaint++){
        applyWeaponLights(c);
        assert(c[0]==0xffff4080 && c[1]==0xffb43048);
        assert(!memcmp(c+2,base+2,4*sizeof *c));
        restoreWeaponLights(c);
        assert(!memcmp(c,base,sizeof c));
    }
    fadeWeaponLights();
    assert(weaponLight.count==1 && weaponLight.source[0].bright==3960);
    applyWeaponLights(c);
    assert(c[0]==0xff303c7c);
    restoreWeaponLights(c);
    for(int i=0;i<30;i++)fadeWeaponLights();
    assert(!weaponLight.count);
    for(int i=0;i<65;i++)addWorldLight(&at,0x4000,4096,0);
    assert(weaponLight.count==65);
    applyWeaponLights(c);assert(c[0]==0xff30ff10);
    restoreWeaponLights(c);
    resetLightMap(1);
    lightVertex(1,6,-1,1,-96,c[1]);
    applyWeaponLights(c);assert(c[1]==0xff30ff10 && c[0]==base[0]);
    restoreWeaponLights(c);
    fadeWeaponLights();assert(!weaponLight.count);
    resetLightMap(0);
    addWorldLight(&at,0x80,4096,0);assert(!weaponLight.count);
    freeWeaponLights();
}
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
    test = ct.CDLL(str(lib))
    test.exercise.argtypes = [ct.c_char_p]
    test.exercise.restype = None
    test.exercise((root/'disc/SLES_020.34').read_bytes()[0x72f00:0x72f40])
    print('Weapon lights: overlap, falloff, saturation, cell rebuild, fades and redraw passed')
    decode = test.decode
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
