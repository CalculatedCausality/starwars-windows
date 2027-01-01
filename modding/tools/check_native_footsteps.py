"""Compare shared movement effects with the supplied level.c on Linux."""
from pathlib import Path
import os
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "native"
sys.path.insert(0, str(ROOT / "web"))
import effect_data


def samples():
    source = (ROOT / "disc/SLES_020.34").read_bytes()
    resources = effect_data.sections(source)
    kind = 0x7919c - 0xf800 + 7 * 24
    picture, = struct.unpack_from("<I", source, kind)
    assert picture < 16
    records = {"FSTP": (0x7ab88 - 0xf800, 56), "FGRV": (0x792ac - 0xf800, 8),
               "FLIF": (kind + 4, 4), "FSCL": (kind + 8, 2),
               "FDRP": (0x79018 - 0xf800 + picture * 24, 20)}
    rows = []
    for name, (offset, size) in records.items():
        data = resources[name]
        assert len(data) == size and data == source[offset:offset + size]
        rows.append(f'{{"{name}",{size},{{{",".join(map(str, data))}}}}}')
    return ",\n".join(rows)


def reference():
    # Keep the original decisions and animation thresholds. Bind the reference
    # to the same host adapters as the clone, independently of the game build.
    level = (NATIVE / "src/level.c").read_text()
    start = level.rindex("#ifndef NON_MATCHING", 0, level.index("/* What is heard and seen"))
    end = level.index("\n#endif", level.index("void playSurfaceMovementSound(s32 move, s32 volume) {"))
    code = level[start:end + len("\n#endif")].replace("rand()", "movementRandom()")
    code = code[:code.index("extern struct { u32 color, water;")] + code[code.index("static void drops("):]
    code = (code[:code.index("spawnFlyer(7")] + "movementDrop(at, color, &v)" +
            code[code.index(" == -1) {", code.index("FN(updateSplashDrop)")):])
    code = code.replace("SVec* at = SCRATCH(0);", "SVec local={0}, *at=&local;")
    code = code.replace("getBoneBoundingSphere(D_800B8958, findBodyBoneByKind(D_800B8958, kind), &at);",
                        "if (!movementBone(D_800B8958, kind, &at)) return;")
    code = code.replace("FaceHit* under =", "if (!movementReady(body)) return;\n    FaceHit* under =")
    return (NATIVE / "footsteps.h").read_text().replace('#include "clones/movement_effects.h"', code)


