"""Linux host: nice -n 10 python3 -IB modding/tools/check_native_triggers.py"""
from hashlib import sha256
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
sys.path.insert(0, str(native.parent / 'web'))
import effect_data

level = (native / 'src/level.c').read_text()
actor = (native / 'clones/actor_conditions.c').read_text()
particles = (native / 'particles.h').read_text()
target = (native / 'include/target.h').read_text()


def function(text, start):
    begin = text.index(start)
    return text[begin:text.index('\n}', begin) + 2] + '\n'


# Use the recovered dispatcher as the inventory. Run the actual ported
# particle lists up to the boundary between simulation and rendering.
original = function(level, 'void spawnTriggeredEffect(SVec* at, u32 what) {')
effects = re.findall(r'\bcase\s+(\d+):', original)
source = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define M2CTX
#include "include/actor.h"
#undef SIZE
#undef AT
#define SIZE(type,n) _Static_assert(sizeof(void*)!=4 || sizeof(type)==n,#type)
#define AT(type,field,n) _Static_assert(__builtin_offsetof(type,field)==n,#field)
#define CHECK assert
static FILE *disc;
static int assetRead(const char *tag,void *p,size_t n){
    if(disc){
        long offset;
        if(!strcmp(tag,"FKND") && n==18*88)offset=0x691e0;
        else if(!strcmp(tag,"FSIN") && n==1024)offset=0x6b868;
        else return 0;
        return !fseek(disc,offset,SEEK_SET) && fread(p,1,n,disc)==n;
    }
    FILE *file=fopen(tag,"rb");
    if(!file)return 0;
    int ok=fread(p,1,n,file)==n && fgetc(file)==EOF && !ferror(file);
    fclose(file);
    return ok;
}
static Level level;
Level *D_8009A9A0=&level;
static Viewer viewer;
Viewer *D_8007A08C=&viewer;
s32 D_800B6AD4;
static int calls, sparks, flashes, explosions, audio, preset, scene;
static Trigger *expected;
static int effect;
static void record(SVec *at,int what){
    assert(scene || (at==(SVec*)expected && what==effect));
    calls++;
}
#define spawnSparkBurst(n,at,...) (assert((at)==(SVec*)expected),sparks++)
#define fxFlash(at,...) (assert((at)==(SVec*)expected),flashes++)
#define spawnOrQueueExplosion(at,...) (assert((at)==(SVec*)expected),explosions++)
static void fxTriggeredExplosionAudio(SVec *at){
    assert(at==(SVec*)expected);
    audio++;
}
'''
source += function((native / 'footsteps.h').read_text(), 'static u32 stepMix(')
source += '#include "plumes.h"\n'
source += '\n#define fxSource(at,id,follow) (preset=(id),fxSource(at,preset,follow))\n'
source += function(particles, 'static void triggerBlast(')
source += function(particles, 'void spawnTriggeredEffect(SVec *at,int what){')
source += function(particles, 'void spawnImpactEffectAtCoords(int n,int x,int y,int z,int what){')
source += r'''
static int dispatch[8], dispatched, comparing;
static void observe(SVec *at,int what){
    Trigger *t=(Trigger*)at;
    assert(dispatched<8 && t->what==what);
    dispatch[dispatched++]=t-level.triggers;
}
#define spawnTriggeredEffect(at,id) (comparing ? observe(at,id) : (record(at,id),spawnTriggeredEffect(at,id)))
'''
# Compare order and state transitions against level.c with widened products.
reference = function(level, '#define NEAR_TRIGGER').replace(' * ', ' * 1LL * ')
source += reference.replace('updateEffectTriggers', 'referenceTriggers')
source += '#include "clones/effect_triggers.h"\n'
source += r'''
static void compareDispatch(void){
    comparing=1;
    Trigger triggers[]={{0,0,0,1,7,5},{0,0,0,0,6,5},{0,0,0,0,-1,5},
        {0,0,0,0,-32762,5},{0,0,0,2,10,-5},{0,0,0,1,7,5},
        {INT16_MAX,0,0,1,7,INT16_MAX},{INT16_MAX,0,0,0,7,INT16_MAX}};
    Trigger copy[8];
    for(int x=-6;x<=6;x++){
        viewer=(Viewer){.x=x==6?INT16_MIN:x};
        level.triggerCount=8;
        memcpy(copy,triggers,sizeof copy);
        level.triggers=copy;
        dispatched=0;
        referenceTriggers();
        int order[8],count=dispatched;
        memcpy(order,dispatch,sizeof order);
        level.triggers=triggers;
        dispatched=0;
        updateEffectTriggers();
        assert(count==dispatched && !memcmp(order,dispatch,count*sizeof *order));
        assert(!memcmp(copy,triggers,sizeof copy));
    }
    level.triggers=NULL;
    level.triggerCount=0;
    comparing=0;
}
'''
source += 'static struct {Viewer view;} shotCamera;\n'
source += function((native / 'play.h').read_text(), 'static void cameraEffectTriggers(void){')
source += next(line for line in target.splitlines() if line.startswith('#define BY_VALUE(')) + '\n'
source += function(actor, '#define TRIGGER_OFF')
source += 'static const int ids[]={' + ','.join(effects) + '};\n'
# Observe the real texture batches, including repeated draws at one tick.
missile = (native / 'missile.h').read_text()
source += r'''
typedef struct {float x,y,z;} Vec;
enum {SMOKE_FRAMES=16,FX_SMOKE=7};
static unsigned ticks,smokeSize=64,smokeColors[2];
static Billboard drawn[PARTICLES_MOST+1];
static int quads,textureFrame,binds;
#define min(a,b) ((a)<(b)?(a):(b))
#define glEnable(...)
#define glDisable(...)
#define glBlendFunc(...)
#define glBegin(...)
#define glEnd()
#define glBindTexture(target,id) (binds++,textureFrame=(id)-FX_SMOKE)
static int fxPictures[FX_SMOKE+SMOKE_FRAMES];
static void smokeQuad(Vec p,int size,u32 color){
    assert(quads<=PARTICLES_MOST && textureFrame>=0 && textureFrame<SMOKE_FRAMES);
    drawn[quads++]=(Billboard){p.x,p.y,p.z,size,textureFrame,color};
}
'''
source += missile[missile.index('typedef struct {'):missile.index('static void emitMissileSmoke')]
source += function(missile, 'static void drawSmoke(void){')
source += r'''
static void tick(Trigger *t,int what){
    expected=t;
    effect=what;
    calls=sparks=flashes=explosions=audio=0;
    preset=-1;
    updateEffectTriggers();
    emitAndUpdateParticles();
    assert(calls==(t!=0));
    assert(audio==(t && what==20));
    if(!t)assert(!sparks && !flashes && !explosions && preset==-1);
}

