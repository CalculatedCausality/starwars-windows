// Navigation, movement and combat adapted from actor3.c.
// Copyright 2026 esp-cpp, MIT; see ../LICENSE.
#include "target.h"
#include "shot.h"
#include "snd.h"
#include "gameplay.h"

extern s32 D_800B780C; // one detour search per frame across all actors
extern s32 D_800B77F0; // earliest level time for another saber impact
s32 rand(void);
s32 ratan2(s32, s32);
s32 computeShortestAngleDelta(s32, s32);
void findGroundFaceAtPoint(SVec*, FaceHit*);
s32 traceSegmentAgainstAllFaces(SVec*, SVec*);
s32 traceSegmentAgainstActorBlockingFaces(SVec*, SVec*);
s32 findSphereSweepHitFace(SVec*, SVec*, s32, s32, s32, s32, s32);
SVec* getLastHitFaceCorner(void);
void copyLastHitNormal(SVec*, SVec*);
s32 slideAlongWall(SVec*, SVec*, s32, s32);
s32 getWaterDepthAtPoint(SVec*);
void setActorWaypoint(Actor*, s32);
s32 findActorDetour(Actor*, SVec*, SVec*, s32, s32);
s32 findBodyAnimationByKind(Body*, s32);
AnimTrack* getBodyAnimationTrack(Body*, s32);
s32 playBodyOverlayAnimation(Body*, s32, s32);
s32 setBoneRotationOffsetY(Body*, u32, s32);
s32 setBoneRotationOffsetX(Body*, u32, s32);
s32 findBodyBoneByKind(Body*, s32);
s32 getBoneBoundingSphere(Body*, s32, SVec*);
void getActorBonePosition(Actor*, SVec*, s32, s32);
void aimActorBoneAtPoint(Actor*, SVec*, SVec*, SVec*, s32, s32);
void setBodyTarget(Body*, Body*);
Body* findNearestMatchingBody(Body*, s32, s32, s32, s32, s32);
s32 prepareActorSaberBlock(Actor*, Body*, s32*, s32*);
void spawnImpactEffectAtCoords(s32, s32, s32, s32, s32);
s32 compareActorScriptValues(s32, s32, s32);
void selectActorForDebug(Actor*);
void squadAimed(Actor*);
int nativeTankControls(Actor*);

enum {
    HOME, NEXT_WAYPOINT, CLOSEST_WAYPOINT, FOLLOW_PLAYER, FOLLOW_ENEMY,
    POINT_SLOT, ACTOR_SLOT = 9, GOAL_LIMIT = 21
};
enum {
    QUARTER_TURN = 1024, HALF_TURN = 2048, ANGLE_MASK = 4095,
    FALL_ANIMATION = 4, PASS_THROUGH = 2
};

static s32 heading(const SVec* from, const SVec* to) {
    return ratan2(from->x - to->x, to->y - from->y);
}

static s32 elevation(const SVec* from, const SVec* to) {
    s32 x = ABS(to->x - from->x);
    s32 y = ABS(to->y - from->y);
    s32 span = x > y ? x + (y * 13 >> 5) : y + (x * 13 >> 5);
    return ratan2(to->z - from->z, span);
}

static void accelerate(Actor* actor, s32 angle, s32 speed) {
    s32 sine = lookupFixedSine(angle);
    s32 cosine = lookupFixedCosine(angle);
    actor->v.x += speed * -sine >> 12;
    actor->v.y += speed * cosine >> 12;
}

// Copy coordinates only. The fourth short in an SVec can carry unrelated data.
static void position(SVec* out, const SVec* source) {
    out->x = source->x;
    out->y = source->y;
    out->z = source->z;
}

s32 getSpawnedActorPosition(s32 index, SVec* at, Body** body) {
    Body* ignored;
    return targetSpawned(index, at, body ? body : &ignored);
}

s32 resolveActorTarget(Actor* actor, SVec* at, s32 selector) {
    return targetFind(actor, BY_VALUE(selector), at);
}

