// Actor lifetime and contact response adapted from actor2.c.
// Copyright (c) 2026 esp-cpp, MIT (see ../LICENSE).
#include "actor.h"
#include "shot.h"
#include "talk.h"
#include "task.h"
#include "gameplay.h"

extern List *D_8007A144;
extern Process *D_800B77F8;
extern char D_800801D4[], D_800801E0[], D_800801EC[], D_800801F8[], D_80080204[];
extern s32 D_800B7800, D_800B81F0, D_800B81F4, D_800B8234;
extern Actor *D_800B7820, *D_800B781C;

void *prependListItem(List *);
List *copyListCursor(List *, List *);
void *nextListItem(List *);
void removeListItem(List *, void *);
Body *createBody(s32);
s32 assignBodyKind(Body *, BodyKind *);
void destroyBody(Body *);
Body *getTargetablePlayerBody(void);
void registerActorCrate(Actor *);
void unregisterActorCrate(Actor *);
void findGroundFaceAtPoint(SVec *, FaceHit *);
s32 playBodyAnimation(Body *, s32, s32);
s32 findBodyAnimationByKind(Body *, s32);
s32 findBodyBoneByKind(Body *, s32);
s32 strcmp(const char *, const char *);
s32 setBoneRotationOffsetY(Body *, u32, s32);
s32 setBoneRotationOffsetX(Body *, u32, s32);
s32 normalizeVectorAndGetLength(s32, s32, s32, SVec *);
s32 lookupHitDamageAndFlags(s32, s32, s32 *, s32 *, s32 *, s32 *);
int saberDamage(void *, void *, int);
void drillDamage(Actor *, Body *, int);
void clearActorMeleeHitbox(Actor *);
void playActorSaberBlockEffects(Actor *, s32);
void startActorShock(Actor *);
void clearBodyShocks(Body *);

enum {
    ENEMY = 2, ENEMY_SPAWN_ALIAS = 8, PICKUP_END = 28,
    GUARD = 28, STRIKE = 33, LIGHTNING = 36, HEAVY_STRIKE = 37, CRUSH = 38,
    LIGHTNING_WEAPON = 42, THROW_WEAPON = 55, FIRST_HEAVY_WEAPON = 59,
    PLAY_IMMEDIATELY = 2, THROWN_ANIMATION = 3, TURN_ANIMATION = 8,
    SPAWN_ACTIVE = 1, SPAWN_EXHAUSTED = 2,
    REMOVE_KILLED = 1, KEEP_BODY = 3, RELEASE_SPAWN = 14,
    CHOOSE_STEP = 16
};

// Level clock: 4096 units per second.
enum {
    TOUCH_DELAY = 1024, CLASH_DELAY = 1228, HIT_DELAY = 1638,
    BLAST_DELAY = 2048, HEAVY_DELAY = 2457
};

static void interruptSpeaker(Body *speaker) {
    if (D_800B84F4.with != speaker) return;
    D_800B84F4.speech = -1;
    if (D_800B84F4.on) endDialog(speaker != NULL);
}

static void releaseSpawn(Actor *actor, s32 reason) {
    Spawn *slot = actor->spawn;
    // A passenger may already have replaced the actor whose parts are expiring.
    if (slot->actor && slot->actor != actor) return;
    if (reason == REMOVE_KILLED || reason == RELEASE_SPAWN) {
        slot->made = SPAWN_EXHAUSTED;
        for (s32 i = 0; i < slot->nextCount; ++i)
            D_8009A9A0->spawns[slot->next[i]]->flags |= SPAWN_ON;
    } else if (reason != KEEP_BODY) {
        slot->made = actor->state == ACTOR_DEAD ? SPAWN_EXHAUSTED : 0;
    }
    slot->actor = NULL;
}

void despawnActor(Actor *actor, s32 reason) {
    if (actor->flags & ACTOR_PLAYER) {
        restorePlayerControlAfterScript();
        reason = KEEP_BODY;
    }
    interruptSpeaker(actor->body);
    releaseSpawn(actor, reason);
    if (reason == RELEASE_SPAWN) return;
    clearBodyShocks(actor->body);
    if (actor->what == BODY_CRATE) unregisterActorCrate(actor);
    if (reason != KEEP_BODY) destroyBody(actor->body);
    removeListItem(D_8007A144, actor);
}

