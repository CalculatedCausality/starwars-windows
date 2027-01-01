/* Standalone C11 simulation checks. Link with -lm; no game assets needed. */
#include <stdio.h>
#include <stdlib.h>
#include "../../native/defence/sim.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "check_defence:%d: %s\n", __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while (0)

static int cell(int x, int y) { return tdCell(x - 6, y - 4); }

static void routes(const TdMatch *m) {
    for (int d = 0; d < 2; ++d) {
        int at = tdDoor(m, d);
        CHECK(tdFloor(m, at));
        for (int hops = 0; at != tdCore(m); ++hops) {
            int next = m->next[at];
            CHECK(hops < TD_CELLS && tdFloor(m, next));
            CHECK(abs(at % TD_W - next % TD_W) + abs(at / TD_W - next / TD_W) == 1);
            CHECK(!m->post[next].type && m->distance[next] == m->distance[at] - 1);
            at = next;
        }
    }
}

/* Compare the same object's bytes before and after a preview or rejection. */
static void unchanged(TdMatch *m, int at, int type, int commit, int result) {
    unsigned char before[sizeof *m];
    memcpy(before, m, sizeof before);
    CHECK(tdPlace(m, at, type, commit) == result);
    CHECK(memcmp(before, m, sizeof before) == 0);
}

static void building(void) {
    TdMatch m;
    for (int d = 0; d < 2; ++d) {
        tdReset(&m, TD_HANGAR);
        int door = tdDoor(&m, d), inward = d ? -1 : 1;
        int length = m.distance[door];
        unchanged(&m, door, TD_WALL, 1, TD_RESERVED);
        unchanged(&m, tdCore(&m), TD_WALL, 1, TD_RESERVED);
        CHECK(tdPlace(&m, door - TD_W, TD_WALL, 1) == TD_OK);
        CHECK(tdPlace(&m, door + inward, TD_WALL, 1) == TD_OK);
        routes(&m);
        CHECK(m.next[door] == door - inward && m.distance[door] > length);
        for (int commit = 0; commit <= 1; ++commit)
            unchanged(&m, door - inward, TD_KNIGHT, commit, TD_BLOCKED);
        CHECK(tdPlace(&m, door + inward, TD_EMPTY, 1) == TD_OK);
        CHECK(m.distance[door] == length);
        CHECK(tdPlace(&m, door - inward, TD_KNIGHT, 1) == TD_OK);
        routes(&m);
    }
    tdReset(&m, TD_HANGAR);
    int at = cell(0, 0);
    unchanged(&m, -1, TD_WALL, 1, TD_RESERVED);
    unchanged(&m, TD_CELLS, TD_WALL, 1, TD_RESERVED);
    unchanged(&m, at, -1, 1, TD_RESERVED);
    unchanged(&m, at, TD_TYPES, 1, TD_RESERVED);
    for (int type = TD_KNIGHT; type <= TD_CAPTAIN; ++type) {
        m.credits = 500;
        int price = tdKit[type].price;
        unchanged(&m, at, type, 0, TD_OK);
        CHECK(tdPlace(&m, at, type, 1) == TD_OK);
        unchanged(&m, at + 1, type, 1, TD_RECRUITED);
        unchanged(&m, at, TD_WALL, 1, TD_TAKEN);
        CHECK(tdPlace(&m, at, type, 1) == TD_OK);
        CHECK(tdPlace(&m, at, type, 1) == TD_OK);
        CHECK(m.post[at].rank == 2 && m.post[at].paid == 2 * price + 2 * price / 3);
        CHECK(m.credits == 500 - m.post[at].paid);
        unchanged(&m, at, type, 1, TD_MAX);
        CHECK(tdPlace(&m, at, TD_EMPTY, 1) == TD_OK);
        CHECK(m.credits == 500 && tdHeroAt(&m, type) == -1);
    }
    m.credits = 45;
    CHECK(tdPlace(&m, at, TD_GUN, 1) == TD_OK);
    unchanged(&m, at, TD_GUN, 1, TD_FUNDS);
    unchanged(&m, at + 1, TD_WALL, 1, TD_FUNDS);
    CHECK(tdStart(&m));
    unchanged(&m, at, TD_EMPTY, 1, TD_LOCKED);
}

static TdEnemy enemy(int kind, int at) {
    return (TdEnemy){.kind = kind, .hp = 100, .maxHp = 100,
                     .x = tdX(at), .y = tdY(at), .next = at - TD_W};
}

