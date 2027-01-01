"""Host-only differential check. Run: python3 -IB modding/tools/check_squads.py TEMP_PARENT"""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
BASES = ('51870ce', '79b8116')

HARNESS = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#define M2CTX
#include "actor.h"
#define CHECK assert
#define _strnicmp strncasecmp
typedef struct { SVec at; int dead; Body *body; } Player;
static Player *D_8007A7A8;
typedef struct { Actor *owner; Body *body; } NativeHalo;
static NativeHalo *haloAt(int i){return NULL;}
static List actors;
Level level,*D_8009A9A0=&level;
static unsigned ticks;
static int battlefield,recording,restoring;
static struct { u8 pad; } inputs[8];
BURST_REPLAY
enum { MAX=2048 };
typedef struct { SVec from,to; } Ray;
static Ray rays[MAX],expected[MAX];
static int count;
static int findSphereSweepHitFace(SVec *from,SVec *to,int up,int radius,int mask,int how,int all){
    assert(up==128 && !radius && mask==3 && how==2 && all==1 && count<MAX);
    rays[count++]=(Ray){*from,*to};
    return ((from->x^to->y)&3)==1;
}
#include "squad.h"
static SquadMember *oldSquad;
static int oldCount,oldPacked;
#define squad oldSquad
#define squadCount oldCount
#define squadPacked oldPacked
#define squadThink reference
REFERENCE
#undef squadThink
#undef squadPacked
#undef squadCount
#undef squad

