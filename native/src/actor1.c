#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", saveActorState);
#else
#include "actor.h"
#include "shot.h"
#include "task.h"

#define ACTORS_VERSION 7
/* the game's flags, a bit each: what was done, and what one has (menu2.c); */
#define FLAGS 10000
typedef struct {
    u8 bits[FLAGS / 8];
} GameFlags;
SIZE(GameFlags, 1250);
extern GameFlags D_800B7D0C;
extern GameFlags D_800B7828; /* and as they were when the level began */
extern List* D_8007A144;     /* the actors */
/* four numbers of the scripts' that can be something else for a while (setTemporaryActorVariable): what they are, until when, what
 * they were */
extern s32 D_800B81F8[4], D_800B8214[4], D_800B8224[4];
/* The enemies in a saved game: this, the flags (twice), each enemy with what its body looks like, each spawn */
typedef struct {
    /* 0x00 */ s32 count, spawnCount;
    /* 0x08 */ s32 numbers[4], before[4], until[4];
} SavedActors; /* size = 0x38 */
SIZE(SavedActors, 0x38);
typedef struct {
    /* 0x00 */ s16 number, state;
    /* 0x04 */ s32 flags;
    /* 0x08 */ s16 health, scriptNumber, stepNumber, unk30;
    /* 0x10 */ s16 vars[5];
    /* 0x1A */ s16 text;
    /* 0x1C */ s32 timer, unk44;
    /* 0x24 */ s16 label, labels[3];
    /* 0x2C */ s8 stateBefore;
    /* 0x2D */ u8 unk11C, unk11D, unk11F;
    /* 0x30 */ u8 walks;
    /* 0x31 */ s8 moves;
    /* 0x32 */ s16 speed, angle, angleTo, turns;
    /* 0x3A */ u16 what;
    /* 0x3C */ SVec to, lean, at, v; /* (their pads are not set, */
    /* 0x5C */ s16 anim, animNext;
    /* 0x60 */ s32 unk60;            /* nor this) */
    /* 0x64 */ s32 time;
    /* 0x68 */ s16 weight, turnSpeed, sight;
    /* 0x6E */ s16 lookSize;         /* what follows; 0: nothing */
    /* 0x70 */ s32 halo;             /* less than 0: none */
    /* 0x74 */ u32 haloColor;
    /* 0x78 */ s32 haloSize;
    /* 0x7C */ s16 frames, unk7E;    /* (nor this) */
} SavedActor; /* size = 0x80 */
AT(SavedActor, stateBefore, 0x2C);
AT(SavedActor, to, 0x3C);
AT(SavedActor, time, 0x64);
AT(SavedActor, halo, 0x70);
AT(SavedActor, frames, 0x7C);
SIZE(SavedActor, 0x80);
typedef struct {
    u16 made, flags;
} SavedSpawn;
#define SAVED_FIRST ((s32)(sizeof(SavedActors) + 2 * sizeof(GameFlags)))
void* firstListItem(List* list); /* from the first one on: */
void* nextListItem(List* list); /* the next one */
s32 writeTaskSaveHeader(Task* task, s32 size, s32 version); /* the head of a part's data into the saved game, */
s32 writeTaskSaveData(void* data, s32 size);              /* and data */
s32 readTaskSaveData(void* to, s32 size);                /* data from there; 0: there is no more */
s32 saveBodyAppearance(Body* b, void** save);              /* what a body looks like (body.c): the size; where it is */
s32 restoreBodyAppearance(Body* b, void* save);
u32 getHaloPackedColor(s32 halo);
s32 getHaloSize(s32 halo);
/* they are saved */
s32 saveActorState(Task* task) {
    SavedActors head;
    SavedActor saved;
    SavedSpawn savedSpawn;
    void* look;
    Actor* actor;
    s32 i, count, size, spawnCount;
    /* Those that are only seen do not set these three: they get what the one before them had, and the first of them all
     * this. (In the original it is what was on the stack, an address, and as such less than 0: no halo. They are read.) */
    saved.halo = -1;
    saved.haloColor = 0;
    saved.haloSize = 0;
    size = SAVED_FIRST;
    count = 0;
    firstListItem(D_8007A144);
    while ((actor = nextListItem(D_8007A144)) != NULL) {
        count++;
        size += sizeof(SavedActor);
        if (actor->state != ACTOR_NO_BODY && !(actor->flags & ACTOR_PICTURE)) {
            size += saveBodyAppearance(actor->body, &look);
        }
    }
    spawnCount = D_8009A9A0->spawnCount;
    writeTaskSaveHeader(task, size + spawnCount * sizeof(SavedSpawn), ACTORS_VERSION);
    head.count = count;
    head.spawnCount = spawnCount;
    for (i = 0; i < 4; i++) {
        head.numbers[i] = D_800B81F8[i];
        head.before[i] = D_800B8224[i];
        head.until[i] = D_800B8214[i];
    }
    writeTaskSaveData(&head, sizeof(head));
    writeTaskSaveData(&D_800B7D0C, sizeof(D_800B7D0C));
    writeTaskSaveData(&D_800B7828, sizeof(D_800B7828));
    firstListItem(D_8007A144);
    while ((actor = nextListItem(D_8007A144)) != NULL) {
        saved.number = actor->number;
        saved.scriptNumber = actor->scriptNumber;
        saved.state = actor->state;
        saved.flags = actor->flags;
        saved.stateBefore = actor->stateBefore;
        saved.health = actor->health;
        saved.stepNumber = actor->stepNumber;
        saved.unk30 = actor->place;
        for (i = 0; i < 5; i++) {
            saved.vars[i] = actor->vars[i];
        }
        saved.timer = actor->timer;
        saved.unk44 = actor->unk44;
        saved.text = actor->text;
        saved.label = actor->label;
        saved.labels[0] = actor->labels[0];
        saved.labels[1] = actor->labels[1];
        saved.labels[2] = actor->labels[2];
        saved.moves = actor->moves;
        saved.speed = actor->speed;
        saved.angle = actor->angle;
        saved.angleTo = actor->angleTo;
        saved.turns = actor->turns;
        saved.walks = actor->walks;
        saved.to.x = actor->to.x;
        saved.to.y = actor->to.y;
        saved.to.z = actor->to.z;
        saved.lean.x = actor->lean.x;
        saved.lean.y = actor->lean.y;
        saved.lean.z = actor->lean.z;
        saved.at.x = actor->at.x;
        saved.at.y = actor->at.y;
        saved.at.z = actor->at.z;
        saved.v.x = actor->v.x;
        saved.v.y = actor->v.y;
        saved.v.z = actor->v.z;
        saved.anim = actor->anim;
        saved.animNext = actor->animNext;
        saved.time = actor->time;
        saved.weight = actor->weight;
        saved.turnSpeed = actor->turnSpeed;
        saved.sight = actor->sight;
        saved.what = actor->what;
        saved.frames = actor->frames;
        saved.unk11C = actor->unk11C;
        saved.unk11D = actor->unk11D;
        saved.unk11F = actor->unk11F;
        saved.lookSize = 0;
        if (actor->state != ACTOR_NO_BODY && !(actor->flags & ACTOR_PICTURE)) {
            Body* body = OR_RAM(actor->body); /* (always there, as far as one can see) */
            saved.halo = body->halo;
            if (saved.halo >= 0) {
                saved.haloColor = getHaloPackedColor(saved.halo);
                saved.haloSize = getHaloSize(saved.halo);
            }
            saved.lookSize = saveBodyAppearance(actor->body, &look);
        }
        writeTaskSaveData(&saved, sizeof(saved));
        if (saved.lookSize != 0) {
            writeTaskSaveData(look, saved.lookSize);
        }
    }
    for (i = 0; i < spawnCount; i++) {
        Spawn* s = D_8009A9A0->spawns[i];
        savedSpawn.made = s->made;
        savedSpawn.flags = s->flags;
        writeTaskSaveData(&savedSpawn, sizeof(savedSpawn));
    }
    return TASK_DONE;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", loadActorState);
#else
s32 removeLevelActors(void);                              /* all actors go */
Actor* createActorFromSpawn(Spawn* s, s32 number, s32 script); /* one is made (script -1: the spawn's); NULL: it cannot be */
s32 createBodyHalo(Body* b, void* owner);                /* a halo */
void setHaloPackedColor(s32 halo, u32 color);
void setHaloSize(s32 halo, s32 size);
void bindActorToPlayerBody(Actor* actor);                       /* ACTOR_PLAYER: it gets the player's body */
/* An actor goes, and so does its body (why 14: it stays and lies there; 3, and ACTOR_PLAYER: the body stays). Its spawn
 * makes no other one if it is dead (1, 14) */
void despawnActor(Actor* actor, s32 why);
/* the actor's body where it is, */
static inline void moveBody(Body* b, Actor* actor) {
    b->lastX = b->x;
    b->lastY = b->y;
    b->lastZ = b->z;
    b->x = actor->at.x;
    b->y = actor->at.y;
    b->z = actor->at.z;
}
/* and as it stands */
static inline void turnBody(Body* b, Actor* actor) {
    b->lastAngles.x = b->angles.x;
    b->lastAngles.y = b->angles.y;
    b->lastAngles.z = b->angles.z;
    b->angles.x = actor->lean.x;
    b->angles.y = actor->lean.y;
    b->angles.z = actor->lean.z;
}
/* and they come back from a saved game */
s32 loadActorState(s32 version) {
    SavedActors head;
    SavedActor saved;
    SavedSpawn savedSpawn;
    s32 look[26]; /* (as much as the original has; body.c's is 28 bytes) */
    s32 i, spawnCount;
    s32 answer = TASK_DONE;
    if (version != ACTORS_VERSION) {
        return TASK_FAILED;
    }
    removeLevelActors();
    if (readTaskSaveData(&head, sizeof(head)) == 0) {
        return TASK_FAILED;
    }
    for (i = 0; i < 4; i++) {
        D_800B8214[i] = head.until[i];
        D_800B8224[i] = head.before[i];
        D_800B81F8[i] = head.numbers[i];
    }
    if (readTaskSaveData(&D_800B7D0C, sizeof(D_800B7D0C)) == 0 || readTaskSaveData(&D_800B7828, sizeof(D_800B7828)) == 0) {
        return TASK_FAILED;
    }
    for (i = 0; i < head.count; i++) {
        Spawn* s;
        Actor* actor;
        s32 k;
        if (readTaskSaveData(&saved, sizeof(saved)) == 0) {
            return TASK_FAILED;
        }
        s = D_8009A9A0->spawns[saved.number];
        if (saved.what == 16) { /* (a crate) */
            s->x = saved.at.x;
            s->y = saved.at.y;
            s->z = saved.at.z;
        }
        actor = createActorFromSpawn(s, saved.number, saved.scriptNumber);
        if (actor == NULL) {
            return TASK_FAILED;
        }
        s->made = 1;
        actor->number = saved.number;
        actor->state = saved.state;
        actor->flags = saved.flags;
        actor->stateBefore = saved.stateBefore;
        actor->health = saved.health;
        actor->stepNumber = saved.stepNumber;
        actor->place = saved.unk30;
        for (k = 0; k < 5; k++) {
            actor->vars[k] = saved.vars[k];
        }
        actor->timer = saved.timer;
        actor->unk44 = saved.unk44;
        actor->text = saved.text;
        actor->label = saved.label;
        actor->labels[0] = saved.labels[0];
        actor->labels[1] = saved.labels[1];
        actor->labels[2] = saved.labels[2];
        actor->moves = saved.moves;
        actor->speed = saved.speed;
        actor->angle = saved.angle;
        actor->angleTo = saved.angleTo;
        actor->turns = saved.turns;
        actor->walks = saved.walks;
        actor->to.x = saved.to.x;
        actor->to.y = saved.to.y;
        actor->to.z = saved.to.z;
        actor->lean.x = saved.lean.x;
        actor->lean.y = saved.lean.y;
        actor->lean.z = saved.lean.z;
        actor->at.x = saved.at.x;
        actor->at.y = saved.at.y;
        actor->at.z = saved.at.z;
        actor->v.x = saved.v.x;
        actor->v.y = saved.v.y;
        actor->v.z = saved.v.z;
        actor->anim = saved.anim;
        actor->animNext = saved.animNext;
        actor->time = saved.time;
        actor->weight = saved.weight;
        actor->turnSpeed = saved.turnSpeed;
        actor->sight = saved.sight;
        actor->frames = saved.frames;
        actor->unk11C = saved.unk11C;
        actor->unk11D = saved.unk11D;
        actor->unk11F = saved.unk11F;
        actor->until = 0;
        if (actor->state != ACTOR_NO_BODY) {
            Body* body = OR_RAM(actor->body); /* (none: ACTOR_PLAYER, before bindActorToPlayerBody) */
            moveBody(body, actor);
            turnBody(body, actor);
            body->weight = actor->weight;
            if (saved.halo >= 0) {
                body->halo = createBodyHalo(actor->body, actor);
                setHaloPackedColor(body->halo, saved.haloColor);
                setHaloSize(body->halo, saved.haloSize);
            }
            if (saved.what != 0) {
                setActorWhat(actor, saved.what);
                body->what = actor->what;
            }
            if (actor->flags & ACTOR_PLAYER) {
                bindActorToPlayerBody(actor);
            }
        }
        if (saved.lookSize > 0) {
            if (readTaskSaveData(look, saved.lookSize) == 0) {
                return TASK_FAILED;
            }
            restoreBodyAppearance(actor->body, look);
        }
        if (actor->state == ACTOR_DEAD) {
            despawnActor(actor, 1);
        }
    }
    spawnCount = head.spawnCount;
    if (D_8009A9A0->spawnCount < spawnCount) {
        spawnCount = D_8009A9A0->spawnCount;
        answer = TASK_FAILED;
    }
    for (i = 0; i < spawnCount; i++) {
        Spawn* s = D_8009A9A0->spawns[i];
        if (readTaskSaveData(&savedSpawn, sizeof(savedSpawn)) == 0) {
            return TASK_FAILED;
        }
        s->made = savedSpawn.made;
        s->flags = (s->flags & 0xFFFF0000) | savedSpawn.flags;
    }
    return answer;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", syncHaltedActorBodies);
#else
/* a saved game was loaded: those that stand still (a gun the player is at: suspendActor) are where they were */
s32 syncHaltedActorBodies(void) {
    Actor* actor;
    firstListItem(D_8007A144);
    while ((actor = nextListItem(D_8007A144)) != NULL) {
        if (actor->state == ACTOR_HALTED) {
            turnBody(actor->body, actor);
            moveBody(actor->body, actor);
        }
    }
    return TASK_DONE;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", updateActors);
#else
extern s32 D_800B7804;             /* they stand still */
extern s32 D_800B8210, D_800B820C; /* how many there are in this frame, and the most there have been */
extern s32 D_8007A1C0;             /* so many frames yet (bufferActivatePress) */
extern s32 D_8007A148;
Body* getTargetablePlayerBody(void);         /* the player; NULL: he is not there */
void spawnNearbyActors(void);          /* those come that are to be there */
s32 findBodyAnimationByKind(Body* b, s32 what);          /* which of its animations is for that? 0: none */
#define ANIM_DIES 1
#define ANIM_HIT 2
#define ANIM_THROWN 3
#define ANIM_LANDS 5
AnimTrack* getBodyAnimationTrack(Body* b, s32 second); /* the track it is on */
s32 isBodyShocked(Body* b);                    /* lightning is all over it */
void setCameraTarget(FaceHit* under, SVec* at, s32 angle, s32 turns); /* (the player's camera wants to know) */
void runActorScript(Actor* actor);
void prepareActorFrame(Actor* actor);
void applyActorMovementAndAnimation(Actor* actor);
s32 updateThrownActorMomentum(Actor* actor);
void resetActorDebugSelection(void);
void trackNearestActorForDebug(Actor* actor);
void inspectSharedActorVariablesStub(void);
void selectActorForDebug(Actor* actor);
void inspectSelectedActorStub(void);
s32 updateActorFall(Actor* actor, s32 thrown); /* it falls: 1: it is down */
void clearActorMeleeHitbox(Actor* actor);            /* its body hits nobody */
void restoreExpiredActorVariables(void);
void endActorShock(Actor* actor);
void updateShockedActor(Actor* actor);
s32 tryGiveScriptControlOfPlayer(void);                     /* the player can act */
void setPlayerPositionAndHeading(SVec* at, s32 angle);     /* the player's place */
/* has its animation come to its end? */
static inline s32 animEnded(Actor* actor) {
    return getBodyAnimationTrack(actor->body, 0)->marks & MARK_ENDED;
}
/* the process: all of them, in each frame */
s32 updateActors(void) {
    Body* player;
    Actor* actor;
    s32 anim;
    if (!D_800B7790->started) {
        D_800B7790->touched = FN(handleActorTouch);
        D_800B7790->started = 1;
    }
    if (D_800B7804) {
        return D_8007A148;
    }
    player = getTargetablePlayerBody();
    resetActorDebugSelection();
    restoreExpiredActorVariables();
    spawnNearbyActors();
#ifdef TPM_PORT
    invalidateActorTargets();
#endif
    firstListItem(D_8007A144);
    D_800B8210 = 0;
    while ((actor = nextListItem(D_8007A144)) != NULL) {
        D_800B8210++;
        if (actor->state == ACTOR_HALTED) {
            continue;
        }
        if (actor->flags & ACTOR_PLAYER) {
            if (tryGiveScriptControlOfPlayer()) {
                bindActorToPlayerBody(actor);
                actor->state = ACTOR_ACTS;
            } else if (actor->state == ACTOR_NO_BODY) {
                continue;
            }
            setPlayerPositionAndHeading(&actor->at, actor->angle);
        }
        if (actor->flags & 0x8000) {
            selectActorForDebug(actor);
        }
        prepareActorFrame(actor);
        switch (actor->state) {
        case ACTOR_ACTS:
            runActorScript(actor);
            break;
        case ACTOR_HIT:
        case ACTOR_HIT_10:
            if ((actor->flags & ACTOR_KNOWS_HIT) || actor->health <= 0) {
                actor->state = ACTOR_ACTS;
                break;
            }
            anim = findBodyAnimationByKind(actor->body, ANIM_HIT);
            if (anim == 0) {
                actor->state = ACTOR_DAZED;
            } else if (actor->anim != anim) {
                actor->animNext = anim;
            } else if (animEnded(actor)) {
                actor->until = 0;
                getBodyAnimationTrack(actor->body, 0)->marks &= ~MARK_ENDED;
                actor->state = ACTOR_ACTS;
            }
            break;
        case ACTOR_DAZED:
            if (actor->until < D_8009A9A0->time || actor->health <= 0) {
                actor->state = ACTOR_ACTS;
            }
            break;
        case ACTOR_THROWN:
            if (updateThrownActorMomentum(actor) == 0) {
                actor->state = ACTOR_THROWN_7;
                actor->flags &= ~ACTOR_FLIES;
                actor->v.z -= 2;
                if (actor->moves >= 2 || actor->health <= 0) {
                    actor->state = ACTOR_ACTS;
                }
            }
            break;
        case ACTOR_THROWN_7:
            if (actor->under.distance == FAR_AWAY || actor->under.distance < -384) {
                actor->time = 0;
                actor->state = ACTOR_FALLS;
            }
            if (updateActorFall(actor, 1)) {
                actor->state = ACTOR_LANDS;
                if (actor->flags & ACTOR_KNOWS_FORCE) {
                    actor->state = ACTOR_ACTS;
                }
            }
            break;
        case ACTOR_FALLS:
            actor->flags &= ~ACTOR_STANDS;
            if (updateActorFall(actor, 0)) {
                actor->state = ACTOR_LANDS;
                if (actor->health <= 0) {
                    actor->state = (actor->flags & ACTOR_KNOWS_DEATH) ? ACTOR_ACTS : ACTOR_GOES_13;
                }
            } else {
                if (actor->v.z < -2303 && (u32)actor->time < 4096) {
                    actor->time = 4505;
                }
                if ((u32)actor->time > 6144) {
                    actor->health = 0;
                    actor->state = ACTOR_ACTS;
                }
            }
            if (actor->state == ACTOR_ACTS && (actor->flags & ACTOR_SHOCK)) {
                actor->health = 0;
            }
            break;
        case ACTOR_LANDS:
            actor->animNext = findBodyAnimationByKind(actor->body, ANIM_LANDS);
            if (actor->animNext == 0 || (actor->anim == actor->animNext && animEnded(actor))) {
                actor->state = ACTOR_ACTS;
            }
            break;
        case ACTOR_DIES:
            actor->body->what = 0;
            actor->body->flags &= ~2;
            clearActorMeleeHitbox(actor);
            actor->animNext = findBodyAnimationByKind(actor->body, ANIM_DIES);
            if (actor->anim == actor->animNext) {
                actor->body->skeleton->anim->tracks[actor->body->track].marks |= MARK_HOLD;
            }
            if (actor->animNext <= 0 || (actor->anim == actor->animNext && animEnded(actor))) {
                getBodyAnimationTrack(actor->body, 0)->marks &= ~MARK_ENDED;
                actor->state = ACTOR_DEAD;
            }
            break;
        case ACTOR_DEAD:
            actor->body->what = 0;
            actor->body->flags &= ~2;
            if ((u32)actor->time <= 0xB4000) {
                break;
            } /* and after a while it goes: */
        case ACTOR_GOES:
        case ACTOR_GOES_13:
            actor->stateBefore = 1;
            break;
        case ACTOR_SHOCKED:
            if (isBodyShocked(actor->body) == 0) {
                endActorShock(actor);
            } else {
                updateShockedActor(actor);
            }
            break;
        }
        applyActorMovementAndAnimation(actor);
#ifdef TPM_PORT
        refreshBattleTarget(actor);
#endif
        trackNearestActorForDebug(actor);
        if (actor->flags & ACTOR_PLAYER) {
            setCameraTarget(&actor->under, &actor->at, actor->angle, actor->turns << 12);
        }
        if (actor->stateBefore == 7) {
            despawnActor(actor, 3);
        } else if (actor->stateBefore != 0) {
            despawnActor(actor, 1);
        } else {
            s32 far = actor->spawn->unk16;
            if (far != 0 && player != NULL && actor->state != ACTOR_CRATE) {
                s32 dx = actor->at.x - player->x;
                s32 dy = actor->at.y - player->y;
                s32 dz = actor->at.z - player->z;
                if ((dx * dx + dy * dy + dz * dz) >> 12 >= (far * far) >> 12) {
                    despawnActor(actor, 0);
                }
            }
        }
    }
    if (D_8007A1C0 != 0) {
        D_8007A1C0--;
    }
    inspectSelectedActorStub();
    inspectSharedActorVariablesStub();
    if (D_800B820C < D_800B8210) {
        D_800B820C = D_800B8210;
    }
    return D_8007A148;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", clearGameFlags);
#else
/* a new game: nothing was done yet */
void clearGameFlags(void) {
    fillMemoryBytes(&D_800B7D0C, 0, sizeof(D_800B7D0C));
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", snapshotLevelStartFlags);
#else
/* a level begins, */
s32 snapshotLevelStartFlags(void) {
    D_800B7828 = D_800B7D0C;
    return TASK_DONE;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", restoreLevelStartFlags);
#else
/* and begins again: what was done in it is not */
s32 restoreLevelStartFlags(void) {
    D_800B7D0C = D_800B7828;
    return TASK_DONE;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", updateThrownActorMomentum);
#else
/* ACTOR_THROWN: it slows down, 15% in each frame; 0: it does not fly any longer */
s32 updateThrownActorMomentum(Actor* actor) {
    s32 flies = actor->health > 0;
    SVec push = actor->body->push;
    s32 anim;
    actor->v.x += push.x;
    actor->v.y += push.y;
    actor->v.z += push.z;
    if (actor->under.distance == FAR_AWAY) {
        flies = 0;
    }
    push.x = push.x * 3481 >> 12;
    push.y = push.y * 3481 >> 12;
    push.z = push.z * 3481 >> 12;
    anim = findBodyAnimationByKind(actor->body, ANIM_THROWN);
    if (anim != 0 && actor->anim == anim && animEnded(actor)) {
        flies = 0;
    }
    if ((push.x * push.x >> 12) + (push.y * push.y >> 12) + (push.z * push.z >> 12) < 20) {
        push.x = push.y = push.z = 0;
        if (anim == 0) {
            flies = 0;
        }
    }
    actor->body->push = push;
    return flies;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", runActorScript);
#else
/* What the steps of a script are (what & 0x7F). Those that ask are marked ?: if the answer is no it goes on with `other`.
 * d: their data. `whom`: 0: the player, 1: the nearest enemy..., 4 and more: one of spawn->others. */
enum {
    STEP_LABEL = 1,        /* a label is here: its steps are those after it (nobody comes to it itself) */
    STEP_SET_LABEL,        /* the actor has another label from now on: d[0] */
    STEP_GO,               /* ? to whom d[0], with animation d[1], as near as d[2]; it is there */
    STEP_ANIM,             /* ? animation d[1], d[0]: an angle to turn by, 0x8000: to; it is over */
    STEP_NEAR,             /* ? the distance to whom d[0], compared (d[1]) with d[2] */
    STEP_SEES,             /* ? whom d[0], in direction d[1], so wide: d[2] */
    STEP_DEAD,             /* ? (once) */
    STEP_LABEL_BEFORE,     /* it gets the one back that it had before */
    STEP_TO_LABEL,         /* it goes on at its label */
    STEP_END,              /* (with STEP_SHORT) */
    STEP_NOTHING,
    STEP_SET,              /* variable d[0]: d[1] */
    STEP_LESS,
    STEP_MORE,
    STEP_COMPARE,          /* ? variable d[0], compared (d[1]) with d[2] */
    STEP_CHOOSE,           /* one of the STEP_CHOICEs that follow: the one with the value of variable d[0], */
    STEP_CHOICE,           /* or d[0] is CHOOSE_ */
    STEP_NUMBER,           /* the level's (setTemporaryActorVariable) */
    STEP_NUMBER_IS,        /* ? */
    STEP_NUMBER_FOR,       /* for a time */
    STEP_SHOOT,
    STEP_STRIKE,           /* ? with one hand */
    STEP_STRIKE_2,         /* ? or with the other */
    STEP_DEFEND,
    STEP_SIDESTEP,         /* ? */
    STEP_JUMP,             /* ? */
    STEP_DIE,              /* d[0]: DIE_ */
    STEP_HIT,              /* ? d[0]: 1: by the Force, 2: lightning is all over it, else by anything */
    STEP_HEALTH,           /* ? compared (d[0]) with d[1] */
    STEP_FREE_LINE,        /* ? nothing is between it and whom d[0] */
    STEP_SHOT_NEAR,        /* ? */
    STEP_SPEED,
    STEP_MOVES,
    STEP_WEIGHT,
    STEP_SET_WHAT,         /* what spawn->others[d[0]] is: d[1] */
    STEP_WHAT,             /* ? */
    STEP_TURN_SPEED,
    STEP_ROUTE,            /* it is at a point of its way: d[0] */
    STEP_SET_HEALTH,
    STEP_SIZE,             /* its radius d[0] and height d[1]; 0: its kind's */
    STEP_BONE,             /* a bone is seen, or not */
    STEP_EFFECT,           /* d[0], where bone d[2] is */
    STEP_FLAG,             /* d[0]: which, d[1]: on or off */
    STEP_PART,             /* a bit for spawn->unk38[d[0]] in a table of the level's (as triggerMoversFromGroundFace) */
    STEP_FACES,            /* and one for the level's faces of the number spawn->unk3C[d[0]]: d[1] */
    STEP_TRIGGER,
    STEP_EMITTER,
    STEP_TIMER,
    STEP_TIME,             /* ? the time since then, compared (d[0]) with d[1] */
    STEP_SOUND,            /* d[0]; d[1]: how near the camera should be, but it is not kept to (startSound) */
    STEP_CALCULATE,        /* variable d[0], d[1]: how (modifyActorScriptVariable), d[2]: with that */
    STEP_ANIM_2,           /* another animation at the same time: d[0]; */
    STEP_ANIM_2_OVER,      /* ? */
    STEP_SPECIAL,          /* ? something of this level's (applyLevelScriptEffect) */
    STEP_TOUCH,            /* ? as if it had hit whom d[0] */
    STEP_TALK,             /* text d[2], and the player answers: each STEP_ANSWER that follows is one; */
    STEP_ANSWER,           /* it goes on after the one that he has chosen */
    STEP_TALK_END,
    STEP_SAY,              /* text d[1] */
    STEP_SET_DONE,         /* flag d[0] of the game's: d[1]; */
    STEP_DONE,             /* ? */
    STEP_CAMERA,           /* one of the level's: d[0]; less than 0: the player's */
    STEP_IS,               /* ? something: d[0] (evaluateActorScriptCondition) */
    STEP_CAMERA_SCENE,
    STEP_ACT,              /* the player does something where spawn->others[d[1]] is */
    STEP_MAKE,             /* spawn->others[d[0]] comes, with script d[1] */
    STEP_PART_ON,
    STEP_PART_OFF,
    STEP_FACES_ON,
    STEP_FACES_OFF,
    STEP_71,               /* (there is none) */
    STEP_DONE_ON,
    STEP_DONE_OFF,
    STEP_SIGHT
};
#define STEP(S) ((S)->what & 0x7F)
#define CHOOSE_ANY 5     /* any but the one before, */
#define CHOOSE_NEXT 6    /* or the one after it (`other` is its number) */
#define CHOOSE_NONE 999999
#define TALK_NONE 2      /* (what comes of STEP_TALK) */
enum { DIE_GOES, DIE_1, DIE_PIECES, DIE_SHOT_36, DIE_EXPLODES, DIE_LIES, DIE_PIECES_6, DIE_2 };
/* An s16 that is a structure of its own, by value: the original has it in the register's upper half */
#define ALONE(X) ((X) << 16)
#define OVER_PLAYS 2
extern s32 D_800B6AD8;   /* the game is over (main.c) */
extern s32 D_800B8234;   /* the actor's stepNumber before; nobody reads it, nor these: */
extern s32 D_800B7824;
extern s32 D_800B7800;   /* (trackNearestActorForDebug) how far the nearest one is, */
extern Actor* D_800B7820; /* and who */
extern s32 D_800B7818;   /* a script was not understood */
extern s16 D_800B77FC;   /* a sound's channel nobody asks for */
extern Body* D_800B84F4; /* who talks, */
extern s32 D_800B84F8;   /* if somebody does */
s32 ratan2(s32 y, s32 x);
s32 computeShortestAngleDelta(s32 from, s32 to); /* how far an angle is from another: -2048..2048 */
void playActorBoneEffect(Actor* actor, s32 what, s32 unused, s32 bone);
/* the steps: the script's */
s32 moveActorTowardGoal(Actor* actor, s32 whom, s32 anim, s32 near);
s32 advanceActorScriptAnimation(Actor* actor, s32 goesOn);
s32 checkActorTargetDistance(Actor* actor, s32 whom, s32 compare, s32 distance);
s32 checkActorViewCone(Actor* actor, s32 whom, s32 direction, s32 width);
s32 resolveActorTarget(Actor* actor, SVec* at, s32 whom); /* where he is; 0: he is not there */
s32 compareActorAttributes(s32 a, s32 how, s32 b);            /* compares, */
s32 compareActorScriptValues(s32 a, s32 how, s32 b);            /* the same, */
void modifyActorScriptVariable(s16* a, s32 how, s32 b);          /* and calculates */
void setSharedActorVariable(s32 n, s32 number);
s32 checkSharedActorVariable(s32 n, s32 number);
void setTemporaryActorVariable(s32 n, s32 number, s32 time);
void aimAndFireActorWeapon(Actor* actor, s32 a, s32 b, s32 c, s32 d);
s32 updateActorMeleeStrike(Actor* actor, s32 whom, s32 b, s32 c, s32 bone);
void defendActorAgainstStrike(Actor* actor, s32 a, s32 b, s32 c);
void defendActorAgainstShot(Actor* actor, s32 anim);
s32 updateActorSidestep(Actor* actor, s32 anim, s32 speed);
s32 updateActorJump(Actor* actor, s32 anim, s32 speed, s32 a);
s32 hasActorLineOfSight(Actor* actor, s32 whom);
s32 checkActorHostileShotDistance(Actor* actor, s32 compare, s32 distance);
void setActorWaypoint(Actor* actor, s32 point);
void handleActorBoneCommandStub(void);
s32 tryActorTouchAttack(Actor* actor, s32 whom, s32 a, s32 b, s32 c, s32 d);
s32 applyLevelScriptEffect(Actor* actor, u32 what, s32 a, s32 b);
s32 evaluateActorScriptCondition(Actor* actor, s32 what, s32 a);
/* the level's */
Actor* getActorBySpawnIndex(s32 n);                     /* who has come from spawn n */
void markActorLevelPart(Actor* actor, s32 on, s32 n);
void setActorFaceGroupFlag(Actor* actor, s32 on, s32 n);
void setActorTriggerEnabled(Actor* actor, s32 on, s32 n);
void setActorSoundEmitterEnabled(Actor* actor, s32 on, s32 n);
s32 checkActorArrival(Actor* actor, s16* at, s32 near); /* 1: it is near; else less than 0 */
s32 shouldActorTrackSoundChannel(s32 n);                        /* a sound that goes on (SND_...) */
void playActorLevelSound(s32 n, s16* owner, SVec* at); /* one of the level's sounds begins */
void getSpawnedActorPosition(s32 n, SVec* at, Body** b);   /* where the one from spawn n is */
void requestPlayerCharacterChange(s32 what, s16* at, s32 angle);
/* the body */
s32 playBodyAnimation(Body* b, s32 anim, s32 how);   /* one of its animations begins, */
s32 playBodyOverlayAnimation(Body* b, s32 anim, s32 how);   /* another one over it */
#define ANIM_BLENDS 4
void setBodyBoneVisibility(Body* b, s32 bone, s32 how);
void toggleSkeletonBreakup(Skeleton* s);                 /* it comes apart */
/* the camera, */
void overrideLevelCamera(s32 n);
void clearLevelCameraOverride(void);
void setCinematicLetterbox(s32 a);
/* and talking (hud.c) */
s32 hasDialogInputPriority(s32 a);        /* somebody talks (as important as that) */
void claimDialogInput(s32 a);
s32 releaseDialogInput(s32 a);
s32 isPlayerDialogAnswerActive(void);
void extendDialogTimeout(void);
void beginOrRefreshDialogLine(Body* b, s32 camera, s32 text, SVec* at);
void addDialogAnswer(s32 text);    /* an answer to choose, */
s32 wasDialogAnswerChosen(s32 text);     /* and it was chosen */
void markDialogAnswerHandled(Body* b);
s32 isDialogLineActive(void);         /* it still speaks */
s32 tryPrepareDialogForSpeaker(Body* b, s32 a);
void endDialog(Body* b);
/* where a step's `other` leads; NULL: nowhere */
static inline ScriptStep* otherStep(Actor* actor, ScriptStep* step) {
    s32 n = step->other;
    if (n == STEP_NONE || n == 0) {
        return NULL;
    }
    n += step - actor->script->steps;
    D_800B8234 = actor->stepNumber;
    actor->stepNumber = n;
    return &actor->script->steps[n];
}
/* it has another label (0 frames ago) */
static inline void setLabel(Actor* actor, s32 label) {
    if (actor->label != label) {
        actor->labels[2] = actor->labels[1];
        actor->labels[1] = actor->labels[0];
        actor->labels[0] = actor->label;
        actor->label = label;
        actor->flags &= ~(ACTOR_JUMPING | ACTOR_FALLING | ACTOR_WAY_ROUND);
    }
    actor->frames = 0;
}
/* STEP_CHOOSE: does it go on after one of the STEP_CHOICEs? */
static inline s32 choose(Actor* actor, ScriptStep* step, s32 how) {
    s32 value = CHOOSE_NONE;
    s32 n = CHOOSE_NONE;
    s32 count = 0;
    s32 i;
    ScriptStep* s;
    for (s = step + 1; s != NULL && STEP(s) == STEP_CHOICE; s = otherStep(actor, s)) {
        count++;
    }
    if (how < 5) {
        value = actor->vars[how];
        otherStep(actor, step);
    } else if (how == CHOOSE_ANY) {
        n = 0;
        if (count >= 2) {
            do {
                n = rand() % count;
            } while (n == step->other);
        }
        step->other = n;
    } else if (how == CHOOSE_NEXT) {
        n = step->other;
        if (n >= count) {
            n = 0;
        }
        step->other = n + 1;
    }
    s = step + 1;
    for (i = 0; i < count && s != NULL && STEP(s) == STEP_CHOICE && n >= 0; i++, n--) {
        if (s->data == value || n == 0) {
            actor->step = s;
            return 1;
        }
        s = otherStep(actor, s);
    }
    return 0;
}
/* is the player there to talk to: near, and do they look at each other? */
static inline s32 facesPlayer(Actor* actor) {
    SVec at;
    s32 angle, off;
    if (resolveActorTarget(actor, &at, ALONE(0)) == 0) {
        return 0;
    }
    angle = ratan2(actor->at.x - at.x, at.y - actor->at.y);
    off = computeShortestAngleDelta(angle, actor->lean.y);
    if (ABS(off) > actor->sight >> 1) {
        return 0;
    }
    off = computeShortestAngleDelta(angle + 2048, getTargetablePlayerBody()->angles.y);
    return ABS(off) < 399 && ABS(at.z - actor->at.z) <= 256 && ABS(at.x - actor->at.x) <= 512 &&
           ABS(at.y - actor->at.y) <= 512;
}
/* STEP_TALK: 1: an answer was chosen, 0: not yet, TALK_NONE: there are none */
static inline s32 talk(Actor* actor, ScriptStep* step, s16* d) {
    s32 answer = 0;
    s32 count = 0;
    ScriptStep* s;
    actor->text = d[2];
    beginOrRefreshDialogLine(actor->body, d[0], d[2], &actor->at);
    for (s = step + 1; s != NULL && STEP(s) == STEP_ANSWER; s = otherStep(actor, s)) {
        count++;
        addDialogAnswer(s->data);
        if (wasDialogAnswerChosen(s->data)) {
            markDialogAnswerHandled(actor->body);
            actor->step = s;
            answer = 1;
        }
    }
    actor->animNext = d[1];
    if (isDialogLineActive() == 0) {
        actor->animNext = 0;
    }
    return count == 0 ? TALK_NONE : answer;
}
/* STEP_DIE */
static inline void die(Actor* actor, s32 how) {
    KEPT SVec at; /* (the sound's channel keeps the address, though it does not look again) */
    if (how != DIE_2) {
        actor->body->what = 0;
        actor->body->flags &= ~2;
    }
    clearActorMeleeHitbox(actor);
    switch (how) {
    case DIE_GOES:
        actor->state = ACTOR_GOES;
        break;
    case DIE_PIECES:
    case DIE_PIECES_6:
        toggleSkeletonBreakup(actor->body->skeleton);
        actor->state = ACTOR_DEAD;
        actor->time = 0xA0000;
        despawnActor(actor, 14);
        break;
    case DIE_SHOT_36:
        fireShot(SHOT_36, &actor->at, 0, 0, actor->what);
        actor->state = ACTOR_GOES;
        break;
    case DIE_EXPLODES:
        at.x = actor->at.x;
        at.y = actor->at.y;
        at.z = actor->at.z + 51;
        at.z += (u32)((rand() & 0xFFF) * 51) >> 11;
        at.x += 25 - ((rand() & 0xFFF) * 51 >> 12);
        at.z += 25 - ((rand() & 0xFFF) * 51 >> 12); /* (and nothing to y) */
        fireShot(SHOT_EXPLOSION_MIDDLE, &at, 384, 0, actor->what);
        actor->state = ACTOR_GOES;
        break;
    case DIE_LIES:
        actor->state = ACTOR_DEAD;
        actor->time = 0;
        despawnActor(actor, 14);
        break;
    case DIE_2:
        actor->stateBefore = 2;
        break;
    default:
        actor->stateBefore = 1;
        break;
    }
}
/* STEP_SOUND */
static inline void startSound(Actor* actor, s32 n, s32 near) {
    s16* owner = &D_800B77FC;
    if (n <= 0 || n >= D_8009A9A0->soundCount || (n == actor->soundNumber && actor->sound >= 0)) {
        return;
    }
    if (checkActorArrival(actor, D_8007A08C->at, near) == 0) {
        return; /* (never: it is less than 0 if the camera is far) */
    }
    if (shouldActorTrackSoundChannel(n)) {
        if (actor->sound >= 0) {
            return;
        }
        owner = &actor->sound;
    }
    actor->soundNumber = n;
    playActorLevelSound(n, owner, &actor->at);
}
static inline void setActorFlag(Actor* actor, s32 flag, s32 on) {
    if (on) {
        actor->flags |= flag;
    } else {
        actor->flags &= ~flag;
    }
}
static inline void setDone(s32 n, s32 on) {
    if (on) {
        D_800B7D0C.bits[n >> 3] |= 1 << (n & 7);
    } else {
        D_800B7D0C.bits[n >> 3] &= ~(1 << (n & 7));
    }
}
#ifdef TPM_PORT
/* The two extra ground patrols share a native script. Its address is unique:
 * an original or edited drdfitr still follows its own bytecode, even when it
 * has the same kind, team, animation and starting label. */
extern Script nativeSpiderScript;
extern Script nativeDrillScript;
void drillAct(Actor* actor);
int drillRespond(Actor* actor, int distance, int near);
int battleRifleBreaks(Actor* actor);
static void runSpiderPatrol(Actor* a) {
    enum { DEPLOY, ADVANCE, GUARD, DESTROYED };
    enum { UNFOLD = 1, SHOOT = 2, WALK = 3, TURN_LEFT = 4, TURN_RIGHT = 5, READY = 8 };
    if (a->health <= 0) {
        if (!a->unk11F) {
            a->unk11C = a->unk11D = 0;
            a->unk11F = 1;
            setLabel(a, DESTROYED);
            startSound(a, D_800B6AD4 == 0 ? 247 : 52, 105);
            playActorBoneEffect(a, 20, 1, 1);
        } else if (a->frames >= 14) {
            die(a, DIE_PIECES_6);
        }
        return;
    }
    if (a->label == DEPLOY) {
        /* The flight model's narrow cylinder lets the player stand inside
           the deployed hull. Enlarge only this body's footprint. */
        a->body->radius = 168;
        a->animNext = UNFOLD;
        if (advanceActorScriptAnimation(a, 0)) {
            setLabel(a, ADVANCE);
        }
        return;
    }
    if (a->label == ADVANCE) {
        /* A blocked patrol can still fight. Never pathfind off the landing. */
        a->walks = 1;
        if (a->frames < 65 && !moveActorTowardGoal(a, ALONE(1), WALK, 15)) {
            return;
        }
        setLabel(a, GUARD);
    }
    Body* player = getTargetablePlayerBody();
    if (!player || D_800B6AD8 != OVER_PLAYS || ABS(player->z - a->at.z) > 288 || hasDialogInputPriority(1) ||
        !checkActorTargetDistance(a, ALONE(0), 2, 1920) || !hasActorLineOfSight(a, ALONE(0))) {
        a->vars[0] = 0;
        a->animNext = READY;
        return;
    }
    /* Turn the chassis for a flanking player. The gun bone handles the last
       part of the turn; the fire clip itself supplies the muzzle key. */
    s32 yaw = ratan2(a->at.x - player->x, player->y - a->at.y);
    s32 delta = computeShortestAngleDelta(a->angle, yaw);
    if (ABS(delta) > 341) {
        a->vars[0] = 0;
        a->angleTo = yaw;
        a->animNext = delta > 0 ? TURN_LEFT : TURN_RIGHT;
        return;
    }
    /* Give the player a moment to block after breaking cover or circling
       behind it. Holding the target keeps the original fire cadence. */
    if (a->vars[0] < 8) {
        a->vars[0]++;
        a->animNext = READY;
        return;
    }
    aimAndFireActorWeapon(a, 8, 0, ALONE(0), SHOOT);
}
#endif
/* An actor does what its script says: in each frame from the first step on (what it always looks for: is it dead?), then
 * from its label on (STEP_TO_LABEL), up to a step whose answer is no and that has no other one. So a step that takes time
 * comes in each of these frames, and asks if it is done. */
void runActorScript(Actor* actor) {
    ScriptStep* step;
#ifdef TPM_PORT
    if (actor->script == &nativeDrillScript) {
        if (actor->health <= 0) {
            actor->unk11F = 1;
            die(actor, DIE_PIECES_6);
        } else {
            drillAct(actor);
        }
        return;
    }
    if (actor->script == &nativeSpiderScript) {
        runSpiderPatrol(actor);
        return;
    }
#endif
    if (actor->number == 79) {
        D_800B7824 = actor->number;
    }
    D_800B8234 = actor->stepNumber;
    actor->stepNumber = 0;
    step = actor->step = &actor->script->steps[1];
    while (step != NULL && step->what != (STEP_END | STEP_SHORT)) {
        s32 what = STEP(step);
        s16* d = (step->what & STEP_SHORT) ? &step->data : &actor->script->data[(u16)step->data];
        s32 answer = 1; /* 0: no; less than 0: it goes on at its label */
        Spawn* s;
        Actor* other;
        AnimTrack* track;
        s32 n;
        switch (what) {
        case STEP_SET_LABEL:
            setLabel(actor, d[0]);
            break;
        case STEP_GO:
            actor->walks = 1;
            answer = moveActorTowardGoal(actor, ALONE(d[0]), d[1], d[2]);
            break;
        case STEP_ANIM:
            actor->animNext = d[1];
            if (actor->anim != actor->animNext) {
                if (d[0] & 0x8000) {
                    actor->angleTo = d[0] & 0xFFF;
                } else {
                    actor->angleTo += d[0] & 0xFFF;
                }
            }
            answer = advanceActorScriptAnimation(actor, d[2]);
            break;
        case STEP_NEAR:
            answer = checkActorTargetDistance(actor, ALONE(d[0]), d[1], d[2]);
#ifdef TPM_PORT
            /* The guard checks whether to regroup before looking for enemies. */
            if (actor->what == 1 && ((d[0] == 0 && d[2] == 4352) || (d[0] == 2 && d[2] == 1408))) {
                answer = drillRespond(actor, d[2], answer);
            }
#endif
            break;
        case STEP_SEES:
            answer = checkActorViewCone(actor, ALONE(d[0]), ALONE(d[1]), ALONE(d[2]));
            break;
        case STEP_DEAD:
            actor->flags |= ACTOR_KNOWS_DEATH;
            answer = 0;
            if (actor->health <= 0 && !actor->unk11F) {
                actor->unk11C = 0;
                actor->unk11D = 0;
                actor->unk11F = 1;
                answer = 1;
            }
            break;
        case STEP_LABEL_BEFORE:
            actor->label = actor->labels[0];
            actor->labels[0] = actor->labels[1];
            actor->labels[1] = actor->labels[2];
            actor->labels[2] = actor->spawn->unk4;
            break;
        case STEP_TO_LABEL:
#ifdef TPM_PORT
            /* Let DEAD release the platoon's firing turn and play its line.
             * Detach from the live pose before the fall animation starts. */
            if (actor->unk11F && actor->health <= 0 && battleRifleBreaks(actor)) {
                die(actor, DIE_PIECES_6);
                return;
            }
#endif
            answer = -1;
            break;
        case STEP_NOTHING:
        case STEP_CHOICE:
        case STEP_ANSWER:
            break;
        case STEP_SET:
            if (d[0] < 5) {
                actor->vars[d[0]] = d[1];
            }
            break;
        case STEP_LESS:
            if (d[0] < 5 && actor->vars[d[0]] > 0) {
                actor->vars[d[0]]--;
            }
            break;
        case STEP_MORE:
            if (d[0] < 5) {
                actor->vars[d[0]]++;
            }
            break;
        case STEP_COMPARE:
            answer = 0;
            if (d[0] < 5) {
                answer = compareActorAttributes(actor->vars[d[0]], d[1], d[2]);
            }
            break;
        case STEP_CHOOSE:
            answer = choose(actor, step, d[0]);
            break;
        case STEP_NUMBER:
            setSharedActorVariable(d[0], d[1]);
            break;
        case STEP_NUMBER_IS:
            answer = checkSharedActorVariable(d[0], d[1]);
            break;
        case STEP_NUMBER_FOR:
            setTemporaryActorVariable(d[0], d[1], d[2] << 6);
            break;
        case STEP_SHOOT:
            if (d[2] == 0 && hasDialogInputPriority(1)) {
                actor->animNext = 0;
                actor->frames = 0;
            } else {
                aimAndFireActorWeapon(actor, d[0], ALONE(d[1]), ALONE(d[2]), d[3]);
            }
            break;
        case STEP_STRIKE:
        case STEP_STRIKE_2:
            answer = 0;
            if (d[0] == 0 && hasDialogInputPriority(1)) {
                actor->animNext = 0;
                actor->frames = 0;
                break;
            }
            if (actor->unk11E) {
                actor->unk11E = 0;
                if (actor->frames >= 2) {
                    clearActorMeleeHitbox(actor);
                    setLabel(actor, d[3]);
                    break;
                }
            }
            actor->body->unk3C = d[4] + 1;
            answer = updateActorMeleeStrike(actor, ALONE(d[0]), d[1], d[2], actor->bones[what == STEP_STRIKE_2 ? 3 : 2]);
            break;
        case STEP_DEFEND:
            if (d[3] != 0) {
                defendActorAgainstStrike(actor, ALONE(d[0]), ALONE(d[1]), d[2]);
            } else {
                defendActorAgainstShot(actor, d[2]);
            }
            break;
        case STEP_SIDESTEP:
            answer = updateActorSidestep(actor, d[0], d[1]);
            break;
        case STEP_JUMP:
            answer = updateActorJump(actor, d[0], d[1], d[2]);
            break;
        case STEP_DIE:
            die(actor, d[0]);
            break;
        case STEP_HIT:
            answer = 0;
            if (d[0] == 1) {
                actor->flags |= ACTOR_KNOWS_FORCE;
                if (actor->unk11D == 1) {
                    actor->unk11D = 0;
                    answer = 1;
                }
            } else if (d[0] == 2) {
                answer = isBodyShocked(actor->body) != 0;
            } else {
                actor->flags |= ACTOR_KNOWS_HIT;
                if (actor->unk11C) {
                    actor->unk11C = 0;
                    answer = 1;
                }
            }
            break;
        case STEP_HEALTH:
            actor->flags |= ACTOR_KNOWS_HIT;
            answer = compareActorAttributes(actor->health, d[0], d[1]);
            break;
        case STEP_FREE_LINE:
            answer = hasActorLineOfSight(actor, ALONE(d[0]));
            break;
        case STEP_SHOT_NEAR:
            answer = checkActorHostileShotDistance(actor, d[0], d[1]);
            break;
        case STEP_SPEED:
            actor->speed = d[0];
            break;
        case STEP_MOVES:
            actor->moves = d[0];
            if ((u16)actor->moves > 8) {
                actor->moves = 0;
            }
            break;
        case STEP_WEIGHT:
            actor->weight = d[0] != 0 ? d[0] : actor->spawn->unkA;
            if (actor->weight != 0) {
                actor->body->weight = actor->weight;
            }
            break;
        case STEP_SET_WHAT:
            other = getActorBySpawnIndex(actor->spawn->others[d[0]]);
            if (other != NULL) {
                other->body->what = d[1];
                setActorWhat(other, d[1]);
            }
            break;
        case STEP_WHAT:
            other = getActorBySpawnIndex(actor->spawn->others[d[0]]);
            answer = 0;
            if (other != NULL) {
                answer = compareActorAttributes(other->body->what, d[1], d[2]);
            }
            break;
        case STEP_TURN_SPEED:
            n = d[0] != 0 ? d[0] : actor->spawn->unkC;
            actor->turnSpeed = n * 3 >> 1;
            break;
        case STEP_ROUTE:
            setActorWaypoint(actor, d[0] > 0 ? d[0] - 1 : 0);
            break;
        case STEP_SET_HEALTH:
            if (d[1] == 0) {
                actor->health = actor->spawn->unk6;
            } else {
                modifyActorScriptVariable(&actor->health, d[0], d[1]);
            }
            if (actor->health > actor->spawn->unk6) {
                actor->health = actor->spawn->unk6;
            }
            break;
        case STEP_SIZE:
            actor->body->radius = d[0] != 0 ? d[0] : actor->kind->radius;
            actor->body->height = d[1] != 0 ? d[1] : actor->kind->height;
            break;
        case STEP_BONE:
            if (d[1] == 3) {
                handleActorBoneCommandStub();
            } else {
                setBodyBoneVisibility(actor->body, d[0] - 1, d[1]);
            }
            break;
        case STEP_EFFECT:
            playActorBoneEffect(actor, d[0], d[1], d[2] - 1);
            break;
        case STEP_FLAG:
            switch (d[0]) {
            case 0:
                setActorFlag(actor, 0x20, d[1]);
                break;
            case 1:
                setActorFlag(actor, ACTOR_OPENS, d[1]);
                break;
            case 2:
                setActorFlag(actor, 0x1000, d[1]);
                break;
            case 3:
                setActorFlag(actor, ACTOR_NOT_ROUND, d[1]);
                break;
            }
            break;
        case STEP_PART:
            markActorLevelPart(actor, d[1], ALONE(d[0]));
            break;
        case STEP_PART_ON:
            markActorLevelPart(actor, 1, ALONE(d[0]));
            break;
        case STEP_PART_OFF:
            markActorLevelPart(actor, 0, ALONE(d[0]));
            break;
        case STEP_FACES:
            setActorFaceGroupFlag(actor, d[1], ALONE(d[0]));
            break;
        case STEP_FACES_ON:
            setActorFaceGroupFlag(actor, 1, ALONE(d[0]));
            break;
        case STEP_FACES_OFF:
            setActorFaceGroupFlag(actor, 0, ALONE(d[0]));
            break;
        case STEP_TRIGGER:
            setActorTriggerEnabled(actor, d[1], ALONE(d[0]));
            break;
        case STEP_EMITTER:
            setActorSoundEmitterEnabled(actor, d[1], ALONE(d[0]));
            break;
        case STEP_TIMER:
            actor->timer = D_8009A9A0->time;
            break;
        case STEP_TIME:
            answer = compareActorScriptValues(D_8009A9A0->time, d[0], actor->timer + (d[1] << 6));
            break;
        case STEP_SOUND:
            startSound(actor, d[0], d[1]);
            break;
        case STEP_CALCULATE:
            if (d[0] < 5) {
                modifyActorScriptVariable(&actor->vars[d[0]], d[1], d[2]);
            }
            break;
        case STEP_ANIM_2:
            if (actor->body->anim2 == d[0] && !(getBodyAnimationTrack(actor->body, 1)->marks & MARK_ENDED)) {
                break;
            }
            n = d[0];
            if (actor->body->kind->animCount < n) {
                selectActorForDebug(actor);
                n = 0;
            }
            playBodyOverlayAnimation(actor->body, n, ANIM_BLENDS);
            break;
        case STEP_ANIM_2_OVER:
            track = getBodyAnimationTrack(actor->body, 1);
            answer = track->marks & MARK_ENDED;
            track->marks &= ~MARK_ENDED;
            break;
        case STEP_SPECIAL:
            answer = applyLevelScriptEffect(actor, d[0], d[1], d[2]);
            break;
        case STEP_TOUCH:
            answer = tryActorTouchAttack(actor, ALONE(d[0]), d[1], d[2], d[3], d[4]);
            break;
        case STEP_TALK:
            answer = 0;
            if (D_800B6AD8 != OVER_PLAYS || (D_800B84F8 != 0 && hasDialogInputPriority(1) && D_800B84F4 != actor->body)) {
                break;
            }
            if (!hasDialogInputPriority(1)) {
                if (!facesPlayer(actor)) {
                    break;
                }
                claimDialogInput(1);
            }
            if (isPlayerDialogAnswerActive() || D_800B7804) {
                extendDialogTimeout();
            } else {
                answer = talk(actor, step, d);
            }
            if (answer == TALK_NONE) {
                answer = 0;
            } else if (answer == 0) {
                step = NULL; /* it waits for one */
            }
            break;
        case STEP_TALK_END:
            endDialog(actor->body);
            actor->unk44 = D_8009A9A0->time;
            break;
        case STEP_SAY:
            if (tryPrepareDialogForSpeaker(actor->body, d[0])) {
                actor->text = d[1];
                beginOrRefreshDialogLine(actor->body, d[0] < 16 ? d[0] : -1, d[1], &actor->at);
            }
            break;
        case STEP_SET_DONE:
            setDone(d[0], d[1]);
            break;
        case STEP_DONE_ON:
            setDone(d[0], 1);
            break;
        case STEP_DONE_OFF:
            setDone(d[0], 0);
            break;
        case STEP_DONE:
            answer = D_800B7D0C.bits[d[0] >> 3] >> (d[0] & 7) & 1;
            break;
        case STEP_CAMERA:
            if (d[0] >= 0) {
                overrideLevelCamera(d[0]);
            } else {
                clearLevelCameraOverride();
                releaseDialogInput(99);
                setCinematicLetterbox(0);
            }
            break;
        case STEP_CAMERA_SCENE:
            setCinematicLetterbox(d[1]);
            if (d[0] >= 0) {
                overrideLevelCamera(d[0]);
                claimDialogInput(5);
            } else {
                clearLevelCameraOverride();
                releaseDialogInput(5);
            }
            break;
        case STEP_IS:
            answer = evaluateActorScriptCondition(actor, d[0], d[1]);
            break;
        case STEP_ACT: {
            SVec at; /* (nobody looks at it) */
            n = actor->spawn->others[d[1]];
            getSpawnedActorPosition(n, &at, NULL);
            s = D_8009A9A0->spawns[n];
            requestPlayerCharacterChange(d[0], &s->x, s->around);
            break;
        }
        case STEP_MAKE:
            n = actor->spawn->others[d[0]];
            s = D_8009A9A0->spawns[n];
            if (createActorFromSpawn(s, n, d[1]) != NULL && !(actor->flags & ACTOR_PLAYER)) {
                s->made = 1;
            }
            break;
        case STEP_SIGHT:
            actor->sight = d[0] != 0 ? d[0] : actor->spawn->unkE;
            break;
        default:
            D_800B7800 = 0;
            D_800B7820 = actor;
            D_800B7818 = 1;
            step = NULL;
            break;
        }
        if (step == NULL) {
            break;
        }
        if (answer < 0) {
            Script* script = actor->script;
            actor->step = NULL;
            if (script->labels != NULL) {
                actor->step = &script->steps[script->labels[actor->label] + 1];
            }
            step = actor->step;
        } else {
            step = answer != 0 ? actor->step + 1 : otherStep(actor, actor->step);
            if (step != NULL && step->what == (STEP_END | STEP_SHORT)) {
                step = NULL;
            }
            actor->step = step;
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", prepareActorFrame);
#else
extern s32 D_8007A1B8;   /* whom it looks for: looked up in this frame already (checkActorTargetDistance); -1: not yet */
extern Body* D_8007A1BC; /* and there he is */
extern s32 D_800B6AE8;   /* the level has just begun */
extern struct { u32 unk0, light; } D_800792FC[]; /* by level */
void updateActorGroundLighting(SVec* at, FaceHit* under, u32 light); /* (hand-written) the color where it is, more and more */
void findGroundFaceAtPoint(SVec* at, FaceHit* hit); /* what is under a place, or above */
void triggerMoversFromGroundFace(FaceHit* under);         /* (some faces open doors) */
void finishActorDefenseIfReady(Actor* actor);           /* ACTOR_DEFENDS: is the blow over? */
void setBodyTarget(Body* b, Body* target);
#define PUSH_LEFT 2730 /* of 4096, for a weight up to 256 */
/* a bone that was turned goes back, in each frame */
static inline s32 turnsBack(s32 angle, s32 most) {
    if (angle > 2048) {
        angle -= 4096;
    }
    if (angle > most) {
        return angle - most;
    }
    if (angle < -most) {
        return angle + most;
    }
    return angle * 2048 >> 12;
}
/* before an actor does anything: what it stands on, and how fast it still is */
void prepareActorFrame(Actor* actor) {
    SVec was, d;
    s32 i;
    D_8007A1B8 = -1;
    D_8007A1BC = NULL;
    actor->body->bumps = 1;
    actor->time += D_800B7780;
    actor->frames++;
    if (actor->flags & ACTOR_PICTURE) {
        return;
    }
    {
        Skeleton* skeleton = actor->body->skeleton;
        Model* model = ADDR24(skeleton->model);
        SVec* turns = skeleton->rotationOffsets;
        for (i = 0; i < model->boneCount; i++) {
            /* Most bones have neither offset. Test both in one branch. */
            if (!(turns[i].x | turns[i].y)) {
                continue;
            }
            if (turns[i].y != 0) {
                turns[i].y = turnsBack(turns[i].y, actor->turnSpeed);
            }
            if (turns[i].x != 0) {
                turns[i].x = turnsBack(turns[i].x, actor->turnSpeed);
            }
        }
    }
    updateActorGroundLighting(&actor->at, &actor->under, D_800792FC[D_800B6AD4].light);
    if ((actor->moves < 2 || !(actor->moves & 1)) &&
        ((actor->under.face != 0 && (FACE_FLAGS(actor->under.face) & FACE_MOVES)) ||
         (actor->v.x | actor->v.y | actor->v.z) != 0 || D_800B6AE8 != 0 || !(actor->flags & ACTOR_STANDS))) {
        s32 thing = actor->under.thing;
        was.x = actor->under.corner.x;
        was.y = actor->under.corner.y;
        was.z = actor->under.corner.z;
        findGroundFaceAtPoint(&actor->at, &actor->under);
        if (actor->under.thing != 0 && actor->under.thing == thing) {
            /* it goes with what it stands on */
            d.x = actor->under.corner.x - was.x;
            d.y = actor->under.corner.y - was.y;
            d.z = actor->under.corner.z - was.z;
            actor->at.x += d.x;
            actor->at.y += d.y;
            actor->at.z += d.z;
            moveBody(actor->body, actor);
        }
        actor->flags |= ACTOR_STANDS;
    }
    if (actor->flags & ACTOR_OPENS) {
        triggerMoversFromGroundFace(&actor->under);
        actor->flags &= ~ACTOR_STANDS;
    }
    if (actor->flags & ACTOR_DEFENDS) {
        finishActorDefenseIfReady(actor);
    }
    if (actor->flags & (ACTOR_PUSHED | ACTOR_SLIDES)) {
        s32 left = PUSH_LEFT;
        if (actor->weight > 256) {
            s32 weight = actor->weight * 3 << 12 >> 12;
            left = ((weight - 256) << 12) / weight;
        }
        actor->body->push = actor->v;
        actor->v.x = actor->v.x * left >> 12;
        actor->v.y = actor->v.y * left >> 12;
        actor->v.z = actor->v.z * left >> 12;
        if (actor->flags & ACTOR_PUSHED) {
            actor->flags &= ~ACTOR_PUSHED;
            if (actor->v.x * actor->v.x + actor->v.y * actor->v.y + actor->v.z * actor->v.z < 2) {
                actor->v.x = actor->v.y = actor->v.z = 0;
            }
        }
    } else if (actor->flags & (ACTOR_FALLING | ACTOR_JUMPING)) {
        actor->v.x = actor->v.x * 3891 >> 12;
        actor->v.y = actor->v.y * 3891 >> 12;
    } else {
        actor->v.x = actor->v.y = actor->v.z = 0;
    }
    actor->walks = 0;
    actor->body->unk3C = 0;
    setBodyTarget(actor->body, NULL);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", applyActorMovementAndAnimation);
#else
s32 resolveBodyMovementCollisions(Body* b, SVec* to);            /* does it walk into others (`bumps` then: 0: it cannot go there) */
s32 resolveActorWallCollision(Actor* actor, SVec* to);       /* or into walls? (the same) */
s32 canActorTraverseGround(Actor* actor, SVec* to);       /* is there ground? */
void adjustActorAltitudeAndLean(Actor* actor, SVec* to, SVec* goal); /* how high one that flies is */
void handleDeadActorMovementStub(void);
void groundActorOrStartFall(Actor* actor, SVec* at);      /* it is on the ground, or falls */
s32 stepActorTurn(Actor* actor, s32 to);         /* its angle on the way to another */
#define ROUND_TRIES 9
/* It cannot go on: it tries other directions, each `roundStep` further. (to: where it is to be, its height) */
static inline void goRound(Actor* actor, SVec* to, s32 touches) {
    Body* body = actor->body;
    s32 angle = actor->roundAngle;
    if (touches || !body->bumps) {
        s32 turn = computeShortestAngleDelta(angle, actor->angle);
        if (ABS(turn) < 113) {
            s32 vx, vy, i;
            if (angle > 8192) {
                actor->roundStep = -512;
            } else if (angle < -8192) {
                actor->roundStep = 512;
            }
            for (i = 0; i < ROUND_TRIES; i++) {
                s32 x, y, z, sine, cosine;
                angle += actor->roundStep;
                sine = lookupFixedSine(angle);
                cosine = lookupFixedCosine(angle);
                vx = actor->speed * -sine >> 12;
                vy = actor->speed * cosine >> 12;
                to->x = actor->at.x + (vx * D_800B7780 >> 12);
                to->y = actor->at.y + (vy * D_800B7780 >> 12);
                if (body->bumps && !(actor->flags & ACTOR_THROUGH)) {
                    resolveBodyMovementCollisions(body, to);
                }
                if (body->bumps) {
                    if (actor->unkE4 < 11) {
                        actor->at.x = to->x;
                        actor->at.y = to->y;
                        actor->at.z = to->z;
                        break;
                    }
                    actor->unkE4 = 0;
                    continue;
                }
                body->bumps = 1;
                x = actor->at.x;
                y = actor->at.y;
                z = actor->at.z;
                resolveActorWallCollision(actor, to);
                if (!body->bumps || !canActorTraverseGround(actor, to)) {
                    actor->at.x = x;
                    actor->at.y = y;
                    actor->at.z = z;
                    body->bumps = 0;
                }
            }
            actor->v.x = vx;
            actor->v.y = vy;
        }
        actor->roundAngle = angle;
    }
    actor->angleTo = angle;
}
/* after it has done what it does: where it is now */
static inline void moveActor(Actor* actor) {
    Body* body = actor->body;
    s32 touches = 0;
    SVec to, push;
    if (actor->state == ACTOR_DEAD) {
        handleDeadActorMovementStub();
    }
    to.z = actor->at.z; /* (the original leaves it unset if there is no speed; but then nothing is in its way) */
    if ((actor->v.x | actor->v.y | actor->v.z) != 0) {
        if (actor->flags & (ACTOR_FALLING | ACTOR_JUMPING)) {
            /* (a frame of 1/30 s, however long it is) */
            to.x = actor->v.x * 17 >> 9;
            to.y = actor->v.y * 17 >> 9;
            to.z = actor->v.z * 17 >> 9;
        } else {
            to.x = actor->v.x * D_800B7780 >> 12;
            to.y = actor->v.y * D_800B7780 >> 12;
            to.z = actor->v.z * D_800B7780 >> 12;
        }
        to.x += actor->at.x;
        to.y += actor->at.y;
        to.z += actor->at.z;
        if (!(actor->moves & 1)) {
            s32 x, y, z;
            if (body->bumps) {
                if (!(actor->flags & (ACTOR_FALLING | ACTOR_JUMPING | ACTOR_THROUGH))) {
                    touches = resolveBodyMovementCollisions(body, &to);
                }
                if (actor->unkE4 >= 8) {
                    body->bumps = 0;
                }
            }
            x = actor->at.x;
            y = actor->at.y;
            z = actor->at.z;
            touches |= resolveActorWallCollision(actor, &to);
            if (body->bumps && actor->moves < 2 && !(actor->flags & ACTOR_JUMPING) &&
                canActorTraverseGround(actor, &to) == 0) {
                body->bumps = 0;
            }
            if (!body->bumps) {
                actor->at.x = x;
                actor->at.y = y;
                actor->at.z = z;
            }
        }
        if (actor->moves >= 2) {
            adjustActorAltitudeAndLean(actor, &to, &actor->to);
        }
        if ((actor->flags & ACTOR_FLIES) && (touches || !body->bumps)) {
            /* thrown against something: it bounces, and that hurts */
            s32 speed;
            push = body->push;
            speed = (push.x * push.x >> 12) + (push.y * push.y >> 12) + (push.z * push.z >> 12);
            if (speed >= 26) {
                actor->health--;
                if (speed >= 129) {
                    actor->health--;
                }
            }
            push.x = push.x * -3891 >> 12;
            push.y = push.y * -3891 >> 12;
            push.z = push.z * -3891 >> 12;
            body->push = push;
        }
        if (body->bumps) {
            actor->at.x = to.x;
            actor->at.y = to.y;
            actor->at.z = to.z;
        } else if (actor->state == ACTOR_FALLS) {
            actor->at.z = to.z;
            actor->v.x = -actor->v.x * 2048 >> 12;
            actor->v.y = -actor->v.y * 2048 >> 12;
        } else if (actor->walks && (actor->moves < 2 || actor->moves > 5) && !actor->goesRound &&
                   !(actor->flags & ACTOR_NOT_ROUND)) {
            if (++actor->stuck > 10) {
                actor->goesRound = 1;
                actor->stuck = 0;
                /* (as if it were 4096 times that: a multiple of whole turns, so the first way it tries is 512) */
                actor->roundAngle = (actor->angleTo << 12) / 512 >> 12 << 21;
                actor->roundStep = 512;
            }
        }
    }
    if (!actor->walks) {
        actor->flags &= ~(ACTOR_WAY_ROUND | ACTOR_WAY_FREE);
    }
    if (actor->goesRound) {
        goRound(actor, &to, touches);
    }
    if (!(actor->flags & (ACTOR_FALLING | ACTOR_JUMPING))) {
        groundActorOrStartFall(actor, &actor->at);
    }
}
void applyActorMovementAndAnimation(Actor* actor) {
    if (!(actor->flags & ACTOR_PICTURE)) {
#ifdef TPM_PORT
        extern void steerSquad(Actor*);
        steerSquad(actor);
#endif
        moveActor(actor);
    }
    if (actor->anim != actor->animNext) {
        if (actor->body->kind->animCount < actor->animNext) {
            selectActorForDebug(actor);
            actor->animNext = 0;
        }
        playBodyAnimation(actor->body, actor->animNext, ANIM_BLENDS);
        actor->anim = actor->animNext;
    }
    if (actor->angle != actor->angleTo) {
        actor->angle = stepActorTurn(actor, actor->angleTo);
        if (actor->animTurns != 0 && actor->body->anim == 0) {
            playBodyAnimation(actor->body, actor->animTurns, ANIM_BLENDS);
        }
    } else if (actor->animTurns != 0 && actor->body->anim == actor->animTurns) {
        playBodyAnimation(actor->body, 0, ANIM_BLENDS);
    }
    actor->lean.y = actor->angle;
    turnBody(actor->body, actor);
    moveBody(actor->body, actor);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor1", playActorBoneEffect);
#else
s32 getBoneBoundingSphere(Body* b, s32 bone, SVec* at); /* where a bone is */
void spawnTriggeredEffect(SVec* at, s32 what);         /* an effect there */
/* something is seen (or heard) where a bone is */
void playActorBoneEffect(Actor* actor, s32 what, s32 unused, s32 bone) {
    KEPT SVec at; /* (a sound follows it: spawnTriggeredEffect's 20) */
    getBoneBoundingSphere(actor->body, bone, &at);
    spawnTriggeredEffect(&at, what);
}
#endif
