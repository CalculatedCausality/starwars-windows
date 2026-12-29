"""Run with nice -n 10 python3 -IB modding/tools/check_world_groups.py."""
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[2]


def fedship():
    """Read just the spawn floor and centre window, independent of the viewer."""
    data = (ROOT / "modding/extracted/FEDSHIP.LVL").read_bytes()

    def word(at):
        return struct.unpack_from("<I", data, at)[0]

    world = word(20)
    base = world + 28
    tiles = base + word(world + 8)
    kinds = base + word(world + 12)

    def block(y, z):
        # x=-1460: cell -6. These three blocks each have one part.
        cell = base + 8 * ((y + 128 - data[world + 4]) * 256 + 122)
        bounds, blocks = word(cell), word(cell + 4)
        low = (bounds >> 18) & 127
        assert low <= z + 128 < bounds >> 25
        b = word(base + 4 * ((blocks & 0x1ffff) + z + 128 - low))
        part = base + ((b >> 9) & 0xffffc)
        head = word(part)
        assert not head & 32
        first = part + 4 * (1 + (head & 31))
        faces = [word(first + 4*i) for i in range(1 + ((head >> 6) & 63))]
        assert all(w >> 27 and w & 4095 for w in faces)
        return b & 255, blocks, [w & 4095 for w in faces]

    tag, _, floor = block(24, -87)
    flags = word(kinds + 8 * floor[0])
    assert floor == [2139] and tag == 0x81 and not flags & 0x80080
    lines = [f"worldGroupsTick(&g,1,{flags}u,{tag});",
             "assert(g.bits==0x81 && g.step[0]<0 && g.step[7]<0 && g.step[5]>0);"]
    for z, checks in [(-86, (2076, 2068, 2069)), (-85, (2070, 2071, 2072))]:
        _, blocks, faces = block(23, z)
        assert blocks >> 24 == 0x20
        for kind in checks:
            assert kind in faces
            what = word(kinds + kind * 8 + 4)
            page = word(tiles + 24 * (what & 4095))
            cuts = kind == checks[0]
            assert what >> 24 == 255 and bool(what & 0x800000) == cuts
            assert page & 0x4030 == (0 if cuts else 0x4020)
            lines.append(f"window(&g,{what}u,{blocks}u,{page}u,{int(cuts)});")
    return "\n".join(lines)


SOURCE = r"""
#include <assert.h>
#include <stddef.h>
#include "world_groups.h"

static void window(WorldGroups *g,uint32_t what,uint32_t cell,uint32_t page,int cuts){
    g->brightness[5]=255;
    WorldGroupDraw d=worldGroupFace(g,what,cell,page);
    assert(d.scale==256 && !d.gray && d.mode==(cuts?0u:2u));
    g->brightness[5]=128;
    d=worldGroupFace(g,what,cell,page);
    if(cuts)assert(d.scale==256 && d.mode==1 && !d.gray);
    else assert(d.scale==64 && d.gray==109 && d.mode==2);
    g->brightness[5]=0;
    assert(!worldGroupFace(g,what,cell,page).scale);
}

int main(void){
    WorldGroups g={{1,250,0,0,0,0,0,0},{8,12,0,0,0,4,0,9},0};
    worldGroupsTick(NULL,1,0,1);
    assert(worldGroupFace(NULL,0xff800001,0xff000000,0x20).mode==2);
    assert(worldGroupFace(NULL,0xff800001,0xff000000,0x20).scale==256);
    assert(!worldGroupFace(NULL,0xff800000,0,0).scale);
    worldGroupsTick(&g,1,0,1);
    assert(!g.brightness[0] && g.brightness[1]==255 && g.step[0]==-8);
    worldGroupsTick(&g,0,0,0);
    worldGroupsTick(&g,1,0x80,0);
    worldGroupsTick(&g,1,0x80000,0);
    assert(g.bits==1 && g.step[0]==-8 && g.brightness[5]==16);
    worldGroupsTick(&g,1,0,0);
    assert(!g.bits && g.brightness[0]==8);
    worldGroupsTick(&g,1,0,0);
    assert(g.brightness[0]==16);
    assert(worldGroupBrightness(&g,0x03000001,0)==16);
    assert(worldGroupBrightness(&g,0xff000001,0x02000000)==256);
    assert(worldGroupBrightness(&g,1,0xff000000)==256);
    /* Synthetic state: these rates are test inputs, not original defaults. */
    FEDSHIP
    for(unsigned b=0;b<256;b++){
        g.brightness[0]=(uint8_t)b;
        unsigned left=16*((b+1)/16);
        assert(worldGroupBrightness(&g,0x01000001,0)==left);
        WorldGroupDraw cut=worldGroupFace(&g,0x01800001,0,0);
        assert(cut.scale==(b<127?0u:256u));
        assert(!cut.gray && cut.mode==(unsigned)(b>=127 && b<191));
        for(unsigned mode=0;mode<4;mode++){
            WorldGroupDraw d=worldGroupFace(&g,0x01000001,0,mode<<4);
            if(!left || left==256){
                assert(d.scale==left && !d.gray && d.mode==(left?mode:0));
            }else{
                unsigned scale=mode?left/2:left;
                assert(d.scale==scale && d.gray==(283-scale)/2);
                assert(d.mode==(mode==3?4u:2u));
            }
        }
    }
    return 0;
}
"""


if __name__ == "__main__":
    source = SOURCE.replace("FEDSHIP", fedship())
    with TemporaryDirectory(dir="/tmp/opencode", prefix="world-groups-") as tmp:
        exe = Path(tmp) / "check"
        subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-pedantic",
                        "-I", ROOT / "native", "-x", "c", "-", "-o", exe],
                       input=source, text=True, cwd=tmp, check=True)
        subprocess.run([exe], cwd=tmp, check=True)
    print("World groups: transitions, 256 brightness levels, four modes and FEDSHIP floor/window passed")
