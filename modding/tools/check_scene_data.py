"""Linux host: nice -n12 python3 -IB modding/tools/check_scene_data.py"""
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "web"))
from scene_data import sections

disc = (root / "disc/SLES_020.34").read_bytes()
assets = sections(disc)
for tag, offset, size in [
    ("SCOL", 0x683bc, 84), ("SMAP", 0x68db8, 256),
    ("SLIT", 0x69b28, 88), ("SGLO", 0x72c80, 128), ("SFAL", 0x72f00, 64),
]:
    assert assets[tag] == disc[offset:offset+size], tag


def original(index):
    pointer, = struct.unpack_from("<I", disc, 0x68844 + index * 4)
    if not pointer:
        return b""
    start = pointer - 0x8000f800
    return disc[start:disc.index(0, start)]


# Run the actual label, inventory and intro readers without Windows or GL.
movies = (root / "native/movies.h").read_text()
intro = movies[movies.index("static int levelMovie"):movies.index("static void movieDraw")]
source = r"""
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8;
typedef unsigned short WCHAR;
enum { TEXT_LOAD_GAME=195, itemOffset=6, itemBytes=5 };
static u8 D_800B7D0C[16];
static int D_800B8894;
#define CHECK assert
static u8 labels[196*64];
static const u8 *assetBlock(const char *tag,size_t *length){
    assert(!strcmp(tag,"SLBL"));
    *length=sizeof labels;
    return labels;
}
static int assetRead(const char *tag,void *dest,size_t size){
    assert(!strcmp(tag,"SART"));
    return fread(dest,1,size,stdin)==size;
}
#include "item_data.h"
""" + intro + r"""
int main(void){
    assert(fread(labels,1,sizeof labels,stdin)==sizeof labels);
    WCHAR text[64];
    for(unsigned i=0;i<=TEXT_LOAD_GAME;i++){
        int n=discLabel(i,text);
        assert(!text[n]);
        fwrite(text,sizeof *text,n+1,stdout);
    }
    assert(!discLabel(196,text) && !text[0]);
    labels[0]=0xe9;
    assert(discLabel(0,text)==1 && text[0]==233);
    loadItemArt();
    fwrite(itemArt,1,sizeof itemArt,stdout);
    for(unsigned i=0;i<11;i++)putchar((unsigned char)levelMovie(i));
    assert(levelMovie(11)==-1);
    (void)traceItemChanges;
}
"""
with TemporaryDirectory() as work:
    binary = Path(work) / "check"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                    "-I", "native", "-x", "c", "-", "-o", binary], cwd=root,
                   input=source, text=True, check=True)
    result = subprocess.check_output([binary], input=assets["SLBL"] + assets["SART"])

expected = bytearray()
for i in range(196):
    label = original(i)
    if all(c >= 32 for c in label):
        expected.extend(label.decode("latin-1").encode("utf-16le"))
    expected.extend(b"\0\0")
for i in range(34):
    picture, index = struct.unpack_from("<HH", disc, 0x685a8 + 4*i)
    expected.extend(struct.pack("<I160s", picture, original(index)))
expected.extend(disc[0x684a8:0x684b3])
assert result == expected
print("Scene data: 196 label results, 34 inventory entries, 11 intros, captions and lights passed")
