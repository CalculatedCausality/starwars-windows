"""nice -n 10 python3 -IB modding/tools/check_texture_anim.py"""
import ctypes as ct
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'modding/tools'))
from map import World

counts = dict(ASSAULT=36, BIGCITY=35, ESPA=6, FEDSHIP=47, FINAL=37,
              GARDEN=22, GUNGA=28, MAUL=3, QUEEN=43, RACE=3, SWAMP=14)
terrain = (root/'native/terrain_draw.h').read_text()
wrapper = '''
#include <assert.h>
#include "texture_anim.h"
#define CHECK assert
typedef struct {unsigned page;} Tile;
static Tile tiles[5]={{0x4020},{0x4020},{0x4020},{0x4020},{0x4020}};
static struct {struct {Tile *tile;} tiles;} terrainDraw={{tiles}};
''' + terrain[terrain.index('static WorldAnimations animations;'):terrain.index('#include "city.h"')] + '''
#define a animations
void blendedZero(void){
    a.tiles[0]=(WorldAnimation){.target=0,.first=2,.source=2,.frames=3};
    a.tiles[1]=(WorldAnimation){.target=1,.first=2,.source=2,.frames=3};
    a.tiles[2]=(WorldAnimation){.target=4,.first=0,.source=0,.frames=2};
    for(unsigned i=0;i<3;i++)registerAnimation(i);
    assert(!trackByTile[0] && !currentTile(0));
    assert(trackByTile[1]==2 && currentTile(1)==2);
    assert(!trackByTile[4] && currentTile(4)==4);
}
int init(const unsigned char *p, size_t n, size_t bytes){
    return worldAnimationsInit(&a,p,n,worldAnimationTextureCount(bytes));
}
int tick(unsigned time, unsigned *out){
    int changes=worldAnimationsTick(&a,time);
    for(unsigned i=0;i<a.count;i++){
        *out++=a.tiles[i].target;
        *out++=a.tiles[i].source;
        *out++=a.tiles[i].changed;
    }
    return changes;
}
'''


def check(lib, path):
    w = World(path.read_bytes())
    data = w.data[w.base:w.textures]
    size = w.kinds-w.textures
    count = counts.get(path.stem, 0)
    assert lib.init(data, len(data), size) == count, path
    rows = []
    near = [struct.unpack_from('<I8s', w.data, w.textures+i)
            for i in range(0, size-11, 24)]
    for i in range(count):
        what, speed = struct.unpack_from('<Ih', data, -6*(i+1))
        target, first, frames = what >> 8 & 4095, what >> 20, what & 255
        assert first+frames == (rows[-1][1] if rows else len(near))
        rows.append((target, first, frames, speed))
    if rows:
        assert data[-6*count-2:-6*count] == b'\0\0'
    previous = [row[0] for row in rows]
    out = (ct.c_uint * 384)()
    time = often = seldom = 0
    for dt in [0, 183, 184, 258, 259, 10000] + [137]*600 + [0xffff0000, 65536]:
        time = (time+dt) & 0xffffffff
        often += 1 + (184 <= dt < 2**31)
        seldom += 2 + (184 <= dt < 2**31) + (259 <= dt < 2**31)
        changes = lib.tick(time, out)
        expected = []
        for i, (target, first, frames, speed) in enumerate(rows):
            rate = speed & 32767
            step = rate*time//131072 if rate < 300 else often//2 if rate < 960 else seldom
            cycle = list(range(first, first+frames))
            if speed > 0:
                cycle += cycle[-2:0:-1]
            source = cycle[(step % 32768) % len(cycle)]
            expected.extend((target, source, int(previous[i] != source)))
            previous[i] = source
        assert out[:3*count] == expected and changes == sum(expected[2::3]), (path, time)
    pairs = [(near[t], near[j]) for t, f, n, _ in rows for j in range(f, f+n)]
    assert all(max(uv) < 64 for _, (_, uv) in pairs)
    print(path.parent.name, path.stem, count, 'tracks;', len(pairs), 'frames;',
          'UV/page/palette/blend differences:',
          sum(a[1] != b[1] for a, b in pairs),
          *(sum(bool((a[0] ^ b[0]) & mask) for a, b in pairs)
            for mask in (15, 0x3fc0, 0x4030)))


def main():
    with TemporaryDirectory() as tmp:
        so = Path(tmp)/'anim.so'
        subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-shared',
                        '-fPIC', '-I', root/'native', '-x', 'c', '-', '-o', so],
                       input=wrapper, text=True, check=True)
        lib = ct.CDLL(str(so))
        lib.blendedZero.restype = None
        lib.blendedZero()
        lib.init.argtypes = [ct.c_char_p, ct.c_size_t, ct.c_size_t]
        lib.tick.argtypes = [ct.c_uint, ct.POINTER(ct.c_uint)]
        entry = struct.pack('<Ih', (2 << 20) | 3, 300)
        end = b'\0\0'
        assert lib.init(end+entry, 8, 108) == 1
        for bad in [b'', end, entry, end+entry*2, end+entry[1:], end+entry[:5],
                    end+bytes([1])+entry[1:], end+entry[:1]+bytes([2])+entry[2:]]:
            assert lib.init(bad, len(bad), 108) == 0
            assert lib.tick(0, (ct.c_uint * 384)()) == 0
        assert lib.init(end+entry, 8, 107) == 0
        for folder in ('extracted', 'built'):
            paths = sorted((root/'modding'/folder).glob('*.LVL'))
            required = set(counts) if folder == 'extracted' else {'BATTLE'}
            assert required <= {p.stem for p in paths}
            for path in paths:
                check(lib, path)


if __name__ == '__main__':
    main()
