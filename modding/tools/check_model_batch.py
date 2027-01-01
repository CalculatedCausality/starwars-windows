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
#define TPM_PORT
static void beginModelStream(void){} // Compare CPU geometry before GL submission.
typedef struct {float x,y,z;} Vec;
typedef struct {Vec p;float u,v;} Vertex;
static Vec eye;
enum {GL_PROJECTION_MATRIX,GL_MODELVIEW_MATRIX};
static float projection[16],viewMatrix[16];
static double sinYaw,cosYaw,sinPitch,cosPitch,aspect;
static void glGetFloatv(int which,float *out){
    memcpy(out,which==GL_PROJECTION_MATRIX?projection:viewMatrix,sizeof projection);
}
static void camera(double heading,double tilt,double ratio){
    // Keep the double-precision reference directions for this frame.
    // Only the simulated GL view matrix rounds them to floats.
    aspect=ratio;
    double s=sin(heading),c=cos(heading),t=sin(tilt),d=cos(tilt);
    sinYaw=s;cosYaw=c;sinPitch=t;cosPitch=d;
    float a[]={c,-s*t,-s*d,0,-s,-c*t,-c*d,0,0,d,-t,0,0,0,0,1};
    for(int i=0;i<3;i++)a[12+i]=-a[i]*eye.x-a[4+i]*eye.y-a[8+i]*eye.z;
    memcpy(viewMatrix,a,sizeof a);
    projection[0]=1.6/aspect;
    projection[5]=1.6;
    projection[11]=-1;
}
static struct {u32 *modelPoints,*modelFaces;} level,*D_8009A9A0=&level;
typedef struct {char *name;Model model;} Kind;
typedef struct {Matrix bones[256];u32 drawn;Breakup *pieces;} Skeleton;
typedef struct {u32 color;} Actor;
typedef struct {Kind *kind;Skeleton *skeleton;unsigned flags,tint;Actor *actor;int what;} Body;
typedef struct ListNode {struct ListNode *next;} ListNode;
static struct {ListNode *first;} bodies;
typedef struct {Body *body;int bladeBone,bladeOut,headBone;struct {u32 color;int lit;} hero;} Player;
static Player player,*D_8007A7A8=&player;
'''

VISIBILITY = r'''
static unsigned tested,omitted;
static int verify;
// Independent double-precision camera, with one shared outcode required
// for the entire point set (vertices on opposite sides may span the view).
static unsigned outcode(Vec p){
    double x=(double)p.x-eye.x,y=(double)p.y-eye.y,z=(double)p.z-eye.z;
    double right=cosYaw*x-sinYaw*y,forward=sinYaw*x+cosYaw*y;
    double up=cosPitch*z-sinPitch*forward;
    double depth=cosPitch*forward+sinPitch*z;
    return (depth<4) | ((right>depth*.625*aspect)<<1) | ((-right>depth*.625*aspect)<<2)
           | ((up>depth*.625)<<3) | ((-up>depth*.625)<<4);
}
static int checkedOutside(const ModelView *v,const PartBatch *batch,const Matrix *m,int n){
    int skip=outsideView(v,batch,m);
    if(verify && batch->xy){
        const s16 *xy=batch->xy;
        unsigned common=31;
        for(int i=0;i<n;i++)
            common&=outcode(transform(m,xy[2*i],xy[2*i+1],xy[2*n+i]));
        CHECK(!skip || (common && batch->extent>0));
        tested++;
        omitted+=skip;
    }
    return skip;
}
static void edges(void){
    // Misaligned XY pairs, overflowing products/sums and float rounding boundaries.
    s16 storage[]={0,-32768,-32768,32767,32767,-4097,4095,-32768,32767,-1};
    const s16 *xy=storage+1;
    Matrix pose={.m={{-32768,32767,4097},{-32768,32767,-1},{-32768,32767,1}},
                 .t={0,16777217,-16777217}};
    ModelPart part={.pointCount=3};
    ModelCorner corners[]={{2,1,2},{0,3,4},{1,5,6}};
    ModelVertex out[3];
    Material mat={.triangles=out,.capacity=3};
    ModelRun run={&mat,3};
    PartBatch batch={xy,corners,&run,1};
    emitBatch(&batch,&part,&pose,123);
    CHECK(mat.count==3);
    for(int k=0;k<3;k++){
        int i=corners[k].point;
        Vec p=transform(&pose,xy[2*i],xy[2*i+1],xy[6+i]);
        ModelVertex expected={{p,corners[k].u,corners[k].v},123};
        CHECK(!memcmp(&expected,out+k,sizeof expected));
    }
    camera(0,0,1);
    ModelView v=modelView();
    s16 points[]={-10,0,10,0,0,0};
    PartBatch b={.xy=points,.extent=10/4096.f};
    Matrix m={.m={{4096,0,0},{0,4096,0},{0,0,4096}},.t={110,160,0}};
    CHECK(!outcode(transform(&m,-10,0,0)) && !outsideView(&v,&b,&m));
    m.t[0]=0;m.t[1]=4; // Both points outside, line through the frustum.
    CHECK(!(outcode(transform(&m,-10,0,0)) & outcode(transform(&m,10,0,0))));
    CHECK(!outsideView(&v,&b,&m));
    m.t[1]=-200;
    CHECK(outsideView(&v,&b,&m));
    viewMatrix[0]=NAN;
    ModelView invalid=modelView();
    CHECK(!outsideView(&invalid,&b,&m));
    b.extent=0;
    CHECK(!outsideView(&v,&b,&m));
    projection[0]=projection[5]=0;
}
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
    int infantry=argc>3 && !strcmp(argv[3],"infantry"),bench=argc>4 && !strcmp(argv[4],"bench");
    int randomize=argc>4 && !strcmp(argv[4],"random");
    int visible=argc>4 && !strcmp(argv[4],"visible");
    int detached=argc>4 && !strcmp(argv[4],"pieces");
    VERIFY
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
                                      .t={infantry?((int)(i%32)-16)*500:(int)i*13,
                                          infantry?((int)(i/32)-16)*500:j*37,infantry?j*10:-j}};
    }
    for(int frame=0;frame<(bench?34:randomize?20:3);frame++){
        if(!bench){
            eye.x+=123;
            for(unsigned i=0;i<count;i++){
                entries[i].body.tint^=0x00556677;
                if(frame==2)entries[i].pose.drawn=0xaaaaaaaau;
                for(int j=0;j<256;j++)entries[i].pose.bones[j].t[1]+=73;
            }
        }
        if(visible || detached || bench){
            eye=(Vec){0,0,bench?3500:30000};
            camera(0,bench?-.42:-M_PI/2,16./9);
        }
        // The reference draws just the odd bones. In the native path move
        // those matrices to the compact debris list, then hide the whole
        // skeleton and poison its pose. Both material streams must match.
        if(detached)for(unsigned i=0;i<count;i++){
            Skeleton *s=&entries[i].pose;
            int n=entries[i].body.kind->model.boneCount;
            CHECK(n<=32);
            s->drawn=0xaaaaaaaau;
#ifdef DETACHED_POSE
            if(!s->pieces)s->pieces=calloc(1,sizeof(Breakup)+n*sizeof(FallingPart));
            CHECK(s->pieces);
            if(frame)for(int j=0;j<s->pieces->count;j++){
                FallingPart *p=s->pieces->part+j;
                s->bones[p->bone]=p->pose;
                s->bones[p->bone].t[1]+=73;
            }
            s->pieces->count=0;
            for(int j=1;j<n;j+=2){
                FallingPart *p=s->pieces->part+s->pieces->count++;
                p->pose=s->bones[j];p->bone=j;
            }
            s->drawn=0;
            memset(s->bones,0,sizeof s->bones);
#endif
        }
        if(randomize){
            eye=(Vec){rand()%40000-20000,rand()%40000-20000,rand()%40000-20000};
            camera(rand()%6283*.001,rand()%3142*.001-1.571,(rand()%400+10)*.01);
            for(unsigned i=0;i<count;i++)for(int j=0;j<entries[i].body.kind->model.boneCount;j++){
                Matrix *m=entries[i].pose.bones+j;
                for(int k=0;k<3;k++){
                    m->t[k]=rand()%60000-30000;
                    for(int l=0;l<3;l++)m->m[k][l]=(s16)rand();
                }
            }
        }
        clock_t start=clock();
        unsigned vertices=0;
        double ms=0;
        for(int repaint=0;repaint<=detached;repaint++){
            drawModels(modelView());
            ms=1000.*(clock()-start)/CLOCKS_PER_SEC;
            vertices=hull.count;
            flush(&hull,!bench);
            for(unsigned i=0;i<materialCount;i++){
                vertices+=materials[i].count;
                flush(materials+i,!bench);
            }
            CHECK(vertices || randomize);
        }
        if(frame==(bench?4:0))fprintf(stderr,"%u bodies, %u vertices, %d shiny and %d continuing parts\n",
                          count,vertices,shiny,continued);
        if(bench && frame>=4)printf("%.6f\n",ms);
    }
    CLEANUP
    for(unsigned i=0;i<materialCount;i++)free(materials[i].triangles);
    free(hull.triangles);
    free(materials);
    for(unsigned i=0;i<count;i++)free(entries[i].pose.pieces);
    free(entries);
    free(all);
    free(file);
    free(vrm);
    return 0;
}
'''


def source(models, *, tint_test=None):
    game = Path('native/include/game.h').read_text()
    viewer = Path('native/viewer.c').read_text()
    types = (section(game, 'typedef struct {\n    s16 x, y, z, pad;', '} Matrix;') + '} Matrix;\n'
             + section(game, '/* ---- what an actor looks like', 'struct Body;'))
    visibility = 'outsideView(' in models
    draw = section(models, 'static void drawModels(', '    glPushAttrib')
    # Historical versions take one argument. Batch comparisons supply arbitrary
    # vertex colors; the swimmer check uses the renderer's own lighting instead.
    tint = section(models, 'static u32 modelTint(', '{') + '{return b->tint;}\n'
    main = MAIN
    if tint_test is not None:
        tint = ('#define BODY_SHOT 32\n#define BODY_SHOTS_END 40\n'
                'static int D_800B6AD4,D_800792FC[16][2];\n'
                + section(models, 'static u32 modelTint(', '\n}') + '\n}\n')
        main = MAIN[:MAIN.index('    int infantry=')] + tint_test
    if visibility:
        matrix = 'pose' if 'Matrix *pose=' in draw else 's->bones+j'
        draw = draw.replace(f'outsideView(&view,cached,{matrix})',
                            f'checkedOutside(&view,cached,{matrix},part->pointCount)')
        assert 'checkedOutside(' in draw
    # The two historical renderers predate the shared camera argument.
    if 'drawModels(void)' in draw:
        main = main.replace('drawModels(modelView());', 'drawModels();')
    axes = ''
    if 'projectAxes(' in models:
        axes = (section(models, 'typedef struct {s16 sin,cos;}', '#include "clones/animation_matrices.h"')
                + '#include "native/clones/animation_matrices.h"\n')
    return (('#define DETACHED_POSE\n' if 's->pieces' in draw else '')
            + HOST.replace('static Vec eye;', types + 'static Vec eye;')
            + axes
            + section(viewer, '#define CHECK(', 'static int useBuilt')
            + section(models, 'typedef struct {Vertex vertex;', '// Fine armour')
            + section(models, 'static Vec transform(', 'static void poses(')
            + (VISIBILITY if visibility else '') + tint + draw + '}\n'
            + main.replace('VERIFY', 'edges(); verify=randomize;' if visibility else '')
            .replace('CLEANUP', '''if(randomize){
                CHECK(omitted && omitted<tested);
                fprintf(stderr,"%u of %u parts omitted, all beyond a common plane\\n",omitted,tested);
            }
            freeBatches();''' if visibility else ('freeBatches();' if 'freeBatches(' in models else '')))


def check(folder):
    original = subprocess.check_output(['git', 'show', '01b7d701e4dbe3d710a7d5b97f74e35581b762f8:native/models.h'],
                                       text=True)
    cached = subprocess.check_output(['git', 'show', '89d9392:native/models.h'], text=True)
    old, batch, new = folder / 'old', folder / 'batch', folder / 'new'
    current = Path('native/models.h').read_text()
    if 'outsideView(' not in current:
        raise ValueError('Candidate lacks the visibility check; refusing to skip the frustum tests')
    if 's->pieces' not in section(current, 'static void drawModels(', '    glPushAttrib'):
        raise ValueError('Missing detached model drawing path')
    scalar = folder / 'scalar'
    for exe, models in [(old, original), (batch, cached), (scalar, current), (new, current)]:
        if exe in (old, batch):
            # Both reference revisions have two custom-map skips. The CPU
            # comparison has always drawn ordinary bodies (battlefield zero).
            lines = models.splitlines(keepends=True)
            assert sum(line.lstrip().startswith('if(battlefield') for line in lines if 'continue;' in line) == 2
            models = ''.join(line for line in lines if not (
                line.lstrip().startswith('if(battlefield') and 'continue;' in line))
        flags = ['-U__SSE2__'] if exe == scalar else []
        subprocess.run(['clang', '-O2', '-std=gnu11', '-fwrapv', '-fno-strict-aliasing', *flags,
                        '-x', 'c', '-', '-lm', '-o', exe], input=source(models), text=True, check=True)
    battle = 'modding/built/BATTLE'
    for level, mode in [('modding/extracted/BIGCITY', []), (battle, []), (battle, ['infantry'])]:
        assets = [level + '.VRM', level + '.LVL', *mode]
        expected = subprocess.check_output([old, *assets])
        if subprocess.check_output([new, *assets]) != expected:
            raise ValueError(f'{level}: material streams differ')
        print(f'{level} {"infantry" if mode else "all kinds"}: {len(expected)} bytes identical across three frames')
        visible = [*assets, *([] if mode else ['all']), 'visible']
        if subprocess.check_output([new, *visible]) != subprocess.check_output([old, *visible]):
            raise ValueError(f'{level}: visible streams differ')
        if not mode:
            pieces = [*assets, 'all', 'pieces']
            if subprocess.check_output([new, *pieces]) != subprocess.check_output([old, *pieces]):
                raise ValueError(f'{level}: detached parts differ from their original poses')
    random = [*assets, 'random']
    expected = subprocess.check_output([scalar, *random])
    if subprocess.check_output([new, *random]) != expected:
        raise ValueError('Randomized material streams differ from scalar')
    print(f'{len(expected)} randomized bytes identical to scalar')
    times = []
    for exe in [old, batch, scalar, new]:
        samples = subprocess.check_output([exe, *assets, 'bench'], text=True)
        times.append(statistics.median(map(float, samples.splitlines())))
    print(f'1024 alternating baron/gunggrd, 30 warm frames, median CPU ms: '
          f'original {times[0]:.3f}, cached {times[1]:.3f}, scalar culled {times[2]:.3f}, '
          f'current {times[3]:.3f} ({times[2]/times[3]:.2f}x vs scalar)')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(dir='/tmp/opencode') as folder:
        check(Path(folder))
