#pragma once

// Script input and actor state adapted from task.c, actor1.c and actor4.c
// (Copyright 2026 esp-cpp, MIT; see ../LICENSE). Bound once by runtime.h.
static s32 activatePressTicks;
static s32 dialogueSkipped;

// An unclaimed Use press is visible to every script for three actor updates.
// Reading it never consumes it. Only the end of the actor loop ages it.
void bufferActivatePress(void) {
    activatePressTicks = 3;
}

s32 hasBufferedActivatePress(void) {
    return activatePressTicks > 0;
}

void advanceActivatePressBuffer(void) {
    if (activatePressTicks) --activatePressTicks;
}

void setDialogueSkippedFlag(s32 skipped) {
    dialogueSkipped = skipped;
}

// Only the first script asking ASK_TOLD sees the skip.
s32 takeDialogueSkippedFlag(void) {
    s32 skipped = dialogueSkipped;
    dialogueSkipped = 0;
    return skipped;
}

void suspendActor(Actor *actor) {
    actor->stateBefore = actor->state;
    actor->state = ACTOR_HALTED;
}

void restorePreviousActorState(Actor *actor) {
    actor->state = actor->stateBefore;
    actor->stateBefore = 0;
}

// A falling crate that breaks returns to its script before the slot is freed.
void resumeBrokenCrateScript(Actor *actor) {
    actor->state = ACTOR_ACTS;
}

Actor *getActorBySpawnIndex(s32 index) {
    if (index < 0 || index >= actorLevel->spawnCount) return NULL;
    return actorLevel->spawns[index]->actor;
}
