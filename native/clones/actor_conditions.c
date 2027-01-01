// Script conditions, actor reactions and player process adapted from actor4.c.
// Copyright 2026 esp-cpp, MIT (see ../LICENSE).
#include "player.h"
#include "target.h"
#include "shot.h"
#include "talk.h"
#include "gameplay.h"

extern u8 *D_8009A9A4;
extern Actor *D_800B7820;
extern s32 D_800B7800, D_800B780C;
enum { SHARED_COUNT = 4, BLEND_ANIMATION = 4, HIT_BASE = 41, BLADE_KIND = 9 };
extern s32 D_800B81F8[SHARED_COUNT]; // current values
extern s32 D_800B8214[SHARED_COUNT]; // expiration ticks
extern s32 D_800B8224[SHARED_COUNT]; // saved values

void setWorldGlowEnabled(s32 group, s32 enabled);
void setSoundEmitterEnabledByIndex(s32 index, s32 enabled);
s32 playBodyAnimation(Body *, s32 animation, s32 mode);
AnimTrack *getBodyAnimationTrack(Body *, s32 second);
s32 hasBufferedActivatePress(void);
s32 takeDialogueSkippedFlag(void);
s32 getWaterDepthAtPoint(SVec *);

// SVec's fourth word can carry unrelated data. Only transfer coordinates.
static void copyPosition(SVec *dst, const SVec *src) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

static s32 fixedProduct(s32 a, s32 b) {
    return a * b >> 12;
}

enum { EQUAL, AT_LEAST, AT_MOST, UNEQUAL, GREATER, LESS };

s32 compareActorScriptValues(s32 left, s32 op, s32 right) {
    switch (op) {
    case EQUAL:    return left == right;
    case AT_LEAST: return left >= right;
    case AT_MOST:  return left <= right;
    case UNEQUAL:  return left != right;
    case GREATER:  return left > right;
    case LESS:     return left < right;
    default:       return 0;
    }
}

s32 compareActorAttributes(s32 left, s32 op, s32 right) {
    return compareActorScriptValues(left, op, right);
}

s32 compareMissingTargetDistance(s32 op) {
    // An absent target is farther away than any script threshold.
    return op == AT_LEAST || op == UNEQUAL || op == GREATER;
}

s32 checkActorTargetDistance(Actor *actor, s32 selector, s32 op, s32 radius) {
    SVec target;
    if (!targetFind(actor, BY_VALUE(selector), &target))
        return compareMissingTargetDistance(op);
    return compareActorScriptValues(SQUARE_DISTANCE(target, actor->at), op, SQUARE(radius));
}

void markActorLevelPart(Actor *actor, s32 enabled, s32 slot) {
    if (enabled)
        ((u32 *)D_8009A9A4)[actor->spawn->unk38[BY_VALUE(slot)]] |= 0x4000;
}

void setActorFaceGroupFlag(Actor *actor, s32 enabled, s32 slot) {
    s32 group = actor->spawn->unk3C[BY_VALUE(slot)];
    setWorldGlowEnabled(group, enabled != 0);
}

#define TRIGGER_OFF 0x8000
void setActorTriggerEnabled(Actor* a, s32 on, s32 n) {
    s32 number = a->spawn->triggers[BY_VALUE(n)];
    if (number <= 0) return;
    Trigger *trigger = &D_8009A9A0->triggers[number - 1];
    if (on & 1)
        trigger->what &= ~TRIGGER_OFF;
    else
        trigger->what |= TRIGGER_OFF;
}

void setActorSoundEmitterEnabled(Actor *actor, s32 enabled, s32 slot) {
    s32 emitter = actor->spawn->emitters[BY_VALUE(slot)];
    if (emitter > 0) setSoundEmitterEnabledByIndex(emitter, enabled);
}

s32 advanceActorScriptAnimation(Actor *actor, s32 loop) {
    Body *body = actor->body;
    if (actor->animNext > body->kind->animCount) {
        D_800B7820 = actor;
        D_800B7800 = 0;
        actor->animNext = 0;
    }
    if (actor->anim != actor->animNext) {
        actor->anim = actor->animNext;
        playBodyAnimation(body, actor->animNext, BLEND_ANIMATION);
        if (!loop) body->skeleton->anim->tracks[body->track].marks |= MARK_HOLD;
        return 0;
    }
    if (!(getBodyAnimationTrack(body, 0)->marks & MARK_ENDED)) return 0;
    getBodyAnimationTrack(body, 0)->marks &= ~MARK_ENDED;
    return 1;
}

