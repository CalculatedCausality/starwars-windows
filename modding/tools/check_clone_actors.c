// Run with check_clones.py actors.
#include <assert.h>
#include <limits.h>
#include "actor.h"

static Level level;
static Level *actorLevel = &level;
#include "clones/actor_state.h"

static void scriptInputs(void) {
    assert(!hasBufferedActivatePress() && !takeDialogueSkippedFlag());
    bufferActivatePress();
    advanceActivatePressBuffer();
    bufferActivatePress();  // A new press starts the full window again.
    setDialogueSkippedFlag(1);
    for (int tick = 0; tick < 3; ++tick) {
        assert(hasBufferedActivatePress() && hasBufferedActivatePress());
        assert(takeDialogueSkippedFlag() == (tick == 0));
        assert(!takeDialogueSkippedFlag());
        advanceActivatePressBuffer();
    }
    assert(!hasBufferedActivatePress());
    advanceActivatePressBuffer();
    assert(!hasBufferedActivatePress());
    setDialogueSkippedFlag(1);
    setDialogueSkippedFlag(0);
    assert(!takeDialogueSkippedFlag());
}

int main(void) {
    scriptInputs();
    Actor gun = {.state = ACTOR_HIT, .health = 28};
    Actor crate = {.state = ACTOR_CRATE, .stateBefore = 7};
    Spawn first = {.actor = &gun}, empty = {0}, last = {.actor = &crate};
    Spawn *spawns[] = {&first, &empty, &last};
    assert(!getActorBySpawnIndex(0));
    level.spawns = spawns;
    level.spawnCount = 3;
    assert(!getActorBySpawnIndex(-1) && !getActorBySpawnIndex(INT_MIN));
    assert(getActorBySpawnIndex(0) == &gun && !getActorBySpawnIndex(1));
    assert(getActorBySpawnIndex(2) == &crate);
    assert(!getActorBySpawnIndex(3) && !getActorBySpawnIndex(INT_MAX));

    suspendActor(&gun);
    assert(gun.state == ACTOR_HALTED && gun.stateBefore == ACTOR_HIT);
    restorePreviousActorState(&gun);
    assert(gun.state == ACTOR_HIT && gun.stateBefore == 0 && gun.health == 28);
    resumeBrokenCrateScript(&crate);
    assert(crate.state == ACTOR_ACTS && crate.stateBefore == 7);
    last.actor = NULL;
    assert(!getActorBySpawnIndex(2));
}
