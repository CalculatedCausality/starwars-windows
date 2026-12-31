// Actor interpreter and frame loop adapted from actor1.c.
// Copyright 2026 esp-cpp, MIT; see ../LICENSE.
#include "game.h"
#include "actor.h"
#include "shot.h"
#include "talk.h"
#include "task.h"
#include "gameplay.h"

extern List *D_8007A144;
extern s32 D_8007A148, D_800B7804, D_800B8210, D_800B820C;
extern s32 D_800B6AD8, D_800B6AE8, D_8007A1B8;
extern Body *D_8007A1BC;
extern u8 D_800B7D0C[1250];
extern s16 D_800B77FC;
extern s32 D_800B8234, D_800B7824, D_800B7800, D_800B7818;
extern Actor *D_800B7820;

void *firstListItem(List *);
void *nextListItem(List *);
Actor *createActorFromSpawn(Spawn *, s32, s32);
Actor *getActorBySpawnIndex(s32);
void despawnActor(Actor *, s32);
void spawnNearbyActors(void);
void restoreExpiredActorVariables(void);
void advanceActivatePressBuffer(void);
void resetActorDebugSelection(void);
void trackNearestActorForDebug(Actor *);
void selectActorForDebug(Actor *);
void inspectSelectedActorStub(void);
void inspectSharedActorVariablesStub(void);
Body *getTargetablePlayerBody(void);
s32 tryGiveScriptControlOfPlayer(void);
void bindActorToPlayerBody(Actor *);
void setPlayerPositionAndHeading(SVec *, s32);
void overrideLevelCamera(s32);
void clearLevelCameraOverride(void);
void setCinematicLetterbox(s32);

s32 findBodyAnimationByKind(Body *, s32);
AnimTrack *getBodyAnimationTrack(Body *, s32);
s32 playBodyAnimation(Body *, s32, s32);
s32 playBodyOverlayAnimation(Body *, s32, s32);
void setBodyBoneVisibility(Body *, s32, s32);
void handleActorBoneCommandStub(void);
void toggleSkeletonBreakup(Skeleton *);
s32 getBoneBoundingSphere(Body *, s32, SVec *);
void spawnTriggeredEffect(SVec *, s32);
s32 checkActorArrival(Actor *, s16 *, s32);
s32 shouldActorTrackSoundChannel(s32);

void findGroundFaceAtPoint(SVec *, FaceHit *);
void setBodyTarget(Body *, Body *);
s32 resolveBodyMovementCollisions(Body *, SVec *);
s32 resolveActorWallCollision(Actor *, SVec *);
s32 canActorTraverseGround(Actor *, SVec *);
void adjustActorAltitudeAndLean(Actor *, SVec *, SVec *);
void handleDeadActorMovementStub(void);
void groundActorOrStartFall(Actor *, SVec *);
s32 updateActorFall(Actor *, s32);
s32 stepActorTurn(Actor *, s32);
s32 ratan2(s32, s32);
s32 computeShortestAngleDelta(s32, s32);
void setActorWaypoint(Actor *, s32);
s32 moveActorTowardGoal(Actor *, s32, s32, s32);
s32 advanceActorScriptAnimation(Actor *, s32);
s32 checkActorTargetDistance(Actor *, s32, s32, s32);
s32 checkActorViewCone(Actor *, s32, s32, s32);
s32 resolveActorTarget(Actor *, SVec *, s32);
s32 hasActorLineOfSight(Actor *, s32);

void aimAndFireActorWeapon(Actor *, s32, s32, s32, s32);
s32 updateActorMeleeStrike(Actor *, s32, s32, s32, s32);
void clearActorMeleeHitbox(Actor *);
void finishActorDefenseIfReady(Actor *);
s32 updateActorSidestep(Actor *, s32, s32);
s32 updateActorJump(Actor *, s32, s32, s32);
s32 checkActorHostileShotDistance(Actor *, s32, s32);
s32 tryActorTouchAttack(Actor *, s32, s32, s32, s32, s32);
s32 isBodyShocked(Body *);
void endActorShock(Actor *);
void updateShockedActor(Actor *);

s32 compareActorAttributes(s32, s32, s32);
s32 compareActorScriptValues(s32, s32, s32);
void modifyActorScriptVariable(s16 *, s32, s32);
void setSharedActorVariable(s32, s32);
s32 checkSharedActorVariable(s32, s32);
void setTemporaryActorVariable(s32, s32, s32);
s32 evaluateActorScriptCondition(Actor *, s32, s32);
void markActorLevelPart(Actor *, s32, s32);
void setActorFaceGroupFlag(Actor *, s32, s32);
void setActorTriggerEnabled(Actor *, s32, s32);
void setActorSoundEmitterEnabled(Actor *, s32, s32);

extern Script nativeSpiderScript, nativeDrillScript;
void drillAct(Actor *);
int drillRespond(Actor *, int, int);
int battleRifleBreaks(Actor *);
void steerSquad(Actor *);

enum { DYING = 1, HIT = 2, THROWN = 3, LANDING = 5, BLEND = 4, PLAYING = 2 };

static s32 animEnded(Actor *a) {
    return getBodyAnimationTrack(a->body, 0)->marks & MARK_ENDED;
}

static void moveBody(Body *body, Actor *a) {
    body->lastX = body->x;
    body->lastY = body->y;
    body->lastZ = body->z;
    body->x = a->at.x;
    body->y = a->at.y;
    body->z = a->at.z;
}

