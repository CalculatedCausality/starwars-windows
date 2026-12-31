// Player controls adapted from actor5.c (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
#include "player.h"
#include "shot.h"
#include "gameplay.h"

extern s32 D_8007A6F8[4]; // hang offsets by character
extern s32 D_800B6AC8;    // water surface

s32 readStickAxis(s32 axis);
s32 normalizeVectorAndGetLength(s32 x, s32 y, s32 z, SVec *direction);
s32 smoothTowardTarget(s32 retention, s32 current, s32 target);
s32 ratan2(s32 y, s32 x);
s32 computeShortestAngleDelta(s32 from, s32 to);
s32 SquareRoot0(s32 value);
s32 setBoneRotationOffsetX(Body *, u32 bone, s32 angle);
s32 setBoneRotationOffsetY(Body *, u32 bone, s32 angle);
s32 getBoneBoundingSphere(Body *, s32 bone, SVec *center);
s32 findBodyBoneByKind(Body *, s32 kind);
s32 disableChildBones(Body *, u32 bone);
s32 enableBodyBone(Body *, u32 bone);
AnimTrack *getBodyAnimationTrack(Body *, s32 overlay);
s32 playBodyOverlayAnimation(Body *, s32 animation, s32 flags);
void stopBodyOverlayAnimation(Body *, s32 duration, s32 fade);
s32 switchBodyAnimationAtHalfPreviousKey(Body *, s32 animation);
void playNonPositionalSound(s32 sound, s32 flags);
void addWorldLight(SVec *, u32 color, s32 brightness, s32 duration);
void setForceWaveSize(Shot *, s32 strength);
Body *findNearestMatchingBody(Body *, s32 kind, s32 heading, s32 arc, s32 range, s32 mode);
int nativeMeleeGuard(void);
s32 tryBeginPlayerSaberAttack(void);
void beginPanakaUnarmedAttack(void);
void startPlayerMeleeStrike(s32 strike);
void endPlayerMeleeStrike(void);
void beginPlayerSlopeSlide(void);
void beginPlayerCrateGrip(void);
void beginPlayerJump(void);
void beginPlayerJediJump(void);
void beginPlayerSidestepOrRoll(s32 animation);
void mountPlayerTripodGun(Body *);
void bufferActivatePress(void);
void beginPlayerSwim(void);
void beginPlayerFall(void);
void beginPlayerLedgeHang(void);
void beginPlayerFixedJump(s32 animation, s32 up, s32 gravity, s32 speed, s32 heading);
void computePointAheadAtHeading(SVec *to, SVec *from, s32 distance, s32 heading);
s32 resolveBodyMovementCollisions(Body *, SVec *to);
s32 findSphereSweepHitFace(SVec *from, SVec *to, s32 height, s32 radius, s32 mask, s32, s32);
void copyLastHitNormal(SVec *, SVec *normal);
s32 getLastHitCrateIndex(void);
s32 slideAlongWall(SVec *from, SVec *to, s32, s32);
void findGroundFaceAtPoint(SVec *, FaceHit *);
s32 findLowCeilingClearance(SVec *, s32);
s32 findNearestGrabbableEdge(SVec *, SVec *, SVec *edge, s32 radius, s32 height, s32 heading, s32 arc);
void triggerPackedMoverList(s32 list);

enum { FULL = 4096, ANGLE_MASK = FULL - 1, FRONT_ARC = FULL / 4 };
enum { AXIS_TURN = 1, AXIS_MOVE, DEAD_ZONE = 409, HARD_TURN = 3277 };
enum { BODY_ENEMY = 2, BODY_GUN = 4, BODY_BLADE = 28 };
enum { FIND_ANY, FIND_NEAR, FIND_AIMED = 3, FIND_STRIKER };
enum { TAKE_FIRST, TAKE_THIS = 2, TAKE_NEXT, TAKE_LAST };
enum { OVERLAY_NOW = 2, OVERLAY_BLEND = 4 };

// Each product rounds separately. Intermediate vector stores also narrow to 16 bits.
static s32 scale(s32 value, s32 fraction) {
    return value * fraction >> 12;
}

static s32 approach(s32 current, s32 target, s32 step) {
    if (current < target) {
        current += step;
        return current > target ? target : current;
    }
    if (current > target) {
        current -= step;
        return current < target ? target : current;
    }
    return current;
}

// SVec.pad belongs to the destination.
static void copyXYZ(SVec *dest, const SVec *src) {
    dest->x = src->x;
    dest->y = src->y;
    dest->z = src->z;
}

static SVec difference(const SVec *end, const SVec *start) {
    return (SVec){end->x - start->x, end->y - start->y, end->z - start->z, 0};
}