static void combat(void) {
    int at = cell(6, 4);
    for (int type = TD_GUN; type <= TD_CAPTAIN; ++type) {
        TdMatch m;
        tdReset(&m, TD_HANGAR);
        CHECK(tdPlace(&m, at, type, 1) == TD_OK && tdStart(&m));
        TdEnemy *roller = m.enemy, *boss = m.enemy + 1;
        *roller = enemy(TD_ROLLER, at - TD_W);
        roller->shield = 22;
        *boss = enemy(TD_MAUL, at + 1);
        m.alive = 2;
        int power = tdKit[type].power;
        tdDefend(&m, at);
        CHECK(m.post[at].attack && m.post[at].wait == tdKit[type].cooldown - 1);
        if(type == TD_GUN || type == TD_ION) {
            CHECK(roller->shield == 22 && roller->hp == 100 && m.round[at].power == power);
            for (int j = 0; j < 5; ++j) tdFlight(&m);
            CHECK(!m.round[at].power);
        }
        if (type == TD_KNIGHT || type == TD_MASTER) {
            CHECK(boss->hp == 100 - power && !boss->guard);
            CHECK(roller->hp == 100 - (type == TD_MASTER ? power / 2 : 0));
            CHECK(roller->shield == 22);
            CHECK(boss->stun == (type == TD_MASTER ? 9 : 0));
        } else {
            int pierces = type == TD_ION || type == TD_MARKSMAN;
            CHECK(roller->shield == (pierces ? 0 : 22 - power));
            CHECK(roller->hp == (pierces ? 100 - power : 100));
            CHECK(roller->slow == (type == TD_ION ? 54 : 0));
            tdDamage(&m, boss, power, type);
            CHECK(boss->guard && boss->hp == 100 && !boss->slow);
            CHECK(m.spark[m.sparkIndex - 1].parry);
            m.tick = 30;
            tdDamage(&m, boss, power, type);
            CHECK(boss->hp == 100 - power);
        }
        tdAdvance(&m, boss);
        if (type == TD_MASTER) {
            CHECK(boss->stun == 8 && !boss->attack);
            CHECK(roller->stun == 9);
        } else {
            CHECK(boss->attack && m.post[at].jam == (type == TD_KNIGHT ? 12 : 44));
        }
        /* Both death poses must survive the hit flash ring being reused. */
        tdDamage(&m, boss, 200, TD_KNIGHT);
        tdDamage(&m, roller, 200, TD_KNIGHT);
        CHECK(!boss->hp && !roller->hp && !m.alive && m.kills == 2);
        CHECK(m.destroyedCount == 2 && m.destroyed[0] == 1 && m.destroyed[1] == 0);
    }
    TdMatch m;
    tdReset(&m, TD_HANGAR);
    CHECK(tdPlace(&m, at, TD_ION, 1) == TD_OK && tdStart(&m));
    m.enemy[0] = enemy(TD_HEAVY, at - 1);
    m.enemy[1] = enemy(TD_RIFLE, at - 1 + TD_W);
    m.alive = 2;
    tdDefend(&m, at);
    CHECK(m.enemy[1].hp == 100 && !m.enemy[1].slow);
    for (int i = 0; i < 5; ++i) tdFlight(&m);
    CHECK(m.enemy[1].hp == 93 && m.enemy[1].slow);
    tdAdvance(&m, m.enemy);
    CHECK(m.post[at].jam && m.enemy[0].attack);
}

/* Miss uphill so every shot can fly its full lifetime. Alternate the aim
   and check that refiring preserves all earlier rounds and their courses. */
static void overlap(void) {
    int at = tdCell(0, 1);
    for (int type = TD_GUN; type <= TD_ION; ++type) {
        TdMatch m;
        tdReset(&m, TD_SHAFT);
        CHECK(tdPlace(&m, at, type, 1) == TD_OK && tdStart(&m));
        int interval = tdKit[type].cooldown;
        for (int t = 0; t <= 140; ++t) {
            ++m.tick;
            tdFlight(&m);
            if (t <= 72 && t % interval == 0) {
                m.enemy[0] = enemy(TD_RIFLE, tdCell((t / interval) % 2 ? -1 : 1, 3));
                m.enemy[0].stun = 30;
            }
            tdDefend(&m, at);
            m.enemy[0].hp = 0;
            int active = 0;
            for (int i = 0; i < TD_ROUNDS; ++i) active += !!m.round[i].power;
            for (int launch = 0; launch <= t && launch <= 72; launch += interval) {
                if (t - launch >= 68) continue;
                const TdRound *r = NULL;
                for (int i = 0; i < TD_ROUNDS; ++i)
                    if (m.round[i].power && m.round[i].age / 136 == t - launch)
                        r = &m.round[i];
                CHECK(r && r->type == type && r->power == tdKit[type].power);
                CHECK((launch / interval) % 2 ? r->dir.x < 0 : r->dir.x > 0);
                --active;
            }
            CHECK(!active);
        }
    }
}