// SVec.pad can belong to the surrounding record. Copy only the three axes.
static void copyAxes(SVec *dest, SVec src) {
    dest->x = src.x;
    dest->y = src.y;
    dest->z = src.z;
}

static void turnBody(Body *body, Actor *a) {
    copyAxes(&body->lastAngles, body->angles);
    copyAxes(&body->angles, a->lean);
}

static void scaleAxes(SVec *v, s32 factor) {
    v->x = v->x * factor >> 12;
    v->y = v->y * factor >> 12;
    v->z = v->z * factor >> 12;
}

// Push thresholds use individually truncated products.
static s32 pushEnergy(SVec v) {
    return (v.x * v.x >> 12) + (v.y * v.y >> 12) + (v.z * v.z >> 12);
}

s32 updateThrownActorMomentum(Actor *a) {
    s32 flying = a->health > 0 && a->under.distance != FAR_AWAY;
    SVec push = a->body->push;
    a->v.x += push.x;
    a->v.y += push.y;
    a->v.z += push.z;
    scaleAxes(&push, 3481);
    s32 clip = findBodyAnimationByKind(a->body, THROWN);
    if (clip && a->anim == clip && animEnded(a)) flying = 0;
    if (pushEnergy(push) < 20) {
        push.x = push.y = push.z = 0;
        if (!clip) flying = 0;
    }
    a->body->push = push;
    return flying;
}

static s32 turnsBack(s32 angle, s32 limit) {
    if (angle > 2048) angle -= 4096;
    if (angle > limit) return angle - limit;
    if (angle < -limit) return angle + limit;
    return angle >> 1;
}

static void relaxPose(Actor *a) {
    Skeleton *rig = a->body->skeleton;
    Model *model = skeletonModel(rig);
    for (int i = 0; i < model->boneCount; ++i) {
        SVec *offset = &rig->rotationOffsets[i];
        if (!(offset->x | offset->y)) continue;
        if (offset->y) offset->y = turnsBack(offset->y, a->turnSpeed);
        if (offset->x) offset->x = turnsBack(offset->x, a->turnSpeed);
    }
}

static void followFloor(Actor *a) {
    if (a->moves >= 2 && (a->moves & 1)) return;
    FaceHit *floor = &a->under;
    if (!(floor->face && (contactFace(floor->face)->flags & FACE_MOVES)) &&
        !(a->v.x | a->v.y | a->v.z) && !D_800B6AE8 && (a->flags & ACTOR_STANDS)) return;
    s32 platform = floor->thing;
    SVec before = floor->corner;
    findGroundFaceAtPoint(&a->at, floor);
    if (platform && platform == floor->thing) {
        a->at.x += floor->corner.x - before.x;
        a->at.y += floor->corner.y - before.y;
        a->at.z += floor->corner.z - before.z;
        moveBody(a->body, a);
    }
    a->flags |= ACTOR_STANDS;
}

static void carryVelocity(Actor *a) {
    SVec *v = &a->v;
    if (a->flags & (ACTOR_PUSHED | ACTOR_SLIDES)) {
        s32 drag = 2730;
        if (a->weight > 256) {
            s32 mass = (s32)((u32)a->weight * 3 << 12) >> 12;
            drag = (mass - 256) * 4096 / mass;
        }
        a->body->push = *v;
        scaleAxes(v, drag);
        if (a->flags & ACTOR_PUSHED) {
            a->flags &= ~ACTOR_PUSHED;
            if (v->x * v->x + v->y * v->y + v->z * v->z < 2) v->x = v->y = v->z = 0;
        }
    } else if (a->flags & (ACTOR_FALLING | ACTOR_JUMPING)) {
        v->x = v->x * 3891 >> 12;
        v->y = v->y * 3891 >> 12;
    } else {
        v->x = v->y = v->z = 0;
    }
}

void prepareActorFrame(Actor *a) {
    D_8007A1B8 = -1;
    D_8007A1BC = NULL;
    a->body->bumps = 1;
    a->time += D_800B7780;
    ++a->frames;
    if (a->flags & ACTOR_PICTURE) return;
    relaxPose(a);
    updateActorGroundLighting(&a->at, &a->under, D_800792FC[D_800B6AD4][1]);
    followFloor(a);
    if (a->flags & ACTOR_OPENS) {
        triggerMoversFromGroundFace(&a->under.face);
        a->flags &= ~ACTOR_STANDS;
    }
    if (a->flags & ACTOR_DEFENDS) finishActorDefenseIfReady(a);
    carryVelocity(a);
    a->walks = a->body->unk3C = 0;
    setBodyTarget(a->body, NULL);
}

// Wall and ground probes can move the actor themselves. A rejected probe
// rolls back position, while leaving contact state for subsequent attempts.
static s32 probeStep(Actor *a, Body *body, SVec *to, int detour) {
    SVec before = a->at;
    s32 contact = resolveActorWallCollision(a, to);
    if (body->bumps && (detour || (a->moves < 2 && !(a->flags & ACTOR_JUMPING))) &&
        !canActorTraverseGround(a, to)) body->bumps = 0;
    if (!body->bumps) copyAxes(&a->at, before);
    return contact;
}

