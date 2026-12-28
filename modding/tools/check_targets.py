"""Compare both native nearest-target lookups with 3f746c8 and 79b8116 (host clang)."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TEMP = Path("/tmp/opencode/show/phantom/performance/targets")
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
    def source(path):
        if name != "after":
            rev = "3f746c8" if name == "before" else "79b8116"
            return subprocess.check_output(["git", "show", rev + ":" + path], cwd=ROOT, text=True)
        return (ROOT / path).read_text()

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


TEST = r"""
typedef s32 Lookup(int,Actor*,int,int,int,SVec*,Body**);
Lookup before, previous, after;
Lookup *versions[]={before,previous,after};
enum { N = 1024 };
List actors, *D_8007A144 = &actors;
Body bodies[N], *D_8007A1BC;
s32 D_8007A1B8, D_800B8208;
SVec D_800B7810;
Actor *a[N];
ListNode *nodes[N], *indexNodes[N];

typedef struct { int key, dist; SVec at; Body *body; } Cache;
Cache cache = {-1,77,{23,24,25},bodies};
int same(SVec x,SVec y) { return x.x==y.x && x.y==y.y && x.z==y.z; }
void compare(int path,int i,int key,int what,int alt,int omit) {
    List saved=actors;
    Cache expected={0};
    Body *body=NULL;
    SVec at={0};
    int distance=0;
    for(int pass=0;pass<3;pass++) {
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
void linkList(int n) {
    actors=(List){.count=n,.size=sizeof(Actor),.nodes=indexNodes,.capacity=N};
    while(n) {
        nodes[--n]->next=actors.first;
        actors.first=nodes[n];
        indexNodes[actors.count-1-n]=actors.first;
    }
    actors.at=actors.count?nodes[actors.count/2]:NULL;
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
    double times[3][5];
    for(int i=0;i<5;i++) for(int j=0;j<3;j++) {
        int v=(i+j)%3;
        times[v][i]=run(versions[v],path,teams);
    }
    for(int v=0;v<3;v++) qsort(times[v],5,sizeof(double),order);
    printf("%d %s %s median ms/tick 3f746c8 %.3f 79b8116 %.3f current %.3f (%.2fx vs previous)\n",
           actors.count,layout,path?"find":"target",times[0][2],times[1][2],times[2][2],times[1][2]/times[2][2]);
}
int main(void) {
    for(int i=0;i<N;i++) {
        nodes[i]=calloc(1,sizeof(ListNode)+sizeof(Actor));
        assert(nodes[i]);
        a[i]=(Actor*)(nodes[i]+1);
        *a[i]=(Actor){.state=ACTOR_ACTS,.health=100,.what=2,.body=bodies+i};
    }
    for(int path=0;path<2;path++) {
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
                for(int i=0;i<n;i++) {
                    int w=3-a[i]->what;
                    cache.key=-1;
                    compare(path,i,w,w,w==1?9:-1,i%2);
                }
            }
            measure(path,"opposing",1);
        }
    }
    for(int i=0;i<N;i++) free(nodes[i]);
    puts("target differential passed");
}
"""


def main():
    TEMP.mkdir(parents=True, exist_ok=True)
    runtime = (ROOT / "native/runtime.h").read_text()
    cursor = runtime[runtime.index("void *firstListItem("):runtime.index("void releaseObjectList(")]
    with tempfile.TemporaryDirectory(dir=TEMP) as folder:
        work = Path(folder)
        (work / "cursor.c").write_text(HEAD + cursor + "void releaseObjectList(List *copy) {}\n")
        for name in ("before", "previous", "after"):
            (work / f"{name}.c").write_text(lookup(name))
        (work / "test.c").write_text(HEAD + TEST)
        subprocess.run(["clang", "-std=gnu11", "-O1", "-fno-inline", "-fwrapv", "-fno-strict-aliasing",
                        "-I", ROOT / "native/include", "cursor.c", "before.c", "previous.c", "after.c", "test.c",
                        "-o", "check"], cwd=work, check=True)
        subprocess.run(["./check"], cwd=work, check=True)


if __name__ == "__main__":
    main()
