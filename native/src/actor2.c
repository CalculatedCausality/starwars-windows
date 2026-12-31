#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", handleActorTouch);
#else
#include "actor.h"
#include "shot.h"
#include "task.h"

/* what is counted (menu2.c's Statistics), and how hard the game is (level.c) */
extern struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 hits;  /* so often the player's shots have hit an actor that is 2 (`what`), */
    /* 0x08 */ s32 kills; /* and so many of these he has killed */
    /* 0x0C */ s32 unkC[35];
    /* 0x98 */ s32 skill;
} D_800B88A0;
/* who talks (hud.c's Talk) */
extern struct {
    /* 0x00 */ Body* with;
    /* 0x04 */ s32 on;
    /* 0x08 */ s32 unk8[15];
    /* 0x44 */ s32 speech; /* -1: nothing is to be heard */
} D_800B84F4;
extern s32 D_800B81F0;     /* counts touches, to 5; nobody reads it */
Body* getTargetablePlayerBody(void); /* the player; NULL: he is not there */
s32 findBodyAnimationByKind(Body* b, s32 what); /* which of its animations is for that? 0: none */
#define ANIM_THROWN 3
#define ANIM_TURNS 8
s32 setBoneRotationOffsetY(Body* b, u32 bone, s32 angle); /* a bone is turned to a side, */
s32 setBoneRotationOffsetX(Body* b, u32 bone, s32 angle); /* or up and down (each until prepareActorFrame has turned it back) */
s32 normalizeVectorAndGetLength(s32 x, s32 y, s32 z, SVec* to); /* the same direction, 4096 long; how long it was */
s32 lookupHitDamageAndFlags(s32 kind, s32 bySkill, s32* damage, s32* flag0, s32* flag1, s32* unk28); /* what a weapon does */
void clearActorMeleeHitbox(Actor* actor);            /* its body hits nobody */
void playActorSaberBlockEffects(Actor* actor, s32 how);   /* sparks where its weapon is, and a sound */
void startActorShock(Actor* actor);            /* ACTOR_SHOCKED */
void endDialog(Body* b);                 /* the talk is over */
#define BODY_THINGS_END 28 /* from BODY_WALKS_END to here: what can be picked up (but not BODY_CRATE) */
/* what touches them besides bodies (body.c): parts that hit (Body.partWhat), */
#define PART_SABER 28      /* one that is held up against a blow, */
#define PART_BLOW 33       /* that strikes, */
#define PART_BLOW_HARD 37  /* harder */
/* and these */
#define BODY_SHOCK 36      /* (lightning) */
#define SHOCK_WEAPON 42
#define BODY_PUSH_HURTS 38 /* BODY_BUMP, and it hurts */
#define WEAPON_THROWS 55   /* a weapon that throws who is hit, and so do those from here on: */
#define WEAPONS_THROW 59
/* so long (the level's time) nothing hits it again */
#define SAFE_CLASH 1228
#define SAFE_TOUCH 1024
#define SAFE_HIT 1638
#define SAFE_EXPLOSION 2048
#define SAFE_HIT_HARD 2457

/* who it was talks no longer */
static inline void endTalk(Body* b) {
    if (D_800B84F4.with == b) {
        D_800B84F4.speech = -1;
        if (D_800B84F4.on) {
            endDialog(b);
        }
    }
}
/* ACTOR_BENDS: it bends when it is hit: the whole body to a side (60 degrees for a force of 4096), the bone it aims with up
 * or down (50), by the side the hit comes from and whether it comes from behind */
static inline void bend(Actor* actor, Body* by, s32 force) {
    s32 side = -force * 682 >> 12;
    s32 up = -force * 568 >> 12;
    s32 angle = by->angles.y;
    SVec his, its, d;
    his.x = -lookupFixedSine(angle);
    his.y = lookupFixedCosine(angle);
    angle = actor->angle;
    its.x = -lookupFixedSine(angle);
    its.y = lookupFixedCosine(angle);
    if ((his.x * its.x >> 12) + (his.y * its.y >> 12) < 0) {
        up = -up;
        side = -side;
    }
    /* (a quarter further) */
    angle = actor->angle + 1024;
    its.x = -lookupFixedSine(angle);
    its.y = lookupFixedCosine(angle);
    d.x = by->x - actor->at.x;
    d.y = by->y - actor->at.y;
    if ((its.x * d.x >> 12) + (its.y * d.y >> 12) < 0) {
        side = -side;
    }
    setBoneRotationOffsetY(actor->body, 0, side);
    if (actor->bones[0] > 0) {
        setBoneRotationOffsetX(actor->body, actor->bones[0], up);
    }
}
/* It is pushed away from what has hit it: less if that is far, or it is heavy; and thrown by the Force, by an explosion and
 * by some weapons */