void setSharedActorVariable(s32 slot, s32 value) {
    D_800B81F8[slot] = value;
    D_800B8214[slot] = 0;
}

s32 checkSharedActorVariable(s32 slot, s32 value) {
    return D_800B81F8[slot] == value;
}

void setTemporaryActorVariable(s32 slot, s32 value, s32 duration) {
    if (D_800B8214[slot]) return;
    D_800B8224[slot] = D_800B81F8[slot];
    D_800B81F8[slot] = value;
    D_800B8214[slot] = D_8009A9A0->time + duration;
}

void restoreExpiredActorVariables(void) {
    D_800B780C = 0; // release the per-frame detour search
    for (s32 slot = 0; slot < SHARED_COUNT; ++slot) {
        s32 expires = D_800B8214[slot];
        if (expires > 0 && expires < D_8009A9A0->time)
            setSharedActorVariable(slot, D_800B8224[slot]);
    }
}

enum { ASSIGN, INCREMENT, DECREMENT, RANDOM_ASSIGN, RANDOM_INCREMENT };

void modifyActorScriptVariable(s16 *value, s32 op, s32 operand) {
    if (op == RANDOM_ASSIGN || op == RANDOM_INCREMENT) {
        if (operand) operand = rand() % (operand + 1);
        else if (op == RANDOM_INCREMENT) return;
        op = op == RANDOM_ASSIGN ? ASSIGN : INCREMENT;
    }
    switch (op) {
    case ASSIGN:    *value = operand; break;
    case INCREMENT: *value += operand; break;
    case DECREMENT: *value -= operand; break;
    }
}

void handleActorBoneCommandStub(void) {}

enum {
    ASK_USE, ASK_ARMED, ASK_PRIORITY, ASK_DIALOGUE, ASK_SKIP, ASK_ANSWER,
    ASK_LINE, ASK_DIFFICULTY, ASK_ALWAYS, ASK_WATER, ASK_AMMO
};

s32 evaluateActorScriptCondition(Actor *actor, s32 condition, s32 argument) {
    switch (condition) {
    case ASK_USE:        return hasBufferedActivatePress();
    case ASK_ARMED:      return D_800B2F10->weapon != 0;
    case ASK_PRIORITY:
        hasDialogInputPriority(5);
        return hasDialogInputPriority(5);
    case ASK_DIALOGUE:   return dialogueActiveForScripts;
    case ASK_SKIP:       return takeDialogueSkippedFlag();
    case ASK_ANSWER:
        isPlayerDialogAnswerActive();
        return isPlayerDialogAnswerActive();
    case ASK_LINE:       return isDialogLineActive();
    case ASK_DIFFICULTY: return combatStats.skill >= argument;
    case ASK_ALWAYS:     return 1;
    case ASK_WATER: {
        s32 depth = getWaterDepthAtPoint(&actor->at);
        return depth != FAR_AWAY && depth > 76;
    }
    case ASK_AMMO:       return D_800B2F10->ammo[argument] != 0;
    default:             return 0;
    }
}

// A touch may synchronously dispatch another touch. Restore the caller's
// process afterwards, leaving the last contact in the shared record.
static void tell(Body *recipient) {
    Process *receiver = recipient->process;
    if (!receiver || !receiver->touched) return;
    Process *caller = D_800B7790;
    D_800B7790 = receiver;
    receiver->touched();
    D_800B7790 = caller;
}

s32 tryActorTouchAttack(Actor *actor, s32 selector, s32 reach, s32 height, s32 kind, s32 hit) {
    SVec point;
    if (!targetFind(actor, BY_VALUE(selector), &point)) return 0;
    Body *target = actor->target;
    if (!target || target->z + target->height < actor->at.z ||
        target->z > actor->at.z + height) return 0;
    reach += target->radius;
    if (SQUARE(actor->at.x - target->x) + SQUARE(actor->at.y - target->y) > SQUARE(reach))
        return 0;

    Touch *contact = &D_800B77C4;
    contact->by = actor->body;
    contact->who = target;
    contact->what = kind;
    contact->byPart = contact->part = 0;
    contact->weapon = actor->body->weapon = HIT_BASE + hit;
    contact->unk18 = 0;
    contact->x = fixedProduct((s16)(point.x - actor->at.x), 819);
    contact->y = fixedProduct((s16)(point.y - actor->at.y), 819);
    contact->z = fixedProduct((s16)(point.z - actor->at.z), 819);
    tell(target);
    return 1;
}

