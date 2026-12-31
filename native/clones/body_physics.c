/* Body simulation for both native targets. Based on the supplied body.c,
 * Copyright (c) 2026 esp-cpp, MIT (see ../LICENSE). */
#include "game.h"
#include "task.h"
#include "gameplay.h"

extern List *D_8007A094;
void *calloc(__SIZE_TYPE__, __SIZE_TYPE__);
void free(void *);
void *prependListItem(List *);
void removeListItem(List *, void *);
void *firstListItem(List *);
void *nextListItem(List *);
List *copyListCursor(List *, List *);
void releaseObjectList(List *);
Skeleton *createBodySkeleton(Body *);
void destroySkeleton(Skeleton *);
void stopLightningBoltsByMask(s32);
s32 allocateSkeletonBonesForModel(Skeleton *, Model *);
void rotateByTransposeAndTranslate(SVec *, SVec *, Matrix *);
void clearAnimationTrack(AnimState *, s32);
void fadeInAnimationTrack(AnimState *, s32, s32);
void fadeOutAnimationTrack(AnimState *, s32, s32);
void resumeAnimationTrackAtFullBlend(AnimState *, s32);
s32 startAnimationOnAvailableTrack(AnimState *, AnimSeq *, s32, s32);
Body *getTargetablePlayerBody(void);
s32 ratan2(s32, s32);
s32 computeShortestAngleDelta(s32, s32);
s32 normalizeVectorAndGetLength(s32, s32, s32, SVec *);
s32 getScaledSquaredDistance(s16 *, s16 *);
int movementCandidates(List *, SVec *, int);
ListNode *nextMovementCandidate(List *);
int movementBumpSafe(void (*)(void));
void stopMovementIndex(void);
int drillCrossfire(Body *, Body *, int);

Body *createBody(s32 modeled) {
    Body *body = prependListItem(D_8007A094);
    if (!body) return NULL;
    fillMemoryBytes(body, 0, sizeof *body);
    if (modeled && !(body->skeleton = createBodySkeleton(body))) {
        removeListItem(D_8007A094, body);
        return NULL;
    }
    body->reach = body->radius = body->height = 0;
    body->track = body->track2 = body->lastTrack = -1;
    body->sound = body->halo = -1;
    return body;
}

void destroyBody(Body *body) {
    stopLightningBoltsByMask((s16)body->boltsFrom);
    stopLightningBoltsByMask((s16)body->boltsTo);
    destroySkeleton(body->skeleton);
    body->skeleton = NULL;
    removeListItem(D_8007A094, body);
}

void setBodyScale(Body *body, s32 x, s32 y, s32 z) {
    body->scaleX = x;
    body->scaleY = y;
    body->scaleZ = z;
    s32 largest = ABS(x);
    if (ABS(y) > largest) largest = ABS(y);
    if (ABS(z) > largest) largest = ABS(z);
    body->skeleton->scale = largest;
}

s32 assignBodyKind(Body *body, BodyKind *kind) {
    body->kind = kind;
    if (!allocateSkeletonBonesForModel(body->skeleton, &kind->model)) return 0;
    body->flags &= ~2;
    body->offsetX = kind->x;
    body->offsetY = kind->y;
    body->offsetZ = kind->z;
    setBodyScale(body, kind->scale, kind->scale, kind->scale);
    body->radius = kind->radius;
    body->height = kind->height;
    return 1;
}

static Model *bodyModel(Body *body) {
    return skeletonModel(body->skeleton);
}

s32 findBodyBoneByKind(Body *body, s32 kind) {
    Model *model = bodyModel(body);
    for (int i = 0; i < model->boneCount; ++i)
        if (model->bones[i].kind == kind) return i;
    return 0;
}

s32 disableChildBones(Body *body, u32 parent) {
    Model *model = bodyModel(body);
    if (parent >= (u32)model->boneCount) return 0;
    for (int child = model->bones[parent].child; child >= 0; child = model->bones[child].next)
        body->skeleton->flags |= 1u << child;
    return 1;
}

