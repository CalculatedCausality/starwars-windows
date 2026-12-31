#pragma once

// Projectile motion and contacts adapted from main.c (Copyright 2026
// esp-cpp, MIT; see ../LICENSE). One update is 1/30 s, in 1/4096 s units.
void setBodyTarget(Body *body, Body *target);
s32 resolveShotImpact(Shot *shot, s32 what, Body *by);
void spawnShotLight(s32 color, SVec *at);

// A bounce uses the intended destination to reflect the incident ray.
// The next sweep starts at the actual point of contact instead.
static SVec shotDestination, shotSurfaceNormal;
static s32 shotHitPlayer;

static void copyShotPosition(SVec *to, const SVec *from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

Shot *allocateShot(s32 kind) {
    // The common prefix ends before the per-weapon payload. These sizes
    // also apply to the fallback bolt and the short-lived muzzle flash.
    s32 size = __builtin_offsetof(Shot, own);
    switch (kind) {
    case SHOT_SPIN:
        size = sizeof(Shot);
        break;
    case SHOT_MISSILE: case SHOT_MISSILE_2: case SHOT_TANK:
        size += sizeof(SVec);
        break;
    case SHOT_FORCE: case SHOT_EVIL_FORCE: case SHOT_BALL:
        size += sizeof(s32);
        break;
    }
    Shot *shot = allocateZeroedGameMemory(size);
    if (shot) {
        shot->next = activeShots;
        activeShots = shot;
    }
    return shot;
}

void destroyShot(Shot *shot) {
    // The end action can fire another shot, including at the head.
    ShotAction end = shotKinds[shot->kind].act;
    if (end) end(shot, ACT_END);
    Shot **link = &activeShots;
    while (*link && *link != shot) link = &(*link)->next;
    if (!*link) return;
    *link = shot->next;
    if (shot->body) removeListItem(D_8007A094, shot->body);
    freeGameMemory(shot);
}

static void setShotVelocity(Shot *shot, const SVec *direction, s32 speed) {
    shot->speed.x = (direction->x * speed) >> 12;
    shot->speed.y = (direction->y * speed) >> 12;
    shot->speed.z = (direction->z * speed) >> 12;
}

static s32 bounceShotOffSurface(SVec *normal, Shot *shot, SVec *destination) {
    SVec ray;
    s32 speed = normalizeVectorAndGetLength(shot->speed.x, shot->speed.y, shot->speed.z, &ray);
    // The displacement narrows to signed shorts before normalization.
    ray.x = destination->x - shot->at.x;
    ray.y = destination->y - shot->at.y;
    ray.z = destination->z - shot->at.z;
    normalizeVectorAndGetLength(ray.x, ray.y, ray.z, &ray);
    s32 twiceDot = (ray.x * normal->x + ray.y * normal->y + ray.z * normal->z) >> 11;
    ray.x -= (normal->x * twiceDot) >> 12;
    ray.y -= (normal->y * twiceDot) >> 12;
    ray.z -= (normal->z * twiceDot) >> 12;
    buildDirectionMatrixRows(&ray, &shot->matrix);
    setShotVelocity(shot, &ray, speed);
    copyShotPosition(&shot->at, destination);
    copyShotPosition(&shot->from, destination);
    ++shot->bounces;
    shot->time = shotTick;
    ShotAction bounce = shotKinds[shot->kind].act;
    return bounce ? bounce(shot, ACT_BOUNCE) : 0;
}

static SVec shotAcceleration(const Shot *shot) {
    if (shot->flags & SHOT_FALLS) return (SVec){0, 0, -1088, 0};
    if (shot->kind != SHOT_MISSILE && shot->kind != SHOT_MISSILE_2)
        return (SVec){0};
    s32 factor = (shot->flags & SHOT_ACTS) ? -2 : 2;
    return (SVec){shot->speed.x * factor, shot->speed.y * factor, shot->speed.z * factor, 0};
}

// Keep the signed 32-bit products and the two separate shifts. Combining
// them changes rounding, especially on the downward part of a throw.
static s32 flightAxis(s16 from, s16 speed, s16 acceleration, s32 time, s32 squaredTime) {
    s32 curve = (s32)((u32)acceleration * (u32)squaredTime);
    return from + ((speed * time) >> 12) + (curve >> 13);
}

static int predictShotPosition(const Shot *shot, SVec acceleration) {
    if (!shot->speed.x && !shot->speed.y && !shot->speed.z) {
        copyShotPosition(&shotDestination, &shot->at);
        return 1;
    }
    s32 t = shot->time;
    s32 tt = (s32)((u32)t * (u32)t) >> 12;
    s32 x = flightAxis(shot->from.x, shot->speed.x, acceleration.x, t, tt);
    s32 y = flightAxis(shot->from.y, shot->speed.y, acceleration.y, t, tt);
    s32 z = flightAxis(shot->from.z, shot->speed.z, acceleration.z, t, tt);
    if (x != (s16)x || y != (s16)y || z != (s16)z) return 0;
    shotDestination.x = x;
    shotDestination.y = y;
    shotDestination.z = z;
    return 1;
}

static int advanceShot(Shot *shot) {
    if (shot->flags & SHOT_GONE) return 0;
    s32 elapsed = shotTick;
    if ((shot->flags & (SHOT_STAYS | SHOT_4)) == (SHOT_STAYS | SHOT_4)) {
        elapsed >>= 2;
        shot->own.size = shot->own.size >= 9 ? shot->own.size - 256 : 8;
    }
    shot->time += elapsed;
    shot->age += elapsed;
    if (!(shot->flags & SHOT_HELD) && shot->age >= shot->lives) return 0;

    // A bounce may restart flight within this tick. Acceleration is sampled
    // only once, even when the callback changes the shot's velocity.
    SVec acceleration = shotAcceleration(shot);
    for (;;) {
        if (!predictShotPosition(shot, acceleration)) return 0;
        if (shot->flags & SHOT_NO_WALLS) break;
        if (shotDestination.x == shot->at.x && shotDestination.y == shot->at.y &&
            shotDestination.z == shot->at.z) break;
        if (!findSphereSweepHitFace(&shot->at, &shotDestination, 0, 0, 0, 3, 1)) break;
        shot->flags |= SHOT_4;
        copyShotPosition(&shotSurfaceNormal, &nativeNormal);
        SVec contact = nativeContact; // Effects can run another sweep.
        s32 result = resolveShotImpact(shot, 2, NULL);
        if (result == 1) {
            if (!(shot->flags & SHOT_STAYS)) return 0;
            continue;
        }
        copyShotPosition(&shotDestination, &contact);
        copyShotPosition(&shot->at, &contact);
        if (result != 0) break;
    }
    copyShotPosition(&shot->at, &shotDestination);
    Body *body = shot->body;
    body->lastX = body->x;
    body->lastY = body->y;
    body->lastZ = body->z;
    body->x = shot->at.x;
    body->y = shot->at.y;
    body->z = shot->at.z;
    if (shot->flags & SHOT_GLOWS) spawnShotLight(4, &shot->at);
    else if (shot->flags & SHOT_GLOWS_2) spawnShotLight(7, &shot->at);
    if (shot->flags & SHOT_ACTS) {
        const ShotKind *kind = &shotKinds[shot->kind];
        if (shot->time >= kind->actsAfter && kind->act) kind->act(shot, ACT_TIME);
    }
    return 1;
}

static void deflectShot(Shot *shot, Body *blade) {
    if (shot->flags & SHOT_STAYS) return;
    if (shot->kind == SHOT_MISSILE || shot->kind == SHOT_MISSILE_2) {
        shot->flags |= SHOT_GONE;
        return;
    }
    if (shot->kind == SHOT_TANK) return;
    shot->speed.x = -shot->speed.x;
    shot->speed.y = -shot->speed.y;
    shot->speed.z = -shot->speed.z;
    // Timed returns replace the aim only after both scatter draws. Replays
    // depend on the following random number even for a perfect block.
    shot->speed.x += ((rand() & 255) - 127) * 2;
    shot->speed.y += ((rand() & 255) - 127) * 2;
    saberReturn(shot, blade);
    SVec direction;
    normalizeVectorAndGetLength(shot->speed.x, shot->speed.y, shot->speed.z, &direction);
    buildDirectionMatrixRows(&direction, &shot->matrix);
    setShotVelocity(shot, &direction, shotKinds[shot->kind].speed);
    shot->body->side = shot->body->side == BODY_PLAYER ? 2 : BODY_PLAYER;
    setBodyTarget(shot->body, NULL);
    copyShotPosition(&shot->from, &shot->at);
    shot->time = 0;
    spawnImpactEffectAtCoords(0, shot->at.x, shot->at.y, shot->at.z, 1);
    spawnFlyer(5, &shot->at, 0x1F1F1F, 0x9F9F9F, 16, 4, 0, 0x800, NULL, NULL, NULL);
}

static void handleShotTouch(void) {
    const Touch *touch = &D_800B77C4;
    if (!touch->who) return;
    Body *by = touch->by;
    shotHitPlayer = by == getTargetablePlayerBody();
    Shot *shot = SHOT_OF(touch->who);
    if (!shot) return;
    if (touch->byPart && touch->what == TOUCH_DEFENCE) {
        deflectShot(shot, by);
        return;
    }
    if (touch->what == BODY_FORCE) {
        if (shot->kind != SHOT_THERMAL || (shot->flags & SHOT_PUSHED)) return;
        SVec v = shot->speed;
        u32 squared = (u32)(v.x * v.x) + (u32)(v.y * v.y) + (u32)(v.z * v.z);
        setShotVelocity(shot, &by->push, SquareRoot0((s32)squared));
        copyShotPosition(&shot->from, &shot->at);
        shot->time = 0;
        shot->flags |= SHOT_PUSHED;
        return;
    }
    if (touch->what == BODY_EXPLOSION) {
        if (shot->flags & SHOT_HIT_35) return;
        shot->flags |= SHOT_HIT_35;
    }
    if (!(shot->flags & SHOT_STAYS) && resolveShotImpact(shot, 1, by))
        shot->flags |= SHOT_GONE;
}

static void updateShotFlight(void) {
    if (!bolts.started) {
        bolts.touched = handleShotTouch;
        bolts.started = 1;
    }
    for (Shot *shot = activeShots, *next; shot; shot = next) {
        next = shot->next;
        if (!advanceShot(shot)) destroyShot(shot);
    }
}

static void dispatchShotFrameEvents(void) {
    for (Shot *shot = activeShots; shot; shot = shot->next) {
        ShotAction frame = shotKinds[shot->kind].act;
        if (frame) frame(shot, ACT_FRAME);
        shot->flags &= ~SHOT_HELD;
    }
}
