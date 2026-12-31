#pragma once

// Shared gameplay records and callbacks. Layouts adapted from actor4.c and
// actor6.c (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
#include "actor.h"
#include <stdint.h>

// Level loading has already resolved these to full, 32-bit host pointers.
static inline Face *contactFace(u32 address) {
    return (Face *)(uintptr_t)address;
}
static inline Model *skeletonModel(const Skeleton *rig) {
    return (Model *)(uintptr_t)rig->model;
}

// Only the loader needs the numbers from the disc's state tables.
#define PLAYER(name) void name(void);
#include "../player-functions.inc"
#undef PLAYER
void enemyTouch(void);
void playerTouch(void);

// Only the kill count is stored in the replay checkpoint. Campaign ratings
// are separate from the difficulty sampled when loading the combat tables.
typedef struct {
    s32 shots, hits, kills, aimed, hitsTaken, deaths, skill;
} CombatStats;
extern CombatStats combatStats;
extern s32 gameDifficulty;

typedef struct {
    s32 animation, next, bone, reach, weapon, blockType, speed, chain;
} PlayerStrike;
SIZE(PlayerStrike, 0x20);
extern PlayerStrike playerStrikes[28];

typedef struct {
    s32 who, around;
    SVec at;
} PlayerChange;
extern PlayerChange pendingCharacter;

typedef struct {
    SVec position;
    s32 angle, reserved[4];
} DemoStart;
SIZE(DemoStart, 0x1c);
extern DemoStart demoStarts[4];

// Lighting and triggers use different parts of the ground contact.
extern s32 D_800792FC[16][2];
void updateActorGroundLighting(SVec *, FaceHit *, u32 color);
void triggerMoversFromGroundFace(u32 *face);
void setCameraTarget(FaceHit *, SVec *, s32 heading, s32 turns);
void playActorLevelSound(s32 sound, s16 *channel, s16 *position);
void requestControllerVibration(s32 pattern);

s32 getSpawnedActorPosition(s32 index, SVec *at, Body **body);
s32 defendActorAgainstStrike(Actor *, s32 width, s32 selector, s32 animation);
s32 defendActorAgainstShot(Actor *, s32 animation);
void requestPlayerCharacterChange(s32 who, SVec *at, s32 heading);
s32 restorePlayerControlAfterScript(void);
void beginPlayerDeath(s32 cause);
void enterPlayerStandState(void);
void resolvePlayerStrikeAgainstLevel(void);
void spawnPlayerSaberImpactSparks(SVec *);