s32 enableBodyBone(Body *body, u32 bone) {
    if (bone >= (u32)bodyModel(body)->boneCount) return 0;
    body->skeleton->flags &= ~(1u << bone);
    return 1;
}

void setBodyBoneVisibility(Body *body, s32 bone, s32 mode) {
    Skeleton *pose = body->skeleton;
    u32 bit = 1u << bone;
    switch (mode) {
    case 1: pose->flags &= ~bit; pose->hidden &= ~bit; break;
    case 2: pose->hidden |= bit; break;
    default: pose->flags |= bit; break;
    }
}

static SVec *boneOffset(Body *body, u32 bone) {
    if (bone >= (u32)bodyModel(body)->boneCount) return NULL;
    return &body->skeleton->rotationOffsets[bone];
}

s32 getBoneRotationOffsetX(Body *body, u32 bone) {
    SVec *offset = boneOffset(body, bone);
    return offset ? offset->x : 0;
}

s32 getBoneRotationOffsetY(Body *body, u32 bone) {
    SVec *offset = boneOffset(body, bone);
    return offset ? offset->y : 0;
}

s32 setBoneRotationOffsetX(Body *body, u32 bone, s32 angle) {
    SVec *offset = boneOffset(body, bone);
    if (offset) offset->x = angle;
    return offset != NULL;
}

s32 setBoneRotationOffsetY(Body *body, u32 bone, s32 angle) {
    SVec *offset = boneOffset(body, bone);
    if (offset) offset->y = angle;
    return offset != NULL;
}

static ModelPart *drawnPart(Body *body, u32 bone) {
    if (bone >= 32 || !(body->skeleton->drawn & (1u << bone))) return NULL;
    Model *model = bodyModel(body);
    if (!model || (s32)bone >= model->boneCount || !model->bones || !model->parts) return NULL;
    int index = model->bones[bone].part;
    return index >= 0 && index < model->unk0 ? &model->parts[index] : NULL;
}

s32 getBoneBoundingSphere(Body *body, s32 bone, SVec *center) {
    Matrix *pose = body->skeleton ? body->skeleton->bones : NULL;
    ModelPart *part = pose ? drawnPart(body, bone) : NULL;
    if (part) {
        rotateByTransposeAndTranslate(center, &part->center, pose + bone);
        return part->radius;
    }
    center->x = pose ? pose->t[0] : body->x;
    center->y = pose ? pose->t[1] : body->y;
    center->z = (pose ? pose->t[2] : body->z) + body->height / 2;
    return 20;
}

s32 findBodyAnimationByKind(Body *body, s32 action) {
    BodyKind *kind = body->kind;
    for (int i = 0; i < kind->animCount; ++i)
        if (kind->anims[i].what == action) return i;
    return 0;
}

AnimTrack *getBodyAnimationTrack(Body *body, s32 overlay) {
    return &body->skeleton->anim->tracks[overlay ? body->track2 : body->track];
}

enum { StartImmediately = 2, Crossfade = 4 };

static s32 startBodyTrack(Body *body, s32 index, s32 mode, int overlay) {
    AnimState *state = body->skeleton->anim;
    AnimSounds *clip = &body->kind->anims[index];
    s16 *slot = overlay ? &body->track2 : &body->track;
    /* An overlay can finish and its slot can be reused independently. */
    if (*slot != -1 && (!overlay || state->tracks[*slot].anim == body->kind->anims[body->anim2].anim)) {
        if (mode == Crossfade) {
            fadeOutAnimationTrack(state, *slot, clip->blend);
            if (!overlay) body->lastTrack = *slot;
        } else {
            clearAnimationTrack(state, *slot);
        }
    }
    *slot = startAnimationOnAvailableTrack(state, clip->anim, !overlay, overlay ? 3 : 2);
    if (*slot < 0) return 0;
    AnimTrack *track = &state->tracks[*slot];
    track->from = clip->from;
    track->key = clip->key;
    if (overlay) track->flags |= TRACK_ENDS;
    track->marks = clip->marks & ~(MARK_ENDED | MARK_PASSED);
    if (mode == Crossfade) fadeInAnimationTrack(state, *slot, clip->blend);
    else resumeAnimationTrackAtFullBlend(state, *slot);
    if (overlay) body->anim2 = index;
    else body->anim = index;
    return 1;
}

