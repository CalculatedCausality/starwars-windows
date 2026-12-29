"""Linux: nice -n 10 python3 -IB modding/tools/check_backdrops.py"""
import os
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
native = root / 'native'
tmp = Path('/tmp/opencode/show/phantom/native-editor/backdrops')

# Campaign only. Parts, faces, faces with FAR_HAZE in the supplied streams.
campaign = {
    'ASSAULT': (29, 329, 304), 'BIGCITY': (97, 851, 851),
    'ESPA': (0, 0, 0), 'FEDSHIP': (46, 293, 0), 'FINAL': (26, 192, 192),
    'GARDEN': (9, 44, 33), 'GUNGA': (0, 0, 0), 'MAUL': (0, 0, 0),
    'QUEEN': (29, 329, 304), 'RACE': (0, 0, 0), 'SWAMP': (0, 0, 0),
}

viewer = (native / 'viewer.c').read_text()
city = (native / 'city.h').read_text()
source = r'''
#include <stdio.h>
#include "world_tiles.h"
typedef uint8_t u8;
typedef int16_t s16;
typedef uint32_t u32;
typedef struct {float x,y,z;} Vec;
static u8 *D_8009A990,*D_8009A994,*D_8009A9A4;
static unsigned atlasSize;
'''
source += viewer[viewer.index('#define CHECK('):viewer.index('static int useBuilt')]
source += city[:city.index('static void drawCity')]
source += r'''
int main(int argc,char **argv){
    CHECK(argc==3);
    length=atoi(argv[1]);
    unsigned size=atoi(argv[2]);
    file=malloc(length);
    u8 *vrj=malloc(size);
    CHECK(file && vrj && fread(file,1,length,stdin)==length && fread(vrj,1,size,stdin)==size);
    unsigned h=word(span(20,4));
    D_8009A990=span(h+28+word(span(h+8,4)),12);
    D_8009A994=span(h+28+word(span(h+12,4)),0);
    D_8009A9A4=span(h+28+word(span(h+24,4)),4);
    unsigned count=(D_8009A994-D_8009A990+12)/24,extra[128];
    WorldTiles tiles;
    CHECK(worldTilesInit(&tiles,D_8009A990,count,128));
    atlasSize=tiles.size;
    unsigned total=cityPictures(count,extra);
    CHECK(total>=count && total<=count+128);
    u32 *pixels=worldPixels(&tiles,vrj,size,extra,total);
    CHECK(pixels);
    unsigned result[]={atlasSize,cityCount,total};
    fwrite(result,sizeof result,1,stdout);
    fwrite(extra,sizeof *extra,total-count,stdout);
    if(cityCount)fwrite(cityMesh,sizeof *cityMesh,cityCount,stdout);
    Vec view[2];
    while(fread(view,sizeof *view,2,stdin)==2){
        if(!view[1].x && !view[1].y && !view[1].z)break;
        if(cityCount)fwrite(cityOrder(view[0],view[1]),sizeof(unsigned),cityCount,stdout);
    }
    unsigned slot;
    while(fread(&slot,sizeof slot,1,stdin)){
        CHECK(slot<total);
        for(unsigned y=0;y<64;y++)
            fwrite(pixels+worldSlot(&tiles,slot)+y*atlasSize,4,64,stdout);
    }
    free(pixels);free(tiles.tile);free(cityMesh);free(vrj);free(file);
    return ferror(stdout);
}
'''


def reference(data):
    # hand1.c: use the box rejection jump to bound each part independently
    # of cityPictures' two end-marker loops.
    def word(p):
        return struct.unpack_from('<I', data, p)[0]

    h = word(20)
    table = data[h+28+word(h+8):h+28+word(h+12)]
    count = len(range(0, len(table)-11, 24))
    start = h+28+word(h+24)
    while word(start):
        start += 4
    start += 4
    p = start + word(start)
    pictures, extra = [], []
    for t in range(start+4, p, 12):
        if not word(t):
            break
        d = word(t)-2
        assert 0 <= d < len(table)//12 and t+12 <= p, (t, d)
        slot = d//2
        page, a, b = struct.unpack_from('<III', table, 12*d)
        if d % 2 or page & 0x30:
            slot = count+len(extra)
            extra.append(d)
        # prepareDistantTerrainTextures adds the packed page origin first.
        origin = page >> 15
        at = origin | origin << 16
        packed = struct.pack('<II', (a+at) & 0xffffffff, (b+at) & 0xffffffff)
        uv = [(x+y-(origin >> (8*(i % 2)))) % 256
              for i, (x, y) in enumerate(zip(packed, data[t+4:t+12]))]
        pictures.append((slot, d, page, uv))

    parts = hazy = 0
    faces = []
    while word(p):
        head = word(p)
        bias = struct.unpack_from('<i', data, p)[0] >> 23
        end = p + 4*((head >> 3) & 255)
        x, y, z = struct.unpack_from('<bxbB', data, p+4)
        q = p+4*(2+(head & 7))
        corners = []
        while q < end:
            dx, dz, dy, flags = data[q:q+4]
            assert not flags & 32, (q, flags)
            corners.append((256*x+32*dx, 256*y+32*dy, 256*((z & 127)-128)+32*dz,
                            (flags & 31)/16, bool(flags & 64)))
            q += 4
            if flags & 128:
                break
        assert 0 < len(corners) <= 64 and q < end, hex(p)
        for offset in range(q, end, 4):
            face = word(offset)
            assert (face >> 31) == (offset == end-4), hex(offset)
            quad = [corners[face >> shift & 63] for shift in (7, 13, 19, 25)]
            # drawCity batches fog by the first vertex of each quad.
            assert len({c[-1] for c in quad}) == 1, hex(offset)
            hazy += quad[0][-1]
            faces.append((offset, quad, pictures[face & 127], bias))
        parts += 1
        p = end
    return count, extra, pictures, faces, (parts, len(faces), hazy)