static void goRound(Actor *a, SVec *to, s32 contact) {
    Body *body = a->body;
    s32 heading = a->roundAngle;
    if (contact || !body->bumps) {
        s32 remaining = computeShortestAngleDelta(heading, a->angle);
        if (ABS(remaining) < 113) {
            if (heading > 8192) a->roundStep = -512;
            if (heading < -8192) a->roundStep = 512;
            s32 vx, vy;
            for (int attempt = 0; attempt < 9; ++attempt) {
                heading += a->roundStep;
                s32 sine = lookupFixedSine(heading);
                s32 cosine = lookupFixedCosine(heading);
                vx = -sine * a->speed >> 12;
                vy = cosine * a->speed >> 12;
                to->x = a->at.x + (vx * D_800B7780 >> 12);
                to->y = a->at.y + (vy * D_800B7780 >> 12);
                if (body->bumps && !(a->flags & ACTOR_THROUGH)) resolveBodyMovementCollisions(body, to);
                if (!body->bumps) {
                    body->bumps = 1;
                    probeStep(a, body, to, 1);
                } else if (a->unkE4 >= 11) {
                    a->unkE4 = 0;
                } else {
                    copyAxes(&a->at, *to);
                    break;
                }
            }
            a->v.x = vx;
            a->v.y = vy;
        }
        a->roundAngle = heading;
    }
    a->angleTo = heading;
}

static void blockedMovement(Actor *a, SVec *to) {
    if (a->state == ACTOR_FALLS) {
        a->at.z = to->z;
        a->v.x = -a->v.x >> 1;
        a->v.y = -a->v.y >> 1;
        return;
    }
    if (!a->walks || (a->moves >= 2 && a->moves <= 5) || a->goesRound ||
        (a->flags & ACTOR_NOT_ROUND) || ++a->stuck <= 10) return;
    a->goesRound = 1;
    a->stuck = 0;
    // Preserve the original wrapped whole-turn offset used to choose the search direction.
    s32 scaled = (u32)a->angleTo << 12;
    a->roundAngle = (u32)(scaled / 512 >> 12) << 21;
    a->roundStep = 512;
}

static void moveActor(Actor *a) {
    Body *body = a->body;
    s32 contact = 0;
    if (a->state == ACTOR_DEAD) handleDeadActorMovementStub();
    SVec to = a->at;
    if (a->v.x | a->v.y | a->v.z) {
        // Airborne scripts always advance by 17/512 second.
        s32 dt = a->flags & (ACTOR_FALLING | ACTOR_JUMPING) ? 136 : D_800B7780;
        to.x += a->v.x * dt >> 12;
        to.y += a->v.y * dt >> 12;
        to.z += a->v.z * dt >> 12;
        if (!(a->moves & 1)) {
            if (body->bumps) {
                if (!(a->flags & (ACTOR_FALLING | ACTOR_JUMPING | ACTOR_THROUGH)))
                    contact = resolveBodyMovementCollisions(body, &to);
                if (a->unkE4 >= 8) body->bumps = 0;
            }
            contact |= probeStep(a, body, &to, 0);
        }
        if (a->moves >= 2) adjustActorAltitudeAndLean(a, &to, &a->to);
        if ((a->flags & ACTOR_FLIES) && (contact || !body->bumps)) {
            s32 energy = pushEnergy(body->push);
            a->health -= (energy >= 26) + (energy >= 129);
            scaleAxes(&body->push, -3891);
        }
        if (body->bumps) copyAxes(&a->at, to);
        else blockedMovement(a, &to);
    }
    if (!a->walks) a->flags &= ~(ACTOR_WAY_ROUND | ACTOR_WAY_FREE);
    if (a->goesRound) goRound(a, &to, contact);
    if (!(a->flags & (ACTOR_FALLING | ACTOR_JUMPING))) groundActorOrStartFall(a, &a->at);
}

void applyActorMovementAndAnimation(Actor *a) {
    if (!(a->flags & ACTOR_PICTURE)) {
        steerSquad(a);
        moveActor(a);
    }
    if (a->animNext != a->anim) {
        if (a->animNext > a->body->kind->animCount) {
            selectActorForDebug(a);
            a->animNext = 0;
        }
        playBodyAnimation(a->body, a->animNext, BLEND);
        a->anim = a->animNext;
    }
    if (a->angle != a->angleTo) {
        a->angle = stepActorTurn(a, a->angleTo);
        if (a->animTurns && !a->body->anim) playBodyAnimation(a->body, a->animTurns, BLEND);
    } else if (a->animTurns && a->body->anim == a->animTurns) {
        playBodyAnimation(a->body, 0, BLEND);
    }
    a->lean.y = a->angle;
    turnBody(a->body, a);
    moveBody(a->body, a);
}

// Low seven bits in the level's ScriptStep.what. Labels and the reserved
// opcode 71 have no executable handler. Only the short form of END halts.
enum {
    SET_LABEL = 2, GO, ANIMATE, NEAR_TARGET, SEES, DEAD_ONCE, POP_LABEL, TO_LABEL, END,
    NOTHING = 11, SET_VAR, DECREMENT, INCREMENT, COMPARE, CHOOSE, CHOICE, SET_SHARED,
    TEST_SHARED, TEMP_SHARED,
    SHOOT = 21, STRIKE, STRIKE_OTHER, DEFEND, SIDESTEP, JUMP, DIE, WAS_HIT, HEALTH,
    CLEAR_LINE, SHOT_NEAR,
    SPEED = 32, MOVES, WEIGHT, SET_KIND, TEST_KIND, TURN_SPEED, WAYPOINT, SET_HEALTH,
    SIZE_BODY, BONE, EFFECT, FLAG,
    PART = 44, FACES, TRIGGER, EMITTER, TIMER, TEST_TIME, SOUND, CALCULATE, OVERLAY,
    OVERLAY_ENDED, SPECIAL, TOUCH,
    TALK = 56, ANSWER, END_TALK, SAY, SET_DONE, DONE, CAMERA, CONDITION, SCENE, ACT,
    MAKE, PART_ON, PART_OFF, FACES_ON, FACES_OFF,
    DONE_ON = 72, DONE_OFF, SIGHT
};
enum { REMOVE = 0, BREAK = 2, FINAL_SHOT, EXPLODE, CORPSE, SHATTER, KEEP_BODY };

