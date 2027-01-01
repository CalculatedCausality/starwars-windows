"""Compare both native nearest-target lookups with historical and pre-index code."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TEMP = Path(os.environ.get("TMPDIR", "/tmp/opencode/show/phantom/performance/actor-next"))
BASES = {"before": "3f746c8", "previous": "79b8116", "dense": "4ea3490"}
HEAD = r"""
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define M2CTX
#include "actor.h"
#define TPM_PORT
"""


def lookup(name):
    if name == "after":
        return HEAD + r"""
#include "clones/actor_movement.c"
s32 after(int path, Actor *a, int key, int what, int alt, SVec *at, Body **b) {
    return path ? nearestForKey(a,key,what,alt,at,b) : targetNearest(a,what,alt,at,b);
}
"""

    def source(path):
        rev = BASES[name]
        return subprocess.check_output(["git", "show", rev + ":" + path], cwd=ROOT, text=True)

    actor = source("native/src/actor3.c")
    text = HEAD + source("native/include/target.h")
    for fn in ("distanceTo", "findNearest"):
        start = actor.index("static inline s32 " + fn + "(")
        text += "\n" + actor[start:actor.index("\n}", start)+2]
    return text + f"""
s32 {name}(int path, Actor *a, int key, int what, int alt, SVec *at, Body **b) {{
    return path ? findNearest(a,at,b,key,what,alt) : targetNearest(a,what,alt,at,b);
}}
"""


RUNTIME = r"""
#include <limits.h>
#include <stdint.h>
#include <string.h>
#define CHECK assert
#define max(a,b) ((a)>(b)?(a):(b))
extern List actors;
static List bodies;
static void detachSquadActor(Actor *a){}
static void detachSounds(void *p,unsigned size){}
"""
TEST = r"""
void setBattlePass(int);
unsigned packedTeams(void);
void *prependListItem(List *);
void removeListItem(List *,void *);
typedef s32 Lookup(int,Actor*,int,int,int,SVec*,Body**);
Lookup before, previous, dense, after;
Lookup *versions[]={before,previous,dense,after};
enum { N = 1024, TARGET_LIMIT = 8192 };
List actors, *D_8007A144 = &actors;
Body bodies[TARGET_LIMIT+1], *D_8007A1BC;
s32 D_8007A1B8, D_800B8208;
SVec D_800B7810;
Actor *a[N];
ListNode *nodes[N], *indexNodes[N];
Level *D_8009A9A0;
static Body *player;
Body *getTargetablePlayerBody(void){ return player; }
s32 resolveActorTarget(Actor*, SVec*, s32);
s32 resolveActorMovementGoal(Actor*, SVec*, s32);