s32 computeShortestAngleDelta(s32 from, s32 to);
s32 lookupHitDamageAndFlags(s32 kind, s32 scale, s32 *damage, s32 *, s32 *, s32 *force);
s32 findBodyBoneByKind(Body *, s32 kind);
s32 getBoneBoundingSphere(Body *, s32 bone, SVec *);
s32 setBoneRotationOffsetY(Body *, u32 bone, s32 angle);
s32 setBoneRotationOffsetX(Body *, u32 bone, s32 angle);
s32 getBoneRotationOffsetY(Body *, u32 bone);
s32 getBoneRotationOffsetX(Body *, u32 bone);
s32 ratan2(s32 y, s32 x);

static s32 locateBone(Body *body, s32 bone, s32 kind, SVec *point) {
    if (!bone) bone = findBodyBoneByKind(body, kind);
    getBoneBoundingSphere(body, bone, point);
    return bone;
}

void getActorBonePosition(Actor *actor, SVec *point, s32 bone, s32 kind) {
    locateBone(actor->body, bone, kind, point);
}

void aimActorBoneAtPoint(Actor *actor, SVec *angles, SVec *from, SVec *to, s32 bone, s32 kind) {
    Body *body = actor->body;
    bone = locateBone(body, bone, kind, from);
    angles->y = ratan2(from->x - to->x, to->y - from->y);
    s32 pivot = actor->bones[0];
    s32 yaw = actor->lean.y + (pivot ? getBoneRotationOffsetY(body, pivot) : 0);
    setBoneRotationOffsetY(body, bone, -computeShortestAngleDelta(angles->y, yaw));

    s32 rise = to->z - from->z + 153;
    s32 pitch = 0;
    if (ABS(rise) > 25) {
        s32 dx = ABS(to->x - from->x), dy = ABS(to->y - from->y);
        s32 range = dx > dy ? dx + (dy * 13 >> 5) : dy + (dx * 13 >> 5);
        pitch = ratan2(rise, range);
        s32 base = actor->lean.x + (pivot ? getBoneRotationOffsetX(body, pivot) : 0);
        s32 offset = -computeShortestAngleDelta(pitch, base);
        setBoneRotationOffsetX(body, bone, offset < -682 ? -682 : offset > 682 ? 682 : offset);
    }
    angles->x = pitch;
}

s32 prepareActorSaberBlock(Actor *actor, Body *target, s32 *bearing, s32 *offset) {
    Body *body = actor->body;
    s32 pivot = actor->bones[0];
    s32 blade = findBodyBoneByKind(body, BLADE_KIND);
    s32 heading = ratan2(body->x - target->x, target->y - body->y);
    s32 turn = -computeShortestAngleDelta(heading, actor->angle);
    body->part = blade;
    body->partWhat = 28;
    body->weapon = HIT_BASE;
    body->reach = 64;
    setBoneRotationOffsetY(body, pivot, 0);
    if (actor->flags & ACTOR_DEFENDS) {
        if (ABS(turn) > 1024) actor->angleTo = heading;
        return 1;
    }
    if (bearing) *bearing = heading;
    if (offset) *offset = turn;
    return 0;
}

void startActorShock(Actor *actor) {
    actor->state = ACTOR_SHOCKED;
    actor->flags |= ACTOR_SHOCK;
    actor->roundStep = 256;
    actor->animNext = 1;
    actor->time = 0x7fffffff;
    actor->roundAngle = actor->spawn->speed;
}

void endActorShock(Actor *actor) {
    actor->state = ACTOR_ACTS;
    actor->time = 0;
    actor->flags &= ~ACTOR_SHOCK;
}

static s32 shockHeading(Actor *actor) {
    s32 goal = actor->angleTo;
    s32 delta = computeShortestAngleDelta(actor->angle, goal);
    if (ABS(delta) <= actor->turnSpeed) {
        actor->turns = 0;
        return goal;
    }
    s32 sign = delta < 0 ? -1 : 1;
    if (sign * actor->turns < 4) actor->turns += sign;
    // Retain 32-bit fixed-point truncation while accelerating and braking.
    s32 step = fixedProduct(actor->turns, actor->turnSpeed * 4096);
    if (sign * fixedProduct(step, 8192) > ABS(delta)) {
        step = fixedProduct(step + delta, 2048);
        actor->turns -= sign * 2;
    }
    return actor->angle + step;
}

static s32 shockRoll(void) {
    return rand() & 0xfff;
}

