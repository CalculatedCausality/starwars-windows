// Player state callbacks and conversation control adapted from actor6.c.
// Copyright (c) 2026 esp-cpp, MIT; see ../LICENSE.
#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"
#include "actor.h"
#include "menu.h"
#include "player.h"
#include "shot.h"
#include "talk.h"
#include "gameplay.h"

enum {
    SIDESTEP_LEFT = 18, JUMP_LEFT = 20, JUMP_RIGHT, FALL, HARD_LANDING, SLIDE,
    DIE, DIE_WALL, DIE_WATER, MISSION_FAILED = 42, PUSH = 47, PULL,
    HANG = 51, SHIMMY, CLIMB, GUN_IDLE, TAKE_GUN = 56, ROLL = 63,
    WATER_ENTRY, SWIM_LEFT = 66, SWIM_RIGHT, TREAD_WATER, SWIM, SWIM_BACK,
    AIR_ATTACK = 85, BACK_FLIP = 88, FLIP
};
enum { IMMEDIATE = 2, BLEND = 4, GRAVITY = 5120, PLAYER_CAMERA = 13 };
enum {
    STEP_WALK = 1, STEP_RUN, STEP_LAND, STEP_BACK, STEP_SWIM = 6, STEP_SLIDE,
    STEP_FLOAT, STEP_TURN, STEP_SWIM_BACK, STEP_PUSH
};

extern s32 D_8007A788[4], D_8007A798[4], D_8007A6F8[4]; // boots, jump speed, ledge offset
extern s32 D_800B6AC8; // water surface
extern SVec D_8007A238, D_8007A240, D_8007A248, D_8007A250;
void updatePlayerMovementEffects(s32 move, s32 boots, Body* body);
s32 playBodyAnimation(Body* body, s32 id, s32 mode);
AnimTrack* getBodyAnimationTrack(Body* body, s32 overlay);
void setPlayerSpeedLimits(s32 forward, s32 back);
void easePlayerSpeedLimits(s32 forward, s32 back, s32 step);
void playNonPositionalSound(s32 id, s32 flags);
void equipPendingPlayerWeapon(void);
void stopPlayerFrame(void);
void finishPlayerFrameWithAction(PlayerFunc action);
s32 readStickAxis(s32 axis);
s32 normalizeVectorAndGetLength(s32 x, s32 y, s32 z, SVec* result);
s32 findSphereSweepHitFace(SVec* from, SVec* to, s32 height, s32 radius, s32 mask, s32 filter, s32 mode);
void configureLevelCamera(s32 number, s32 flags, SVec* offset, SVec* turn);
void overrideLevelCamera(s32 camera);
void clearLevelCameraOverride(void);
void beginPlayerFall(void);

// Coordinates occupy three shorts; the last word of SVec is independent.
static void copyPosition(SVec* dst, const SVec* src) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

static void setDestination(Player* p, const SVec* motion) {
    p->to.x = p->at.x + motion->x;
    p->to.y = p->at.y + motion->y;
    p->to.z = p->at.z + motion->z;
}

static int standingOn(Player* p, s32 flags) {
    return p->hero.under.face && (contactFace(p->hero.under.face)->flags & flags);
}

static int marked(Player* p, s32 mask) {
    return getBodyAnimationTrack(p->body, 0)->marks & mask;
}

static void movementSoundAndEffects(Player* p, s32 kind) {
    updatePlayerMovementEffects(kind, D_8007A788[p->who], p->body);
}

static void blendIfChanged(Player* p, u32 animation) {
    if (p->body->anim != animation) playBodyAnimation(p->body, animation, BLEND);
}

void pinPlayerCameraTarget(SVec* at) {
    Player* p = D_8007A7A8;
    copyPosition(&p->cameraAt, at);
    p->cameraStays = 1;
}

void computePointAheadAtHeading(SVec* to, SVec* from, s32 distance, s32 heading) {
    copyPosition(to, from);
    s32 sine = lookupFixedSine(heading);
    s32 cosine = lookupFixedCosine(heading);
    to->x += distance * -sine >> 12;
    to->y += distance * cosine >> 12;
}

void enterPlayerStandState(void) {
    D_8007A7A8->state = STATE_STAND;
    setPlayerSpeedLimits(512, 256);
}

static void updateIdlePose(Player* p) {
    u32* poses = p->anims->stands;
    if (p->anim < poses[0] || p->anim > poses[2]) {
        playBodyAnimation(p->body, poses[0], BLEND);
        return;
    }
    if (!marked(p, MARK_ENDED)) return;
    // Alternate poses always return to neutral without consuming random input.
    if (p->anim != poses[0]) playBodyAnimation(p->body, poses[0], BLEND);
    else if (rand() % 15 < 3) playBodyAnimation(p->body, poses[rand() % 3], BLEND);
    else getBodyAnimationTrack(p->body, 0)->marks &= ~MARK_ENDED;
}

void updatePlayerStandWalkRun(void) {
    Player* p = D_8007A7A8;
    int forward = p->stick & STICK_FORWARD;
    int running = forward && (D_80086814 & ACTION_RUN) && p->weapon != 4;
    if (!running && !p->speed) {
        updateIdlePose(p);
        return;
    }
    if (forward || (p->stick & STICK_BACK)) {
        movementSoundAndEffects(p, running ? STEP_RUN : forward ? STEP_WALK : STEP_BACK);
        u32 pose = running ? p->anims->runs : forward ? p->anims->walks : p->anims->back;
        // Locomotion compares against the frame snapshot, swimming uses the live body.
        if (pose != p->anim) playBodyAnimation(p->body, pose, BLEND);
    }
    easePlayerSpeedLimits(running ? 896 : 512, 256, 64);
}

