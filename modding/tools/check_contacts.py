"""Check against 06f27d0 with wide geometry and time against 2889258."""
import os
import re
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = "native/src/body.c"
TEMP = Path(os.environ.get("TMPDIR", "/tmp/opencode/show/phantom/performance/contacts-new"))


def candidate():
    text = (ROOT / "native/clones/body_physics.c").read_text()
    # Keep the same traceable sphere service as both historical walks.
    definition = "s32 getBoneBoundingSphere("
    assert text.count(definition) == 1
    text = text.replace(definition, "s32 unusedRealSphere(")
    if "--sanitize" in sys.argv:
        assert text.count("event->by = by;") == text.count("grid->groups = calloc(") == 1
        text = text.replace("event->by = by;", """
            trace = trace*31337 + by->unk80*8192 + who->unk80;
            trace = trace*53 + what*8 + part*2 + byPart;
            event->by = by;""")
        text = text.replace("grid->groups = calloc(", "grid->groups = failAllocation ? NULL : calloc(")
    return text + "\n#define candidate processBodyContacts\n#define candidatecheckBodyPairContact checkBodyPairContact\n"


def contacts(source, name):
    start = source.index("s32 getBoneBoundingSphere(Body* b, s32 bone, SVec* at);")
    end = source.index("\n}\n#endif", source.index("s32 processBodyContacts(void) {", start))
    pair = source.index("s32 checkBodyPairContact(Body* a, Body* b) {")
    text = source[start:end+2] + "\n" + source[pair:source.index("\n}\n#endif", pair)+2]
    if name == "baseline":
        # Retain the old, unfiltered list walk as an independent oracle.
        # Widen its products and temporary points, including long sweeps.
        text = re.sub(r"(\([^()\n]+\)|reach|near) \* \1", r"1LL * \1 * \1", text)
        text = "\n".join(line.replace(" * ", " * 1LL * ") if line.startswith("#define APART_")
                         else line for line in text.splitlines())
        text = text.replace("s32 near = 1LL", "long long near = 1LL")
        text = text.replace("s32 apart;", "long long apart;")
        text = text.replace("SVec to, nearest;", "struct {int x,y;} to, nearest;")
        text = text.replace("step.x = a->x", "int dx = a->x").replace("step.y = a->y", "int dy = a->y")
        text = text.replace("ABS(step.x) + ABS(step.y)", "ABS(dx) + ABS(dy)")
        text = text.replace("Length(step.x, step.y", "Length(dx, dy")
        text = text.replace("((A)->radius + (B)->radius) *", "1LL * ((A)->radius + (B)->radius) *")
    if "--sanitize" in sys.argv:
        text = text.replace("D_800B77C4.by = by;", """
            trace = trace*31337 + by->unk80*8192 + who->unk80;
            trace = trace*53 + what*8 + part*2 + byPart;
            D_800B77C4.by = by;""")
        text = text.replace("blocks = calloc(", "blocks = failAllocation ? NULL : calloc(")
    for symbol in ("tell(", "touch(", "model_radius(", "checkBodyPairContact",
                   "ContactBlock", "ContactScan", "contactCenter", "indexContacts", "contactMask", "nextContact"):
        text = text.replace(symbol, name + symbol)
    return text.replace("processBodyContacts", name) + "\n#undef APART_2\n#undef APART_3\n#undef OVERLAP_XY\n"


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
/* No Performance Test units in the original-game differential. */
int drillCrossfire(Body *bolt, Body *victim, int ordinary) { return ordinary; }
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
enum { SPARSE, WOUNDED, SHOTS, CROWD, MIXED, EDGE, MUTATE, RELINK, BOUNDARY, BATTLE, MODES,
       WRAP, SWEEP, FORMATION };
