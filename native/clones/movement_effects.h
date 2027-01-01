#pragma once

// Adapted from src/level.c (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
// The host owns the audio mixer, movement RNG, drop pool and bone checks.
enum {
    MOVE_WALK = 1, MOVE_RUN, MOVE_LAND, MOVE_BACK,
    MOVE_SWIM = 6, MOVE_SLIDE, MOVE_FLOAT, MOVE_FLOAT_TURN, MOVE_SWIM_BACK, MOVE_PUSH
};
enum { GROUND_WATER = 12, GROUND_WATER_2 = 13, GROUND_SILENT = 14, NO_KEY = 0x7fff };

static void movementDrops(SVec *at, s32 count, s32 mask, u32 color) {
    for (s32 i = 0; i < count; ++i) {
        SVec velocity = {0};
        velocity.x = (movementRandom() - 0x4000) >> 7;
        velocity.y = (movementRandom() - 0x4000) >> 7;
        velocity.z = (movementRandom() & mask) + 1000;
        if (movementDrop(at, color, &velocity) == -1) break;
    }
}

// Also called directly by crossing/play.h, without a current body.
void spawnLandingDustOrSplash(void) {
    s32 ground = D_800B896C;
    SVec *position = D_800B8964;
    if (ground == 8) {
        spawnImpactEffectAtPoint(0, position, 15);
        return;
    }
    if (ground != GROUND_WATER && ground != GROUND_WATER_2) return;
    int deep = ground == GROUND_WATER_2;
    SVec surface = {position->x, position->y, D_800B6AC8, 0};
    spawnRippleRing(&surface, (movementRandom() & 511) + (deep ? 8000 : 6000), 0x202020);
    if (deep) spawnRippleRing(&surface, (movementRandom() & 511) + 7000, 0x181818);
    spawnRippleRing(&surface, (movementRandom() & 511) + 5000, 0x181818);
    D_800B8974 = surface.z;
    if (deep) movementDrops(&surface, 32, 511, 0x080808);
    else movementDrops(&surface, 8, 127, 0x0f0f0f);
}

static void movementBoneRings(s32 kind, s32 mask, s32 life, u32 color, s32 life2, u32 color2) {
    SVec at;
    if (!movementBone(D_800B8958, kind, &at)) return;
    spawnRippleRing(&at, (movementRandom() & mask) + life, color);
    spawnRippleRing(&at, (movementRandom() & mask) + life2, color2);
}

static void movementRipples(s32 slot) {
    s32 *counter = &D_800BBCC4[slot];
    *counter = (*counter + 1) & 3;
    if (*counter) return;
    if (slot == 3) {
        movementBoneRings(3, 255, 4096, 0x101010, 3000, 0x101010);
        movementBoneRings(4, 255, 4096, 0x101010, 3200, 0x101010);
        movementBoneRings(5, 255, 5000, 0x101010, 4500, 0x101010);
        movementBoneRings(6, 255, 5000, 0x101010, 4500, 0x101010);
    } else if (D_800B896C == GROUND_WATER || D_800B896C == GROUND_WATER_2) {
        spawnRippleRing(D_800B8964, 4096, 0x282828);
    }
}

static int movementPassed(s32 key) {
    return D_800BBCD4 <= key && key < D_800B8968;
}

static int movementPassedEither(s32 first, s32 second) {
    return movementPassed(first) || movementPassed(second) || movementPassed(NO_KEY);
}

static s32 nextMovementSound(s32 *last) {
    s32 choice = movementRandom() & 3;
    if (choice == *last) choice = (choice + 1) & 3;
    *last = choice;
    return choice;
}

static int movementRunStep(s32 who) {
    return (u32)who < 4 &&
           (who < 2 ? movementPassedEither(9, 27) : movementPassedEither(5, 19));
}