static void shockPulse(Actor *actor) {
    s32 damage = 3, flag0 = 0, flag1 = 0, force = 0;
    actor->time = 0;
    if (lookupHitDamageAndFlags(42, actor->body->what != 2, &damage, &flag0, &flag1, &force)) {
        actor->health -= damage;
        actor->until = D_8009A9A0->time + 0x666;
        actor->unk11C = 1;
        actor->hitBy = NULL;
    }
    actor->state = ACTOR_SHOCKED;
    s32 change = shockRoll() >> 3;
    actor->angleTo += actor->roundStep < 0 ? change : -change;
    if (shockRoll() <= 0xccc) return;
    actor->roundStep = shockRoll() > 0x800 ? -256 : 256;
    s32 speed = fixedProduct(shockRoll(), actor->spawn->speed);
    actor->animNext = speed > 50;
    actor->roundAngle = speed > 50 ? speed : 0;
}

void updateShockedActor(Actor *actor) {
    s32 heading = shockHeading(actor);
    s32 sine = lookupFixedSine(heading);
    s32 cosine = lookupFixedCosine(heading);
    actor->v.x += fixedProduct(actor->roundAngle, -sine);
    actor->v.y += fixedProduct(actor->roundAngle, cosine);
    if ((u32)(shockRoll() + 0x400) < (u32)actor->time) shockPulse(actor);
    // The firing roll is consumed even during cooldown.
    if (actor->body->what == 3 || shockRoll() <= 0x800 || (u32)actor->time <= 0x800) return;
    SVec muzzle;
    getActorBonePosition(actor, &muzzle, actor->bones[2], 30);
    s16 pitch = 227 - fixedProduct(shockRoll(), 455);
    s16 yaw = actor->angle + 341 - (shockRoll() * 341 >> 11);
    actor->shot = fireShot(1, &muzzle, pitch, yaw, 3);
}

void setActorWaypoint(Actor *actor, s32 index) {
    s32 limit = actor->spawn->wayCount - 1;
    if (limit > 0) actor->place = index >= limit ? 0 : index;
}

s32 normalizeVectorAndGetLength(s32 x, s32 y, s32 z, SVec *);
s32 canActorTraverseGround(Actor *, SVec *);
s32 isActorPathBlocked(SVec *, SVec *);
SVec *getLastHitFaceCorner(void);
s32 SquareRoot0(s32);
s32 tryActorDetourPoint(Actor *, SVec *, SVec *, SVec *, s32);

s32 findActorDetour(Actor *actor, SVec *from, SVec *to, s32 distance, s32 budget) {
    SVec path = {to->x - from->x, to->y - from->y, to->z - from->z};
    SVec direction, side;
    s32 length = normalizeVectorAndGetLength(path.x, path.y, path.z, &direction);
    if (distance >= length) return 1;
    normalizeVectorAndGetLength((s16)-direction.y, direction.x, 0, &side);
    side.x >>= 4;
    side.y >>= 4;
    s32 fraction = (distance - 76) * 4096 / length;
    path.x = fixedProduct(path.x, fraction);
    path.y = fixedProduct(path.y, fraction);
    path.z = fixedProduct(path.z, fraction);
    --budget;
    SVec candidate;
    for (s32 sign = 1; sign >= -1; sign -= 2) {
        candidate.x = from->x + path.x;
        candidate.y = from->y + path.y;
        candidate.z = from->z + path.z;
        for (s32 step = 0; step < 4; ++step) {
            candidate.x += sign * side.x;
            candidate.y += sign * side.y;
            candidate.z += sign * side.z;
            if (tryActorDetourPoint(actor, &candidate, from, to, budget)) return 1;
        }
    }
    candidate.x = from->x;
    candidate.y = to->y;
    candidate.z = to->z;
    if (tryActorDetourPoint(actor, &candidate, from, to, budget)) return 1;
    candidate.x = to->x;
    candidate.y = from->y;
    candidate.z = to->z;
    return tryActorDetourPoint(actor, &candidate, from, to, budget);
}

s32 tryActorDetourPoint(Actor *actor, SVec *candidate, SVec *from, SVec *to, s32 budget) {
    if (!canActorTraverseGround(actor, candidate) || isActorPathBlocked(from, candidate)) return 0;
    SVec start, end;
    copyPosition(&start, candidate);
    copyPosition(&end, to);
    if (!isActorPathBlocked(candidate, to)) {
        copyPosition(to, candidate);
        actor->detours = 2 - budget;
        return 1;
    }
    SVec *corner = getLastHitFaceCorner();
    s32 distance = SquareRoot0(SQUARE_DISTANCE(*corner, *candidate));
    if (budget && findActorDetour(actor, &start, &end, distance, budget))
        copyPosition(to, candidate);
    // Reaching the candidate ends this search even if the second leg failed.
    return 1;
}