// Directed jumps and rolls share a heading locked at takeoff.
static void lockHorizontalVelocity(Player* p, s32 speed, s32 heading) {
    s32 sine = lookupFixedSine(heading & 4095);
    s32 cosine = lookupFixedCosine(heading & 4095);
    p->jump.x = speed * -sine >> 12;
    p->jump.y = speed * cosine >> 12;
}

void beginPlayerFixedJump(s32 animation, s32 up, s32 gravity, s32 speed, s32 heading) {
    Player* p = D_8007A7A8;
    p->state = STATE_FIXED_JUMP;
    p->gravity = gravity;
    p->turns = p->gain = 0;
    lockHorizontalVelocity(p, speed, heading);
    p->jump.z = up;
    playBodyAnimation(p->body, animation, BLEND);
}

void updatePlayerFixedJump(void) {
    Player* p = D_8007A7A8;
    p->jump.z -= p->gravity * p->time >> 12;
    p->at.x += p->jump.x * p->time >> 12;
    p->at.y += p->jump.y * p->time >> 12;
    p->at.z += p->jump.z * p->time >> 12;
    if (marked(p, MARK_ENDED)) beginPlayerFall();
}

static void climbOntoGround(Player* p, int fromWater) {
    if (IS_JEDI(p)) beginPlayerFixedJump(CLIMB, 2048, GRAVITY, 256, p->around);
    else if (fromWater) beginPlayerFixedJump(CLIMB, 320, 256, 102, p->around);
    else beginPlayerFixedJump(CLIMB, 384, 256, 38, p->around);
}

s32 isPlayerInDeepWater(void);
s32 canPlayerClimbOutOfWater(void);

void beginPlayerSwim(void) {
    Player* p = D_8007A7A8;
    if (p->state == STATE_SWIM) return;
    p->state = STATE_SWIM;
    setPlayerSpeedLimits(384, 192);
    playNonPositionalSound(0x813C, 0);
    if (p->weapon || p->nextWeapon) {
        p->nextWeapon = 0;
        equipPendingPlayerWeapon();
    }
}

void updatePlayerSwim(void) {
    Player* p = D_8007A7A8;
    if (standingOn(p, FACE_WATER_END)) {
        beginPlayerFall();
        p->gravity = GRAVITY;
        p->up = 0;
        return;
    }
    p->at.z = D_800B6AC8 - 184;
    p->hero.lit = isPlayerInDeepWater();
    if (!p->hero.lit) {
        enterPlayerStandState();
        return;
    }
    if (canPlayerClimbOutOfWater()) {
        climbOntoGround(p, 1);
        p->hero.lit = 0;
        return;
    }
    if (p->anim >= WATER_ENTRY && p->anim < SWIM_LEFT && !marked(p, MARK_ENDED)) return;
    s32 effect = STEP_FLOAT, pose = TREAD_WATER;
    if (p->speed || (p->stick & (STICK_FORWARD | STICK_BACK))) {
        int forward = p->stick & STICK_FORWARD;
        effect = forward ? STEP_SWIM : STEP_SWIM_BACK;
        pose = forward ? SWIM : SWIM_BACK;
    } else if (p->stick & (STICK_LEFT | STICK_RIGHT)) {
        effect = STEP_TURN;
        pose = (p->stick & STICK_LEFT) ? SWIM_RIGHT : SWIM_LEFT;
    }
    movementSoundAndEffects(p, effect);
    blendIfChanged(p, pose);
}

s32 findLowCeilingClearance(SVec* at, s32 height);

static void takeOff(Player* p, int jedi) {
    if (p->jumpWait > 0) return;
    p->state = jedi ? STATE_JEDI_JUMP : STATE_JUMP;
    if (jedi) p->jumpHolds += 4096; // require a fresh press for a flip
    p->lowJump = findLowCeilingClearance(&p->at, 2048) != 0;
    p->up = p->lowJump ? 1228 : D_8007A798[p->who];
    s32 stride = (getBodyAnimationTrack(p->body, 0)->time / 2) >> 12;
    playBodyAnimation(p->body, stride < 16 ? JUMP_LEFT : JUMP_RIGHT, BLEND);
    if (jedi) setPlayerSpeedLimits(614, 256);
}

void beginPlayerJump(void) {
    takeOff(D_8007A7A8, 0);
}

void beginPlayerJediJump(void) {
    takeOff(D_8007A7A8, 1);
}

static void advanceJump(Player* p, int jedi) {
    p->up -= p->time * GRAVITY >> 12;
    if (jedi && !p->lowJump && (p->anim == JUMP_LEFT || p->anim == JUMP_RIGHT)) {
        if (p->up < 1280 && p->jumpHolds > 0 && p->jumpHolds < 4096) {
            playBodyAnimation(p->body, FLIP, BLEND);
            p->anim = FLIP;
        } else if (p->up > 1792 && readStickAxis(2) < 0) {
            playBodyAnimation(p->body, BACK_FLIP, BLEND);
            p->speed = -1024;
        }
    }
    p->at.z += p->up * p->time >> 12;
    if (p->up < 0) beginPlayerFall();
}

void updatePlayerJump(void) {
    advanceJump(D_8007A7A8, 0);
}

