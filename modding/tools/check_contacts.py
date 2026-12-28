"""Host differential test of Windows contacts against 06f27d0. Requires clang and git history."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = "native/src/body.c"
TEMP = Path("/tmp/opencode/show/phantom/performance/contacts")


def contacts(source, name):
    start = source.index("s32 getBoneBoundingSphere(Body* b, s32 bone, SVec* at);")
    end = source.index("\n}\n#endif", source.index("s32 processBodyContacts(void) {", start))
    pair = source.index("s32 checkBodyPairContact(Body* a, Body* b) {")
    text = source[start:end+2] + "\n" + source[pair:source.index("\n}\n#endif", pair)+2]
    if "--sanitize" in sys.argv:
        text = text.replace("D_800B77C4.by = by;", """
            trace = trace*31337 + by->unk80*8192 + who->unk80;
            trace = trace*53 + what*8 + part*2 + byPart;
            D_800B77C4.by = by;""")
        text = text.replace("blocks = calloc(", "blocks = failAllocation ? NULL : calloc(")
    for symbol in ("tell(", "touch(", "model_radius(", "checkBodyPairContact"):
        text = text.replace(symbol, name + symbol)
    return text.replace("processBodyContacts", name) + "\n"


PRELUDE = r"""
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <string.h>
#define M2CTX
#include "game.h"
#include "task.h"
#define TPM_PORT
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"failure at %d: %s\n",__LINE__,#x); abort(); } } while(0)
List actors, bodies, *D_8007A094 = &bodies;
Touch D_800B77C4;
Process *D_800B7790, proc;
/* Stub only the external geometry services, identically for both loops. */
int normalizeVectorAndGetLength(int x, int y, int z, SVec *v) {
    int l = hypot(x,y);
    v->x = l ? 4096*x/l : 0;
    v->y = l ? 4096*y/l : 0;
    return l;
}
unsigned long long trace;
int failAllocation;
int getBoneBoundingSphere(Body *b, int bone, SVec *at) {
    trace = trace*31 + b->unk80;
    *at = (SVec){b->x+24,b->y,b->z};
    return 54;
}
"""

FIXTURES = r"""
enum { SPARSE, WOUNDED, SHOTS, CROWD, MIXED, EDGE, MUTATE, RELINK, BOUNDARY, MODES };
const char *names[] = {"sparse","wounded","projectiles","crowded","mixed","extremes",
                       "callbacks","relink","cell boundaries"};