// Player lifecycle and frame dispatch.
extern char *D_8007A708[4];
extern s16 D_8008897C, D_80088A10, D_80088A0C;
extern s32 D_80077894, D_80077898, D_8007788C, D_80077890, D_8007790C;
extern PlayerAnims D_8007A1C8;
extern PlayerFunc D_8007A7AC[];
void *requireLevelModelByName(s32, const char *);
void switchPlayerInventory(s32 character);
Body *createBody(s32 hasModel);
s32 assignBodyKind(Body *, BodyKind *);
s32 disableChildBones(Body *, u32 bone);
void initPlayerSaberBlade(void);
void playerSaberInitHookNoOp(void);
void setPlayerSaberBladeLength(s32 length);
void destroyBody(Body *);

static void bodyTo(SVec *position) {
    Body *body = D_8007A7A8->body;
    body->lastX = body->x;
    body->lastY = body->y;
    body->lastZ = body->z;
    body->x = position->x;
    body->y = position->y;
    body->z = position->z;
}

void requestPlayerCharacterChange(s32 character, SVec *position, s32 angle) {
    if (D_800B8248.mode != PLAYER_PLAYS) return;
    pendingCharacter.who = character;
    pendingCharacter.around = angle;
    copyPosition(&pendingCharacter.at, position);
    D_800B84DC->touched = NULL;
    D_800B8248.mode = PLAYER_GOES;
}

void beginPlayerSpeech(s32 line) {
    D_8007A7A8->speaks = 1;
    D_8007A7A8->speech = line;
}

Body *getTargetablePlayerBody(void) {
    Player *player = D_8007A7A8;
    if (player->state == STATE_DEATH) return NULL;
    if (player->state == STATE_FALL && player->falls == FALLS_TOO_FAR) return NULL;
    return player->body;
}

static void createPlayerBody(Player *player) {
    Body *body = player->body = createBody(1);
    player->kind = requireLevelModelByName(1, D_8007A708[player->who]);
    assignBodyKind(body, player->kind);
    // Initial pose uses the cleared destination until movement commits.
    bodyTo(&player->to);
    copyPosition(&body->lastAngles, &body->angles);
    copyPosition(&body->angles, &player->angles);
    body->flags |= BODY_THERE;
    body->what = body->side = BODY_PLAYER;
    body->weapon = 61;
    body->process = D_800B84DC;
    playBodyAnimation(body, 0, 2);
    D_800B84DC->touched = playerTouch;
}

static void equipStartingWeapon(Player *player) {
    switchPlayerInventory(player->who);
    FirstWeapon *initial = &D_8007A748[player->who];
    D_800B2F10->ammo[initial->weapon] = initial->ammo;
    D_800B2F10->firstWeapon = initial->weapon;
    player->force = 4096;
    Body *body = player->body;
    player->handBone = findBodyBoneByKind(body, 7);
    player->headBone = findBodyBoneByKind(body, 1);
    player->backBone = findBodyBoneByKind(body, 2);
    player->rootBone = findBodyBoneByKind(body, 0);
    player->pushBone = findBodyBoneByKind(body, 3);
    player->bladeBone = findBodyBoneByKind(body, BLADE_KIND);
    disableChildBones(body, player->handBone);
    if (IS_JEDI(player)) {
        initPlayerSaberBlade();
        playerSaberInitHookNoOp();
    }
}

void spawnPlayer(s32 character, SVec *position, s32 angle) {
    if (D_80077894 || D_80077898 || D_8007788C || D_80077890) {
        DemoStart *start = &demoStarts[D_8007790C];
        copyPosition(position, &start->position);
        angle = start->angle;
    }
    fillMemoryBytes(&D_800B8248, 0, sizeof(Player));
    Player *player = D_8007A7A8;
    copyPosition(&player->at, position);
    player->around = angle;
    player->who = character;
    createPlayerBody(player);
    equipStartingWeapon(player);
    player->anims = &D_8007A1C8;
    enterPlayerStandState();
    player->mode = PLAYER_PLAYS;
    player->dead = 0;
}

void despawnPlayer(void) {
    Player *player = D_8007A7A8;
    if (player->body) {
        if (IS_JEDI(player)) setPlayerSaberBladeLength(4096);
        destroyBody(player->body);
        player->body = NULL;
    }
    D_800B8248.mode = PLAYER_WAITS;
}

