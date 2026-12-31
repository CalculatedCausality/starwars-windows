"""Compare the host crate API with 31b372f using the real 32-bit layouts on Linux."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "native"
BASE = "31b372f1525caaf91ffc02f7d8f5d0afe463f6d0"


def reference():
    def original(name):
        return subprocess.check_output(["git", "show", f"{BASE}:native/{name}"],
                                       cwd=ROOT, text=True)

    # Apply only the old level unit's sed arguments, including its bounds fixes.
    script = original("recovered.sh").split("elif [[ $unit == level ]]; then")[1]
    edits = re.findall(r"-e '([^']+)'", script.split(' "$source" | level_effects')[0])
    source = subprocess.check_output(["sed", *(arg for edit in edits for arg in ("-e", edit))],
                                     input=original("src/level.c"), text=True)
    start = source.index('#ifndef NON_MATCHING\nINCLUDE_ASM("asm/us/nonmatchings/level", handleCratesMessage)')
    end = source.index('#ifndef NON_MATCHING\nINCLUDE_ASM("asm/us/nonmatchings/level", acquireSaveScratchBuffer)')
    return '#include "actor.h"\n#include "task.h"\n' + source[start:end]


DRIVER = r"""
#include "actor.h"
#include "task.h"
#include <stddef.h>

// Freestanding i386 avoids requiring multilib headers or a game executable.
void *memset(void *p, int byte, size_t n) {
    for (size_t i = 0; i < n; ++i) ((u8 *)p)[i] = byte;
    return p;
}
void *memcpy(void *p, const void *q, size_t n) {
    for (size_t i = 0; i < n; ++i) ((u8 *)p)[i] = ((const u8 *)q)[i];
    return p;
}
void fillMemoryBytes(void *p, int byte, int n) { memset(p, byte, n); }
typedef void FILE;
FILE *fopen(const char *, const char *);
int fclose(FILE *);
void *calloc(size_t, size_t);
void free(void *);
void table(FILE *, long, void *, size_t);
#define CHECK(x) do { if (!(x)) __builtin_trap(); } while (0)
s32 D_8007AC48, D_800B6AE8;
static Level *actorLevel;
#include "clones/actor_state.h"
int normalizeVectorAndGetLength(int x, int y, int z, SVec *v) {
    // The probes here travel along the axes or the 3:4 diagonal.
    int n = x*x + y*y + z*z;
    *v = n ? (SVec){x*4096/__builtin_sqrt(n), y*4096/__builtin_sqrt(n), 0, 0}
           : (SVec){0,0,4096,0};
    return __builtin_sqrt(n);
}
#include "crates.h"

// Both implementations run against these same addresses, including embedded
// Actor, Spawn, Body, material and shape pointers, so compare entire records.
static struct {
    NativeCrate slots[3];
    u32 guard;
    Actor actors[4];
    Spawn spawns[4];
    Body bodies[4];
    NativeCrateFace faces[16];
    SVec move;
    int result, limit, events[128], used;
} state;
static Face box = {.flags=FACE_CRATE}, platform = {.flags=FACE_MOVES}, stone;
static FaceHit ground[4];
static int block, slide, other, probe, sweep, walls[4], active;
static int (*visible)(int);
static void record(int event) {
    CHECK(state.used < 128);
    state.events[state.used++] = event;
}
static void point(SVec *p) { record(p->x); record(p->y); record(p->z); }
int doesMoveApproachNearbyBody(int h, int r, SVec *from, SVec *to, Body *who) {
    record(1); record(h); record(r); point(from); point(to);
    record(who - state.bodies); record(visible(active)); return block;
}
int findSphereSweepHitFace(SVec *a, SVec *b, int h, int r, int mask, int how, int all) {
    record(2); point(a); point(b); record(h); record(r); record(mask);
    record(how); record(all); record(visible(active)); CHECK(sweep<4); return walls[sweep++];
}
int slideAlongWall(SVec *a, SVec *b, int x, int y) {
    record(3); record(x); record(y); b->x=a->x; return slide;
}
int getLastHitCrateIndex(void) { record(4); return other; }
void findGroundFaceAtPoint(SVec *at, FaceHit *hit) {
    record(5); point(at); record(visible(active)); CHECK(probe<4); *hit=ground[probe++];
}
static void snapshot(void) {
    state.limit=D_8007AC48;
    CHECK(state.guard==0x12345678);
    int written;
    __asm__ volatile("int $0x80" : "=a"(written) : "a"(4), "b"(1), "c"(&state),
                     "d"(sizeof state) : "memory");
    CHECK(written==sizeof state);
    state.used=probe=sweep=0;
}