typedef struct { int key, dist; SVec at; Body *body; } Cache;
Cache cache = {-1,77,{23,24,25},bodies};
int same(SVec x,SVec y) { return x.x==y.x && x.y==y.y && x.z==y.z; }
void compare(int path,int i,int key,int what,int alt,int omit) {
    List saved=actors;
    Cache expected={0};
    Body *body=NULL;
    SVec at={0};
    int distance=0;
    for(int pass=0;pass<4;pass++) {
        D_8007A1B8=cache.key; D_800B8208=cache.dist;
        D_800B7810=cache.at; D_8007A1BC=cache.body;
        SVec out={111,222,333};
        Body *b=NULL;
        int d=versions[pass](path,a[i],key,what,alt,&out,omit?NULL:&b);
        assert(saved.at==actors.at && saved.first==actors.first && saved.count==actors.count);
        if(!pass) {
            expected=(Cache){D_8007A1B8,D_800B8208,D_800B7810,D_8007A1BC};
            distance=d; at=out; body=b;
        } else {
            assert(d==distance && same(out,at) && b==body);
            assert(expected.key==D_8007A1B8 && expected.dist==D_800B8208);
            assert(same(expected.at,D_800B7810) && expected.body==D_8007A1BC);
        }
    }
    cache=expected;
}
void search(int path,int what,int alt,Body *want) {
    cache.key=-1;
    compare(path,0,what,what,alt,0);
    assert(want ? cache.body==want && cache.dist!=FAR_AWAY : cache.dist==FAR_AWAY);
}
void lifecycle(int path) {
    actors=(List){.size=sizeof(Actor)};
    Actor *old=prependListItem(&actors);
    *old=(Actor){.body=bodies+1,.state=ACTOR_ACTS,.health=1,.what=2};
    search(path,2,-1,old->body);
    Actor *fresh=prependListItem(&actors);
    int count;
    assert(actorTargets(2,-1,&count) && count==1);
    // A search between insertion and assignment must not strand a zero-type node.
    fresh->body=bodies+2; fresh->state=ACTOR_ACTS; fresh->health=1;
    search(path,0,-1,fresh->body);
    Spawn spawn={.what=8};
    initializeSide(fresh,&spawn);
    search(path,2,-1,fresh->body);
    fresh->stateBefore=1; search(path,2,-1,old->body);
    fresh->stateBefore=0; fresh->health=0; search(path,2,-1,old->body);
    fresh->health=1; fresh->state=ACTOR_DEAD; search(path,2,-1,old->body);
    fresh->state=ACTOR_ACTS; search(path,2,-1,fresh->body);
    search(path,1,9,NULL);
    scriptSide(fresh,9);
    assert(fresh->body->what==9);
    search(path,1,9,fresh->body);
    search(path,2,-1,old->body);
    search(path,3,-1,NULL);
    restoreSide(fresh,3);
    search(path,3,-1,fresh->body);
    search(path,2,3,fresh->body);
    search(path,9,2,old->body);
    actors.at=(ListNode*)old-1;
    removeListItem(&actors,old);
    search(path,2,-1,NULL);
    removeListItem(&actors,fresh);
    search(path,3,-1,NULL);
    setBattlePass(1);
    // Probe only boundary sizes. Distinct bodies make every tie winner observable.
    for(int n=1;n<=TARGET_LIMIT+1;n++) {
        Actor *p=prependListItem(&actors);
        *p=(Actor){.what=2,.body=bodies+n-1,.health=1,.state=ACTOR_ACTS};
        if((n>=1023 && n<=1026) || (n>=2045 && n<=2049) ||
           (n>=4095 && n<=4097) || n>=TARGET_LIMIT-1){
            assert(!packedTeams());
            search(path,2,-1,p->body);
            ListNode **targets=actorTargets(2,-1,&count);
            assert(count==n && (targets==actors.nodes)==(n>TARGET_LIMIT));
            assert(packedTeams()==(n<=TARGET_LIMIT?2:0));
            p->at=(SVec){1,1,1};
            refreshBattleTarget(p);
            search(path,2,-1,bodies+n-2);
            // The next insertion invalidates the packed positions before reuse.
            p->at=(SVec){0};
        }
    }
    // Removing the overflow actor restores indexing immediately.
    removeListItem(&actors,actors.first+1);
    search(path,2,-1,bodies+TARGET_LIMIT-1);
    assert(actorTargets(2,-1,&count)!=actors.nodes && count==TARGET_LIMIT);
    assert(packedTeams()==2);
    setBattlePass(0);
    search(path,2,-1,bodies+TARGET_LIMIT-1);
    while(actors.first)removeListItem(&actors,actors.first+1);
}
void linkList(int n) {
    invalidateActorTargets();
    actors=(List){.count=n,.size=sizeof(Actor),.nodes=indexNodes,.capacity=N};
    while(n) {
        nodes[--n]->next=actors.first;
        actors.first=nodes[n];
        indexNodes[actors.count-1-n]=actors.first;
    }
    actors.at=actors.count?nodes[actors.count/2]:NULL;
}
void scriptTargets(void) {
    Body avatar={.x=5};
    SVec out={0};
    linkList(3);
    player=&avatar;
    a[1]->at.x=5; a[1]->what=9;
    a[2]->at.x=-5;
    D_8007A1B8=-1;
    // A tie goes to the actor. A closer player overrides the cached actor
    // for aiming without replacing the cache used by the next request.
    assert(resolveActorTarget(a[0],&out,1<<16) && a[0]->target==bodies+1);
    avatar.x=4;
    assert(resolveActorTarget(a[0],&out,1<<16) && a[0]->target==player && out.x==4);
    assert(D_8007A1BC==bodies+1 && D_800B7810.x==5);
    assert(resolveActorMovementGoal(a[0],&out,4<<16) && out.x==-5 && a[0]->target==player);
    assert(resolveActorTarget(a[0],&out,2<<16) && a[0]->target==bodies+2);
    assert(!resolveActorTarget(a[0],&out,3<<16) && a[0]->target==bodies+2);
    player=NULL;
    assert(!resolveActorTarget(a[0],&out,0) && !a[0]->target);
    a[1]->what=2;
}
void moveActors(int n) {
    for(int i=0;i<n;i++) {
        a[i]->at.x+=i%17-8;
        a[i]->at.z+=i%11-5;
    }
}
double run(Lookup *fn,int path,int teams) {
    int n=actors.count, ticks=4000000/(n*n)+1;
    SVec startAt[N];
    for(int i=0;i<n;i++) startAt[i]=a[i]->at;
    clock_t start=clock();
    for(int r=0;r<ticks;r++) {
        invalidateActorTargets();
        moveActors(n);
        for(int i=0;i<n;i++) {
            SVec pos;
            Body *b;
            int w=teams?3-a[i]->what:1+i%3;
            D_8007A1B8=-1;
            fn(path,a[i],w,w,w==1?9:-1,&pos,&b);
        }
    }
    double ms=1000.*(clock()-start)/CLOCKS_PER_SEC;
    for(int i=0;i<n;i++) a[i]->at=startAt[i];
    return ms/ticks;
}
int order(const void *x,const void *y) {
    double d=*(const double*)x-*(const double*)y;
    return (d>0)-(d<0);
}
void measure(int path,const char *layout,int teams) {
#ifndef SANITIZED
    double times[2][5];
    for(int i=0;i<5;i++) for(int j=0;j<2;j++) {
        int v=(i+j)%2;
        times[v][i]=run(versions[2+v],path,teams);
    }
    for(int v=0;v<2;v++) qsort(times[v],5,sizeof(double),order);
    printf("%d %s %s median ms/tick 4ea3490 %.3f current %.3f (%.2fx)\n",
           actors.count,layout,path?"find":"target",times[0][2],times[1][2],times[0][2]/times[1][2]);
#endif
}
int main(void) {
    for(int i=0;i<N;i++) {
        nodes[i]=calloc(1,sizeof(ListNode)+sizeof(Actor));
        assert(nodes[i]);
        a[i]=(Actor*)(nodes[i]+1);
        *a[i]=(Actor){.state=ACTOR_ACTS,.health=100,.what=2,.body=bodies+i};
    }
    scriptTargets();
    for(int path=0;path<2;path++) {
        a[0]->at=(SVec){0};
        lifecycle(path);
        linkList(0); cache.key=-1;
        compare(path,0,2,2,-1,path);
        compare(path,0,2,2,-1,path);
        linkList(3); cache.key=-1;
        a[0]->at.x=0; a[1]->at.x=5; a[2]->at.x=-5;
        compare(path,0,2,2,-1,0);
        assert(cache.body==bodies+1);
        a[1]->at.x=100;
        compare(path,0,2,2,-1,0);
        compare(path,0,1,1,9,0);
        compare(path,0,2,2,-1,path);
        a[0]->at.x=-32768; a[1]->at.x=32767;
        cache.key=-1; compare(path,0,2,2,-1,0);
        assert(cache.dist<0);
    }
    compare(1,0,7,2,-1,0);
    srand(27);
    linkList(N);
    for(int i=0;i<N;i++) {
        a[i]->what=(int[]){1,2,2,3,9,255}[rand()%6];
        a[i]->at=(SVec){rand()%8192,rand()%1024,rand()%8192};
        a[i]->health=i%19?100:-1;
        a[i]->stateBefore=i%37==0;
        if(i%29==0) a[i]->state=0;
    }
    for(int layout=0;layout<2;layout++) {
        if(layout) {
            for(int i=N-1;i>0;i--) {
                int j=rand()%(i+1);
                ListNode *tmp=nodes[i]; nodes[i]=nodes[j]; nodes[j]=tmp;
            }
            linkList(N);
        }
        for(int path=0;path<2;path++) {
            for(int i=0;i<N;i++) {
                int w=1+i%3;
                compare(path,i,w,w,w==1?9:-1,0);
                compare(path,i,w,w,w==1?9:-1,path);
            }
            measure(path,layout?"shuffled":"ordered",0);
        }
    }
    setBattlePass(1);
    for(int k=0;k<3;k++) {
        int n=(int[]){271,512,N}[k];
        for(int i=0;i<n;i++) {
            a[i]=(Actor*)(nodes[i]+1);
            a[i]->what=1+rand()%2;
            a[i]->state=ACTOR_ACTS; a[i]->stateBefore=0; a[i]->health=100;
        }
        linkList(n);
        for(int path=0;path<2;path++) {
            for(int tick=0;tick<3;tick++) {
                moveActors(n);
                invalidateActorTargets();
                for(int i=0;i<n;i++) {
                    int w=3-a[i]->what;
                    cache.key=-1;
                    compare(path,i,w,w,w==1?9:-1,i%2);
                }
            }
            measure(path,"opposing",1);
        }
    }
    // Both lookups share the same ordered index. Start with all positions
    // tied, then move, lose eligibility and change sides during the pass.
    // Small sizes cover every possible final vector length.
    for(int n=64;n<=N;n+=n<72?1:119){
        linkList(n);
        for(int i=0;i<n;i++){
            a[i]=(Actor*)(nodes[i]+1); *a[i]=(Actor){0};
            a[i]->what=i%2?2:i%4?9:1;
            a[i]->health=1;a[i]->state=ACTOR_ACTS;a[i]->body=bodies+i;
        }
        for(int tick=0;tick<8;tick++){
            invalidateActorTargets();
            for(int i=0;i<n;i++){
                Actor *p=a[i];
                if(tick && i%17==0)continue;
                if(tick==2 && i==23)setActorWhat(a[4],2);
                if(tick==3 && i==41)a[3]->health=0;
                if(tick==4 && i==13)a[2]->stateBefore=1;
                if(tick==5 && i==7)a[5]->state=ACTOR_HALTED;
                if(tick)p->at=(SVec){rand(),rand(),rand()};
                cache.key=-1;
                compare(i%2,i,1,1,9,0);
                compare(i%2,i,2,2,-1,0);
                compare(i%2,i,7,2,9,i%2);
                p->at=(SVec){rand(),rand(),rand()};
                refreshBattleTarget(p);
            }
        }
    }
    // A live move brings the newest partial block level with the old
    // winner. Reusing the hint must neither win a tie nor hide a death.
    linkList(67);
    for(int i=0;i<67;i++){
        a[i]=(Actor*)(nodes[i]+1);
        *a[i]=(Actor){.what=i?2:1,.health=1,.state=ACTOR_ACTS,.body=bodies+i,
                      .at={i?100:0,0,0}};
    }
    a[66]->at.x=-5;
    search(0,2,-1,bodies+66);
    a[1]->at.x=5;
    refreshBattleTarget(a[1]);
    search(1,2,-1,bodies+1);
    a[1]->health=0;
    search(0,2,-1,bodies+66);
    // With a zero-distance hint, a different full block still wins:
    // all three axes together just exceed INT_MAX.
    a[0]->at.x=-5;
    a[34]->at=(SVec){26750,26755,26755};
    refreshBattleTarget(a[34]);
    assert(packedTeams()==2);
    search(1,2,-1,bodies+34);
    assert(cache.dist<0);
    // One full side, including the signed-short dot product overflow case.
    linkList(N);
    for(int i=0;i<N;i++){
        a[i]->what=2;a[i]->state=ACTOR_ACTS;a[i]->health=1;a[i]->stateBefore=0;
        a[i]->at=(SVec){-32768,-32768,32767};
    }
    search(0,2,-1,bodies+1);
    assert(packedTeams()==2);
    a[1]->at=(SVec){32767,32767,-32768};
    refreshBattleTarget(a[1]);
    search(1,2,-1,bodies+1);
    for(int i=1;i<N;i++)a[i]->health=0;
    search(0,2,-1,NULL);
    assert(cache.body==bodies+1);
    invalidateActorTargets();
    assert(!packedTeams());
    setBattlePass(0);
    search(1,2,-1,NULL);
    assert(!packedTeams());
    for(int i=0;i<N;i++) free(nodes[i]);
    puts("target differential passed");
}
"""


def main():
    TEMP.mkdir(parents=True, exist_ok=True)
    runtime = (ROOT / "native/runtime.h").read_text()
    lists = runtime[runtime.index("void *prependListItem("):runtime.index("Skeleton *createBodySkeleton(")]
    actor = (ROOT / "native/clones/actor_scripts.c").read_text()
    spawn = (ROOT / "native/clones/actor_lifecycle.c").read_text()
    def section(text, first, end):
        start = text.index(first)
        return text[start:text.index(end, start)]

    sides = section(spawn, "ENEMY = ", "PICKUP_END")
    init = section(spawn, "setActorWhat(actor, spawn->what", "actor->state = ACTOR_ACTS;")
    script = section(actor, "other->body->what = args[1];", "\n        }")
    changes = f"""