void stopPlayerFrame(void) {
    D_8007A7A8->stop = 1;
}

void finishPlayerFrameWithAction(PlayerFunc action) {
    stopPlayerFrame();
    action();
}

void runPlayerFrameSteps(void) {
    s32 slot = 0;
    for (PlayerFunc *normal = D_8007A7AC; *normal != USUAL_ALL; ++normal) {
        PlayerFunc step = D_8007A7A8->state[slot];
        if (step == USUAL || step == USUAL_ALL) (*normal)();
        else if (step != NOTHING) step();
        // A callback can change states. The new table controls advancement.
        if (D_8007A7A8->state[slot] != USUAL_ALL) ++slot;
        if (D_8007A7A8->stop) {
            D_8007A7A8->stop = 0;
            return;
        }
    }
}

static void beginPlayerFade(s16 direction, s16 brightness) {
    D_8008897C = direction;
    D_80088A10 = 0;
    D_80088A0C = brightness;
}

s32 updatePlayerProcess(void) {
    if (!D_800B7790->started) D_800B7790->started = 1;
    Player *player = D_8007A7A8;
    switch (player->mode) {
    case PLAYER_WAITS: player->answer = 0; break;
    case PLAYER_PLAYS: runPlayerFrameSteps(); break;
    case PLAYER_ENDS:  player->answer = -1; break;
    case PLAYER_GOES:
        beginPlayerFade(-1, 32);
        player->mode = PLAYER_FADES;
        break;
    case PLAYER_FADES:
        setCameraTarget(&player->hero.under, &player->at, player->around, 0);
        if (!D_8008897C) {
            despawnPlayer();
            spawnPlayer(pendingCharacter.who, &pendingCharacter.at, pendingCharacter.around);
            beginPlayerFade(1, 0);
        }
        break;
    }
    return D_8007A7A8->answer;
}

// Contacts and damage.
void playNonPositionalSound(s32 id, s32 flags);
void playPlayerCombatSoundWithCooldown(s32 kind);
void playerSaberImpactHookNoOp(SVec *);
s32 spawnImpactEffectAtPoint(s32, SVec *, s32 kind);
void selectPlayerWeapon(s32 mode, s32 weapon);
s32 createBodyHalo(Body *, void *owner);
void nativeScatterRefill(void);

enum { HURT_SOUND = 0x8135, PICKUP_SOUND = 0x8136, PARRY_DELAY = 0x4cc, HIT_DELAY = 0x400 };

static s32 differentVariant(s32 previous) {
    s32 choice;
    do {
        choice = (u32)rand() % 3;
    } while (choice == previous);
    return choice;
}

static void addImpulse(Player *player, s32 force, s32 dx, s32 dy) {
    player->pushed.x += fixedProduct(force, dx);
    player->pushed.y += fixedProduct(force, dy);
}

void applyPlayerShotKnockback(Body *source, s32 force) {
    if (!source) return;
    Player *player = D_8007A7A8;
    s32 dx = -lookupFixedSine(source->angles.y);
    s32 dy = lookupFixedCosine(source->angles.y);
    addImpulse(player, force, dx, dy);
    // Round each product separately before summing the projections.
    player->hurtFront = fixedProduct(player->ahead.x, (s16)dx) + fixedProduct(player->ahead.y, (s16)dy);
    s32 side = (player->around + 1024) & 0xfff;
    s16 sx = -lookupFixedSine(side);
    s16 sy = lookupFixedCosine(side);
    player->hurtSide = fixedProduct(sx, (s16)(source->x - player->at.x)) +
                       fixedProduct(sy, (s16)(source->y - player->at.y));
}

void pushPlayerAway(s32 force, Body *source) {
    Player *player = D_8007A7A8;
    s32 angle = source ? ratan2(source->x - player->at.x, player->at.y - source->y)
                       : player->around + 2048;
    s32 dx = -lookupFixedSine(angle & 0xfff);
    s32 dy = lookupFixedCosine(angle & 0xfff);
    addImpulse(player, force, dx, dy);
}

static void bladeImpact(Player *player, s32 blocking) {
    SVec contact;
    getBoneBoundingSphere(player->body, player->bladeBone, &contact);
    if (blocking) playPlayerCombatSoundWithCooldown(3);
    playerSaberImpactHookNoOp(&contact);
    spawnPlayerSaberImpactSparks(&contact);
}