void updatePlayerAttackAndJumpTimers(void) {
    Player *p = D_8007A7A8;
    // Attack duration uses player time. Release and jump use the world clock.
    if (D_80086814 & ACTION_ATTACK) {
        p->unk150 = p->attackHeld = 0;
        p->attackHolds += p->time;
    } else {
        p->strikeAt.x = p->strikeAt.y = p->strikeAt.z = 0;
        if (p->attackHolds) {
            p->attackHeld = p->attackHolds;
            p->attackIdle = 0;
        }
        p->attackHolds = 0;
        p->attackIdle += D_800B7780;
    }
    if (D_80086814 & ACTION_JUMP) {
        p->jumpHolds += D_800B7780;
        p->jumpHeld = 0;
    } else {
        p->jumpHeld = p->jumpHolds;
        p->jumpHolds = 0;
    }
}

void updatePlayerAimPitch(void) {
    Player *p = D_8007A7A8;
    if (p->aimTime > 0) p->aimTime -= 102;
    else p->aimTo = 0;
    if (p->aim == p->aimTo) return;
    p->aim = approach(p->aim, p->aimTo, scale(p->time, 0x28000));
    setBoneRotationOffsetX(p->body, p->backBone, p->aim);
}

void setPlayerSaberBladeLength(s32 extension) {
    Player *p = D_8007A7A8;
    p->bladeLight = extension;
    p->unk1D0 = scale(384, extension);
}

void initPlayerSaberBlade(void) {
    Player *p = D_8007A7A8;
    p->body->part = p->bladeBone;
    for (int i = 0; i < 2; ++i) {
        SVec span = difference(&p->blade.tip[i], &p->blade.foot[i]);
        copyXYZ(&p->bladeWay[i], &span);
    }
    p->bladeOut = 0;
    setPlayerSaberBladeLength(0);
}

// Entry point retained for the player creation callback.
void playerSaberInitHookNoOp(void) {}

void updatePlayerSaberExtension(void) {
    Player *p = D_8007A7A8;
    // Both phases can run on the frame a weapon change starts.
    if (p->weapon == WEAPON_SABER && p->bladeOut != FULL) {
        p->bladeOut += (u32)(p->time * 8192) >> 12;
        if (p->bladeOut > FULL) p->bladeOut = FULL;
        setPlayerSaberBladeLength(p->bladeOut);
    }
    if (p->nextWeapon != WEAPON_SABER && p->bladeOut) {
        p->bladeOut -= scale(p->time, 40960);
        if (p->bladeOut < 0) p->bladeOut = 0;
        setPlayerSaberBladeLength(p->bladeOut);
    }
}

void emitPlayerSaberLight(void) {
    Player *p = D_8007A7A8;
    if (p->weapon != WEAPON_SABER) return;
    SVec center;
    getBoneBoundingSphere(p->body, p->bladeBone, &center);
    addWorldLight(&center, p->who == OBI_WAN ? 0x80 : 0x4000, p->bladeLight, 0);
}

void updatePlayerForceAndSaber(void) {
    Player *p = D_8007A7A8;
    if (!IS_JEDI(p)) return;
    if (p->force < FULL) {
        p->force += p->time * FULL / (4 * FULL);
        if (p->force > FULL) p->force = FULL;
        setPlayerForceMeter((s8)scale(100, p->force));
    }
    updatePlayerSaberExtension();
    emitPlayerSaberLight();
}

// Replay consumes the longitudinal sample before the steering sample.
static s32 readMovement(Player *p, int swimming) {
    p->stick = p->gain = 0;
    s32 forward = readStickAxis(AXIS_MOVE);
    if (forward) {
        s32 acceleration;
        if (swimming) {
            s32 stroke = (getBodyAnimationTrack(p->body, 0)->time / 2) >> 12;
            acceleration = stroke < 70 ? scale(p->frames * 5, stroke / 4) : 0;
        } else {
            acceleration = scale(p->frames, 153);
        }
        p->gain = scale(acceleration, forward);
        p->stick |= forward > 0 ? STICK_FORWARD : STICK_BACK;
    }
    return approach(readStickAxis(AXIS_TURN), 0, DEAD_ZONE);
}

static s32 limitTurn(s32 turn, s32 limit) {
    if (turn < -limit) return -limit;
    return turn > limit ? limit : turn;
}

void handlePlayerMovementStick(void) {
    Player *p = D_8007A7A8;
    s32 turn = readMovement(p, 0);
    if (ABS(turn) > HARD_TURN) {
        if (p->turnSpeed < 455) p->turnSpeed += 22;
        if (turn != p->lastX) p->turns = 0;
        p->stick |= turn > 0 ? STICK_LEFT : STICK_RIGHT;
        p->leftTime = turn > 0 ? p->leftTime + D_800B7780 : 0;
        p->rightTime = turn < 0 ? p->rightTime + D_800B7780 : 0;
        p->turns += scale(turn, p->turnSpeed);
    } else {
        p->leftTime = p->rightTime = 0;
        p->turns = scale(turn, 1706);
        p->turnSpeed = turn ? ABS(p->turns) : 113;
    }
    if (turn) p->lastX = turn;
    p->turns = limitTurn(p->turns, 1706);
    setBoneRotationOffsetY(p->body, p->backBone, scale(p->turns, 341));
    setBoneRotationOffsetY(p->body, p->headBone, scale(p->turns, 409));
}

