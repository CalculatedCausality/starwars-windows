#pragma once

// Pushable crates adapted from src/level.c (Copyright 2026 esp-cpp, MIT;
// see ../LICENSE). Included by crates.h on both hosts.
s32 doesMoveApproachNearbyBody(s32, s32, SVec *, SVec *, Body *);
void findGroundFaceAtPoint(SVec *, FaceHit *);
s32 findSphereSweepHitFace(SVec *, SVec *, s32, s32, s32, s32, s32);
s32 getLastHitCrateIndex(void);
s32 slideAlongWall(SVec *, SVec *, s32, s32);

enum {
    CRATE_ON_PLATFORM = 1, CRATE_ON_CRATE = 2, CRATE_FALLS = 4,
    CRATE_CARRIES = 8, CRATE_BREAKS = 16
};

// D_8007AC48 is the search limit. Vacant slots below it can be reused.
static NativeCrate *cratePool;
static u32 crateCapacity;

void nativeCrateStorage(void *slots, u32 count) {
    cratePool = slots;
    crateCapacity = count;
}

s32 initializeCratePool(void) {
    if (crateCapacity) fillMemoryBytes(cratePool, 0, crateCapacity * sizeof *cratePool);
    D_8007AC48 = 0;
    return TASK_DONE;
}

static int crateInUse(s32 index) {
    return (u32)index < (u32)D_8007AC48 && cratePool[index].used;
}

s32 crateVisible(s32 index) {
    return crateInUse(index) && !cratePool[index].hidden;
}

static SVec crateDelta(SVec a, SVec b) {
    return (SVec){a.x - b.x, a.y - b.y, a.z - b.z, 0};
}

void registerActorCrate(Actor *actor) {
    s32 index = 0;
    while (crateInUse(index)) ++index;
    if ((u32)index >= crateCapacity) return;
    if (index == D_8007AC48) ++D_8007AC48;

    NativeCrate *c = &cratePool[index];
    fillMemoryBytes(c, 0, sizeof *c);
    c->used = 1;
    c->number = c->slot = index;
    c->actor = actor;
    c->kind = !!(actor->flags & 0x8000);
    c->radius = 128;
    c->faceCount = 5;
    c->shape = D_8007ABE4;
    c->at = (SVec){actor->at.x, actor->at.y, actor->at.z, 0};
    for (int i = 0; i < c->faceCount; ++i) {
        CrateLocalFace *face = &c->faces[i];
        face->face = c->shape[i].face;
        face->crate = index;
        for (int k = 0; k < 4; ++k) {
            SVec p = D_8007ABA4[c->shape[i].corners[k]];
            face->corners[k] = (SVec){p.x, p.y, p.z, 0};
        }
    }
}

void unregisterActorCrate(Actor *actor) {
    for (int i = 0; i < D_8007AC48; ++i) {
        NativeCrate *c = &cratePool[i];
        if (!c->used || c->actor != actor) continue;
        c->used = 0;
        c->actor = NULL;
        if (i == D_8007AC48 - 1) --D_8007AC48;
        return;
    }
}

void collectNearbyCrateFaces(NativeCrateFace *out, SVec *at) {
    if (!D_8007AC48) return;
    for (int i = 0; i < D_8007AC48; ++i) {
        if (!crateVisible(i)) continue;
        NativeCrate *c = &cratePool[i];
        // Range checks use full differences, before narrowing to level coordinates.
        if (at && (ABS(at->x - c->at.x) > 320 || ABS(at->y - c->at.y) > 320 ||
                   ABS(at->z - c->at.z) > 1280)) continue;
        for (int j = 0; j < c->faceCount; ++j, ++out) {
            CrateLocalFace *face = &c->faces[j];
            out->face = face->face;
            out->thing = c->actor->number;
            out->crate = i;
            for (int k = 0; k < 4; ++k) {
                SVec p = face->corners[k];
                out->corners[k].x = p.x + c->at.x;
                out->corners[k].y = p.y + c->at.y;
                out->corners[k].z = p.z + c->at.z;
            }
        }
    }
    out->face = 0;
}