static s32 closestWaypoint(Actor* actor, SVec* out) {
    Spawn* route = actor->spawn;
    s32 best = FAR_AWAY, index = -1;
    for (s32 i = 0; i < route->wayCount; ++i) {
        SVec* point = &route->way[i];
        // Route selection truncates each delta before squaring, then rounds
        // each axis separately. Ties stay with the earliest point.
        s16 dx = actor->at.x - point->x;
        s16 dy = actor->at.y - point->y;
        s16 dz = actor->at.z - point->z;
        s32 cost = (dx * dx >> 12) + (dy * dy >> 12) + (dz * dz >> 12);
        if (cost < best) {
            best = cost;
            index = i;
        }
    }
    if (index < 0) return 0;
    actor->place = index;
    position(out, &route->way[index]);
    return 1;
}

s32 resolveActorMovementGoal(Actor* actor, SVec* at, s32 selector) {
    s32 goal = BY_VALUE(selector);
    Spawn* route = actor->spawn;
    position(at, &actor->at);
    if (goal < HOME || goal >= GOAL_LIMIT) return 0;
    switch (goal) {
    case HOME:
        at->x = route->x;
        at->y = route->y;
        at->z = route->z;
        break;
    case CLOSEST_WAYPOINT:
        return closestWaypoint(actor, at);
    case FOLLOW_PLAYER:
        return targetFind(actor, WHO_PLAYER, at);
    case FOLLOW_ENEMY: {
        SVec enemy;
        if (targetNearest(actor, WHO_NEAREST_2, -1, &enemy, NULL) == FAR_AWAY) return 0;
        position(at, &enemy);
        break;
    }
    default:
        // Missing named goals leave the destination at the actor's feet.
        if (goal >= ACTOR_SLOT) {
            getSpawnedActorPosition(route->others[goal - ACTOR_SLOT], at, NULL);
        } else {
            s32 index = goal == NEXT_WAYPOINT ? actor->place + 1
                : route->others[SPAWN_POINTS + goal - POINT_SLOT];
            if (index == route->wayCount) index = 0;
            if (index <= route->wayCount) position(at, &route->way[index]);
        }
    }
    return 1;
}

s32 isActorPathBlocked(SVec* from, SVec* to) {
    SVec start = {from->x, from->y, from->z + 51};
    SVec end = {to->x, to->y, to->z + 51};
    return traceSegmentAgainstActorBlockingFaces(&start, &end);
}

s32 checkActorArrival(Actor* actor, s16* point, s32 radius) {
    if (ABS(actor->at.x - point[0]) > radius) return -1;
    if (ABS(actor->at.y - point[1]) > radius) return -2;
    return ABS(actor->at.z - point[2]) > radius * 2 ? -3 : 1;
}

s32 stepActorTurn(Actor* actor, s32 desired) {
    s32 delta = computeShortestAngleDelta(actor->angle, desired);
    if (ABS(delta) <= actor->turnSpeed) {
        actor->turns = 0;
        return desired;
    }
    s32 direction = delta < 0 ? -1 : 1;
    s32 momentum = actor->turns;
    if (direction * momentum < 4) momentum += direction;
    // Retain the intermediate 32-bit fixed-point products, including wrap.
    s32 step = momentum * (actor->turnSpeed * 4096) >> 12;
    s32 twice = step * 8192 >> 12;
    if (direction * twice > direction * delta) {
        step = (step + delta) * 2048 >> 12;
        momentum -= 2 * direction;
    }
    actor->turns = momentum;
    return actor->angle + step;
}

static s32 chooseRoute(Actor* actor, SVec* destination, s32 goal) {
    if (!(actor->flags & ACTOR_LOOKS)) return 1;
    if (!isActorPathBlocked(&actor->at, destination)) {
        if (goal < 8 && goal != FOLLOW_PLAYER && goal != FOLLOW_ENEMY)
            actor->flags |= ACTOR_WAY_FREE;
        return 1;
    }
    SVec* corner = getLastHitFaceCorner();
    s32 range = SquareRoot0(SQUARE_DISTANCE(actor->at, (*corner)));
    if (D_800B780C) return 0;
    D_800B780C = 1;
    if (findActorDetour(actor, &actor->at, destination, range, 2)) {
        actor->flags &= ~ACTOR_WAY_FREE;
        actor->flags |= ACTOR_WAY_ROUND;
    }
    return 1;
}