void handlePlayerSaberContact(s32 kind, Body *source) {
    Player *player = D_8007A7A8;
    if (player->action == updatePlayerShotBlock) {
        requestControllerVibration(7);
        playPlayerCombatSoundWithCooldown(0);
        player->blocked = 1;
        return;
    }
    if (player->action == updatePlayerMeleeBlock) {
        if (D_800B77C4.part && D_800B77C4.byPart) {
            requestControllerVibration(7);
            bladeImpact(player, 1);
        }
        return;
    }
    if (player->parries > 0) return;
    s32 opponent = kind == 2 || kind == 3;
    if (player->state == STATE_SABRE_ATTACK || player->airStrike == 1) {
        player->parries = PARRY_DELAY;
        if (opponent) {
            playPlayerCombatSoundWithCooldown(2);
            requestControllerVibration(5);
        } else if (kind == 33 || kind == 37) {
            playPlayerCombatSoundWithCooldown(3);
            requestControllerVibration(6);
        }
        bladeImpact(player, 0);
        pushPlayerAway(256, source);
    } else if (player->state == STATE_PANAKA_ATTACK && opponent) {
        requestControllerVibration(12);
        player->parries = PARRY_DELAY;
        playNonPositionalSound(0x8134, 0x200);
        pushPlayerAway(512, source);
    }
}

void handlePlayerShotHit(s32 kind, Body *source) {
    Player *player = D_8007A7A8;
    if (player->hurt > 0 || player->shield > 0) return;
    if (player->action == updatePlayerMeleeBlock && ++player->hits < 3) return;
    if (source && source->side == 9) return;
    s32 damage, force;
    lookupHitDamageAndFlags(D_800B77C4.weapon, 1, &damage, NULL, NULL, &force);
    player->hurt = HIT_DELAY;
    ++combatStats.hitsTaken;
    decreasePlayerHealth(damage);
    requestControllerVibration(damage < 5 ? 1 : damage < 10 ? 2 : 3);
    s32 groan = differentVariant(player->lastGroan);
    playNonPositionalSound(HURT_SOUND, 0);
    player->lastGroan = groan;
    applyPlayerShotKnockback(source, force * 4);
    if (kind == 33 && D_800B77C4.unk18) {
        SVec impact;
        getBoneBoundingSphere(player->body, D_800B77C4.unk18, &impact);
        spawnImpactEffectAtPoint(0, &impact, 7);
    }
}

static s32 collectPlayerItem(Player *player, s32 kind) {
    if (kind == 10) {
        player->body->halo = createBodyHalo(player->body, NULL);
        player->shield = 0x64000;
        return 1;
    }
    if (kind >= 13 && kind <= 15) return tryCollectHealth(kind);
    if (kind < 17 || kind > 27) return 0;
    s32 collected = collectWeaponAmmo(kind);
    if (collected && kind <= 18) nativeScatterRefill();
    if (!player->weapon) selectPlayerWeapon(2, kind - 15);
    return collected;
}

void handlePlayerItemPickup(s32 kind, Body *item) {
    if (item->flags & BODY_TAKEN) return;
    if (collectPlayerItem(D_8007A7A8, kind) != 1) return;
    playNonPositionalSound(PICKUP_SOUND, 0);
    item->flags |= BODY_TAKEN;
    Touch *contact = &D_800B77C4;
    contact->who = item;
    contact->byPart = contact->part = 0;
    contact->what = BODY_PLAYER;
    contact->by = D_8007A7A8->body;
    tell(item);
}

s32 handlePlayerTouch(void) {
    Player *player = D_8007A7A8;
    Touch *contact = &D_800B77C4;
    s32 kind = contact->what;
    if (contact->part) {
        handlePlayerSaberContact(kind, contact->by);
    } else if (kind == 30) {
        beginPlayerDeath(DEATH_PIECES);
    } else if (kind == BODY_FORCE && player->hurt <= 0) {
        pushPlayerAway(947, contact->by);
        player->hurt = HIT_DELAY;
    } else if (kind >= BODY_SHOT && kind < BODY_SHOTS_END) {
        handlePlayerShotHit(kind, contact->by);
    } else if (kind >= BODY_WALKS_END && kind < 28 && kind != BODY_CRATE) {
        handlePlayerItemPickup(kind, contact->by);
    } else if (kind == BODY_BUMP) {
        player->carried.x = fixedProduct(contact->x, player->time);
        player->carried.y = fixedProduct(contact->y, player->time);
        player->to.x += player->carried.x;
        player->to.y += player->carried.y;
        player->speed = fixedProduct(player->speed, 2048);
    }
    return 1;
}

