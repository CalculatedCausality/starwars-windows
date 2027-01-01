"""Compare native movement bumps with a reference revision on the host."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TEMP = Path(os.environ.get("TMPDIR", "/tmp/opencode/show/phantom/performance/bumps-extra"))
SOURCE = "native/src/body.c"


def movement(text, name):
    start = text.index("#define WALKS(")
    end = text.index("\n}\n#endif", start)
    return text[start:end+2].replace("resolveBodyMovementCollisions", name) + "\n#undef WALKS\n"


HEAD = r"""
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <time.h>
#define M2CTX
#include "game.h"
#include "task.h"
#define TPM_PORT
void *firstListItem(List *);
void *nextListItem(List *);
"""

SERVICES = r"""
#include "body_grid.h"
List bodies, *D_8007A094 = &bodies;
Touch D_800B77C4;
Process *D_800B7790, proc;
s32 D_800B7780;
/* Identical deterministic stand-ins for external geometry calls. */
s32 SquareRoot0(s32 n) { return (unsigned)n % 1000; }
s32 ratan2(s32 y, s32 x) { return (x + 31*y) & 4095; }
s32 lookupFixedSine(s32 a) { return a - 2048; }
s32 lookupFixedCosine(s32 a) { return 4096 - a; }
"""

TEST = r"""
typedef struct { ListNode node; Body b; } Entry;
typedef int (*Move)(Body *, SVec *);
enum { MIXED, WALKERS, CROWD, NONWALKERS, EDGE, STOP, DISABLED, MUTATE, NEST, NO_KIND, WRAP,
       REPLACE, REDIRECT, SHORTEN, MOVING, MODES };