s32 moveActorTowardGoal(Actor* actor, s32 selector, s32 animation, s32 radius) {
    actor->body->bumps = 1;
    s32 speed = actor->speed;
    s32 goal = BY_VALUE(selector);
    SVec destination;
    if (actor->flags & (ACTOR_WAY_ROUND | ACTOR_WAY_FREE)) {
        position(&destination, &actor->to);
    } else {
        if (!resolveActorMovementGoal(actor, &destination, selector)) return 1;
        if (!chooseRoute(actor, &destination, goal)) return 0;
        position(&actor->to, &destination);
    }
    actor->animNext = animation;
    s32 arrived = checkActorArrival(actor, &destination.x, radius) > 0;
    if (arrived) {
        speed = 0;
        actor->goesRound = actor->stuck = 0;
        actor->flags &= ~ACTOR_WAY_FREE;
        if (actor->flags & ACTOR_WAY_ROUND) {
            actor->flags &= ~ACTOR_WAY_ROUND;
            return 0; // reached the detour; resume the original goal next frame
        }
        if (goal == NEXT_WAYPOINT) setActorWaypoint(actor, actor->place + 1);
    }
    if (actor->goesRound && ++actor->stuck > 10) {
        actor->flags &= ~ACTOR_WAY_FREE;
        if (!isActorPathBlocked(&actor->at, &destination)) {
            actor->goesRound = 0;
            actor->stuck = 5;
            actor->flags &= ~ACTOR_WAY_ROUND;
        }
    }
    s32 facing = actor->goesRound ? actor->angle : heading(&actor->at, &destination);
    if (actor->speed < 0) facing += HALF_TURN;
    accelerate(actor, stepActorTurn(actor, facing), speed);
    actor->angleTo = facing;
    return arrived;
}

s32 canActorTraverseGround(Actor* actor, SVec* to) {
    FaceHit ground = actor->under;
    findGroundFaceAtPoint(to, &ground);
    if (!(actor->flags & (ACTOR_PUSHED | ACTOR_FLIES))) {
        if (ground.distance == FAR_AWAY || ground.distance < -768) return 0;
        if (!ground.face || (contactFace(ground.face)->flags & PASS_THROUGH)) return 0;
    }
    return ground.distance == FAR_AWAY || ground.distance <= 128;
}

static s32 wallAhead(Actor* actor, SVec* to) {
    return findSphereSweepHitFace(&actor->at, to, 102, actor->body->radius, 3, 2, 1);
}

s32 resolveActorWallCollision(Actor* actor, SVec* to) {
    Body* body = actor->body;
    s32 swimming = actor->moves >= 6;
    s32 hit = wallAhead(actor, to) != 0;
    if (!hit) {
        actor->unkE4 = 0;
    } else {
        // Swimmers count every contact. Walkers count only successful slides.
        if (swimming) ++actor->unkE4;
        else if ((actor->flags & ACTOR_PUSHED) || actor->state == ACTOR_THROWN) {
            body->bumps = 0;
            return 1;
        }
        if (!slideAlongWall(&actor->at, to, 0, 0)) {
            body->bumps = 0;
        } else {
            if (!swimming) ++actor->unkE4;
            if (wallAhead(actor, to)) body->bumps = 0;
        }
    }
    if (swimming && body->bumps) {
        s32 depth = getWaterDepthAtPoint(&actor->at);
        if (depth == FAR_AWAY || (depth < actor->body->height && to->z >= actor->at.z))
            body->bumps = 0;
    }
    return hit;
}

static s32 blendTilt(s32 current, s32 desired) {
    return (current * 3 >> 2) + (desired * 1024 >> 12);
}