void handlePlayerSwimStick(void) {
    Player *p = D_8007A7A8;
    s32 turn = readMovement(p, 1);
    if (ABS(turn) > HARD_TURN) {
        p->stick |= turn > 0 ? STICK_RIGHT : STICK_LEFT;
        p->turns += scale(turn, 91);
    } else {
        p->turns = scale(turn, 1706);
    }
    p->turns = limitTurn(p->turns, 455);
}

void setPlayerSpeedLimits(s32 forward, s32 reverse) {
    Player *p = D_8007A7A8;
    p->most = forward;
    p->mostBack = reverse;
}

void easePlayerSpeedLimits(s32 forward, s32 reverse, s32 step) {
    Player *p = D_8007A7A8;
    p->most = approach(p->most, forward, step);
    p->mostBack = approach(p->mostBack, reverse, step);
}

s32 decayPlayerSpeed(s32 speed, s32 drag) {
    return approach(speed, 0, drag);
}

s32 acceleratePlayerSpeedWithinLimits(s32 speed, s32 gain, s32 forward, s32 reverse, s32 drag) {
    if ((speed > 0 && gain < 0) || (speed < 0 && gain > 0))
        speed = decayPlayerSpeed(speed, drag);
    // The direction after braking determines which limit applies. Starting
    // from rest always grants the entire first increment.
    if (!speed) return gain;
    if (speed > 0 ? speed > forward : speed < -reverse)
        return decayPlayerSpeed(speed, drag / 4);
    s32 next = speed + gain;
    if (speed > 0 && next > forward) return forward;
    if (speed < 0 && next < -reverse) return -reverse;
    return next;
}

static s32 turnFactor(s32 magnitude) {
    if (magnitude < 455) return FULL;
    if (magnitude < 910) return 3891;
    return magnitude < 1137 ? 3686 : 3522;
}

static void addDrift(s16 *step, s16 *impulse, s16 carried, s32 time, s32 drag) {
    if (*impulse) {
        *step += scale(time, *impulse);
        *impulse = decayPlayerSpeed(*impulse, drag);
    }
    *step += carried;
}

void computePlayerMovementStep(void) {
    Player *p = D_8007A7A8;
    s32 drag = 0xAA000 / p->frames;
    if (p->state == STATE_SWIM && p->anim != 64 && p->anim != 65) drag /= 8;
    p->speed = p->gain ? acceleratePlayerSpeedWithinLimits(p->speed, p->gain, p->most, p->mostBack, drag)
                       : decayPlayerSpeed(p->speed, drag);
    p->around = (p->around + scale(p->turns, p->time)) & ANGLE_MASK;
    s32 headingX = -lookupFixedSine(p->around);
    s32 headingY = lookupFixedCosine(p->around);
    p->ahead.x = headingX;
    p->ahead.y = headingY;
    if (p->state == STATE_SIDLE) {
        p->step.x = scale(p->jump.x, p->time);
        p->step.y = scale(p->jump.y, p->time);
    } else {
        s32 distance = scale(p->time, scale(p->speed, turnFactor(ABS(p->turns))));
        p->step.x = scale(distance, headingX);
        p->step.y = scale(distance, headingY);
    }
    addDrift(&p->step.x, &p->pushed.x, p->carried.x, p->time, drag);
    addDrift(&p->step.y, &p->pushed.y, p->carried.y, p->time, drag);
    p->to.x = p->at.x + p->step.x;
    p->to.y = p->at.y + p->step.y;
    p->to.z = p->at.z + p->step.z;
    copyXYZ(&p->way, &p->step);
    normalizeVectorAndGetLength(p->way.x, p->way.y, p->way.z, &p->way);
    p->carried.x = p->carried.y = p->carried.z = 0;
    p->moves = 1;
}

static u32 surfaceFlags(const FaceHit *hit) {
    return hit->face ? contactFace(hit->face)->flags : 0;
}

void applyPlayerSlopeMotion(void) {
    Player *p = D_8007A7A8;
    FaceHit *floor = &p->hero.under;
    if (!(surfaceFlags(floor) & FACE_SLIDES)) return;
    s32 phase = (2 * p->at.z + floor->distance) & 255;
    if (phase > 128) {
        beginPlayerSlopeSlide();
    } else if (phase > 12) {
        p->carried.x = scale((floor->normal.x * 7 >> 4) * phase >> 8, p->time);
        p->carried.y = scale((floor->normal.y * 7 >> 4) * phase >> 8, p->time);
    }
}

void applyPlayerGroundMotion(void) {
    Player *p = D_8007A7A8;
    if (!(surfaceFlags(&p->hero.under) & FACE_BELT)) {
        p->belt.x = p->belt.y = p->belt.z = 0;
        return;
    }
    Face *belt = contactFace(p->hero.under.face);
    s32 heading = belt->direction << 4;
    s32 speed = belt->speed << 8;
    s32 x = -lookupFixedSine(heading);
    s32 y = lookupFixedCosine(heading);
    s32 distance = scale(p->time, speed);
    p->belt.x = smoothTowardTarget(819, p->belt.x, scale(x, distance));
    p->belt.y = smoothTowardTarget(819, p->belt.y, scale(y, distance));
    p->carried.x = scale(p->time, p->belt.x);
    p->carried.y = scale(p->time, p->belt.y);
}