void updatePlayerJediJump(void) {
    advanceJump(D_8007A7A8, 1);
}

void beginPlayerSlopeSlide(void) {
    Player* p = D_8007A7A8;
    p->state = STATE_SLIDE;
    setPlayerSpeedLimits(1024, 1024);
    playBodyAnimation(p->body, SLIDE, BLEND);
}

void updatePlayerSlopeSlide(void) {
    Player* p = D_8007A7A8;
    if (D_80086814 & ACTION_JUMP) takeOff(p, IS_JEDI(p));
    if (!standingOn(p, FACE_SLIDES)) {
        enterPlayerStandState();
        stopPlayerFrame();
        return;
    }
    SVec* normal = &p->hero.under.normal;
    p->step.x = (normal->x * 614 >> 12) * p->time >> 12;
    p->step.y = (normal->y * 614 >> 12) * p->time >> 12;
    setDestination(p, &p->step);
    copyPosition(&p->way, &p->step);
    normalizeVectorAndGetLength(p->way.x, p->way.y, p->way.z, &p->way);
    movementSoundAndEffects(p, STEP_SLIDE);
    p->moves = 1;
}

void beginPlayerSidestepOrRoll(s32 animation) {
    Player* p = D_8007A7A8;
    if (p->unk12C || p->jumpWait > 0) return;
    p->turns = p->gain = 0;
    p->state = STATE_SIDLE;
    s32 speed = 384, heading;
    if (animation == ROLL) {
        // The roll starts before sampling heading and is requested again below.
        playBodyAnimation(p->body, ROLL, BLEND);
        heading = p->around + ((p->stick & STICK_BACK) ? 2048 : 0);
        if (!IS_JEDI(p)) speed = 0;
    } else {
        heading = p->around + (animation == SIDESTEP_LEFT ? 1024 : -1024);
    }
    lockHorizontalVelocity(p, speed, heading);
    playBodyAnimation(p->body, animation, BLEND);
    stopPlayerFrame();
}

void updatePlayerSidestepOrRoll(void) {
    Player* p = D_8007A7A8;
    if (!marked(p, MARK_ENDED)) return;
    playBodyAnimation(p->body, p->anims->stands[0], IMMEDIATE);
    p->jumpWait = 204;
    enterPlayerStandState();
}

extern s32 D_8007A738[4];
int saberNext(int continuing);
int saberSpeed(int baseSpeed);
s32 getBoneBoundingSphere(Body* body, s32 bone, SVec* at);
s32 findBodyBoneByKind(Body* body, s32 kind);
s32 playBodyOverlayAnimation(Body* body, s32 animation, s32 mode);
void stopBodyOverlayAnimation(Body* body, s32 time, s32 fades);
void spawnImpactEffectAtCoords(s32 unused, s32 x, s32 y, s32 z, s32 kind);

// Callback slots referenced by the frame and collision dispatchers.
void playerTimerUpdateHookNoOp(void) {}
void playerSaberImpactHookNoOp(SVec* at) { (void)at; }
void playerFrameCallbackNoOp(void) {}

void playPlayerCombatSoundWithCooldown(s32 cry) {
    Player* p = D_8007A7A8;
    if (p->groans > 0) return;
    p->groans = 819;
    playNonPositionalSound(D_8007A738[cry] + rand() % 3, 0);
}

void spawnPlayerSaberImpactSparks(SVec* at) {
    spawnImpactEffectAtCoords(0, at->x, at->y, at->z, 1);
}

void playPlayerSaberImpactEffects(SVec* at) {
    spawnPlayerSaberImpactSparks(at);
    playNonPositionalSound(D_8007A738[3] + rand() % 3, 0);
}

void resolvePlayerStrikeAgainstLevel(void) {
    Player* p = D_8007A7A8;
    SVec tip;
    getBoneBoundingSphere(p->body, p->strikeBone, &tip);
    SVec* previous = &p->strikeAt;
    if ((previous->x || previous->y || previous->z) &&
        findSphereSweepHitFace(previous, &tip, 0, playerStrikes[p->strike].reach, 19, 2, 1)) {
        s32 recoil = (p->around + 2048) & 4095;
        s32 sine = lookupFixedSine(recoil);
        s32 cosine = lookupFixedCosine(recoil);
        p->pushed.x += -sine * 256 >> 12;
        p->pushed.y += cosine * 256 >> 12;
        if (IS_JEDI(p)) {
            playPlayerCombatSoundWithCooldown(1);
            spawnPlayerSaberImpactSparks(&tip);
            requestControllerVibration(5);
        } else {
            playNonPositionalSound(0x814B, 0x200);
        }
    }
    copyPosition(previous, &tip);
}

void startPlayerMeleeStrike(s32 index) {
    Player* p = D_8007A7A8;
    const PlayerStrike* strike = &playerStrikes[index];
    p->strike = index;
    p->strikeBone = findBodyBoneByKind(p->body, strike->bone);
    Body* body = p->body;
    body->part = p->strikeBone;
    body->reach = strike->reach;
    body->unk3C = strike->blockType;
    body->weapon = strike->weapon;
    body->partWhat = IS_JEDI(p) ? 37 : 33;
    if (strike->animation == AIR_ATTACK) playBodyOverlayAnimation(body, AIR_ATTACK, BLEND);
    else playBodyAnimation(body, strike->animation, BLEND);
}