static struct { ListNode node; Actor a; } slots[MAX+1];
static Body bodies[MAX+1];
static BodyKind kinds[]={{.name="baron"},{.name="baroncom"},{.name="destroyr"},{.name="other"}};
static Script *script(const char *text){
    Script *s=calloc(1,sizeof *s+8*sizeof(ScriptStep));
    static s16 labels[]={1,2,3,4,5,6,7,8};
    s->labels=labels;s->unk2=8;s->stepCount=9;
    for(int i=0;i<8;i++)memcpy(&s->steps[i+1].data,text+2*i,2);
    return s;
}
static void respawn(void){
    Script *rifle=script("--hu--sl----di--");
    Body hero={.x=1750};
    Player p={.at={1750,0,0},.body=&hero};
    D_8007A7A8=&p;
    level.spawnCount=1;
    ticks=0;
    Actor *a=&slots[0].a;
    actors=(List){.first=&slots[0].node,.count=1};
    bodies[0]=(Body){.kind=&kinds[0],.side=2,.halo=-1};
    *a=(Actor){.body=&bodies[0],.health=10,.script=rifle,.state=ACTOR_ACTS};
    squadThink(&p);
    assert(squad[0].actor==a && squad[0].seen && squad[0].visible);
    Actor other=*a;
    detachSquadActor(&other); // same spawn, different actor
    other.number=-1;
    detachSquadActor(&other);
    assert(squad[0].actor==a);
    squadMove(a);
    assert(a->walks);
    // Retreat across the squad's sight radius while still in script range.
    // A previous firing pose alone is not permission to hold the turn.
    inputs[0].pad=1;
    restoring=1;
    assert(!replayPad(KEEP_BURST) && !replayPad(BREAK_RIFLE));
    restoring=0;
    ticks=4;a->target=&hero;
    squadAimed(a);
    assert(squad[0].aimed==5);
    ticks=5;p.at.x=hero.x=1900;
    squadThink(&p);
    assert(!squad[0].visible && squad[0].seen==1 && squad[0].contact.x==1750);
    for(int i=0;i<13;i++){
        recording=i!=8;
        restoring=i==1 || i==2;
        inputs[ticks].pad=i==2;
        battlefield=i==3;
        squad[0].hurt=i==4?6:0;
        squad[0].aimed=i==9?0:ticks;
        hero.x=i==11?1750:1900;
        hero.z=i==12?448:0;
        a->target=i==10?&bodies[1]:&hero;
        a->label=i==5?3:2;a->vars[4]=i==6?200:i==2?129:29;
        a->animNext=4;a->walks=a->v.x=a->v.y=0;
        if(i!=7)squadAimed(a);
        squadMove(a);
        if(i==0 || i==2 || i==8)assert(a->animNext==4 && !a->walks && !a->v.x && !a->v.y);
        else assert(a->animNext==2 && a->walks && !squad[0].aimed);
        if(i==4)assert(!strcmp(squad[0].order,"withdraw"));
        assert(inputs[ticks].pad==(i==0 || i==2) && inputs[0].pad==1);
        assert(!squad[0].visible && squad[0].seen==1 && squad[0].contact.x==1750);
    }
    inputs[ticks].pad=KEEP_BURST;
    assert(replayPad(BREAK_RIFLE));
    restoring=1;
    assert(replayPad(BREAK_RIFLE) && replayPad(KEEP_BURST));
    inputs[ticks].pad=BREAK_RIFLE;
    assert(!replayPad(KEEP_BURST));
    restoring=recording=battlefield=0;
    D_8007A7A8=NULL;
    // The allocator can return the very same address before the next
    // 5-tick order update. A fresh droid must have no previous contact.
    detachSquadActor(a);
    *a=(Actor){.body=&bodies[0],.health=1,.script=rifle,.state=ACTOR_ACTS};
    ticks=7;
    squadMove(a);
    assert(!a->walks && !a->v.x && !a->v.y);
    ticks=10;
    p.at.x=3000;
    squadThink(&p);
    assert(squad[0].actor==a && !squad[0].seen && !squad[0].hurt && !squad[0].order);
    free(squad);free(rifle);
    actors=(List){0};squad=NULL;squadCount=squadPacked=0;
}
static void run(int size,int mode,int spread,int rounds){
    battlefield=mode;
    Script *rifle=script("--hu--sl----di--"),*wheel=script(mode?"wamounficodifost":"wamounfifidifost");
    level.spawnCount=size+17;
    double before=0,after=0;
    srand(73);
    for(int r=0;r<rounds;r++){
        ticks=(spread?0u:2147483600u)+r*5;
        Player p={.at={r==0?100:3200,0,0},.dead=r==7};
        actors=(List){0};
        for(int i=0;i<size;i++){
            if(r==3 && !(i%7))continue; // disappear and rejoin
            int j=(i==2 && r==5)?size:i; // replacement at the same spawn
            int kind=i%4==3?3:i%11==1?1:i%13==2?2:0;
            if(!spread)kind=i%2?3:i%64==2?1:i%64==4?2:0;
            Body *b=&bodies[j];
            *b=(Body){.kind=&kinds[kind],.side=kind==3?1:2,.halo=-1};
            Actor *a=&slots[j].a;
            *a=(Actor){.number=i,.body=b,.health=100-(r>=2 && i%8==0?10:0),
                .script=kind==2?wheel:rifle,.state=ACTOR_ACTS};
            if(!spread){
                // Opposing ranks close, then intermingle. Move between updates.
                int x=335+144*((i/2)%16)-r*22;
                a->at=(SVec){(i%2?-x:x)+rand()%48,136*(i/32-size/64)+rand()%48,0};
                a->state=i%3?ACTOR_ACTS:0;
                p.at=(SVec){-3400,0,0};
            }else{
                a->at=(SVec){rand()%spread-spread/2,rand()%spread-spread/2,rand()%500};
                if(i==0)a->at=(SVec){0};
                if(i==1 || i==12)a->at=(SVec){i==1?300:-300,0,0};
                if(i==3 || i==7)a->at=(SVec){0,i==3?100:-100,0};
            }
            if(i==7)a->number=-1;
            if(i==4 && r==9)a->number=0;
            if(size==65){
                // Equal officers across a word boundary. Include the first
                // and last map cells, and the exact 2200-unit exclusion.
                int edge=r%2?32767:-32768,sign=r%2?-1:1;
                a->at=(SVec){edge,edge,0};
                if(i==31 || i==32){
                    b->kind=&kinds[1];b->side=2;a->script=rifle;
                    if(i==31)a->at.x+=sign*(2199+r/2);
                    else a->at.y+=sign*2199;
                }else if(i)b->kind=&kinds[3];
            }
            if(r==4 && i%5==1)a->health=0;
            if(r==6 && i%6==2)a->body=NULL;
            if(r==8 && i%6==2)a->script=NULL;
            slots[j].node.next=actors.first;actors.first=&slots[j].node;actors.count++;
        }
        count=0;clock_t start=clock();reference(&p);before+=clock()-start;
        int n=count;memcpy(expected,rays,n*sizeof *rays);
        count=0;start=clock();squadThink(&p);after+=clock()-start;
        assert(count==n && !memcmp(expected,rays,n*sizeof *rays));
        assert(oldCount==squadCount && oldPacked==squadPacked);
        for(int i=0;i<squadCount;i++){
            assert(!memcmp(&oldSquad[i],&squad[i],sizeof *squad));
            if(squad[i].updated==ticks+1)oldSquad[i].order=squad[i].order="patrol";
        }
        if(mode && size==16 && r<2){
            assert(squad[0].leader==1);
            assert(squad[0].contact.x==(r?0:100) && squad[0].contact.y==(r?-100:0));
        }
        if(size==65)assert(squad[0].leader==(r<2?31:32));
    }
    printf("%d actors mode %d %s %d: %d matched updates, mean CPU ms %.4f -> %.4f\n",
        size,mode,spread?"span":"opposing ranks, span",spread?spread:136*((size-1)/32),
        rounds,1000*before/rounds/CLOCKS_PER_SEC,1000*after/rounds/CLOCKS_PER_SEC);
    free(squad);free(oldSquad);free(rifle);free(wheel);
    squad=oldSquad=NULL;squadCount=oldCount=squadPacked=oldPacked=0;
}
static void compareGoals(SVec from,SVec player,SVec *targets,int n){
    SVec goal=player;
    float best=squadDistance(from,goal);
    for(int j=0;j<n;j++){
        SVec at=targets[j];
        if(abs(from.x-at.x)>=best || abs(from.y-at.y)>=best)continue;
        float d=squadDistance(from,at);
        if(d<best){best=d;goal=at;}
    }
    SVec actual=squadGoal(from,player,targets,n);
    assert(actual.x==goal.x && actual.y==goal.y && actual.z==goal.z);
}
static void goalEdges(void){
    SVec zero={0},lo={-32768,-32768},hi={32767,32767};
    // Z identifies the winner even when opponents share XY.
    SVec ranks[]={{3,4,1},{-4,3,2},{4,-3,3},{3,4,4},{0,0,5}};
    for(int n=0;n<=5;n++){
        compareGoals(zero,(SVec){5,0,6},ranks,n);
        compareGoals(zero,hi,ranks,n);
        compareGoals(zero,zero,ranks,n);
    }
    // Include distances that round to the same float and sums beyond 32 bits.
    for(int x=1;x<=65535;x++){
        int a=x-32768;
        SVec near[]={{a,-32767,1},{a,-32768,2},{a-1,-32767,3},{a-1,-32768,4}};
        compareGoals(lo,hi,near,2);
        compareGoals(lo,(SVec){a,-32767},near,4);
        SVec far[]={{a,32767,1},{32767,a,2},{a-1,32767,3}};
        compareGoals(lo,hi,far,3);
        compareGoals(hi,lo,far,3);
    }
}
int main(void){
    goalEdges();
    int radii[]={1400,1600,2200,2400};
    for(int i=0;i<4;i++){
        int r=radii[i];
        for(int x=0;x<=r;x++){
            int edge=sqrt(r*r-x*x);
            for(int y=edge-2;y<=edge+2;y++)for(int z=447;z<=448;z++){
                SVec a={0},b={-x,y,z};
                assert(squadNeighbour(a,b,r)==squadNear(a,b,r));
            }
        }
        assert(!squadNeighbour((SVec){-32768,-32768},(SVec){32767,32767},r));
    }
    setenv("TPM_CLASSIC_SQUADS","1",1);
    Player p={0};reference(&p);squadThink(&p);assert(!oldSquad && !squad);
    unsetenv("TPM_CLASSIC_SQUADS");
    respawn();
    run(0,0,100,1);run(16,1,65536,16);run(65,0,100,4);run(128,0,5000,16);
    run(512,2,1400,16);run(1024,1,18000,16);run(2048,2,65536,12);
    run(271,1,0,100);run(512,1,0,100);run(1024,1,0,100);
}
'''


def check(parent, base):
    print('Reference:', base, flush=True)
    old = subprocess.check_output(['git', 'show', base + ':native/squad.h'], cwd=ROOT, text=True)
    reference = old[old.index('static void squadThink'):old.index('// Called after')]
    if 'SquadBlock' in reference:
        block = old[old.index('typedef struct { unsigned x'):old.index('enum { SQUAD_COMMAND')]
        reference = (block + reference).replace('SquadBlock', 'OldBlock')
    save = (ROOT / 'native/save.h').read_text()
    start = save.index('enum { KEEP_BURST=')
    replay = save.index('static int replayPad(')
    burst = save[start:save.index(';', start)+1] + '\n' + save[replay:save.index('\n}', replay)+2]
    with TemporaryDirectory(dir=parent) as tmp:
        exe = Path(tmp).resolve() / 'squads'
        subprocess.run(['clang', '-O2', '-fwrapv', '-fno-strict-aliasing', '-Inative/include',
                        '-Inative', '-x', 'c', '-', '-o', exe, '-lm'], cwd=ROOT,
                       env=dict(os.environ, TMPDIR=str(exe.parent)), check=True,
                       input=HARNESS.replace('REFERENCE', reference).replace('BURST_REPLAY', burst), text=True)
        subprocess.run([exe], check=True)


if __name__ == '__main__':
    for base in BASES:
        check(sys.argv[1], base)