def painter_order(faces, eye, forward):
    buckets = []
    far = []
    for i, (_, quad, _, bias) in enumerate(faces):
        z = [sum((p[k]-eye[k])*forward[k] for k in range(3)) for p in quad]
        depth = sum(max(0, min(65535, int(d))) for d in z)//32 + bias
        if 0 <= depth < 1024:
            buckets.append((depth, i))
        else:
            # The comparison uses signed depth, the stored value is a halfword.
            at = next((j for j, (stored, _) in enumerate(far) if stored < 4*depth), len(far))
            far.insert(at, ((4*depth) % 65536, i))
    return [i for _, i in far + sorted(buckets, reverse=True)]


def check(exe, level, vrj):
    data = level.read_bytes()
    count, extra, pictures, faces, stats = reference(data)
    assert stats == campaign[level.stem], stats
    slots = {slot: (d, page) for slot, d, page, uv in pictures}
    views = [((2752, -4000, -21000), (0, 1, 0)),
             ((-1380, 6388, -21866), (0, -1, 0)),
             ((-11340, -11520, -13000), (1, 0, 0)),
             ((0, 0, 0), (0, 0, -1))]
    cameras = b''.join(struct.pack('<6f', *eye, *forward) for eye, forward in views)
    request = data + vrj + cameras + bytes(24) + struct.pack(f'<{len(slots)}I', *slots)
    result = subprocess.run([exe, str(len(data)), str(len(vrj))], input=request,
                            stdout=subprocess.PIPE, check=True, cwd=exe.parent).stdout
    width, vertices, total = struct.unpack_from('<III', result)
    assert vertices == 6*len(faces) and total == count+len(extra), (vertices, total)
    assert list(struct.unpack_from(f'<{len(extra)}I', result, 12)) == extra
    pos = 12+4*len(extra)
    samples = {slot: set() for slot in slots}
    for offset, quad, (slot, d, page, uv), bias in faces:
        row, col = divmod(slot, width//64)
        for k in (0, 1, 2, 2, 1, 3):
            x, y, z, light, fog = quad[k]
            u, v = uv[k*2:k*2+2]
            assert u < 64 and v < 64, (hex(offset), d, u, v)
            expected = (x, y, z, (64*col+u+.5)/width, (64*row+v+.5)/width,
                        light, light, light, fog, bias)
            got = struct.unpack_from('<8fii', result, pos)
            assert got == expected and all(0 <= f < 1 for f in got[3:5]), (
                hex(offset), k, got, expected)
            pos += 40
        samples[slot].update((u, v) for u in range(min(uv[::2]), max(uv[::2])+1)
                             for v in range(min(uv[1::2]), max(uv[1::2])+1))

    for eye, forward in views:
        order = painter_order(faces, eye, forward)
        indices = struct.unpack_from(f'<{vertices}I', result, pos)
        pos += vertices*4
        assert indices == tuple(6*i+j for i in order for j in range(6)), (eye, forward)
        if level.stem in ('ASSAULT', 'QUEEN') and forward == (0, 1, 0):
            # Coplanar at z=-25088. The -170 offset puts 176 over 179
            # despite the larger average camera depth (980 vs 964 buckets).
            assert faces[176][3] == -170 and order.index(179) < order.index(176)
    stride = int.from_bytes(vrj[:2], 'little')
    for slot, (d, page) in slots.items():
        # Compare the actual atlas against the original 4-bit VRJ and CLUT.
        pal = 4+2*(stride*((page >> 6) & 255)+16*(d % 2))
        colors = struct.unpack_from('<16H', vrj, pal)
        for u, v in sorted(samples[slot]):
            sx = ((page & 15)-5)*256 + ((page >> 15) & 255) + u
            sy = ((page >> 23) & 255) + v
            assert 0 <= sx < 4*stride and sy < 256, (d, sx, sy)
            byte = vrj[4+2*stride*sy+sx//2]
            c = colors[(byte >> (4*(sx % 2))) & 15]
            rgb = bytes(((c >> shift) & 31)*255//31 for shift in (0, 5, 10))
            expected = rgb + bytes([255 if c else 0])
            i = pos+4*(64*v+u)
            assert result[i:i+4] == expected, (slot, d, hex(page), u, v, hex(c),
                                               result[i:i+4].hex(), expected.hex())
        pos += 64*64*4
    assert pos == len(result)
    print(f'{level.parent.name}/{level.name}: parts, quads, hazy={stats}; extra={extra}')


def main():
    tmp.mkdir(parents=True, exist_ok=True)
    failures = []
    with TemporaryDirectory(dir=tmp) as work:
        exe = Path(work) / 'backdrops'
        subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Werror', '-Wno-unused-function',
                        '-I', native, '-x', 'c', '-', '-o', exe], input=source, text=True,
                       check=True, cwd=work, env=dict(os.environ, TMPDIR=work))
        for name in campaign:
            original = root / 'modding/extracted' / (name+'.LVL')
            built = root / 'modding/built' / original.name
            for level in (original, built):
                if level == built and not level.exists():
                    continue
                palette = level.with_suffix('.VRJ')
                if not palette.exists():
                    palette = original.with_suffix('.VRJ')
                try:
                    check(exe, level, palette.read_bytes())
                except (AssertionError, IndexError, struct.error, subprocess.CalledProcessError) as e:
                    failures.append(f'{level.relative_to(root)}: {e!r}')
    if failures:
        raise SystemExit('\n'.join(failures))


if __name__ == '__main__':
    main()
