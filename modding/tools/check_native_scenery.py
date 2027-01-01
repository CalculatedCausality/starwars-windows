"""Linux: nice -n 10 python3 -IB modding/tools/check_native_scenery.py"""
import os
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'modding/tools'))
from map import World

expected = dict(ASSAULT=385, BIGCITY=156, ESPA=14, FEDSHIP=104, FINAL=110,
                GARDEN=121, GUNGA=614, MAUL=14, QUEEN=469, RACE=124, SWAMP=0)


def pictures(world):
    for x, y, z, _, block in world.blocks():
        if not block:
            continue
        pos = world.base + ((block >> 9) & 0xffffc)
        while True:
            head = world.word(pos)
            pos += 4 * (1 + (head & 31))
            for _ in range(1 + ((head >> 6) & 63)):
                face = world.word(pos)
                pos += 4
                kind = face & 4095
                if not kind:
                    kind = world.word(pos)
                    pos += 4
                if not face >> 27:
                    yield x, y, z, block, face, kind, world.word(pos)
                    pos += 4
            if not head & 32:
                break


def records(name):
    level = root / 'modding/extracted' / (name + '.LVL')
    w = World(level.read_bytes())
    vrj = level.with_suffix('.VRJ').read_bytes()
    stride = int.from_bytes(vrj[:2], 'little')
    assert len(vrj) == 4 + 512 * stride and stride >= 16
    data = bytearray(struct.pack('<III', w.kinds-w.textures, w.rows-w.kinds, expected[name]))
    data.extend(w.data[w.textures:w.rows])
    count = 0
    for x, y, z, block, face, kind, place in pictures(w):
        assert block >> 29 == 0 and w.kinds + 8*(kind+1) <= w.rows
        tex = w.word(w.kinds+8*kind+4) & 4095
        desc = w.textures + 24*tex
        assert tex and desc+24 <= w.kinds
        page = w.word(desc)
        assert not page >> 31
        x0 = ((page & 15)-5)*256 + ((page >> 15) & 255)
        y0 = (page >> 23) & 255
        uv = w.data[desc+4:desc+12]
        assert max(uv) < 64
        for u, v in zip(uv[::2], uv[1::2]):
            assert 0 <= x0+u < stride*4 and y0+v < 256
        data.extend(struct.pack('<iiiIIII', x, y, z, block, face, kind, place))
        count += 1
    assert count == expected[name], (name, count)
    return data


source = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world_tiles.h"
#define CHECK assert
typedef unsigned char u8;
typedef unsigned u32;
typedef struct {float x,y,z;} Vec;
typedef struct {Vec p;float u,v;} Vertex;
static Vec eye;
static float yaw,pitch;
static int D_800B6AD4;
static unsigned atlasSize=4096;
static u8 *D_8009A990,*D_8009A994,*D_80099128;
static u32 word(const u8 *p){u32 v;memcpy(&v,p,4);return v;}
static int cityExterior(void){return eye.z>=-16384;}
static struct {WorldTiles tiles;unsigned texture;} terrainDraw={.texture=17};
static unsigned frame;
static unsigned currentTile(unsigned t){return t==1 && frame?frame:t;}
enum {GL_FALSE,GL_TRUE,GL_CURRENT_BIT=1,GL_ENABLE_BIT=2,GL_COLOR_BUFFER_BIT=4,
      GL_DEPTH_BUFFER_BIT=8,GL_TEXTURE_BIT=16,GL_CLIENT_VERTEX_ARRAY_BIT,
      GL_FLOAT,GL_TRIANGLES,GL_TEXTURE_2D,GL_ALPHA_TEST,GL_DEPTH_TEST,GL_BLEND,
      GL_CULL_FACE,GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE,GL_GREATER,
      GL_COLOR_ARRAY,GL_VERTEX_ARRAY,GL_TEXTURE_COORD_ARRAY};
