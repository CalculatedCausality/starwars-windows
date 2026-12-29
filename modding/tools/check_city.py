"""Linux host: nice -n 10 python3 -IB modding/tools/check_city.py"""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
city = (root / 'native/city.h').read_text()
viewer = (root / 'native/viewer.c').read_text()
level = root / 'modding/extracted/BIGCITY.LVL'
ship = level.with_name('FEDSHIP.LVL')

source = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK assert
typedef unsigned char u8;
typedef signed char s8;
typedef short s16;
typedef unsigned u32;
typedef float GLfloat;
typedef struct {float x,y,z;} Vec;
static Vec eye;
static u8 header[28], *D_8009A998=header+28, *D_8009A990, *D_8009A994, *D_8009A9A4, *file;
static unsigned length,atlasSize;
static int terrainDraw,*mesh;
static unsigned calls, ranges[8][2];
static void worldOpaque(int *g,int *v,unsigned first,unsigned count){
    assert(g==&terrainDraw && v==mesh && count && calls<8);
    ranges[calls][0]=first;
    ranges[calls++][1]=count;
}
'''
source += viewer[viewer.index('static u32 word'):viewer.index('static int useBuilt')]
source += city[:city.index('static void drawCity')]
source += city[city.index('typedef struct {unsigned first;'):]
source += '''
static void draw(int bottom){
    unsigned fixedVertices=42,movingVertices=51;
    calls=0;
    cityDrawRuns(fixedVertices,bottom);
    worldOpaque(&terrainDraw,mesh,fixedVertices,movingVertices-fixedVertices);
}
static void expect(int full){
    draw(cityExterior()?-64:-128);
    if(full)assert(calls==2 && !ranges[0][0] && ranges[0][1]==42 && ranges[1][0]==42 && ranges[1][1]==9);
    else assert(calls==1 && ranges[0][0]==42 && ranges[0][1]==9);
}
int main(int argc,char **argv){
    // Eye cell (-1,-2). Adjacent visible blocks coalesce; gaps don't.
    eye=(Vec){-.5f,-257,0};
    cityRecord(0,-32,29,-64);
    cityRecord(6,30,-33,0);
    cityRecord(15,-33,0,0);
    cityRecord(18,31,0,0);
    cityRecord(21,0,-34,0);
    cityRecord(24,0,30,0);
    cityRecord(30,0,0,0);
    cityRecord(36,0,0,-65);
    draw(-64);
    assert(calls==3 && ranges[0][0]==0 && ranges[0][1]==15);
    assert(ranges[1][0]==30 && ranges[1][1]==6);
    assert(ranges[2][0]==42 && ranges[2][1]==9);
    draw(-65);
    assert(calls==3 && ranges[1][0]==30 && ranges[1][1]==12);

    cityRuns=0;
    cityRecord(0,0,0,-65);
    eye.z=-16384;expect(0);
    eye.z--;expect(1);
    header[0]=(u8)-2;header[1]=3; // signed world offsets
    for(int i=0;i<2;i++){
        eye=(Vec){(i?4:-12)*256,(i?-48:-58)*256,(i?-56:-48)*256};
        // The test block must be in the same horizontal neighbourhood
        // as the lift. Otherwise the 31-cell limit always hides it.
        cityRuns=0;
        cityRecord(0,eye.x/256,eye.y/256,-65);
        expect(0);
        eye.z--;expect(1);
        eye.x--;expect(0);
        eye.x+=1024;eye.y+=1023;expect(1);
        eye.y++;expect(0);
        eye.y--;eye.x++;expect(0);
    }
    free(cityRun);
    if(argc==3){
        length=strtoul(argv[1],NULL,10);
        file=malloc(length);
        assert(file && fread(file,1,length,stdin)==length);
        u8 *world=span(word(file+20),28), *parts=world+28;
        D_8009A990=parts+word(world+8);
        D_8009A994=parts+word(world+12);
        D_8009A9A4=parts+word(world+24);
        unsigned count=(word(world+12)-word(world+8)+12)/24,extra[128];
        atlasSize=4096;
        unsigned ship=atoi(argv[2]),total=cityPictures(count,extra);
        assert(cityCount==(ship?293:851)*6);
        if(!ship)assert(total==count+3);
        for(unsigned i=0;i<total-count;i++)assert((extra[i]&1) && extra[i]/2<count);
        unsigned used=0;
        int planet=0;
        for(unsigned i=0;i<cityCount;i++){
            CityVertex v=cityMesh[i];
            assert(v.haze==!ship);
            assert(v.u>=0 && v.u<1 && v.v>=0 && v.v<1);
            unsigned slot=(unsigned)(v.v*64)*64+(unsigned)(v.u*64);
            assert(slot<total);
            if(ship && slot==11){
                assert(v.p.x>=-3840 && v.p.x<=-1280 && v.p.y>=2560 && v.p.y<=3584);
                planet++;
            }
            if(slot>=count)used|=1u<<(slot-count);
        }
        if(ship)assert(planet);else assert(used==7);
        free(cityMesh);
        free(file);
    }
}
'''
with TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'city'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-x', 'c', '-', '-lm', '-o', exe],
                   input=source, text=True, check=True)
    if level.exists() and ship.exists():
        for index, path in enumerate((level, ship)):
            with path.open('rb') as data:
                subprocess.run([exe, str(path.stat().st_size), str(index)], stdin=data, check=True, cwd=tmp)
        print('World clipping, BIGCITY skyline and FEDSHIP distant terrain passed')
    else:
        subprocess.run([exe], check=True, cwd=tmp)
        print('World clipping passed; missing LVLs, meshes skipped')