typedef struct { ListNode node; Body b; } Entry;
Entry e[4097], saved[4097];
int events, parts, forces, shots, mode, n;
void callback(void) {
    Touch t = D_800B77C4;
    CHECK(D_800B7790 == &proc);
    events++;
    parts += !!(t.part || t.byPart);
    forces += t.by->what == BODY_FORCE && t.who->what == BODY_SHOT;
    shots += t.by->what == BODY_SHOT;
    trace = trace*31337 + t.by->unk80*8192 + t.who->unk80;
    trace = trace*53 + t.what*8 + t.part*2 + t.byPart;
    t.who->x += 17;
    if (events%13 == 0) t.by->what = 0;
    if (events%5 == 0) t.who->side = 2;
    if (events%17 == 0) t.who->part = 0;
    if (mode == RELINK && events == 1 && n > 10) {
        /* Remove a later node, prepend another and activate a distant body. */
        e[n-3].node.next = &e[n-1].node;
        e[n].node.next = bodies.first;
        bodies.first = &e[n].node;
        e[n-1].b = (Body){.what=3,.radius=128,.unk80=n-1,.process=&proc};
    }
    if (mode == MUTATE && events%3 == 1) {
        Body *other = &e[(events*17)%n].b;
        other->x = t.by->x;
        other->y = t.by->y;
        other->radius = 180;
        other->what = 3;
    }
}
void setup(int size, int scenario, int seed) {
    mode = scenario;
    n = size;
    srand(seed);
    proc.touched = callback;
    bodies = (List){.first=n ? &e->node : NULL,.count=n};
    D_800B77C4 = (Touch){0};
    events = trace = 0;
    memset(e,0,(n+1)*sizeof(*e));
    for (int i=0; i<n; i++) {
        int w = 1 + rand()%2;
        if (mode == WOUNDED && i%3) w = 0;
        if (mode == SHOTS && i%7 == 0) w = BODY_SHOT;
        if (mode == MIXED || mode == EDGE) w = (int[]){34,32,1,2,3,0,16,35}[i%8];
        int width = mode == CROWD ? 500 : mode == MIXED ? 800 : mode == MUTATE ? 4000 : 20000;
        int x = rand()%width-width/2, y = rand()%width-width/2, radius = 64;
        if (mode == EDGE) { x=rand(); y=rand(); radius=seed%2 ? rand() : 64; }
        if (mode == BOUNDARY) {
            x = (rand()%65-32)*512 + (rand()%3-1)*255;
            y = (rand()%3-1)*256;
            radius = (int[]){-128,128,129,0,127}[i%5];
        }
        if (mode == RELINK && i<2) { x=y=0; w=i+1; }
        e[i].node.next = i+1<n ? &e[i+1].node : NULL;
        e[i].b = (Body){.what=w,.side=w>=32?2:w,.kind=w>=32?BODY_BALL:NULL,
            .x=x,.y=y,.z=mode==MIXED?rand()%200:0,.lastX=x-150,.lastY=y,
            .radius=radius,.height=145,.scaleZ=4096,.unk80=i,.weapon=i+1,
            .part=mode==MIXED && i%3==0?28:0,.partWhat=9,.reach=80,
            .process=(mode==MUTATE || mode==RELINK || (mode>=MIXED && seed%2))?&proc:NULL};
    }
}
void compare(int size, int scenario, int seed) {
    setup(size,scenario,seed);
    baseline();
    memcpy(saved,e,(n+1)*sizeof(*e));
    Touch t = D_800B77C4;
    List l = bodies;
    unsigned long long h = trace;
    int count = events;
    setup(size,scenario,seed);
    candidate();
    CHECK(h==trace && events==count && !memcmp(saved,e,(n+1)*sizeof(*e)));
    CHECK(!memcmp(&t,&D_800B77C4,sizeof t) && !memcmp(&l,&bodies,sizeof l) && !D_800B7790);
}
void bench(int scenario) {
    double times[2][7];
    for (int r=0; r<7; r++) for (int j=0; j<2; j++) {
        int k = (r+j)%2;
        int (*f)(void) = k ? candidate : baseline;
        double total = 0;
        for (int i=0; i<7; i++) {
            setup(1024,scenario,43+i);
            clock_t start = clock();
            f();
            total += (double)(clock()-start);
        }
        times[k][r] = 1000.*total/CLOCKS_PER_SEC/7;
    }
    for (int k=0;k<2;k++) for (int i=0;i<7;i++) for (int j=0;j<i;j++)
        if (times[k][j]>times[k][i]) {
            double t=times[k][j]; times[k][j]=times[k][i]; times[k][i]=t;
        }
    printf("%s 1024 median ms %.3f -> %.3f %.2fx\n",names[scenario],
           times[0][3],times[1][3],times[0][3]/times[1][3]);
}
int main(void) {
    int sizes[] = {0,1,2,31,32,64,95,96,97,127,128,129,257,513};
    int tests = 0;
    for (int m=0;m<MODES;m++) for (int seed=0;seed<56;seed++) {
        compare(sizes[seed%14],m,seed);
        tests++;
    }
    compare(4096,SPARSE,1);
    CHECK(parts && forces && shots);
#ifdef SANITIZE
    failAllocation = 1;
    for (int m=0;m<MODES;m++) {
        compare(257,m,43);
        tests++;
    }
#endif
    printf("%d matched; both runs: parts=%d force-shot=%d shots=%d\n",tests+1,parts,forces,shots);
#ifndef SANITIZE
    bench(SPARSE); bench(WOUNDED); bench(SHOTS); bench(CROWD); bench(MUTATE);
#endif
}
"""


def main():
    old = subprocess.check_output(["git", "show", "06f27d0:"+SOURCE], cwd=ROOT, text=True)
    runtime = (ROOT/"native/runtime.h").read_text()
    cursors = runtime[runtime.index("void *firstListItem"):runtime.index('#include "halos.h"')]
    code = (PRELUDE + cursors + contacts(old, "baseline")
            + contacts((ROOT/SOURCE).read_text(), "candidate") + FIXTURES)
    TEMP.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=TEMP) as work:
        exe = Path(work)/"contacts"
        flags = (["-DSANITIZE", "-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
                 if "--sanitize" in sys.argv else [])
        subprocess.run(["clang", *flags, "-O2", "-fwrapv", "-fno-inline", "-fno-strict-aliasing",
                        "-I"+str(ROOT/"native/include"), "-Wno-int-to-void-pointer-cast",
                        "-x", "c", "-", "-o", exe, "-lm"], cwd=work, input=code, text=True,
                       check=True, env=dict(os.environ, TMPDIR=work))
        subprocess.run([exe], cwd=work, check=True)


if __name__ == "__main__":
    main()
