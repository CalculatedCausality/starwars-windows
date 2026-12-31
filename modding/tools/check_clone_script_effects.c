// Run with check_clones.py script_effects. Command numbers are LVL data.
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "actor.h"

#define CHECK assert
#define max(a,b) ((a) > (b) ? (a) : (b))
#include "halos.h"

static Body body = {.halo = -1};
static Spawn spawn = {.startingHealth = 7};
static Actor actor = {.body = &body, .spawn = &spawn, .health = 5, .sound = 31};
static Body *target;
static int scriptOutcome, blade, visible, stopped, message, percent, impact;

static Body *getTargetablePlayerBody(void) { return target; }
static void igniteScriptedPlayerSaber(void) { blade = 1; }
static void extinguishScriptedPlayerSaber(void) { blade = -1; }
static int findBodyBoneByKind(Body *b, int kind) {
    assert(b == &body);
    return kind + 3;
}
static int enableBodyBone(Body *b, u32 bone) {
    assert(b == &body && bone == 11);
    visible = 1;
    return 1;
}
static int disableChildBones(Body *b, u32 bone) {
    assert(b == &body && bone == 10);
    visible = -1;
    return 1;
}
static int getBoneBoundingSphere(Body *b, int bone, SVec *point) {
    assert(b == &body);
    *point = (SVec){.x = bone, .y = -34, .z = 105};
    return 99;
}
static void playPlayerSaberImpactEffects(SVec *point) {
    assert(point->y == -34 && point->z == 105);
    impact = point->x;
}
void stopSoundChannel(s32 channel) { stopped = channel; }
static void showItemHudMessage(s32 item, s32 duration) {
    assert(duration == 0x4000);
    message = item;
}
static void setEnemyHealthBar(s32 value) { percent = value; }

#include "clones/script_effects.h"

static void step(int command, int value) {
    assert(applyLevelScriptEffect(&actor, command, value, 312) == 0);
}

int main(void) {
    scriptOutcome = 2;
    step(14, 4);
    assert(scriptOutcome == 9);
    step(14, 2);
    assert(scriptOutcome == 9);
    step(1, 0);
    step(14, 3);
    assert(scriptOutcome == 3);

    const u32 colors[] = {0x30180c, 0x0000ff, 0xff0000, 0x600060, 0x00ffff, 0xffff00, 0x30180c};
    for (int i = 0; i <= 6; ++i) {
        step(2, i);
        NativeHalo *halo = haloAt(body.halo);
        assert(halo && halo->owner == &actor && halo->color == colors[i]);
        step(2, 1);
        assert(halo->color == colors[i]);
        step(4, 7);
        step(5, 17);
        tickHalos();
        assert(halo->mode == 7 && halo->size == 39 && halo->time == 256);
        step(3, 0);
        step(3, 0);
        assert(body.halo == -1 && !halo->body);
    }
    free(halos);

    step(8, 0);
    assert(visible == -1 && !blade);
    step(9, 0);
    assert(visible == 1 && !blade);
    visible = 0;
    target = &body;
    step(9, 0);
    assert(blade == 1 && !visible);
    step(8, 0);
    assert(blade == -1 && !visible);
    step(19, 0);
    assert(impact == 12);
    step(19, 1);
    assert(impact == 14);
    step(19, -1);
    assert(impact == 15);

    step(17, 10);
    step(18, 42);
    assert(stopped == 31 && message == 42);
    step(15, 0);
    assert(percent == 71);
    spawn.startingHealth = 0;
    step(15, 0);
    assert(!percent);
    actor.spawn = NULL;
    percent = 75;
    step(15, 0);
    assert(!percent);
}