// Target IDs and certain angles are passed in the high half of an ABI word.
static s32 packed(s16 value) {
    return (u32)(u16)value << 16;
}

static int opcode(ScriptStep *step) {
    return step->what & 0x7f;
}

static ScriptStep *otherStep(Actor *a, ScriptStep *step) {
    if (!step->other || step->other == STEP_NONE) return NULL;
    ScriptStep *next = step + step->other;
    D_800B8234 = a->stepNumber;
    a->stepNumber = next - a->script->steps;
    return next;
}

static void setLabel(Actor *a, s32 label) {
    if (a->label != label) {
        a->labels[2] = a->labels[1];
        a->labels[1] = a->labels[0];
        a->labels[0] = a->label;
        a->label = label;
        a->flags &= ~(ACTOR_JUMPING | ACTOR_FALLING | ACTOR_WAY_ROUND);
    }
    a->frames = 0;
}

static s32 choose(Actor *a, ScriptStep *step, s32 mode) {
    // Both passes update the last jump even if there is no match. Random
    // and sequential choices share their cursor across users of the script.
    int count = 0;
    for (ScriptStep *p = step + 1; p && opcode(p) == CHOICE; p = otherStep(a, p)) ++count;
    s32 index = -1;
    if (mode < 5) {
        otherStep(a, step);
    } else if (mode == 5) {
        index = 0;
        if (count > 1) {
            do index = rand() % count; while (index == step->other);
        }
        step->other = index;
    } else if (mode == 6) {
        index = step->other < count ? step->other : 0;
        step->other = index + 1;
    }
    ScriptStep *p = step + 1;
    for (int i = 0; i < count; ++i) {
        if (i == index || ((u32)mode < 5 && p->data == a->vars[mode])) {
            a->step = p;
            return 1;
        }
        p = otherStep(a, p);
    }
    return 0;
}

static s32 facesPlayer(Actor *a) {
    SVec player;
    if (!resolveActorTarget(a, &player, 0)) return 0;
    s32 yaw = ratan2(a->at.x - player.x, player.y - a->at.y);
    s32 delta = computeShortestAngleDelta(yaw, a->lean.y);
    if (ABS(delta) > (a->sight >> 1)) return 0;
    delta = computeShortestAngleDelta(yaw + 2048, getTargetablePlayerBody()->angles.y);
    return ABS(delta) < 399 && ABS(player.z - a->at.z) <= 256 &&
           ABS(player.x - a->at.x) <= 512 && ABS(player.y - a->at.y) <= 512;
}

// An unanswered prompt suspends this frame with the current step intact.
// An unavailable speaker or a line without answers takes the failure branch.
static s32 talk(Actor *a, ScriptStep *step, s16 *args, int *suspend) {
    if (D_800B6AD8 != PLAYING) return 0;
    if (dialogueActiveForScripts && hasDialogInputPriority(1) && D_800B84F4.with != a->body) return 0;
    if (!hasDialogInputPriority(1)) {
        if (!facesPlayer(a)) return 0;
        claimDialogInput(1);
    }
    if (isPlayerDialogAnswerActive() || D_800B7804) {
        extendDialogTimeout();
        *suspend = 1;
        return 0;
    }
    a->text = args[2];
    beginOrRefreshDialogLine(a->body, args[0], args[2], 0);
    int offered = 0, chosen = 0;
    for (ScriptStep *p = step + 1; p && opcode(p) == ANSWER; p = otherStep(a, p)) {
        offered = 1;
        addDialogAnswer(p->data);
        if (wasDialogAnswerChosen(p->data)) {
            markDialogAnswerHandled(a->body);
            a->step = p;
            chosen = 1;
        }
    }
    a->animNext = args[1];
    if (!isDialogLineActive()) a->animNext = 0;
    *suspend = offered && !chosen;
    return chosen;
}

void playActorBoneEffect(Actor *a, s32 effect, s32 unused, s32 bone) {
    static SVec position; // Sound sources may retain this address.
    (void)unused;
    getBoneBoundingSphere(a->body, bone, &position);
    spawnTriggeredEffect(&position, effect);
}

static void startSound(Actor *a, s32 sound, s32 range) {
    if (sound <= 0 || sound >= D_8009A9A0->soundCount) return;
    if (sound == a->soundNumber && a->sound >= 0) return;
    // Negative arrival results still allow playback.
    if (!checkActorArrival(a, D_8007A08C->at, range)) return;
    s16 *channel = &D_800B77FC;
    if (shouldActorTrackSoundChannel(sound)) {
        if (a->sound >= 0) return;
        channel = &a->sound;
    }
    a->soundNumber = sound;
    playActorLevelSound(sound, channel, &a->at.x);
}

static void disableContact(Actor *a) {
    a->body->what = 0;
    a->body->flags &= ~2;
}