void initializeSide(Actor *actor, Spawn *spawn) {{ enum {{ {sides} }}; {init} }}
void scriptSide(Actor *other, int side) {{ int args[]={{0,side}}; {script} }}
// Exercise the same side transition directly; the save reader is outside gameplay.
void restoreSide(Actor *actor, int side) {{
    setActorWhat(actor, side);
    actor->body->what=actor->what;
}}
"""
    with tempfile.TemporaryDirectory(dir=TEMP) as folder:
        work = Path(folder)
        (work / "lists.c").write_text(HEAD + RUNTIME + lists + """
void setBattlePass(int on){battleTargetPass=on;}
unsigned packedTeams(void){return packedSides;}
""")
        for name in (*BASES, "after"):
            (work / f"{name}.c").write_text(lookup(name))
        (work / "test.c").write_text(HEAD + changes + TEST)
        for flags in (["-O1", "-DSANITIZED", "-no-pie", "-fsanitize=address,undefined",
                       "-fno-sanitize-recover=all"], ["-O2"], ["-O2", "-U__SSE2__", "-DSANITIZED"]):
            subprocess.run(["clang", "-std=gnu11", *flags, "-fwrapv", "-fno-strict-aliasing",
                            "-ffunction-sections", "-Wl,--gc-sections",
                            "-I", ROOT / "native/include", "-I", ROOT / "native",
                            *sorted(work.glob("*.c")), "-o", "check"], cwd=work, check=True)
            subprocess.run(["./check"], cwd=work, check=True)


if __name__ == "__main__":
    main()