static inline void pushAway(Actor* actor, Body* by, s32 force) {
    SVec from, d, push;
    s32 distance, heavy;
    s32 nearer = 0;
    from.x = by->x;
    from.y = by->y;
    from.z = by->z;
    if (by->what == BODY_FORCE) {
        Shot* s = SHOT_OF(by);
        from.x = s->from.x;
        from.y = s->from.y;
        from.z = s->from.z;
        nearer = 1152;
    }
    d.x = actor->at.x - from.x;
    d.y = actor->at.y - from.y;
    d.z = 0;
    distance = normalizeVectorAndGetLength(d.x, d.y, 0, &d) - nearer;
    if (distance < 38) {
        distance = 38;
    }
    if (distance > 1024) {
        distance = 1024;
    }
    heavy = actor->weight * distance >> 8;
    if (heavy != 0) {
        force = (force << 12) / heavy;
    }
    force >>= 9;
    if (force > 768) {
        force = 768;
    }
    d.x = d.x * 2 * force >> 12;
    d.y = d.y * 2 * force >> 12;
    d.z = d.z * 2 * force >> 12;
    push = actor->body->push;
    push.x += d.x;
    push.y += d.y;
    push.z += d.z;
    actor->body->push = push;
    if ((by->what > BODY_SHOT && by->what <= BODY_EXPLOSION) || by->weapon == WEAPON_THROWS ||
        by->weapon >= WEAPONS_THROW) {
        actor->state = ACTOR_THROWN;
        actor->flags |= ACTOR_FLIES;
        if (actor->health > 0) {
            s32 anim = findBodyAnimationByKind(actor->body, ANIM_THROWN);
            if (anim != 0) {
                actor->animNext = anim;
            }
        }
    }
}
/* a weapon hits it; 0: there is no such weapon */
static inline s32 hurt(Actor* actor, Body* by, s32 weapon) {
    s32 damage, twice, bends, force;
    if (!lookupHitDamageAndFlags(weapon, actor->body->what != 2, &damage, &twice, &bends, &force)) {
        return 0;
    }
    /* (The original asks actorHitHook(actor->body, by) here, which is empty: what it finds in $v0 is the 1 of
     * lookupHitDamageAndFlags. From 5 on it would call handleActorBoneCommandStub, empty, too.) */
    if (twice && by != NULL && (actor->flags & ACTOR_HURT_TWICE)) {
        damage *= 2;
    }
    if (bends && by != NULL && !(actor->flags & ACTOR_KNOWS_HIT) && (actor->flags & ACTOR_BENDS)) {
        bend(actor, by, force);
    }
    actor->health -= damage;
#ifdef TPM_PORT
    if (damage > 0) {
        extern void drillDamage(Actor*, Body*, int);
        drillDamage(actor, by, weapon);
    }
#endif
    if (force > 0 && by != NULL && actor->health > 0 && !(actor->flags & ACTOR_FIRM)) {
        pushAway(actor, by, force * 16);
    }
    actor->until = D_8009A9A0->time + SAFE_HIT;
    if (actor->state == ACTOR_ACTS && damage > 0 && actor->health > 0) {
        actor->state = ACTOR_HIT;
    }
    actor->unk11C = 1;
    actor->hitBy = by;
    return 1;
}
/* the player's body, by its own or by the part that hits */
static inline void touchedByPlayer(Actor* actor, Body* by, s32 weapon) {
    Body* body = actor->body;
    if (body->side >= BODY_WALKS_END && body->side < BODY_THINGS_END && body->side != BODY_CRATE) {
        if (body->flags & BODY_TAKEN) {
            actor->stateBefore = 1;
            actor->health = 0;
        }
    } else if (body->part != 0) {
        actor->unk11E = 1;
    } else if (D_800B77C4.part == 0) {
        /* he walks into it */
        if (by != actor->hitBy && (actor->flags & ACTOR_HIT_BY_TOUCH)) {
            s32 force = (by->weight << 12) / actor->weight * 3072 >> 12;
            actor->state = ACTOR_HIT;
            actor->unk11C = 1;
            actor->hitBy = by;
            actor->until = D_8009A9A0->time + SAFE_TOUCH;
            if (actor->flags & ACTOR_BENDS) {
                bend(actor, by, force);
            }
            if (!(actor->flags & ACTOR_FIRM)) {
                pushAway(actor, by, force);
            }
        }
    } else if (by->part != 0) {
        if (by->partWhat == PART_SABER) {
            actor->unk11E = 1;
        } else {
            hurt(actor, by, weapon);
        }
    }
}
/* its weapon and the other's meet */
static inline void clash(Actor* actor, s32 how) {
    playActorSaberBlockEffects(actor, how);
    actor->until = D_8009A9A0->time + SAFE_CLASH;
}
/* ACTOR_GIVES_WAY: who walks into it moves it */
static inline void giveWay(Actor* actor) {
    actor->v.x += D_800B77C4.x;
    actor->v.y += D_800B77C4.y;
    actor->v.z += D_800B77C4.z;
    actor->flags |= ACTOR_PUSHED;
}
/* its health is gone */
static inline void killed(Actor* actor, Body* by) {
    if (!(actor->flags & ACTOR_KNOWS_DEATH)) {
        actor->state = ACTOR_DIES;
    }
    if (actor->unk11C && actor->what == 2 && by != NULL && (by == getTargetablePlayerBody() || by->side == BODY_PLAYER)) {
        D_800B88A0.kills++;
    }
    endTalk(actor->body);
    clearActorMeleeHitbox(actor);
}
/* (Process.touched) something touches one of them: D_800B77C4 says what. 0: nothing that matters */
s32 handleActorTouch(void) {
    Actor* actor = D_800B77C4.who->actor;
    Body* by = D_800B77C4.by;
    s32 what = D_800B77C4.what;
    s32 weapon = D_800B77C4.weapon;
    if (actor->health <= 0 || actor->state == ACTOR_DEAD || actor->state == ACTOR_HALTED ||
        actor->state == ACTOR_CRATE) {
        return 1;
    }
    if (++D_800B81F0 >= 5) {
        D_800B81F0 = 0;
    }
    if (D_8009A9A0->time < actor->until && what != BODY_BUMP && what != BODY_FORCE) {
        return 1;
    }
    switch (what) {
    case BODY_PLAYER:
        touchedByPlayer(actor, by, weapon);
        break;
    case 2:
        if (actor->body->part != 0) {
            actor->unk11E = 1;
        } else if (by->part != 0) {
            hurt(actor, by, weapon);
        }
        break;
    case PART_SABER:
        if (actor->body->part != 0) {
            clearActorMeleeHitbox(actor);
            actor->unk11E = 1;
        }
        break;
    case BODY_BUMP:
        if (actor->flags & ACTOR_GIVES_WAY) {
            giveWay(actor);
        }
        break;
    case BODY_PUSH_HURTS:
        if (actor->flags & ACTOR_GIVES_WAY) {
            giveWay(actor);
            actor->health--;
        }
        break;
    case PART_BLOW:
        if (!D_800B77C4.byPart) {
            break;
        }
        if (actor->flags & ACTOR_DEFENDS) {
            clash(actor, 2);
            return 1;
        }
        if (by->part != 0) {
            hurt(actor, by, weapon);
        }
        break;
    case PART_BLOW_HARD:
        if ((actor->flags & ACTOR_DEFENDS) && D_800B77C4.byPart) {
            clash(actor, 1);
            return 1;
        }
        hurt(actor, by, weapon);
        actor->state = ACTOR_HIT_10;
        actor->until = D_8009A9A0->time + SAFE_HIT_HARD;
        break;
    case BODY_FORCE:
        if (actor->state == ACTOR_THROWN || actor->state == ACTOR_THROWN_7 ||
            (actor->unk11D && D_8009A9A0->time < actor->until)) {
            break;
        }
        actor->unk11D = 1;
        actor->until = D_8009A9A0->time + SAFE_HIT;
        if (!(actor->flags & ACTOR_FIRM)) {
            pushAway(actor, by, 4096);
        }
        break;
    case BODY_EXPLOSION:
        actor->until = D_8009A9A0->time + SAFE_EXPLOSION;
        pushAway(actor, by, D_800B77C4.force);
        actor->unk11C = 1;
        actor->health -= 25;
        if (actor->health < 0) {
            actor->state = ACTOR_ACTS;
        }
        break;
    case BODY_SHOCK:
        hurt(actor, by, SHOCK_WEAPON);
        if (actor->health > 0 && (actor->flags & ACTOR_HELD_BY_SHOCK)) {
            startActorShock(actor);
            return 1;
        }
        break;
    default: /* (shots) */
        if (what < BODY_SHOT || what >= BODY_SHOTS_END) {
            return 0;
        }
        if (actor->flags & ACTOR_DEFENDS) {
            playActorSaberBlockEffects(actor, 0);
            return 1;
        }
        if (hurt(actor, by, weapon) && actor->what == 2 && by != NULL && by->side == BODY_PLAYER) {
            D_800B88A0.hits++;
        }
        break;
    }
    if (actor->health <= 0) {
        killed(actor, by);
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", spawnNearbyActors);
#else
Actor* createActorFromSpawn(Spawn* s, s32 number, s32 script);
/* those that are to be there when the player is near come */
void spawnNearbyActors(void) {
    Body* player = getTargetablePlayerBody();
    s32 i;
    if (player == NULL) {
        return;
    }
    for (i = 0; i < D_8009A9A0->spawnCount; i++) {
        Spawn* s = D_8009A9A0->spawns[i];
        if (!(s->flags & SPAWN_ON) || s->made) {
            continue;
        }
        if (s->radius != 0) {
            s32 dx = s->x - player->x;
            s32 dy = s->y - player->y;
            s32 dz = s->z - player->z;
            if ((dx * dx + dy * dy + dz * dz) >> 12 >= (s->radius * s->radius) >> 12) {
                continue;
            }
        }
        if (D_800B88A0.skill >= s->skill && createActorFromSpawn(s, i, -1)) {
            s->made = 1;
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", createActorFromSpawn);
#else
extern List* D_8007A144;       /* the actors */
extern Process* D_800B77F8;    /* theirs */
extern s32 D_800B8234;         /* (nobody reads it) */
void* prependListItem(List* list);             /* a new one, NULL: there is no room, */
List* copyListCursor(List* list, List* copy); /* to go through a list while somebody else does, */
void* nextListItem(List* list);             /* the next one, */
void removeListItem(List* list, void* one);   /* and one goes */
Body* createBody(s32 hasModel);           /* a body; NULL: there is no room; */
s32 assignBodyKind(Body* b, BodyKind* kind);  /* it gets its kind's model; 0: no memory */
void destroyBody(Body* b);                 /* it goes */
s32 playBodyAnimation(Body* b, s32 anim, s32 how);
void registerActorCrate(Actor* actor);            /* a crate is there (level.c) */
void unregisterActorCrate(Actor* actor);            /* and gone */
void initializeActorBody(Actor* actor);
void despawnActor(Actor* actor, s32 why);
void markActorAsCrate(Actor* actor);
#define ANIM_AT_ONCE 2
#define STEP(S) ((S)->what & 0x7F)
#define STEP_CHOOSE 16 /* (actor1.c) */
Actor* createActorWithKind(Spawn* s, s32 number, s32 script, BodyKind* kind, Script* program);
/* An actor comes from its spawn (the level's nth), with a script (-1: the spawn's). NULL: it cannot be */
Actor* createActorFromSpawn(Spawn* s, s32 number, s32 script) {
    if (s->kind >= D_8009A9A0->kindCount || D_8009A9A0->kinds[s->kind] == NULL) {
        return NULL;
    }
    if (script == -1) {
        script = s->script;
    }
    return createActorWithKind(s, number, script, D_8009A9A0->kinds[s->kind], D_8009A9A0->scripts[script]);
}
/* Private test formations use the same actor and body lifetime without
 * borrowing a byte-sized kind or script index from the current level. */
Actor* createActorWithKind(Spawn* s, s32 number, s32 script, BodyKind* kind, Script* program) {
    Actor* actor;
    actor = prependListItem(D_8007A144);
    if (actor == NULL) {
        /* one that lies there dead makes room: the first after the one it is the turn of */
        List copy; /* (nobody uses it: not the copy but the list itself goes on) */
        copyListCursor(D_8007A144, &copy);
        while ((actor = nextListItem(D_8007A144)) != NULL) {
            if (actor->state == ACTOR_DEAD) {
                actor->stateBefore = 1;
                despawnActor(actor, 1);
                break;
            }
        }
        actor = prependListItem(D_8007A144);
        if (actor == NULL) {
            return NULL;
        }
    }
    fillMemoryBytes(actor, 0, sizeof(Actor));
    actor->spawn = s;
    actor->number = number;
    actor->kind = kind;
    actor->scriptNumber = script;
    actor->script = program;
    setActorWhat(actor, s->what == 8 ? 2 : s->what);
    actor->state = ACTOR_ACTS;
    actor->flags = s->flags;
    if (actor->flags & ACTOR_PLAYER) {
        actor->state = ACTOR_NO_BODY;
    } else {
        actor->body = createBody(1);
        if (actor->body == NULL) {
            removeListItem(D_8007A144, actor);
            return NULL;
        }
        if (!assignBodyKind(actor->body, kind)) {
            destroyBody(actor->body);
            removeListItem(D_8007A144, actor);
            return NULL;
        }
        actor->body->what = actor->what;
        actor->body->side = actor->what;
        actor->body->process = D_800B77F8;
        if (!(actor->flags & ACTOR_PICTURE)) {
            actor->body->flags |= BODY_THERE;
        }
        actor->body->actor = actor;
        playBodyAnimation(actor->body, 0, ANIM_AT_ONCE);
        actor->at.x = s->x;
        actor->at.y = s->y;
        actor->at.z = s->z;
        actor->angle = s->around;
        actor->angleTo = s->around;
    }
    actor->label = s->unk4;
    actor->labels[0] = s->unk4;
    actor->labels[1] = s->unk4;
    actor->labels[2] = s->unk4;
    actor->moves = s->unk5;
    actor->health = s->unk6;
    actor->speed = s->speed;
    actor->weight = s->unkA;
    actor->turnSpeed = s->unkC * 3 >> 1;
    actor->sight = s->unkE;
    actor->pause = s->unk1A;
    actor->lean.x = 0;
    actor->lean.y = s->around;
    actor->lean.z = 0;
    actor->time = 0;
    actor->place = 0;
    actor->sound = -1;
    actor->unk114 = -1;
    s->actor = actor;
    D_800B8234 = actor->stepNumber;
    actor->stepNumber = 0;
    {
        ScriptStep* step = actor->script->steps;
        s32 i;
        for (i = 0; i < actor->script->stepCount; i++, step++) {
            if (STEP(step) == STEP_CHOOSE && step->data >= 5) {
                step->other = STEP_NONE; /* (the one it has chosen: none yet) */
            }
        }
    }
    if (actor->what == BODY_CRATE) {
        registerActorCrate(actor);
        markActorAsCrate(actor);
    }
    if (actor->body != NULL) {
        initializeActorBody(actor);
    }
    return actor;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", initializeActorBody);
#else
/* the kinds whose bones are found by what they are for (all of the player's side) */
extern char D_800801D4[]; /* "obiwan.baf" */
extern char D_800801E0[]; /* "quigon.baf" */
extern char D_800801EC[]; /* "quiweap.baf" */
extern char D_800801F8[]; /* "panaka.baf" */
extern char D_80080204[]; /* "queen.baf" */
extern struct { u32 unk0, light; } D_800792FC[]; /* by level */
s32 strcmp(const char* a, const char* b);
void updateActorGroundLighting(SVec* at, FaceHit* under, u32 light); /* (hand-written) the color where it is, more and more */
void findGroundFaceAtPoint(SVec* at, FaceHit* hit); /* what is under a place, or above */
s32 findBodyBoneByKind(Body* b, s32 kind);       /* the bone of a kind */
#define BONE_WEAPON 7
#define BONE_WEAPON_2 9
#define NO_COLOR 0x868686
#define IS(ACTOR, NAME) (strcmp((ACTOR)->kind->name, NAME) == 0)
/* it has a body: the light where it stands, what is under it, and the body's bones and animations it needs */
static inline void useBody(Actor* actor) {
    actor->colorTo = NO_COLOR;
    updateActorGroundLighting(&actor->at, &actor->under, D_800792FC[D_800B6AD4].light);
    actor->color = actor->colorTo;
    actor->colorFrom = actor->colorTo;
    findGroundFaceAtPoint(&actor->at, &actor->under);
    actor->animTurns = findBodyAnimationByKind(actor->body, ANIM_TURNS);
    if (actor->weight != 0) {
        actor->body->weight = actor->weight;
    }
    if (IS(actor, D_800801D4) || IS(actor, D_800801E0) || IS(actor, D_800801EC) || IS(actor, D_800801F8) ||
        IS(actor, D_80080204)) {
        actor->bones[0] = findBodyBoneByKind(actor->body, 0);
        actor->bones[1] = findBodyBoneByKind(actor->body, 1);
        actor->bones[2] = findBodyBoneByKind(actor->body, BONE_WEAPON);
        if (IS(actor, D_800801EC)) {
            actor->bones[2] = findBodyBoneByKind(actor->body, BONE_WEAPON_2);
        }
        actor->bones[3] = findBodyBoneByKind(actor->body, 3);
    } else {
        actor->bones[0] = actor->kind->bones[0];
        actor->bones[1] = actor->kind->bones[1];
        actor->bones[2] = actor->kind->bones[2];
        actor->bones[3] = actor->kind->bones[3];
    }
}
void initializeActorBody(Actor* actor) {
    useBody(actor);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", bindActorToPlayerBody);
#else
/* ACTOR_PLAYER: it gets the player's body */
void bindActorToPlayerBody(Actor* actor) {
    Body* player = getTargetablePlayerBody();
    actor->body = player;
    actor->at.x = player->x;
    actor->at.y = player->y;
    actor->at.z = player->z;
    actor->angleTo = player->angles.y;
    actor->angle = player->angles.y;
    player->actor = actor;
    useBody(actor);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", despawnActor);
#else
void restorePlayerControlAfterScript(void); /* the player acts by himself again */
void clearBodyShocks(Body* b);
/* An actor goes, and so does its body (why 14: it stays and lies there; 3, and ACTOR_PLAYER: the body stays). If it is dead
 * (1, 14) its spawn makes no other one, and those come that were to come then */
void despawnActor(Actor* actor, s32 why) {
    s32 i;
    if (actor->flags & ACTOR_PLAYER) {
        restorePlayerControlAfterScript();
        why = 3;
    }
    endTalk(actor->body);
    /* Reason 14 releases a seat immediately. Expiring parts must not
     * retire a new passenger occupying the same spawn. */
    if (!actor->spawn->actor || actor->spawn->actor == actor) {
        if (why == 1 || why == 14) {
            actor->spawn->made = 2;
            for (i = 0; i < actor->spawn->nextCount; i++) {
                D_8009A9A0->spawns[actor->spawn->next[i]]->flags |= SPAWN_ON;
            }
        } else if (why != 3) {
            actor->spawn->made = actor->state == ACTOR_DEAD ? 2 : 0;
        }
        actor->spawn->actor = NULL;
    }
    if (why == 14) {
        return;
    }
    clearBodyShocks(actor->body);
    if (actor->what == BODY_CRATE) {
        unregisterActorCrate(actor);
    }
    if (why != 3) {
        destroyBody(actor->body);
    }
    removeListItem(D_8007A144, actor);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", resetActorDebugSelection);
#else
/* Left over from looking for mistakes: the actor that is the nearest to the player, or that had something wrong with it
 * (0 away), is found in each frame, and nothing is done with it */
extern s32 D_800B7800;    /* how far it is */
extern Actor* D_800B7820;
extern Actor* D_800B781C; /* and the one a frame ago */
extern s32 D_800B81F4;
/* a frame begins */
void resetActorDebugSelection(void) {
    Actor* last = D_800B7820;
    D_800B7800 = FAR_AWAY;
    D_800B81F4 = 0;
    D_800B7820 = NULL;
    D_800B81F0 = 0;
    D_800B781C = last;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", trackNearestActorForDebug);
#else
/* is it this one? */
void trackNearestActorForDebug(Actor* actor) {
    Body* player = getTargetablePlayerBody();
    SVec at;
    s32 dx, dy, dz, distance;
    if (player != NULL) {
        at.x = player->x;
        at.y = player->y;
        at.z = player->z;
    } else {
        at.x = D_8007A08C->at[0];
        at.y = D_8007A08C->at[1];
        at.z = D_8007A08C->at[2];
    }
    dx = at.x - actor->at.x;
    dy = at.y - actor->at.y;
    dz = (at.z - actor->at.z) * 2;
    distance = (dx * dx >> 12) + (dy * dy >> 12) + (dz * dz >> 12) + 1;
    if (distance < D_800B7800) {
        D_800B7800 = distance;
        D_800B7820 = actor;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", markActorAsCrate);
#else
void markActorAsCrate(Actor* actor) {
    actor->state = ACTOR_CRATE;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", inspectSharedActorVariablesStub);
#else
/* (it goes through the scripts' four numbers, too, D_800B81F8, but nothing comes of it) */
void inspectSharedActorVariablesStub(void) {
    getTargetablePlayerBody();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", selectActorForDebug);
#else
/* something is wrong with this one */
void selectActorForDebug(Actor* actor) {
    D_800B7820 = actor;
    D_800B7800 = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor2", inspectSelectedActorStub);
#else
/* (it asks what the one that was found does, and counts to 5 or to 25) */
void inspectSelectedActorStub(void) {
}
#endif