HOST = r"""
#include <assert.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK assert
#define NON_MATCHING
#define M2CTX
#include "include/player.h"
typedef u32 GLuint;
typedef struct {float x,y,z;} Vec;
Level *D_8009A9A0;
Viewer *D_8007A08C;
void spawnTriggeredEffect(SVec *at,int what){assert(0);}
static Player player;
Player *D_8007A7A8=&player;
Hero *getPlayerHero(void){return &D_8007A7A8->hero;}
#undef ADDR24
#define ADDR24(f) ((void*)(uintptr_t)(f))
AnimTrack *getBodyAnimationTrack(Body *b,int n){
    return &b->skeleton->anim->tracks[n?b->track2:b->track];
}
int findBodyBoneByKind(Body *b,int kind){
    Model *m=(Model*)(uintptr_t)b->skeleton->model;
    for(int i=0;i<m->boneCount;i++)if(m->bones[i].kind==kind)return i;
    return 0;
}
int getBoneBoundingSphere(Body *b,int n,SVec *p){*p=(SVec){b->skeleton->bones[n].t[0]};return 1;}
int D_800B6AD4,D_800B7780=136,D_800B8894,D_800B6AC8=140,D_800792FC[16][2];
int audioVolume=127,calls,last,volume,dust;
void setCustomSoundParameter(int key,int v){assert(!key);audioVolume=v;}
int playCustomSoundEffect(int n,int id,s16 *owner,s16 *at,int flags){
    assert(n==-1 && !owner && !at && flags==SND_OWN_VOLUME);
    calls++;last=id;volume=audioVolume;return 1;
}
void playNonPositionalSound(int id,int flags){assert(!flags);calls++;last=id;}
int spawnImpactEffectAtPoint(int n,SVec *v,int what){assert(!n && v && what==15);dust++;return 0;}
#define NATIVE_GAME_DATA_H
static int assetRead(const char *name,void *dest,size_t n){
    static const struct {char name[5];size_t size;u8 bytes[56];} records[]={SAMPLES};
    for(size_t i=0;i<sizeof records/sizeof *records;i++)if(!strcmp(name,records[i].name)){
        assert(n==records[i].size);
        memcpy(dest,records[i].bytes,n);
        return 1;
    }
    return 0;
}
static int useBuilt,vertices;
static Vec fxRight={1,0,0},fxUp={0,0,1};
static Vec fxPoint(SVec v){return (Vec){v.x,v.y,v.z};}
static Vec fxOffset(Vec p,Vec d,float f){return (Vec){p.x+d.x*f,p.y+d.y*f,p.z+d.z*f};}
static int fxDepth(Vec p){return 100;}
int lookupFixedCosine(int a){return lround(4096*cos(a*3.14159265359/2048));}
int lookupFixedSine(int a){return lookupFixedCosine(1024-a);}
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
static AnimState anim;
static Body body;
static void move(int action,int ground,int key,int boots){
    face=(u32)ground<<26;player.hero.under.face=ground?(u32)(uintptr_t)&face:0;
    anim.tracks[body.track].time=key*8192;
    updatePlayerMovementEffects(action,boots,&body);
    assert(!D_800B8958 && audioVolume==127);
    printf("%d %d %d %d %d %d %d %d %u\n",action,ground,key,calls,last,volume,dust,D_800BBCD4,stepSeed);
}
static void snapshot(void){
    fwrite(stepDrops,sizeof stepDrops,1,stdout);
    fwrite(stepRings,sizeof stepRings,1,stdout);
    fwrite(D_800BBCC4,sizeof D_800BBCC4,1,stdout);
}
int main(void){
    stepsLoad();
    assert(stepGravity.z<0 && stepLife>4096 && stepScale>0);
    srand(37);int expected=rand();srand(37);
    updatePlayerMovementEffects(MOVE_LAND,0,NULL);
    updatePlayerMovementEffects(MOVE_LAND,0,&body);
    ModelBone bones[7]={0}; Matrix points[7]={0};ModelPart part={0};
    for(int i=0;i<7;i++){bones[i].kind=i;points[i].t[0]=10*i;}
    static Model model;
    // Non-PIE static data fits the game's 32-bit host address fields.
    assert((uintptr_t)&model<=UINT32_MAX && (uintptr_t)&face<=UINT32_MAX);
    model=(Model){.bones=bones,.parts=&part,.boneCount=7,.unk0=1};
    Skeleton s={.anim=&anim,.bones=points,.model=(u32)(uintptr_t)&model,.drawn=127};
    body=(Body){.x=10,.y=20,.z=30,.skeleton=&s,.track=4};
    updatePlayerMovementEffects(MOVE_LAND,0,&body);
    body.track=2;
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
    stepsLoad();
    for(int i=0;i<4;i++)move(MOVE_WALK,12,i,0);
    assert(rings()==1 && stepRings[0].at.z==30);
    for(int i=0;i<4;i++)move(MOVE_SWIM,13,5+i,0);
    assert(rings()==9 && stepRings[1].at.x==30 && last>=0x80dd && last<=0x80e0);
    model.boneCount=4;move(MOVE_FLOAT,13,9,0);
    assert(rings()==13);
    s.model=0;move(MOVE_FLOAT,13,33,0);assert(rings()==13);
    s.model=(u32)(uintptr_t)&model;
    snapshot();
    for(int deep=0;deep<=1;deep++){
        stepsLoad();
        move(MOVE_LAND,12+deep,0,0);
        int count=deep?32:8;
        assert(rings()==2+deep && dropsActive()==count && stepRings[0].at.z==140);
        snapshot();
        stepsTick();assert(stepRings[0].time==68 && stepDrops[0].at.z>140);
        u32 seed=stepSeed;vertices=0;stepsDraw();stepsDraw();
        assert(vertices==2*(count*4+(2+deep)*16) && stepSeed==seed && stepRings[0].time==68);
        for(int i=0;i<35;i++)stepsTick();
        assert(!dropsActive() && rings()==(deep?32:10));
        for(int i=0;i<130;i++)stepsTick();
        assert(!rings());
    }
    model.boneCount=7;
    for(int action=1;action<=11;action++)for(int ground=0;ground<32;ground++){
        stepsLoad();
        D_800B8894=ground%6-1;
        for(int key=0;key<=33;key++)move(action,ground,key,(ground>>1)&1);
        move(action,ground,0,0);move(action,ground,33,0);
        snapshot();
    }
    assert(rand()==expected);
}
"""


def main():
    host = HOST.replace("SAMPLES", samples())
    particles = (NATIVE / "particles.h").read_text()
    noise = particles[particles.index("static u32 fxNoise"):particles.index("void spawnSparkBurst")]
    with tempfile.TemporaryDirectory() as work:
        def trace(code):
            binary = Path(work) / "check"
            subprocess.run(["nice", "-n", "10", "cc", "-std=c11", "-O1", "-Wall", "-Werror",
                            "-no-pie", "-fno-strict-aliasing", "-fsanitize=undefined,bounds",
                            "-fno-sanitize-recover=all", "-I", str(NATIVE), "-x", "c", "-",
                            "-lm", "-o", str(binary)], input=host + noise + code + CHECKS,
                           text=True, check=True, cwd=ROOT, env=dict(os.environ, TMPDIR=work))
            return subprocess.check_output(["nice", "-n", "10", str(binary)], cwd=ROOT)

        assert trace('#include "footsteps.h"\n') == trace(reference()), "movement trace differs from level.c"
    print("OK: level.c movement keys, material sounds, guards, splash physics, redraw and RNG")


if __name__ == "__main__":
    main()
