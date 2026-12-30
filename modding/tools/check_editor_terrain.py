"""Run on Linux: python3 -B modding/tools/check_editor_terrain.py (GCC + sanitizers)."""
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from level_names import BATTLE_VARIANTS, CAMPAIGN, CUSTOM
from map import World


ROOT = Path(__file__).resolve().parents[2]
HARNESS = r'''
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static int calls, failAt;
static void *grow(void *p,size_t n){
    if(++calls==failAt)return NULL;
    return realloc(p,n);
}
#define realloc grow
#define near
#define far
#define min(a,b) forbidden
#define max(a,b) forbidden
#include "terrain.h"
#undef realloc

static void ground(void){
    EdTriangle faces[7]={0};
    EdTerrain t={.tri=faces,.triangles=7};
    for(int i=0;i<7;i++){
        faces[i].p[0]=(EdVertex){-100,-100,-100,0,0};
        faces[i].p[1]=(EdVertex){100,-100,-100,0,0};
        faces[i].p[2]=(EdVertex){-100,100,-100,0,0};
    }
    faces[0].p[1].z=0;
    faces[1].flags=1;
    faces[2].flags=8;
    faces[3].flags=0x80000000u;
    faces[4].p[1].z=300;
    faces[5].p[1].x=-100;
    for(int j=0;j<3;j++)faces[6].p[j].z=100;
    int z,i;
    assert(edGround(&t,0,-50,-100,&z,&i) && z==-50 && i==0);
    assert(edGround(&t,0,-50,INT32_MIN,&z,NULL) && z==-50);
    assert(edGround(&t,0,-50,INT32_MAX,&z,&i) && z==100 && i==6);
    assert(!edGround(&t,80,80,0,&z,NULL));
    assert(!edGround(&t,INT32_MIN,INT32_MAX,0,&z,NULL));
    faces[1].flags=0x40000;
    assert(edGround(&t,-100,-100,-100,&z,&i) && z==-100 && i==1);
}

int main(int argc,char **argv){
    assert(argc==3);
    ground();
    size_t n=strtoul(argv[1],NULL,10);
    uint8_t *data=malloc(n?n:1);
    assert(data && fread(data,1,n,stdin)==n);
    int city=atoi(argv[2]);
    char err[160];
    EdTerrain t;
    if(!edTerrainRead(&t,data,n,city,err)){
        assert(*err && !t.tri && !t.slot && !t.triangles && !t.slots && !t.materials && !t.movers);
        puts(err);
        free(data);
        return 2;
    }
    int counts[]={t.slots,t.triangles,t.materials,t.movers,t.textures,(int)t.textureOffset};
    assert(fwrite(counts,sizeof counts,1,stdout)==1);
    assert(fwrite(t.slot,sizeof *t.slot,t.slots,stdout)==(size_t)t.slots);
    assert(fwrite(t.tri,sizeof *t.tri,t.triangles,stdout)==(size_t)t.triangles);
    edTerrainFree(&t);
    edTerrainFree(&t);
    if(city){
        int total=calls;
        for(failAt=1;failAt<=total;failAt++){
            calls=0;
            assert(!edTerrainRead(&t,data,n,city,err));
            assert(*err && !t.slot && !t.tri && !t.slots && !t.triangles);
        }
    }
    free(data);
    return 0;
}
'''


def check(exe, path):
    data = path.read_bytes()
    city = path.stem.upper() == 'BIGCITY'

    def run(buf, expected):
        result = subprocess.run([exe, str(len(buf)), str(int(city))], input=buf,
                                stdout=subprocess.PIPE)
        if result.returncode != expected:
            raise RuntimeError((path, result.returncode, result.stdout[:80]))
        return result.stdout

    raw = run(data, 0)
    world = World(data)
    blocks = list(world.blocks())
    uses = Counter(b[3] for b in blocks)
    states = world.base + world.word(world.base - 4)
    movers = 0
    while world.word(states + 4*movers):
        movers += 1
    slots, triangles, materials, count, textures, offset = struct.unpack_from('<6i', raw)
    assert (slots, materials, count, textures, offset) == (
        len(blocks), (world.rows-world.kinds)//8, movers,
        (world.kinds-world.textures)//24, world.textures)
    pos = 24 + 24*slots
    for index, (x, y, z, p, word) in enumerate(blocks):
        if city:
            if z >= -16384:
                y -= 17920
                z += 2560
            else:
                z -= 2560
        assert struct.unpack_from('<3iIIi', raw, 24+24*index) == (
            x, y, z, p, word, uses[p] > 1), (path, index)
        for kind, flags, texture, points in world.faces(x, y, z, word):
            uv = world.textures + texture*24 + 4
            verts = [(*pt, *data[uv+2*i:uv+2*i+2]) for i, pt in enumerate(points)]
            for a, b, c in [(0, 1, 2), (2, 1, 3)][:len(points)-2]:
                assert struct.unpack_from('<15iI3i', raw, pos) == (
                    *verts[a], *verts[b], *verts[c], flags, kind, texture, index), (path, index, pos)
                pos += 76
    assert pos == len(raw) == 24 + 24*slots + 76*triangles
    print(path.parent.name, path.name, slots, 'slots,', triangles, 'triangles,', movers, 'movers')
    if city:
        assert any(n > 1 for n in uses.values()) and any(not b[4] for b in blocks)
        for size in (0, 23, world.base-1, world.textures, world.lights, states+4*movers+3):
            run(data[:size], 2)
        x, y, _, slot, _ = next(b for b in blocks if b[4])
        cell = world.base + 8*((y//256+128-world.first)*256+x//256+128)
        for where, value in ((0x14, 0xfffffffc), (world.base-20, 0xffffffff),
                             (world.rows, 0xffff), (cell, 127<<18), (cell+4, 0x1ffff),
                             (slot, 0x1fffffff)):
            corrupted = bytearray(data)
            struct.pack_into('<I', corrupted, where, value)
            run(corrupted, 2)
    return slots, triangles


if __name__ == '__main__':
    levels = [ROOT/'modding/extracted'/f'{name}.LVL' for name in CAMPAIGN]
    assert len(levels) == 11
    levels += [ROOT/'modding/built'/f'{name}.LVL' for name in CUSTOM + BATTLE_VARIANTS]
    with tempfile.TemporaryDirectory() as tmp:
        binary = Path(tmp)/'terrain'
        subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic',
                        '-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                        '-no-pie', '-I', ROOT/'native/editor', '-x', 'c', '-', '-lm',
                        '-o', binary], input=HARNESS.encode(), check=True)
        totals = [check(binary, level) for level in levels]
        print(len(levels), 'LVLs:', sum(s for s, _ in totals), 'slots,',
              sum(t for _, t in totals), 'triangles verified')
