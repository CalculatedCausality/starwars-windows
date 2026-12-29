"""nice -n 10 python3 -IB modding/tools/check_world_tiles.py"""
import ctypes as ct
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'modding/tools'))
from map import World

# Complete near descriptors, average, additive (including animation frames).
originals = {
    'ASSAULT': (2207, 467, 36), 'BIGCITY': (1483, 303, 73),
    'ESPA': (2208, 39, 5), 'FEDSHIP': (1929, 27, 105),
    'FINAL': (1535, 32, 82), 'GARDEN': (1882, 203, 72),
    'GUNGA': (1746, 508, 22), 'MAUL': (1043, 8, 0),
    'QUEEN': (2321, 494, 8), 'RACE': (2172, 94, 29),
    'SWAMP': (1434, 200, 14),
}

wrapper = '''
#include "world_tiles.h"
unsigned winding(unsigned block){return worldWinding(block);}
unsigned prepare(const uint8_t *table,unsigned count,unsigned far,unsigned *blend){
    WorldTiles t;
    if(!worldTilesInit(&t,table,count,far))return 0;
    for(unsigned i=0;i<count;i++){
        blend[i]=t.tile[i].blend;
        if(memcmp(&t.tile[i].page,table+24*i,4) ||
           t.tile[i].uv!=table+24*i+4){free(t.tile);return 0;}
    }
    free(t.tile);
    return t.size;
}
uint32_t *decode(const uint8_t *table,unsigned count,const uint8_t *data,
                 size_t bytes,const unsigned *extra,unsigned n){
    WorldTiles t;
    if(!worldTilesInit(&t,table,count,n))return NULL;
    uint32_t *pixels=worldPixels(&t,data,bytes,extra,count+n);
    free(t.tile);
    return pixels;
}
void release(uint32_t *pixels){free(pixels);}
'''