void adjustActorAltitudeAndLean(Actor* actor, SVec* to, SVec* goal) {
    s32 step = actor->speed * D_800B7780 >> 12;
    s32 ground = actor->under.distance;
    if (!(actor->moves & 1) && ground >= 0 && ground != FAR_AWAY) {
        to->z = actor->at.z + ground;
        actor->lean.x = 0;
        if (to->z < goal->z) to->z += step;
        return;
    }
    to->z = actor->at.z;
    if (actor->moves < 4) {
        if (goal->z < actor->at.z) to->z -= step;
        if (to->z < goal->z) to->z += step;
        return;
    }
    s32 pitch = blendTilt(actor->lean.x, elevation(&actor->at, goal));
    actor->lean.x = pitch;
    s32 sine = lookupFixedSine(pitch);
    if (!(actor->flags & ACTOR_STIFF)) {
        s32 roll = computeShortestAngleDelta(actor->angleTo, actor->angle);
        if (actor->weight >= 128) roll /= actor->weight >> 7;
        actor->lean.z = blendTilt(actor->lean.z, roll);
    }
    to->z += step * sine >> 12;
}

void handleDeadActorMovementStub(void) {}

void groundActorOrStartFall(Actor* actor, SVec* at) {
    if (actor->moves >= 2 || actor->state == ACTOR_DEAD) return;
    s32 gap = actor->under.distance;
    if (gap == FAR_AWAY || gap < -89) {
        actor->state = ACTOR_FALLS;
        actor->v.z = 0;
        actor->time = 0;
    } else if (gap) {
        at->z += gap;
        actor->flags &= ~ACTOR_STANDS;
    }
}

s32 updateActorFall(Actor* actor, s32 thrown) {
    actor->body->bumps = 1;
    s32 gap = actor->under.nearest;
    if ((!actor->under.face || !(contactFace(actor->under.face)->flags & PASS_THROUGH)) &&
        gap > -102 && gap != FAR_AWAY && actor->v.z <= 0) {
        actor->v.z = 0;
        actor->at.z += gap;
        actor->flags &= ~(ACTOR_FALLING | ACTOR_STANDS);
        return 1;
    }
    if (findSphereSweepHitFace(&actor->at, &actor->at, 76, actor->body->radius, 19, 2, 0)) {
        SVec normal;
        copyLastHitNormal(&normal, &normal);
        if (normal.z < 1228) {
            actor->v.x -= actor->v.z * (normal.x * 7 >> 5) >> 12;
            actor->v.y -= actor->v.z * (normal.y * 7 >> 5) >> 12;
        }
    }
    if (!thrown) {
        actor->animNext = findBodyAnimationByKind(actor->body, FALL_ANIMATION);
        actor->flags |= ACTOR_FALLING;
    }
    if (actor->v.z >= -2303) actor->v.z -= 230;
    return 0;
}

static s32 jumpApex(Actor* actor) {
    AnimTrack* track = getBodyAnimationTrack(actor->body, 0);
    s32 reached = (track->time / 2 >> 12) >= 3;
    if (track->marks & MARK_KEY) {
        reached = track->marks & MARK_PASSED;
        track->marks &= ~MARK_PASSED;
    }
    if (!(track->marks & MARK_ENDED)) return reached;
    track->marks &= ~MARK_ENDED;
    s32 fall = findBodyAnimationByKind(actor->body, FALL_ANIMATION);
    if (fall) actor->animNext = fall;
    return 1;
}

s32 updateActorJump(Actor* actor, s32 animation, s32 speed, s32 lift) {
    if (!(actor->flags & ACTOR_JUMPING)) {
        actor->animNext = animation;
        actor->flags |= ACTOR_JUMPING;
        accelerate(actor, actor->lean.y, speed ? speed : actor->speed);
    }
    if (!(actor->flags & ACTOR_FALLING)) {
        if (actor->anim == animation && jumpApex(actor)) actor->flags |= ACTOR_FALLING;
        else actor->v.z += (lift * 4096) / (actor->weight * 12);
    }
    s32 landed = updateActorFall(actor, 1);
    if (landed) actor->flags &= ~ACTOR_JUMPING;
    return landed;
}

s32 updateActorSidestep(Actor* actor, s32 animation, s32 speed) {
    actor->animNext = animation;
    if (actor->anim != actor->animNext) return 0;
    AnimTrack* track = getBodyAnimationTrack(actor->body, 0);
    if (track->marks & MARK_ENDED) {
        track->marks &= ~MARK_ENDED;
        return 1;
    }
    actor->body->bumps = 1;
    if (!speed) speed = actor->speed;
    s32 offset = speed < 0 ? -QUARTER_TURN : QUARTER_TURN;
    accelerate(actor, actor->lean.y + offset, ABS(speed));
    if (actor->moves >= 2) actor->to.z = actor->at.z;
    return 0;
}