static void mounted(void) {
    for (int gun = 0; gun < 2; ++gun) {
        TdMatch m;
        tdReset(&m, TD_GUNS);
        unchanged(&m, cell(0, 0), TD_GUN, 1, TD_LOCKED);
        CHECK(tdStart(&m));
        tdAim(&m, gun);
        CHECK(m.gun == gun && tdSight(&m) == -1);
        tdStep(&m, 1);
        TdRound *pair = m.round + TD_AUTO_ROUNDS;
        CHECK(m.fire && m.wait >= 4 && m.wait <= 9 && m.volley == 1);
        CHECK(pair[0].power + pair[1].power == 27 && pair[0].at.x != pair[1].at.x);
        CHECK(spaceLength(spaceSub(pair[0].dir, pair[1].dir)) == 0);
        SpaceVec launch = pair[0].at;
        tdStep(&m, 0);
        float d = spaceLength(spaceSub(launch, pair[0].at));
        CHECK(fabsf(d - 2560.f * pair[0].age / (4096 * TD_UNITS)) < .00001f);
        while (m.wait > 1) tdStep(&m, 1);
        CHECK(m.volley == 1);
        int lane = gun ? 8 : 4;
        m.enemy[0] = enemy(TD_RIFLE, cell(lane, 5));
        m.enemy[1] = enemy(TD_RIFLE, cell(lane, 4));
        m.alive = 2;
        m.yaw = 0;
        m.pitch = -.14f;
        CHECK(tdSight(&m) == 1);
        tdStep(&m, 1);
        CHECK(m.volley == 2 && m.enemy[1].hp == 100 && !m.sparkIndex);
        CHECK(pair[0].age && pair[1].age && !pair[2].age && !pair[3].age);
        tdAim(&m, !gun);
        for (int i = 0; i < 10; ++i) tdStep(&m, 0);
        CHECK(m.enemy[1].hp == 100 && !m.sparkIndex && pair[2].at.y > -8);
        for (int i = 0; i < 22; ++i) tdStep(&m, 0);
        CHECK(m.enemy[0].hp == 100 && m.enemy[1].hp == 73);
        CHECK(m.sparkIndex == 2 && !pair[2].power && !pair[3].power);
        tdReset(&m, TD_GUNS);
        CHECK(tdStart(&m));
        m.enemy[0] = enemy(TD_RIFLE, cell(4, 4));
        m.alive = 1;
        m.yaw = 0;
        tdStep(&m, 1);
        CHECK(tdSight(&m) == 0);
        m.enemy[0].x += 3;
        m.enemy[0].next++;
        for (int i = 0; i < 70; ++i) tdStep(&m, 0);
        CHECK(m.enemy[0].hp == 100 && !m.sparkIndex && !pair[0].power && !pair[1].power);
    }
}