static void die(Actor *a, s32 mode) {
    static SVec blast;
    if (mode != KEEP_BODY) disableContact(a);
    clearActorMeleeHitbox(a);
    switch (mode) {
    case BREAK:
    case SHATTER:
    case CORPSE:
        if (mode != CORPSE) toggleSkeletonBreakup(a->body->skeleton);
        a->state = ACTOR_DEAD;
        a->time = mode == CORPSE ? 0 : 0xa0000;
        despawnActor(a, 14);
        return;
    case FINAL_SHOT:
        fireShot(SHOT_36, &a->at, 0, 0, a->what);
        break;
    case EXPLODE:
        copyAxes(&blast, a->at);
        // The two vertical draws straddle the lateral draw. Y stays fixed.
        blast.z += 51 + ((rand() & 4095) * 51 >> 11);
        blast.x += 25 - ((rand() & 4095) * 51 >> 12);
        blast.z += 25 - ((rand() & 4095) * 51 >> 12);
        fireShot(SHOT_EXPLOSION_MIDDLE, &blast, 384, 0, a->what);
        break;
    case REMOVE:
        break;
    default:
        a->stateBefore = mode == KEEP_BODY ? 2 : 1;
        return;
    }
    a->state = ACTOR_GOES;
}

static int acknowledgeDeath(Actor *a) {
    if (a->health > 0 || a->unk11F) return 0;
    a->unk11C = a->unk11D = 0;
    a->unk11F = 1;
    return 1;
}

static void runSpiderPatrol(Actor *a) {
    enum { DEPLOY, ADVANCE, GUARD, DESTROYED };
    enum { UNFOLD = 1, FIRE, WALK, LEFT, RIGHT, READY = 8 };
    if (a->health <= 0) {
        if (acknowledgeDeath(a)) {
            setLabel(a, DESTROYED);
            startSound(a, D_800B6AD4 ? 52 : 247, 105);
            playActorBoneEffect(a, 20, 1, 1);
        } else if (a->frames >= 14) {
            die(a, SHATTER);
        }
        return;
    }
    if (a->label == DEPLOY) {
        a->body->radius = 168;
        a->animNext = UNFOLD;
        if (advanceActorScriptAnimation(a, 0)) setLabel(a, ADVANCE);
        return;
    }
    if (a->label == ADVANCE) {
        a->walks = 1;
        if (a->frames < 65 && !moveActorTowardGoal(a, packed(1), WALK, 15)) return;
        setLabel(a, GUARD);
    }
    Body *player = getTargetablePlayerBody();
    if (!player || D_800B6AD8 != PLAYING || ABS(player->z - a->at.z) > 288 ||
        hasDialogInputPriority(1) || !checkActorTargetDistance(a, 0, 2, 1920) ||
        !hasActorLineOfSight(a, 0)) {
        a->vars[0] = 0;
        a->animNext = READY;
        return;
    }
    s32 yaw = ratan2(a->at.x - player->x, player->y - a->at.y);
    s32 delta = computeShortestAngleDelta(a->angle, yaw);
    if (ABS(delta) > 341) {
        a->vars[0] = 0;
        a->angleTo = yaw;
        a->animNext = delta > 0 ? LEFT : RIGHT;
    } else if (a->vars[0] < 8) {
        ++a->vars[0];
        a->animNext = READY;
    } else {
        aimAndFireActorWeapon(a, 8, 0, 0, FIRE);
    }
}

static int attackPaused(Actor *a, int target) {
    if (target || !hasDialogInputPriority(1)) return 0;
    a->animNext = a->frames = 0;
    return 1;
}

static s32 strike(Actor *a, s16 *args, int hand) {
    if (attackPaused(a, args[0])) return 0;
    if (a->unk11E) {
        a->unk11E = 0;
        if (a->frames >= 2) {
            clearActorMeleeHitbox(a);
            setLabel(a, args[3]);
            return 0;
        }
    }
    a->body->unk3C = args[4] + 1;
    return updateActorMeleeStrike(a, packed(args[0]), args[1], args[2], a->bones[hand]);
}

static int consumeHit(Actor *a, int source) {
    if (source == 2) return isBodyShocked(a->body) != 0;
    if (source == 1) {
        a->flags |= ACTOR_KNOWS_FORCE;
        if (a->unk11D != 1) return 0;
        a->unk11D = 0;
    } else {
        a->flags |= ACTOR_KNOWS_HIT;
        if (!a->unk11C) return 0;
        a->unk11C = 0;
    }
    return 1;
}

static void setActorFlag(Actor *a, int index, int enabled) {
    static const s32 masks[] = {ACTOR_FIRM, ACTOR_OPENS, ACTOR_LOOKS, ACTOR_NOT_ROUND};
    if ((u32)index >= 4) return;
    if (enabled) a->flags |= masks[index];
    else a->flags &= ~masks[index];
}

static void setDone(int index, int enabled) {
    u8 *byte = &D_800B7D0C[index >> 3];
    u8 mask = 1 << (index & 7);
    if (enabled) *byte |= mask;
    else *byte &= ~mask;
}

static void playOverlay(Actor *a, int clip) {
    if (a->body->anim2 == clip && !(getBodyAnimationTrack(a->body, 1)->marks & MARK_ENDED)) return;
    if (clip > a->body->kind->animCount) {
        selectActorForDebug(a);
        clip = 0;
    }
    playBodyOverlayAnimation(a->body, clip, BLEND);
}

static void scriptCamera(int scene, s16 *args) {
    if (scene) setCinematicLetterbox(args[1]);
    if (args[0] >= 0) {
        overrideLevelCamera(args[0]);
        if (scene) claimDialogInput(5);
    } else {
        clearLevelCameraOverride();
        releaseDialogInput(scene ? 5 : 99);
        if (!scene) setCinematicLetterbox(0);
    }
}