static s32 hostile(Actor* actor, Shot* shot) {
    s32 side = shot->body->side;
    return side && side != actor->what;
}

s32 checkActorHostileShotDistance(Actor* actor, s32 comparison, s32 range) {
    // >=, != and > apply to every hostile shot, including an empty list.
    s32 requireAll = comparison == 1 || comparison == 3 || comparison == 4;
    for (Shot* shot = activeShots; shot; shot = shot->next) {
        if (!hostile(actor, shot) || shot->what != BODY_SHOT) continue;
        s32 distance = SQUARE_DISTANCE(actor->at, shot->at);
        s32 match = compareActorScriptValues(distance, comparison, range * range) != 0;
        if (match != requireAll) return match;
    }
    return requireAll;
}

s32 checkActorViewCone(Actor* actor, s32 selector, s32 direction, s32 width) {
    enum { SHOT_SELECTOR = 4, WORLD_DIRECTION = 0x8000 };
    s32 center = BY_VALUE(direction) & ANGLE_MASK;
    if (!(BY_VALUE(direction) & WORLD_DIRECTION)) center += actor->angle;
    s32 arc = BY_VALUE(width);
    s32 limit = (arc ? arc : actor->sight) >> 1;
    s32 who = BY_VALUE(selector), bearing;
    if (who == SHOT_SELECTOR) {
        Shot* shot = activeShots;
        for (; shot; shot = shot->next) {
            if (!hostile(actor, shot)) continue;
            bearing = heading(&actor->at, &shot->at);
            s32 offset = computeShortestAngleDelta(bearing, center);
            if (ABS(offset) < limit) break;
        }
        if (!shot) return 0;
    } else {
        SVec at;
        if (who > SHOT_SELECTOR) --who;
        if (!targetFind(actor, who, &at)) return 0;
        bearing = heading(&actor->at, &at);
        s32 offset = computeShortestAngleDelta(bearing, center);
        if (ABS(offset) >= limit) return 0;
    }
    if (actor->bones[1]) {
        s32 turn = computeShortestAngleDelta(bearing, actor->angle);
        if (ABS(turn) < (actor->sight >> 1))
            setBoneRotationOffsetY(actor->body, actor->bones[1], -turn);
    }
    return 1;
}

s32 hasActorLineOfSight(Actor* actor, s32 selector) {
    SVec target;
    if (!resolveActorTarget(actor, &target, selector)) return 0;
    SVec eye = {actor->at.x, actor->at.y, actor->at.z + 128};
    target.z += 128;
    return !traceSegmentAgainstAllFaces(&eye, &target);
}

enum {
    TANK_SPAWN = 8, FIRST_CUSTOM_SHOT = 8, HELD_SHOT = 4,
    THROW_BONE = 3, LEFT_GUN = 26, RIGHT_GUN = 27, CANNON = 28, MUZZLE = 30
};

static s32 withinAim(Actor* actor, s32 offset, s32 width) {
    return ABS(offset) <= (actor->sight >> 1) && (width <= 0 || ABS(offset) <= width);
}

static s32 faceTarget(Actor* actor, SVec* target, SVec* angles, s32 width) {
    s32 yaw = heading(&actor->at, target);
    s32 offset = computeShortestAngleDelta(yaw, actor->lean.y);
    if (ABS(offset) > 512) actor->angleTo = yaw;
    if (!withinAim(actor, offset, width)) return 0;
    s32 pitch = ABS(target->z - actor->at.z) > 64 ? elevation(&actor->at, target) : 0;
    if (actor->bones[0] && !(actor->flags & ACTOR_STIFF)) {
        if (actor->turnSpeed > 0 && ABS(offset) > 341) {
            offset = offset < 0 ? -341 : 341;
            actor->angleTo = yaw + offset;
        }
        setBoneRotationOffsetY(actor->body, actor->bones[0], -offset);
        setBoneRotationOffsetX(actor->body, actor->bones[0], -computeShortestAngleDelta(pitch, actor->lean.x));
    } else {
        actor->angleTo = yaw;
    }
    *angles = (SVec){pitch, yaw, 0};
    return 1;
}