void endPlayerMeleeStrike(void) {
    Body* body = D_8007A7A8->body;
    body->unk3C = body->part = body->partWhat = body->reach = 0;
    body->weapon = 41; // inactive collision weapon
}

static void finishMelee(void) {
    endPlayerMeleeStrike();
    enterPlayerStandState();
}

static int chooseSaberStrike(int continuing) {
    int index = saberNext(continuing);
    if (index < 0) return 0;
    startPlayerMeleeStrike(index);
    return 1;
}

s32 tryBeginPlayerSaberAttack(void) {
    Player* p = D_8007A7A8;
    if (!chooseSaberStrike(0)) return 0;
    p->state = STATE_SABRE_ATTACK;
    return 1;
}

void updatePlayerSaberAttack(void) {
    Player* p = D_8007A7A8;
    resolvePlayerStrikeAgainstLevel();
    easePlayerSpeedLimits(saberSpeed(playerStrikes[p->strike].speed), 0, 64);
    int canChain = marked(p, MARK_ENDED) ||
                   (p->strike >= 12 && p->strike <= 17 && marked(p, MARK_PASSED));
    if (canChain && !chooseSaberStrike(1)) finishMelee();
}

void beginPanakaUnarmedAttack(void) {
    Player* p = D_8007A7A8;
    if (p->action) return;
    p->state = STATE_PANAKA_ATTACK;
    startPlayerMeleeStrike((p->stick & STICK_FORWARD) ? 3 : 0);
}

void updatePanakaUnarmedAttack(void) {
    Player* p = D_8007A7A8;
    // The current frame still resolves contact after a slide interrupts a punch.
    if (standingOn(p, FACE_SLIDES)) finishMelee();
    resolvePlayerStrikeAgainstLevel();
    easePlayerSpeedLimits(playerStrikes[p->strike].speed, 0, 64);
    if (!marked(p, MARK_ENDED)) return;
    if (!(D_80086814 & ACTION_ATTACK)) {
        finishMelee();
        return;
    }
    const PlayerStrike* strike = &playerStrikes[p->strike];
    int forward = (p->stick & STICK_FORWARD) != 0;
    int standingChain = strike->chain == 1;
    startPlayerMeleeStrike(forward != standingChain ? strike->next : forward ? 3 : 0);
}

s32 tryPushCrate(Body* body, s32 index, s32 origin, SVec* move);

void beginPlayerCrateGrip(void) {
    Player* p = D_8007A7A8;
    if (p->stick & (STICK_FORWARD | STICK_BACK))
        playBodyAnimation(p->body, (p->stick & STICK_FORWARD) ? PUSH : PULL, BLEND);
    setPlayerSpeedLimits(0, 0);
    p->speed = 0;
    p->state = STATE_PUSH_BLOCK;
}

void updatePlayerCratePushPull(void) {
    Player* p = D_8007A7A8;
    s32 sine = lookupFixedSine(p->around);
    s32 cosine = lookupFixedCosine(p->around);
    s16 distance = p->time >> 5;
    if (!(p->stick & (STICK_FORWARD | STICK_BACK))) {
        enterPlayerStandState();
        return;
    }
    int pushing = p->stick & STICK_FORWARD;
    blendIfChanged(p, pushing ? PUSH : PULL);
    SVec move = {0};
    move.x = distance * (pushing ? -sine : sine) >> 12;
    move.y = distance * (pushing ? cosine : -cosine) >> 12;
    p->moves = 1;
    setDestination(p, &move);
    if (findSphereSweepHitFace(&p->at, &p->to, 128, pushing ? 25 : 65, 3, 2, 1)) {
        p->moves = 0;
        return;
    }
    p->hero.under.crate = tryPushCrate(p->body, p->crate, (s32)&p->at, &move);
    if (!p->hero.under.crate) {
        enterPlayerStandState();
        return;
    }
    movementSoundAndEffects(p, STEP_PUSH);
    setDestination(p, &move); // crate collision may have redirected the move
}

void beginPlayerFall(void) {
    Player* p = D_8007A7A8;
    if (p->state != STATE_HANG && p->anim != FLIP) playBodyAnimation(p->body, FALL, BLEND);
    p->gravity = p->anim == FLIP ? GRAVITY / 4 : GRAVITY * 2;
    p->state = STATE_FALL;
    p->unk7C = p->fallTime = p->fallen = 0;
    p->falls = FALLS_DOWN;
}

static void resolveLanding(Player* p) {
    movementSoundAndEffects(p, STEP_LAND);
    p->speed = 0;
    p->at.z += p->hero.under.nearest;
    if (isPlayerInDeepWater()) {
        beginPlayerSwim();
    } else if (p->fallen >= 1332) {
        p->to.z += p->hero.under.distance;
        beginPlayerDeath(DEATH_FALL);
    } else if (standingOn(p, FACE_SLIDES)) {
        p->jumpWait = 1638;
        finishPlayerFrameWithAction(beginPlayerSlopeSlide);
    } else if (p->airStrike == 2) {
        stopBodyOverlayAnimation(p->body, 0, 0);
        p->action = NULL;
        p->airStrike = 0;
        tryBeginPlayerSaberAttack();
    } else if (p->up < -2816) {
        setPlayerSpeedLimits(256, 128);
        if (p->fallen > 896 && !IS_JEDI(p)) decreasePlayerHealth(10);
        playBodyAnimation(p->body, HARD_LANDING, BLEND);
        p->falls = FALLS_DOWN_HARD;
    } else {
        p->jumpWait = 819;
        enterPlayerStandState();
    }
}