s32 playBodyAnimation(Body *body, s32 index, s32 mode) {
    if (index >= body->kind->animCount) return 0;
    if (body->sound >= 0) stopSoundChannel(body->sound);
    return startBodyTrack(body, index, mode, 0);
}

s32 playBodyOverlayAnimation(Body *body, s32 index, s32 mode) {
    return startBodyTrack(body, index, mode, 1);
}

void stopBodyOverlayAnimation(Body *body, s32 time, s32 fade) {
    if (fade == 1) fadeOutAnimationTrack(body->skeleton->anim, body->track2, time);
    else if (body->track2 != -1) {
        clearAnimationTrack(body->skeleton->anim, body->track2);
        body->track2 = -1;
    }
}

s32 switchBodyAnimationAtHalfPreviousKey(Body *body, s32 index) {
    s32 halfTime = getBodyAnimationTrack(body, 0)->time / 2;
    playBodyAnimation(body, index, StartImmediately);
    getBodyAnimationTrack(body, 0)->last = halfTime & ~4095;
    return 1;
}

Body *findNearestMatchingBody(Body *origin, s32 type, s32 heading, s32 width, s32 limit, s32 mode) {
    enum { Anywhere, InRange, InSquaredRange, TargetingOrigin, Striking };
    if (mode == Anywhere) limit = 0x7fffffff;
    if (mode == InRange || mode == TargetingOrigin) limit *= limit;
    Body *nearest = NULL, *body;
    firstListItem(D_8007A094);
    while ((body = nextListItem(D_8007A094))) {
        if ((u32)mode <= Striking) {
            if (!body->kind || !(body->flags & BODY_THERE)) continue;
            if (mode <= InSquaredRange && body->what != type) continue;
            if (mode == TargetingOrigin && body->target != origin) continue;
            if (mode == Striking && !body->unk3C) continue;
        }
        /* Target selection retains signed word arithmetic for recorded inputs. */
        int dx = body->x - origin->x, dy = body->y - origin->y, dz = body->z - origin->z;
        s32 distance = dx*dx + dy*dy + dz*dz;
        if (ABS(distance) >= limit) continue;
        if (width) {
            int delta = computeShortestAngleDelta(ratan2(-dx, dy), heading);
            if (ABS(delta) > width) continue;
        }
        nearest = body;
        limit = distance;
    }
    return nearest;
}

void setBodyTarget(Body *body, Body *target) {
    body->target = target;
    if (target == getTargetablePlayerBody()) ++combatStats.aimed;
}

/* Only the current process is stacked. The last event stays visible even
 * when there is no listener or a listener starts a nested movement. */
static int dispatchContact(Body *by, Body *who, int what, int byPart, int part, int weapon) {
    Touch *event = &D_800B77C4;
    event->by = by;
    event->who = who;
    event->what = what;
    event->byPart = byPart;
    event->part = part;
    event->weapon = weapon;
    Process *receiver = who->process;
    if (!receiver || !receiver->touched) return 0;
    Process *previous = D_800B7790;
    D_800B7790 = receiver;
    receiver->touched();
    D_800B7790 = previous;
    return 1;
}

void notifyBodyOfContact(Body *who, Body *by, s32 what, s32 byPart, s32 part, s32 weapon) {
    dispatchContact(by, who, what, byPart, part, weapon);
}