static s32 spread(s32 scale) {
    return (rand() & 4095) * scale >> 12;
}

static void assignShotTarget(Actor* shooter, Shot* shot) {
    if (!shot) return;
    shot->body->unk80 = shooter->number;
    setBodyTarget(shot->body, shooter->target);
}

static void twinGuns(Actor* actor, s32 kind, SVec* target, SVec* angles, s32 firing, s32 side) {
    // Both mounts track continuously. Only the first shot occupies actor->shot.
    for (s32 gun = RIGHT_GUN; gun >= LEFT_GUN; --gun) {
        SVec origin;
        aimActorBoneAtPoint(actor, angles, &origin, target, 0, gun);
        if (!firing) continue;
        s16 pitch = angles->x + 34 - spread(68);
        s32 drift = spread(34);
        s16 yaw = angles->y + (gun == RIGHT_GUN ? -drift : drift);
        Shot* shot = fireShot(kind, &origin, pitch, yaw, side);
        if (gun == RIGHT_GUN) actor->shot = shot;
        assignShotTarget(actor, shot);
    }
}

// Scripted tanks resolve the gun bone here; free-moving turrets supply
// the muzzle from their displayed pose. Legacy frames already timed and
// aimed the shot in the turret controller and must consume no randoms.
Shot* fireTankCannon(Actor* actor, SVec* origin, s32 pitch, s32 yaw, int legacy) {
    if (!legacy) {
        if ((u32)actor->time < 3 * 4096) return NULL;
        pitch += 56 - spread(113);
        yaw += 22 - spread(45);
    }
    Shot* shot = fireShot(SHOT_TANK, origin, (s16)pitch, (s16)yaw, actor->what);
    if (shot || !legacy) actor->shot = shot;
    assignShotTarget(actor, shot);
    if (!legacy) actor->time = 0;
    return shot;
}

static void tankCannon(Actor* actor, SVec* target, s32 yaw, s32 gun) {
    SVec pivot;
    s32 pitch = 0;
    if (actor->bones[0]) {
        getBoneBoundingSphere(actor->body, actor->bones[0], &pivot);
        yaw = heading(&pivot, target);
        setBoneRotationOffsetY(actor->body, actor->bones[0], -computeShortestAngleDelta(yaw, actor->lean.y));
    } else {
        actor->angleTo = yaw;
    }
    if (actor->bones[1] > 0) {
        getBoneBoundingSphere(actor->body, actor->bones[1], &pivot);
        if (ABS(target->z - pivot.z) > 64) {
            pitch = elevation(&pivot, target);
            s32 tilt = computeShortestAngleDelta(pitch, actor->lean.x);
            if (tilt > 193) tilt = 193;
            if (tilt < -91) tilt = -91;
            setBoneRotationOffsetX(actor->body, actor->bones[1], -tilt);
        }
    }
    SVec origin;
    getActorBonePosition(actor, &origin, gun, CANNON);
    fireTankCannon(actor, &origin, pitch, yaw, 0);
}

static s32 shotKind(Actor* actor, s32 kind) {
    return kind < FIRST_CUSTOM_SHOT ? kind : actor->spawn->shots[kind - FIRST_CUSTOM_SHOT];
}

static void tankWeapons(Actor* actor, s32 kind, s32 width, s32 selector) {
    if (nativeTankControls(actor)) return;
    kind = shotKind(actor, kind);
    s32 gun = actor->bones[2];
    SVec target;
    if (!resolveActorTarget(actor, &target, selector)) return;
    s32 yaw = heading(&actor->at, &target);
    s32 offset = computeShortestAngleDelta(yaw, actor->lean.y);
    if (kind == SHOT_TANK) {
        if (withinAim(actor, offset, width & ANGLE_MASK)) tankCannon(actor, &target, yaw, gun);
        return;
    }
    actor->angleTo = yaw;
    if (!withinAim(actor, offset, width * 4096)) return;
    SVec angles = {0, yaw, 0};
    s32 firing = (u32)actor->time >= 1229;
    if (firing) actor->time = 0;
    twinGuns(actor, kind, &target, &angles, firing, actor->what);
}

