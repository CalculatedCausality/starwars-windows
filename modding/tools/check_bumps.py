"""Compare native movement bumps with 01b7d70 on the host (clang, git history)."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TEMP = Path("/tmp/opencode/show/phantom/performance/bumps")
SOURCE = "native/src/body.c"


def movement(text, name):
    start = text.index("#define WALKS(")
    end = text.index("\n}\n#endif", start)
    return text[start:end+2].replace("resolveBodyMovementCollisions", name) + "\n#undef WALKS\n"


HEAD = r"""
#include <stdio.h>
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
enum { MIXED, WALKERS, CROWD, EDGE, STOP, DISABLED, MUTATE, NEST, NO_KIND, MODES };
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
static void callback(void) {
    Touch t = D_800B77C4;
    assert(D_800B7790 == &proc && t.what == BODY_BUMP);
    unsigned i = ++s.calls;
    s.rng ^= t.by->unk80 + 257*t.who->unk80 + 31*t.weapon;
    s.rng ^= t.x + 53*t.y + 131*t.z;
    if (bodies.at) s.rng ^= ((Body *)(bodies.at+1))->unk80 + 1;
    t.who->flags ^= draw();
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
        if (m <= CROWD) {
            int width = m == CROWD ? 500 : 14000;
            b->x = (int)(draw()>>8)%width - width/2;
            b->y = (int)(draw()>>8)%width - width/2;
            if (m == MIXED) {
                b->what = (int[]){1,2,3,0,9,10,32,-1}[draw()>>29];
                b->z = (draw()>>24)-128;
                if (i%17 == 0) b->kind = NULL;
                if (i%4 == 0) b->process = NULL;
            }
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
    s.list = bodies;
    s.last = D_800B77C4;
    assert(!D_800B7790);
    if (m == STOP && n>=2) assert(s.calls == 2 &&
        bodies.at == (n==2 ? bodies.first : s.e[2].node.next));
    if (m == EDGE && n==6) assert(s.calls == 6);
    if (m == NEST && n>=2) assert(s.calls == 4*(n-1)+2);
}
static double bench(Move f, int m, int seed) {
    setup(1024,m,seed);
    clock_t begin = clock();
    for (int r=0; r<5; r++) for (int i=0; i<1024; i++) {
        Body *b = &s.e[i].b;
        SVec to = {b->x+3,b->y-7,b->z};
        f(b,&to);
    }
    return 1000.*(clock()-begin)/CLOCKS_PER_SEC/5;
}
int main(void) {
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
    for (int m=0;m<=CROWD;m++) {
        double times[2][9];
        for (int i=0;i<9;i++) for (int j=0;j<2;j++) {
            int k = (i+j)%2;
            double t = bench(k ? candidate : baseline,m,i);
            int p = i;
            while (p && times[k][p-1]>t) {
                times[k][p] = times[k][p-1];
                p--;
            }
            times[k][p] = t;
        }
        printf("%s 1024 moves median %.3f -> %.3f ms (%.2fx)\n",
               (char*[]){"mixed","walkers","crowd"}[m],
               times[0][4],times[1][4],times[0][4]/times[1][4]);
    }
}
"""


def main():
    old = subprocess.check_output(["git", "show", "01b7d70:"+SOURCE], cwd=ROOT, text=True)
    text = (ROOT/SOURCE).read_text()
    runtime = (ROOT/"native/runtime.h").read_text()
    cursors = runtime[runtime.index("void *firstListItem"):runtime.index("List *copyListCursor")]
    helpers = text[text.index("static inline s32 tell("):text.index("/* how far it reaches")]
    apart = next(line for line in text.splitlines() if line.startswith("#define APART_2"))
    code = (HEAD + SERVICES + helpers + apart + "\n" + movement(old, "baseline")
            + movement(text, "candidate") + TEST)
    TEMP.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=TEMP) as directory:
        work = Path(directory)
        (work/"cursor.c").write_text(HEAD + cursors)
        (work/"bumps.c").write_text(code)
        subprocess.run(["clang", "-O2", "-fwrapv", "-fno-strict-aliasing",
                        "-I"+str(ROOT/"native/include"), "-Wno-int-to-void-pointer-cast",
                        "cursor.c", "bumps.c", "-o", "bumps"], cwd=work, check=True,
                       env=dict(os.environ, TMPDIR=directory))
        subprocess.run([work/"bumps"], cwd=work, check=True)


if __name__ == "__main__":
    main()