static s32 localVariable(Actor *a, int op, s16 *args) {
    if ((u16)args[0] >= 5) return op != COMPARE;
    s16 *slot = &a->vars[args[0]];
    switch (op) {
    case SET_VAR: *slot = args[1]; break;
    case DECREMENT: if (*slot > 0) --*slot; break;
    case INCREMENT: ++*slot; break;
    case COMPARE: return compareActorAttributes(*slot, args[1], args[2]);
    case CALCULATE: modifyActorScriptVariable(slot, args[1], args[2]); break;
    }
    return 1;
}

// Preserve signed predicate results: negative transfers control to the
// current label. A suspended step skips all branch processing this frame.
static s32 executeStep(Actor *a, ScriptStep *step, int *suspend) {
    int op = opcode(step);
    s16 *args = step->what & STEP_SHORT ? &step->data : a->script->data + (u16)step->data;
    switch (op) {
    case SET_LABEL:
        setLabel(a, args[0]);
        break;
    case GO:
        a->walks = 1;
        return moveActorTowardGoal(a, packed(args[0]), args[1], args[2]);
    case ANIMATE:
        a->animNext = args[1];
        if (a->anim != a->animNext) {
            s32 base = args[0] & 0x8000 ? 0 : a->angleTo;
            a->angleTo = base + (args[0] & 4095);
        }
        return advanceActorScriptAnimation(a, args[2]);
    case NEAR_TARGET: {
        s32 result = checkActorTargetDistance(a, packed(args[0]), args[1], args[2]);
        if (a->what == 1 && ((!args[0] && args[2] == 4352) || (args[0] == 2 && args[2] == 1408)))
            return drillRespond(a, args[2], result);
        return result;
    }
    case SEES:
        return checkActorViewCone(a, packed(args[0]), packed(args[1]), packed(args[2]));
    case DEAD_ONCE:
        a->flags |= ACTOR_KNOWS_DEATH;
        return acknowledgeDeath(a);
    case POP_LABEL:
        a->label = a->labels[0];
        a->labels[0] = a->labels[1];
        a->labels[1] = a->labels[2];
        a->labels[2] = a->spawn->unk4;
        break;
    case TO_LABEL:
        // Run death bytecode before releasing the rifle from the live pose.
        if (a->unk11F && a->health <= 0 && battleRifleBreaks(a)) {
            die(a, SHATTER);
            *suspend = 1;
        }
        return -1;
    case NOTHING:
    case CHOICE:
    case ANSWER:
        break;
    case SET_VAR:
    case DECREMENT:
    case INCREMENT:
    case COMPARE:
    case CALCULATE:
        return localVariable(a, op, args);
    case CHOOSE:
        return choose(a, step, args[0]);
    case SET_SHARED:
        setSharedActorVariable(args[0], args[1]);
        break;
    case TEST_SHARED:
        return checkSharedActorVariable(args[0], args[1]);
    case TEMP_SHARED:
        setTemporaryActorVariable(args[0], args[1], args[2] * 64);
        break;
    case SHOOT:
        if (!attackPaused(a, args[2]))
            aimAndFireActorWeapon(a, args[0], packed(args[1]), packed(args[2]), args[3]);
        break;
    case STRIKE:
    case STRIKE_OTHER:
        return strike(a, args, op == STRIKE ? 2 : 3);
    case DEFEND:
        if (args[3]) defendActorAgainstStrike(a, packed(args[0]), packed(args[1]), args[2]);
        else defendActorAgainstShot(a, args[2]);
        break;
    case SIDESTEP:
        return updateActorSidestep(a, args[0], args[1]);
    case JUMP:
        return updateActorJump(a, args[0], args[1], args[2]);
    case DIE:
        die(a, args[0]);
        break;
    case WAS_HIT:
        return consumeHit(a, args[0]);
    case HEALTH:
        a->flags |= ACTOR_KNOWS_HIT;
        return compareActorAttributes(a->health, args[0], args[1]);
    case CLEAR_LINE:
        return hasActorLineOfSight(a, packed(args[0]));
    case SHOT_NEAR:
        return checkActorHostileShotDistance(a, args[0], args[1]);
    case SPEED:
        a->speed = args[0];
        break;
    case MOVES:
        a->moves = (u16)args[0] <= 8 ? args[0] : 0;
        break;
    case WEIGHT:
        a->weight = args[0] ? args[0] : a->spawn->unkA;
        if (a->weight) a->body->weight = a->weight;
        break;
    case SET_KIND:
    case TEST_KIND: {
        Actor *other = getActorBySpawnIndex(a->spawn->others[args[0]]);
        if (op == TEST_KIND)
            return other ? compareActorAttributes(other->body->what, args[1], args[2]) : 0;
        if (other) {
            other->body->what = args[1];
            setActorWhat(other, args[1]);
        }
        break;
    }
    case TURN_SPEED:
        a->turnSpeed = (args[0] ? args[0] : a->spawn->unkC) * 3 >> 1;
        break;
    case WAYPOINT:
        setActorWaypoint(a, args[0] > 0 ? args[0] - 1 : 0);
        break;
    case SET_HEALTH:
        if (args[1]) modifyActorScriptVariable(&a->health, args[0], args[1]);
        else a->health = a->spawn->startingHealth;
        if (a->health > a->spawn->startingHealth) a->health = a->spawn->startingHealth;
        break;
    case SIZE_BODY:
        a->body->radius = args[0] ? args[0] : a->kind->radius;
        a->body->height = args[1] ? args[1] : a->kind->height;
        break;
    case BONE:
        if (args[1] == 3) handleActorBoneCommandStub();
        else setBodyBoneVisibility(a->body, args[0] - 1, args[1]);
        break;
    case EFFECT:
        playActorBoneEffect(a, args[0], args[1], args[2] - 1);
        break;
    case FLAG:
        setActorFlag(a, args[0], args[1]);
        break;
    case PART:
    case PART_ON:
    case PART_OFF:
        markActorLevelPart(a, op == PART ? args[1] : op == PART_ON, packed(args[0]));
        break;
    case FACES:
    case FACES_ON:
    case FACES_OFF:
        setActorFaceGroupFlag(a, op == FACES ? args[1] : op == FACES_ON, packed(args[0]));
        break;
    case TRIGGER:
        setActorTriggerEnabled(a, args[1], packed(args[0]));
        break;
    case EMITTER:
        setActorSoundEmitterEnabled(a, args[1], packed(args[0]));
        break;
    case TIMER:
        a->timer = D_8009A9A0->time;
        break;
    case TEST_TIME:
        return compareActorScriptValues(D_8009A9A0->time, args[0], a->timer + args[1] * 64);
    case SOUND:
        startSound(a, args[0], args[1]);
        break;
    case OVERLAY:
        playOverlay(a, args[0]);
        break;
    case OVERLAY_ENDED: {
        AnimTrack *track = getBodyAnimationTrack(a->body, 1);
        s32 ended = track->marks & MARK_ENDED;
        track->marks &= ~MARK_ENDED;
        return ended;
    }
    case SPECIAL:
        return applyLevelScriptEffect(a, args[0], args[1], args[2]);
    case TOUCH:
        return tryActorTouchAttack(a, packed(args[0]), args[1], args[2], args[3], args[4]);
    case TALK:
        return talk(a, step, args, suspend);
    case END_TALK:
        endDialog(a->body != NULL);
        a->unk44 = D_8009A9A0->time;
        break;
    case SAY:
        if (tryPrepareDialogForSpeaker(a->body, args[0])) {
            a->text = args[1];
            beginOrRefreshDialogLine(a->body, args[0] < 16 ? args[0] : -1, args[1], 0);
        }
        break;
    case SET_DONE:
    case DONE_ON:
    case DONE_OFF:
        setDone(args[0], op == SET_DONE ? args[1] : op == DONE_ON);
        break;
    case DONE:
        return (D_800B7D0C[args[0] >> 3] >> (args[0] & 7)) & 1;
    case CAMERA:
    case SCENE:
        scriptCamera(op == SCENE, args);
        break;
    case CONDITION:
        return evaluateActorScriptCondition(a, args[0], args[1]);
    case ACT: {
        SVec position;
        s32 index = a->spawn->others[args[1]];
        getSpawnedActorPosition(index, &position, NULL);
        Spawn *spawn = D_8009A9A0->spawns[index];
        SVec start = {spawn->x, spawn->y, spawn->z, 0};
        requestPlayerCharacterChange(args[0], &start, spawn->around);
        break;
    }
    case MAKE: {
        s32 index = a->spawn->others[args[0]];
        Spawn *spawn = D_8009A9A0->spawns[index];
        if (createActorFromSpawn(spawn, index, args[1]) && !(a->flags & ACTOR_PLAYER)) spawn->made = 1;
        break;
    }
    case SIGHT:
        a->sight = args[0] ? args[0] : a->spawn->unkE;
        break;
    default:
        D_800B7800 = 0;
        D_800B7820 = a;
        D_800B7818 = 1;
        *suspend = 1;
        break;
    }
    return 1;
}