static void checkDraw(void){
    Billboard first[PARTICLES_MOST+1];
    Vec trail={10,20,30};
    ticks=112;
    MissileSmoke *batch=missileSmoke+(ticks-1)%SMOKE_FRAMES;
    *batch=(MissileSmoke){.points=&trail,.born=ticks-1,.count=1};
    u32 seed=D_8005B678;
    for(int pass=0;pass<2;pass++){
        quads=binds=0;
        drawSmoke();
        assert(binds==16 && quads==fxCount+1 && seed==D_8005B678);
        size_t bytes=quads*sizeof *first;
        if(!pass)memcpy(first,drawn,bytes);
        else assert(!memcmp(first,drawn,bytes));
    }
    *batch=(MissileSmoke){0};
}
static void vents(int replay){
    Trigger vents[2]={{-1907,8077,-22004,1,-32762,3072},{-896,8089,-22016,1,-32762,3072}};
    Spawn spawn={.triggers={1,2}};
    Actor a={.spawn=&spawn};
    D_800B6AD4=0;
    fxSourcesLoad();
    level.triggers=vents;level.triggerCount=2;
    shotCamera.view=(Viewer){.x=-1221,.y=5818,.z=-21376};
    scene=1;calls=0;
    cameraEffectTriggers();emitAndUpdateParticles();
    assert(!calls && !fxCount);
    setActorTriggerEnabled(&a,1,0);
    setActorTriggerEnabled(&a,1,1<<16);
    for(int tick=1;tick<=112;tick++){
        cameraEffectTriggers();emitAndUpdateParticles();
        assert(calls==2 && !vents[0].state && !vents[1].state);
        if(tick<=60)assert(fxCount==2*(tick/2));
        if(tick==2)for(int i=0;i<2;i++){
            const Billboard *b=fxCloud+i;
            assert(b->x>=vents[i].x && b->x<=vents[i].x+3 && b->z==vents[i].z);
            assert(b->picture==15 && b->color==0x2f3f2f && b->size==32*255);
        }
    }
    static Billboard original[PARTICLES_MOST];
    static int count;
    if(replay){
        assert(count==fxCount && !memcmp(original,fxCloud,count*sizeof *original));
        checkDraw();
    }else{
        count=fxCount;
        memcpy(original,fxCloud,count*sizeof *original);
    }
    for(int i=0;i<2;i++){
        const ParticleSource *s=fxSources+i;
        assert(s->on && s->kind==fxKinds && s->source==(FxPlace*)(vents+i));
        int rising=0,count=0;
        for(Particle *p=s->first;p;p=p->next){
            assert(p->vz>=7 && p->vz<=10 && p->aging==4);
            rising+=p->z>vents[i].z+300;count++;
        }
        assert(rising && count>=31 && count<=34);
    }
    setActorTriggerEnabled(&a,0,0);
    cameraEffectTriggers();emitAndUpdateParticles();
    assert(vents[0].state && !vents[1].state && fxCount>50);
    shotCamera.view.y=0;
    for(int i=0;i<72;i++){cameraEffectTriggers();emitAndUpdateParticles();}
    assert(vents[1].state && !fxCount && !fxLive);
    shotCamera.view.y=5818;
    cameraEffectTriggers();emitAndUpdateParticles();
    assert(calls==3 && !vents[1].state && !fxCount);
    emitAndUpdateParticles();assert(fxCount==1);

    // The same coordinates on another level use the regular steam preset.
    D_800B6AD4=1;
    fxSourcesLoad();
    vents[1].state=1;
    cameraEffectTriggers();emitAndUpdateParticles();
    assert(fxCount==1 && fxSources[0].kind==fxKinds+1 && fxPool[255].aging==3);
    SVec bone={1,2,3,99};
    spawnTriggeredEffect(&bone,6);
    assert(bone.pad==99 && fxSources[1].source==&fxSources[1].own);
    emitAndUpdateParticles();assert(!fxSources[1].on);

    // Exhausted sources leave a trigger armed. Reuse must not resize
    // earlier puffs, and the fixed pool survives repeated saturation.
    fxSourcesLoad();
    vents[1].state=1;
    for(int i=0;i<16;i++)spawnImpactEffectAtCoords(0,i,0,0,14);
    cameraEffectTriggers();assert(vents[1].state);
    emitAndUpdateParticles();assert(fxCount==128);
    cameraEffectTriggers();assert(!vents[1].state);
    emitAndUpdateParticles();assert(fxCount==129 && fxCloud[1].size<=51*128);
    for(int j=0;j<30;j++){
        for(int i=0;i<16;i++)spawnImpactEffectAtCoords(0,i,0,0,15);
        emitAndUpdateParticles();assert(fxCount<=256);
    }
    shotCamera.view.y=0;
    cameraEffectTriggers();
    for(int j=0;j<100;j++)emitAndUpdateParticles();
    assert(!fxCount && !fxLive);
}