def layout(lib, table, far):
    # Original files end partway through the last distant descriptor.
    pages = [struct.unpack_from('<I', table, p)[0] for p in range(0, len(table)-11, 24)]
    count = len(pages)
    assert 0 < count <= 4096 and len(table) <= 4096*24
    blend = (ct.c_uint * count)()
    width = lib.prepare(table, count, far, blend)
    slots = count + far
    for i, page in enumerate(pages):
        if page & 0x30:
            assert blend[i] == slots, i
            slots += 1
        else:
            assert not blend[i], i
    assert width == next(w for w in (1024, 2048, 4096, 8192) if (w//64)**2 >= slots)
    return pages, blend, width


def pixel(atlas, width, slot, x, y):
    row, col = divmod(slot, width//64)
    return atlas[(64*row+y)*width + 64*col+x]


def synthetic(lib):
    for flags in range(8):
        for low in (0, 0x1fffffff):
            assert lib.winding(flags << 29 | low) == bin(flags).count('1') % 2
    limit = bytes(4097*24)
    out = (ct.c_uint * 4097)()
    for count, far in ((0, 0), (4097, 0), (1, 129)):
        assert not lib.prepare(limit, count, far, out)
    layout(lib, struct.pack('<I20x', 0x15)*4096, 128)

    # A run starting at odd x=255 continues onto the next 256-pixel page.
    data = bytearray(4 + 256*160)
    struct.pack_into('<HH', data, 0, 80, 256)
    struct.pack_into('<5H', data, 4, 0, 31, 0x83e0, 0x8000, 0x7c00)
    struct.pack_into('<2H', data, 36, 0, 0xfc00)
    struct.pack_into('3B', data, 4+160+127, 0x10, 0x32, 0x04)
    data[4+320+32] = 1
    table = b''.join(struct.pack('<I8xI8x', 5 | mode << 4 | 255 << 15 | 1 << 23,
                                 5 | 64 << 15 | 2 << 23) for mode in range(3))
    _, blend, width = layout(lib, table, 1)
    for raw, d in ((data[:-1], 1), (data, 6)):
        assert not lib.decode(table, 3, bytes(raw), len(raw), (ct.c_uint*1)(d), 1)
    atlas = lib.decode(table, 3, bytes(data), len(data), (ct.c_uint*1)(1), 1)
    assert atlas
    try:
        red, green, black, blue = 0xff0000ff, 0xff00ff00, 0xff000000, 0xffff0000
        def run(slot):
            return [pixel(atlas, width, slot, x, 0) for x in range(5)]
        assert run(0) == [red, green, black, blue, 0]
        for i in (1, 2):
            assert run(i) == [red, 0, 0, blue, 0]
            assert run(blend[i]) == [0, green, black, 0, 0]
        assert run(3) == [blue, 0, 0, 0, 0]
    finally:
        lib.release(atlas)


def fedship(lib, table, data):
    pages, blend, width = layout(lib, table, 0)
    atlas = lib.decode(table, len(pages), data, len(data), None, 0)
    assert atlas
    try:
        stride = 2*int.from_bytes(data[:2], 'little')
        for i in (139, 233, 668, 670, 11):
            page = pages[i]
            window = i != 11
            assert (page >> 4 & 3) == (2 if window else 0)
            uv = table[24*i+4:24*i+12]
            us, vs = uv[::2], uv[1::2]
            palette = struct.unpack_from('<16H', data, 4+stride*(page >> 6 & 255))
            seen = set()
            for y in range(min(vs), max(vs)+1):
                row = 4 + stride*((page >> 23 & 255)+y)
                for x in range(min(us), max(us)+1):
                    sx = 256*((page & 15)-5) + (page >> 15 & 255) + x
                    pair = data[row+sx//2]
                    color = palette[pair//16 if sx % 2 else pair % 16]
                    seen.add(color)
                    rgb = bytes((color >> shift & 31)*255//31 for shift in (0, 5, 10))
                    expected = int.from_bytes(rgb+b'\xff', 'little') if color else 0
                    if window:
                        assert color & 0x8000 and pixel(atlas, width, i, x, y) == 0, (i, x, y)
                    slot = blend[i] if window else i
                    assert pixel(atlas, width, slot, x, y) == expected, (i, x, y)
            assert len(seen) > 1 and (window or (0 in seen and max(seen) >= 0x8000))
    finally:
        lib.release(atlas)


def main():
    with TemporaryDirectory() as tmp:
        so = Path(tmp)/'tiles.so'
        subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-shared',
                        '-fPIC', '-I', root/'native', '-x', 'c', '-', '-o', so],
                       input=wrapper, text=True, check=True)
        lib = ct.CDLL(str(so))
        u, buf = ct.c_uint, ct.c_char_p
        lib.winding.argtypes = [u]
        lib.prepare.argtypes = [buf, u, u, ct.POINTER(u)]
        lib.decode.argtypes = [buf, u, buf, ct.c_size_t, ct.POINTER(u), u]
        lib.decode.restype = ct.POINTER(ct.c_uint32)
        lib.release.argtypes = [lib.decode.restype]
        lib.release.restype = None
        synthetic(lib)
        extracted = root/'modding/extracted'
        paths = [extracted/(name+'.LVL') for name in originals]
        for path in paths + sorted((root/'modding/built').glob('*.LVL')):
            world = World(path.read_bytes())
            table = world.data[world.textures:world.kinds]
            pages, blend, width = layout(lib, table, 128)
            modes = [p >> 4 & 3 for p in pages]
            counts = len(pages), modes.count(1), modes.count(2)
            if path.parent == extracted:
                assert counts == originals[path.stem] and 3 not in modes, (path, counts)
                if path.stem == 'FEDSHIP':
                    fedship(lib, table, path.with_suffix('.VRJ').read_bytes())
            print(path.parent.name, path.stem, len(pages), 'tiles,', sum(map(bool, blend)),
                  'blend slots, atlas width with 128 reserved:', width)


if __name__ == '__main__':
    main()
