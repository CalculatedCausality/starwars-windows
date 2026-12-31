// Both implementations run at the same addresses. Compare the complete
// objects (including pad words), links, callbacks and final random state.
#include "shot.h"
#include "task.h"
#include "gameplay.h"
#include "ids.h"
#include <stddef.h>

static void finish(int code) {
    __asm__ volatile("int $0x80" : : "a"(1), "b"(code));
    __builtin_unreachable();
}
#define CHECK(x) do { if (!(x)) finish(__LINE__); } while (0)
void *memset(void *p, int c, size_t n) {
    for (size_t i = 0; i < n; ++i) ((u8 *)p)[i] = c;
    return p;
}
void *memcpy(void *p, const void *q, size_t n) {
    for (size_t i = 0; i < n; ++i) ((u8 *)p)[i] = ((const u8 *)q)[i];
    return p;
}
static void same(const void *a, const void *b, size_t n) {
    for (size_t i = 0; i < n; ++i) CHECK(((const u8 *)a)[i] == ((const u8 *)b)[i]);
}

Shot *ref_allocateShot(int);
void ref_destroyShot(Shot *);
int ref_bounceShotOffSurface(SVec *, Shot *, SVec *);
int ref_updateShotFlight(void), ref_dispatchShotFrameEvents(void), ref_handleShotTouch(void);
int ref_lookupHitDamageAndFlags(int, int, int *, int *, int *, int *);
typedef int (*ShotAction)(Shot *, int);
ShotKind shotKinds[41];
Shot *activeShots;
Process bolts, *D_800B7790 = &bolts;
List bodies, *D_8007A094 = &bodies;
Touch D_800B77C4;
SVec nativeNormal, nativeContact, D_800B6B7C, D_800B6B84, D_800B6B8C;
int shotTick, D_800B6B74, D_800B88A0[44];
CombatStats combatStats;
#include "clones/hit_damage.h"
HitProfile D_8007AC4C[HIT_KIND_COUNT];

static struct Snapshot {
    Shot pool[5], *head;
    Body targets[5];
    SVec destination, normal;
    int allocated, hitsPlayer, started, used, events[128];
    u32 seed;
} state, expected;
static int ref, scenario, walls;
static void event(int code) {
    CHECK(state.used < 128);
    state.events[state.used++] = code;
}
int rand(void) {
    state.seed = state.seed * 214013u + 2531011u;
    return (state.seed >> 16) & 32767;
}
static void referenceTouch(void) { CHECK(ref_handleShotTouch() == 1); }
void *nativeFunction(u32 id) {
    CHECK(id == ID_handleShotTouch);
    return referenceTouch;
}
void *allocateZeroedGameMemory(int bytes) {
    event(bytes);
    if (state.allocated == 5) return NULL;
    return &state.pool[state.allocated++];
}
void removeListItem(List *list, void *body) {
    CHECK(list == &bodies);
    event(1000 + ((Body *)body - state.targets));
}
void freeGameMemory(void *p) {
    event(2000 + ((Shot *)p - state.pool));
    memset(p, 0xdd, sizeof(Shot)); // Any subsequent body access must fail.
}
int SquareRoot0(int value) { return __builtin_sqrt((u32)value); }
int normalizeVectorAndGetLength(int x, int y, int z, SVec *out) {
    double length = __builtin_sqrt((double)x*x + (double)y*y + (double)z*z);
    *out = length ? (SVec){x*4096/length,y*4096/length,z*4096/length,0} : (SVec){0,0,4096,0};
    return length;
}
void buildDirectionMatrixRows(SVec *d, Matrix *m) {
    m->m[1][0] = d->x; m->m[1][1] = d->y; m->m[1][2] = d->z;
}
Body *getTargetablePlayerBody(void) { return state.targets + 4; }
void setBodyTarget(Body *body, Body *target) { event(3000); body->target = target; }
void saberReturn(void *p, void *blade) {
    Shot *shot = p;
    event(shot->speed.x); event(shot->speed.y); event(shot->speed.z);
    if (blade == getTargetablePlayerBody()) shot->speed = (SVec){-2800, 2900, 42, 1};
}
void spawnImpactEffectAtCoords(int n, int x, int y, int z, int what) {
    CHECK(!n && what == 1);
    event(x); event(y); event(z);
}
int spawnFlyer(int kind, SVec *at, u32 to, u32 from, int size, int end, int a, int b,
               SVec *v, SVec *w, void *fn) {
    CHECK(kind == 5 && to == 0x1F1F1F && from == 0x9F9F9F && size == 16 && end == 4);
    CHECK(!a && b == 2048 && !v && !w && !fn);
    event(at->z);
    return -1;
}
int findSphereSweepHitFace(SVec *a, SVec *b, int up, int radius, int mask, int how, int all) {
    CHECK(!up && !radius && !mask && how == 3 && all == 1);
    event(a->x); event(b->y); event(b->z);
    if (walls-- <= 0) return 0;
    nativeNormal = (SVec){0, -4096, 0, 1};
    nativeContact = (SVec){(a->x+b->x)/2, (a->y+b->y)/2, (a->z+b->z)/2, 2};
    return 1;
}
void spawnShotLight(int color, SVec *at) { event(4000 + color); event(at->z); }
#include "clones/shot_flight.h"

