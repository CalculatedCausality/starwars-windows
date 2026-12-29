"""Linux check of recovered movement dispatch and the Windows effect adapters."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "native"
TEMP = Path("/tmp/opencode/show/phantom/native-editor/footsteps")


def recovered():
    lines = (NATIVE / "src/level.c").read_text().splitlines()
    # Only replace platform dependencies. Compile the original decisions and
    # animation thresholds directly, including the empty backward swim handler.
    assert "spawnFlyer(7" in lines[595] and "FN(updateSplashDrop)" in lines[596]
    assert "SCRATCH(0)" in lines[603] and "getBoneBoundingSphere" in lines[639]
    assert "getPlayerHero" in lines[675] and lines[925] == "#endif"
    adapted = subprocess.check_output(["bash", NATIVE / "recovered.sh", "--level-effects"],
                                      text=True)
    start = adapted.index('#ifndef NON_MATCHING\n' + lines[523])
    end = adapted.index('\n#endif', adapted.index(lines[881], start))
    return adapted[start:end + len('\n#endif')].replace('\n'.join(lines[586:588]), '')


HOST = r"""
#include <assert.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK assert
#define NON_MATCHING
#define SND_OWN_VOLUME 0x800
typedef uint32_t u32,GLuint;
typedef int32_t s32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef struct {int16_t x,y,z,pad;} SVec;
typedef struct {float x,y,z;} Vec;
typedef struct {int time;} AnimTrack;
typedef struct {int kind,part;} Bone;
typedef struct {Bone *bones; int *parts; int boneCount,unk0;} Model;
typedef struct {AnimTrack *anim; SVec *bones; uintptr_t model; u32 drawn;} Skeleton;
typedef struct {int16_t x,y,z,pad; Skeleton *skeleton; int track;} Body;
typedef struct {u32 *face;} FaceHit;
typedef struct {FaceHit under;} Hero;
static Hero hero;
Hero *getPlayerHero(void){return &hero;}
#define FACE_FLAGS(f) (*(f))
#define FACE_GROUND(f) (((f)>>26)&15)
AnimTrack *getBodyAnimationTrack(Body *b,int n){return b->skeleton->anim+n;}
int findBodyBoneByKind(Body *b,int kind){
    Model *m=(Model*)b->skeleton->model;
    for(int i=0;i<m->boneCount;i++)if(m->bones[i].kind==kind)return i;
    return 0;
}
int getBoneBoundingSphere(Body *b,int n,SVec *p){*p=b->skeleton->bones[n];return 1;}
int D_800B6AD4,D_800B7780=136,D_800B8894,D_800B6AC8=140,D_800792FC[16][2];
int audioVolume=127,calls,last,volume,dust;
void setCustomSoundParameter(int key,int v){assert(!key);audioVolume=v;}
int playCustomSoundEffect(int n,int id,void *owner,void *at,int flags){
    assert(n==-1 && !owner && !at && flags==SND_OWN_VOLUME);
    calls++;last=id;volume=audioVolume;return 1;
}
void playNonPositionalSound(int id,int flags){assert(!flags);calls++;last=id;}
int spawnImpactEffectAtPoint(int n,SVec *v,int what){assert(!n && v && what==15);dust++;return 0;}
static void table(FILE *f,long pos,void *dest,size_t n){
    assert(!fseek(f,pos,SEEK_SET) && fread(dest,1,n,f)==n);
}
static int useBuilt,vertices;
static Vec fxRight={1,0,0},fxUp={0,0,1};
static Vec fxPoint(SVec v){return (Vec){v.x,v.y,v.z};}
static Vec fxOffset(Vec p,Vec d,float f){return (Vec){p.x+d.x*f,p.y+d.y*f,p.z+d.z*f};}
static int fxDepth(Vec p){return 100;}
static int lookupFixedCosine(int a){return lround(4096*cos(a*3.14159265359/2048));}
static int lookupFixedSine(int a){return lookupFixedCosine(1024-a);}
static void fxVertex(Vec v,u32 c,float alpha){assert(isfinite(v.x) && alpha==1);vertices++;}
static u8 *readFile(const char *path,const char *ext,unsigned *size){
    assert(!strcmp(path,"modding/extracted/TPAGE1") && !strcmp(ext,"BTP"));
    *size=32768;return calloc(*size,1);
}
#define glGenTextures(n,t) (*(t)=1)
#define glBindTexture(...) ((void)0)
#define glTexParameteri(...) ((void)0)
#define glTexImage2D(a,b,c,w,h,d,e,f,p) assert(w==16 && h==16 && p[0][3]==0)
#define glEnable(...) ((void)0)
#define glDisable(...) ((void)0)
#define glBegin(...) ((void)0)
#define glEnd() ((void)0)
#define glTexCoord2f(...) ((void)0)
"""

CHECKS = r"""
static int rings(void){
    int n=0;for(int i=0;i<32;i++)n+=!!stepRings[i].life;return n;
}
static int dropsActive(void){
    int n=0;for(int i=0;i<32;i++)n+=stepDrops[i].active;return n;
}
static u32 face;
static AnimTrack anim;
static Body body;
static void move(int action,int ground,int key,int boots){
    face=(u32)ground<<26;hero.under.face=&face;anim.time=key*8192;
    updatePlayerMovementEffects(action,boots,&body);
    assert(!D_800B8958 && audioVolume==127);
}
int main(void){
    FILE *f=fopen("disc/SLES_020.34","rb");assert(f);
    stepsLoad(f);
    assert(stepGravity.z<0 && stepLife>4096 && stepScale>0);
    srand(37);int expected=rand();srand(37);
    updatePlayerMovementEffects(MOVE_LAND,0,NULL);
    updatePlayerMovementEffects(MOVE_LAND,0,&body);
    Bone bones[7]={0}; SVec points[7]={0};int part=0;
    for(int i=0;i<7;i++){bones[i].kind=i;points[i].x=10*i;}
    Model model={bones,&part,7,1};
    Skeleton s={&anim,points,(uintptr_t)&model,127};
    body=(Body){10,20,30,0,&s,0};
    move(MOVE_WALK,1,6,0);assert(!calls);
    move(MOVE_WALK,1,7,0);assert(calls==1 && volume==204);
    int base=0x8000+160+4*D_8007AB5C[1];
    assert(last>=base && last<base+4);int first=last;
    move(MOVE_WALK,1,18,0);assert(calls==1);
    move(MOVE_WALK,1,19,0);assert(calls==2 && last!=first);
    move(MOVE_BACK,1,6,0);move(MOVE_BACK,1,7,0);assert(calls==3 && volume==102);
    move(MOVE_RUN,2,9,0);assert(calls==3);
    move(MOVE_RUN,2,10,0);assert(calls==4 && volume==204);
    D_800B8894=2;move(MOVE_RUN,2,5,1);move(MOVE_RUN,2,6,1);assert(calls==5);
    move(MOVE_LAND,17,0,1);assert(last==0x8000+D_8007AB5C[1]);
    move(MOVE_LAND,8,0,0);assert(dust==1 && last==0x8000+180+D_8007AB5C[8]);
    move(MOVE_LAND,0,0,0);move(MOVE_LAND,14,0,0);move(MOVE_LAND,15,0,0);
    assert(calls==7);
    stepsLoad(f);
    for(int i=0;i<4;i++)move(MOVE_WALK,12,i,0);
    assert(rings()==1 && stepRings[0].at.z==30);
    for(int i=0;i<4;i++)move(MOVE_SWIM,13,5+i,0);
    assert(rings()==9 && stepRings[1].at.x==30 && last>=0x80dd && last<=0x80e0);
    model.boneCount=4;move(MOVE_FLOAT,13,9,0);
    assert(rings()==13);
    s.model=0;move(MOVE_FLOAT,13,33,0);assert(rings()==13);
    s.model=(uintptr_t)&model;
    for(int deep=0;deep<=1;deep++){
        stepsLoad(f);
        move(MOVE_LAND,12+deep,0,0);
        int count=deep?32:8;
        assert(rings()==2+deep && dropsActive()==count && stepRings[0].at.z==140);
        stepsTick();assert(stepRings[0].time==68 && stepDrops[0].at.z>140);
        u32 seed=stepSeed;vertices=0;stepsDraw();stepsDraw();
        assert(vertices==2*(count*4+(2+deep)*16) && stepSeed==seed && stepRings[0].time==68);
        for(int i=0;i<35;i++)stepsTick();
        assert(!dropsActive() && rings()==(deep?32:10));
        for(int i=0;i<130;i++)stepsTick();
        assert(!rings());
    }
    assert(rand()==expected);
    fclose(f);puts("OK: movement keys, material sounds, guards, splash physics, redraw and RNG");
}
"""


def main():
    particles = (NATIVE / "particles.h").read_text()
    noise = particles[particles.index("static u32 fxNoise"):particles.index("void spawnSparkBurst")]
    source = HOST + noise + '#include "footsteps.h"\n' + recovered() + CHECKS
    TEMP.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=TEMP) as work:
        binary = Path(work) / "check"
        subprocess.run(["nice", "-n", "10", "cc", "-std=c11", "-O1", "-Wall", "-Werror",
                        "-fsanitize=undefined,bounds", "-fno-sanitize-recover=all",
                        "-I", str(NATIVE), "-x", "c", "-", "-lm", "-o", str(binary)],
                       input=source, text=True, check=True, cwd=ROOT, env=dict(os.environ, TMPDIR=work))
        subprocess.run(["nice", "-n", "10", str(binary)], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
