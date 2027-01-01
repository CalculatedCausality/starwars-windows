"""Linux host: nice -n 10 python3 -IB modding/tools/check_spacing.py TEMP_PARENT"""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
BASE = 'fa39166'
PREVIOUS = 'e0e4c21'

HARNESS = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <time.h>
#define M2CTX
#include "actor.h"
#define _stricmp strcasecmp
static List actors;
static int battlefield=1;
Script nativeDrillScript;
s32 D_800B7780;
ANGLE_LOOKUP
// Compare the spacing decision with identical incoming velocities.
static void tankMove(Actor *a){}
static void squadMove(Actor *a){}
static void drillShockStep(Actor *a){abort();}
static void assaultMove(Actor *a){}
#define infantry oldInfantry
#define steerSquad reference
BASELINE
#undef steerSquad
#undef infantry
#define infantry previousInfantry
#define steerSquad previous
#define blocksStep previousBlocks
PREVIOUS_CODE
#undef blocksStep
#undef steerSquad
#undef infantry
CURRENT

enum { N=1024 };
static struct { ListNode node; Actor actor; } slots[N];
static ListNode *order[N];
static Body bodies[N];
static BodyKind kinds[]={{.name="baron.baf"},{.name="BARONCOM.BAF"},{.name="gunggrd.baf"}};
static void setup(int n){
    actors=(List){.nodes=order,.capacity=N};
    for(int i=0;i<n;i++){
        bodies[i]=(Body){.radius=48,.kind=&kinds[0]};
        slots[i].actor=(Actor){.health=100,.body=&bodies[i],.v={600,0,11}};
        slots[i].node.next=actors.first;
        actors.first=&slots[i].node;
        order[i]=actors.first;
        actors.count++;
    }
}
static void match(SVec v,SVec want){
    assert(v.x==want.x && v.y==want.y && v.z==want.z);
}
static void cases(void){
    setup(10);
    Actor *a=&slots[0].actor,*b=&slots[1].actor;
    int offsets[]={-257,-256,-176,-175,-1,0,1,175,176,195,196,256,257};
    unsigned seen=0;
    for(int r=0;r<30000;r++){
        D_800B7780=r%2+136;
        for(int i=1;i<10;i++){
            Actor *other=&slots[i].actor;
            other->at=(SVec){rand()%515-257,rand()%515-257,rand()%259-129};
            other->health=rand()%4;
            bodies[i].kind=&kinds[rand()%3];
            bodies[i].radius=rand()%128;
            other->body=rand()%10?&bodies[i]:NULL;
        }
        if(r<13*13*4){
            slots[1].node.next=&slots[0].node;
            actors.first=&slots[1].node;
            actors.count=2;
            b->at=(SVec){offsets[r%13],offsets[r/13%13],r/169%2?128:129};
            b->body=&bodies[1];b->health=1;
            bodies[1]=(Body){.kind=&kinds[1],.radius=r/338?152:48};
        }else{
            actors.first=&slots[9].node;
            actors.count=10;
        }
        SVec v=r<15000?(SVec){600,0,11}:(SVec){rand()%65536-32768,rand()%65536-32768,7};
        a->v=v;reference(a);SVec want=a->v;
        a->v=v;steerSquad(a);match(a->v,want);
        if(r<15000){
            int xs[]={600,520,520,300,300,0,0,0},ys[]={0,300,-300,520,-520,600,-600,0};
            for(int i=0;i<8;i++)if(want.x==xs[i] && want.y==ys[i])seen|=1u<<i;
        }
    }
    assert(seen==255);
    puts("30000 matched cases, all seven turns and stop");
    // Added squads steer in drillAct. A second turn here would split a rank.
    setup(2);
    b->at.x=110;
    a->script=&nativeDrillScript;
    steerSquad(a);
    match(a->v,(SVec){600,0,11});
    // Coincident neighbours let the actor move away. Blockers beyond
    // the local buffer must still force a turn, then a stop.
    setup(40);
    for(int i=1;i<=4;i++){
        slots[i].actor.at=(SVec){i==1?110:i==2?-110:0,i==3?110:i==4?-110:0,0};
        a->v=(SVec){600,0,11};reference(a);SVec want=a->v;
        a->v=(SVec){600,0,11};steerSquad(a);match(a->v,want);
        assert(want.x!=600);
    }
    match(a->v,(SVec){0,0,11});
    // A callback can move a different actor or replace a node even when
    // the list count ends up unchanged. Check each intermediate decision.
    setup(9);
    for(int i=1;i<9;i++)slots[i].actor.at.x=32000;
    for(int step=0;step<6;step++){
        if(step==1)slots[6].actor.at.x=110;
        if(step==2){
            slots[7].node.next=&slots[5].node;
            order[6]=order[7];order[7]=order[8];actors.count--;
        }
        if(step==3){
            slots[9].actor=slots[6].actor;
            slots[9].node.next=actors.first;
            actors.first=order[actors.count++]=&slots[9].node;
        }
        if(step==4){
            slots[9].actor.at=(SVec){256,-256,128};
            bodies[6].radius=240;
        }
        if(step==5){a->at.x=-32768;slots[9].actor.at=(SVec){32767,0,0};}
        a->v=(SVec){600,0,11};reference(a);SVec want=a->v;
        a->v=(SVec){600,0,11};steerSquad(a);match(a->v,want);
        if(step<4)assert((want.x!=600)==(step%2));
        else assert((want.x!=600)==(step==4));
    }
    puts("overflow, relocation, deletion, spawn and coordinate edges matched");
}
static void bench(int pitch){
    setup(N);
    SVec want[N],input[N],before[N];
    for(int i=0;i<N;i++){
        Actor *a=&slots[i].actor;
        a->at=(SVec){(i%32-16)*pitch,(i/32-16)*pitch,-24576};
        bodies[i].kind=&kinds[i%2?2:i%7==0];
    }
    double ms[3]={0};
    int rounds=32;
    for(int r=0;r<rounds;r++){
        D_800B7780=136+r%2;
        for(int i=0;i<N;i++){
            slots[i].actor.at.x+=rand()%9-4;
            before[i]=slots[i].actor.at;
            input[i]=(SVec){rand()%1201-600,rand()%1201-600,11};
        }
        for(int pass=0;pass<3;pass++){
            for(int i=0;i<N;i++){
                slots[i].actor.v=input[i];
                slots[i].actor.at=before[i];
            }
            void (*move)(Actor*)=pass==2?steerSquad:pass?previous:reference;
            clock_t start=clock();
            for(int i=N-1;i>=0;i--){
                Actor *a=&slots[i].actor;
                move(a);
                a->at.x+=a->v.x*D_800B7780>>12;
                a->at.y+=a->v.y*D_800B7780>>12;
                if(i%37==0)slots[(i+683)%N].actor.at.y+=319;
            }
            ms[pass]+=1000.0*(clock()-start)/CLOCKS_PER_SEC;
            for(int i=0;i<N;i++){
                if(pass)match(slots[i].actor.v,want[i]);
                else want[i]=slots[i].actor.v;
            }
        }
    }
    printf("%d mixed actors, pitch %d, %d matched live rounds: CPU ms original %.3f, previous %.3f -> %.3f\n",
           N,pitch,rounds,ms[0]/rounds,ms[1]/rounds,ms[2]/rounds);
}
int main(void){
    // Both directions of a turn, repeated queries, and the uncached range.
    for(int n=-32768;n<=32767;n++){
        assert(lookupFixedCosine(n)==lround(cos(n/651.8986469)*4096));
        assert(lookupFixedSine(n)==lround(sin(n/651.8986469)*4096));
    }
    srand(73);
    cases();
    bench(48);bench(136);bench(144);bench(512);
}
'''


def spacing(text):
    return text[text.index('static int infantry('):text.index('static void checkRanks(')]


def check(parent):
    old = subprocess.check_output(['git', 'show', BASE + ':native/play.h'], cwd=ROOT, text=True)
    current = (ROOT / 'native/play.h').read_text()
    previous = subprocess.check_output(['git', 'show', PREVIOUS + ':native/play.h'], cwd=ROOT, text=True)
    source = HARNESS.replace('BASELINE', spacing(old)).replace('PREVIOUS_CODE', spacing(previous))
    runtime = (ROOT / 'native/runtime.h').read_text()
    source = source.replace('ANGLE_LOOKUP', runtime[runtime.index('static int lookupAngle('):
                                                    runtime.index('int normalizeVectorAndGetLength(')])
    source = source.replace('CURRENT', spacing(current))
    with TemporaryDirectory(dir=parent) as tmp:
        exe = Path(tmp).resolve() / 'spacing'
        for flags in ([], ['-U__SSE2__']):
            print('host flags:', flags, flush=True)
            subprocess.run(['clang', *flags, '-O2', '-fwrapv', '-fno-strict-aliasing', '-Inative/include',
                            '-x', 'c', '-', '-o', exe, '-lm'], cwd=ROOT, check=True,
                           env=dict(os.environ, TMPDIR=str(exe.parent)), input=source, text=True)
            subprocess.run([exe], check=True)


if __name__ == '__main__':
    check(sys.argv[1])