void runActorScript(Actor *a) {
    // Only the two native script objects opt in, even when a level script
    // shares the same actor type, team, label and animation.
    if (a->script == &nativeDrillScript) {
        if (a->health > 0) drillAct(a);
        else {
            a->unk11F = 1;
            die(a, SHATTER);
        }
        return;
    }
    if (a->script == &nativeSpiderScript) {
        runSpiderPatrol(a);
        return;
    }
    if (a->number == 79) D_800B7824 = a->number;
    D_800B8234 = a->stepNumber;
    a->stepNumber = 0;
    // Each frame replays the preamble. Only ordinary branches clear a
    // terminal step; a label pointing straight to END keeps that pointer.
    a->step = a->script->steps + 1;
    while (a->step && a->step->what != (END | STEP_SHORT)) {
        int suspend = 0;
        s32 result = executeStep(a, a->step, &suspend);
        if (suspend) return;
        if (result < 0) {
            Script *script = a->script;
            a->step = script->labels ? script->steps + script->labels[a->label] + 1 : NULL;
        } else {
            a->step = result ? a->step + 1 : otherStep(a, a->step);
            if (a->step && a->step->what == (END | STEP_SHORT)) a->step = NULL;
        }
    }
}

static void recoverFromHit(Actor *a) {
    if ((a->flags & ACTOR_KNOWS_HIT) || a->health <= 0) {
        a->state = ACTOR_ACTS;
        return;
    }
    s32 clip = findBodyAnimationByKind(a->body, HIT);
    if (!clip) a->state = ACTOR_DAZED;
    else if (a->anim != clip) a->animNext = clip;
    else if (animEnded(a)) {
        a->until = 0;
        getBodyAnimationTrack(a->body, 0)->marks &= ~MARK_ENDED;
        a->state = ACTOR_ACTS;
    }
}