static void syncCratePosition(NativeCrate *c) {
    Actor *actor = c->actor;
    Body *body = actor->body;
    actor->at.x = actor->spawn->x = c->at.x;
    actor->at.y = actor->spawn->y = c->at.y;
    actor->at.z = actor->spawn->z = c->at.z;
    body->lastX = body->x;
    body->lastY = body->y;
    body->lastZ = body->z;
    body->x = c->at.x;
    body->y = c->at.y;
    body->z = c->at.z;
}

static void setCrateSupport(NativeCrate *c, s32 index) {
    if ((c->flags & CRATE_ON_CRATE) && !(c->flags & CRATE_ON_PLATFORM))
        cratePool[c->support].flags &= ~CRATE_CARRIES;
    c->flags &= ~(CRATE_ON_CRATE | CRATE_ON_PLATFORM);
    if (index == c->number || !crateInUse(index)) return;
    NativeCrate *base = &cratePool[index];
    c->support = index;
    c->flags |= CRATE_ON_CRATE;
    c->target = crateDelta(c->at, base->at);
    base->flags |= CRATE_CARRIES;
    base->carries = c->number;
}

// Host collision queries return full material pointers, including on Wasm.
static int crateFaceHas(u32 face, u32 flags) {
    return face && (((Face *)face)->flags & flags);
}

static int crateHasFloor(FaceHit *hit) {
    if (hit->distance > 0) hit->distance = hit->below;
    return hit->distance <= 0;
}

static s32 crateLandingObstacle(SVec *at, s32 radius) {
    SVec end = *at;
    return findSphereSweepHitFace(at, &end, radius, radius, 1, 2, 1);
}

// A successful ledge probe can either start a fall or find level ground.
static int probeCrateLedge(NativeCrate *c, SVec to, SVec move) {
    SVec direction;
    normalizeVectorAndGetLength(move.x, move.y, 0, &direction);
    s32 reach = (c->radius * 6144) >> 12;
    SVec at = {to.x + ((direction.x * reach) >> 12),
               to.y + ((direction.y * reach) >> 12), to.z, 0};
    c->landing[0] = c->landing[1] = c->landing[2] = -1;
    FaceHit hit;
    findGroundFaceAtPoint(&at, &hit);
    if (!crateHasFloor(&hit) || hit.thing) return 0;
    at.z = to.z + hit.distance;
    s32 wall = crateLandingObstacle(&at, c->radius);
    if (wall && !(c->kind & 3)) {
        // Retry from the struck crate's centre, or closer to the lip for a wall.
        SVec origin = to;
        reach = c->radius;
        if (crateFaceHas(wall, FACE_CRATE)) {
            s32 index = getLastHitCrateIndex();
            if (!crateInUse(index)) return 0;
            origin = cratePool[index].at;
            reach = 51;
        }
        at.x = origin.x + ((direction.x * reach) >> 12);
        at.y = origin.y + ((direction.y * reach) >> 12);
        at.z = to.z;
        findGroundFaceAtPoint(&at, &hit);
        if (!crateHasFloor(&hit)) return 0;
        at.z = to.z + hit.distance;
        wall = crateLandingObstacle(&at, c->radius);
    }
    if (ABS(hit.distance) < 26) return 1;
    if (wall && !(c->kind & 3)) return 0;

    setCrateSupport(c, -1);
    c->flags |= CRATE_FALLS;
    if (wall || (c->kind & 1)) c->flags |= CRATE_BREAKS;
    c->target = (SVec){at.x, at.y, hit.distance, 0};
    c->floor = to.z + hit.distance;
    if (crateFaceHas(hit.face, FACE_CRATE)) c->landing[0] = hit.crate;
    SVec offset = crateDelta(at, to);
    normalizeVectorAndGetLength(offset.x, offset.y, 0, &direction);
    c->actor->lean.x = (direction.y * 341) >> 12;
    c->actor->lean.y = 0;
    c->actor->lean.z = (direction.x * 341) >> 12;
    return 1;
}