void copyLastHitNormal(SVec* unused, SVec* normal);

// Keep the signed division separate from both Q12 shifts for negative normals.
static s32 fallDeflection(Player* p, s32 normal, s32 divisor) {
    return (p->up * p->time >> 12) * (normal * 4096 / divisor) >> 12;
}

static void separateFromWall(Player* p) {
    s32 hit = findSphereSweepHitFace(&p->at, &p->at, 0, 51, 3, 2, 0);
    if (!hit) return;
    SVec normal, to;
    copyLastHitNormal(&normal, &normal);
    if (normal.z >= 1228 || (contactFace(hit)->flags & FACE_CRATE)) return;
    to.x = p->at.x - fallDeflection(p, normal.x, 14336);
    to.y = p->at.y - fallDeflection(p, normal.y, 14336);
    to.z = p->at.z;
    if (!findSphereSweepHitFace(&p->at, &to, 128, 65, 3, 2, 1)) {
        p->at.x = to.x;
        p->at.y = to.y;
    }
}

static int checkLanding(Player* p) {
    s32 ground = p->hero.under.nearest;
    if ((ABS(ground) < 64 || ground > 0) && ground != FAR_AWAY) {
        if (!standingOn(p, FACE_NO_STAND)) {
            resolveLanding(p);
            return 1;
        }
        if (ground > 0) p->at.z += ground;
    }
    separateFromWall(p);
    if (standingOn(p, FACE_NO_STAND)) {
        if (p->hero.under.nearest > -128) {
            p->at.x -= fallDeflection(p, p->hero.under.normal.x, 6144);
            p->at.y -= fallDeflection(p, p->hero.under.normal.y, 6144);
        }
        p->fallen = 0;
        if (p->up < -2560) p->up = -2560;
    }
    return 0;
}

static void watchFatalFall(Player* p) {
    p->falls = FALLS_TOO_FAR;
    p->fallTime = 4096;
    configureLevelCamera(PLAYER_CAMERA, 0, &D_8007A238, &D_8007A240);
    overrideLevelCamera(PLAYER_CAMERA);
    pinPlayerCameraTarget(&p->at);
    p->cameraAt.z += 1280;
}

void updatePlayerFallAndLanding(void) {
    Player* p = D_8007A7A8;
    if (p->anim == FLIP && marked(p, MARK_ENDED)) {
        p->gravity = GRAVITY * 2;
        playBodyAnimation(p->body, FALL, BLEND);
    }
    if (p->falls == FALLS_DOWN && !isPlayerInDeepWater() && p->fallen > 2048)
        watchFatalFall(p);
    if (p->falls == FALLS_DOWN_HARD) {
        if (marked(p, MARK_ENDED)) enterPlayerStandState();
        return;
    }
    if (p->falls == FALLS_TOO_FAR) {
        p->turns = 0;
        p->fallTime -= p->time;
        if (p->fallTime <= 0) {
            p->at.z += p->hero.under.nearest;
            beginPlayerDeath(DEATH_DEPTH);
        }
    } else if (checkLanding(p)) {
        return;
    }
    if (p->up < -10239) {
        p->fallen = 2049;
        return;
    }
    p->up -= p->gravity * p->time >> 12;
    s32 dz = p->up * p->time >> 12;
    p->at.z += dz;
    p->fallen -= dz;
}

s32 findNearestGrabbableEdge(SVec* from, SVec* to, SVec* edge, s32 radius, s32 reach, s32 heading, s32 limit);

void beginPlayerLedgeHang(void) {
    Player* p = D_8007A7A8;
    p->state = STATE_HANG;
    p->unk7C = 0;
    playBodyAnimation(p->body, HANG, BLEND);
}

static void moveAlongLedge(Player* p, s32 side) {
    enum { EDGE_HEIGHT = 243, NO_EDGE = 0x7fffffff };
    if (p->body->anim != SHIMMY) playBodyAnimation(p->body, SHIMMY, BLEND);
    else if (marked(p, MARK_PASSED)) playBodyAnimation(p->body, SHIMMY, IMMEDIATE);
    copyPosition(&p->to, &p->at);
    s32 sine = lookupFixedSine(p->around - 1024);
    s32 cosine = lookupFixedCosine(p->around - 1024);
    p->to.x -= side * (-sine * 5 >> 12) >> 12;
    p->to.y -= side * (cosine * 5 >> 12) >> 12;
    SVec from, to, edge;
    computePointAheadAtHeading(&from, &p->at, 51, p->around);
    computePointAheadAtHeading(&to, &p->to, 51, p->around);
    if (findSphereSweepHitFace(&from, &to, 294, 12, 1, 2, 1)) return;
    to.z += EDGE_HEIGHT;
    s32 heading = findNearestGrabbableEdge(&p->to, &to, &edge, 128, 51, p->around, 910);
    if (heading == NO_EDGE) return;
    copyPosition(&p->at, &edge);
    p->around = heading;
    sine = lookupFixedSine(heading);
    cosine = lookupFixedCosine(heading);
    p->at.x -= D_8007A6F8[p->who] * -sine >> 12;
    p->at.y -= D_8007A6F8[p->who] * cosine >> 12;
    p->at.z -= EDGE_HEIGHT;
}