static s32 movementTone(s32 move, s32 ground, s32 boots, s32 surfaceFlag) {
    if (!ground || ground == GROUND_SILENT) return -1;
    s32 sound;
    if (ground >= 6) {
        switch (move) {
        case MOVE_WALK: sound = 225; break;
        case MOVE_RUN: sound = 189; break;
        case MOVE_LAND: sound = 180; break;
        case MOVE_SWIM: sound = 221; break;
        default: return -1;
        }
    } else {
        // Four banks of 45 sounds selected by boots and surface flag.
        sound = (boots ? 0 : 45) + (surfaceFlag ? 0 : 90);
        if (move == MOVE_WALK) sound += 25;
        else if (move == MOVE_RUN) sound += 5;
        else if (move != MOVE_LAND) return -1;
    }
    if (move == MOVE_LAND) {
        sound += D_8007AB5C[ground];
    } else {
        if (move != MOVE_SWIM) sound += 4 * D_8007AB5C[ground];
        sound += nextMovementSound(&D_800BBCE0);
    }
    return (u32)sound <= 256 ? sound | 0x8000 : -1;
}

static void playSurfaceMovementSound(s32 move, s32 volume) {
    s32 tone = movementTone(move, D_800B896C, D_800B895C, D_800B8970);
    if (tone >= 0) playNonPositionalSoundAtVolume(tone, volume, 0);
}

static void playSlidingSound(s32 ground) {
    if (!movementPassedEither(3, 19)) return;
    if (ground >= 1 && ground <= 4)
        playNonPositionalSound(0x814c + nextMovementSound(&D_800BBCD8), 0);
    else if (ground >= 6 && ground <= 11)
        playNonPositionalSound(0x8150 + nextMovementSound(&D_800BBCDC), 0);
}

static void playPushingSound(s32 ground) {
    // A long frame can cross both keys. Only the second cue plays then.
    int second = movementPassedEither(26, NO_KEY);
    if (!second && !movementPassed(2)) return;
    if (ground == 1 || ground == 4) playNonPositionalSound(0x8140 + second, 0);
    else if (ground == 2 || ground == 3) playNonPositionalSound(0x8142 + second, 0);
    else if (ground >= 6 && ground <= 11) playNonPositionalSound(0x8144 + second, 0);
}

void updatePlayerMovementEffects(s32 move, s32 boots, Body *body) {
    if (!movementReady(body)) return;
    // world.h and crates.h supply full host pointers, as in bridge.h.
    const FaceHit *under = &D_8007A7A8->hero.under;
    u32 flags = under->face ? *(const u32 *)(uintptr_t)under->face : 0;
    D_800B8958 = body;
    D_800B896C = FACE_GROUND(flags);
    D_800B8970 = (flags >> 30) & 1;
    D_800B8964 = (SVec *)&body->x;
    D_800B895C = boots;
    D_800B8960 = move;
    D_800B8968 = (body->skeleton->anim->tracks[body->track].time / 2) >> 12;
    switch (move) {
    case MOVE_WALK:
        movementRipples(0);
        if (movementPassedEither(6, 18)) playSurfaceMovementSound(move, 204);
        break;
    case MOVE_BACK:
        movementRipples(1);
        if (movementPassedEither(6, 17)) playSurfaceMovementSound(MOVE_WALK, 102);
        break;
    case MOVE_RUN:
        movementRipples(2);
        if (movementRunStep(D_800B8894)) playSurfaceMovementSound(move, 204);
        break;
    case MOVE_LAND:
        playSurfaceMovementSound(move, 204);
        spawnLandingDustOrSplash();
        break;
    case MOVE_SWIM:
        movementRipples(3);
        if (movementPassedEither(7, 17)) playSurfaceMovementSound(move, 204);
        break;
    case MOVE_SLIDE: playSlidingSound(D_800B896C); break;
    case MOVE_PUSH: playPushingSound(D_800B896C); break;
    case MOVE_FLOAT:
    case MOVE_FLOAT_TURN:
        if (movementPassedEither(8, 32)) {
            movementBoneRings(3, 255, 4096, 0x080808, 3500, 0x101010);
            movementBoneRings(4, 255, 4096, 0x080808, 3500, 0x101010);
            movementBoneRings(1, 512, 5000, 0x202020, 5000, 0x242424);
        }
        break;
    case MOVE_SWIM_BACK: break;
    }
    D_800B8958 = NULL;
    D_800BBCD4 = D_800B8968;
}