static Actor *reserveActor(void) {
    Actor *slot = prependListItem(D_8007A144);
    if (slot) return slot;

    // Preserve the active iterator's advancement when reclaiming a corpse.
    List cursor;
    copyListCursor(D_8007A144, &cursor);
    while ((slot = nextListItem(D_8007A144))) {
        if (slot->state != ACTOR_DEAD) continue;
        slot->stateBefore = 1;
        despawnActor(slot, REMOVE_KILLED);
        break;
    }
    return prependListItem(D_8007A144);
}

static void resolveActorBones(Actor *actor) {
    const char *models[] = {D_800801D4, D_800801E0, D_800801EC, D_800801F8, D_80080204};
    for (u32 i = 0; i < sizeof(models) / sizeof(models[0]); ++i) {
        if (strcmp(actor->kind->name, models[i])) continue;
        actor->bones[0] = findBodyBoneByKind(actor->body, 0);
        actor->bones[1] = findBodyBoneByKind(actor->body, 1);
        actor->bones[2] = findBodyBoneByKind(actor->body, 7);
        if (!strcmp(actor->kind->name, D_800801EC))
            actor->bones[2] = findBodyBoneByKind(actor->body, 9);
        actor->bones[3] = findBodyBoneByKind(actor->body, 3);
        return;
    }
    for (int i = 0; i < 4; ++i) actor->bones[i] = actor->kind->bones[i];
}

void initializeActorBody(Actor *actor) {
    actor->colorTo = 0x868686;
    updateActorGroundLighting(&actor->at, &actor->under, D_800792FC[D_800B6AD4][1]);
    actor->color = actor->colorTo;
    actor->colorFrom = actor->colorTo;
    findGroundFaceAtPoint(&actor->at, &actor->under);
    actor->animTurns = findBodyAnimationByKind(actor->body, TURN_ANIMATION);
    if (actor->weight) actor->body->weight = actor->weight;
    resolveActorBones(actor);
}

static void placeActor(Actor *actor, s16 x, s16 y, s16 z, s32 yaw) {
    actor->at.x = x;
    actor->at.y = y;
    actor->at.z = z;
    actor->angle = actor->angleTo = yaw;
}

void bindActorToPlayerBody(Actor *actor) {
    Body *player = getTargetablePlayerBody();
    actor->body = player;
    placeActor(actor, player->x, player->y, player->z, player->angles.y);
    player->actor = actor;
    initializeActorBody(actor);
}

static int attachSpawnBody(Actor *actor, Spawn *spawn, BodyKind *kind) {
    actor->body = createBody(1);
    if (!actor->body) return 0;
    if (!assignBodyKind(actor->body, kind)) {
        destroyBody(actor->body);
        return 0;
    }
    Body *body = actor->body;
    body->what = body->side = actor->what;
    body->process = D_800B77F8;
    if (!(actor->flags & ACTOR_PICTURE)) body->flags |= BODY_THERE;
    body->actor = actor;
    playBodyAnimation(body, 0, PLAY_IMMEDIATELY);
    placeActor(actor, spawn->x, spawn->y, spawn->z, spawn->around);
    return 1;
}

static void resetScriptChoices(Script *program) {
    ScriptStep *step = program->steps;
    for (s32 i = 0; i < program->stepCount; ++i, ++step) {
        if ((step->what & ~STEP_SHORT) == CHOOSE_STEP && step->data >= 5)
            step->other = STEP_NONE;
    }
}

void markActorAsCrate(Actor *actor) {
    actor->state = ACTOR_CRATE;
}