// Weapon selection and upper-body animation callbacks.
static AnimTrack *overlay(Player *p) {
    return getBodyAnimationTrack(p->body, 1);
}

static int consumeActionKey(Player *p) {
    if (!(overlay(p)->marks & MARK_PASSED)) return 0;
    overlay(p)->marks &= ~MARK_PASSED;
    return 1;
}

static s32 cycleWeapon(s32 slot, s32 direction) {
    do {
        slot += direction;
        // Scatter has its own shortcut; cycling follows the recorded order.
        if (slot == WEAPON_SCATTER) slot += direction;
        if (slot < 0) slot = 12;
        if (slot > 12) slot = 0;
    } while (slot && D_800B2F10->ammo[slot] == 0);
    return slot;
}

void selectPlayerWeapon(s32 mode, s32 requested) {
    Player *p = D_8007A7A8;
    if (p->action) return;
    if (mode == TAKE_FIRST) {
        requested = D_8007A748[p->who].weapon;
        if (D_800B2F10->ammo[requested] < 0) return;
    } else if (mode == TAKE_NEXT || mode == TAKE_LAST) {
        requested = cycleWeapon(p->weapon, mode == TAKE_NEXT ? 1 : -1);
    }
    if (requested == p->weapon) {
        if (!requested) return;
        requested = 0;
    }
    p->nextWeapon = requested;
    s32 animation = 33;
    if (requested == WEAPON_SABER) animation = 32;
    else if (!p->weapon) animation = 34;
    else if (!requested) animation = 35;
    playBodyOverlayAnimation(p->body, animation, OVERLAY_NOW);
    if (p->weapon == WEAPON_SABER) playNonPositionalSound(0x8137, 0x200);
    else if (p->nextWeapon == WEAPON_SABER) playNonPositionalSound(0x8138, 0x200);
    p->action = updatePlayerWeaponChange;
}

static s32 weaponBone(Player *p) {
    return findBodyBoneByKind(p->body, D_8007A258[p->weapon].bone);
}

static s32 locomotionAnimation(const PlayerAnims *set, int index) {
    if (index < 3) return set->stands[index];
    if (index == 3) return set->walks;
    return index == 4 ? set->runs : set->back;
}

void equipPendingPlayerWeapon(void) {
    Player *p = D_8007A7A8;
    p->weapon = p->nextWeapon;
    restorePlayerHealth(0);
    disableChildBones(p->body, p->handBone);
    if (p->weapon) enableBodyBone(p->body, weaponBone(p));

    PlayerAnims *next = D_8007A258[p->weapon].anims;
    if (p->weapon >= 2 && p->weapon <= 11) {
        int heavy = p->weapon >= 5 && p->weapon <= 7;
        playNonPositionalSound(heavy ? 0x813A : 0x8139, 0x200);
    }
    if (next == p->anims) return;
    for (int i = 0; i < 6; ++i) {
        if (p->body->anim != locomotionAnimation(p->anims, i)) continue;
        switchBodyAnimationAtHalfPreviousKey(p->body, locomotionAnimation(next, i));
        break;
    }
    p->anims = next;
}

void updatePlayerWeaponChange(void) {
    Player *p = D_8007A7A8;
    if (!consumeActionKey(p)) return;
    equipPendingPlayerWeapon();
    p->action = NULL;
}

static s32 bearingOffset(Player *p, const SVec *from, const SVec *target) {
    s32 bearing = ratan2(from->x - target->x, target->y - from->y);
    return -computeShortestAngleDelta(bearing, p->around);
}

void aimPlayerWeaponAtNearestEnemy(s32 mode) {
    Player *p = D_8007A7A8;
    Body *enemy = findNearestMatchingBody(p->body, BODY_ENEMY, p->around, 182, FAR_AWAY, FIND_ANY);
    if (!enemy) return;
    SVec target = {enemy->x, enemy->y, enemy->z, 0};
    s32 dx = ABS(target.x - p->at.x);
    s32 dy = ABS(target.y - p->at.y);
    s32 height = target.z - p->at.z - 140 + enemy->height / 2;
    s32 range = dx > dy ? dx + (dy * 13 >> 5) : dy + (dx * 13 >> 5);
    s32 pitch = computeShortestAngleDelta(ratan2(height, range), p->angles.x);
    if (ABS(pitch) >= 568) return;
    p->aimTo = -pitch;
    p->aimTime = FULL;
    if (mode != 2) return;
    SVec muzzle;
    getBoneBoundingSphere(p->body, weaponBone(p), &muzzle);
    s32 yaw = bearingOffset(p, &muzzle, &target);
    if (ABS(yaw) < 45) {
        p->aimAside = yaw;
        setBoneRotationOffsetY(p->body, p->backBone, yaw);
    }
}