static void shaft(void) {
    TdMatch m;
    tdReset(&m, TD_SHAFT);
    routes(&m);
    CHECK(tdZ(&m, 21) == 4.5f && tdZ(&m, 13.5f) == 4.5f);
    CHECK(tdZ(&m, 9) == 2.25f && tdZ(&m, 4.5f) == 0);
    CHECK(tdZ(&m, -7.5f) == 0 && tdZ(&m, -12) == 1.5f);
    CHECK(tdZ(&m, -16.5f) == 3 && tdZ(&m, -21) == 3);
    for (int y = -3; y <= 3; y += 6) {
        CHECK(!tdFloor(&m, tdCell(0, y)));
        unchanged(&m, tdCell(0, y), TD_GUN, 1, TD_RESERVED);
    }

    /* Shut both fixed walks so each door must actually use the moving span. */
    for (int x = -8; x <= 8; x += 16)
        CHECK(tdPlace(&m, tdCell(x, -3), TD_WALL, 1) == TD_OK);
    for (int side = 0; side < 2; ++side) {
        CHECK(m.bridge == side);
        routes(&m);
        for (int d = 0; d < 2; ++d) {
            for (int y = -4; y <= -2; ++y) {
                int span = tdCell(d ? 4 : -4, y);
                CHECK(tdFloor(&m, span) == (side == d));
                unchanged(&m, span, TD_WALL, 1, TD_RESERVED);
            }
            int at = tdDoor(&m, d);
            while (tdY(at) > -9) at = m.next[at];
            CHECK(at == tdCell(side ? 4 : -4, -3));
        }

        int alternate = tdCell(side ? -4 : 4, -1);
        CHECK(tdPlace(&m, alternate, TD_WALL, 1) == TD_OK);
        unsigned char before[sizeof m];
        memcpy(before, &m, sizeof m);
        CHECK(tdSwitchBridge(&m) == TD_BLOCKED);
        CHECK(memcmp(before, &m, sizeof m) == 0);
        routes(&m);
        CHECK(tdPlace(&m, alternate, TD_EMPTY, 1) == TD_OK);
        CHECK(tdSwitchBridge(&m) == TD_OK && m.travel == 18);
        CHECK(tdSwitchBridge(&m) == TD_LOCKED);
        for (int i = 0; i < 18; ++i) tdStep(&m, 0);
        CHECK(!m.travel && m.bridge != side);
    }
    CHECK(tdStart(&m) && tdSwitchBridge(&m) == TD_LOCKED);

    /* A flat-deck sight line passes above the central walk from either gun. */
    for (int gun = 0; gun < 2; ++gun) {
        tdReset(&m, TD_SHAFT);
        CHECK(tdStart(&m));
        tdAim(&m, gun);
        m.enemy[0] = enemy(TD_RIFLE, tdCell(gun ? 3 : -3, 0));
        m.alive = 1;
        m.yaw = 0;
        m.pitch = atan2f(-2.4f, 25.5f);
        CHECK(tdSight(&m) == -1);
        m.pitch = atan2f(-5.4f, 25.5f);
        CHECK(tdSight(&m) == 0);
        tdStep(&m, 1);
        CHECK(m.enemy[0].hp == 100 && !m.sparkIndex);
        for (int i = 0; i < 30; ++i) tdStep(&m, 0);
        CHECK(m.enemy[0].hp == 73 && m.sparkIndex == 2);
    }
}

