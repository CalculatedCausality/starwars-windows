#pragma once

// Shot launch and impacts adapted from src/object1.c
// (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
Body *createBody(s32 skeleton);
void destroyBody(Body *body);
void notifyBodiesOfExplosion(Body *source, s32 radius);
s32 getPlayerForcePushStrength(void);
void addWorldLight(SVec *at, u32 color, s32 brightness, s32 fade);
void startBodyShock(Body *body, u32 color, s32 life, s32 every, s32 weapon);

void spawnShotLight(s32 color, SVec *at) {
    switch (color) {
    case 0: addWorldLight(at, 0x322A3F, 4096, 500); break;
    case 1:
    case 3: addWorldLight(at, 0x3F1000, 4096, 1500); break;
    case 2: addWorldLight(at, 0x103F06, 4096, 1000); break;
    case 4: addWorldLight(at, 0x32190C, 4096, 0); break;
    case 5: addWorldLight(at, 0x33333F, 4096, 1000); break;
    case 6: addWorldLight(at, 0x100820, 4096, 0); break;
    case 7: addWorldLight(at, 0x2040C0, 4096, 0); break;
    }
}

static void playLaunchSound(s32 sound, SVec *at, s32 range) {
    setCustomSoundParameter(3, range);
    playCustomSoundEffect(0, sound, NULL, &at->x, 0x822);
}

// Instant blasts borrow a body for contact notifications, even when a
// separate ring or sphere supplies the visual effect.
static void fireShotExplosion(s32 kind, SVec *at, s32 radius) {
    Body *source = createBody(0);
    if (source) {
        source->lastX = source->x;
        source->lastY = source->y;
        source->lastZ = source->z;
        source->x = at->x;
        source->y = at->y;
        source->z = at->z;
        source->weapon = 53;
        notifyBodiesOfExplosion(source, radius);
        destroyBody(source);
        spawnShotLight(3, at);
    }
    s32 sound = shotKinds[kind].sound;
    switch (kind) {
    case SHOT_EXPLOSION_SMALL:  spawnOrQueueExplosion(at, 128, 2800, 0, rand() & 1); break;
    case SHOT_EXPLOSION_MIDDLE: spawnOrQueueExplosion(at, 192, 3200, 0, rand() & 1); break;
    case SHOT_EXPLOSION_LARGE:  spawnOrQueueExplosion(at, 244, 4200, 0, rand() & 1); break;
    default: return;
    }
    if (sound >= 0) playLaunchSound(sound, at, 0xC00);
}

static Shot *launchShot(s32 kind, SVec *at, s32 up, s32 around, s32 side, s32 muzzle) {
    if (!at) return NULL;
    switch (kind) {
    case 0: case 1: case SHOT_DEST: case 5:
    case SHOT_SMALL: case SHOT_MISSILE: case SHOT_TANK: case SHOT_THERMAL:
    case SHOT_FORCE: case SHOT_BALL: case 13: case 14:
    case SHOT_THIN_LIGHTNING: case SHOT_STAKE: case SHOT_EVIL_FORCE: case SHOT_SPIN:
    case 22: case SHOT_MISSILE_2: case 24: case 25: case SHOT_SMALL_2:
    case SHOT_RING: case SHOT_SPHERE: case 32: case SHOT_FLARE:
    case SHOT_EXPLOSION: case SHOT_EXPLOSION_SMALL:
    case SHOT_EXPLOSION_MIDDLE: case SHOT_EXPLOSION_LARGE:
        break;
    default:
        kind = 0;
    }
    if (shotKinds[kind].flags & SHOT_UP) up += 96;
    if (kind == SHOT_MISSILE && side == BODY_PLAYER) kind = SHOT_MISSILE_2;
    if (kind == SHOT_EXPLOSION || kind >= SHOT_EXPLOSION_SMALL) {
        fireShotExplosion(kind, at, up);
        return NULL;
    }

    const ShotKind *type = &shotKinds[kind];
    Shot *shot = allocateShot(kind);
    if (!shot) return NULL;
    Body *body = shot->body = createBody(0);
    if (!body) {
        activeShots = shot->next;
        freeGameMemory(shot);
        return NULL;
    }
    fillMemoryBytes(body, 0, sizeof *body);
    body->what = type->what;
    body->weapon = type->how;
    body->radius = body->height = type->radius;
    body->side = side;
    body->unk80 = -1; // Actor firing code may supply the shooter's spawn index.
    body->process = &bolts;
    body->actor = (Actor *)shot;
    body->flags |= BODY_THERE;
    body->kind = BODY_BALL;
    body->angles.y = around;
    shot->kind = kind;
    shot->flags = type->flags;
    shot->lives = type->lives;
    shot->what = type->what;

    SVec angles = {up, around, 0, 0};
    buildEulerTransformMatrix(&shot->matrix, &angles, at);
    shot->speed.x = shot->matrix.m[1][0] * type->speed >> 12;
    shot->speed.y = shot->matrix.m[1][1] * type->speed >> 12;
    shot->speed.z = shot->matrix.m[1][2] * type->speed >> 12;
    SVec offset = {0};
    if ((shot->flags & SHOT_IN_TURN) && side == BODY_PLAYER) {
        rotateVectorByTranspose(&offset, &muzzleOffsets[nextMuzzle], &shot->matrix);
        if (++nextMuzzle >= 6) nextMuzzle = 0;
    }
    if (kind == SHOT_MISSILE || kind == SHOT_MISSILE_2) {
        SVec front = {0, 128, 0, 0}, turned;
        rotateVectorByTranspose(&turned, &front, &shot->matrix);
        offset.x += turned.x;
        offset.y += turned.y;
        offset.z += turned.z;
    }
    shot->at.x = at->x + offset.x;
    shot->at.y = at->y + offset.y;
    shot->at.z = at->z + offset.z;
    SVec flash = shot->at;
    shot->from.x = body->lastX = body->x = shot->at.x;
    shot->from.y = body->lastY = body->y = shot->at.y;
    shot->from.z = body->lastZ = body->z = shot->at.z;
    shot->time = shot->age = shot->bounces = 0;
    if (muzzle && (shot->flags & SHOT_LIGHT)) spawnShotLight(0, &shot->at);
    if (muzzle && (shot->flags & SHOT_FLASH)) fireShot(SHOT_FLARE, &flash, up, around, 0);
    shot->unk51 = 255;
    s32 sound;
    if (kind == SHOT_FORCE) {
        sound = getPlayerForcePushStrength() > 0x800 ? 0x8118 : 0x8119;
    } else {
        sound = type->sound;
        if (sound >= 0 && (shot->flags & SHOT_OTHER_SOUND)) ++sound;
    }
    if (muzzle && sound >= 0) playLaunchSound(sound, &shot->at, 0x1000);
    if (shotKinds[shot->kind].act) shotKinds[shot->kind].act(shot, ACT_START);
    return shot;
}