// Native formations can supply a model and script outside the level tables.
Actor *createActorWithKind(Spawn *spawn, s32 number, s32 script, BodyKind *kind, Script *program) {
    Actor *actor = reserveActor();
    if (!actor) return NULL;
    fillMemoryBytes(actor, 0, sizeof(*actor));
    actor->spawn = spawn;
    actor->number = number;
    actor->kind = kind;
    actor->scriptNumber = script;
    actor->script = program;
    setActorWhat(actor, spawn->what == ENEMY_SPAWN_ALIAS ? ENEMY : spawn->what);
    actor->state = ACTOR_ACTS;
    actor->flags = spawn->flags;
    if (actor->flags & ACTOR_PLAYER) {
        actor->state = ACTOR_NO_BODY;
    } else if (!attachSpawnBody(actor, spawn, kind)) {
        removeListItem(D_8007A144, actor);
        return NULL;
    }

    actor->label = spawn->unk4;
    for (int i = 0; i < 3; ++i) actor->labels[i] = actor->label;
    actor->moves = spawn->unk5;
    actor->health = spawn->startingHealth;
    actor->speed = spawn->speed;
    actor->weight = spawn->unkA;
    actor->turnSpeed = (spawn->unkC * 3) >> 1;
    actor->sight = spawn->unkE;
    actor->pause = spawn->unk1A;
    actor->lean.y = spawn->around;
    actor->sound = actor->unk114 = -1;
    spawn->actor = actor;
    D_800B8234 = actor->stepNumber;
    actor->stepNumber = 0;
    resetScriptChoices(actor->script);
    if (actor->what == BODY_CRATE) {
        registerActorCrate(actor);
        markActorAsCrate(actor);
    }
    if (actor->body) initializeActorBody(actor);
    return actor;
}

Actor *createActorFromSpawn(Spawn *spawn, s32 number, s32 script) {
    Level *level = D_8009A9A0;
    if (spawn->kind >= level->kindCount) return NULL;
    BodyKind *kind = level->kinds[spawn->kind];
    if (!kind) return NULL;
    if (script == -1) script = spawn->script;
    return createActorWithKind(spawn, number, script, kind, level->scripts[script]);
}

static int withinSpawnRadius(const Spawn *spawn, const Body *player) {
    if (!spawn->radius) return 1;
    s32 x = spawn->x - player->x, y = spawn->y - player->y, z = spawn->z - player->z;
    // Truncate the total and radius separately before the strict comparison.
    return ((x*x + y*y + z*z) >> 12) < ((spawn->radius * spawn->radius) >> 12);
}

void spawnNearbyActors(void) {
    Body *player = getTargetablePlayerBody();
    if (!player) return;
    for (s32 i = 0; i < D_8009A9A0->spawnCount; ++i) {
        Spawn *spawn = D_8009A9A0->spawns[i];
        if ((spawn->flags & SPAWN_ON) && !spawn->made && withinSpawnRadius(spawn, player) &&
            combatStats.skill >= spawn->skill && createActorFromSpawn(spawn, i, -1))
            spawn->made = SPAWN_ACTIVE;
    }
}

static SVec facingVector(s32 yaw) {
    SVec direction = {0};
    direction.x = -lookupFixedSine(yaw);
    direction.y = lookupFixedCosine(yaw);
    return direction;
}

static int oppositeHalfPlane(SVec a, SVec b) {
    return ((a.x * b.x) >> 12) + ((a.y * b.y) >> 12) < 0;
}

static void bendOnImpact(Actor *actor, Body *source, s32 strength) {
    s32 yaw = (-strength * 682) >> 12;
    s32 pitch = (-strength * 568) >> 12;
    SVec incoming = facingVector(source->angles.y);
    if (oppositeHalfPlane(incoming, facingVector(actor->angle))) {
        pitch = -pitch;
        yaw = -yaw;
    }
    SVec lateral = facingVector(actor->angle + 1024);
    SVec offset = {source->x - actor->at.x, source->y - actor->at.y, 0, 0};
    if (oppositeHalfPlane(lateral, offset)) yaw = -yaw;
    setBoneRotationOffsetY(actor->body, 0, yaw);
    if (actor->bones[0] > 0) setBoneRotationOffsetX(actor->body, actor->bones[0], pitch);
}

