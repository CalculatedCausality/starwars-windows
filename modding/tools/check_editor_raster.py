"""Linux: python3 -IB modding/tools/check_editor_raster.py [preview-directory]"""
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from level_names import BATTLE_VARIANTS

ROOT = Path(__file__).resolve().parents[2]
HARNESS = r'''
#include <assert.h>
#include <stdio.h>
#define min(a,b) forbidden
#define max(a,b) forbidden
#define near
#define far
#include "raster.h"

static void sample(void){
    uint8_t desc[48]={5,0,0,0, [24]=5, [25]=1};
    uint8_t strips[4+16*512]={16,0,0,0,0x11,0x21,31,0,0,124,
                              [4+4*32+2]=224,3};
    EdTriangle faces[2]={0};
    EdTerrain t={.tri=faces,.triangles=2,.textures=2};
    EdAtlas a;
    char err[160];
    assert(edAtlasRead(&a,desc,sizeof desc,&t,strips,sizeof strips,0,err));
    for(int i=0;i<2;i++){
        faces[i].texture=i;
        faces[i].p[0]=(EdVertex){-2,-2,-8+i,0,0};
        faces[i].p[1]=(EdVertex){2,-2,-8+i,4,0};
        faces[i].p[2]=(EdVertex){-2,2,-8+i,0,0};
    }
    int z;
    uint32_t p[25];
    assert(edGround(&t,0,-1,32767,&z,NULL) && z==-7);
    assert(edRaster(&t,&a,p,5,5,0,0,1,z) && p[17]==0xff00 && p[7]==0x101820);
    assert(edRaster(&t,&a,p,5,5,0,0,1,z-1) && p[17]==0xff0000 && p[18]==255);
    faces[1].p[1].z=-8;
    faces[1].p[0].z=faces[1].p[2].z=-8;
    assert(edRaster(&t,&a,p,5,5,0,0,1,z) && p[17]==0xff0000);
    faces[1].flags=0x40000;
    assert(edRaster(&t,&a,p,5,5,0,0,1,z) && p[17]==0xff00);
    assert(!edRaster(&t,&a,p,5,5,0,0,NAN,z));
    assert(!edRaster(&t,&a,p,5,5,0,0,0,z));
    edAtlasFree(&a);
    assert(edAtlasRead(&a,desc,sizeof desc,&t,strips,sizeof strips,1,err));
    assert(edRaster(&t,&a,p,5,5,0,0,1,-8) && p[18]==0x101820);
    edAtlasFree(&a);
}

int main(int argc,char **argv){
    assert(argc==8);
    sample();
    size_t n=strtoul(argv[1],NULL,10),m=strtoul(argv[2],NULL,10);
    uint8_t *lvl=malloc(n),*vrj=malloc(m);
    assert(lvl && vrj && fread(lvl,1,n,stdin)==n && fread(vrj,1,m,stdin)==m);
    int city=atoi(argv[3]);
    EdTerrain t;
    EdAtlas a;
    char err[160];
    assert(edTerrainRead(&t,lvl,n,city,err));
    assert(!edAtlasRead(&a,lvl,t.textureOffset+24*t.textures-1,&t,vrj,m,city,err) && *err);
    assert(!edAtlasRead(&a,lvl,n,&t,vrj,m-1,city,err) && *err);
    assert(!edAtlasRead(&a,lvl,n,&t,vrj,3,city,err) && *err);
    assert(edAtlasRead(&a,lvl,n,&t,vrj,m,city,err));
    free(lvl);
    free(vrj);
    static uint32_t pixels[1024*768];
    assert(edRaster(&t,&a,pixels,1024,768,atof(argv[4]),atof(argv[5]),atof(argv[6]),atoi(argv[7])));
    assert(fwrite(pixels,sizeof pixels,1,stdout)==1);
    edAtlasFree(&a);
    edAtlasFree(&a);
    edTerrainFree(&t);
}
'''

views = {'FEDSHIP': (200, 9800, .083, 32767),
         'BIGCITY': (2400, -20800, .072, 32767)}


def run(exe, path):
    level = path.read_bytes()
    name = path.stem
    source = 'BATTLE' if name in BATTLE_VARIANTS else name
    art = path.with_name(source+'.VRJ')
    if not art.exists():
        art = ROOT/'modding'/'extracted'/art.name
    strips = art.read_bytes()
    view = views.get(name, (0, -9000, .014, 32767))
    args = (len(level), len(strips), int(name == 'BIGCITY'), *view)
    raw = subprocess.check_output([exe, *map(str, args)], input=level+strips)
    assert len(raw) == 1024*768*4
    count = 1024*768 - raw.count(b'\x20\x18\x10\x00')
    assert count > 0, path
    print(path.parent.name, name, count)
    if name in views and len(sys.argv) == 2 and path.parent.name == 'extracted':
        from PIL import Image
        Image.frombytes('RGB', (1024, 768), raw, 'raw', 'BGRX').save(Path(sys.argv[1])/(name+'.png'))


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp)/'raster'
        subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic',
                        '-O2', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                        '-no-pie', '-I', ROOT/'native/editor', '-x', 'c', '-', '-lm', '-o', exe],
                       input=HARNESS.encode(), check=True)
        for folder in ('extracted', 'built'):
            paths = sorted((ROOT/'modding'/folder).glob('*.LVL'))
            assert paths, folder
            for path in paths:
                run(exe, path)
