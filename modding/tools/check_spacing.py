"""Linux host: nice -n 10 python3 -IB modding/tools/check_spacing.py TEMP_PARENT"""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
BASE = 'fa39166'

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
s32 D_800B7780;
// Compare the spacing decision with identical incoming velocities.
static void tankMove(Actor *a){}
static void squadMove(Actor *a){}
static void assaultMove(Actor *a){}
#define infantry oldInfantry
#define steerSquad reference
BASELINE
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
}
static void bench(int pitch){
    setup(N);
    SVec want[N],input[N];
    for(int i=0;i<N;i++){
        Actor *a=&slots[i].actor;
        a->at=(SVec){(i%32-16)*pitch,(i/32-16)*pitch,-24576};
        bodies[i].kind=&kinds[i%2?2:i%7==0];
    }
    double ms[2]={0};
    int rounds=32;
    for(int r=0;r<rounds;r++){
        D_800B7780=136+r%2;
        for(int i=0;i<N;i++){
            slots[i].actor.at.x+=rand()%9-4;
            input[i]=(SVec){rand()%1201-600,rand()%1201-600,11};
        }
        for(int pass=0;pass<2;pass++){
            for(int i=0;i<N;i++)slots[i].actor.v=input[i];
            void (*move)(Actor*)=pass?steerSquad:reference;
            clock_t start=clock();
            for(int i=0;i<N;i++)move(&slots[i].actor);
            ms[pass]+=1000.0*(clock()-start)/CLOCKS_PER_SEC;
            for(int i=0;i<N;i++){
                if(pass)match(slots[i].actor.v,want[i]);
                else want[i]=slots[i].actor.v;
            }
        }
    }
    printf("%d mixed actors, pitch %d, %d matched rounds: spacing CPU ms %.3f -> %.3f\n",
           N,pitch,rounds,ms[0]/rounds,ms[1]/rounds);
}
int main(void){
    srand(73);
    cases();
    bench(136);bench(144);bench(512);
}
'''


def spacing(text):
    return text[text.index('static int infantry('):text.index('static void checkRanks(')]


def check(parent):
    old = subprocess.check_output(['git', 'show', BASE + ':native/play.h'], cwd=ROOT, text=True)
    current = (ROOT / 'native/play.h').read_text()
    source = HARNESS.replace('BASELINE', spacing(old)).replace('CURRENT', spacing(current))
    with TemporaryDirectory(dir=parent) as tmp:
        exe = Path(tmp).resolve() / 'spacing'
        subprocess.run(['clang', '-O2', '-fwrapv', '-fno-strict-aliasing', '-Inative/include',
                        '-x', 'c', '-', '-o', exe, '-lm'], cwd=ROOT, check=True,
                       env=dict(os.environ, TMPDIR=str(exe.parent)), input=source, text=True)
        subprocess.run([exe], check=True)


if __name__ == '__main__':
    check(sys.argv[1])