static s32 firingFrame(s32 kind, u32 elapsed, AnimTrack* track) {
    // A negative post-shot delay is interpreted as a large unsigned time.
    if (kind == 3 && elapsed >= 205) return 1;
    if (elapsed < 1228) return 0;
    if (track->marks & MARK_KEY) return track->marks & MARK_PASSED;
    s32 key = track->time / 2 >> 12;
    return key == 0 ? elapsed >= 2457 : key == 2;
}

static s32 weaponBone(Actor* actor, s32 kind, SVec* target, SVec* angles) {
    switch (kind) {
    case 5:
    case SHOT_BALL:
    case SHOT_THERMAL:
        angles->x += SquareRoot0(SQUARE_DISTANCE(actor->at, (*target))) * 8192;
        return actor->bones[3];
    case SHOT_EVIL_FORCE:
    case 24:
        return findBodyBoneByKind(actor->body, THROW_BONE);
    default:
        return actor->bones[2];
    }
}

void aimAndFireActorWeapon(Actor* actor, s32 kind, s32 width, s32 selector, s32 animation) {
    width = BY_VALUE(width);
    if (actor->spawn->what == TANK_SPAWN) {
        tankWeapons(actor, kind, width, selector);
        return;
    }
    SVec target, angles, origin = {0};
    if (!resolveActorTarget(actor, &target, selector) ||
        !faceTarget(actor, &target, &angles, width & ANGLE_MASK)) return;
    squadAimed(actor);
    if (actor->animNext != animation) {
        actor->animNext = animation;
        return;
    }
    s32 side = (actor->flags & ACTOR_SHOCK) ? 3 : actor->what;
    AnimTrack* track = getBodyAnimationTrack(actor->body, 0);
    // The script opcode selects paired guns before any spawn-specific remap.
    if (kind == SHOT_DEST) {
        s32 firing = track->marks & MARK_KEY ? track->marks & MARK_PASSED : (track->time / 2 >> 12) == 3;
        track->marks &= ~MARK_PASSED;
        twinGuns(actor, kind, &target, &angles, firing, side);
        return;
    }
    kind = shotKind(actor, kind);
    if (kind == HELD_SHOT) {
        if (actor->shot) {
            aimActorBoneAtPoint(actor, &angles, &origin, &target, actor->bones[2], MUZZLE);
        } else {
            actor->shot = fireShot(kind, &origin, angles.x, angles.y, side);
            assignShotTarget(actor, actor->shot);
        }
        return;
    }
    s32 firing = firingFrame(kind, actor->time, track);
    s32 bone = weaponBone(actor, kind, &target, &angles);
    aimActorBoneAtPoint(actor, &angles, &origin, &target, bone, MUZZLE);
    if (!firing) return;
    getBodyAnimationTrack(actor->body, 0)->marks &= ~MARK_PASSED;
    if (kind != SHOT_FORCE && kind != 24) {
        angles.x -= spread(113);
        if (kind != SHOT_STAKE) angles.x += 56;
        angles.y += 56 - spread(113);
    }
    actor->shot = fireShot(kind, &origin, angles.x, angles.y, side);
    if (kind != SHOT_EVIL_FORCE) assignShotTarget(actor, actor->shot);
    actor->time = -spread(actor->spawn->unk1A);
}

void clearActorMeleeHitbox(Actor* actor) {
    Body* body = actor->body;
    body->part = body->partWhat = body->reach = body->weapon = 0;
}

s32 updateActorMeleeStrike(Actor* actor, s32 selector, s32 animation, s32 weapon, s32 bone) {
    SVec target, angles;
    if (actor->time < actor->pause || !resolveActorTarget(actor, &target, selector) ||
        !faceTarget(actor, &target, &angles, 0)) return 0;
    setBodyTarget(actor->body, actor->target);
    if (actor->frames < 2 || actor->animNext != animation) {
        actor->animNext = animation;
        return 0;
    }
    Body* body = actor->body;
    AnimTrack* track = getBodyAnimationTrack(body, 0);
    if (track->marks & MARK_ENDED) {
        track->marks &= ~MARK_ENDED;
        clearActorMeleeHitbox(actor);
        actor->time = 0;
        return 1;
    }
    if ((track->marks & (MARK_KEY | MARK_PASSED)) == MARK_KEY) {
        clearActorMeleeHitbox(actor);
    } else {
        body->part = bone;
        body->partWhat = weapon >= 20 ? TOUCH_BLOW_2 : TOUCH_BLOW;
        body->weapon = weapon + 41;
        body->reach = 0;
    }
    return 0;
}