static void applyImpulse(Actor *actor, Body *source, s32 force) {
    s16 x = source->x, y = source->y;
    s32 reach = 0;
    if (source->what == BODY_FORCE) {
        x = SHOT_OF(source)->from.x;
        y = SHOT_OF(source)->from.y;
        reach = 1152;
    }
    SVec direction = {actor->at.x - x, actor->at.y - y, 0, 0};
    s32 range = normalizeVectorAndGetLength(direction.x, direction.y, 0, &direction) - reach;
    if (range < 38) range = 38;
    if (range > 1024) range = 1024;
    s32 resistance = (actor->weight * range) >> 8;
    if (resistance) force = (s32)((u32)force << 12) / resistance;
    force >>= 9;
    if (force > 768) force = 768;
    SVec *push = &actor->body->push;
    push->x += (direction.x * 2 * force) >> 12;
    push->y += (direction.y * 2 * force) >> 12;
    push->z += (direction.z * 2 * force) >> 12;

    if ((source->what > BODY_SHOT && source->what <= BODY_EXPLOSION) ||
        source->weapon == THROW_WEAPON || source->weapon >= FIRST_HEAVY_WEAPON) {
        actor->state = ACTOR_THROWN;
        actor->flags |= ACTOR_FLIES;
        if (actor->health > 0) {
            s32 animation = findBodyAnimationByKind(actor->body, THROWN_ANIMATION);
            if (animation) actor->animNext = animation;
        }
    }
}

static int applyWeaponHit(Actor *actor, Body *source, s32 weapon) {
    s32 damage, canDouble, canBend, force;
    if (!lookupHitDamageAndFlags(weapon, actor->body->what != ENEMY,
                                 &damage, &canDouble, &canBend, &force)) return 0;
    if (source && canDouble && (actor->flags & ACTOR_HURT_TWICE)) damage *= 2;
    if (source && canBend && (actor->flags & ACTOR_BENDS) && !(actor->flags & ACTOR_KNOWS_HIT))
        bendOnImpact(actor, source, force);

    damage = saberDamage(actor, source, damage);
    actor->health -= damage;
    if (damage > 0) drillDamage(actor, source, weapon);
    if (force > 0 && source && actor->health > 0 && !(actor->flags & ACTOR_FIRM))
        applyImpulse(actor, source, force * 16);
    actor->until = D_8009A9A0->time + HIT_DELAY;
    if (actor->state == ACTOR_ACTS && damage > 0 && actor->health > 0) actor->state = ACTOR_HIT;
    actor->unk11C = 1;
    actor->hitBy = source;
    return 1;
}

static void collideWithPlayer(Actor *actor, Body *player) {
    if (player == actor->hitBy || !(actor->flags & ACTOR_HIT_BY_TOUCH)) return;
    s32 ratio = (s32)((u32)player->weight << 12) / actor->weight;
    s32 force = (ratio * 3072) >> 12;
    actor->state = ACTOR_HIT;
    actor->unk11C = 1;
    actor->hitBy = player;
    actor->until = D_8009A9A0->time + TOUCH_DELAY;
    if (actor->flags & ACTOR_BENDS) bendOnImpact(actor, player, force);
    if (!(actor->flags & ACTOR_FIRM)) applyImpulse(actor, player, force);
}

static void resolveBodyContact(Actor *actor, Body *source, s32 weapon, int player) {
    Body *body = actor->body;
    if (player && body->side >= BODY_WALKS_END && body->side < PICKUP_END && body->side != BODY_CRATE) {
        if (body->flags & BODY_TAKEN) {
            actor->stateBefore = 1;
            actor->health = 0;
        }
    } else if (body->part) {
        actor->unk11E = 1;
    } else if (player && !D_800B77C4.part) {
        collideWithPlayer(actor, source);
    } else if (source->part) {
        if (player && source->partWhat == GUARD) actor->unk11E = 1;
        else applyWeaponHit(actor, source, weapon);
    }
}

static void resolveForceWave(Actor *actor, Body *source) {
    if (actor->state == ACTOR_THROWN || actor->state == ACTOR_THROWN_7) return;
    if (actor->unk11D && D_8009A9A0->time < actor->until) return;
    actor->unk11D = 1;
    actor->until = D_8009A9A0->time + HIT_DELAY;
    if (!(actor->flags & ACTOR_FIRM)) applyImpulse(actor, source, 4096);
}

static void finishLethalContact(Actor *actor, Body *source) {
    if (!(actor->flags & ACTOR_KNOWS_DEATH)) actor->state = ACTOR_DIES;
    if (actor->unk11C && actor->what == ENEMY && source &&
        (source == getTargetablePlayerBody() || source->side == BODY_PLAYER))
        ++combatStats.kills;
    interruptSpeaker(actor->body);
    clearActorMeleeHitbox(actor);
}