extern s32 D_800B6AE4, D_800B6AD8, D_800B6AC8, D_800B6AD0;
s32 playBodyOverlayAnimation(Body *, s32 animation, s32 mode);
void stopBodyOverlayAnimation(Body *, s32 duration, s32 fade);
void findGroundFaceAtPoint(SVec *, FaceHit *);
void playerTimerUpdateHookNoOp(void);
void removeBodyHalo(s32 halo);
void updatePlayerAimPitch(void);
void updatePlayerAttackAndJumpTimers(void);
void updatePlayerForceAndSaber(void);

void checkPlayerDeath(void) {
    if (D_8007788C || D_80077890 || D_800B6AE4 == 1) return;
    if ((u32)D_800B6AD8 >= 6) beginPlayerDeath(DEATH_FAILED);
    else if (D_800B2F10->health <= 0) beginPlayerDeath(DEATH_HEALTH);
}

void updatePlayerSpeechGestures(void) {
    Player *player = D_8007A7A8;
    if (!player->speaks || player->action) return;
    if (player->anim2 < 43 || player->anim2 > 45) {
        player->gesture = differentVariant(player->gesture);
        playBodyOverlayAnimation(player->body, 43 + player->gesture, BLEND_ANIMATION);
    } else if (isPlayerDialogAnswerActive() != 1) {
        stopBodyOverlayAnimation(player->body, 0x333, 1);
        player->body->anim2 = 0;
        player->speaks = player->speech = 0;
    }
}

void updatePlayerGroundContact(void) {
    Player *player = D_8007A7A8;
    FaceHit *floor = &player->hero.under;
    s32 previous = floor->thing;
    SVec corner;
    copyPosition(&corner, &floor->corner);
    getWaterDepthAtPoint(&player->at);
    D_800B6AC8 = D_800B6AD0;
    updateActorGroundLighting(&player->at, floor, D_800792FC[D_800B6AD4][1]);
    findGroundFaceAtPoint(&player->at, floor);
    if (previous && floor->thing == previous) {
        player->at.x += floor->corner.x - corner.x;
        player->at.y += floor->corner.y - corner.y;
        player->at.z += floor->corner.z - corner.z;
        bodyTo(&player->at);
    }
    if (floor->face && (contactFace(floor->face)->flags & 0x400) && player->hurt <= 0) {
        decreasePlayerHealth(3);
        ++combatStats.hitsTaken;
        player->hurt = 0x333;
        playNonPositionalSound(HURT_SOUND, 0);
    }
}

void updatePlayerStagger(void) {
    Player *player = D_8007A7A8;
    if (!player->hurt) return;
    s32 front = player->hurtFront < 0;
    s32 pitch = fixedProduct(player->hurt, 853);
    setBoneRotationOffsetX(player->body, 3, front ? pitch : -pitch);
    s32 yaw = fixedProduct(player->hurt, 568);
    setBoneRotationOffsetY(player->body, 0, front == (player->hurtSide > 0) ? yaw : -yaw);
    player->hurt -= player->time;
    // Exact zero skips the reset; only an overshoot restores bone offsets.
    if (player->hurt < 0) {
        player->hurt = 0;
        setBoneRotationOffsetX(player->body, player->headBone, 0);
        setBoneRotationOffsetY(player->body, player->rootBone, 0);
    }
}

static void runOut(s32 *timer) {
    if (*timer > 0) *timer -= D_800B7780;
}

static void advancePlayerTimers(Player *player) {
    player->time = D_800B7780;
    player->frames = player->time * 4096 / 136;
    runOut(&player->wait);
    runOut(&player->gunWait);
    runOut(&player->parries);
    runOut(&player->unk98);
    runOut(&player->unk1EC);
    runOut(&player->groans);
    runOut(&player->jumpWait);
    runOut(&player->unk9C);
    if (!player->shield) return;
    player->shield -= D_800B7780;
    if (player->shield <= 0) {
        player->shield = 0;
        removeBodyHalo(player->body->halo);
        player->body->halo = -1;
    }
}

void updatePlayerTimersAndAction(void) {
    playerTimerUpdateHookNoOp();
    updatePlayerSpeechGestures();
    Player *player = D_8007A7A8;
    player->anim = player->body->anim;
    player->anim2 = player->body->anim2;
    advancePlayerTimers(player);
    updatePlayerGroundContact();
    updatePlayerStagger();
    updatePlayerAimPitch();
    updatePlayerAttackAndJumpTimers();
    updatePlayerForceAndSaber();
    setStatusWeapon(player->weapon);
    if (player->action) player->action();
}