Shot *fireShot(s32 kind, SVec *at, s32 up, s32 around, s32 side) {
    return launchShot(kind, at, up, around, side, 1);
}

void fireScatter(SVec *at, s32 up, s32 around) {
    // Only the centre bolt produces the muzzle flash and sound.
    for (int i = -2; i <= 2; ++i) {
        Shot *bolt = launchShot(SHOT_SMALL, at, up, (around + i * 72) & 0xFFF, BODY_PLAYER, i == 0);
        if (!bolt) continue;
        bolt->scatter = 1;
        if (bolt->lives > 2048) bolt->lives = 2048;
    }
}

void triggerShotImpactEffects(Shot *shot, Body *by) {
    if (shot->flags & SHOT_NOTHING) return;
    if (shot->flags & SHOT_LIGHT_END) spawnShotLight(3, &shot->at);
    SVec at = shot->at;
    if (shot->flags & SHOT_SPARKS) {
        spawnImpactEffectAtCoords(0, at.x, at.y, at.z, 1);
        if (by) spawnImpactEffectAtPoint(0, &at, 5);
        return;
    }
    s32 sound = -1, effect;
    if (shot->flags & SHOT_BLAST_BIG) {
        effect = 8;
        sound = 0x8116;
    } else if (shot->flags & SHOT_BLAST) {
        effect = 11;
        sound = 0x8117;
    } else {
        effect = shot->kind == SHOT_36 ? 5 : 13;
    }
    if (shot->kind == SHOT_THERMAL) sound = 0x8115;
    spawnImpactEffectAtPoint(0, &at, effect);
    if (!by && effect == 13) spawnImpactEffectAtPoint(0, &at, 5);
    if (shot->flags & SHOT_BLAST_BIG) {
        spawnImpactEffectAtPoint(0, &at, 0);
        int roundBlast = shot->flags & SHOT_BLAST_ROUND;
        fireShot(roundBlast ? SHOT_SPHERE : SHOT_RING, &at, 0, 0, 0);
        fireShot(SHOT_EXPLOSION, &at, roundBlast ? 0x400 : 0x300, 0, 0);
    } else if (shot->flags & SHOT_BLAST) {
        fireShot(SHOT_EXPLOSION, &at, 0x200, 0, 0);
    }
    if (by && !shotHitPlayer) {
        spawnImpactEffectAtPoint(0, &at, 0);
        spawnImpactEffectAtPoint(0, &shot->at, 12);
    }
    if (sound >= 0) {
        // Nested explosions must finish before updating the channel's position.
        static SVec heard;
        heard = at;
        setCustomSoundParameter(3, 0x1400);
        setCustomSoundParameter(0, 255);
        playCustomSoundEffect(0, sound, NULL, &heard.x, 0x1826);
    }
}

// Return 0 to continue flying, 1 to end the shot, 2 to leave it in place.
s32 resolveShotImpact(Shot *shot, s32 what, Body *by) {
    switch (what) {
    case 1: // Body
        if ((shot->flags & SHOT_SHOCKS) && by->halo < 0 && by->what != BODY_CRATE && by->what != 0)
            startBodyShock(by, 0x6F2F1F, 0x5000, 0x800, 42);
        if (shotKinds[shot->kind].act && shotKinds[shot->kind].act(shot, ACT_HIT)) return 0;
        triggerShotImpactEffects(shot, by);
        return 1;
    case 2: // Scenery
        if (shot->flags & SHOT_SHOCKS) {
            spawnImpactEffectAtCoords(0, shot->at.x, shot->at.y, shot->at.z, 1);
            shot->flags |= SHOT_GONE;
            return 2;
        }
        if ((shot->flags & SHOT_BOUNCES) &&
            bounceShotOffSurface(&shotSurfaceNormal, shot, &shotDestination)) return 0;
        if (shot->flags & SHOT_STAYS) {
            if (shotKinds[shot->kind].act) shotKinds[shot->kind].act(shot, ACT_BOUNCE);
            return 2;
        }
        triggerShotImpactEffects(shot, NULL);
        if (shot->flags & SHOT_GLOWS) spawnShotLight(1, &shot->at);
        return 1;
    default:
        return 1;
    }
}