void beginPlayerWeaponFire(void) {
    Player *p = D_8007A7A8;
    if (p->action) return;
    s32 mode = D_8007A258[p->weapon].aims;
    if (mode) aimPlayerWeaponAtNearestEnemy(mode);
    playBodyOverlayAnimation(p->body, D_8007A258[p->weapon].shoots, OVERLAY_NOW);
    p->action = updatePlayerWeaponFire;
}

void updatePlayerWeaponFire(void) {
    Player *p = D_8007A7A8;
    if (!consumeActionKey(p)) return;
    p->wait = D_8007A258[p->weapon].wait;
    SVec muzzle;
    getBoneBoundingSphere(p->body, weaponBone(p), &muzzle);
    if (p->weapon == 2 || p->weapon == 20) p->wait += scale(rand() & ANGLE_MASK, 819);
    ++combatStats.shots;
    s32 yaw = p->around + p->aimAside;
    if (p->weapon == WEAPON_SCATTER) {
        fireScatter(&muzzle, p->aim, yaw);
    } else {
        fireShot(D_8007A258[p->weapon].shot, &muzzle, p->aim, yaw & ANGLE_MASK, BODY_PLAYER);
    }
    if (p->aimAside) {
        setBoneRotationOffsetY(p->body, p->backBone, 0);
        p->aimAside = 0;
    }
    p->action = NULL;
    if (p->weapon == 9) return;
    spendWeaponAmmo(p->weapon, 1);
    if (D_800B2F10->ammo[p->weapon] <= 0) selectPlayerWeapon(TAKE_NEXT, 0);
}

void beginPlayerForcePush(void) {
    Player *p = D_8007A7A8;
    if (p->action) return;
    p->pushForce = p->force;
    p->force = 0;
    playBodyOverlayAnimation(p->body, 113, OVERLAY_BLEND);
    p->action = updatePlayerForcePush;
}

void updatePlayerForcePush(void) {
    Player *p = D_8007A7A8;
    if (overlay(p)->marks & MARK_PASSED) {
        SVec origin;
        getBoneBoundingSphere(p->body, p->pushBone, &origin);
        Shot *wave = fireShot(SHOT_FORCE, &origin, 0, p->angles.y, BODY_PLAYER);
        setForceWaveSize(wave, p->pushForce);
        overlay(p)->marks &= ~MARK_PASSED;
    }
    if (overlay(p)->marks & MARK_ENDED) {
        p->pushForce = 0;
        p->action = NULL;
    }
}

static void attackHeldWeapon(Player *p) {
    if (!p->weapon) {
        if (p->who == PANAKA) {
            if (p->state == STATE_STAND) beginPanakaUnarmedAttack();
            return;
        }
        s32 first = D_8007A748[p->who].weapon;
        if (D_800B2F10->ammo[first] > 0) {
            p->nextWeapon = first;
            equipPendingPlayerWeapon();
        }
    } else if (p->weapon == WEAPON_SABER) {
        if (p->state == STATE_STAND) tryBeginPlayerSaberAttack();
    } else if (p->weapon >= 2 && p->weapon <= 11 && p->wait <= 0) {
        if (p->weapon != WEAPON_SCATTER || D_800B2F10->ammo[WEAPON_SCATTER] > 0)
            beginPlayerWeaponFire();
    }
}

void handlePlayerWeaponInput(void) {
    Player *p = D_8007A7A8;
    if (p->falls == FALLS_TOO_FAR) return;
    if ((D_80086814 & ACTION_SCATTER) && p->weapon != WEAPON_SCATTER) {
        selectPlayerWeapon(TAKE_THIS, WEAPON_SCATTER);
        return;
    }
    if (D_80086814 & ACTION_LAST_WEAPON) selectPlayerWeapon(TAKE_LAST, 0);
    if (D_80086814 & ACTION_NEXT_WEAPON) selectPlayerWeapon(TAKE_NEXT, 0);
    if ((D_80086374 & ACTION_ATTACK) && p->state == STATE_STAND && p->weapon == WEAPON_SABER)
        tryBeginPlayerSaberAttack();
    if (D_80086814 & ACTION_ATTACK) attackHeldWeapon(p);
    if (IS_JEDI(p) && (D_80086814 & ACTION_FORCE)) beginPlayerForcePush();
}

// A signed, independently rounded determinant preserves the edge thresholds.
static s32 crossXY(SVec a, SVec b) {
    return scale(a.x, b.y) - scale(a.y, b.x);
}