static int traceCratePush(NativeCrate *c, SVec from, SVec *to, SVec *move) {
    s32 radius = c->radius;
    if (findSphereSweepHitFace(&from, to, radius, radius - 6, 3, 2, 0) &&
        slideAlongWall(&from, to, 0, 0)) {
        if (findSphereSweepHitFace(&from, to, radius, radius, 3, 2, 0)) return 0;
        move->x = to->x - from.x;
        move->y = to->y - from.y;
        move->z = to->z - from.z;
    }
    FaceHit *ground = &c->actor->under;
    SVec at = *to;
    findGroundFaceAtPoint(&at, ground);
    if (!ground->size) return 1;
    if (ground->size >= 25)
        return ground->below < 0 && probeCrateLedge(c, *to, *move);
    if (ground->distance > 0) return 0;
    to->z += ground->distance;
    return 1;
}

s32 tryPushCrate(Body *who, s32 index, s32 unused, SVec *move) {
    (void)unused;
    if (!crateInUse(index) || (!move->x && !move->y && !move->z)) return 0;
    NativeCrate *c = &cratePool[index];
    if (c->flags & CRATE_FALLS) return 0;
    SVec from = c->at;
    SVec to = {from.x + move->x, from.y + move->y, from.z + move->z, 0};
    if (doesMoveApproachNearbyBody(c->radius, c->radius, &from, &to, who)) return 0;

    c->hidden = 1;
    int accepted = traceCratePush(c, from, &to, move);
    c->hidden = 0;
    if (!accepted) return 0;
    c->at = to;
    if (!(c->flags & CRATE_FALLS)) {
        FaceHit *ground = &c->actor->under;
        int stacked = ground->distance != FAR_AWAY && crateFaceHas(ground->face, FACE_CRATE);
        setCrateSupport(c, stacked ? ground->crate : -1);
    }
    syncCratePosition(c);
    return !(c->flags & CRATE_FALLS);
}

static void followCrateMover(NativeCrate *c) {
    Actor *actor = c->actor;
    if (!crateFaceHas(actor->under.face, FACE_MOVES) && !D_800B6AE8) {
        c->mover = 0;
        return;
    }
    findGroundFaceAtPoint(&c->at, &actor->under);
    s32 mover = actor->under.thing;
    if (mover) {
        SVec move = crateDelta(actor->under.corner, c->corner);
        c->corner = actor->under.corner;
        c->corner.pad = 0;
        if (mover == c->mover && (move.x || move.y || move.z))
            tryPushCrate(actor->body, c->number, 0, &move);
    }
    c->mover = mover;
}

s32 updateCratePhysics(void) {
    for (int i = 0; i < D_8007AC48; ++i) {
        NativeCrate *c = &cratePool[i];
        if (!c->used) continue;
        followCrateMover(c);
        c->last = c->at;
        if (!(c->flags & CRATE_FALLS)) continue;
        c->at.x = c->target.x;
        c->at.y = c->target.y;
        c->at.z -= 38;
        if (c->at.z <= c->floor) {
            c->flags &= ~CRATE_FALLS;
            c->at.z = c->floor;
            setCrateSupport(c, c->landing[0]);
            c->actor->lean.x = c->actor->lean.y = c->actor->lean.z = 0;
            if (c->flags & CRATE_BREAKS) {
                resumeBrokenCrateScript(c->actor);
                c->used = 0;
                if (i == D_8007AC48 - 1)
                    while (D_8007AC48 && !cratePool[D_8007AC48 - 1].used) --D_8007AC48;
            }
        }
        syncCratePosition(c);
    }
    return TASK_DONE;
}
