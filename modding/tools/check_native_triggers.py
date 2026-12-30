"""Linux host: nice -n 10 python3 -IB modding/tools/check_native_triggers.py"""
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
level = (native / 'src/level.c').read_text()
actor = (native / 'src/actor4.c').read_text()
particles = (native / 'particles.h').read_text()
target = (native / 'include/target.h').read_text()


def function(text, start):
    begin = text.index(start)
    return text[begin:text.index('\n}', begin) + 2] + '\n'


# Use the recovered dispatcher as the inventory, and the native renderer
# up to the point where it would allocate particles or explosions.
original = function(level, 'void spawnTriggeredEffect(SVec* at, u32 what) {')
effects = re.findall(r'\bcase\s+(\d+):', original)
source = r'''
#include <assert.h>
#include <stdint.h>
typedef int16_t s16;
typedef int32_t s32;
typedef struct {s16 x,y,z,pad;} SVec;
typedef struct {s16 x,y,z,state,what,radius;} Trigger;
typedef struct {uint8_t triggers[4];} Spawn;
typedef struct {Spawn *spawn;} Actor;
static struct {s32 triggerCount; Trigger *triggers;} level,*D_8009A9A0=&level;
static SVec viewer,*D_8007A08C=&viewer;
static int calls, sparks, flashes, explosions, audio;
static Trigger *expected;
static int effect;
static void record(SVec *at,int what){
    assert(at==(SVec*)expected && what==effect);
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
source += function(particles, 'void spawnTriggeredEffect(SVec *at,int what){')
source += '#define spawnTriggeredEffect(at,id) (record(at,id),spawnTriggeredEffect(at,id))\n'
adapted = subprocess.check_output(['bash', native / 'recovered.sh', '--level-effects'], text=True)
source += function(adapted, '#define NEAR_TRIGGER')
source += 'typedef SVec Viewer; static struct {Viewer view;} shotCamera;\n'
source += function((native / 'play.h').read_text(), 'static void cameraEffectTriggers(void){')
source += next(line for line in target.splitlines() if line.startswith('#define BY_VALUE(')) + '\n'
source += function(actor, '#define TRIGGER_OFF')
source += 'static const int ids[]={' + ','.join(effects) + '};\n'
source += r'''
static void tick(Trigger *t,int what){
    expected=t;
    effect=what;
    calls=sparks=flashes=explosions=audio=0;
    updateEffectTriggers();
    assert(calls==(t!=0));
    assert(audio==(t && what==20));
    if(!t)assert(!sparks && !flashes && !explosions);
}

int main(void){
    // Active guards catch iteration or link writes past either endpoint.
    Trigger storage[5];
    for(int i=0;i<5;i++)storage[i]=(Trigger){10,-10,30,1,7,5};
    Trigger *t=level.triggers=storage+1;
    viewer=(SVec){10,-10,30,0};
    tick(0,0);
    level.triggerCount=1;
    // FEDSHIP, both campaigns: walk to the chair beside Qui-Gon, tick 1180.
    *t=(Trigger){-1152,6528,-22016,1,0,256};
    viewer=(SVec){-1178,6549,-22016,0};
    shotCamera.view=(Viewer){-1391,6338,-21330,0};
    cameraEffectTriggers();
    assert(!calls && !sparks && D_8007A08C==&viewer);
    // The effect is still live when the viewer itself enters its radius.
    shotCamera.view=viewer;
    viewer=(SVec){10,-10,30,0};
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
        assert(flashes==(!sparks || id==13 || id==14 || id==19));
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
            assert(!t->state && flashes==1);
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
    viewer=(SVec){10,-10,30,0};
    tick(t,0);
    t->radius=0;
    tick(0,0);
    t->radius=5;

    // Both branches must handle a full signed coordinate span and a sum
    // larger than INT32_MAX even when each individual square fits.
    for(int i=0;i<2;i++){
        s16 low=i?0:INT16_MIN;
        viewer=(SVec){low,low,low,0};
        *t=(Trigger){INT16_MAX,INT16_MAX,INT16_MAX,1,0,INT16_MAX};
        tick(0,0);
        t->state=0;
        tick(0,0);
        assert(t->state==1);
    }
    viewer=(SVec){10,-10,30,0};
    *t=(Trigger){10,-10,30,1,0,5};

    level.triggerCount=3;
    t[1].what=-1;
    t[1].state=0;
    Spawn spawn={{3,0,0,1}};
    Actor actor={&spawn};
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
}
'''

with TemporaryDirectory() as directory:
    binary = Path(directory) / 'triggers'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-fsanitize=undefined',
                    '-fno-sanitize-recover=all', '-x', 'c', '-', '-o', binary],
                   input=source, text=True, check=True, env=dict(os.environ, TMPDIR=directory))
    subprocess.run([binary], check=True, cwd=directory)
print(f'{len(effects)} source effects, proximity states, boundaries and actor links passed')