s32 intersectSegmentsInXY(SVec *a, SVec *b, SVec *c, SVec *d, SVec *hit) {
    SVec travel = difference(b, a);
    SVec reverse = difference(c, d);
    SVec offset = difference(a, c);
    s32 divisor = crossXY(reverse, travel);
    if (!divisor) {
        if (hit) copyXYZ(hit, b);
        return 2;
    }
    s32 along = crossXY(offset, reverse) * FULL / divisor;
    if ((u32)along > FULL) return 0;
    s32 across = crossXY(travel, offset) * FULL / divisor;
    if ((u32)across > FULL) return 0;
    if (hit) {
        SVec span = difference(d, c);
        hit->x = c->x + scale(span.x, across);
        hit->y = c->y + scale(span.y, across);
        hit->z = c->z + scale(span.z, across);
    }
    return 1;
}

static s32 square(s32 value) {
    return value * value;
}

// Project the incoming path onto a perpendicular line through the player.
// The two sets of five animations both run from left to right.
static s32 guardColumn(Player *p, SVec *origin, s32 heading) {
    s16 sine = lookupFixedSine(heading);
    s16 cosine = lookupFixedCosine(heading);
    s32 dx = (s16)-sine * 15 >> 3;
    s32 dy = cosine * 15 >> 3;
    SVec end = {origin->x + dx, origin->y + dy, 0, 0};
    SVec left = {p->at.x + dy, p->at.y - dx, 0, 0};
    SVec right = {p->at.x - dy, p->at.y + dx, 0, 0};
    SVec hit;
    if (!intersectSegmentsInXY(origin, &end, &left, &right, &hit)) return 0;
    s32 offset = SquareRoot0(square(left.x - hit.x) + square(left.y - hit.y) + square(hit.z)) - 7680;
    if (ABS(offset) <= 20) return 0;
    s32 column = ABS(offset) > 65 ? 2 : 1;
    return offset < 0 ? -column : column;
}

static void enableBladeContact(Player *p) {
    p->body->part = p->bladeBone;
    p->body->reach = 64;
    p->body->partWhat = BODY_BLADE;
}

s32 tryBeginPlayerShotBlock(void) {
    Player *p = D_8007A7A8;
    if (p->action || p->state == STATE_JEDI_JUMP || p->shield > 0) return 0;
    if (findNearestMatchingBody(p->body, BODY_ENEMY, p->around, FRONT_ARC, 256, FIND_NEAR)) return 0;
    Body *shot = findNearestMatchingBody(p->body, BODY_SHOT, p->around, FRONT_ARC, 1280, FIND_NEAR);
    if (!shot) shot = findNearestMatchingBody(p->body, 0, p->around, FRONT_ARC, 3840, FIND_AIMED);
    if (!shot) return 0;

    SVec origin = {shot->x, shot->y, shot->z, 0};
    s32 offset = bearingOffset(p, &p->at, &origin);
    // Contact and braking take effect even if the final angle test fails.
    enableBladeContact(p);
    setBoneRotationOffsetY(p->body, p->backBone, 0);
    p->speed = 0;
    s32 column = guardColumn(p, &origin, shot->angles.y);
    if (ABS(offset) > FRONT_ARC) return 0;
    if (ABS(offset) > 341) setBoneRotationOffsetY(p->body, p->backBone, approach(offset, 0, 227));
    s32 center = (rand() & ANGLE_MASK) <= 2048 ? 98 : 103;
    p->blocked = 0;
    playBodyOverlayAnimation(p->body, center + column, OVERLAY_BLEND);
    p->action = updatePlayerShotBlock;
    return 1;
}

s32 tryBeginPlayerMeleeBlock(void) {
    Player *p = D_8007A7A8;
    if (p->action) return 0;
    int improved = nativeMeleeGuard();
    // FIND_STRIKER compares squared distances. Preserve the original
    // unsquared threshold for recordings with the improvement disabled.
    s32 range = improved ? square(384) : 384;
    Body *enemy = findNearestMatchingBody(p->body, 0, p->around, FRONT_ARC, range, FIND_STRIKER);
    if (!enemy || enemy->unk3C < 1 || enemy->unk3C > 3) return 0;
    static const s32 guards[] = {94, 93, 95};
    playBodyOverlayAnimation(p->body, guards[enemy->unk3C - 1], OVERLAY_BLEND);
    enableBladeContact(p);
    p->action = updatePlayerMeleeBlock;
    if (improved) p->blocked = 0;
    p->hits = 0;
    return 1;
}

static void finishGuard(int resetYaw) {
    Player *p = D_8007A7A8;
    if (!(overlay(p)->marks & MARK_ENDED) && !p->blocked) return;
    if (resetYaw) setBoneRotationOffsetY(p->body, p->backBone, 0);
    endPlayerMeleeStrike();
    p->action = NULL;
}

void updatePlayerShotBlock(void) { finishGuard(1); }
void updatePlayerMeleeBlock(void) { finishGuard(0); }

enum { AIR_DECIDE, AIR_SWING, AIR_RAISED };

void tryBeginPlayerMidairAttack(void) {
    Player *p = D_8007A7A8;
    if (p->action || !IS_JEDI(p) || p->weapon != WEAPON_SABER || !(D_80086814 & ACTION_ATTACK)) return;
    p->action = updatePlayerMidairAttack;
    p->airStrike = AIR_DECIDE;
}