static void startDefense(Actor* actor, s32 animation) {
    if (animation > actor->body->kind->animCount) {
        selectActorForDebug(actor);
        animation = 0;
    }
    playBodyOverlayAnimation(actor->body, animation, 4);
    actor->flags |= ACTOR_DEFENDS;
}

static s32 blockDirection(Actor* actor, s32 offset) {
    if (offset >= 342) setBoneRotationOffsetY(actor->body, actor->bones[0], offset - 227);
    if (offset < -341) setBoneRotationOffsetY(actor->body, actor->bones[0], offset + 227);
    if (offset >= 228) return 0;
    if (offset > 56) return 1;
    if (offset > -56) return 2;
    return offset < -170 ? 4 : 3;
}

s32 defendActorAgainstShot(Actor* actor, s32 animation) {
    enum { NEARBY = 1, AIMED = 3 };
    Body* threat = findNearestMatchingBody(actor->body, 0, actor->angle, HALF_TURN, 0xF00, AIMED);
    if (!threat)
        threat = findNearestMatchingBody(actor->body, BODY_SHOT, actor->angle, QUARTER_TURN, 0x200, NEARBY);
    if (!threat) return 0;
    s32 angle, offset;
    if (prepareActorSaberBlock(actor, threat, &angle, &offset)) return 1;
    s32 behind = ABS(offset) > QUARTER_TURN;
    if (behind) {
        actor->angleTo = angle;
    } else if (ABS(offset) != 56) {
        // Exactly +/-56 uses the base animation and consumes no random draw.
        animation += blockDirection(actor, offset);
        if ((rand() & 4095) > 2048) animation += 5;
    }
    startDefense(actor, animation);
    return !behind;
}

s32 defendActorAgainstStrike(Actor* actor, s32 width, s32 selector, s32 animation) {
    width = BY_VALUE(width) & ANGLE_MASK;
    if (!width) width = QUARTER_TURN;
    SVec target;
    if (!resolveActorTarget(actor, &target, selector)) return 0;
    s32 angle = heading(&actor->at, &target);
    s32 offset = computeShortestAngleDelta(angle, actor->lean.y);
    if (ABS(offset) > width || !actor->target->unk3C) return 0;
    Body* attacker = actor->target;
    if (prepareActorSaberBlock(actor, attacker, &angle, &offset)) return 1;
    startDefense(actor, animation + (rand() & 1) + attacker->unk3C - 1);
    if (ABS(offset) > 682) actor->angleTo = angle;
    return 1;
}

void finishActorDefenseIfReady(Actor* actor) {
    if (!(getBodyAnimationTrack(actor->body, 1)->marks & MARK_ENDED) && !actor->unk11C) return;
    setBoneRotationOffsetY(actor->body, actor->bones[0], 0);
    clearActorMeleeHitbox(actor);
    getBodyAnimationTrack(actor->body, 1)->marks &= ~MARK_ENDED;
    actor->flags &= ~ACTOR_DEFENDS;
}

void playActorSaberBlockEffects(Actor* actor, s32 impact) {
    static SVec contact; // the sound channel retains the coordinates
    if (D_8009A9A0->time < D_800B77F0) return;
    D_800B77F0 = D_8009A9A0->time + 819;
    s32 sound = impact == 1 ? 0x8131 : impact == 2 ? 0x812E : 0x8128;
    getBoneBoundingSphere(actor->body, actor->bones[2], &contact);
    setCustomSoundParameter(3, 0xA00);
    setCustomSoundParameter(0, 255);
    playCustomSoundEffect(0, sound + (u32)rand() % 3, NULL, &contact.x, 0x1826);
    spawnImpactEffectAtCoords(0, contact.x, contact.y, contact.z, 1);
}