static int state,drawn,calls,pass,enabled[64],writes;
static unsigned binding,mix;
static float alpha,cut;
static Vertex *array,first[6];
static void glPushAttrib(int a){
    assert(!state && a==31);state++;
    memset(enabled,0,sizeof enabled);enabled[GL_COLOR_ARRAY]=enabled[GL_CULL_FACE]=1;
    binding=mix=0;alpha=cut=0;writes=-1;
}
static void glEnable(int a){enabled[a]=1;}
static void glDisable(int a){enabled[a]=0;}
#define glEnableClientState glEnable
#define glDisableClientState glDisable
static void glDepthMask(int a){writes=a;}
static void glBindTexture(int t,unsigned n){assert(t==GL_TEXTURE_2D);binding=n;}
static void glTexEnvi(int t,int p,int v){
    assert(t==GL_TEXTURE_ENV && p==GL_TEXTURE_ENV_MODE && v==GL_MODULATE);
}
static void glAlphaFunc(int f,float a){assert(f==GL_GREATER);cut=a;}
static void glColor4f(float r,float g,float b,float a){assert(r==1 && g==1 && b==1);alpha=a;}
static void worldBlendMode(unsigned m){assert(pass);mix=m;}
static void glPushClientAttrib(int a){assert(state==1 && a==GL_CLIENT_VERTEX_ARRAY_BIT);state++;}
static void glPopClientAttrib(void){assert(state==2);state--;array=NULL;}
static void glPopAttrib(void){assert(state==1);state--;}
static void glVertexPointer(int n,int t,int stride,Vertex *p){
    assert(n==3 && t==GL_FLOAT && stride==sizeof(Vertex));array=p;
}
static void glTexCoordPointer(int n,int t,int stride,float *p){
    assert(n==2 && t==GL_FLOAT && stride==sizeof(Vertex) && p==&array->u);
}
static void glDrawArrays(int mode,int start,int n){
    assert(state==2 && mode==GL_TRIANGLES && !start && n>0 && !(n%6));
    assert(n<=6*128 && writes==!pass && enabled[GL_BLEND]==pass);
    assert(enabled[GL_DEPTH_TEST] && enabled[GL_TEXTURE_2D] && binding==17);
    assert(enabled[GL_ALPHA_TEST] && cut==(pass?.01f:.45f));
    assert(!enabled[GL_CULL_FACE] && !enabled[GL_COLOR_ARRAY]);
    assert(enabled[GL_VERTEX_ARRAY] && enabled[GL_TEXTURE_COORD_ARRAY]);
    assert(alpha==(mix==1?.5f:1));
    if(!drawn)memcpy(first,array,sizeof first);
    calls++;
    drawn+=n;
}
#include "scenery.h"
static void render(int blend,int n){
    pass=blend;drawn=calls=0;sceneryDraw(pass);assert(!state && drawn==6*n);
}
static void draw(int n){render(0,n);}
static void checkUV(unsigned slot,const u8 *uv){
    static const int order[]={0,1,2,2,1,3};
    for(int j=0;j<6;j++){
        int k=order[j];
        assert(first[j].u*atlasSize==(slot%(atlasSize/64))*64+uv[2*k]+.5f);
        assert(first[j].v*atlasSize==(slot/(atlasSize/64))*64+uv[2*k+1]+.5f);
    }
}
int main(void){
    (void)worldPixels;(void)worldWinding;
    unsigned header[3];
    while(fread(header,sizeof header,1,stdin)){
        sceneryReset();
        unsigned size=header[0]+header[1];
        D_8009A990=malloc(size);
        assert(fread(D_8009A990,size,1,stdin)==1);
        D_8009A994=D_8009A990+header[0];D_80099128=D_8009A990+size;
        assert(worldTilesInit(&terrainDraw.tiles,D_8009A990,header[0]/24,0));
        atlasSize=terrainDraw.tiles.size;
        for(unsigned i=0;i<header[2];i++){
            sceneryReset();
            int p[3];u32 w[4];
            assert(fread(p,sizeof p,1,stdin)==1 && fread(w,sizeof w,1,stdin)==1);
            sceneryAdd(p[0],p[1],p[2],w[0],NULL,w[1],w[2],w[3]);
            assert(sceneryCount==1);
            SceneryPicture *s=scenery;
            assert(s->anchor.x==p[0]+2*(int)((w[3]>>3)&255));
            assert(s->anchor.y==p[1]+2*(int)((w[3]>>11)&255));
            assert(s->anchor.z==p[2]+256-(int)(w[3]>>18));
            unsigned t=word(D_8009A994+w[2]*8+4)&4095;
            const u8 *uv=D_8009A990+24*t+4;
            eye=s->anchor;eye.y-=256;
            draw(1);checkUV(t,uv);
            unsigned slot=terrainDraw.tiles.tile[t].blend;
            render(1,slot!=0);
            if(slot){assert(mix==((word(uv-4)>>4)&3));checkUV(slot,uv);}
        }
        free(terrainDraw.tiles.tile);
        free(D_8009A990);
    }
    sceneryReset();draw(0);eye=(Vec){0};
    const u8 animated[]={3,5,17,8,9,11,2,28};
    WorldTile tiles[68]={0};
    terrainDraw.tiles.tile=tiles;atlasSize=4096;
    u8 table[64]={0};
    D_8009A990=table;D_8009A994=table+48;D_80099128=table+64;
    table[60]=1;
    tiles[1].uv=table+28;
    tiles[66]=(WorldTile){.page=0x10,.blend=131,.uv=animated,.split=0};
    tiles[67]=(WorldTile){.page=0x20,.blend=132,.uv=animated,.split=0};
    for(int i=0;i<129;i++)sceneryAdd(0,256,-256,0,NULL,3<<20|63<<12,1,128<<18);
    draw(129);assert(calls==2);render(1,0);
    assert(first[0].p.x==-16 && first[1].p.x==16 && first[0].p.y==256);
    assert(first[0].p.z==-64 && first[2].p.z==-128 && first[2].p.y==244);
    frame=66;draw(129);checkUV(66,animated);
    render(1,129);assert(calls==2 && mix==1);checkUV(131,animated);
    assert(first[0].p.z==-64 && first[2].p.y==244);
    scenery[1].texture=67;
    render(1,129);assert(calls==3 && mix==1);
    scenery[1].texture=1;frame=67;
    render(1,129);assert(calls==2 && mix==2);checkUV(132,animated);
    frame=0;render(1,0);
    eye=(Vec){-256,256,0};yaw=1.57079633f;draw(129);
    assert(first[0].p.y==272 && first[1].p.y==240 && first[2].p.x==-12);
    eye.x=-31*256;draw(129);eye.x-=1;draw(0);
    eye.x=256;draw(0);
    sceneryReset();D_800B6AD4=8;
    sceneryAdd(0,256,-65*256,0,NULL,0,1,0);
    eye=(Vec){0,0,-16384};yaw=0;draw(0);
    eye.z--;draw(1);
    sceneryFree();draw(0);
}
'''

if __name__ == '__main__':
    temp = Path('/tmp/opencode/show/phantom/native-editor/scenery')
    temp.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=temp) as folder:
        exe = Path(folder) / 'check'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror',
                        '-I', root / 'native', '-x', 'c', '-', '-lm', '-o', exe],
                       input=source.encode(), env=dict(os.environ, TMPDIR=folder), check=True)
        subprocess.run([exe], input=b''.join(records(n) for n in expected), check=True, cwd=folder)
    print(f'{sum(expected.values())} placements in {len(expected)} levels: atlas, animation, blending, geometry, culling and batching passed')