void updatePlayerMidairAttack(void) {
    Player *p = D_8007A7A8;
    int released = (u32)p->attackIdle < 614;
    switch (p->airStrike) {
    case AIR_DECIDE:
        if (released) {
            startPlayerMeleeStrike(24);
            p->airStrike = AIR_SWING;
        } else if ((u32)p->attackHolds >= 820) {
            playBodyOverlayAnimation(p->body, 86, OVERLAY_BLEND);
            p->airStrike = AIR_RAISED;
        }
        return;
    case AIR_SWING:
        if (!(overlay(p)->marks & MARK_ENDED)) {
            resolvePlayerStrikeAgainstLevel();
            return;
        }
        endPlayerMeleeStrike();
        break;
    case AIR_RAISED:
        if (!released && (p->state == STATE_JEDI_JUMP || p->state == STATE_FALL)) return;
        stopBodyOverlayAnimation(p->body, 0, 0);
        break;
    default:
        return;
    }
    p->action = NULL;
    p->airStrike = AIR_DECIDE;
}

// Context actions share a chest-height sweep. Consume the hit before
// starting another query: the crate index belongs to the most recent hit.
static s32 probeAhead(Player *p, s32 distance, s32 radius, s32 mask) {
    SVec end;
    computePointAheadAtHeading(&end, &p->at, distance, p->around);
    return findSphereSweepHitFace(&p->at, &end, 128, radius, mask, 2, 1);
}

s32 findUsableFaceAheadOfPlayer(void) {
    Player *p = D_8007A7A8;
    Face *face = contactFace(probeAhead(p, 38, 64, 0x100));
    if (!face) return 0;
    if (face->flags & FACE_BUTTON) p->button = face->blocks;
    return 1;
}

s32 findCrateAheadOfPlayer(void) {
    Player *p = D_8007A7A8;
    if (!probeAhead(p, 76, 12, FACE_CRATE)) return 0;
    p->crate = getLastHitCrateIndex();
    return 1;
}

void beginPlayerButtonPress(void) {
    Player *p = D_8007A7A8;
    if (p->action) return;
    playBodyOverlayAnimation(p->body, 36, OVERLAY_BLEND);
    p->action = updatePlayerButtonPress;
}

void updatePlayerButtonPress(void) {
    Player *p = D_8007A7A8;
    if (overlay(p)->marks & MARK_ENDED) p->action = NULL;
    else if (overlay(p)->marks & MARK_PASSED) triggerPackedMoverList(p->button);
}

void handlePlayerJumpSidestepAndUse(void) {
    Player *p = D_8007A7A8;
    if (p->falls == FALLS_TOO_FAR) return;
    if (D_80086814 & ACTION_SIDESTEP) {
        s32 turn = readStickAxis(AXIS_TURN);
        if (turn) beginPlayerSidestepOrRoll(turn > 0 ? 18 : 19);
    }
    if (D_80086814 & ACTION_JUMP) {
        if (IS_JEDI(p)) beginPlayerJediJump();
        else beginPlayerJump();
    }
    if (!(D_80086814 & ACTION_USE)) return;
    if (p->gunWait <= 0) {
        Body *gun = findNearestMatchingBody(p->body, BODY_GUN, p->around, 227, 128, FIND_NEAR);
        if (gun) {
            mountPlayerTripodGun(gun);
            return;
        }
    }
    if (findUsableFaceAheadOfPlayer()) beginPlayerButtonPress();
    else if (findCrateAheadOfPlayer()) beginPlayerCrateGrip();
    else bufferActivatePress();
}

s32 isPlayerInDeepWater(void) {
    Player *p = D_8007A7A8;
    return (surfaceFlags(&p->hero.under) & FACE_WATER) && D_800B6AC8 - p->at.z >= 128;
}

s32 canPlayerClimbOutOfWater(void) {
    Player *p = D_8007A7A8;
    if (!(p->stick & STICK_FORWARD)) return 0;
    FaceHit bank = p->hero.under;
    SVec ahead;
    computePointAheadAtHeading(&ahead, &p->at, 102, p->around);
    findGroundFaceAtPoint(&ahead, &bank);
    if (surfaceFlags(&bank) & (FACE_WATER | 8 | FACE_NO_STAND)) return 0;
    if (bank.distance < 64 || bank.distance > 256) return 0;
    return !findSphereSweepHitFace(&p->at, &ahead, bank.distance + 128, 65, 3, 2, 1);
}

void resolvePlayerGroundAndWater(void) {
    Player *p = D_8007A7A8;
    FaceHit *floor = &p->hero.under;
    if ((surfaceFlags(floor) & FACE_FALL) || floor->distance == FAR_AWAY || floor->size > 64) {
        p->up = 0;
        beginPlayerFall();
        return;
    }
    p->to.z += floor->distance;
    p->hero.lit = isPlayerInDeepWater();
    if (p->hero.lit) beginPlayerSwim();
}

