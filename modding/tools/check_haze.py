"""Linux host: nice -n 10 python3 -IB modding/tools/check_haze.py"""
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
tmp = Path('/tmp/opencode/show/phantom/native-editor/haze')
tmp.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(root / 'web'))
from scene_data import sections

disc = (root / 'disc/SLES_020.34').read_bytes()
data = disc[0x47890:0x47890+0x1e8]
packed = sections(disc)['SHAZ']
for offset, value in [(0x5f, 0x80), (0x1e4, 1), (4, 0)]:
    # Out-of-range color, missing sentinel, nonnegative slope.
    bad = bytearray(disc)
    bad[0x47890+offset] = value
    if offset == 4:
        bad[0x47895] = 0
    try:
        sections(bytes(bad))
    except ValueError:
        continue
    raise AssertionError(offset)

# Campaign order. Probe outside all rooms, then both sides of every face.
defaults = [(0,-524,34), (0,-1310,18), (0x1c1404,-1310,31),
            (0xa48c7c,-1800,24), (0xa48c7c,-1310,29), (0x7cbcd4,-1310,20),
            (0x7cbcd4,-1310,35), (0x7cbcd4,-1310,22), (0x6c8ca4,-1310,64),
            (0x848484,-1310,29), (0,-1310,4)]
cases = []
for level, (color, slope, bottom) in enumerate(defaults):
    rooms = []
    delta, = struct.unpack_from('<h', data, level*8+6)
    p = level*8+4+delta
    while delta and any(data[p:p+4]):
        y1,y0,x1,x0,z1,z0,w = struct.unpack_from('<6Bh', data, p)
        rooms.append(((x0,y0,z0), (x1,y1,z1), w, p+4-w))
        p += 8
    assert len(rooms) == [7,0,0,3,3,1,5,0,17,2,9][level]
    points = {(65535,)*3}
    for lo, hi, *_ in rooms:
        for axis in range(3):
            for edge in (lo, hi):
                for side in (-1, 0):
                    pt = [(a+b)*128 for a,b in zip(lo,hi)]
                    pt[axis] = edge[axis]*256+side
                    points.add(tuple(pt))
    for pt in sorted(points):
        c, b = color, bottom
        for lo,hi,w,address in rooms:
            if all(a*256 <= v < h*256 for a,v,h in zip(lo,pt,hi)):
                if w > 0:
                    b = w
                    break
                c, = struct.unpack_from('<I', data, address)
        cases.append((level, *(v-32768 for v in pt), c, slope, b*256))

source = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define NATIVE_GAME_DATA_H
static int assetRead(const char *tag,void *dest,size_t size){
    assert(!strcmp(tag,"SHAZ"));
    return fread(dest,1,size,stdin)==size;
}
#include "haze.h"
int main(void){
    for(int i=0;i<2;i++){
        assert(!hazeLoad());
        assert(!hazeAt(8,0,0,0,0,0).slope);
    }
    assert(hazeLoad());
    int l,x,y,z,s,b;
    unsigned c;
    while(scanf("%d%d%d%d%u%d%d",&l,&x,&y,&z,&c,&s,&b)==7){
        WorldHaze h=hazeAt(l,x,y,z,0,0);
        assert(h.color==c && h.slope==s && h.bottom==b);
    }
    assert(feof(stdin));
    // FEDSHIP.LVL cameraAt, then just above the opening room's lower face.
    WorldHaze h=hazeAt(0,-1460,6272,-22016,0,-23);
    assert(!h.color && h.slope==-524 && h.bottom==34*256);
    assert(hazeAt(0,-1460,6272,-21760,0,-23).bottom==38*256);
    assert(hazeAt(0,-1460,6272,-21760,0,0).bottom==39*256);
    int boundary=0x3500-32768;
    h=hazeAt(8,0,0,boundary,-21,27);
    assert(h.color==0x6c8ca4 && h.slope==-1310);
    assert(!hazeAt(8,0,0,boundary-1,-21,27).color);
    h=hazeAt(8,7*256,-80*256,boundary,-21,27);
    assert(h.color==0x282828 && h.bottom==46*256);
    assert(!hazeAt(-1,0,0,0,0,0).slope && !hazeAt(11,0,0,0,0,0).slope);
    assert(!hazeLoad() && !hazeAt(8,0,0,0,0,0).slope);
}
'''
with TemporaryDirectory(dir=tmp) as work:
    binary = Path(work)/'check'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic',
                    '-I','native','-x','c','-','-o',binary], cwd=root,
                   input=source, text=True, check=True)
    bad_count = packed[:7]+b'\xff'+packed[8:]
    bad_slope = packed[:4]+b'\0\0'+packed[6:]
    probes = ''.join(' '.join(map(str,row))+'\n' for row in cases).encode()
    subprocess.run([binary], cwd=root, check=True, input=bad_count+bad_slope+packed+probes)
print(f'Haze: 11 levels, {len(cases)} probes, FEDSHIP opening, BIGCITY and invalid data passed')