static int callback(Shot *shot, int eventType) {
    event(5000 + eventType); event(shot->flags); event(shot->time);
    if (eventType == ACT_END && scenario % 7 == 0)
        (ref ? ref_allocateShot : allocateShot)(SHOT_SMALL);
    return scenario & 1;
}
int resolveShotImpact(Shot *shot, int what, Body *by) {
    event(6000 + what);
    if (what == 1) return (scenario >> 4) & 1;
    CHECK(!by);
    nativeContact.z++; // A nested effect must not change the cached hit.
    if (scenario & 8) {
        if (ref) ref_bounceShotOffSurface(&D_800B6B7C, shot, &D_800B6B8C);
        else bounceShotOffSurface(&shotSurfaceNormal, shot, &shotDestination);
    }
    return scenario % 3;
}

static void run(int original) {
    ref = original;
    memset(&state, 0, sizeof state);
    state.seed = scenario + 17;
    activeShots = NULL;
    bolts = (Process){0};
    shotHitPlayer = D_800B6B74 = -1;
    shotDestination = D_800B6B8C = shotSurfaceNormal = D_800B6B7C = (SVec){0};
    shotTick = 136 + (scenario & 1);
    walls = (scenario >> 1) & 3;
    int kinds[] = {SHOT_SPIN, SHOT_MISSILE, SHOT_MISSILE_2, SHOT_THERMAL,
                   SHOT_TANK, SHOT_FORCE, SHOT_BALL, SHOT_SMALL};
    for (int i = 0; i < 3; ++i) {
        int kind = kinds[(scenario + i) & 7];
        Shot *s = (ref ? ref_allocateShot : allocateShot)(kind);
        s->kind = kind;
        s->body = state.targets + i;
        s->body->actor = (Actor *)s;
        s->body->side = i + 1;
        s->body->target = state.targets + 4;
        s->from = (SVec){rand()-16384, rand()-16384, rand()-16384, 33};
        s->at = (SVec){s->from.x, s->from.y, s->from.z, 19};
        s->speed = (SVec){rand()*2, rand()*2, rand()*2, 88};
        if (scenario % 13 == i) s->speed = (SVec){0};
        s->time = i ? rand()*2 : scenario % 1500;
        s->age = i ? rand()*2 : 42;
        s->lives = i ? rand()*2 : 8192;
        s->flags = (u32)rand() * 0x1251B3u;
        if (kind != SHOT_FORCE) s->flags &= ~SHOT_STAYS;
        else s->own.size = (scenario % 33) * 8;
        if (!i) s->flags &= ~(SHOT_GONE | SHOT_NO_WALLS);
        shotKinds[kind] = (ShotKind){.speed = 1900, .actsAfter = 256, .act = i == 1 ? NULL : callback};
    }
    D_800B77C4 = (Touch){.who = state.targets, .by = state.targets + 3 + ((scenario >> 3) & 1)};
    int contact[] = {TOUCH_DEFENCE, BODY_FORCE, BODY_EXPLOSION, BODY_PLAYER};
    D_800B77C4.what = contact[(scenario >> 4) & 3];
    D_800B77C4.byPart = !(scenario & 128);
    D_800B77C4.by->push = (SVec){1300,-3884,123,0};
    if (scenario & 256) {
        if (ref) referenceTouch(); else handleShotTouch();
        if (ref) referenceTouch(); else handleShotTouch();
    }
    if (ref) ref_updateShotFlight(); else updateShotFlight();
    CHECK(bolts.touched == (ref ? referenceTouch : handleShotTouch));
    if (ref) ref_dispatchShotFrameEvents(); else dispatchShotFrameEvents();
    state.head = activeShots;
    state.hitsPlayer = ref ? D_800B6B74 : shotHitPlayer;
    state.destination = ref ? D_800B6B8C : shotDestination;
    state.normal = ref ? D_800B6B7C : shotSurfaceNormal;
    state.started = bolts.started;
}

static void checkHits(void) {
    for (int i = 0; i < HIT_KIND_COUNT; ++i) {
        for (int k = 0; k < 10; ++k) hitProfiles[i].damage[k] = 100*i + k;
        hitProfiles[i].force = 70 - i;
        hitProfiles[i].flags = i;
        D_8007AC4C[i] = hitProfiles[i];
    }
    for (int skill = 0; skill < 10; ++skill)
    for (int weapon = 39; weapon <= 63; ++weapon)
    for (int mode = -1; mode <= 2; ++mode)
    for (int mask = 0; mask < 16; ++mask) {
        combatStats.skill = D_800B88A0[38] = skill;
        int a[5] = {-1,-1,-1,-1}, b[5] = {-1,-1,-1,-1};
        #define OUTPUTS(v) mask&1?v:NULL,mask&2?v+1:NULL,mask&4?v+2:NULL,mask&8?v+3:NULL
        a[4] = ref_lookupHitDamageAndFlags(weapon, mode, OUTPUTS(a));
        b[4] = lookupHitDamageAndFlags(weapon, mode, OUTPUTS(b));
        #undef OUTPUTS
        same(a, b, sizeof a);
    }
    for (int skill = -1; skill <= 10; skill += 11) {
        int damage = -1;
        combatStats.skill = skill;
        CHECK(!lookupHitDamageAndFlags(41, 1, &damage, NULL, NULL, NULL));
        CHECK(damage == -1);
        CHECK(lookupHitDamageAndFlags(41, 0, &damage, NULL, NULL, NULL) && damage == 4);
    }
}
void _start(void) {
    checkHits();
    for (int kind = 0; kind < 41; ++kind) {
        state.allocated = state.used = 0;
        activeShots = NULL;
        ref_allocateShot(kind);
        allocateShot(kind);
        CHECK(state.used == 2 && state.events[0] == state.events[1]);
    }
    for (scenario = 0; scenario < 65536; ++scenario) {
        run(1);
        expected = state;
        run(0);
        same(&state, &expected, sizeof state);
    }
    finish(0);
}