const char *names[] = {"sparse","wounded","projectiles","crowded","mixed","extremes",
                       "callbacks","relink","cell boundaries","battle",[FORMATION]="formation"};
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
        bodies.at = &e[5].node;
        Body *last = &e[n-1].b;
        memset(last,0,sizeof(*last));
        last->what = 3;
        last->radius = 128;
        last->unk80 = n-1;
        last->process = &proc;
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
    memset(&bodies,0,sizeof bodies);
    bodies.first = n ? &e->node : NULL;
    bodies.count = n;
    memset(&D_800B77C4,0,sizeof D_800B77C4);
    events = trace = 0;
    memset(e,0,(n+1)*sizeof(*e));
    for (int i=0; i<n; i++) {
        int w = 1 + rand()%2;
        if (mode == WOUNDED && i%3) w = 0;
        if (mode == SHOTS && i%7 == 0) w = BODY_SHOT;
        if (mode == MIXED || mode == EDGE) w = (int[]){34,32,1,2,3,0,16,35}[i%8];
        int width = mode == CROWD ? 500 : mode == MIXED ? 800 : mode == MUTATE ? 4000 : 20000;
        if (mode == FORMATION) width = 10000;
        int x = rand()%width-width/2, y = rand()%width-width/2, radius = 64;
        if (mode == EDGE) { x=rand(); y=rand(); radius=seed%2 ? rand() : 64; }
        if (mode == BOUNDARY) {
            x = (rand()%65-32)*512 + (rand()%3-1)*255;
            y = (rand()%3-1)*256;
            radius = (int[]){-128,128,129,0,127}[i%5];
        }
        if (mode == RELINK && i<2) { x=y=0; w=i+1; }
        e[i].node.next = i+1<n ? &e[i+1].node : NULL;
        /* Keep padding zero for byte comparisons under ASan on 64-bit hosts. */
        Body *b = &e[i].b;
        b->what=w; b->side=w>=32?2:w; b->kind=w>=32?BODY_BALL:NULL;
        b->x=x; b->y=y; b->z=mode==MIXED?rand()%200:0; b->lastX=x-150; b->lastY=y;
        b->radius=radius; b->height=145; b->scaleZ=4096; b->unk80=i; b->weapon=i+1;
        b->part=mode==MIXED && i%3==0?28:0; b->partWhat=9; b->reach=80;
        b->process=(mode==MUTATE || mode==RELINK || (mode>=MIXED && seed%2))?&proc:NULL;
        if (mode == BATTLE || mode == FORMATION) {
            b->process = &proc;
            if (mode == FORMATION ? i<n/3 : i%3 == 0) {
                b->what = BODY_SHOT;
                b->kind = BODY_BALL;
                b->radius = 12;
                b->lastX = x + (w == 1 ? -1 : 1)*(100+rand()%180);
                b->lastY = y + rand()%121-60;
                b->z = 85;
            }
        }
        if (mode == WRAP || mode == SWEEP) {
            b->what = i<2 ? i+1 : 0;
            b->side = 0;
            b->process = NULL;
            if (mode == WRAP) {
                b->x = b->y = i ? 16383 : -16385;
                b->lastX = b->x;
                b->lastY = b->y;
            } else {
                b->x = i ? 1000 : 1300;
                b->y = b->lastY = 0;
                b->lastX = 960;
                b->radius = i ? 64 : 12;
            }
            if (i == 0 && (mode == SWEEP || seed & 2)) b->kind = BODY_BALL;
        }
    }
    if ((mode == WRAP || mode == SWEEP) && seed%2) {
        Body tmp = e[0].b; e[0].b = e[1].b; e[1].b = tmp;
    }
    if (mode == SWEEP && seed & 2) {
        /* First hit lengthens the sweep enough to reach a second target
         * beyond the original index window, without a touched callback. */
        Body *target = &e[1-seed%2].b;
        target->x = 1410;
        target->radius = 128;
        e[2].b = *target;
        e[2].b.x = 1540;
        e[2].b.unk80 = 2;
    }
}
void compare(int size, int scenario, int seed) {
    setup(size,scenario,seed);
    int before = shots;
    baseline();
    if ((scenario == BATTLE || scenario == FORMATION) && size == 1536) CHECK(shots > before);
    if (scenario == WRAP) CHECK(!D_800B77C4.by);
    if (scenario == SWEEP) CHECK(D_800B77C4.by);
    if (scenario == SWEEP) CHECK(e[seed%2].b.x == (seed & 2 ? 1540 : 1000));
    memcpy(saved,e,(n+1)*sizeof(*e));
    Touch t = D_800B77C4;
    List l = bodies;
    unsigned long long h = trace;
    int count = events;
    setup(size,scenario,seed);
    candidate();
    if (h!=trace || events!=count || memcmp(saved,e,(n+1)*sizeof(*e))) {
        fprintf(stderr,"mode %d n %d seed %d trace %llu/%llu events %d/%d\n",
                scenario,size,seed,h,trace,count,events);
        for (size_t i=0;i<(n+1)*sizeof(*e);i++)
            if (((unsigned char*)saved)[i]!=((unsigned char*)e)[i]) {
                fprintf(stderr,"entry %zu byte %zu\n",i/sizeof(*e),i%sizeof(*e));
                break;
            }
    }
    CHECK(h==trace && events==count && !memcmp(saved,e,(n+1)*sizeof(*e)));
    CHECK(!memcmp(&t,&D_800B77C4,sizeof t) && !memcmp(&l,&bodies,sizeof l) && !D_800B7790);
}
void bench(int scenario) {
    int size = scenario == BATTLE || scenario == FORMATION ? 1536 : 1024;
    double times[2][7];
    for (int r=0; r<7; r++) for (int j=0; j<2; j++) {
        int k = (r+j)%2;
        int (*f)(void) = k ? candidate : previous;
        double total = 0;
        for (int i=0; i<7; i++) {
            setup(size,scenario,43+i);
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
    printf("%s %d median ms %.3f -> %.3f %.2fx\n",names[scenario],size,
           times[0][3],times[1][3],times[0][3]/times[1][3]);
}
int main(void) {
    Body shot = {.kind=BODY_BALL,.what=BODY_SHOT,.radius=12,.lastX=-32768,.x=-32600};
    Body target = {.x=32767,.radius=64,.height=100};
    CHECK(!candidatecheckBodyPairContact(&shot,&target));
    CHECK(!candidatecheckBodyPairContact(&target,&shot));
    shot.kind=NULL;
    CHECK(!candidatecheckBodyPairContact(&shot,&target));
    shot.kind=BODY_BALL;
    shot.x=32760;
    target.x=30000;
    CHECK(candidatecheckBodyPairContact(&shot,&target)==1 && shot.x==target.x);
    int sizes[] = {0,1,2,31,32,64,95,96,97,127,128,129,257,513};
    int tests = 0;
    for (int m=0;m<MODES;m++) for (int seed=0;seed<56;seed++) {
        compare(sizes[seed%14],m,seed);
        tests++;
    }
    compare(4096,SPARSE,1);
    for (int seed=0;seed<4;seed++) {
        compare(129,WRAP,seed);
        compare(129,SWEEP,seed);
        tests += 2;
    }
    for (int seed=43;seed<50;seed++) {
        compare(1536,BATTLE,seed);
        compare(1536,FORMATION,seed);
        tests += 2;
    }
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
    bench(BATTLE); bench(FORMATION); bench(SPARSE); bench(WOUNDED); bench(SHOTS); bench(CROWD); bench(MUTATE);
#endif
}
"""


def main():
    old = subprocess.check_output(["git", "show", "06f27d0:"+SOURCE], cwd=ROOT, text=True)
    previous = subprocess.check_output(["git", "show", "2889258:"+SOURCE], cwd=ROOT, text=True)
    runtime = (ROOT/"native/runtime.h").read_text()
    cursors = runtime[runtime.index("void *firstListItem"):runtime.index('#include "halos.h"')]
    code = (PRELUDE + cursors + contacts(old, "baseline")
            + contacts(previous, "previous")
            + candidate() + FIXTURES)
    TEMP.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=TEMP) as work:
        exe = Path(work)/"contacts"
        flags = (["-DSANITIZE", "-no-pie", "-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
                 if "--sanitize" in sys.argv else [])
        subprocess.run(["clang", *flags, "-O2", "-fwrapv", "-fno-inline", "-fno-strict-aliasing",
                        "-ffunction-sections", "-Wl,--gc-sections",
                        "-I"+str(ROOT/"native/include"), "-Wno-int-to-void-pointer-cast",
                        "-x", "c", "-", "-o", exe, "-lm"], cwd=work, input=code, text=True,
                       check=True, env=dict(os.environ, TMPDIR=work))
        subprocess.run([exe], cwd=work, check=True)


if __name__ == "__main__":
    main()