void notifyBodiesOfExplosion(Body *source, s32 radius) {
    s32 limit = radius * radius >> 12;
    for (ListNode *node = D_8007A094->first; node; node = node->next) {
        Body *body = (Body *)(node + 1);
        if (body == source || !body->what || body->what == BODY_SHOT) continue;
        /* shocks.h selects the distance arithmetic for this replay. */
        if (getScaledSquaredDistance(&source->x, &body->x) > limit) continue;
        D_800B77C4.force = 0x7fff;
        dispatchContact(source, body, BODY_EXPLOSION, 0, 0, source->weapon);
    }
}

/* A difference of two world coordinates can span 65535 units. */
static inline __attribute__((always_inline)) long long squareWide(int value) {
    return (long long)value * value;
}

static inline __attribute__((always_inline)) int insideCircle(int dx, int dy, int radius) {
    int extent = ABS(radius);
    return ABS(dx) < extent && ABS(dy) < extent &&
           squareWide(dx) + squareWide(dy) < squareWide(extent);
}

static inline __attribute__((always_inline)) int overlapsHeight(Body *body, int bottom, int top) {
    return body->z + body->height >= bottom && body->z <= top;
}

static int walkerInPath(Body *body, Body *exclude, SVec *end, int bottom, int top, int radius) {
    return body != exclude && body->kind && body->what > 0 && body->what < BODY_WALKS_END &&
           overlapsHeight(body, bottom, top) &&
           insideCircle(end->x - body->x, end->y - body->y, radius + body->radius);
}

static long long distanceToPoint(Body *body, SVec *point) {
    return squareWide(body->x - point->x) + squareWide(body->y - point->y) + squareWide(body->z - point->z);
}

s32 doesMoveApproachNearbyBody(s32 height, s32 unused, SVec *from, SVec *to, Body *exclude) {
    Body *body;
    firstListItem(D_8007A094);
    while ((body = nextListItem(D_8007A094))) {
        if (walkerInPath(body, exclude, to, to->z, to->z + height, 128) &&
            distanceToPoint(body, to) < distanceToPoint(body, from)) return 1;
    }
    return 0;
}

static void bump(Body *mover, Body *other, SVec step) {
    int total = mover->weight + other->weight;
    int speed = (SquareRoot0(step.x*step.x + step.y*step.y + step.z*step.z) << 12) / D_800B7780;
    SVec delta = {mover->x - other->x, mover->y - other->y, mover->z - other->z};
    int angle = ratan2(delta.y, delta.x);
    int sine = lookupFixedSine(angle), cosine = lookupFixedCosine(angle);
    /* Divide the weights before multiplying. Each dot product term also
     * rounds separately, including the short negation at -32768. */
    int recoil = ((other->weight << 12) / total) * speed >> 12;
    int push = ((mover->weight << 12) / total) * speed >> 12;
    int side = ((s16)-delta.y * step.x >> 12) + (delta.x * step.y >> 12) + (delta.z * step.z >> 12);
    if (side > 0) recoil = -recoil;
    Touch *event = &D_800B77C4;
    event->x = cosine * recoil >> 12;
    event->y = sine * recoil >> 12;
    event->z = step.z;
    dispatchContact(other, mover, BODY_BUMP, 0, 0, other->weapon);
    event->x = sine * push >> 12;
    event->y = -cosine * push >> 12;
    event->z = step.z;
    dispatchContact(mover, other, BODY_BUMP, 0, 0, mover->weapon);
    mover->bumpedInto = other;
}

s32 resolveBodyMovementCollisions(Body *mover, SVec *to) {
    if (!mover->kind) return 0;
    SVec step = {to->x - mover->x, to->y - mover->y, to->z - mover->z};
    int bottom = to->z, top = bottom + mover->height, radius = mover->radius;
    int collided = 0;
    firstListItem(D_8007A094);
    int indexed = mover->bumps && movementCandidates(D_8007A094, to, radius);
    for (;;) {
        /* Match nextListItem even on the final disabled or exhausted step. */
        List *list = D_8007A094;
        ListNode *node = indexed && mover->bumps ? nextMovementCandidate(list) : list->at;
        list->at = node ? node->next : list->first;
        if (!node || !mover->bumps) break;
        Body *other = (Body *)(node + 1);
        if (!walkerInPath(other, mover, to, bottom, top, radius)) continue;
        Process *first = mover->process, *second = other->process;
        if ((first && !movementBumpSafe(first->touched)) ||
            (second && second != first && !movementBumpSafe(second->touched))) {
            indexed = 0;
            stopMovementIndex();
        }
        bump(mover, other, step);
        collided = 1;
    }
    mover->bumped = mover->bumps;
    return collided;
}