static void movingSource(void){
    // Reference snapshots from the port: interpolate from the preceding tick,
    // newest first. The last frame remains visible after the list empties.
    fxSourcesLoad();
    FxPlace moving={1,2,3,0};
    SVec velocity={-7,13,0};
    ParticleKind kind={.every=2,.count=3,.life=4,.aging=2,.size=40,.randomSize=127,
        .vz=-8,.dragX=128,.dragY=64,.turnX=19,.turnY=-17};
    assert(fxStartSource(&moving,&velocity,&kind,SOURCE_GOES_WITH)==&moving);
    moving=(FxPlace){-40,24,-6,0};
    emitAndUpdateParticles();
    assert(!fxCount && !D_8005B678);
    moving=(FxPlace){-30,13,-2,0};
    emitAndUpdateParticles();
    assert(fxCount==3 && fxCloud[0].x==-34 && fxCloud[0].y==16 && fxCloud[0].z==-4);
    assert(fxCloud[1].x==-37 && fxCloud[2].x==-40 && fxCloud[2].size==1440);
    assert(kind.sway[0]==57 && kind.sway[1]==-51 && D_8005B678==0x8144c251u);
    moving.flags=1;
    emitAndUpdateParticles();
    assert(fxCount==3 && fxCloud[0].x==-41 && fxCloud[0].y==29 && fxCloud[0].z==-12);
    emitAndUpdateParticles();
    assert(!fxLive && fxCount==3 && fxCloud[0].x==-45 && fxCloud[0].y==32);
    assert(fxCloud[0].z==-20 && fxCloud[0].size==1280);
    emitAndUpdateParticles();
    assert(!fxCount && D_8005B678==0x8144c251u);
}

