"""From repo root: nice -n 10 python3 -IB modding/tools/check_model_batch.py

Linux CPU assembly only. Requires BATTLE built, BIGCITY extracted and Git
history. Compare full per-material streams, including hull, before GL submission.
"""
from pathlib import Path
import statistics
import subprocess
import tempfile


def section(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i)]


HOST = r'''
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32,GLuint;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
#define SIZE(T,n) _Static_assert(sizeof(T)==n,#T)
#define AT(T,f,n)
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define _stricmp strcasecmp
#define IS_JEDI(p) 1
#define BODY_THERE 1
typedef struct {float x,y,z;} Vec;
typedef struct {Vec p;float u,v;} Vertex;
static Vec eye;
static struct {u32 *modelPoints,*modelFaces;} level,*D_8009A9A0=&level;
typedef struct {char *name;Model model;} Kind;
typedef struct {Matrix bones[256];u32 drawn;} Skeleton;
typedef struct {Kind *kind;Skeleton *skeleton;unsigned flags,tint;} Body;
typedef struct ListNode {struct ListNode *next;} ListNode;
static struct {ListNode *first;} bodies;
typedef struct {Body *body;int bladeBone,bladeOut;} Player;
static Player player,*D_8007A7A8=&player;
static u32 modelTint(Body *b){return b->tint;}
static int battlefield;
static int troopSlot(Body *b){return -1;}
static int walkerBody(Body *b){return 0;}
static int assaultBody(Body *b){return 0;}
'''

MAIN = r'''
static u8 *readAsset(char *path){
    FILE *f=fopen(path,"rb");
    CHECK(f && !fseek(f,0,SEEK_END));
    length=ftell(f);
    rewind(f);
    u8 *data=malloc(length);
    CHECK(data && fread(data,1,length,f)==length);
    fclose(f);
    return data;
}
static void flush(Material *m,int compare){
    if(compare){
        fwrite(&m->count,sizeof m->count,1,stdout);
        if(m->count)fwrite(m->triangles,sizeof(ModelVertex),m->count,stdout);
    }
    m->count=0;
}
int main(int argc,char **argv){
    u8 *vrm=readAsset(argv[1]);
    materialCount=word(vrm)/8;
    materials=calloc(materialCount,sizeof *materials);
    for(unsigned i=0;i<materialCount;i++){
        unsigned window=word(vrm+8+8*i);
        materials[i].width=(32-(window&31))*8;
        materials[i].height=(32-((window>>5)&31))*8;
    }
    file=readAsset(argv[2]);
    level.modelPoints=(u32*)span(word(file),0);
    level.modelFaces=(u32*)span(word(file+4),0);
    unsigned kinds=word(file+24);
    Kind *all=calloc(kinds,sizeof *all),*teams[2]={0};
    int shiny=0,continued=0;
    for(unsigned i=0;i<kinds;i++){
        u8 *p=span(word(span(word(file+28)+4*i,4)),116);
        all[i].name=(char*)p;
        if(!strcmp((char*)p,"baron.baf"))teams[0]=all+i;
        if(!strcmp((char*)p,"gunggrd.baf"))teams[1]=all+i;
        Model *m=&all[i].model;
        m->unk0=word(p+64);
        m->parts=(ModelPart*)span(word(p+68),24*m->unk0);
        m->boneCount=word(p+76);
        m->bones=(ModelBone*)span(word(p+80),24*m->boneCount);
        CHECK(m->boneCount<256);
        for(int j=0;j<m->unk0;j++){
            shiny+=!!m->parts[j].center.pad;
            continued+=m->parts[j].at<0;
        }
    }
    int infantry=argc>3,bench=argc>4;
    if(infantry)CHECK(teams[0] && teams[1]);
    unsigned count=infantry?1024:kinds;
    struct Entry {ListNode node;Body body;Skeleton pose;} *entries=calloc(count,sizeof *entries);
    for(unsigned i=0;i<count;i++){
        struct Entry *e=entries+i;
        e->node.next=bodies.first;
        bodies.first=&e->node;
        e->body=(Body){infantry?teams[i%2]:all+i,&e->pose,1,0xff000000u+i*577};
        if(!infantry && !strcmp(all[i].name,"obiwan.baf"))
            player=(Player){&e->body,2,2048};
        e->pose.drawn=~0u;
        for(int j=0;j<e->body.kind->model.boneCount;j++)
            e->pose.bones[j]=(Matrix){.m={{3456,123,98},{-234,3689,11},{67,23,4096}},
                                      .t={(int)i*13,j*37,-j}};
    }
    for(int frame=0;frame<(bench?34:3);frame++){
        if(!bench){
            eye.x+=123;
            for(unsigned i=0;i<count;i++){
                entries[i].body.tint^=0x00556677;
                if(frame==2)entries[i].pose.drawn=0xaaaaaaaau;
                for(int j=0;j<256;j++)entries[i].pose.bones[j].t[1]+=73;
            }
        }
        clock_t start=clock();
        drawModels();
        double ms=1000.*(clock()-start)/CLOCKS_PER_SEC;
        unsigned vertices=hull.count;
        flush(&hull,!bench);
        for(unsigned i=0;i<materialCount;i++){
            vertices+=materials[i].count;
            flush(materials+i,!bench);
        }
        CHECK(vertices);
        if(!frame)fprintf(stderr,"%u bodies, %u vertices, %d shiny and %d continuing parts\n",
                          count,vertices,shiny,continued);
        if(bench && frame>=4)printf("%.6f\n",ms);
    }
    CLEANUP
    for(unsigned i=0;i<materialCount;i++)free(materials[i].triangles);
    free(hull.triangles);
    free(materials);
    free(entries);
    free(all);
    free(file);
    free(vrm);
    return 0;
}
'''