void updatePlayerLedgeHang(void) {
    Player* p = D_8007A7A8;
    s32 side = readStickAxis(1);
    if (side) moveAlongLedge(p, side);
    if ((D_80086814 & ACTION_USE) || p->hurt > 0) {
        beginPlayerFall();
        p->at.z -= 128;
        p->to.z -= 128;
    }
    // Simultaneous release and jump still test the climb from the lowered pose.
    if (D_80086814 & ACTION_JUMP) {
        SVec ahead;
        computePointAheadAtHeading(&ahead, &p->at, IS_JEDI(p) ? 128 : 51, p->around);
        if (!findSphereSweepHitFace(&p->at, &ahead, 384, 65, 1, 2, 1)) climbOntoGround(p, 0);
    }
}

extern s32 D_800B6AD8; // level result
extern s32 D_8007A718[4], D_8007A728[4];
void setFallbackMusicTrack(s32 track);
void setPriorityMusicTrack(s32 track);
void toggleSkeletonBreakup(Skeleton* skeleton);

static void playDeathPose(Player* p) {
    s32 pose = DIE_WATER;
    if (!standingOn(p, FACE_WATER)) {
        SVec ahead;
        computePointAheadAtHeading(&ahead, &p->at, 256, p->around);
        pose = findSphereSweepHitFace(&p->at, &ahead, 128, 65, 19, 2, 1) ? DIE_WALL : DIE;
    }
    playBodyAnimation(p->body, pose, BLEND);
}

void beginPlayerDeath(s32 cause) {
    Player* p = D_8007A7A8;
    D_800B7790->touched = NULL;
    p->dead = 1;
    setPlayerHealthAndDisplay(0);
    combatStats.deaths++;
    setFallbackMusicTrack(-1);
    setPriorityMusicTrack(131);
    p->moves = 0;
    p->state = STATE_DEATH;
    p->death = cause;
    p->body->flags &= ~2;
    if (cause == DEATH_FAILED) {
        playBodyAnimation(p->body, MISSION_FAILED, BLEND);
        return;
    }
    if (cause < DEATH_HEALTH || cause > DEATH_PIECES) return;
    playCustomSoundEffect(0, D_8007A718[p->who], NULL, NULL, SND_FIXED | 4);
    if (cause == DEATH_PIECES) {
        toggleSkeletonBreakup(p->body->skeleton);
        p->deathTime = 8192;
        playCustomSoundEffect(0, D_8007A728[p->who], NULL, &p->at.x, SND_FIXED | 4);
    } else if (cause != DEATH_DEPTH) {
        playDeathPose(p);
    }
}

void updatePlayerDeath(void) {
    enum { LEVEL_LOST = 5 };
    Player* p = D_8007A7A8;
    p->at.z += p->hero.under.distance;
    if (p->deathTime > 0) p->deathTime -= p->time;
    switch (p->death) {
    case DEATH_FAILED:
        if (marked(p, MARK_ENDED)) p->death = DEATH_OVER;
        return;
    case DEATH_HEALTH:
    case DEATH_FALL:
        if (!marked(p, MARK_ENDED)) return;
        break;
    case DEATH_PIECES:
        if (p->deathTime > 0) return;
        break;
    case DEATH_DEPTH:
        break;
    default:
        return;
    }
    D_800B6AD8 = LEVEL_LOST;
    p->death = DEATH_OVER;
}

s32 computeShortestAngleDelta(s32 from, s32 to);

void planPlayerMoveToPose(SVec* at, s32 heading, s32 duration) {
    Player* p = D_8007A7A8;
    copyPosition(&p->goal, at);
    s32 fraction = p->time * 4096 / duration;
    // Narrow the deltas to the stored vector width before scaling.
    p->goalStep.x = at->x - p->at.x;
    p->goalStep.y = at->y - p->at.y;
    p->goalStep.x = p->goalStep.x * fraction >> 12;
    p->goalStep.y = p->goalStep.y * fraction >> 12;
    p->goalAngle = heading;
    p->goalAngleStep = computeShortestAngleDelta(p->around, heading) * fraction >> 12;
}

void advancePlayerMoveToPose(void) {
    Player* p = D_8007A7A8;
    s32 dx = p->goal.x - p->at.x, dy = p->goal.y - p->at.y;
    s32 distanceSquared = dx * dx + dy * dy;
    s32 stepSquared = p->goalStep.x * p->goalStep.x + p->goalStep.y * p->goalStep.y;
    if (stepSquared >= ABS(distanceSquared)) {
        p->at.x = p->goal.x;
        p->at.y = p->goal.y;
    } else {
        p->at.x += p->goalStep.x;
        p->at.y += p->goalStep.y;
    }
    s32 remaining = p->goalAngle - p->around;
    if (ABS(p->goalAngleStep) >= ABS(remaining)) p->around = p->goalAngle;
    else p->around += p->goalAngleStep;
    p->angles.y = p->around;
}

enum { GUN_PIVOT = 24, GUN_SEAT, FIRST_BARREL, SECOND_BARREL };
void suspendActor(Actor* actor);
void restorePreviousActorState(Actor* actor);
Actor* getActorBySpawnIndex(s32 index);
s32 setBoneRotationOffsetY(Body* body, u32 bone, s32 angle);
s32 setBoneRotationOffsetX(Body* body, u32 bone, s32 angle);

