#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"
#include "shot.h"
#include "player.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerAttackAndJumpTimers);
#else
/* how long the attack and the jump button are held, and were */
void updatePlayerAttackAndJumpTimers(void) {
    Player* p = D_8007A7A8;
    if (D_80086814 & ACTION_ATTACK) {
        p->unk150 = 0;
        p->attackHeld = 0;
        p->attackHolds += p->time;
    } else {
        p->strikeAt.x = 0;
        p->strikeAt.y = 0;
        p->strikeAt.z = 0;
        if (p->attackHolds != 0) {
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
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerForceAndSaber);
#else
void setPlayerForceMeter(s32 force);
void updatePlayerSaberExtension(void);
void emitPlayerSaberLight(void);
/* a Jedi's: the Force comes back in 4 seconds; the lightsaber */
void updatePlayerForceAndSaber(void) {
    Player* p = D_8007A7A8;
    if (IS_JEDI(p)) {
        if (p->force < 4096) {
            p->force += p->time * 4096 / 0x4000;
            if (p->force > 4096) {
                p->force = 4096;
            }
            setPlayerForceMeter((s8)(p->force * 100 >> 12));
        }
        updatePlayerSaberExtension();
        emitPlayerSaberLight();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerAimPitch);
#else
s32 setBoneRotationOffsetX(Body* b, u32 bone, s32 angle); /* a bone is turned up or down */
/* he aims up or down, and not any more a while later */
void updatePlayerAimPitch(void) {
    Player* p = D_8007A7A8;
    if (p->aimTime > 0) {
        p->aimTime -= 102;
    } else {
        p->aimTo = 0;
    }
    if (p->aim != p->aimTo) {
        if (p->aim < p->aimTo) {
            p->aim += p->time * 0x28000 >> 12;
            if (p->aim > p->aimTo) {
                p->aim = p->aimTo;
            }
        } else if (p->aim > p->aimTo) {
            p->aim -= p->time * 0x28000 >> 12;
            if (p->aim < p->aimTo) {
                p->aim = p->aimTo;
            }
        }
        setBoneRotationOffsetX(p->body, p->backBone, p->aim);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", initPlayerSaberBlade);
#else
/* These do nothing (main.c). They must have drawn the blade, and the light it leaves behind it. */
void bladeShapeUpdateHook(Body* b, s32 bone, Blade* blade);
void bladeShapeInitHook(Body* b, s32 bone, Blade* blade);
void bladeTrailResetHook(Body* b);
void setPlayerSaberBladeLength(s32 out);
/* the lightsaber at the start: it is off */
void initPlayerSaberBlade(void) {
    Player* p = D_8007A7A8;
    bladeTrailResetHook(p->body);
    p->body->part = p->bladeBone;
    bladeShapeInitHook(p->body, p->bladeBone, &p->blade);
    p->bladeWay[0].x = p->blade.tip[0].x - p->blade.foot[0].x;
    p->bladeWay[0].y = p->blade.tip[0].y - p->blade.foot[0].y;
    p->bladeWay[0].z = p->blade.tip[0].z - p->blade.foot[0].z;
    p->bladeWay[1].x = p->blade.tip[1].x - p->blade.foot[1].x;
    p->bladeWay[1].y = p->blade.tip[1].y - p->blade.foot[1].y;
    p->bladeWay[1].z = p->blade.tip[1].z - p->blade.foot[1].z;
    p->bladeOut = 0;
    setPlayerSaberBladeLength(0);
}
#endif

void playerSaberInitHookNoOp(void) {
}

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerSaberExtension);
#else
/* the blade comes out in half a second, or goes in (faster) before he takes something else */
void updatePlayerSaberExtension(void) {
    Player* p = D_8007A7A8;
    if (p->weapon == WEAPON_SABER && p->bladeOut != 4096) {
        p->bladeOut += (u32)(p->time * 0x2000) >> 12;
        if (p->bladeOut > 4096) {
            p->bladeOut = 4096;
        }
        setPlayerSaberBladeLength(p->bladeOut);
    }
    if (p->nextWeapon != WEAPON_SABER && p->bladeOut != 0) {
        p->bladeOut -= p->time * 0xA000 >> 12;
        if (p->bladeOut < 0) {
            p->bladeOut = 0;
        }
        setPlayerSaberBladeLength(p->bladeOut);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", emitPlayerSaberLight);
#else
s32 getBoneBoundingSphere(Body* b, s32 bone, SVec* at);                 /* where a bone is */
void addWorldLight(SVec* at, u32 color, s32 bright, s32 time); /* a light in the world */
/* the light it gives: blue, or green */
void emitPlayerSaberLight(void) {
    Player* p = D_8007A7A8;
    SVec at;
    if (p->weapon == WEAPON_SABER) {
        getBoneBoundingSphere(p->body, p->bladeBone, &at);
        addWorldLight(&at, p->who == OBI_WAN ? 0x80 : 0x4000, p->bladeLight, 0);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", setPlayerSaberBladeLength);
#else
/* the blade, so far out (0..4096) */
void setPlayerSaberBladeLength(s32 out) {
    Player* p = D_8007A7A8;
    Blade now = p->blade;
    now.tip[0].x = now.foot[0].x + (out * p->bladeWay[0].x >> 12);
    now.tip[0].y = now.foot[0].y + (out * p->bladeWay[0].y >> 12);
    now.tip[0].z = now.foot[0].z + (out * p->bladeWay[0].z >> 12);
    now.tip[1].x = now.foot[1].x + (out * p->bladeWay[1].x >> 12);
    now.tip[1].y = now.foot[1].y + (out * p->bladeWay[1].y >> 12);
    now.tip[1].z = now.foot[1].z + (out * p->bladeWay[1].z >> 12);
    p->bladeLight = out;
    p->unk1D0 = out * 384 >> 12;
    bladeShapeUpdateHook(p->body, p->bladeBone, &now);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", restorePlayerWeaponVisibility);
#else
s32 findBodyBoneByKind(Body* b, s32 kind); /* the bone of a kind */
s32 disableChildBones(Body* b, u32 bone); /* what hangs on a bone is hidden, */
s32 enableBodyBone(Body* b, u32 bone); /* and this is to be seen */
/* what he has in his hand is to be seen, and nothing else (after a saved game was loaded) */
void restorePlayerWeaponVisibility(void) {
    Player* p = D_8007A7A8;
    disableChildBones(p->body, p->handBone);
    if (p->weapon != 0) {
        enableBodyBone(p->body, findBodyBoneByKind(p->body, D_8007A258[p->weapon].bone));
    }
    if (IS_JEDI(p)) {
        setPlayerSaberBladeLength(p->bladeOut);
        playerSaberInitHookNoOp();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", handlePlayerMovementStick);
#else
s32 readStickAxis(s32 axis);                    /* how far the stick is to the left, up: -4064..4096 */
s32 setBoneRotationOffsetY(Body* b, u32 bone, s32 angle); /* a bone is turned to a side */
#define STICK_X 1
#define STICK_Y 2
#define STICK_NEAR 409  /* less than that is nothing, */
#define STICK_FAR 3277  /* and as much more all he can */
/* The stick: he goes, and turns. The longer it is all the way to a side the faster he turns, and he looks there. */
void handlePlayerMovementStick(void) {
    Player* p = D_8007A7A8;
    s32 x, y;
    p->stick = 0;
    p->gain = 0;
    y = readStickAxis(STICK_Y);
    if (y != 0) {
        p->gain = y * (p->frames * 153 >> 12) >> 12;
        if (y > 0) {
            p->stick |= STICK_FORWARD;
        } else if (y < 0) {
            p->stick |= STICK_BACK;
        }
    }
    x = readStickAxis(STICK_X);
    if (x < -STICK_NEAR || x > STICK_NEAR) {
        x = x >= 0 ? x - STICK_NEAR : x + STICK_NEAR;
        if (x < -STICK_FAR || x > STICK_FAR) {
            if (p->turnSpeed < 455) {
                p->turnSpeed += 22;
            }
            if (x != p->lastX) {
                p->turns = 0;
            }
            if (x > 0) {
                p->stick |= STICK_LEFT;
                p->leftTime += D_800B7780;
                p->rightTime = 0;
            } else if (x < 0) {
                p->stick |= STICK_RIGHT;
                p->rightTime += D_800B7780;
                p->leftTime = 0;
            }
            p->turns += x * p->turnSpeed >> 12;
        } else {
            p->leftTime = 0;
            p->rightTime = 0;
            p->turns = x * 1706 >> 12;
            p->turnSpeed = ABS(p->turns);
        }
        p->lastX = x;
    } else {
        p->leftTime = 0;
        p->rightTime = 0;
        p->turnSpeed = 113;
        p->turns = 0;
    }
    if (p->turns < -1706) {
        p->turns = -1706;
    }
    if (p->turns > 1706) {
        p->turns = 1706;
    }
    setBoneRotationOffsetY(p->body, p->backBone, p->turns * 341 >> 12);
    setBoneRotationOffsetY(p->body, p->headBone, p->turns * 409 >> 12);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", handlePlayerSwimStick);
#else
AnimTrack* getBodyAnimationTrack(Body* b, s32 second); /* the track its animation is on (second: that of `action`) */
/* the same when he swims: he gets faster at the beginning of a stroke, the more the later */
void handlePlayerSwimStick(void) {
    Player* p = D_8007A7A8;
    s32 x, y;
    p->gain = 0;
    p->stick = 0;
    y = readStickAxis(STICK_Y);
    if (y != 0) {
        s32 key = getBodyAnimationTrack(p->body, 0)->time / 2 >> 12;
        if (key < 70) {
            p->gain = p->frames * 5 * (key / 4) >> 12;
            p->gain = p->gain * y >> 12;
        }
        if (y > 0) {
            p->stick |= STICK_FORWARD;
        } else if (y < 0) {
            p->stick |= STICK_BACK;
        }
    }
    x = readStickAxis(STICK_X);
    if (x < -STICK_NEAR || x > STICK_NEAR) {
        x = x >= 0 ? x - STICK_NEAR : x + STICK_NEAR;
        if (x < -STICK_FAR || x > STICK_FAR) {
            if (x > 0) {
                p->stick |= STICK_RIGHT;
            } else if (x < 0) {
                p->stick |= STICK_LEFT;
            }
            p->turns += x * 91 >> 12;
        } else {
            p->turns = x * 1706 >> 12;
        }
    } else {
        p->turns = 0;
    }
    if (p->turns < -455) {
        p->turns = -455;
    }
    if (p->turns > 455) {
        p->turns = 455;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", computePlayerMovementStep);
#else
s32 acceleratePlayerSpeedWithinLimits(s32 speed, s32 gain, s32 most, s32 mostBack, s32 less);
s32 decayPlayerSpeed(s32 speed, s32 less);
s32 normalizeVectorAndGetLength(s32 x, s32 y, s32 z, SVec* to); /* the same direction, 4096 long; how long it was */
/* his way in this frame: his own (slower in a turn), what a blow has left, what the ground does */
void computePlayerMovementStep(void) {
    Player* p = D_8007A7A8;
    s32 less = 0xAA000 / p->frames;
    s32 sine, cosine;
    if (p->state == STATE_SWIM && (p->anim < 64 || p->anim > 65)) {
        less /= 8;
    }
    if (p->gain != 0) {
        p->speed = acceleratePlayerSpeedWithinLimits(p->speed, p->gain, p->most, p->mostBack, less);
    } else {
        p->speed = decayPlayerSpeed(p->speed, less);
    }
    p->around += p->turns * p->time >> 12;
    p->around &= 0xFFF;
    sine = lookupFixedSine(p->around);
    cosine = lookupFixedCosine(p->around);
    p->ahead.x = -sine;
    p->ahead.y = cosine;
    if (p->state == STATE_SIDLE) {
        p->step.x = p->jump.x * p->time >> 12;
        p->step.y = p->jump.y * p->time >> 12;
    } else {
        s32 share, speed;
        if (ABS(p->turns) < 455) {
            share = 4096;
        } else if (ABS(p->turns) < 910) {
            share = 3891;
        } else if (ABS(p->turns) < 1137) {
            share = 3686;
        } else {
            share = 3522;
        }
        speed = p->speed * share >> 12;
        p->step.x = (p->time * speed >> 12) * -sine >> 12;
        p->step.y = (p->time * speed >> 12) * cosine >> 12;
    }
    if (p->pushed.x != 0) {
        p->step.x += p->time * p->pushed.x >> 12;
        p->pushed.x = decayPlayerSpeed(p->pushed.x, less);
    }
    if (p->pushed.y != 0) {
        p->step.y += p->time * p->pushed.y >> 12;
        p->pushed.y = decayPlayerSpeed(p->pushed.y, less);
    }
    p->step.x += p->carried.x;
    p->step.y += p->carried.y;
    p->to.x = p->at.x + p->step.x;
    p->to.y = p->at.y + p->step.y;
    p->to.z = p->at.z + p->step.z;
    p->way.x = p->step.x;
    p->way.y = p->step.y;
    p->way.z = p->step.z;
    normalizeVectorAndGetLength(p->way.x, p->way.y, p->way.z, &p->way);
    p->carried.z = 0;
    p->carried.y = 0;
    p->carried.x = 0;
    p->moves = 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", setPlayerSpeedLimits);
#else
/* how fast he can be */
void setPlayerSpeedLimits(s32 most, s32 mostBack) {
    Player* p = D_8007A7A8;
    p->most = most;
    p->mostBack = mostBack;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", applyPlayerSlopeMotion);
#else
void beginPlayerSlopeSlide(void);
/* the ground is steep: it takes him with it, or he slides down */
void applyPlayerSlopeMotion(void) {
    Player* p = D_8007A7A8;
    FaceHit* under = &p->hero.under;
    if (under->face != 0 && (FACE_FLAGS(under->face) & FACE_SLIDES)) {
        SVec normal;
        s32 much;
        normal.x = under->normal.x;
        normal.y = under->normal.y;
        normal.z = under->normal.z;
        much = (p->at.z * 2 + under->distance) & 0xFF;
        if (much > 128) {
            beginPlayerSlopeSlide();
        } else {
            s32 x = (normal.x * 7 >> 4) * much >> 8;
            s32 y = (normal.y * 7 >> 4) * much >> 8;
            if (much > 12) {
                p->carried.x = x * p->time >> 12;
                p->carried.y = y * p->time >> 12;
            }
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", applyPlayerGroundMotion);
#else
s32 smoothTowardTarget(s32 k, s32 v, s32 to); /* V on its way to TO: k / 4096 of what is still between them stays */
/* the ground moves: he goes with it, soon as fast */
void applyPlayerGroundMotion(void) {
    Player* p = D_8007A7A8;
    FaceHit* under = &p->hero.under;
    if (under->face != 0 && (FACE_FLAGS(under->face) & FACE_BELT)) {
        Face* face = ADDR24(under->face);
        s32 angle = face->direction << 4;
        s32 speed = face->speed << 8;
        s32 sine = lookupFixedSine(angle);
        s32 cosine = lookupFixedCosine(angle);
        s32 x, y;
        speed = p->time * speed >> 12;
        x = -sine * speed >> 12;
        y = cosine * speed >> 12;
        p->belt.x = smoothTowardTarget(819, p->belt.x, x);
        p->belt.y = smoothTowardTarget(819, p->belt.y, y);
        p->carried.x = p->time * p->belt.x >> 12;
        p->carried.y = p->time * p->belt.y >> 12;
    } else {
        p->belt.z = 0;
        p->belt.y = 0;
        p->belt.x = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", easePlayerSpeedLimits);
#else
/* how fast he can be, on its way there: by that much at a time */
void easePlayerSpeedLimits(s32 most, s32 mostBack, s32 by) {
    Player* p = D_8007A7A8;
    if (most == p->most && mostBack == p->mostBack) {
        return;
    }
    if (most < p->most) {
        p->most -= by;
        if (p->most < most) {
            p->most = most;
        }
    } else if (most > p->most) {
        p->most += by;
        if (p->most > most) {
            p->most = most;
        }
    }
    if (mostBack < p->mostBack) {
        p->mostBack -= by;
        if (p->mostBack < mostBack) {
            p->mostBack = mostBack;
        }
    } else if (mostBack > p->mostBack) {
        p->mostBack += by;
        if (p->mostBack > mostBack) {
            p->mostBack = mostBack;
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", acceleratePlayerSpeedWithinLimits);
#else
/* a speed and what it gains in a frame, not more than he can. The other way he stops sooner; if it is too much already
 * it gets less. */
s32 acceleratePlayerSpeedWithinLimits(s32 speed, s32 gain, s32 most, s32 mostBack, s32 less) {
    if ((speed > 0 && gain < 0) || (speed < 0 && gain > 0)) {
        speed = decayPlayerSpeed(speed, less);
    }
    if (speed > 0) {
        if (speed > most) {
            return decayPlayerSpeed(speed, less / 4);
        }
        speed += gain;
        if (speed > most) {
            return most;
        }
    } else if (speed < 0) {
        if (speed < -mostBack) {
            return decayPlayerSpeed(speed, less / 4);
        }
        speed += gain;
        if (speed < -mostBack) {
            return -mostBack;
        }
    } else {
        speed += gain;
    }
    return speed;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", decayPlayerSpeed);
#else
/* a speed gets less, down to 0 */
s32 decayPlayerSpeed(s32 speed, s32 less) {
    if (speed > 0) {
        speed -= less;
        if (speed < 0) {
            return 0;
        }
    } else if (speed < 0) {
        speed += less;
        if (speed > 0) {
            return 0;
        }
    }
    return speed;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", handlePlayerJumpSidestepAndUse);
#else
#define FIND_ANY 0   /* (findNearestMatchingBody's `how`: however far away, */
#define FIND_NEAR 1  /* up to `range`, */
#define FIND_AIMED 3 /* what is meant for `from`, */
#define FIND_4 4     /* who strikes; range: its square) */
#define BODY_ENEMY 2
#define BODY_GUN 4
/* the nearest body that is `what`, not further than `width` from the direction `angle` */
Body* findNearestMatchingBody(Body* from, s32 what, s32 angle, s32 width, s32 range, s32 how);
void bufferActivatePress(void); /* the button was pressed for nothing else: for three frames the others can see that */
s32 findUsableFaceAheadOfPlayer(void);
void beginPlayerButtonPress(void);
s32 findCrateAheadOfPlayer(void);
void beginPlayerCrateGrip(void);   /* he pushes a crate */
void beginPlayerJump(void);   /* he jumps, */
void beginPlayerJediJump(void);   /* as a Jedi does, */
void beginPlayerSidestepOrRoll(s32 anim); /* or aside */
void mountPlayerTripodGun(Body* gun);
/* the buttons to jump, step aside, and to use what is there: a gun, a button, a crate */
void handlePlayerJumpSidestepAndUse(void) {
    Player* p = D_8007A7A8;
    if (p->falls != FALLS_TOO_FAR) {
        if (D_80086814 & ACTION_SIDESTEP) {
            s32 x = readStickAxis(STICK_X);
            if (x != 0) {
                beginPlayerSidestepOrRoll(x > 0 ? 18 : 19);
            }
        }
        if (D_80086814 & ACTION_JUMP) {
            if (IS_JEDI(p)) {
                beginPlayerJediJump();
            } else {
                beginPlayerJump();
            }
        }
        if (D_80086814 & ACTION_USE) {
            if (p->gunWait <= 0) {
                Body* gun = findNearestMatchingBody(p->body, BODY_GUN, p->around, 227, 128, FIND_NEAR);
                if (gun != NULL) {
                    mountPlayerTripodGun(gun);
                    return;
                }
            }
            if (findUsableFaceAheadOfPlayer()) {
                beginPlayerButtonPress();
            } else if (findCrateAheadOfPlayer()) {
                beginPlayerCrateGrip();
            } else {
                bufferActivatePress();
            }
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", handlePlayerWeaponInput);
#else
extern struct { s32 health, force, weapon, firstWeapon, ammo[13]; } *D_800B2F10; /* what he has (hud.c's Status) */
void selectPlayerWeapon(s32 how, s32 weapon);
void equipPendingPlayerWeapon(void);
void beginPlayerWeaponFire(void);
void beginPlayerForcePush(void);
s32 tryBeginPlayerSaberAttack(void); /* he strikes with the lightsaber */
void beginPanakaUnarmedAttack(void); /* Panaka does, without a weapon */
#define TAKE_FIRST 0
#define TAKE_THIS 2
#define TAKE_NEXT 3
#define TAKE_LAST 4
/* the buttons for the weapons */
void handlePlayerWeaponInput(void) {
    Player* p = D_8007A7A8;
    if (p->falls != FALLS_TOO_FAR) {
#ifdef TPM_PORT
        if ((D_80086814 & ACTION_SCATTER) && p->weapon != WEAPON_SCATTER) {
            selectPlayerWeapon(TAKE_THIS, WEAPON_SCATTER);
            return;
        }
#endif
        if (D_80086814 & ACTION_LAST_WEAPON) {
            selectPlayerWeapon(TAKE_LAST, 0);
        }
        if (D_80086814 & ACTION_NEXT_WEAPON) {
            selectPlayerWeapon(TAKE_NEXT, 0);
        }
        if ((D_80086374 & ACTION_ATTACK) && p->state == STATE_STAND && p->weapon == WEAPON_SABER) {
            tryBeginPlayerSaberAttack();
        }
        if (D_80086814 & ACTION_ATTACK) {
            switch (p->weapon) {
            case 0:
                if (p->who == PANAKA) {
                    if (p->state == STATE_STAND) {
                        beginPanakaUnarmedAttack();
                    }
                } else {
                    s32 first = D_8007A748[p->who].weapon;
                    if (D_800B2F10->ammo[first] > 0) {
                        p->nextWeapon = first;
                        equipPendingPlayerWeapon();
                    }
                }
                break;
            case WEAPON_SABER:
                if (p->state == STATE_STAND) {
                    tryBeginPlayerSaberAttack();
                }
                break;
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
            case 9:
            case 10:
            case 11:
                if (p->wait <= 0) {
                    beginPlayerWeaponFire();
                }
                break;
            case 8:
#ifdef TPM_PORT
                if (p->wait <= 0 && D_800B2F10->ammo[WEAPON_SCATTER] > 0) {
                    beginPlayerWeaponFire();
                }
#endif
                break;
            }
        }
        if (IS_JEDI(p) && (D_80086814 & ACTION_FORCE)) {
            beginPlayerForcePush();
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", selectPlayerWeapon);
#else
s32 playBodyOverlayAnimation(Body* b, s32 n, s32 how); /* another animation at the same time, on a track of its own (ANIM_) */
void playNonPositionalSound(s32 id, s32 flags);      /* a sound */
#define ANIM_AT_ONCE 2
#define ANIM_BLENDS 4
#define SOUND_SABER_OFF 0x8137
#define SOUND_SABER_ON 0x8138
/* he takes another weapon: the first he had, the next or the last one he has something for, or this one (nothing if he
 * has it already) */
void selectPlayerWeapon(s32 how, s32 weapon) {
    Player* p = D_8007A7A8;
    s32 anim;
    if (p->action != NULL) {
        return;
    }
    if (how == TAKE_FIRST) {
        weapon = D_8007A748[p->who].weapon;
        if (D_800B2F10->ammo[weapon] < 0) {
            return;
        }
    } else if (how == TAKE_NEXT) {
        weapon = p->weapon;
        do {
            weapon++;
#ifdef TPM_PORT
            /* The shortcut must not change the order of the original weapons. */
            if (weapon == WEAPON_SCATTER) weapon++;
#endif
            if (weapon > 12) {
                weapon = 0;
            }
        } while (D_800B2F10->ammo[weapon] == 0 && weapon != 0);
    } else if (how == TAKE_LAST) {
        weapon = p->weapon;
        do {
            weapon--;
#ifdef TPM_PORT
            if (weapon == WEAPON_SCATTER) weapon--;
#endif
            if (weapon < 0) {
                weapon = 12;
            }
        } while (D_800B2F10->ammo[weapon] == 0 && weapon != 0);
    }
    if (p->weapon == weapon) {
        if (weapon == 0) {
            return;
        }
        weapon = 0;
    }
    p->nextWeapon = weapon;
    if (p->nextWeapon == WEAPON_SABER) {
        anim = 32;
    } else if (p->weapon == 0) {
        anim = 34;
    } else if (p->nextWeapon == 0) {
        anim = 35;
    } else {
        anim = 33;
    }
    playBodyOverlayAnimation(p->body, anim, ANIM_AT_ONCE);
    if (p->weapon == WEAPON_SABER) {
        playNonPositionalSound(SOUND_SABER_OFF, 0x200);
    } else if (p->nextWeapon == WEAPON_SABER) {
        playNonPositionalSound(SOUND_SABER_ON, 0x200);
    }
    p->action = FN(updatePlayerWeaponChange);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", equipPlayerWeaponImmediately);
#else
/* he has it at once */
void equipPlayerWeaponImmediately(s32 weapon) {
    D_8007A7A8->nextWeapon = weapon;
    equipPendingPlayerWeapon();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerWeaponChange);
#else
/* (action) "Change Weapon" */
void updatePlayerWeaponChange(void) {
    Player* p = D_8007A7A8;
    if (getBodyAnimationTrack(p->body, 1)->marks & MARK_PASSED) {
        getBodyAnimationTrack(p->body, 1)->marks &= ~MARK_PASSED;
        equipPendingPlayerWeapon();
        p->action = NULL;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", equipPendingPlayerWeapon);
#else
void restorePlayerHealth(s32 more);          /* more health; it is shown */
s32 switchBodyAnimationAtHalfPreviousKey(Body* b, s32 n);     /* another animation, at half the key the one before was at */
/* the next weapon is in his hand: it is to be seen, and he stands or walks as one does with it */
void equipPendingPlayerWeapon(void) {
    Player* p = D_8007A7A8;
    PlayerAnims* anims;
    u32 i;
    p->weapon = p->nextWeapon;
    restorePlayerHealth(0);
    disableChildBones(p->body, p->handBone);
    if (p->weapon != 0) {
        enableBodyBone(p->body, findBodyBoneByKind(p->body, D_8007A258[p->weapon].bone));
    }
    anims = D_8007A258[p->weapon].anims;
    switch (p->weapon) {
    case 2:
    case 3:
    case 4:
    case 9:
    case 10:
    case 11:
#ifdef TPM_PORT
    case WEAPON_SCATTER:
#endif
        playNonPositionalSound(0x8139, 0x200);
        break;
    case 5:
    case 6:
    case 7:
        playNonPositionalSound(0x813A, 0x200);
        break;
    }
    if (anims != p->anims) {
        for (i = 0; i < 6; i++) {
            if (p->body->anim == ((s32*)p->anims)[i]) {
                switchBodyAnimationAtHalfPreviousKey(p->body, ((s32*)anims)[i]);
                break;
            }
        }
        p->anims = anims;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", beginPlayerWeaponFire);
#else
void aimPlayerWeaponAtNearestEnemy(s32 how);
/* he shoots */
void beginPlayerWeaponFire(void) {
    Player* p = D_8007A7A8;
    if (p->action == NULL) {
        if (D_8007A258[p->weapon].aims != 0) {
            aimPlayerWeaponAtNearestEnemy(D_8007A258[p->weapon].aims);
        }
        playBodyOverlayAnimation(p->body, D_8007A258[p->weapon].shoots, ANIM_AT_ONCE);
        p->action = FN(updatePlayerWeaponFire);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", aimPlayerWeaponAtNearestEnemy);
#else
s32 ratan2(s32 y, s32 x);
s32 computeShortestAngleDelta(s32 from, s32 to); /* how far an angle is from another: -2048..2048 */
/* he aims at the enemy that is nearest in front of him, if he is not too far up or down: with 2 to the side, too */
void aimPlayerWeaponAtNearestEnemy(s32 how) {
    Player* p = D_8007A7A8;
    Body* enemy = findNearestMatchingBody(p->body, BODY_ENEMY, p->around, 182, FAR_AWAY, FIND_ANY);
    if (enemy != NULL) {
        SVec at, from;
        s32 x, y, z, angle;
        at.x = enemy->x;
        at.y = enemy->y;
        at.z = enemy->z;
        x = at.x - p->at.x;
        y = at.y - p->at.y;
        z = at.z - p->at.z - 140 + enemy->height / 2;
        /* (about how far it is) */
        x = ABS(x);
        y = ABS(y);
        if (x < y) {
            s32 less = x;
            x = y;
            y = less;
        }
        angle = computeShortestAngleDelta(ratan2(z, x + (y * 13 >> 5)), p->angles.x);
        if (ABS(angle) < 568) {
            p->aimTo = -angle;
            p->aimTime = 4096;
            if (how == 2) {
                getBoneBoundingSphere(p->body, findBodyBoneByKind(p->body, D_8007A258[p->weapon].bone), &from);
                angle = -computeShortestAngleDelta(ratan2(from.x - at.x, at.y - from.y), p->around);
                if (ABS(angle) < 45) {
                    p->aimAside = angle;
                    setBoneRotationOffsetY(p->body, p->backBone, p->aimAside);
                }
            }
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerWeaponFire);
#else
extern struct { s32 shots; } D_800B88A0; /* what is counted (menu2.c's Statistics) */
void spendWeaponAmmo(s32 weapon, s32 less);
/* (action) "Fire Weapon": the shot, when the animation is so far */
void updatePlayerWeaponFire(void) {
    Player* p = D_8007A7A8;
    if (getBodyAnimationTrack(p->body, 1)->marks & MARK_PASSED) {
        SVec at;
        getBodyAnimationTrack(p->body, 1)->marks &= ~MARK_PASSED;
        p->wait = D_8007A258[p->weapon].wait;
        getBoneBoundingSphere(p->body, findBodyBoneByKind(p->body, D_8007A258[p->weapon].bone), &at);
        if (p->weapon == 2 || p->weapon == 20) {
            p->wait += (rand() & 0xFFF) * 819 >> 12;
        }
        D_800B88A0.shots++;
#ifdef TPM_PORT
        if (p->weapon == WEAPON_SCATTER) {
            fireScatter(&at, p->aim, p->around + p->aimAside);
        } else
#endif
        {
            fireShot(D_8007A258[p->weapon].shot, &at, p->aim, (p->around + p->aimAside) & 0xFFF, BODY_PLAYER);
        }
        if (p->aimAside != 0) {
            setBoneRotationOffsetY(p->body, p->backBone, 0);
            p->aimAside = 0;
        }
        p->action = NULL;
        if (p->weapon != 9) {
            spendWeaponAmmo(p->weapon, 1);
            if (D_800B2F10->ammo[p->weapon] <= 0) {
                selectPlayerWeapon(TAKE_NEXT, 0);
            }
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", intersectSegmentsInXY);
#else
/* Do two lines cross, from a to b and from c to d (seen from above)? 0: no; 1: yes, there (on the second one, `cross`);
 * 2: they are parallel (cross: b) */
s32 intersectSegmentsInXY(SVec* a, SVec* b, SVec* c, SVec* d, SVec* cross) {
    SVec one, two, apart;
    s32 size, at;
    one.x = b->x - a->x;
    one.y = b->y - a->y;
    one.z = b->z - a->z;
    two.x = c->x - d->x;
    two.y = c->y - d->y;
    two.z = c->z - d->z;
    apart.x = a->x - c->x;
    apart.y = a->y - c->y;
    apart.z = a->z - c->z;
    size = (one.y * two.x >> 12) - (one.x * two.y >> 12);
    if (size == 0) {
        if (cross != NULL) {
            cross->x = b->x;
            cross->y = b->y;
            cross->z = b->z;
        }
        return 2;
    }
    at = (((two.y * apart.x >> 12) - (two.x * apart.y >> 12)) << 12) / size;
    if (at < 0 || at > 4096) {
        return 0;
    }
    at = (((one.x * apart.y >> 12) - (one.y * apart.x >> 12)) << 12) / size;
    if (at < 0 || at > 4096) {
        return 0;
    }
    if (cross != NULL) {
        one.x = d->x - c->x;
        one.y = d->y - c->y;
        one.z = d->z - c->z;
        cross->x = c->x + (one.x * at >> 12);
        cross->y = c->y + (one.y * at >> 12);
        cross->z = c->z + (one.z * at >> 12);
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", tryBeginPlayerShotBlock);
#else
s32 SquareRoot0(s32 n);
void meleeTrailStartHook(Body* b); /* (does nothing) */
void endPlayerMeleeStrike(void);    /* the blade does not hit any more */
#define BODY_BLADE 28        /* (Body.partWhat: it stops shots) */
/* A shot comes: he holds the blade where it will be. 1: he does; 0: none comes, an enemy is too near, or he cannot */
s32 tryBeginPlayerShotBlock(void) {
    Player* p = D_8007A7A8;
    Body* shot;
    SVec at, end, left, right, cross, way;
    s32 angle, x, y, chance, anim;
    s32 side = 0;
    if (p->action != NULL || p->state == STATE_JEDI_JUMP || p->shield > 0) {
        return 0;
    }
    if (findNearestMatchingBody(p->body, BODY_ENEMY, p->around, 0x400, 0x100, FIND_NEAR) != NULL) {
        return 0;
    }
    shot = findNearestMatchingBody(p->body, BODY_SHOT, p->around, 0x400, 0x500, FIND_NEAR);
    if (shot == NULL) {
        shot = findNearestMatchingBody(p->body, 0, p->around, 0x400, 0xF00, FIND_AIMED);
        if (shot == NULL) {
            return 0;
        }
    }
    at.x = shot->x;
    at.y = shot->y;
    at.z = shot->z;
    angle = -computeShortestAngleDelta(ratan2(p->at.x - at.x, at.y - p->at.y), p->around);
    p->body->part = p->bladeBone;
    p->body->reach = 64;
    p->body->partWhat = BODY_BLADE;
    meleeTrailStartHook(p->body);
    setBoneRotationOffsetY(p->body, p->backBone, 0);
    p->speed = 0;
    /* Where does its way cross a line to his left and right? (`end.z` is not set; nobody uses it, as they are never
     * parallel.) */
    way.x = lookupFixedSine(shot->angles.y);
    way.y = lookupFixedCosine(shot->angles.y);
    way.x = -way.x;
    x = way.x * 15 >> 3;
    y = way.y * 15 >> 3;
    end.x = at.x + x;
    end.y = at.y + y;
    left.x = p->at.x + y;
    left.y = p->at.y - x;
    left.z = 0;
    right.x = p->at.x - y;
    right.y = p->at.y + x;
    right.z = 0;
    if (intersectSegmentsInXY(&at, &end, &left, &right, &cross) != 0) {
        s32 off = SquareRoot0((left.x - cross.x) * (left.x - cross.x) + (left.y - cross.y) * (left.y - cross.y) +
                              (left.z - cross.z) * (left.z - cross.z)) - 0x1E00;
        if (ABS(off) > 20) {
            side = off < 0 ? 1 : -1;
            if (ABS(off) > 65) {
                side *= 2;
            }
        }
    }
    if (ABS(angle) > 0x400) {
        return 0;
    }
    if (angle > 341) {
        setBoneRotationOffsetY(p->body, p->backBone, angle - 227);
    } else if (angle < -341) {
        setBoneRotationOffsetY(p->body, p->backBone, angle + 227);
    }
    anim = 96;
    chance = rand() & 0xFFF;
    switch (side) {
    case 0:
        anim = chance <= 0x800 ? 98 : 103;
        break;
    case 1:
        anim = chance <= 0x800 ? 97 : 102;
        break;
    case -1:
        anim = chance <= 0x800 ? 99 : 104;
        break;
    case 2:
        anim = chance <= 0x800 ? 96 : 101;
        break;
    case -2:
        anim = chance <= 0x800 ? 100 : 105;
        break;
    }
    p->blocked = 0;
    playBodyOverlayAnimation(p->body, anim, ANIM_BLENDS);
    p->action = FN(updatePlayerShotBlock);
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerShotBlock);
#else
/* (action) "Block Shot": until the animation is over, or the shot has come */
void updatePlayerShotBlock(void) {
    Player* p = D_8007A7A8;
    if ((getBodyAnimationTrack(p->body, 1)->marks & MARK_ENDED) || p->blocked) {
        setBoneRotationOffsetY(p->body, p->backBone, 0);
        endPlayerMeleeStrike();
        p->action = NULL;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", tryBeginPlayerMeleeBlock);
#else
/* somebody strikes at him, right beside him (the distance is a square there): the same with his blade. 1: he does it */
s32 tryBeginPlayerMeleeBlock(void) {
    Player* p = D_8007A7A8;
    Body* enemy;
    s32 anim;
    if (p->action != NULL) {
        return 0;
    }
    s32 range = 0x180;
#ifdef TPM_PORT
    /* FIND_4 already compares squared distances. Without the square the
     * attacker must be less than 20 units away, inside the player. */
    extern int nativeMeleeGuard(void);
    int improved = nativeMeleeGuard();
    if (improved) range *= range;
#endif
    enemy = findNearestMatchingBody(p->body, 0, p->around, 0x400, range, FIND_4);
    if (enemy == NULL) {
        return 0;
    }
    switch (enemy->unk3C) {
    case 1:
        anim = 94;
        break;
    case 2:
        anim = 93;
        break;
    case 3:
        anim = 95;
        break;
    default:
        return 0;
    }
    playBodyOverlayAnimation(p->body, anim, ANIM_BLENDS);
    p->body->part = p->bladeBone;
    p->body->reach = 64;
    p->body->partWhat = BODY_BLADE;
    meleeTrailStartHook(p->body);
    p->action = FN(updatePlayerMeleeBlock);
#ifdef TPM_PORT
    /* A completed shot block leaves its contact flag set. */
    if (improved) p->blocked = 0;
#endif
    p->hits = 0;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerMeleeBlock);
#else
/* (action) "Block Attack" */
void updatePlayerMeleeBlock(void) {
    Player* p = D_8007A7A8;
    if ((getBodyAnimationTrack(p->body, 1)->marks & MARK_ENDED) || p->blocked) {
        endPlayerMeleeStrike();
        p->action = NULL;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", beginPlayerForcePush);
#else
/* he pushes with the Force, all that he has */
void beginPlayerForcePush(void) {
    Player* p = D_8007A7A8;
    if (p->action == NULL) {
        p->pushForce = p->force;
        p->force = 0;
        playBodyOverlayAnimation(p->body, 113, ANIM_BLENDS);
        p->action = FN(updatePlayerForcePush);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerForcePush);
#else
void setForceWaveSize(Shot* s, s32 size); /* (SHOT_FORCE) */
/* (action) "Force Push" */
void updatePlayerForcePush(void) {
    Player* p = D_8007A7A8;
    if (getBodyAnimationTrack(p->body, 1)->marks & MARK_PASSED) {
        SVec at;
        getBoneBoundingSphere(p->body, p->pushBone, &at);
        setForceWaveSize(fireShot(SHOT_FORCE, &at, 0, p->angles.y, 1), p->pushForce);
        getBodyAnimationTrack(p->body, 1)->marks &= ~MARK_PASSED;
    }
    if (getBodyAnimationTrack(p->body, 1)->marks & MARK_ENDED) {
        p->pushForce = 0;
        p->action = NULL;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", beginPlayerButtonPress);
#else
/* he pushes a button */
void beginPlayerButtonPress(void) {
    Player* p = D_8007A7A8;
    if (p->action == NULL) {
        playBodyOverlayAnimation(p->body, 36, ANIM_BLENDS);
        p->action = FN(updatePlayerButtonPress);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerButtonPress);
#else
void triggerPackedMoverList(s32 list); /* blocks of the level's are told */
/* (action) "Push Button" */
void updatePlayerButtonPress(void) {
    Player* p = D_8007A7A8;
    if (getBodyAnimationTrack(p->body, 1)->marks & MARK_ENDED) {
        p->action = NULL;
    } else if (getBodyAnimationTrack(p->body, 1)->marks & MARK_PASSED) {
        triggerPackedMoverList(p->button);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", tryBeginPlayerMidairAttack);
#else
/* the attack button in a Jedi's jump, or fall: he strikes with the lightsaber */
void tryBeginPlayerMidairAttack(void) {
    Player* p = D_8007A7A8;
    if (p->action == NULL && IS_JEDI(p) && p->weapon == WEAPON_SABER && (D_80086814 & ACTION_ATTACK)) {
        p->action = FN(updatePlayerMidairAttack);
        p->airStrike = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updatePlayerMidairAttack);
#else
s32 resolvePlayerStrikeAgainstLevel(void);                          /* does what he strikes with hit the level? */
void startPlayerMeleeStrike(s32 strike);                   /* a strike (D_8007A378) */
void stopBodyOverlayAnimation(Body* b, s32 time, s32 fades); /* `action`'s animation is over */
/* (action) "Midair Attack". airStrike 0: it is not known yet: 1: he strikes, if the button was not held for long; 2: he
 * lifts the blade as long as it is held, to strike when he is down (updatePlayerFallAndLanding) */
void updatePlayerMidairAttack(void) {
    Player* p = D_8007A7A8;
    switch (p->airStrike) {
    case 0:
        if ((u32)p->attackIdle < 614) {
            startPlayerMeleeStrike(24);
            p->airStrike = 1;
        } else if ((u32)p->attackHolds >= 820) {
            playBodyOverlayAnimation(p->body, 86, ANIM_BLENDS);
            p->airStrike = 2;
        }
        break;
    case 1:
        if (getBodyAnimationTrack(p->body, 1)->marks & MARK_ENDED) {
            endPlayerMeleeStrike();
            p->action = NULL;
            p->airStrike = 0;
        } else {
            resolvePlayerStrikeAgainstLevel();
        }
        break;
    case 2:
        if ((u32)p->attackIdle < 614 || (p->state != STATE_JEDI_JUMP && p->state != STATE_FALL)) {
            stopBodyOverlayAnimation(p->body, 0, 0);
            p->action = NULL;
            p->airStrike = 0;
        }
        break;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", commitPlayerBodyTransform);
#else
/* he is there: his place and angles are his body's (the last of a frame's functions) */
void commitPlayerBodyTransform(void) {
    Player* p = D_8007A7A8;
    if (p->moves) {
        p->at.x = p->to.x;
        p->at.y = p->to.y;
        p->at.z = p->to.z;
    }
    p->body->lastX = p->body->x;
    p->body->lastY = p->body->y;
    p->body->lastZ = p->body->z;
    p->body->x = p->at.x;
    p->body->y = p->at.y;
    p->body->z = p->at.z;
    p->body->lastAngles.x = p->body->angles.x;
    p->body->lastAngles.y = p->body->angles.y;
    p->body->lastAngles.z = p->body->angles.z;
    p->body->angles.x = p->angles.x;
    p->body->angles.y = p->angles.y;
    p->body->angles.z = p->angles.z;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", resolvePlayerGroundAndWater);
#else
s32 isPlayerInDeepWater(void);
void beginPlayerSwim(void); /* he swims, */
void beginPlayerFall(void); /* he falls */
/* his height: that of the ground. He falls if there is none, and swims if the water is deep. */
void resolvePlayerGroundAndWater(void) {
    Player* p = D_8007A7A8;
    FaceHit* under = &p->hero.under;
    if ((under->face != 0 && (FACE_FLAGS(under->face) & FACE_FALL)) || under->distance == FAR_AWAY ||
        under->size > 64) {
        p->up = 0;
        beginPlayerFall();
        return;
    }
    p->to.z += under->distance;
    p->hero.lit = isPlayerInDeepWater();
    if (p->hero.lit != 0) {
        beginPlayerSwim();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", resolvePlayerBodyCollisions);
#else
s32 resolveBodyMovementCollisions(Body* b, SVec* to); /* does it walk into others? */
void resolvePlayerGroundedWallCollisions(void);
/* others are in the way: he goes where they push him, if no wall is there */
void resolvePlayerBodyCollisions(void) {
    Player* p = D_8007A7A8;
    if (p->moves) {
        p->body->bumps = 1;
        if (resolveBodyMovementCollisions(p->body, &p->to)) {
            resolvePlayerGroundedWallCollisions();
        }
    }
    p->unk278 = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", resolvePlayerGroundedWallCollisions);
#else
/* The way from one place to another, `up` over the ground: the first face it comes nearer to than `radius` and that is
 * one of `kinds`; 0: none */
s32 findSphereSweepHitFace(SVec* from, SVec* to, s32 up, s32 radius, s32 kinds, s32 e, s32 f);
void copyLastHitNormal(SVec* unused, SVec* normal);                  /* that face's; */
s32 getLastHitCrateIndex(void);                                         /* whose it is: the crate's number; */
s32 slideAlongWall(SVec* from, SVec* to, s32 unused, s32 unused2); /* and the way along it (0: there is none) */
/* a jump of a fixed length: its animation, how fast up, forward */
void beginPlayerFixedJump(s32 anim, s32 up, s32 gravity, s32 speed, s32 around);
/* walls: he goes along them, or jumps back from some */
void resolvePlayerGroundedWallCollisions(void) {
    Player* p = D_8007A7A8;
    SVec before, way, normal;
    s32 wall;
    before.x = p->at.x;
    before.y = p->at.y;
    before.z = p->at.z;
    p->atWall = 0;
    if (!p->moves) {
        return;
    }
    if ((p->at.x - p->to.x) * (p->at.x - p->to.x) + (p->at.y - p->to.y) * (p->at.y - p->to.y) == 0) {
        return;
    }
    p->at.z = p->to.z;
    way.x = p->to.x - p->at.x;
    way.y = p->to.y - p->at.y;
    way.z = p->to.z - p->at.z;
    normalizeVectorAndGetLength(way.x, way.y, 0, &way);
    wall = findSphereSweepHitFace(&p->at, &p->to, 128, 65, 3, 2, 1);
    if (wall != 0) {
        s32 jumps = 0;
        if (FACE_FLAGS(wall) & FACE_JUMP) {
            s32 straight;
            copyLastHitNormal(&normal, &normal);
            straight = (p->ahead.x * normal.x >> 12) + (p->ahead.y * normal.y >> 12);
            if (ABS(straight) > 3686) {
                s32 around = p->around;
                if (p->stick & STICK_BACK) {
                    around += 0x800;
                }
                setPlayerSpeedLimits(0x200, 0x100);
                beginPlayerFixedJump(20, 0x500, 0x1400, 230, around);
                jumps = 1;
            }
        }
        if (!jumps && slideAlongWall(&p->at, &p->to, 0, 0) && findSphereSweepHitFace(&p->at, &p->to, 128, 65, 3, 2, 1)) {
            p->moves = 0;
            p->atWall = 1;
            p->at.x = before.x;
            p->at.y = before.y;
            p->at.z = before.z;
        }
    }
    if (!p->moves) {
        p->speed = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", resolvePlayerAirborneCollisions);
#else
void findGroundFaceAtPoint(SVec* at, FaceHit* hit);   /* what is under a place, or above */
s32 findLowCeilingClearance(SVec* at, s32 unused);      /* how far up is the lowest ceiling over it? 0: none, or far up */
/* the same in the air: he goes nowhere where he could not stand, or where the ceiling is low */
void resolvePlayerAirborneCollisions(void) {
    Player* p = D_8007A7A8;
    Hero there;
    s32 up;
    if (!p->moves || p->falls == FALLS_TOO_FAR || (p->step.x == 0 && p->step.y == 0)) {
        return;
    }
    there = p->hero;
    findGroundFaceAtPoint(&p->to, &there.under);
    if (there.under.face != 0 && (FACE_FLAGS(there.under.face) & FACE_NO_WAY)) {
        p->moves = 0;
        return;
    }
    up = findLowCeilingClearance(&p->to, 0);
    if (up != 0 && up < 0x300 && p->lowJump == 0) {
        p->moves = 0;
        return;
    }
    if ((p->at.x - p->to.x) * (p->at.x - p->to.x) + (p->at.y - p->to.y) * (p->at.y - p->to.y) +
            (p->at.z - p->to.z) * (p->at.z - p->to.z) != 0 &&
        findSphereSweepHitFace(&p->at, &p->to, 51, 65, 3, 2, 1) && slideAlongWall(&p->at, &p->to, 0, 0) &&
        findSphereSweepHitFace(&p->at, &p->to, 51, 65, 3, 2, 1)) {
        p->moves = 0;
    }
    if (!p->moves) {
        p->speed = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", tryBeginPlayerLedgeGrab);
#else
extern s32 D_8007A6F8[4]; /* so far from the edge each of them hangs */
/* the first edge on the way from `at` to `to`, up to `up` higher or lower, where one gets who looks so (or `off` off
 * that), and the place on it: its angle. FAR_AWAY: there is none */
s32 findNearestGrabbableEdge(SVec* at, SVec* to, SVec* edge, s32 radius, s32 up, s32 around, s32 off);
void beginPlayerLedgeHang(void);                                   /* he hangs */
void computePointAheadAtHeading(SVec* to, SVec* from, s32 far, s32 around); /* a place so far away */
/* he falls: is there an edge he gets hold of? (not where the ground is near) */
void tryBeginPlayerLedgeGrab(void) {
    Player* p = D_8007A7A8;
    SVec up, edge;
    s32 around;
    if (p->action != NULL || p->falls == FALLS_TOO_FAR) {
        return;
    }
    computePointAheadAtHeading(&up, &p->at, 128, p->around);
    up.z += 179;
    around = findNearestGrabbableEdge(&p->at, &up, &edge, 128, 51, p->around, 341);
    if (around != FAR_AWAY && p->hero.under.size > (p->who == QUEEN ? 204 : 256)) {
        s32 sine, cosine;
        beginPlayerLedgeHang();
        p->moves = 0;
        p->at.x = edge.x;
        p->at.y = edge.y;
        p->at.z = edge.z;
        p->around = around;
        sine = lookupFixedSine(p->around);
        cosine = lookupFixedCosine(p->around);
        p->at.x -= D_8007A6F8[p->who] * -sine >> 12;
        p->at.y -= D_8007A6F8[p->who] * cosine >> 12;
        p->at.z -= 243;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", findUsableFaceAheadOfPlayer);
#else
/* is he before something he can use? If that is a button, what it does is kept */
s32 findUsableFaceAheadOfPlayer(void) {
    Player* p = D_8007A7A8;
    SVec to;
    s32 wall;
    computePointAheadAtHeading(&to, &p->at, 38, p->around);
    wall = findSphereSweepHitFace(&p->at, &to, 128, 64, 0x100, 2, 1);
    if (wall == 0) {
        return 0;
    }
    if (FACE_FLAGS(wall) & FACE_BUTTON) {
        p->button = ((Face*)ADDR24(wall))->blocks;
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", isPlayerInDeepWater);
#else
extern s32 D_800B6AC8; /* how high the water is at the player */
/* is he in the water, and it is deep? */
s32 isPlayerInDeepWater(void) {
    Player* p = D_8007A7A8;
    FaceHit* under = &p->hero.under;
    if (under->face != 0 && (FACE_FLAGS(under->face) & FACE_WATER)) {
        return D_800B6AC8 - p->at.z >= 128;
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", canPlayerClimbOutOfWater);
#else
/* does he swim to where he can get out of the water: the ground is a bit higher there, and nothing in the way? */
s32 canPlayerClimbOutOfWater(void) {
    Player* p = D_8007A7A8;
    if (p->stick & STICK_FORWARD) {
        Hero there = p->hero;
        SVec to;
        computePointAheadAtHeading(&to, &p->at, 102, p->around);
        findGroundFaceAtPoint(&to, &there.under);
        if (there.under.face != 0 && (FACE_FLAGS(there.under.face) & (FACE_WATER | 8 | FACE_NO_STAND))) {
            return 0;
        }
        if (there.under.distance < 64) {
            return 0;
        }
        if (there.under.distance <= 256) {
            return findSphereSweepHitFace(&p->at, &to, there.under.distance + 128, 65, 3, 2, 1) == 0;
        }
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", findCrateAheadOfPlayer);
#else
/* is he before a crate? */
s32 findCrateAheadOfPlayer(void) {
    Player* p = D_8007A7A8;
    SVec to;
    computePointAheadAtHeading(&to, &p->at, 76, p->around);
    if (findSphereSweepHitFace(&p->at, &to, 128, 12, FACE_CRATE, 2, 1) == 0) {
        return 0;
    }
    p->crate = getLastHitCrateIndex();
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor5", updateLevelAndCameraFromPlayer);
#else
void triggerMoversFromGroundFace(u32* ground);                                       /* that he is there may do something */
void setCameraTarget(u32* ground, SVec* at, s32 around, s32 turns); /* what the camera looks at */
/* the level and the camera are told where he is */
void updateLevelAndCameraFromPlayer(void) {
    Player* p = D_8007A7A8;
    *(Hero*)D_8009A9A0->unk168 = p->hero;
    if (p->cameraStays == 1) {
        setCameraTarget(&p->hero.under.face, &p->cameraAt, p->around, p->turns);
    } else {
        if (p->state != STATE_PUSH_BLOCK && p->state != STATE_SWIM) {
            triggerMoversFromGroundFace(&p->hero.under.face);
        }
        p->angles.y = p->around;
        setCameraTarget(&p->hero.under.face, &p->at, p->around, p->turns);
    }
}
#endif