static int sweepBall(Body *ball, Body *target) {
    if (!overlapsHeight(target, ball->z - ball->radius, ball->z + ball->radius)) return -1;
    int dx = ball->x - ball->lastX, dy = ball->y - ball->lastY;
    int tx = target->x - ball->lastX, ty = target->y - ball->lastY;
    int radius = ball->radius + target->radius;
    if (!insideCircle(tx, ty, ABS(dx) + ABS(dy) + radius)) return 0;
    SVec direction;
    int length = normalizeVectorAndGetLength(dx, dy, 0, &direction);
    int projection = (direction.x * tx >> 12) + (direction.y * ty >> 12);
    if (projection < 0) return 0;
    if (projection <= length) {
        dx = direction.x * projection >> 12;
        dy = direction.y * projection >> 12;
    }
    if (!insideCircle(dx - tx, dy - ty, radius)) return 0;
    if (ball->what != BODY_FORCE) {
        ball->x = target->x;
        ball->y = target->y;
        ball->z = target->z;
    }
    return 1;
}

static inline __attribute__((always_inline)) int overlapXY(Body *a, Body *b) {
    return insideCircle(a->x - b->x, a->y - b->y, a->radius + b->radius);
}

s32 checkBodyPairContact(Body *a, Body *b) {
    if ((a->kind == BODY_BALL) != (b->kind == BODY_BALL))
        return a->kind == BODY_BALL ? sweepBall(a, b) : sweepBall(b, a);
    if (!overlapsHeight(b, a->z, a->z + a->height)) return -1;
    return overlapXY(a, b);
}

static inline __attribute__((always_inline)) int striking(Body *body) {
    return body->part && body->partWhat;
}

static inline __attribute__((always_inline)) int projectile(Body *body) {
    return body->what >= BODY_SHOT && body->what < BODY_SHOTS_END;
}

static inline __attribute__((always_inline)) int canInteract(Body *a, Body *b) {
    if (!b->what || a->what == b->what) return 0;
    if (a->what == BODY_FORCE && b->what == BODY_SHOT) return 1;
    int allowed = a->side != b->what && b->side != a->what;
    if (a->what == BODY_SHOT && a->side == 2 && b->what < BODY_WALKS_END)
        allowed = drillCrossfire(a, b, allowed);
    else if (b->what == BODY_SHOT && b->side == 2 && a->what < BODY_WALKS_END)
        allowed = drillCrossfire(b, a, allowed);
    return allowed && !(projectile(a) && projectile(b));
}

/* In each group bit i represents the ith remaining list node, preserving
 * traversal order across cells. Category zero never excludes any nodes. */
typedef struct {
    ListNode *nodes[32];
    u32 columns[64], rows[64], unconditional, balls, category[4];
} ContactGroup;

typedef struct {
    ContactGroup *groups;
    u32 size, skipped;
    int delay, retry;
} ContactGrid;

typedef struct {
    ContactGroup *group, *end;
    u32 candidates, column, row, exclude, ballMask;
} ContactQuery;

static int category(Body *body) {
    if (body->what == 1 || body->what == 2) return body->what;
    return projectile(body) ? 3 : 0;
}

/* One half-cell (512 units) covers a sweep of at most 384 and an
 * ordinary radius of at most 128. Two balls use their current positions
 * and must always be considered together. */
static int gridPosition(Body *body, int *x, int *y) {
    if (striking(body)) return 0;
    int ball = body->kind == BODY_BALL;
    *x = ball ? body->lastX : body->x;
    *y = ball ? body->lastY : body->y;
    return ABS(body->x - *x) + ABS(body->y - *y) + ABS(body->radius) <= (ball ? 384 : 128);
}