#define API(name) extern __typeof__(name) ref_##name
API(nativeCrateStorage); API(initializeCratePool); API(registerActorCrate);
API(unregisterActorCrate); API(collectNearbyCrateFaces); API(crateVisible);
API(tryPushCrate); API(updateCratePhysics);
#define CALL(name) (ref ? ref_##name : name)
static void run(int ref) {
    visible=CALL(crateVisible);
    for(int i=0;i<8;i++) D_8007ABA4[i]=(SVec){i*16,-i*32,128,123};
    for(int i=0;i<5;i++) D_8007ABE4[i]=(NativeCrateShape){(u32)&box,{i,i+1,i+2,i+3}};
    for(int scenario=0;scenario<24;scenario++){
        memset(&state,0,sizeof state);
        memset(ground,0,sizeof ground);
        memset(walls,0,sizeof walls);
        state.guard=0x12345678;
        D_800B6AE8=block=slide=other=0;
        CALL(nativeCrateStorage)(state.slots,3);
        CHECK(!CALL(initializeCratePool)());
        for(int i=0;i<4;i++){
            Actor *a=&state.actors[i];
            a->number=12+i; a->spawn=&state.spawns[i]; a->body=&state.bodies[i];
            a->at=(SVec){-40+i*320,32,100,13};
            if(i==2 && scenario==14) a->flags=0x8000;
            CALL(registerActorCrate)(a);
        }
        CHECK(D_8007AC48==3 && !visible(-1) && !visible(3));
        CALL(collectNearbyCrateFaces)(state.faces,NULL);
        snapshot();
        CALL(unregisterActorCrate)(&state.actors[1]);
        CALL(collectNearbyCrateFaces)(state.faces,&state.actors[0].at);
        snapshot();
        CALL(registerActorCrate)(&state.actors[1]);
        active=2;
        state.move=(SVec){-12,16,-3,89};
        ground[0]=(FaceHit){.face=(u32)&box,.crate=1};
        switch(scenario){
        case 0: active=-1; break;
        case 1: active=3; break;
        case 2: state.move=(SVec){0}; break;
        case 3: block=1; break;
        case 4: walls[0]=(int)&stone; break;
        case 5: walls[0]=(int)&stone; slide=1; break;
        case 6: walls[0]=walls[1]=(int)&stone; slide=1; break;
        case 7: ground[0].size=24; ground[0].distance=24; break;
        case 8: ground[0].size=24; ground[0].distance=-24; break;
        case 9: ground[0].crate=2; break;
        case 10: ground[0].crate=99; break;
        case 11: state.move.x=32767; break;
        case 12: ground[0].size=25; break;
        case 22: case 23: break;
        default:
            ground[0]=(FaceHit){.size=25,.distance=-25,.below=-25};
            ground[1]=(FaceHit){.distance=-80,.face=(u32)&box,.crate=1};
            ground[2]=ground[1];
            if(scenario==14) {walls[1]=(int)&stone; CALL(unregisterActorCrate)(&state.actors[1]);}
            if(scenario==15) ground[1].thing=1;
            if(scenario==16) ground[1].distance=ground[1].below=FAR_AWAY;
            if(scenario==17) ground[1].distance=-25;
            if(scenario==18) walls[1]=walls[2]=(int)&stone;
            if(scenario==19) {walls[1]=(int)&box; other=-1;}
            if(scenario==20) {walls[1]=(int)&box; other=1;}
            if(scenario==21) {ground[1].distance=9; ground[1].below=-26;}
        }
        state.result=CALL(tryPushCrate)(state.bodies,active,42,&state.move);
        snapshot();
        if(scenario==22){
            ground[0]=(FaceHit){0};
            state.result=CALL(tryPushCrate)(state.bodies,active,42,&state.move);
            snapshot();
        }
        for(int tick=0;tick<3;tick++){
            if(scenario==23){
                D_800B6AE8=!tick;
                ground[0]=ground[1]=ground[2]=(FaceHit){0};
                ground[tick?0:2]=(FaceHit){.face=(u32)&platform,.thing=11,.corner={10-tick,3,4,66}};
            }
            state.result=CALL(updateCratePhysics)();
            snapshot();
        }
        if(scenario==13) CHECK(state.slots[2].support==1 && state.slots[1].carries==2);
        if(scenario==14) CHECK(D_8007AC48==1 && state.actors[2].state==ACTOR_ACTS);
    }
}
void _start(void){
    run(1); run(0);
    __asm__ volatile("int $0x80" : : "a"(1), "b"(0));
    __builtin_unreachable();
}
"""


def check():
    with tempfile.TemporaryDirectory() as path:
        folder = Path(path)
        flags = ["clang", "-m32", "-ffreestanding", "-O2", "-fwrapv", "-fno-strict-aliasing",
                 "-fno-math-errno", "-fno-pie", "-mstackrealign", "-DTPM_PORT", "-DNON_MATCHING",
                 "-I", NATIVE, "-I", NATIVE / "include"]
        names = ("nativeCrateStorage initializeCratePool registerActorCrate unregisterActorCrate "
                 "collectNearbyCrateFaces crateVisible tryPushCrate updateCratePhysics").split()
        obj = folder / "reference.o"
        subprocess.run([*flags, "-include", "bridge.h", *(f"-D{n}=ref_{n}" for n in names),
                        "-x", "c", "-", "-c", "-o", obj], input=reference(), text=True, check=True)
        exe = folder / "crates"
        subprocess.run([*flags, "-nostdlib", "-no-pie", obj, "-x", "c", "-", "-o", exe],
                       input=DRIVER, text=True, check=True)
        trace = subprocess.check_output([exe])
        half = len(trace) // 2
        assert half and trace[:half] == trace[half:], "Crate state or collision trace differs"
        print(f"24 crate scenarios matched {BASE[:7]} ({half} bytes per implementation)")


if __name__ == "__main__":
    check()