typedef struct {
    Entry e[1025];
    List list;
    Touch last;
    SVec to;
    unsigned rng, calls;
    int result;
} State;
static State s, saved;
static ListNode *order[1025];
static Move run;
static int mode;
static unsigned draw(void) { return s.rng = 1664525*s.rng + 1013904223; }
static void unknown(void) {}
static void callback(void) {
    Touch t = D_800B77C4;
    assert(D_800B7790 == &proc && t.what == BODY_BUMP);
    unsigned i = ++s.calls;
    s.rng ^= t.by->unk80 + 257*t.who->unk80 + 31*t.weapon;
    s.rng ^= t.x + 53*t.y + 131*t.z;
    if (bodies.at) s.rng ^= ((Body *)(bodies.at+1))->unk80 + 1;
    t.who->flags ^= draw();
    if (i == 2 && bodies.count >= 6) {
        if (mode == REPLACE) {
            static ListNode *fresh[1025];
            memcpy(fresh, order, bodies.count * sizeof *fresh);
            bodies.nodes = fresh;
            order[bodies.count-3] = NULL;
            s.to.x = s.e[3].b.x = 900;
        }
        if (mode == REDIRECT) bodies.at = &s.e[4].node;
        if (mode == SHORTEN) {
            static ListNode *only[1];
            bodies.nodes = only;
            bodies.count = bodies.capacity = 1;
            bodies.first = only[0] = bodies.at;
            bodies.at->next = NULL;
        }
    }
    if (i != 1) return;
    if (mode == STOP) s.e[0].b.bumps = 0;
    if (mode == MUTATE && bodies.count >= 5) {
        assert(bodies.at == &s.e[2].node);
        bodies.at = s.e[1].node.next = &s.e[3].node;
        bodies.count-=2;
        bodies.first = &s.e[1].node;
        order[bodies.count-1]=bodies.first;
        s.to.x = s.e[4].b.x = 900;
        s.e[4].b.weight = 77;
        s.e[0].b.radius = 0;
        D_800B7780++;
    }
    if (mode == NEST) {
        run(&s.e[1].b, &s.to);
        assert(D_800B7790 == &proc);
        nextListItem(&bodies);
    }
}
static void setup(int n, int m, unsigned seed) {
    stopMovementIndex();
    moves.actorTouch = m>=STOP && m<=SHORTEN ? unknown : callback;
    mode = m;
    memset(&s, 0, sizeof s);
    memset(&bodies, 0, sizeof bodies);
    memset(&D_800B77C4, 0, sizeof D_800B77C4);
    proc.touched = callback;
    s.rng = seed;
    D_800B7780 = 128;
    bodies.count = n;
    bodies.nodes = order;
    bodies.capacity = 1025;
    bodies.first = n ? &s.e[0].node : NULL;
    bodies.at = &s.e[n].node;
    s.to.x = 5;
    s.to.y = -7;
    s.to.z = 1;
    for (int i=0; i<n || !i; i++) {
        Entry *e = &s.e[i];
        e->node.next = i+1<n ? &e[1].node : NULL;
        if (i<n) order[n-1-i] = &e->node;
        Body *b = &e->b;
        b->kind = BODY_BALL;
        b->what = 1;
        b->bumps = 1;
        b->weight = 10 + draw()%80;
        b->weapon = b->unk80 = i;
        b->radius = 64;
        b->height = 120;
        b->process = &proc;
        if (!i) continue;
        if (m <= NONWALKERS || m == MOVING) {
            int width = m == CROWD || m == MOVING ? 500 : 14000;
            b->x = (int)(draw()>>8)%width - width/2;
            b->y = (int)(draw()>>8)%width - width/2;
            if (m == NONWALKERS) b->what = BODY_WALKS_END;
            if (m == MIXED) {
                b->what = (int[]){1,2,3,0,9,10,32,-1}[draw()>>29];
                b->z = (draw()>>24)-128;
                if (i%17 == 0) b->kind = NULL;
                if (i%4 == 0) b->process = NULL;
            }
        } else if (i>=6 && (m==MUTATE || m==STOP || m==SHORTEN || m==REPLACE)) {
            /* Exercise callback fallback from an indexed, sparse walk. */
            b->x=20000;
        } else if (m == WRAP) {
            /* Both axes differ by 32768. These must never bump. */
            b->x = -32763;
            b->y = 32761;
            if (i%4 == 2) b->kind = NULL;
            if (i%4 == 3) b->what = BODY_WALKS_END;
            if (i%4 == 0) b->z = 122;
        } else if (m == EDGE) {
            b->x = draw()>>16;
            b->y = draw()>>16;
            b->radius = draw()>>16;
            if (i <= 5) {
                b->x = i==1 ? 133 : i==2 ? 132 : i==5 ? -32768 : 5;
                b->y = i==5 ? 32767 : -7;
                b->z = i==3 ? 121 : i==4 ? -120 : 0;
                b->radius = 64;
            }
        }
    }
    if (m == DISABLED) s.e[0].b.bumps = 0;
    if (m == NO_KIND) s.e[0].b.kind = NULL;
}
static void check(Move f, int n, int m, unsigned seed) {
    setup(n,m,seed);
    run = f;
    s.result = run(&s.e[0].b,&s.to);
    if (m == MOVING) for (int i=0; i<n; i++) {
        Body *b = &s.e[i].b;
        SVec to = {b->x+3,b->y-7,b->z};
        s.result += run(b,&to);
        b->x = to.x;
        b->y = to.y;
        refreshMover(b);
    }
    s.list = bodies;
    s.last = D_800B77C4;
    assert(!D_800B7790);
    if (m == STOP && n>=2) assert(s.calls == 2 &&
        bodies.at == (n==2 ? bodies.first : s.e[2].node.next));
    if (m == EDGE && n==6) assert(s.calls == 4);
    if (m == WRAP) assert(!s.calls);
    if (m == NEST && n>=2) assert(s.calls == 4*(n-1)+2);
    if (n>=6 && (m == REPLACE || m == SHORTEN)) assert(s.calls == 4);
    if (n>=6 && m == REDIRECT) assert(s.calls == 2*(n-3));
}
static double bench(Move f, int m, int seed, int n) {
    setup(n,m,seed);
    int rounds = n == 271 ? 64 : 5;
    clock_t begin = clock();
    for (int r=0; r<rounds; r++) {
      moves.count=0;
      for (int i=0; i<n; i++) {
        Body *b = &s.e[i].b;
        SVec to = {b->x+3,b->y-7,b->z};
        f(b,&to);
        refreshMover(b);
      }
    }
    return 1000.*(clock()-begin)/CLOCKS_PER_SEC/rounds;
}
static void crossing(void) {
    setup(1024,WALKERS,12);
    for(int i=1;i<1024;i++) s.e[i].b.x=32767;
    Body *a=&s.e[0].b, *b=&s.e[17].b, *p=&s.e[32].b;
    moves.player=p;
    SVec to={-32768,0,0};
    a->x=to.x;
    assert(!candidate(a,&to) && moves.count==1024);
    b->x=to.x+12;
    b->y=0;
    refreshMover(b);
    assert(candidate(a,&to) && s.calls==2 && a->bumpedInto==b);
    b->x=to.x+3000;
    b->radius=3500;
    refreshMover(b);
    assert(candidate(a,&to) && s.calls==4);
    b->radius=64;
    refreshMover(b);
    p->x=to.x;
    p->y=0;
    assert(candidate(a,&to) && s.calls==6 && a->bumpedInto==p);
    Entry *fresh=&s.e[1024];
    fresh->b=*p;
    fresh->node.next=bodies.first;
    bodies.first=order[bodies.count++]=&fresh->node;
    assert(candidate(a,&to) && s.calls==10 && a->bumpedInto==p);
    stopMovementIndex();
}
static void formation(Move f) {
    enum { N=4096 };
    static Entry line[N];
    static ListNode *nodes[N];
    setup(0,WALKERS,42);
    bodies.count=bodies.capacity=N;
    bodies.nodes=nodes;
    bodies.first=&line[N-1].node;
    for(int i=0;i<N;i++){
        nodes[i]=&line[i].node;
        nodes[i]->next=i?nodes[i-1]:NULL;
        line[i].b=s.e[0].b;
        line[i].b.x=(i%64-32)*160;
        line[i].b.y=(i/64-32)*160;
    }
    clock_t start=clock();
    for(int i=N-1;i>=0;i--){
        Body *b=&line[i].b;
        SVec to={b->x+31,b->y,0};
        assert(!f(b,&to));
        b->x=to.x;
        refreshMover(b);
    }
    double elapsed=1000.*(clock()-start)/CLOCKS_PER_SEC;
    if(f==candidate)assert(moves.count==N);
    /* Pick one from each page, across cell and block boundaries. */
    for(int i=31;i<N;i+=1024){
        line[i].b.x=10000;
        line[i].b.y=0;
        refreshMover(&line[i].b);
    }
    SVec to={10000,0,0};
    assert(f(&s.e[0].b,&to) && s.calls==8 && s.e[0].b.bumpedInto==&line[31].b);
    /* Removal invalidates the index. The partial second page must
     * forget slot 1055 even though its storage is still accessible. */
    moves.count=0;
    bodies.count=1025;
    bodies.first=nodes[1024];
    assert(f(&s.e[0].b,&to) && s.calls==10 && s.e[0].b.bumpedInto==&line[31].b);
    printf("4096 formation moves %s %.3f ms\n",f==candidate?"indexed":"reference",elapsed);
    stopMovementIndex();
}
int main(void) {
    crossing();
    formation(baseline);
    formation(candidate);
    int sizes[] = {0,1,2,3,6,31,257,1024};
    int tests = 0;
    for (int m=0;m<MODES;m++) for (int seed=0;seed<64;seed++) {
        check(baseline,sizes[seed%8],m,seed);
        memcpy(&saved,&s,sizeof s);
        check(candidate,sizes[seed%8],m,seed);
        assert(!memcmp(&saved,&s,sizeof s));
        tests++;
    }
    printf("%d bump fixtures matched\n",tests);
#ifndef CHECK_ONLY
    for (int size=0;size<2;size++) for (int m=0;m<=NONWALKERS;m++) {
        int n = size ? 1024 : 271;
        double times[2][9];
        for (int i=0;i<9;i++) for (int j=0;j<2;j++) {
            int k = (i+j)%2;
            double t = bench(k ? candidate : baseline,m,i,n);
            int p = i;
            while (p && times[k][p-1]>t) {
                times[k][p] = times[k][p-1];
                p--;
            }
            times[k][p] = t;
        }
        printf("%s %d moves median %.3f -> %.3f ms (%.2fx)\n",
               (char*[]){"mixed","walkers","crowd","nonwalkers"}[m], n,
               times[0][4],times[1][4],times[0][4]/times[1][4]);
    }
#endif
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", default="01b7d70")
    parser.add_argument("--sanitize", action="store_true")
    args = parser.parse_args()
    old = subprocess.check_output(["git", "show", args.base+":"+SOURCE], cwd=ROOT, text=True)
    # Keep the historical walker and its widened geometry independent of the clone.
    text = subprocess.check_output(["git", "show", "31b372f:"+SOURCE], cwd=ROOT, text=True)
    runtime = (ROOT/"native/runtime.h").read_text()
    cursors = runtime[runtime.index("void *firstListItem"):runtime.index("List *copyListCursor")]
    helpers = text[text.index("static inline s32 tell("):text.index("/* how far it reaches")]
    apart = text[text.index("#define SQUARE_WIDE"):text.index("#define OVERLAP_XY")]
    # Keep the reference traversal, correcting only its overflow.
    old = old.replace("(radius + other->radius) * (radius + other->radius)",
                      "1LL * (radius + other->radius) * (radius + other->radius)")
    code = (HEAD + SERVICES + helpers + apart + "\n" + movement(old, "baseline")
            + '#include "clones/body_physics.c"\n#define candidate resolveBodyMovementCollisions\n' + TEST)
    TEMP.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=TEMP) as directory:
        work = Path(directory)
        (work/"cursor.c").write_text(HEAD + cursors)
        (work/"bumps.c").write_text(code)
        flags = (["-no-pie", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                  "-DCHECK_ONLY"] if args.sanitize else [])
        subprocess.run(["clang", "-O2", "-fwrapv", "-fno-strict-aliasing", *flags,
                        "-ffunction-sections", "-Wl,--gc-sections", "-I", ROOT/"native",
                        "-I"+str(ROOT/"native/include"), "-Wno-int-to-void-pointer-cast",
                        "cursor.c", "bumps.c", "-o", "bumps"], cwd=work, check=True,
                       env=dict(os.environ, TMPDIR=directory))
        subprocess.run([work/"bumps"], cwd=work, check=True)


if __name__ == "__main__":
    main()