static void markAxis(u32 cells[64], int value, u32 bit) {
    int upper = (value + 32768 + 512) >> 10;
    cells[upper & 63] |= bit;
    cells[(upper - 1) & 63] |= bit;
}

static u32 groupCount(u32 nodes) {
    return (nodes + 31) >> 5;
}

static u32 populateGrid(ContactGroup *groups, List *rest) {
    u32 index = 0;
    for (ListNode *node = rest->at; node; node = node->next, ++index) {
        if (index == (u32)rest->count) return 0;
        ContactGroup *group = &groups[index / 32];
        u32 slot = index % 32, bit = 1u << slot;
        group->nodes[slot] = node;
        Body *body = (Body *)(node + 1);
        if (!body->what) continue;
        int type = category(body);
        if (type) group->category[type] |= bit;
        if (body->kind == BODY_BALL) group->balls |= bit;
        int x, y;
        if (gridPosition(body, &x, &y)) {
            markAxis(group->columns, x, bit);
            markAxis(group->rows, y, bit);
        } else {
            group->unconditional |= bit;
        }
    }
    return groupCount(index);
}

static void refreshGrid(ContactGrid *grid, List *rest) {
    if (grid->delay > 0) --grid->delay;
    if (grid->size || grid->delay || rest->count < 96 || !rest->at) return;
    free(grid->groups);
    grid->groups = calloc(groupCount(rest->count), sizeof(ContactGroup));
    if (!grid->groups) {
        grid->delay = -1;
        return;
    }
    grid->size = populateGrid(grid->groups, rest);
    /* Back off when callbacks invalidate the grid within two rows. */
    if (grid->skipped >= 2 || !grid->retry) grid->retry = 1;
    else if (grid->retry < 128) grid->retry *= 2;
    grid->delay = grid->retry;
    grid->skipped = 0;
}

static inline __attribute__((always_inline)) u32 matchingSlots(ContactQuery *query) {
    ContactGroup *group = query->group;
    u32 nearby = group->columns[query->column] & group->rows[query->row];
    u32 extra = group->unconditional | (group->balls & query->ballMask);
    return (nearby | extra) & ~group->category[query->exclude];
}

static int beginQuery(ContactGrid *grid, ContactQuery *query, Body *body) {
    int x, y;
    if (!grid->size || !gridPosition(body, &x, &y)) return 0;
    query->group = grid->groups + grid->skipped / 32;
    query->end = grid->groups + grid->size;
    query->column = (x + 32768) >> 10;
    query->row = (y + 32768) >> 10;
    query->exclude = body->what == BODY_FORCE ? 0 : category(body);
    query->ballMask = body->kind == BODY_BALL ? ~0u : 0;
    query->candidates = matchingSlots(query) & (~0u << (grid->skipped % 32));
    return 1;
}

static inline __attribute__((always_inline)) ListNode *nextNearby(ContactQuery *query) {
    while (!query->candidates) {
        if (++query->group == query->end) return NULL;
        query->candidates = matchingSlots(query);
    }
    int slot = __builtin_ctz(query->candidates);
    query->candidates &= query->candidates - 1;
    return query->group->nodes[slot];
}

static inline __attribute__((always_inline)) ListNode *nextPotential(Body *body, ListNode *node) {
    for (; node; node = node->next) {
        Body *other = (Body *)(node + 1);
        if (overlapXY(body, other) || striking(other) || other->kind == BODY_BALL) break;
    }
    return node;
}

typedef struct {
    SVec center;
    int radius;
} Strike;

static void sampleStrike(Body *body, Strike *strike) {
    int radius = getBoneBoundingSphere(body, body->part, &strike->center);
    strike->radius = body->reach > 0 ? body->reach : radius;
}

static int modelReach(Body *body) {
    int radius = body->skeleton ? bodyModel(body)->radius : body->radius;
    return body->scaleZ == 4096 ? radius : radius * body->scaleZ >> 12;
}