s32 handleActorTouch(void) {
    const Touch *touch = &D_800B77C4;
    Actor *actor = touch->who->actor;
    Body *source = touch->by;
    s32 kind = touch->what, weapon = touch->weapon;
    if (actor->health <= 0 || actor->state == ACTOR_DEAD ||
        actor->state == ACTOR_HALTED || actor->state == ACTOR_CRATE) return 1;
    if (++D_800B81F0 >= 5) D_800B81F0 = 0;
    if (D_8009A9A0->time < actor->until && kind != BODY_BUMP && kind != BODY_FORCE) return 1;

    switch (kind) {
    case BODY_PLAYER:
    case ENEMY:
        resolveBodyContact(actor, source, weapon, kind == BODY_PLAYER);
        break;
    case GUARD:
        if (actor->body->part) {
            clearActorMeleeHitbox(actor);
            actor->unk11E = 1;
        }
        break;
    case BODY_BUMP:
    case CRUSH:
        if (actor->flags & ACTOR_GIVES_WAY) {
            actor->v.x += touch->x;
            actor->v.y += touch->y;
            actor->v.z += touch->z;
            actor->flags |= ACTOR_PUSHED;
            if (kind == CRUSH) --actor->health;
        }
        break;
    case STRIKE:
    case HEAVY_STRIKE:
        if (kind == STRIKE && !touch->byPart) break;
        if (touch->byPart && (actor->flags & ACTOR_DEFENDS)) {
            playActorSaberBlockEffects(actor, kind == STRIKE ? 2 : 1);
            actor->until = D_8009A9A0->time + CLASH_DELAY;
            return 1;
        }
        if (kind == HEAVY_STRIKE || source->part) applyWeaponHit(actor, source, weapon);
        if (kind == HEAVY_STRIKE) {
            actor->state = ACTOR_HIT_10;
            actor->until = D_8009A9A0->time + HEAVY_DELAY;
        }
        break;
    case BODY_FORCE:
        resolveForceWave(actor, source);
        break;
    case BODY_EXPLOSION:
        actor->until = D_8009A9A0->time + BLAST_DELAY;
        applyImpulse(actor, source, touch->force);
        actor->unk11C = 1;
        actor->health -= 25;
        if (actor->health < 0) actor->state = ACTOR_ACTS;
        break;
    case LIGHTNING:
        applyWeaponHit(actor, source, LIGHTNING_WEAPON);
        if (actor->health > 0 && (actor->flags & ACTOR_HELD_BY_SHOCK)) {
            startActorShock(actor);
            return 1;
        }
        break;
    default:
        if (kind < BODY_SHOT || kind >= BODY_SHOTS_END) return 0;
        if (actor->flags & ACTOR_DEFENDS) {
            playActorSaberBlockEffects(actor, 0);
            return 1;
        }
        if (applyWeaponHit(actor, source, weapon) && actor->what == ENEMY &&
            source && source->side == BODY_PLAYER) ++combatStats.hits;
    }
    if (actor->health <= 0) finishLethalContact(actor, source);
    return 1;
}

// The frame loop and script error paths share this selection. A forced
// selection scores zero, ahead of every proximity score (including ties).
void resetActorDebugSelection(void) {
    Actor *previous = D_800B7820;
    D_800B7800 = FAR_AWAY;
    D_800B81F4 = 0;
    D_800B7820 = NULL;
    D_800B81F0 = 0;
    D_800B781C = previous;
}

void selectActorForDebug(Actor *actor) {
    D_800B7820 = actor;
    D_800B7800 = 0;
}

void trackNearestActorForDebug(Actor *actor) {
    Body *player = getTargetablePlayerBody();
    s16 x = player ? player->x : D_8007A08C->at[0];
    s16 y = player ? player->y : D_8007A08C->at[1];
    s16 z = player ? player->z : D_8007A08C->at[2];
    s32 dx = x - actor->at.x, dy = y - actor->at.y, dz = 2 * (z - actor->at.z);
    s32 score = ((dx*dx) >> 12) + ((dy*dy) >> 12) + ((dz*dz) >> 12) + 1;
    if (score < D_800B7800) {
        D_800B7800 = score;
        D_800B7820 = actor;
    }
}

void inspectSharedActorVariablesStub(void) {
    getTargetablePlayerBody();
}

void inspectSelectedActorStub(void) {}