void mountPlayerTripodGun(Body* gun) {
    Player* p = D_8007A7A8;
    p->gun = gun;
    p->state = STATE_TRIPOD_GUN;
    p->gunWait = 4096;
    p->moves = p->gunShotWait = p->gunUp = p->gunAround = 0;
    p->gunAngle = gun->angles.y;
    p->gunBone = findBodyBoneByKind(gun, GUN_PIVOT);
    configureLevelCamera(PLAYER_CAMERA, 0, &D_8007A248, &D_8007A250);
    overrideLevelCamera(PLAYER_CAMERA);
    suspendActor(gun->actor);
    p->gunActor = gun->actor->number;
    SVec seat;
    getBoneBoundingSphere(gun, findBodyBoneByKind(gun, GUN_SEAT), &seat);
    planPlayerMoveToPose(&seat, gun->angles.y, 2048);
    playBodyAnimation(p->body, TAKE_GUN, BLEND);
}

void fireMountedBarrel(SVec *muzzle, s32 up, s32 around) {
    enum { TRIPOD_SHOT = 22 };
    fireShot(TRIPOD_SHOT, muzzle, up, around, BODY_PLAYER);
}

static void fireTripodBarrel(Player* p, s32 kind) {
    SVec muzzle;
    getBoneBoundingSphere(p->gun, findBodyBoneByKind(p->gun, kind), &muzzle);
    fireMountedBarrel(&muzzle, p->gunUp, p->gunAround + p->gunAngle);
}

static void aimTripodAxis(Player* p, s32 axis, s32* angle) {
    s32 stick = readStickAxis(axis);
    s32 turn = (stick * p->time >> 12) * 71 >> 10;
    if (axis == 2) turn = -turn;
    // One step of overshoot is allowed at either stop.
    if ((turn < 0 && *angle >= -454) || (turn > 0 && *angle <= 454)) *angle += turn;
}

static void clearMotion(SVec* v) {
    v->x = v->y = v->z = 0;
}

void updatePlayerTripodGun(void) {
    Player* p = D_8007A7A8;
    if (!p->gun) p->gun = getActorBySpawnIndex(p->gunActor)->body;
    if (p->body->anim == TAKE_GUN) {
        advancePlayerMoveToPose();
        if (marked(p, MARK_ENDED)) playBodyAnimation(p->body, GUN_IDLE, BLEND);
    }
    // Both shots use last frame's aim. Sample the two axes only after firing.
    if (p->gunShotWait > 0) p->gunShotWait -= p->time;
    else if (D_80086814 & ACTION_ATTACK) {
        fireTripodBarrel(p, SECOND_BARREL);
        fireTripodBarrel(p, FIRST_BARREL);
        p->gunShotWait = ((rand() & 4095) * 614 >> 12) + 409;
    }
    aimTripodAxis(p, 1, &p->gunAround);
    aimTripodAxis(p, 2, &p->gunUp);
    setBoneRotationOffsetY(p->gun, p->gunBone, p->gunAround);
    setBoneRotationOffsetX(p->gun, p->gunBone, p->gunUp);
    if (((D_80086814 & ACTION_USE) || D_800B2F10->health <= 0) && p->gunWait <= 0) {
        restorePreviousActorState(p->gun->actor);
        clearLevelCameraOverride();
        p->gunWait = 4096;
        clearMotion(&p->pushed);
        enterPlayerStandState();
    }
}

// Script takeover and return.
void setPlayerSaberBladeLength(s32 length);
s32 disableChildBones(Body* body, u32 bone);
s32 enableBodyBone(Body* body, u32 bone);

s32 tryGiveScriptControlOfPlayer(void) {
    Player* p = D_8007A7A8;
    if (!p->body || p->mode == PLAYER_WAITS || p->mode == PLAYER_FADES) return 0;
    if (p->state == STATE_SABRE_ATTACK || p->state == STATE_PANAKA_ATTACK) {
        finishMelee();
        playBodyAnimation(p->body, p->anims->walks, IMMEDIATE);
    } else if (p->state != STATE_STAND) {
        return 0;
    }
    if (p->action) return 0;
    p->modeBefore = p->mode;
    p->mode = PLAYER_WAITS;
    p->saber = -1;
    return 1;
}

static void resumeScriptedWeapon(Player* p) {
    if (p->saber == 0 && p->weapon == WEAPON_SABER) {
        p->nextWeapon = 0;
        equipPendingPlayerWeapon();
    } else if (p->saber == 1) {
        p->nextWeapon = WEAPON_SABER;
        equipPendingPlayerWeapon();
        p->bladeOut = 4096;
        setPlayerSaberBladeLength(4096);
    }
}

s32 restorePlayerControlAfterScript(void) {
    Player* p = D_8007A7A8;
    Body* body = p->body;
    if (!body) return 0;
    p->mode = p->modeBefore;
    clearMotion(&p->step);
    clearMotion(&p->carried);
    p->speed = 0;
    p->at.x = body->x;
    p->at.y = body->y;
    p->at.z = body->z;
    p->angles = body->angles;
    p->around = p->angles.y;
    body->flags |= 2 | BODY_THERE;
    body->actor = NULL;
    if (IS_JEDI(p)) resumeScriptedWeapon(p);
    return 1;
}

void extinguishScriptedPlayerSaber(void) {
    Player* p = D_8007A7A8;
    if (!p->saber) return;
    disableChildBones(p->body, p->handBone);
    if (p->weapon == WEAPON_SABER) playNonPositionalSound(0x8137, 0x200);
    p->saber = 0;
}

