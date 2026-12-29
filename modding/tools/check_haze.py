"""Linux host: nice -n 10 python3 -IB modding/tools/check_haze.py"""
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
tmp = Path('/tmp/opencode/show/phantom/native-editor/haze')
tmp.mkdir(parents=True, exist_ok=True)
exe = root / 'disc/SLES_020.34'
with exe.open('rb') as f:
    f.seek(0x47890)
    data = f.read(0x1e8)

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
#include "haze.h"
int main(int argc,char **argv){
    assert(argc==2);
    FILE *f=fopen("disc/SLES_020.34","rb");
    assert(hazeLoad(f));
    fclose(f);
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
    unsigned char copy[hazeSize];
    for(int i=0;i<hazeSize;i++)copy[i]=hazeData[i];
    for(int i=0;i<3;i++){
        f=fopen(argv[1],"w+b");
        assert(f && !fseek(f,0x47890,SEEK_SET));
        if(i==1)copy[0x5f]=0x80; // color beyond table
        if(i==2){copy[0x5f]=0xff;copy[0x1e4]=1;} // missing final sentinel
        size_t n=hazeSize-(i==0);
        assert(fwrite(copy,1,n,f)==n && !hazeLoad(f));
        assert(!hazeAt(8,0,0,0,0,0).slope);
        fclose(f);
    }
}
'''
with TemporaryDirectory(dir=tmp) as work:
    binary = Path(work)/'check'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic',
                    '-I','native','-x','c','-','-o',binary], cwd=root,
                   input=source, text=True, check=True)
    subprocess.run([binary,Path(work)/'bad-table'], cwd=root, text=True, check=True,
                   input=''.join(' '.join(map(str,row))+'\n' for row in cases))
print(f'Haze: 11 levels, {len(cases)} probes, FEDSHIP opening, BIGCITY and invalid data passed')