static int strikesMeet(Strike *a, Strike *b) {
    return squareWide(a->center.x - b->center.x) + squareWide(a->center.y - b->center.y) +
           squareWide(a->center.z - b->center.z) < squareWide(a->radius + b->radius);
}

static int strikeWithin(Strike *strike, Body *body) {
    return insideCircle(strike->center.x - body->x, strike->center.y - body->y,
                        strike->radius + body->radius);
}

/* Read the second event's fields after the first listener returns. */
static int exchangeContacts(Body *first, Body *second, int firstPart, int secondPart) {
    if (firstPart != secondPart) D_800B77C4.unk18 = 0;
    int changed = dispatchContact(second, first, secondPart ? second->partWhat : second->what,
                                  secondPart, firstPart, second->weapon);
    if (firstPart != secondPart) D_800B77C4.unk18 = 0;
    changed |= dispatchContact(first, second, firstPart ? first->partWhat : first->what,
                               firstPart, secondPart, first->weapon);
    return changed;
}

static inline __attribute__((always_inline)) int processPair(
    Body *a, Body *b, Strike *primary, Strike *secondary, int indexed
) {
    if (!canInteract(a, b)) return 0;
    int contact = 1;
    if (primary->radius <= 0 && !striking(b) && a->kind != BODY_BALL && b->kind != BODY_BALL) {
        /* The sequential walk already checked horizontal overlap. */
        if ((indexed && !overlapXY(a, b)) || !overlapsHeight(b, a->z, a->z + a->height)) return 0;
    } else {
        contact = checkBodyPairContact(a, b);
        if (contact < 0) return 0;
    }
    int changed = 0;
    if (contact) {
        changed = a->kind == BODY_BALL || b->kind == BODY_BALL;
        changed |= a->what == BODY_SHOT ? exchangeContacts(b, a, 0, 0) : exchangeContacts(a, b, 0, 0);
    }

    if (striking(b)) sampleStrike(b, secondary);
    if (primary->radius > 0) {
        if (squareWide(modelReach(a) + modelReach(b)) <
            squareWide(a->x - b->x) + squareWide(a->y - b->y)) return changed;
        if (striking(b)) {
            /* The second query is observable in the bone lookup trace. */
            sampleStrike(b, secondary);
            if (secondary->radius > 0 && strikesMeet(primary, secondary))
                changed |= exchangeContacts(a, b, 1, 1);
        }
        if (strikeWithin(primary, b)) changed |= exchangeContacts(a, b, 1, 0);
    }
    if (striking(b) && strikeWithin(secondary, a)) changed |= exchangeContacts(a, b, 0, 1);
    return changed;
}

s32 processBodyContacts(void) {
    ContactGrid grid = {0};
    Strike secondary = {0};
    Body *body;
    D_800B77C4.unk18 = 0;
    firstListItem(D_8007A094);
    while ((body = nextListItem(D_8007A094))) {
        if (grid.size) ++grid.skipped;
        if (!body->what) continue;
        Strike primary = {0};
        if (striking(body)) sampleStrike(body, &primary);
        List cursor;
        List *rest = copyListCursor(D_8007A094, &cursor);
        refreshGrid(&grid, rest);
        ContactQuery query;
        int indexed = rest->at && beginQuery(&grid, &query, body);
        ListNode *next = rest->at;
        for (;;) {
            ListNode *node = indexed ? nextNearby(&query) : next;
            if (!indexed && primary.radius <= 0 && body->kind != BODY_BALL)
                node = nextPotential(body, node);
            if (!node) break;
            /* Save the actual successor before either listener can relink
             * the list. Resume here after a callback or ball displacement. */
            next = node->next;
            Body *other = (Body *)(node + 1);
            if (processPair(body, other, &primary, &secondary, indexed)) {
                grid.size = 0;
                indexed = 0;
            }
        }
        releaseObjectList(rest);
    }
    free(grid.groups);
    return 0;
}