int main(int argc,char **argv){
    assert(argc==2);
    compareDispatch();
    for(unsigned i=0;i<sizeof fxPictures/sizeof *fxPictures;i++)fxPictures[i]=i;
    srand(42);int next=rand();srand(42);
    disc=fopen(argv[1],"rb");assert(disc);
    fxSourcesLoad();
    ParticleKind kinds[18];
    s16 sines[512];
    memcpy(kinds,fxKinds,sizeof kinds);
    memcpy(sines,particleSines,sizeof sines);
    // Active guards catch iteration or link writes past either endpoint.
    Trigger storage[5];
    for(int i=0;i<5;i++)storage[i]=(Trigger){10,-10,30,1,7,5};
    Trigger *t=level.triggers=storage+1;
    viewer=(Viewer){.x=10,.y=-10,.z=30};
    tick(0,0);
    level.triggerCount=1;
    // FEDSHIP, both campaigns: walk to the chair beside Qui-Gon, tick 1180.
    *t=(Trigger){-1152,6528,-22016,1,0,256};
    viewer=(Viewer){.x=-1178,.y=6549,.z=-22016};
    shotCamera.view=(Viewer){.x=-1391,.y=6338,.z=-21330};
    cameraEffectTriggers();
    assert(!calls && !sparks && D_8007A08C==&viewer);
    // The effect is still live when the viewer itself enters its radius.
    shotCamera.view=viewer;
    viewer=(Viewer){.x=10,.y=-10,.z=30};
    expected=t;
    cameraEffectTriggers();
    assert(calls==1 && sparks==1 && D_8007A08C==&viewer);
    *t=storage[0];
    for(unsigned i=0;i<sizeof ids/sizeof *ids;i++){
        int id=ids[i];
        t->what=id;
        tick(t,id);
        assert(sparks==(id==0 || id==24 || id==7 || id==13 || id==14 ||
                        id==15 || id==19 || id==20 || id==34));
        assert(explosions==(id==15 || id==20));
        assert(flashes==(id==32 || id==33));
        static const int source[35]={[5]=10,[6]=1,[11]=8,[12]=9,[13]=13,[14]=15,
            [19]=17,[20]=16,[21]=9,[22]=12,[23]=13,[25]=16,[29]=7};
        assert(preset==(source[id]?source[id]:-1));
        if(id==6 || id==11 || id==23 || id==25){
            assert(!t->state);
            for(int n=0;n<50;n++)tick(0,0);
            viewer.x+=5;
            tick(0,0); // Exactly on the radius, still attached.
            assert(!t->state);
            viewer.x++;
            tick(0,0);
            assert(t->state==1);
            viewer.x-=6;
            tick(t,id);
            assert(!t->state && preset==source[id] && !flashes);
            t->what=(s16)(id|0x8000);
            tick(0,0);
        }
        assert(t->state==1);
    }
    t->what=10; // Forwarded, no native particle handler.
    tick(t,10);
    assert(!sparks && !flashes && !explosions);
    t->what=0;
    viewer.y=-13;
    viewer.z=34;
    tick(0,0); // Exactly radius: no entry.
    viewer.z--;
    tick(t,0);
    tick(t,0); // Dispatch itself does not consume the trigger.
    viewer=(Viewer){.x=10,.y=-10,.z=30};
    tick(t,0);
    t->radius=0;
    tick(0,0);
    t->radius=5;

    // Both branches must handle a full signed coordinate span and a sum
    // larger than INT32_MAX even when each individual square fits.
    for(int i=0;i<2;i++){
        s16 low=i?0:INT16_MIN;
        viewer=(Viewer){.x=low,.y=low,.z=low};
        *t=(Trigger){INT16_MAX,INT16_MAX,INT16_MAX,1,0,INT16_MAX};
        tick(0,0);
        t->state=0;
        tick(0,0);
        assert(t->state==1);
    }
    viewer=(Viewer){.x=10,.y=-10,.z=30};
    *t=(Trigger){10,-10,30,1,0,5};

    level.triggerCount=3;
    t[1].what=-1;
    t[1].state=0;
    Spawn spawn={.triggers={3,0,0,1}};
    Actor actor={.spawn=&spawn};
    setActorTriggerEnabled(&actor,0,1<<16);
    assert(t[0].what==0 && t[2].what==7);
    setActorTriggerEnabled(&actor,0,3<<16);
    tick(t+2,7);
    assert(t[0].what==INT16_MIN && t[1].state==0);
    t[0].state=0;
    setActorTriggerEnabled(&actor,0,0);
    tick(0,0);
    assert(t[0].state==1 && t[2].what==INT16_MIN+7);
    setActorTriggerEnabled(&actor,1,3<<16);
    tick(t,0);
    setActorTriggerEnabled(&actor,1,0);
    t[0].what=-1;
    tick(t+2,7);
    assert(t[1].what==-1 && storage[0].what==7 && storage[4].what==7);
    vents(0);
    fclose(disc);disc=NULL;
    memset(fxKinds,0,sizeof fxKinds);
    memset(particleSines,0,sizeof particleSines);
    fxSourcesLoad();
    assert(!memcmp(kinds,fxKinds,sizeof kinds));
    assert(!memcmp(sines,particleSines,sizeof sines));
    vents(1);
    movingSource();
    assert(rand()==next);
}
'''

with TemporaryDirectory() as directory:
    binary = Path(directory) / 'triggers'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-fno-strict-aliasing', '-fsanitize=undefined',
                    '-fno-sanitize-recover=all', '-I', native, '-x', 'c', '-', '-o', binary],
                   input=source, text=True, check=True, env=dict(os.environ, TMPDIR=directory))
    disc = native.parent / 'disc/SLES_020.34'
    original_data = disc.read_bytes()
    assert sha256(original_data).hexdigest() == 'b6e30fc43988623c31eee487ceec75cd827ac1a9eb824490200582f3edbb4196'
    sections = effect_data.sections(original_data)
    for tag in ('FKND', 'FSIN'):
        (Path(directory) / tag).write_bytes(sections[tag])
    subprocess.run([binary, disc], check=True, cwd=directory)
print(f'{len(effects)} effects, camera, actor links, both vents, steam, limits, native particle sections, redraw and RNG passed')
