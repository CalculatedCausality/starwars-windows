#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"
#include "actor.h"
#include "task.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", drawSkeletalModel);
#else
extern Matrix D_800B7740; /* the camera's */
extern Skeleton* D_800B6EA8;
extern Model* D_800B6EAC;
extern Model* D_800B6EB0;
extern s32 D_80059AC4;
extern struct { s16 unk0, nearer, unk4[4]; } D_80077A58[]; /* by level: how much is added to a figure's height
                                                              * where its place in the drawing order is computed */
extern struct { u32 color; s32 unk4; } D_800792FC[];
s32 isSphereOutsideViewFrustum(s32 x, s32 y, s32 z, s32 radius); /* is it out of sight? */
void updateFallingSkeletonPieces(Skeleton* s, Matrix* at);
void updateSkeletonPose(Skeleton* s, Matrix* at);        /* the bones' matrices */
void setBodySortDepth(s32* at);
u32 modulateRgb555(u32 color, u32 light);
s32 findBodyBoneByKind(Body* b, s32 kind);
void* drawModelPart(ModelPart* part, void* packets, u32* ot, Matrix* m);
/* a model is drawn; 0: it is out of sight */
s32 drawSkeletalModel(Skeleton* s, Matrix* at) {
    u32* const color = SCRATCH(0);
    s16* const depth = SCRATCH(4);
    u32 own = 0;
    s32 bone = 0;
    s32 i;
    ModelPart* part;
    s->drawn = 0;
    if (s->flags < 0) {
        updateFallingSkeletonPieces(s, at);
    }
    if (isSphereOutsideViewFrustum(at->t[0] - D_800B7740.t[0], at->t[1] - D_800B7740.t[1], at->t[2] - D_800B7740.t[2],
                      ((Model*)ADDR24(s->model))->radius)) {
        s->bones->t[0] = at->t[0];
        s->bones->t[1] = at->t[1];
        s->bones->t[2] = at->t[2];
        return 0;
    }
    D_800B6EA8 = s;
    D_800B6EAC = ADDR24(s->model);
    D_800B6EB0 = D_800B6EAC;
    if (!(s->flags & 0x80000000)) {
        updateSkeletonPose(s, at);
        s->drawn = -1;
    }
    if (D_800B6AD4 == 4 && ((void**)D_8009A9A0->unk1C)[3] == s->body->kind) {
        D_80059AC4 = -192;
    } else {
        D_80059AC4 = D_80077A58[D_800B6AD4].nearer;
    }
    setBodySortDepth(s->bones->t);
    *(s32*)SCRATCH(8) = 0;
    if (s->body->actor != NULL) {
        *color = s->body->actor->color;
    } else {
        Hero* hero = getPlayerHero();
        u32 c = hero->color;
        if (hero->lit != 0) {
            own = c;
            c = modulateRgb555(own, D_800792FC[D_800B6AD4].color);
            bone = findBodyBoneByKind(s->body, 1);
        }
        *color = c;
    }
    for (i = 0; i < D_800B6EAC->boneCount; i++) {
        s32 n = D_800B6EAC->bones[i].part;
        if ((own != 0 && i == bone) || n == -1 || ((D_800B6EA8->flags >> i) & 1) || ((D_800B6EA8->hidden >> i) & 1)) {
            continue;
        }
        part = &D_800B6EB0->parts[n];
        if (D_80088A2C - D_80088A08 < (part->quads + part->faces * 5) * 8) {
            break;
        }
        D_80088A08 = drawModelPart(part, D_80088A08, D_80088A14 + 2, &D_800B6EA8->bones[i]);
    }
    if (own != 0) {
        part = &D_800B6EB0->parts[D_800B6EAC->bones[bone].part];
        if (D_80088A2C - D_80088A08 >= (part->quads + part->faces * 5) * 8) {
            *color = own;
            *depth -= 20;
            D_80088A08 = drawModelPart(part, D_80088A08, D_80088A14 + 2, &D_800B6EA8->bones[bone]);
        }
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", handleBodyTaskMessage);
#else
extern List* D_8007A094;  /* all bodies */
extern s32 D_800B6EB8;    /* the game stands still */
List* createObjectList(s32 size, s32 count);
void* prependListItem(List* list);          /* a new one, */
void removeListItem(List* list, void* one); /* and it goes */
void* firstListItem(List* list);          /* from the first one on: */
void* nextListItem(List* list);          /* the next one; NULL at the end */
s32 animateAndDrawBodies(s32 time);
s32 processBodyContacts(void);
#define BODIES 64
/* the task "Bapobj" */
s32 handleBodyTaskMessage(s32 message, s32 a, s32 time) {
    s32 answer = TASK_IGNORES;
    switch (message) {
    case MSG_BOOT:
        D_8007A094 = createObjectList(sizeof(Body), BODIES);
        D_800B6EB8 = 0;
        answer = TASK_DONE;
        break;
    case MSG_PAUSE:
        D_800B6EB8 = 1;
        answer = TASK_DONE;
        break;
    case MSG_LEVEL:
    case MSG_LEVEL_END:
    case MSG_GO_ON:
        D_800B6EB8 = 0;
        answer = TASK_DONE;
        break;
    case MSG_DRAW:
        answer = animateAndDrawBodies(time);
        break;
    case MSG_FRAME:
        answer = processBodyContacts();
        break;
    }
    return answer;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", createBody);
#else
Skeleton* createBodySkeleton(Body* b);
/* a new one, with what it needs for a model, if it gets one; NULL: there are too many */
Body* createBody(s32 hasModel) {
    Body* b = prependListItem(D_8007A094);
    if (b == NULL) {
        return NULL;
    }
    fillMemoryBytes(b, 0, sizeof(Body));
    if (hasModel) {
        b->skeleton = createBodySkeleton(b);
        if (b->skeleton == NULL) {
            removeListItem(D_8007A094, b);
            return NULL;
        }
    } else {
        b->skeleton = NULL;
    }
    b->reach = 0;
    b->radius = 0;
    b->height = 0;
    b->track = -1;
    b->track2 = -1;
    b->lastTrack = -1;
    b->sound = -1;
    b->halo = -1;
    return b;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", playBodyAnimation);
#else
void clearAnimationTrack(AnimState* anim, s32 n);              /* a track is free, */
void fadeInAnimationTrack(AnimState* anim, s32 n, s32 time);    /* fades in, */
void fadeOutAnimationTrack(AnimState* anim, s32 n, s32 time);    /* fades out, */
void resumeAnimationTrackAtFullBlend(AnimState* anim, s32 n);              /* is there at once */
s32 startAnimationOnAvailableTrack(AnimState* anim, AnimSeq* seq, s32 a, s32 b); /* an animation on a free one: which? */
#define ANIM_AT_ONCE 2
#define ANIM_BLENDS 4
/* one of its animations begins (how: ANIM_); 0: there is no such one, or no free track */
s32 playBodyAnimation(Body* b, s32 n, s32 how) {
    if (n < b->kind->animCount) {
        AnimState* anim = b->skeleton->anim;
        s32 i;
        if (b->sound >= 0) {
            stopSoundChannel(b->sound);
        }
        if (b->track != -1) {
            if (how == ANIM_BLENDS) {
                fadeOutAnimationTrack(b->skeleton->anim, b->track, b->kind->anims[n].blend);
                b->lastTrack = b->track;
            } else {
                clearAnimationTrack(b->skeleton->anim, b->track);
            }
        }
        i = startAnimationOnAvailableTrack(b->skeleton->anim, b->kind->anims[n].anim, 1, 2);
        b->track = i;
        if ((s16)i >= 0) {
            AnimTrack* track = &anim->tracks[(s16)i];
            track->from = b->kind->anims[n].from;
            track->key = b->kind->anims[n].key;
            track->marks = b->kind->anims[n].marks & ~(MARK_ENDED | MARK_PASSED);
            if (how == ANIM_BLENDS) {
                fadeInAnimationTrack(b->skeleton->anim, b->track, b->kind->anims[n].blend);
            } else {
                resumeAnimationTrackAtFullBlend(b->skeleton->anim, b->track);
            }
            b->anim = n;
            return 1;
        }
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", playBodyOverlayAnimation);
#else
/* another one at the same time, over the first; it goes when it is over */
s32 playBodyOverlayAnimation(Body* b, s32 n, s32 how) {
    AnimState* anim = b->skeleton->anim;
    AnimTrack* track;
    if (b->track2 != -1 && anim->tracks[b->track2].anim == b->kind->anims[b->anim2].anim) {
        if (how == ANIM_BLENDS) {
            fadeOutAnimationTrack(anim, b->track2, b->kind->anims[n].blend);
        } else {
            clearAnimationTrack(anim, b->track2);
        }
    }
    b->track2 = startAnimationOnAvailableTrack(b->skeleton->anim, b->kind->anims[n].anim, 0, 3);
    track = &anim->tracks[b->track2];
    track->from = b->kind->anims[n].from;
    track->key = b->kind->anims[n].key;
    track->flags |= TRACK_ENDS;
    track->marks = b->kind->anims[n].marks & ~(MARK_ENDED | MARK_PASSED);
    if (how == ANIM_BLENDS) {
        fadeInAnimationTrack(b->skeleton->anim, b->track2, b->kind->anims[n].blend);
    } else {
        resumeAnimationTrackAtFullBlend(b->skeleton->anim, b->track2);
    }
    b->anim2 = n;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", playBodyAnimationKeySounds);
#else
void playSoundFromDefinition(void* sound, s16* owner, s16* at);
/* the sounds that belong to an animation: those of the keys it has passed with this step */
void playBodyAnimationKeySounds(Body* b, s32 n, s32 step) {
    AnimTrack* track = &b->skeleton->anim->tracks[n];
    AnimSeq* anim = track->anim;
    s32 i, k;
    for (i = 0; i < b->kind->animCount; i++) {
        AnimSounds* list = &b->kind->anims[i];
        if (list->anim == anim && list->count > 0) {
            s32 from = track->time - step;
            AnimSound* s = list->sounds;
            for (k = 0; k < list->count; k++, s++) {
                s32 key = s->key << 12;
                if (key < track->time && key >= from) {
                    if (s->what & 2) {
                        s16* owner = (s->flags & 0x10) ? &b->sound : NULL;
                        if (b->skeleton->flags >= 0) {
                            playSoundFromDefinition(s->sound, owner, &b->x);
                        }
                    }
                    if ((s->what & 1) && b->sound >= 0) {
                        stopSoundChannel(b->sound);
                    }
                }
            }
            return;
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", getBodyAnimationTrack);
#else
/* the track its animation is on (second: the other one) */
AnimTrack* getBodyAnimationTrack(Body* b, s32 second) {
    AnimState* anim = b->skeleton->anim;
    if (second) {
        return &anim->tracks[b->track2];
    }
    return &anim->tracks[b->track];
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", findNearestMatchingBody);
#else
s32 ratan2(s32 y, s32 x);
s32 computeShortestAngleDelta(s32 from, s32 to); /* how far an angle is from another: -2048..2048 */
#define FIND_ANY 0     /* however far away */
#define FIND_NEAR 1    /* up to `range` */
#define FIND_AIMED 3   /* what is meant for `from`, up to `range` */
#define FIND_4 4       /* (range: its square) */
/* the nearest one that is `what`; width: only if it is not further than that from the direction `angle`. NULL: none */
Body* findNearestMatchingBody(Body* from, s32 what, s32 angle, s32 width, s32 range, s32 how) {
    Body* found = NULL;
    Body* b;
    if (how == FIND_ANY) {
        range = 0x7FFFFFFF;
    } else if (how == FIND_NEAR || how == FIND_AIMED) {
        range = range * range;
    }
    firstListItem(D_8007A094);
    while ((b = nextListItem(D_8007A094)) != NULL) {
        s32 d;
        switch (how) {
        case FIND_ANY:
        case FIND_NEAR:
        case 2:
            if (b->kind == NULL || !(b->flags & BODY_THERE) || b->what != what) {
                continue;
            }
            break;
        case FIND_AIMED:
            if (b->target != from || b->kind == NULL || !(b->flags & BODY_THERE)) {
                continue;
            }
            break;
        case FIND_4:
            if (b->kind == NULL || !(b->flags & BODY_THERE) || b->unk3C == 0) {
                continue;
            }
            break;
        }
        d = (b->x - from->x) * (b->x - from->x) + (b->y - from->y) * (b->y - from->y) +
            (b->z - from->z) * (b->z - from->z);
        if (ABS(d) >= range) {
            continue;
        }
        if (width != 0) {
            s32 off = computeShortestAngleDelta(ratan2(from->x - b->x, b->y - from->y), angle);
            if (ABS(off) > width) {
                continue;
            }
        }
        range = d;
        found = b;
    }
    return found;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", setBodyTarget);
#else
Body* getTargetablePlayerBody(void); /* who is played */
extern struct { s32 unk0[3], aimed; } D_800B88A0; /* what is counted (menu2.c's Statistics) */
void setBodyTarget(Body* b, Body* target) {
    b->target = target;
    if (target == getTargetablePlayerBody()) {
        D_800B88A0.aimed++;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", animateAndDrawBodies);
#else
void buildEulerRotationMatrix(Matrix* m, SVec* angles); /* a rotation */
void scaleMatrixAxes(Matrix* m, s16* scale);   /* (scaled) */
s32 updateAnimationTrackAndBlend(AnimState* anim, s32 time, s32 n, s32 step);
void playBodyAnimationKeySounds(Body* b, s32 n, s32 step);
s32 drawSkeletonByType(Skeleton* s, Matrix* at);
void updateBodyHaloTransform(Body* b, s32 at0, s32 at1, s32 at2, s32 at3, s32 at4, s32 at5, s32 at6, s32 at7, s32 unused,
                   s32 unused2);     /* its halo (at: a matrix) */
extern struct { u32* face; u32* packet; } D_800B75D8[], *D_800B75F8; /* light swords' edges, and the next one's place */
extern s32 D_80086360;
extern s32 D_800B6EBC; /* (nobody asks) */
/* all are drawn, and their animations go on */
s32 animateAndDrawBodies(s32 time) {
    Body* b;
    s32 a = D_80086360;
    D_800B75F8 = D_800B75D8;
    if (D_800B6EB8 != 0) {
        a = D_800B6EBC;
    }
    D_800B6EBC = a;
    firstListItem(D_8007A094);
    while ((b = nextListItem(D_8007A094)) != NULL) {
        Matrix m;
        s32 i, drawn;
        if (b->kind == NULL || !(b->flags & BODY_THERE) || b->skeleton == NULL) {
            continue;
        }
        buildEulerRotationMatrix(&m, &b->angles);
        scaleMatrixAxes(&m, &b->scaleX);
        m.t[0] = b->x + b->offsetX;
        m.t[1] = b->y + b->offsetY;
        m.t[2] = b->z + b->offsetZ;
        for (i = 0; i < 4; i++) {
            s32 step;
            if (D_800B6EB8 == 1 && !(b->flags & BODY_GOES_ON)) {
                break;
            }
            step = updateAnimationTrackAndBlend(b->skeleton->anim, time, i, 0);
            if (step != 0) {
                playBodyAnimationKeySounds(b, i, step);
            }
        }
        if ((b->flags & BODY_FLICKERS) && (rand() & 0xFFF) < 819) {
            continue;
        }
        drawn = drawSkeletonByType(b->skeleton, &m);
        updateBodyHaloTransform(b, ((s32*)&m)[0], ((s32*)&m)[1], ((s32*)&m)[2], ((s32*)&m)[3], ((s32*)&m)[4], ((s32*)&m)[5],
                      ((s32*)&m)[6], ((s32*)&m)[7], 0, drawn);
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", drawSkeletonByType);
#else
#define SKEL_KIND(S) (((u8*)&(S)->model)[3]) /* 1: with bones */
s32 drawSkeletonByType(Skeleton* s, Matrix* at) {
    switch (SKEL_KIND(s)) {
    case 1:
        return drawSkeletalModel(s, at);
    default: /* (others there are not) */
        return 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", assignBodyKind);
#else
s32 allocateSkeletonBonesForModel(Skeleton* s, Model* model);
void setBodyScale(Body* b, s32 x, s32 y, s32 z);
/* it gets its kind's model; 0: no memory */
s32 assignBodyKind(Body* b, BodyKind* kind) {
    b->kind = kind;
    if (!allocateSkeletonBonesForModel(b->skeleton, &kind->model)) {
        return 0;
    }
    b->flags &= ~2;
    b->offsetX = kind->x;
    b->offsetY = kind->y;
    b->offsetZ = kind->z;
    setBodyScale(b, kind->scale, kind->scale, kind->scale);
    b->radius = kind->radius;
    b->height = kind->height;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", setBodyScale);
#else
/* how large it is (4096: as the model) */
void setBodyScale(Body* b, s32 x, s32 y, s32 z) {
    s32 most;
    b->scaleX = x;
    b->scaleY = y;
    b->scaleZ = z;
    x = ABS(x);
    y = ABS(y);
    z = ABS(z);
    if (y < z) {
        most = x < z ? z : x;
    } else {
        most = x < y ? y : x;
    }
    b->skeleton->scale = most;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", findBodyBoneByKind);
#else
/* the model's bone of that kind (0 if there is none) */
s32 findBodyBoneByKind(Body* b, s32 kind) {
    Model* m = ADDR24(b->skeleton->model);
    s32 i;
    for (i = 0; i < m->boneCount; i++) {
        if (m->bones[i].kind == kind) {
            return i;
        }
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", pickRandomNonRootPartBone);
#else
/* any bone that is there, but not the first (it may be hidden) */
s32 pickRandomNonRootPartBone(Body* b) {
    Model* m = ADDR24(b->skeleton->model);
    s32 bones = m->boneCount;
    s32 i = rand() % bones;
    s32 not = b->skeleton->flags | 1;
    while ((not & (1 << i)) || m->bones[i].part == -1) {
        i--;
        if (i < 0) {
            i = bones - 1;
        }
    }
    return i;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", disableChildBones);
#else
/* the bones right on this one are not drawn any more; 0: there is no such bone */
s32 disableChildBones(Body* b, u32 bone) {
    Skeleton* s = b->skeleton;
    Model* m = ADDR24(s->model);
    s32 i;
    if (bone >= m->boneCount) {
        return 0;
    }
    for (i = m->bones[bone].child; i >= 0; i = m->bones[i].next) {
        s->flags |= 1 << i;
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", enableBodyBone);
#else
/* a bone is drawn again */
s32 enableBodyBone(Body* b, u32 bone) {
    Skeleton* s = b->skeleton;
    if (bone >= ((Model*)ADDR24(s->model))->boneCount) {
        return 0;
    }
    s->flags &= ~(1 << bone);
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", destroyBody);
#else
void stopLightningBoltsByMask(s32 bolts); /* lightning ends */
void bodyRemovalHook(void);
void destroySkeleton(Skeleton* s);
/* it goes */
void destroyBody(Body* b) {
    stopLightningBoltsByMask((s16)b->boltsFrom);
    stopLightningBoltsByMask((s16)b->boltsTo);
    bodyRemovalHook();
    destroySkeleton(b->skeleton);
    b->skeleton = NULL;
    removeListItem(D_8007A094, b);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", processBodyContacts);
#else
s32 getBoneBoundingSphere(Body* b, s32 bone, SVec* at);
s32 checkBodyPairContact(Body* a, Body* b);
List* copyListCursor(List* list, List* copy); /* to go through a list while somebody else does */
void releaseObjectList(List* list);
/* somebody is told: D_800B77C4 says what */
static inline s32 tell(Body* who) {
    Process* p = who->process;
    if (p != NULL && p->touched != NULL) {
        Process* runs = D_800B7790;
        D_800B7790 = p;
        p->touched();
        D_800B7790 = runs;
        return 1;
    }
    return 0;
}
static inline s32 touch(Body* by, Body* who, s32 what, s32 byPart, s32 part) {
    D_800B77C4.by = by;
    D_800B77C4.who = who;
    D_800B77C4.what = what;
    D_800B77C4.byPart = byPart;
    D_800B77C4.part = part;
    D_800B77C4.weapon = by->weapon;
    return tell(who);
}
/* how far it reaches at most */
static inline s32 model_radius(Body* b) {
    s32 r = b->skeleton != NULL ? ((Model*)ADDR24(b->skeleton->model))->radius : b->radius;
    if (b->scaleZ != 0x1000) {
        r = r * b->scaleZ >> 12;
    }
    return r;
}
#define HITS(B) ((B)->part != 0 && (B)->partWhat != 0)
#define APART_2(A, B) (((A).x - (B).x) * ((A).x - (B).x) + ((A).y - (B).y) * ((A).y - (B).y))
#define APART_3(A, B) (APART_2(A, B) + ((A).z - (B).z) * ((A).z - (B).z))
#define OVERLAP_XY(A, B) (APART_2(*(A), *(B)) < ((A)->radius + (B)->radius) * ((A)->radius + (B)->radius))
#ifdef TPM_PORT
/* One bit per list position. Within this square even the longest diagonal
 * fits in signed squared distance. Outside it, wrapped misses can be hits.
 * Always visit striking parts, even on a miss, for the bone queries. */
extern void* calloc(__SIZE_TYPE__, __SIZE_TYPE__);
extern void free(void*);
typedef struct {
    ListNode* node[32];
    u32 x[32], y[32], special, balls, team[4];
} ContactBlock;

/* The swept test first compares distance from lastX/Y with the square of
 * the Manhattan step plus both radii. Bound its magnitude by 384+128,
 * including negative radii. Ball vs ball uses current XY instead, so it
 * must bypass this filter. */
static inline s32 contactCenter(Body* b, s32* x, s32* y) {
    if (HITS(b)) return 0;
    *x = b->x;
    *y = b->y;
    if (b->kind == BODY_BALL) {
        *x = b->lastX;
        *y = b->lastY;
        if (ABS(b->x - *x) + ABS(b->y - *y) + ABS(b->radius) > 384) return 0;
    } else if ((u32)(b->radius + 128) > 256) return 0;
    return (u32)(*x + 16384) < 32768 && (u32)(*y + 16384) < 32768;
}

/* Expand each interval by 512, half a cell in either direction.
 * Masking the cell index at either boundary only adds false positives. */
static u32 indexContacts(ContactBlock* blocks, ListNode* node, u32 capacity) {
    u32 i = 0;
    for (; node; i++, node = node->next) {
        if (i == capacity) return 0;
        ContactBlock* block = blocks + (i >> 5);
        Body* b = (Body*)(node + 1);
        u32 bit = 1u << (i & 31);
        block->node[i & 31] = node;
        if (!b->what) continue;
        /* Common equal-what exclusions, including crowded cells. */
        if (b->what == 1 || b->what == 2) block->team[b->what] |= bit;
        if (b->what >= BODY_SHOT && b->what < BODY_SHOTS_END) block->team[3] |= bit;
        if (b->kind == BODY_BALL) block->balls |= bit;
        s32 x, y;
        if (!contactCenter(b, &x, &y)) {
            block->special |= bit;
            continue;
        }
        x = (x + 16384 + 512) >> 10;
        y = (y + 16384 + 512) >> 10;
        block->x[x & 31] |= bit;
        block->x[(x - 1) & 31] |= bit;
        block->y[y & 31] |= bit;
        block->y[(y - 1) & 31] |= bit;
    }
    return (i + 31) >> 5;
}

typedef struct {
    ContactBlock *block, *end;
    u32 mask, x, y, team, ball;
} ContactScan;

static inline __attribute__((always_inline)) u32 contactMask(ContactScan* scan) {
    ContactBlock* block = scan->block;
    return (block->special | (scan->ball & block->balls) |
            (block->x[scan->x] & block->y[scan->y])) & ~block->team[scan->team];
}

static inline __attribute__((always_inline)) ListNode* nextContact(ContactScan* scan) {
    while (!scan->mask) {
        if (++scan->block == scan->end) return NULL;
        scan->mask = contactMask(scan);
    }
    u32 slot = __builtin_ctz(scan->mask);
    scan->mask &= scan->mask - 1;
    return scan->block->node[slot];
}

/* A callback can change ANY body or list link. Continue at the already
 * saved next link, discard every cached position, and reindex only between
 * rows. Bound rebuild work when combat produces many callbacks. */
#define CONTACT(...) do { if (touch(__VA_ARGS__)) indexed = scanning = 0; } while (0)
#else
#define CONTACT touch
#endif
/* who touches whom? Both are told: bodies that touch; the parts that hit, if each has one, and they do; and a part that
 * touches the other's body. */
s32 processBodyContacts(void) {
    Body *a, *b;
    SVec partA, partB;
    s32 radiusA = 0;
    s32 radiusB = 0;
#ifdef TPM_PORT
    ContactBlock* blocks = NULL;
    u32 start = 0, count = 0;
    s32 indexed = 0, cooldown = 0, interval = 0;
#endif
    D_800B77C4.unk18 = 0;
    firstListItem(D_8007A094);
    while ((a = nextListItem(D_8007A094)) != NULL) {
        List copy;
        List* rest;
        s32 hits = 0;
#ifdef TPM_PORT
        if (indexed) start++;
#endif
        if (a->what == 0) {
            continue;
        }
        if (HITS(a)) {
            radiusA = getBoneBoundingSphere(a, a->part, &partA);
            if (a->reach > 0) {
                radiusA = a->reach;
            }
            if (radiusA > 0) {
                hits = 1;
            }
        }
        /* with those behind it in the list */
        rest = copyListCursor(D_8007A094, &copy);
#ifdef TPM_PORT
        if (cooldown > 0) cooldown--;
        if (!indexed && !cooldown && rest->count >= 96 && rest->at) {
            free(blocks);
            count = ((u32)rest->count + 31) >> 5;
            blocks = calloc(count, sizeof(*blocks));
            if (blocks) {
                count = indexContacts(blocks, rest->at, rest->count);
                indexed = count != 0;
                /* Retry next row after an isolated hit: walking the remaining
                 * shots is expensive. Back off if rebuilds keep failing to
                 * survive two complete rows. */
                if (start >= 2 || !interval) interval = 1;
                else if (interval < 128) interval *= 2;
                cooldown = interval;
                start = 0;
            } else {
                cooldown = -1;
            }
        }
        ContactScan scan;
        s32 x, y;
        s32 scanning = indexed && rest->at && contactCenter(a, &x, &y);
        if (scanning) {
            scan.block = blocks + (start >> 5);
            scan.end = blocks + count;
            scan.ball = a->kind == BODY_BALL ? ~0u : 0;
            scan.x = (x + 16384) >> 10;
            scan.y = (y + 16384) >> 10;
            scan.team = a->what == 1 || a->what == 2 ? a->what : 0;
            if (a->what >= BODY_SHOT && a->what < BODY_SHOTS_END && a->what != BODY_FORCE)
                scan.team = 3;
            scan.mask = contactMask(&scan) & (~0u << (start & 31));
        }
        ListNode* next;
        for (ListNode* node = scanning ? nextContact(&scan) : rest->at; node != NULL;
             node = scanning ? nextContact(&scan) : next) {
            /* Keep the plain walk tight after invalidation. For ordinary
             * bodies a wrapped XY miss cannot touch or move either body. */
            if (!scanning && !hits && a->kind != BODY_BALL) {
                while (node) {
                    b = (Body*)(node + 1);
                    if (OVERLAP_XY(a, b) || HITS(b) || b->kind == BODY_BALL) break;
                    node = node->next;
                }
                if (!node) break;
            }
            next = node->next;
            b = (Body*)(node + 1);
#else
        while ((b = nextListItem(rest)) != NULL) {
#endif
            s32 how;
            if (b->what == 0) {
                continue;
            }
            if (!(a->what == BODY_FORCE && b->what == BODY_SHOT)) {
                if (a->what == b->what || a->side == b->what || b->side == a->what) {
                    continue;
                }
                if (b->what >= BODY_SHOT && b->what < BODY_SHOTS_END && a->what >= BODY_SHOT &&
                    a->what < BODY_SHOTS_END) {
                    continue;
                }
            }
#ifdef TPM_PORT
            /* The plain walk above already checked XY for ordinary pairs. */
            if (!hits && !HITS(b) && a->kind != BODY_BALL && b->kind != BODY_BALL) {
                if ((scanning && !OVERLAP_XY(a, b)) || b->z + b->height < a->z || a->z + a->height < b->z)
                    continue;
                how = 1;
            } else {
                how = checkBodyPairContact(a, b);
                /* A swept hit can move either ball even without a callback. */
                if (how > 0 && (a->kind == BODY_BALL || b->kind == BODY_BALL))
                    indexed = scanning = 0;
            }
#else
            how = checkBodyPairContact(a, b);
#endif
            if (how < 0) {
                continue;
            }
            if (how > 0) {
                /* (a shot is told last) */
                if (a->what == BODY_SHOT) {
                    CONTACT(a, b, a->what, 0, 0);
                    CONTACT(b, a, b->what, 0, 0);
                } else {
                    CONTACT(b, a, b->what, 0, 0);
                    CONTACT(a, b, a->what, 0, 0);
                }
            }
            if (b->partWhat != 0 && b->part != 0) {
                radiusB = getBoneBoundingSphere(b, b->part, &partB);
                if (b->reach > 0) {
                    radiusB = b->reach;
                }
            }
            if (hits) {
                s32 near = model_radius(a) + model_radius(b);
                if (near * near < APART_2(*a, *b)) {
                    continue;
                }
                if (b->partWhat != 0 && b->part != 0) {
                    radiusB = getBoneBoundingSphere(b, b->part, &partB);
                    if (b->reach > 0) {
                        radiusB = b->reach;
                    }
                    if (radiusB > 0 && APART_3(partA, partB) < (radiusA + radiusB) * (radiusA + radiusB)) {
                        CONTACT(b, a, b->partWhat, 1, 1);
                        CONTACT(a, b, a->partWhat, 1, 1);
                    }
                }
                if (APART_2(partA, *b) < (radiusA + b->radius) * (radiusA + b->radius)) {
                    D_800B77C4.unk18 = 0;
                    CONTACT(b, a, b->what, 0, 1);
                    D_800B77C4.unk18 = 0;
                    CONTACT(a, b, a->partWhat, 1, 0);
                }
            }
            if (b->partWhat != 0 && b->part != 0 &&
                APART_2(partB, *a) < (radiusB + a->radius) * (radiusB + a->radius)) {
                D_800B77C4.unk18 = 0;
                CONTACT(b, a, b->partWhat, 1, 0);
                D_800B77C4.unk18 = 0;
                CONTACT(a, b, a->what, 0, 1);
            }
        }
        releaseObjectList(rest);
    }
#ifdef TPM_PORT
    free(blocks);
#endif
#undef CONTACT
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", getBoneBoundingSphere);
#else
void rotateByTransposeAndTranslate(SVec* to, SVec* at, Matrix* m); /* a place of the matrix's in the world */
#define BONE_NONE_RADIUS 20
/* where a bone of it is, and how large (its radius); if that is not drawn: the middle of the body */
s32 getBoneBoundingSphere(Body* b, s32 bone, SVec* at) {
    Skeleton* s = b->skeleton;
    Matrix* bones = s ? s->bones : NULL;
    if (bones && (u32)bone < 32 && ((u32)s->drawn & (1u << bone))) {
        Model* m = ADDR24(s->model);
        if (m && bone < m->boneCount && m->bones && m->parts) {
            s32 index = m->bones[bone].part;
            if (index >= 0 && index < m->unk0) {
                ModelPart* part = &m->parts[index];
                rotateByTransposeAndTranslate(at, &part->center, &bones[bone]);
                return part->radius;
            }
        }
    }
    at->x = bones ? bones[0].t[0] : b->x;
    at->y = bones ? bones[0].t[1] : b->y;
    at->z = (bones ? bones[0].t[2] : b->z) + b->height / 2;
    return BONE_NONE_RADIUS;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", switchBodyAnimationAtHalfPreviousKey);
#else
/* another animation, at half the key the one before was at */
s32 switchBodyAnimationAtHalfPreviousKey(Body* b, s32 n) {
    s32 key = getBodyAnimationTrack(b, 0)->time / 2 >> 12;
    playBodyAnimation(b, n, ANIM_AT_ONCE);
    getBodyAnimationTrack(b, 0)->last = key << 12;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", getBoneRotationOffsetX);
#else
/* how a bone is turned besides what the animation does: up or down (x), to a side (y) */
#define TURNS(S) ((SVec*)(S)->unkC)
s32 getBoneRotationOffsetX(Body* b, u32 bone) {
    Skeleton* s = b->skeleton;
    if (bone >= ((Model*)ADDR24(s->model))->boneCount) {
        return 0;
    }
    return TURNS(s)[bone].x;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", setBoneRotationOffsetY);
#else
s32 setBoneRotationOffsetY(Body* b, u32 bone, s32 angle) {
    Skeleton* s = b->skeleton;
    if (bone >= ((Model*)ADDR24(s->model))->boneCount) {
        return 0;
    }
    TURNS(s)[bone].y = angle;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", getBoneRotationOffsetY);
#else
s32 getBoneRotationOffsetY(Body* b, u32 bone) {
    Skeleton* s = b->skeleton;
    if (bone >= ((Model*)ADDR24(s->model))->boneCount) {
        return 0;
    }
    return TURNS(s)[bone].y;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", setBoneRotationOffsetX);
#else
s32 setBoneRotationOffsetX(Body* b, u32 bone, s32 angle) {
    Skeleton* s = b->skeleton;
    if (bone >= ((Model*)ADDR24(s->model))->boneCount) {
        return 0;
    }
    TURNS(s)[bone].x = angle;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", stopBodyOverlayAnimation);
#else
/* the second animation goes: fades out in that time, or at once */
void stopBodyOverlayAnimation(Body* b, s32 time, s32 fades) {
    if (fades == 1) {
        fadeOutAnimationTrack(b->skeleton->anim, b->track2, time);
    } else if (b->track2 != -1) {
        clearAnimationTrack(b->skeleton->anim, b->track2);
        b->track2 = -1;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", findBodyAnimationByKind);
#else
/* which of its animations is for that (0: none) */
s32 findBodyAnimationByKind(Body* b, s32 what) {
    s32 found = 0;
    s32 i;
    for (i = 0; i < b->kind->animCount; i++) {
        if (b->kind->anims[i].what == what) {
            found = i;
            break;
        }
    }
    return found;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", notifyBodiesOfExplosion);
#else
s32 getScaledSquaredDistance(s16* a, s16* b);
/* an explosion: those that are near enough are told, but no shots */
void notifyBodiesOfExplosion(Body* by, s32 radius) {
    s32 near = radius * radius >> 12;
    ListNode* n;
    for (n = D_8007A094->first; n != NULL; n = n->next) {
        Body* b = (Body*)(n + 1);
        if (b != by && b->what != 0 && b->what != BODY_SHOT && getScaledSquaredDistance(&by->x, &b->x) <= near) {
            D_800B77C4.force = 0x7FFF;
            touch(by, b, BODY_EXPLOSION, 0, 0);
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", saveBodyAppearance);
#else
/* what is saved of what a body looks like */
typedef struct {
    /* 0x00 */ s32 time, time2; /* of its two animations */
    /* 0x08 */ u16 flags;       /* 1: they stand still, 2: MARK_HOLD */
    /* 0x0A */ u8 anim;
    /* 0x0B */ u8 ended, passed; /* MARK_ENDED, MARK_PASSED */
    /* 0x0D */ u8 anim2, unkE[2];
    /* 0x10 */ s16 radius, height;
    /* 0x14 */ s32 skeletonFlags, hidden;
} BodyLook; /* size = 0x1C */
AT(BodyLook, radius, 0x10);
SIZE(BodyLook, 0x1C);
extern BodyLook D_800B6F68;
/* (the size) */
s32 saveBodyAppearance(Body* b, BodyLook** save) {
    if (b == NULL) {
        return 0;
    }
    if (save != NULL) {
        Skeleton* s = b->skeleton;
        AnimTrack* track;
        fillMemoryBytes(&D_800B6F68, 0, sizeof(BodyLook));
        if (s->anim->paused) {
            D_800B6F68.flags = 1;
        }
        track = getBodyAnimationTrack(b, 0);
        if (b->skeleton->anim->tracks[b->track].marks & MARK_HOLD) {
            D_800B6F68.flags |= 2;
        }
        D_800B6F68.anim = b->anim;
        D_800B6F68.time = track->time;
        if (track->marks & MARK_ENDED) {
            D_800B6F68.ended = 1;
        }
        if (track->marks & MARK_PASSED) {
            D_800B6F68.passed = 1;
        }
        D_800B6F68.anim2 = b->anim2;
        if (b->track2 >= 0) {
            D_800B6F68.time2 = getBodyAnimationTrack(b, 1)->time;
        }
        D_800B6F68.radius = b->radius;
        D_800B6F68.height = b->height;
        D_800B6F68.hidden = s->hidden;
        D_800B6F68.skeletonFlags = s->flags;
        *save = &D_800B6F68;
    }
    return sizeof(BodyLook);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", restoreBodyAppearance);
#else
/* and as it was again */
s32 restoreBodyAppearance(Body* b, BodyLook* save) {
    Skeleton* s = b->skeleton;
    AnimTrack* track;
    playBodyAnimation(b, save->anim, ANIM_AT_ONCE);
    track = getBodyAnimationTrack(b, 0);
    updateAnimationTrackAndBlend(s->anim, 0, b->track, save->time);
    if (save->ended) {
        track->marks |= MARK_ENDED;
    }
    if (save->passed) {
        track->marks |= MARK_PASSED;
    }
    if (save->flags & 2) {
        b->skeleton->anim->tracks[b->track].marks |= MARK_HOLD;
    }
    if (save->anim2 != 0) {
        playBodyOverlayAnimation(b, save->anim2, ANIM_AT_ONCE);
        getBodyAnimationTrack(b, 1);
        if (save->time2 < 0) {
            save->time2 = 0;
        }
        updateAnimationTrackAndBlend(s->anim, 0, b->track2, save->time2);
    }
    b->radius = save->radius;
    b->height = save->height;
    if (save->flags & 1) {
        s->anim->paused = 1;
    }
    s->hidden = save->hidden;
    s->flags = save->skeletonFlags;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", saveBodyState);
#else
typedef struct {
    /* 0x00 */ Body body;
    /* 0x88 */ BodyLook look;
} BodySave;
SIZE(BodySave, 0xA4);
extern BodySave D_800B6EC4;
/* a whole body is saved (the player's): the size */
s32 saveBodyState(Body* b, BodySave** save) {
    if (save != NULL) {
        BodyLook* look;
        D_800B6EC4.body = *b;
        saveBodyAppearance(b, &look);
        D_800B6EC4.look = *look;
        *save = &D_800B6EC4;
    }
    return sizeof(BodySave);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", createBodyFromSave);
#else
/* a new one, from there */
Body* createBodyFromSave(BodySave* save, BodyKind* kind) {
    Body* b = createBody(1);
    Body new;
    if (kind != NULL) {
        assignBodyKind(b, kind);
    }
    new = *b;
    *b = save->body;
    b->kind = new.kind;
    b->skeleton = new.skeleton;
    restoreBodyAppearance(b, &save->look);
    return b;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", resolveBodyMovementCollisions);
#else
#define WALKS(B) ((B)->what > 0 && (B)->what < BODY_WALKS_END)
/* does it walk into others, on its way to a place? They push each other aside, the heavier one less. */
s32 resolveBodyMovementCollisions(Body* b, SVec* to) {
    SVec step;
    s32 z, top, radius;
    s32 touches = 0;
    Body* other;
    if (b->kind == NULL) {
        return 0;
    }
    step.x = to->x - b->x;
    step.y = to->y - b->y;
    step.z = to->z - b->z;
    z = to->z;
    top = z + b->height;
    radius = b->radius;
    firstListItem(D_8007A094);
#ifdef TPM_PORT
    /* Mirror runtime.h's nextListItem, including the extra advance when
     * bumps stops and the rewind on NULL. Rejected bodies call no code
     * that can observe the cursor, so publish it only on a hit or exit. */
    s32 remaining = D_8007A094->count;
    ListNode* next = NULL;
    for (;;) {
        if (remaining && b->bumps) {
            /* Skip distant bodies in index order until the first possible
             * contact. The last node still supplies the live tail link. */
            while (remaining > 1) {
                ListNode* node = D_8007A094->nodes[remaining - 1];
                if (!node) break;
                other = (Body*)(node + 1);
                s32 reach = radius + other->radius;
                if (APART_2(*to, *other) < reach * reach) break;
                --remaining;
            }
        }
        ListNode* node = remaining ? D_8007A094->nodes[--remaining] : next;
        if (!node || !b->bumps) {
            D_8007A094->at = node ? node->next : D_8007A094->first;
            break;
        }
        if (!remaining) next = node->next;
        other = (Body*)(node + 1);
        /* Most bodies are far away. Test the exact wrapped distance before
         * branching on kind, walking status and vertical overlap. */
        if (APART_2(*to, *other) >= (radius + other->radius) * (radius + other->radius)) {
            continue;
        }
#else
    while ((other = nextListItem(D_8007A094)) != NULL && b->bumps) {
#endif
        SVec from, side;
        s32 weight, weight2, speed, angle, sine, cosine, push, push2;
        if (other->kind == NULL || other == b || !WALKS(other)) {
            continue;
        }
        if (other->z + other->height < z || top < other->z) {
            continue;
        }
#ifndef TPM_PORT
        if (APART_2(*to, *other) >= (radius + other->radius) * (radius + other->radius)) {
            continue;
        }
#else
        D_8007A094->at = node->next;
#endif
        weight = b->weight;
        weight2 = other->weight;
        speed = (SquareRoot0(step.x * step.x + step.y * step.y + step.z * step.z) << 12) / D_800B7780;
        from.x = b->x - other->x;
        from.y = b->y - other->y;
        from.z = b->z - other->z;
        angle = ratan2(from.y, from.x);
        sine = lookupFixedSine(angle);
        cosine = lookupFixedCosine(angle);
        push2 = (weight << 12) / (weight + weight2) * speed >> 12;
        push = (weight2 << 12) / (weight + weight2) * speed >> 12;
        side.x = -from.y;
        side.y = from.x;
        side.z = from.z;
        if ((side.x * step.x >> 12) + (side.y * step.y >> 12) + (side.z * step.z >> 12) > 0) {
            push = -push;
        }
        D_800B77C4.x = cosine * push >> 12;
        D_800B77C4.y = sine * push >> 12;
        D_800B77C4.z = step.z;
        touch(other, b, BODY_BUMP, 0, 0);
        D_800B77C4.x = sine * push2 >> 12;
        D_800B77C4.y = -cosine * push2 >> 12;
        D_800B77C4.z = step.z;
        touch(b, other, BODY_BUMP, 0, 0);
        touches = 1;
        b->bumpedInto = other;
#ifdef TPM_PORT
        /* Rejoin the live index only if its slot still names the cursor.
         * A callback can replace the array, unlink bodies or move the
         * cursor. Fall back to the linked walk on any mismatch. */
        next = D_8007A094->at;
        if (remaining && (remaining > D_8007A094->count ||
                          D_8007A094->nodes[remaining - 1] != next)) {
            remaining = 0;
        }
#endif
    }
    b->bumped = b->bumps;
    return touches;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", notifyBodyOfContact);
#else
/* somebody is told that something touches him */
void notifyBodyOfContact(Body* who, Body* by, s32 what, s32 byPart, s32 part, s32 weapon) {
    D_800B77C4.by = by;
    D_800B77C4.who = who;
    D_800B77C4.what = what;
    D_800B77C4.byPart = byPart;
    D_800B77C4.part = part;
    D_800B77C4.weapon = weapon;
    tell(who);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", setBodyBoneVisibility);
#else
/* one bone of it: 1: drawn, 2: not drawn (`hidden`), else: not drawn */
void setBodyBoneVisibility(Body* b, s32 bone, s32 how) {
    Skeleton* s = b->skeleton;
    if (how == 1) {
        s->flags &= ~(1 << bone);
        s->hidden &= ~(1 << bone);
    } else if (how == 2) {
        s->hidden |= 1 << bone;
    } else {
        s->flags |= 1 << bone;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", doesMoveApproachNearbyBody);
#else
/* does the way from one place to another lead closer to somebody who is near there? (not `but`) */
s32 doesMoveApproachNearbyBody(s32 height, s32 unused, SVec* from, SVec* to, Body* but) {
    s32 z = to->z;
    s32 top = z + height;
    Body* b;
    firstListItem(D_8007A094);
    while ((b = nextListItem(D_8007A094)) != NULL) {
        if (b == but || b->kind == NULL || !WALKS(b)) {
            continue;
        }
        if (b->z + b->height < z || top < b->z) {
            continue;
        }
        if (APART_2(*to, *b) < (b->radius + 128) * (b->radius + 128) && APART_3(*to, *b) < APART_3(*from, *b)) {
            return 1;
        }
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", checkBodyPairContact);
#else
s32 normalizeVectorAndGetLength(s32 x, s32 y, s32 z, SVec* to); /* the same direction, 4096 long; how long it was */
/* do two touch? 1: yes, 0: no, -1: they are not at the same height. A ball that touches the other (from where it was a
 * frame ago) is moved there, but not the Force. */
s32 checkBodyPairContact(Body* a, Body* b) {
    s32 ball = 0;
    if (a->kind == BODY_BALL) {
        ball = b->kind != BODY_BALL;
    }
    if (b->kind == BODY_BALL && a->kind != BODY_BALL) {
        Body* swap = a;
        a = b;
        b = swap;
        ball = 1;
    }
    if (ball) {
        s32 radius = a->radius;
        s32 radius2 = b->radius;
        SVec step;
        s32 reach;
        if (b->z + b->height < a->z - radius) {
            return -1;
        }
        if (a->z + radius < b->z) {
            return -1;
        }
        step.x = a->x - a->lastX;
        step.y = a->y - a->lastY;
        reach = ABS(step.x) + ABS(step.y) + radius + radius2;
        if ((a->lastX - b->x) * (a->lastX - b->x) + (a->lastY - b->y) * (a->lastY - b->y) < reach * reach) {
            s32 length = normalizeVectorAndGetLength(step.x, step.y, 0, &step);
            SVec to, nearest;
            s32 along;
            to.x = b->x - a->lastX;
            to.y = b->y - a->lastY;
            along = (step.x * to.x >> 12) + (step.y * to.y >> 12);
            if (along >= 0) {
                s32 near = (radius + radius2) * (radius + radius2);
                s32 apart;
                if (length >= along) {
                    nearest.x = a->lastX + (step.x * along >> 12);
                    nearest.y = a->lastY + (step.y * along >> 12);
                    apart = APART_2(nearest, *b);
                } else {
                    apart = APART_2(*a, *b);
                }
                if (apart < near) {
                    if (a->what != BODY_FORCE) {
                        a->x = b->x;
                        a->y = b->y;
                        a->z = b->z;
                    }
                    return 1;
                }
            }
        }
        return 0;
    }
    if (b->z + b->height < a->z || a->z + a->height < b->z) {
        return -1;
    }
    return OVERLAP_XY(a, b);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", handleWorldTaskMessage);
#else
extern s32 D_80077914, D_80088978; /* how long a frame is to be, and was (video.c) */
extern u8* D_800B6F88;  /* the spawns that are in sight (their numbers, 0: the end) */
extern u8 D_8007A09C[]; /* (none) */
extern s32 D_80057C94;  /* the floor mirrors (level 8) */
void setGteDepthScaleFactors(void);
void prepareDistantTerrainTextures(void);
void updateCameraHaze(Vec3* at);
s32 saveLevelBlockState(s32 a);
s32 loadLevelBlockState(s32 a);
/* lights in the world */
typedef struct {
    /* 0x0 */ u16 x, y, z; /* (as the world has them: positive numbers) */
    /* 0x6 */ s16 fades;   /* so much each frame; at 10 it is over */
    /* 0x8 */ s16 color;   /* 5 bits each */
    /* 0xA */ s16 bright;
} Light; /* size = 0xC */
SIZE(Light, 0xC);
#define LIGHTS 10
extern s32 D_800B6F90;
extern Light D_800B6F98[LIGHTS];
/* the task "Bapworld" */
s32 handleWorldTaskMessage(s32 message, s32 a, s32 b) {
    s32 answer = TASK_IGNORES;
    Vec3 at;
    fillMemoryBytes(&at, 0, sizeof(at));
    switch (message) {
    case MSG_INIT:
        answer = TASK_DONE;
        break;
    case MSG_LEVEL:
        D_80077914 = 2;
        D_80088978 = 2;
        setGteDepthScaleFactors();
        D_800B6F88 = D_8007A09C;
        D_8009A9A0->time = 0;
        D_80057C94 = D_800B6AD4 == 8;
        D_800B6F90 = 0;
        prepareDistantTerrainTextures();
        updateCameraHaze(&at);
        return TASK_DONE;
    case MSG_SAVE:
        answer = saveLevelBlockState(a);
        break;
    case MSG_LOAD:
        answer = loadLevelBlockState(a);
        break;
    }
    return answer;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", drawWorldFrame);
#else
void renderWorldAndReflections(void);
void fadeWorldLights(void);
/* The packets' addresses have no segment (KUSEG); while the level is drawn they are KSEG0's. (The port's are the host's:
 * they stay as they are.) */
#ifdef TPM_PORT
#define SEGMENT_ON(P) ((void)0)
#define SEGMENT_OFF(P) ((void)0)
#else
#define SEGMENT_ON(P) ((P) = (u8*)((u32)(P) | 0x80000000))
#define SEGMENT_OFF(P) ((P) = (u8*)((u32)(P) & 0x7FFFFFFF))
#endif
/* the level is drawn */
void drawWorldFrame(void) {
    SEGMENT_ON(D_80088A08);
    SEGMENT_ON(D_80088A2C);
    renderWorldAndReflections();
    SEGMENT_OFF(D_80088A08);
    SEGMENT_OFF(D_80088A2C);
    fadeWorldLights();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", renderWorldAndReflections);
#else
s32 isPlayerHangingFromLedge(void);
void animateWorldTextures(s32 time);
void transposeRotationInPlace(Matrix* m);
void advanceWorldGlows(s32 a);
void* applyWorldCellLights(Light* from, Light* end, void* to, s32 bytes);
void setGteCameraTransform(Matrix* m, s32 a);
void* drawDistantTerrain(void* packets, u32* ot, s32 a, s32 b);
u32* advanceAndDrawWorldMovers(s32 frames, u8* seen, u8* seen2, s32 a, void* packets);
void setWorldCameraAndFrustum(Matrix* m, s32 x, s32 y, s32 a);
void* drawWorldFromCamera(void* packets, u32* ot, s32 x, s32 y, s32 z, s32 a, u8* cell, s32 page, void* end, s32 b, s32 time);
void unlinkMoversFromWorldBlocks(u8* seen);
extern u8 D_80057737;                 /* the bits of the camera's place (the top byte of a word, as the player's) */
extern s32 D_80057248, D_8005724C, D_80057250; /* (updateCameraHaze sets them, by the camera's place) */
/* The world has eight groups of polygons that get darker or brighter: how bright they are, and by how much that changes
 * each frame: the other way as soon as a group's bit in the player's place is another one than before */
extern u8 D_80080A9C[8];
extern s8 D_8007A0A0[8];
extern u8 D_8007A0A8;
extern u8* D_8009A998;                /* the world's cells: 256 to a row, 8 bytes each; */
extern s32 D_8009A9AC;                /* the first row's number */
extern s32 D_8009912C;                /* how much room is for its packets */
extern s32 D_800B6F94;                /* so much further back in the drawing order */
extern void *D_800B6F8C, *D_800B6F84; /* the lights' cells (put back by restoreWorldCellColors) */
extern s32 D_80077928;                /* which of the two frames is drawn into */
#define LIGHT_BYTES 10000
#define SEEN_BYTES 4096
#define WORLD_ZERO 0x8000             /* the world's places are positive numbers */
#define FLOOR 0x4000                  /* of the hall whose floor mirrors */
static inline void draw_world(Matrix* m, u8* end) {
    setWorldCameraAndFrustum(m, 160, 120, 0x1000);
    D_80088A08 = drawWorldFromCamera(D_80088A08, D_80088A14 + D_800B6F94, m->t[0], m->t[1], m->t[2], D_80057250,
                               D_8009A998 + (m->t[0] >> 8) * 8 + ((m->t[1] >> 8) - D_8009A9AC) * 2048,
                               (D_80077928 ^ 1) * 16 + 256, end, 0xF840FC10, D_8009A9A0->time * 120);
}
void renderWorldAndReflections(void) {
    Hero* hero = getPlayerHero();
    u8* end = D_80088A08 + D_8009912C;
    Matrix m;
    u8* seen;
    s32 i, bits, changed;
    s32 z, a;
    u32* p;
    animateWorldTextures(D_8009A9A0->time);
    updateCameraHaze((Vec3*)D_800B7740.t);
    D_800B6F8C = D_80088A2C - LIGHT_BYTES;
    D_800B6F88 = D_80088A2C - LIGHT_BYTES - SEEN_BYTES;
    bits = isPlayerHangingFromLedge() ? D_80057737 : ((u8*)&hero->under.face)[3];
    changed = bits ^ D_8007A0A8;
    if (changed != 0 && hero->under.face != 0 && !(*(s32*)ADDR24(hero->under.face) & 0x80080)) {
        D_8007A0A8 = bits;
        for (i = 0; i < 8; i++, changed >>= 1) {
            if (changed & 1) {
                D_8007A0A0[i] = -D_8007A0A0[i];
            }
        }
    }
    for (i = 0; i < 8; i++) {
        s32 bright = D_80080A9C[i] + D_8007A0A0[i];
        if (bright < 0) {
            bright = 0;
        }
        if (bright > 255) {
            bright = 255;
        }
        D_80080A9C[i] = bright;
    }
    m = D_800B7740;
    m.m[1][0] = D_800B7740.m[2][0];
    m.m[1][1] = D_800B7740.m[2][1];
    m.m[1][2] = D_800B7740.m[2][2];
    m.m[2][0] = -D_800B7740.m[1][0];
    m.m[2][1] = -D_800B7740.m[1][1];
    m.m[2][2] = -D_800B7740.m[1][2];
    transposeRotationInPlace(&m);
    m.t[0] += WORLD_ZERO;
    m.t[1] += WORLD_ZERO;
    m.t[2] += WORLD_ZERO;
    advanceWorldGlows(0xC000);
    D_800B6F84 = applyWorldCellLights(D_800B6F98, D_800B6F98 + D_800B6F90, D_800B6F8C, LIGHT_BYTES);
    setGteCameraTransform(&m, 0x1000);
    D_80088A08 = drawDistantTerrain(D_80088A08, D_80088A14 + D_800B6F94 + 2, D_8005724C, D_80057248);
    p = advanceAndDrawWorldMovers(D_80077914, (u8*)(((u32)D_800B6F88 & 0x7FFFFFFF) | D_80057C94 << 31), D_800B6F88, D_80057250,
                      D_80088A08);
    D_80088A08 = (u8*)p;
    if (end >= (u8*)p[0] - 0x2000) {
        end = (u8*)p[0] - 0x2000;
    }
    for (seen = D_800B6F88; *seen != 0; seen++) {
        if (*seen < D_8009A9A0->spawnCount) {
            D_8009A9A0->spawns[*seen]->flags |= 1;
        }
    }
    z = m.t[2];
    a = D_80057250;
    if (D_80057C94 != 0) {
        /* first what the floor mirrors (seen from below it, or from above) */
        if (z >= FLOOR) {
            m.t[1] += 0x4600;
            m.t[2] = z - 0xA00;
            D_80057250 = a - 0xA00;
        } else {
            m.t[2] = z + 0xA00;
            D_80057250 = a + 0xA00;
        }
    }
    draw_world(&m, end);
    if (D_80057C94 != 0) {
        if (z >= FLOOR && a < FLOOR) {
            m.t[1] -= 0x4600;
            m.t[2] = z + 0xA00;
            D_80057250 = a + 0xA00;
            draw_world(&m, end);
        }
        D_80057250 = a;
    }
    unlinkMoversFromWorldBlocks(D_800B6F88);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", addWorldLight);
#else
/* a light in the world, that goes out in that time (or is there for one frame) */
void addWorldLight(SVec* at, u32 color, s32 bright, s32 time) {
    s16 b = bright;
    s16 t = time;
    if (D_800B6F90 < LIGHTS) {
        Light* light = &D_800B6F98[D_800B6F90];
        s16 fades = 0;
        if (t != 0) {
            fades = b * 50 / t;
        }
        if (fades <= 0) {
            fades = b;
        }
        light->x = at->x ^ 0x8000;
        light->y = at->y ^ 0x8000;
        light->z = at->z ^ 0x8000;
        light->fades = fades;
        light->color = (color >> 19 & 0x1F) | (color >> 6 & 0x3E0) | (color << 7 & 0x7C00);
        light->bright = b;
        D_800B6F90++;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/body", fadeWorldLights);
#else
/* they go out */
void fadeWorldLights(void) {
    s32 i;
    for (i = 0; i < D_800B6F90; i++) {
        s32 bright = D_800B6F98[i].bright - D_800B6F98[i].fades;
        if (bright < 11) {
            if (i != D_800B6F90 - 1) {
                D_800B6F98[i] = D_800B6F98[D_800B6F90 - 1]; /* (that one is as bright as before for a frame) */
            }
            D_800B6F90--;
        } else {
            D_800B6F98[i].bright = bright;
        }
    }
}
#endif