static void fallToGround(Actor *a) {
    a->flags &= ~ACTOR_STANDS;
    if (updateActorFall(a, 0)) {
        a->state = ACTOR_LANDS;
        if (a->health <= 0) a->state = (a->flags & ACTOR_KNOWS_DEATH) ? ACTOR_ACTS : ACTOR_GOES_13;
    } else {
        if (a->v.z < -2303 && (u32)a->time < 4096) a->time = 4505;
        if ((u32)a->time > 6144) {
            a->health = 0;
            a->state = ACTOR_ACTS;
        }
    }
    if (a->state == ACTOR_ACTS && (a->flags & ACTOR_SHOCK)) a->health = 0;
}

static void playDeath(Actor *a) {
    disableContact(a);
    clearActorMeleeHitbox(a);
    a->animNext = findBodyAnimationByKind(a->body, DYING);
    if (a->animNext == a->anim)
        a->body->skeleton->anim->tracks[a->body->track].marks |= MARK_HOLD;
    if (a->animNext <= 0 || (a->animNext == a->anim && animEnded(a))) {
        getBodyAnimationTrack(a->body, 0)->marks &= ~MARK_ENDED;
        a->state = ACTOR_DEAD;
    }
}

// A state change takes effect on the next tick. In particular, landing
// and recovering from a hit never run the script again in the same pass.
static void tickState(Actor *a) {
    switch (a->state) {
    case ACTOR_ACTS:
        runActorScript(a);
        break;
    case ACTOR_HIT:
    case ACTOR_HIT_10:
        recoverFromHit(a);
        break;
    case ACTOR_DAZED:
        if (a->until < D_8009A9A0->time || a->health <= 0) a->state = ACTOR_ACTS;
        break;
    case ACTOR_THROWN:
        if (!updateThrownActorMomentum(a)) {
            a->flags &= ~ACTOR_FLIES;
            a->v.z -= 2;
            a->state = a->moves >= 2 || a->health <= 0 ? ACTOR_ACTS : ACTOR_THROWN_7;
        }
        break;
    case ACTOR_THROWN_7:
        if (a->under.distance == FAR_AWAY || a->under.distance < -384) {
            a->time = 0;
            a->state = ACTOR_FALLS;
        }
        if (updateActorFall(a, 1)) a->state = (a->flags & ACTOR_KNOWS_FORCE) ? ACTOR_ACTS : ACTOR_LANDS;
        break;
    case ACTOR_FALLS:
        fallToGround(a);
        break;
    case ACTOR_LANDS:
        a->animNext = findBodyAnimationByKind(a->body, LANDING);
        if (!a->animNext || (a->animNext == a->anim && animEnded(a))) a->state = ACTOR_ACTS;
        break;
    case ACTOR_DIES:
        playDeath(a);
        break;
    case ACTOR_DEAD:
        disableContact(a);
        if ((u32)a->time > 0xb4000) a->stateBefore = 1;
        break;
    case ACTOR_GOES:
    case ACTOR_GOES_13:
        a->stateBefore = 1;
        break;
    case ACTOR_SHOCKED:
        if (isBodyShocked(a->body)) updateShockedActor(a);
        else endActorShock(a);
        break;
    }
}

static void checkRemoval(Actor *a, Body *player) {
    if (a->stateBefore) {
        despawnActor(a, a->stateBefore == 7 ? 3 : 1);
        return;
    }
    s32 limit = a->spawn->unk16;
    if (!limit || !player || a->state == ACTOR_CRATE) return;
    s32 dx = a->at.x - player->x;
    s32 dy = a->at.y - player->y;
    s32 dz = a->at.z - player->z;
    s32 distance = (dx * dx + dy * dy + dz * dz) >> 12;
    if (distance >= (limit * limit >> 12)) despawnActor(a, 0);
}

static void tickActor(Actor *a, Body *player) {
    if (a->state == ACTOR_HALTED) return;
    if (a->flags & ACTOR_PLAYER) {
        if (tryGiveScriptControlOfPlayer()) {
            bindActorToPlayerBody(a);
            a->state = ACTOR_ACTS;
        } else if (a->state == ACTOR_NO_BODY) {
            return;
        }
        setPlayerPositionAndHeading(&a->at, a->angle);
    }
    if (a->flags & 0x8000) selectActorForDebug(a);
    prepareActorFrame(a);
    tickState(a);
    applyActorMovementAndAnimation(a);
    refreshBattleTarget(a);
    trackNearestActorForDebug(a);
    if (a->flags & ACTOR_PLAYER) setCameraTarget(&a->under, &a->at, a->angle, a->turns * 4096);
    checkRemoval(a, player);
}

s32 updateActors(void) {
    if (!D_800B7790->started) {
        D_800B7790->touched = enemyTouch;
        D_800B7790->started = 1;
    }
    if (D_800B7804) return D_8007A148;
    Body *player = getTargetablePlayerBody();
    resetActorDebugSelection();
    restoreExpiredActorVariables();
    spawnNearbyActors();
    invalidateActorTargets();
    firstListItem(D_8007A144);
    D_800B8210 = 0;
    Actor *a;
    while ((a = nextListItem(D_8007A144))) {
        ++D_800B8210;
        tickActor(a, player);
    }
    advanceActivatePressBuffer();
    inspectSelectedActorStub();
    inspectSharedActorVariablesStub();
    if (D_800B8210 > D_800B820C) D_800B820C = D_800B8210;
    return D_8007A148;
}