static s32 sweepPlayer(Player *p, s32 height) {
    return findSphereSweepHitFace(&p->at, &p->to, height, 65, 3, 2, 1);
}

static int blockedAfterSlide(Player *p, s32 height) {
    return slideAlongWall(&p->at, &p->to, 0, 0) && sweepPlayer(p, height);
}

static int jumpFromWall(Player *p, s32 wall) {
    if (!(contactFace(wall)->flags & FACE_JUMP)) return 0;
    SVec normal;
    copyLastHitNormal(&normal, &normal);
    s32 alignment = scale(p->ahead.x, normal.x) + scale(p->ahead.y, normal.y);
    if (ABS(alignment) <= 3686) return 0;
    s32 heading = p->around + ((p->stick & STICK_BACK) ? FULL / 2 : 0);
    setPlayerSpeedLimits(512, 256);
    beginPlayerFixedJump(20, 1280, 5120, 230, heading);
    return 1;
}

static s32 horizontalDistanceSquared(Player *p) {
    return square(p->at.x - p->to.x) + square(p->at.y - p->to.y);
}

void resolvePlayerGroundedWallCollisions(void) {
    Player *p = D_8007A7A8;
    p->atWall = 0;
    if (!p->moves || !horizontalDistanceSquared(p)) return;
    SVec start = p->at;
    p->at.z = p->to.z;
    SVec direction = difference(&p->to, &p->at);
    normalizeVectorAndGetLength(direction.x, direction.y, 0, &direction);
    s32 wall = sweepPlayer(p, 128);
    if (wall && !jumpFromWall(p, wall) && blockedAfterSlide(p, 128)) {
        p->moves = 0;
        p->atWall = 1;
        copyXYZ(&p->at, &start);
    }
    if (!p->moves) p->speed = 0;
}

void resolvePlayerBodyCollisions(void) {
    Player *p = D_8007A7A8;
    if (p->moves) {
        p->body->bumps = 1;
        if (resolveBodyMovementCollisions(p->body, &p->to)) resolvePlayerGroundedWallCollisions();
    }
    p->unk278 = 0;
}

void resolvePlayerAirborneCollisions(void) {
    Player *p = D_8007A7A8;
    if (!p->moves || p->falls == FALLS_TOO_FAR || (!p->step.x && !p->step.y)) return;
    FaceHit landing = p->hero.under;
    findGroundFaceAtPoint(&p->to, &landing);
    // A rejected landing cancels this displacement but preserves speed.
    if (surfaceFlags(&landing) & FACE_NO_WAY) {
        p->moves = 0;
        return;
    }
    s32 clearance = findLowCeilingClearance(&p->to, 0);
    if (clearance && clearance < 768 && !p->lowJump) {
        p->moves = 0;
        return;
    }
    s32 distanceSquared = horizontalDistanceSquared(p) + square(p->at.z - p->to.z);
    if (distanceSquared && sweepPlayer(p, 51) && blockedAfterSlide(p, 51)) p->moves = 0;
    if (!p->moves) p->speed = 0;
}

void tryBeginPlayerLedgeGrab(void) {
    Player *p = D_8007A7A8;
    if (p->action || p->falls == FALLS_TOO_FAR) return;
    SVec reach, edge;
    computePointAheadAtHeading(&reach, &p->at, 128, p->around);
    reach.z += 179;
    s32 heading = findNearestGrabbableEdge(&p->at, &reach, &edge, 128, 51, p->around, 341);
    if (heading == FAR_AWAY || p->hero.under.size <= (p->who == QUEEN ? 204 : 256)) return;
    beginPlayerLedgeHang();
    p->moves = 0;
    copyXYZ(&p->at, &edge);
    p->around = heading;
    s32 x = -lookupFixedSine(p->around);
    s32 y = lookupFixedCosine(p->around);
    s32 offset = D_8007A6F8[p->who];
    p->at.x -= scale(offset, x);
    p->at.y -= scale(offset, y);
    p->at.z -= 243;
}

void commitPlayerBodyTransform(void) {
    Player *p = D_8007A7A8;
    Body *body = p->body;
    if (p->moves) copyXYZ(&p->at, &p->to);
    body->lastX = body->x;
    body->lastY = body->y;
    body->lastZ = body->z;
    body->x = p->at.x;
    body->y = p->at.y;
    body->z = p->at.z;
    copyXYZ(&body->lastAngles, &body->angles);
    copyXYZ(&body->angles, &p->angles);
}

void updateLevelAndCameraFromPlayer(void) {
    Player *p = D_8007A7A8;
    *(Hero *)D_8009A9A0->unk168 = p->hero;
    FaceHit *floor = &p->hero.under;
    SVec *target = &p->cameraAt;
    if (p->cameraStays != 1) {
        if (p->state != STATE_PUSH_BLOCK && p->state != STATE_SWIM) triggerMoversFromGroundFace(&floor->face);
        p->angles.y = p->around;
        target = &p->at;
    }
    setCameraTarget(floor, target, p->around, p->turns);
}