def source(models):
    game = Path('native/include/game.h').read_text()
    viewer = Path('native/viewer.c').read_text()
    types = (section(game, 'typedef struct {\n    s16 x, y, z, pad;', '} Matrix;') + '} Matrix;\n'
             + section(game, '/* ---- what an actor looks like', 'struct Body;'))
    return (HOST.replace('static Vec eye;', types + 'static Vec eye;')
            + section(viewer, '#define CHECK(', 'static int useBuilt')
            + section(models, 'typedef struct {Vertex vertex;', '// Fine armour')
            + section(models, 'static Vec transform(', 'static void poses(')
            + section(models, 'static void drawModels(', '    glPushAttrib') + '}\n'
            + MAIN.replace('CLEANUP', 'freeBatches();' if 'freeBatches(' in models else ''))


def check(folder):
    original = subprocess.check_output(['git', 'show', '01b7d701e4dbe3d710a7d5b97f74e35581b762f8:native/models.h'],
                                       text=True)
    old, new = folder / 'old', folder / 'new'
    for exe, models in [(old, original), (new, Path('native/models.h').read_text())]:
        subprocess.run(['clang', '-O2', '-std=gnu11', '-fwrapv', '-fno-strict-aliasing',
                        '-x', 'c', '-', '-lm', '-o', exe], input=source(models), text=True, check=True)
    battle = 'modding/built/BATTLE'
    for level, mode in [('modding/extracted/BIGCITY', []), (battle, []), (battle, ['infantry'])]:
        assets = [level + '.VRM', level + '.LVL', *mode]
        expected = subprocess.check_output([old, *assets])
        if subprocess.check_output([new, *assets]) != expected:
            raise ValueError(f'{level}: material streams differ')
        print(f'{level} {"infantry" if mode else "all kinds"}: {len(expected)} bytes identical across three frames')
    times = []
    for exe in [old, new]:
        samples = subprocess.check_output([exe, *assets, 'bench'], text=True)
        times.append(statistics.median(map(float, samples.splitlines())))
    print(f'1024 alternating baron/gunggrd, 30 warm frames, median CPU ms: '
          f'{times[0]:.3f} -> {times[1]:.3f} ({times[0]/times[1]:.2f}x)')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(dir='/tmp/opencode') as folder:
        check(Path(folder))