void igniteScriptedPlayerSaber(void) {
    Player* p = D_8007A7A8;
    if (p->saber == 1) return;
    disableChildBones(p->body, p->handBone);
    enableBodyBone(p->body, findBodyBoneByKind(p->body, 8));
    if (p->weapon != WEAPON_SABER) playNonPositionalSound(0x8138, 0);
    setPlayerSaberBladeLength(4096);
    p->saber = 1;
}

void resetPlayerHeroAtPosition(SVec* at) {
    Player* p = D_8007A7A8;
    fillMemoryBytes(&p->hero, 0, sizeof p->hero);
    copyPosition(&p->at, at);
}

void setPlayerPositionAndHeading(SVec* at, s32 heading) {
    Player* p = D_8007A7A8;
    copyPosition(&p->at, at);
    p->around = heading;
    resetPlayerHeroAtPosition(at);
    p->angles.y = heading;
    // Preserve the pending destination on the body for this frame.
    Body* body = p->body;
    body->lastX = body->x;
    body->lastY = body->y;
    body->lastZ = body->z;
    body->x = p->to.x;
    body->y = p->to.y;
    body->z = p->to.z;
    copyPosition(&body->lastAngles, &body->angles);
    copyPosition(&body->angles, &p->angles);
}

Hero* getPlayerHero(void) {
    return &D_8007A7A8->hero;
}

s32 getPlayerForcePushStrength(void) {
    return D_8007A7A8->pushForce;
}

// Dialogue ownership and speech. Selection and timing run in dialogue_tick.h.
u32 strlen(const char* text);
void beginPlayerSpeech(s32 speech);
void startSpeechStream(s32 id, s32* completion);

s32 claimDialogInput(s32 priority) {
    int acquired = D_8007AAD0 == 0;
    if (acquired) D_8007774C = INPUT_TALK;
    if (priority > D_8007AAD0) D_8007AAD0 = priority;
    return acquired;
}

s32 releaseDialogInput(s32 priority) {
    if (D_8007AAD0 <= 0 || priority < D_8007AAD0) return 0;
    D_8007AAD0 = D_8007774C = 0;
    return 1;
}

s32 hasDialogInputPriority(s32 priority) {
    return D_8007AAD0 >= priority;
}

void resetDialogState(s32 clearSpeech) {
    Talk* talk = &D_800B84F4;
    // The wait spans consecutive lines; only clear answers from this question.
    for (s32 i = 0; i < talk->count; ++i) talk->answers[i].taken = 0;
    talk->count = talk->at = 0;
    talk->with = NULL;
    talk->chosen = -1;
    talk->time = talk->unk1C = talk->blink = 0;
    talk->answersAt = talk->answersNow = 0;
    talk->color = ANSWER_1;
    talk->answerHandled = talk->asks = 0;
    if (!clearSpeech) return;
    talk->speech = talk->answerSpeech = talk->said = -1;
    talk->down = 0;
    talk->end = D_8009A9A0->time;
}

void endDialog(s32 keepSpeech) {
    if (keepSpeech) D_8007774C = 0;
    if (releaseDialogInput(1) && D_800B84F4.asks) clearLevelCameraOverride();
    resetDialogState(!keepSpeech);
    D_800B84F4.on = 0;
}

s32 tryPrepareDialogForSpeaker(void* speaker, s32 camera) {
    enum { ANY_CAMERA = 999 };
    Talk* talk = &D_800B84F4;
    if (D_80077B34.speechOn && !talk->asks && talk->speech < 0) endDialog(0);
    if (talk->on && camera != ANY_CAMERA && talk->with && talk->with != speaker) return 0;
    talk->with = NULL;
    return 1;
}

s32 isDialogLineActive(void) {
    Talk* talk = &D_800B84F4;
    return D_80077B34.speechOn ? talk->speech >= 0 : D_8009A9A0->time < talk->end;
}

s32 isPlayerDialogAnswerActive(void) {
    Talk* talk = &D_800B84F4;
    if (D_80077B34.speechOn) return talk->answerSpeech >= 0;
    return talk->time > 0 && talk->time < 2048;
}

void playDialogSpeechIfChanged(s32 text, s32 answer) {
    Talk* talk = &D_800B84F4;
    if (!D_80077B34.speechOn || talk->said == text) return;
    TalkText* line = &TALK_TEXTS[text];
    if (!line) return;
    talk->said = text;
    talk->speech = -1;
    s32* completion = &talk->speech;
    if (answer == 1) {
        completion = &talk->answerSpeech;
        *completion = -1;
        beginPlayerSpeech(0);
    }
    startSpeechStream(line->speech, completion);
}

s32 beginOrRefreshDialogLine(void* speaker, s32 camera, s32 text, s32 unused) {
    (void)unused;
    Talk* talk = &D_800B84F4;
    // Count the line-count byte too, preserving the original 32-bit wrap.
    s32 readingTime = ((unsigned)strlen((char*)TALK_TEXT(text)) << 12) * 204 >> 12;
    int fresh = talk->with != speaker || talk->answerHandled;
    if (fresh) {
        resetDialogState(0);
        talk->with = speaker;
        playDialogSpeechIfChanged(text, 0);
        if (camera >= 0) overrideLevelCamera(camera);
        talk->on = 1;
        talk->answersAt = D_8009A9A0->time + readingTime;
    }
    talk->count = 0;
    talk->text = text;
    talk->end = D_8009A9A0->time + (readingTime < 8192 ? 8192 : readingTime);
    return fresh;
}