static void campaign(int mode) {
    /* Funnel both lanes through the middle, then spend only earned credits. */
    static const int hangar[][3] = {
        {5,4,TD_GUN}, {7,4,TD_GUN}, {5,3,TD_ION}, {5,2,TD_MASTER},
        {7,3,TD_KNIGHT}, {7,2,TD_CAPTAIN}, {5,1,TD_MARKSMAN},
        {5,3,TD_ION}, {5,3,TD_ION}, {7,2,TD_CAPTAIN}, {7,2,TD_CAPTAIN}
    };
    /* Concentrate fire at the left bridge exit. Leave (-3,-5) open. */
    static const int shaftBuilds[][3] = {
        {-8,-3,TD_WALL}, {8,-3,TD_WALL}, {-5,-5,TD_GUN}, {-4,-6,TD_ION},
        {-3,-6,TD_GUN}, {-2,-6,TD_CAPTAIN}, {-3,-1,TD_MASTER},
        {-5,-1,TD_KNIGHT}, {-4,-6,TD_ION}, {-4,-6,TD_ION}
    };
    int isShaft = mode == TD_SHAFT;
    const int (*builds)[3] = isShaft ? shaftBuilds : hangar;
    size_t count = (isShaft ? sizeof shaftBuilds : sizeof hangar) / sizeof *builds;
    TdMatch m;
    tdReset(&m, mode);
    size_t purchase = 0;
    for (unsigned wave = 1; wave <= 10; ++wave) {
        if (mode != TD_GUNS) {
            while (purchase < count) {
                const int *b = builds[purchase];
                int at = isShaft ? tdCell(b[0], b[1]) : cell(b[0], b[1]);
                int result = tdPlace(&m, at, b[2], 1);
                if (result == TD_FUNDS) break;
                CHECK(result == TD_OK);
                ++purchase;
            }
            routes(&m);
        }
        if (mode == TD_GUNS && wave > 1) {
            CHECK(m.breakTime == 75);
            for (int i = 0; i < 75; ++i) tdStep(&m, 0);
        } else CHECK(tdStart(&m));
        CHECK(m.phase == TD_WAVE && m.wave == wave && !tdStart(&m));
        int bosses = 0, previousBosses = 0, fired = 0;
        int useGun = mode == TD_GUNS || (isShaft && wave > 5);
        for (int frame = 0; m.phase == TD_WAVE; ++frame) {
            CHECK(frame < 3000);
            tdStep(&m, useGun && tdTrack(&m));
            fired |= m.fire;
            int alive = 0, activeBosses = 0;
            for (int i = 0; i < TD_CAP; ++i) {
                const TdEnemy *e = &m.enemy[i];
                if (!e->hp) continue;
                ++alive;
                CHECK(tdFloor(&m, e->next) && !m.post[e->next].type);
                CHECK(fabsf(e->x) <= (isShaft ? 30 : 18));
                CHECK(fabsf(e->y) <= (isShaft ? 21 : 12));
                int at = tdCell((int)roundf(e->x / 3), (int)roundf(e->y / 3));
                CHECK(tdFloor(&m, at) && !m.post[at].type);
                if (e->kind == TD_MAUL) ++activeBosses;
            }
            if (activeBosses > previousBosses) bosses += activeBosses - previousBosses;
            previousBosses = activeBosses;
            CHECK(alive == m.alive);
        }
        CHECK(m.phase == TD_PLAN && m.core > 0);
        CHECK(!useGun || fired);
        if (isShaft && wave == 5) {
            CHECK(m.kills > 0);
            printf("shaft auto: %u waves, %u kills, core %d\n", wave, m.kills, m.core);
        }
        CHECK(m.spawned == 5 + 2 * (int)wave && bosses == (wave % 5 == 0));
    }
    CHECK(m.kills > 0 && (mode != TD_GUNS || m.credits == 180));
    printf("%s: %u waves, %u kills, core %d\n",
           isShaft ? "shaft combined" : mode == TD_GUNS ? "mounted" : "tower",
           m.wave, m.kills, m.core);
}

static void limits(void) {
    TdMatch m;
    tdReset(&m, TD_GUNS);
    CHECK(tdStart(&m));
    for (int i = 0; i < 3000 && m.phase != TD_LOST; ++i) tdStep(&m, 0);
    CHECK(m.phase == TD_LOST && !m.core && !tdStart(&m));
    unsigned tick = m.tick;
    tdStep(&m, 1);
    CHECK(m.tick == tick);
    tdReset(&m, TD_HANGAR);
    m.wave = UINT32_MAX;
    CHECK(tdStart(&m) && m.wave == UINT32_MAX && m.left == 125);
    for (int i = 0; i < 1000; ++i) tdSpawn(&m);
    CHECK(m.alive == TD_CAP && m.spawned == TD_CAP && m.left == 125 - TD_CAP);
    CHECK(m.enemy[3].kind == TD_MAUL && m.enemy[3].hp > 0);
}

int main(void) {
    for(int type=TD_GUN;type<=TD_MARKSMAN;type++){
        TdMatch m={.alive=1,.tick=3};
        TdEnemy *e=m.enemy;
        *e=(TdEnemy){.hp=50,.shield=5};
        tdDamage(&m,e,10,type);
        CHECK(e->electricUntil==(type==TD_MARKSMAN?18:0));
        CHECK(e->stun==(type==TD_MASTER?9:0) && e->slow==(type==TD_ION?54:0));
        tdDamage(&m,e,100,type);
        CHECK(e->heavyDeath==tdJedi(type) && !e->hp && m.kills==1 && !m.alive);
        TdMatch dead=m;
        tdDamage(&m,e,100,TD_ION);
        CHECK(!memcmp(&dead,&m,sizeof m) && tdSight(&m)==-1);
    }
    /* Standalone fixture: EU shot 22, barrel markers relative to the sight. */
    tdTripod.speed = 2560;
    tdTripod.life = 9216;
    tdTripod.radius = 30;
    tdTripod.barrel[0] = (SpaceVec){-.3668f, 1.2886f, -.6219f};
    tdTripod.barrel[1] = (SpaceVec){.3843f, 1.2973f, -.6306f};
    building();
    combat();
    overlap();
    mounted();
    limits();
    shaft();
    campaign(TD_HANGAR);
    campaign(TD_GUNS);
    campaign(TD_SHAFT);
    return 0;
}
