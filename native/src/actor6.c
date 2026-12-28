#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"
#include "actor.h"
#include "menu.h"
#include "player.h"
#include "shot.h"
#include "talk.h"
#include "task.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", pinPlayerCameraTarget);
#else
/* What who is played does: his states (Player.state), most with a function that begins it and one for each frame. */
#define COPY_XYZ(TO, FROM) ((TO).x = (FROM).x, (TO).y = (FROM).y, (TO).z = (FROM).z)
/* he stands on something that has one of these flags */
#define ON_FACE(PLAYER, FLAGS) \
    ((PLAYER)->hero.under.face != 0 && (FACE_FLAGS((PLAYER)->hero.under.face) & (FLAGS)))
/* what is heard and seen of his moves (level.c) */
#define MOVE_WALK 1
#define MOVE_RUN 2
#define MOVE_LAND 3
#define MOVE_BACK 4
#define MOVE_SWIM 6
#define MOVE_SLIDE 7
#define MOVE_FLOAT 8
#define MOVE_FLOAT_TURN 9
#define MOVE_SWIM_BACK 10
#define MOVE_PUSH 11
void updatePlayerMovementEffects(s32 move, s32 boots, Body* body);
extern s32 D_8007A788[4]; /* 1: the Queen, whose steps sound another way */
/* his animations: what they are for, as the functions here have them (those by his weapon: PlayerAnims) */
enum {
    ANIM_SIDLE_LEFT = 18,
    ANIM_SIDLE_RIGHT,
    ANIM_JUMP,
    ANIM_JUMP_2,         /* the same with the other foot */
    ANIM_FALL,
    ANIM_LAND_HARD,
    ANIM_SLIDE,
    ANIM_DIE,
    ANIM_DIE_WALL,       /* (no room to fall) */
    ANIM_DIE_WATER,
    ANIM_DIE_FAILED = 42,
    ANIM_PUSH = 47,
    ANIM_PULL,
    ANIM_HANG = 51,
    ANIM_HANG_MOVE,
    ANIM_CLIMB,
    ANIM_GUN,
    ANIM_GUN_TAKE = 56,
    ANIM_ROLL = 63,
    ANIM_SWIM_FALL,      /* he falls into the water */
    ANIM_SWIM_LEFT = 66,
    ANIM_SWIM_RIGHT,
    ANIM_SWIM_STAY,
    ANIM_SWIM,
    ANIM_SWIM_BACK,
    ANIM_BLOW_MIDAIR = 85,
    ANIM_FLIP_BACK = 88,
    ANIM_FLIP
};
s32 playBodyAnimation(Body* b, s32 n, s32 how);
#define ANIM_AT_ONCE 2
#define ANIM_BLENDS 4
AnimTrack* getBodyAnimationTrack(Body* b, s32 second);
static void move_effects(Player* p, s32 move) {
    updatePlayerMovementEffects(move, D_8007A788[p->who], p->body);
}
static s32 anim_marks(Player* p, s32 marks) {
    return getBodyAnimationTrack(p->body, 0)->marks & marks;
}
/* the camera looks at this place from now on, not at him */
void pinPlayerCameraTarget(SVec* at) {
    Player* p = D_8007A7A8;
    COPY_XYZ(p->cameraAt, *at);
    p->cameraStays = 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", enterPlayerStandState);
#else
void setPlayerSpeedLimits(s32 most, s32 mostBack); /* how fast he can go: now, */
void easePlayerSpeedLimits(s32 most, s32 mostBack, s32 step); /* or nearer to that */
/* he stands */
void enterPlayerStandState(void) {
    D_8007A7A8->state = STATE_STAND;
    setPlayerSpeedLimits(512, 256);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerStandWalkRun);
#else
/* stands, walks, runs */
void updatePlayerStandWalkRun(void) {
    Player* p = D_8007A7A8;
    if ((D_80086814 & ACTION_RUN) && (p->stick & STICK_FORWARD) && p->weapon != 4) {
        move_effects(p, MOVE_RUN);
        if (p->anim != p->anims->runs) {
            playBodyAnimation(p->body, p->anims->runs, ANIM_BLENDS);
        }
        easePlayerSpeedLimits(896, 256, 64);
    } else if (p->speed != 0) {
        if (p->stick & STICK_FORWARD) {
            move_effects(p, MOVE_WALK);
            if (p->anim != p->anims->walks) {
                playBodyAnimation(p->body, p->anims->walks, ANIM_BLENDS);
            }
        } else if (p->stick & STICK_BACK) {
            move_effects(p, MOVE_BACK);
            if (p->anim != p->anims->back) {
                playBodyAnimation(p->body, p->anims->back, ANIM_BLENDS);
            }
        }
        easePlayerSpeedLimits(512, 256, 64);
    } else if (p->anim < p->anims->stands[0] || p->anim > p->anims->stands[2]) {
        playBodyAnimation(p->body, p->anims->stands[0], ANIM_BLENDS);
    } else if (anim_marks(p, MARK_ENDED)) {
        if (p->anim != p->anims->stands[0]) {
            playBodyAnimation(p->body, p->anims->stands[0], ANIM_BLENDS);
        } else if (rand() % 15 < 3) {
            playBodyAnimation(p->body, p->anims->stands[rand() % 3], ANIM_BLENDS);
        } else {
            getBodyAnimationTrack(p->body, 0)->marks &= ~MARK_ENDED;
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerSwim);
#else
void playNonPositionalSound(s32 id, s32 flags); /* a sound */
void equipPendingPlayerWeapon(void);              /* nextWeapon is in his hand */
/* he is in the water */
void beginPlayerSwim(void) {
    Player* p = D_8007A7A8;
    if (p->state == STATE_SWIM) {
        return;
    }
    p->state = STATE_SWIM;
    setPlayerSpeedLimits(384, 192);
    /* (that is never so: the state has just changed) */
    if (p->state == STATE_FALL) {
        move_effects(p, MOVE_LAND);
        playBodyAnimation(p->body, ANIM_SWIM_FALL, ANIM_BLENDS);
    } else {
        playNonPositionalSound(0x813C, 0);
    }
    if (p->weapon != p->nextWeapon || p->weapon != 0) {
        p->nextWeapon = 0;
        equipPendingPlayerWeapon();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerSwim);
#else
s32 isPlayerInDeepWater(void); /* is the water so deep that he swims? */
s32 canPlayerClimbOutOfWater(void); /* is there an edge before him that he can climb on? */
void beginPlayerFall(void);
void beginPlayerFixedJump(s32 anim, s32 up, s32 gravity, s32 speed, s32 around);
extern s32 D_800B6AC8;   /* how high the water is */
static void anim_if_other(Player* p, s32 n) {
    if (p->body->anim != n) {
        playBodyAnimation(p->body, n, ANIM_BLENDS);
    }
}
void updatePlayerSwim(void) {
    Player* p = D_8007A7A8;
    if (ON_FACE(p, FACE_WATER_END)) {
        beginPlayerFall();
        p->gravity = 5120;
        p->up = 0;
        return;
    }
    p->at.z = D_800B6AC8 - 184;
    p->hero.lit = isPlayerInDeepWater();
    if (p->hero.lit == 0) {
        enterPlayerStandState();
        return;
    }
    if (canPlayerClimbOutOfWater()) {
        if (IS_JEDI(p)) {
            beginPlayerFixedJump(ANIM_CLIMB, 2048, 5120, 256, p->around);
        } else {
            beginPlayerFixedJump(ANIM_CLIMB, 320, 256, 102, p->around);
        }
        p->hero.lit = 0;
        return;
    }
    if (p->anim >= ANIM_SWIM_FALL && p->anim < ANIM_SWIM_LEFT && !anim_marks(p, MARK_ENDED)) {
        return;
    }
    if (p->speed != 0 || (p->stick & (STICK_FORWARD | STICK_BACK))) {
        if (p->stick & STICK_FORWARD) {
            move_effects(p, MOVE_SWIM);
            anim_if_other(p, ANIM_SWIM);
        } else {
            move_effects(p, MOVE_SWIM_BACK);
            anim_if_other(p, ANIM_SWIM_BACK);
        }
    } else if (p->stick & STICK_LEFT) {
        /* (the other way round here) */
        move_effects(p, MOVE_FLOAT_TURN);
        anim_if_other(p, ANIM_SWIM_RIGHT);
    } else if (p->stick & STICK_RIGHT) {
        move_effects(p, MOVE_FLOAT_TURN);
        anim_if_other(p, ANIM_SWIM_LEFT);
    } else {
        move_effects(p, MOVE_FLOAT);
        anim_if_other(p, ANIM_SWIM_STAY);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerSlopeSlide);
#else
void beginPlayerSlopeSlide(void) {
    Player* p = D_8007A7A8;
    p->state = STATE_SLIDE;
    setPlayerSpeedLimits(1024, 1024);
    playBodyAnimation(p->body, ANIM_SLIDE, ANIM_BLENDS);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerSlopeSlide);
#else
void beginPlayerJump(void);
void beginPlayerJediJump(void);
void stopPlayerFrame(void);                         /* nothing more in this frame */
s32 normalizeVectorAndGetLength(s32 x, s32 y, s32 z, SVec* to); /* the same direction, 4096 long; how long it was */
/* down a slope, always as fast */
void updatePlayerSlopeSlide(void) {
    Player* p = D_8007A7A8;
    if (D_80086814 & ACTION_JUMP) {
        if (IS_JEDI(p)) {
            beginPlayerJediJump();
        } else {
            beginPlayerJump();
        }
    }
    if (ON_FACE(p, FACE_SLIDES)) {
        SVec* normal = &p->hero.under.normal;
        p->step.x = (normal->x * 614 >> 12) * p->time >> 12;
        p->step.y = (normal->y * 614 >> 12) * p->time >> 12;
        p->to.x = p->at.x + p->step.x;
        p->to.y = p->at.y + p->step.y;
        p->to.z = p->at.z + p->step.z;
        COPY_XYZ(p->way, p->step);
        normalizeVectorAndGetLength(p->way.x, p->way.y, p->way.z, &p->way);
        move_effects(p, MOVE_SLIDE);
        p->moves = 1;
    } else {
        enterPlayerStandState();
        stopPlayerFrame();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", tryBeginPlayerSaberAttack);
#else
/* The blows; each can be followed by another one */
typedef struct {
    /* 0x00 */ s32 anim;
    /* 0x04 */ s32 next;
    /* 0x08 */ s32 bone;   /* the kind of the one that hits, */
    /* 0x0C */ s32 reach;  /* how thick it is, */
    /* 0x10 */ s32 weapon; /* and what it does (Body) */
    /* 0x14 */ s32 unk14;  /* 1 to 3: how it is blocked (tryBeginPlayerMeleeBlock) */
    /* 0x18 */ s32 speed;  /* he goes that fast */
    /* 0x1C */ s32 chain;  /* CHAIN_: how the next one is reached */
} Strike; /* size = 0x20 */
SIZE(Strike, 0x20);
#define CHAIN_STAND 1   /* the button is down at the end: and the stick not forward, nor back, */
#define CHAIN_FORWARD 2 /* or it is forward, */
#define CHAIN_BACK 5    /* or back; */
#define CHAIN_PRESSED 3 /* or the button was let go not long before the animation's key: and the stick is not forward, */
#define CHAIN_PRESSED_FORWARD 4 /* or it is */
extern Strike D_8007A378[28];
void startPlayerMeleeStrike(s32 n);
s32 tryBeginPlayerShotBlock(void); /* does he block a shot that comes, */
s32 tryBeginPlayerMeleeBlock(void); /* or a blow? */
/* a new blow with the lightsaber; 0: not now */
s32 tryBeginPlayerSaberAttack(void) {
    Player* p = D_8007A7A8;
    if (p->action != NULL) {
        return 0;
    }
    if (p->state == STATE_FALL) {
        startPlayerMeleeStrike(22);
    } else {
        if ((p->stick & STICK_BACK) && tryBeginPlayerMeleeBlock() == 1) {
            return 0;
        }
        if (tryBeginPlayerShotBlock() == 1) {
            return 0;
        }
        if (p->speed >= 640) {
            startPlayerMeleeStrike(23);
        } else if (p->attackHolds != 0) {
            /* the button is held */
            if (p->attackHolds < 409) {
                return 0;
            }
            if (p->stick & STICK_FORWARD) {
                startPlayerMeleeStrike(9);
            } else if (p->stick & STICK_BACK) {
                startPlayerMeleeStrike(18);
            } else {
                startPlayerMeleeStrike(6);
            }
        } else {
            if (p->attackHeld >= 409) {
                return 0;
            }
            if (p->stick & STICK_FORWARD) {
                startPlayerMeleeStrike(15);
            } else if (p->stick & STICK_BACK) {
                startPlayerMeleeStrike(18);
            } else {
                startPlayerMeleeStrike(12);
            }
        }
    }
    p->state = STATE_SABRE_ATTACK;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerSaberAttack);
#else
void resolvePlayerStrikeAgainstLevel(void);
void endPlayerMeleeStrike(void);
void updatePlayerSaberAttack(void) {
    enum { GOES_ON, NEXT, ANOTHER, ENDS } then = GOES_ON;
    Player* p = D_8007A7A8;
    resolvePlayerStrikeAgainstLevel();
    easePlayerSpeedLimits(D_8007A378[p->strike].speed, 0, 64);
    if (anim_marks(p, MARK_ENDED)) {
        then = ENDS;
        if (D_80086814 & ACTION_ATTACK) {
            then = ANOTHER;
            switch (D_8007A378[p->strike].chain) {
            case CHAIN_STAND:
                if (!(p->stick & (STICK_FORWARD | STICK_BACK))) {
                    then = NEXT;
                }
                break;
            case CHAIN_FORWARD:
                if (p->stick & STICK_FORWARD) {
                    then = NEXT;
                }
                break;
            case CHAIN_BACK:
                if (p->stick & STICK_BACK) {
                    then = NEXT;
                }
                break;
            }
        }
    }
    if (anim_marks(p, MARK_PASSED)) {
        then = ENDS;
        if (p->attackIdle > 0 && p->attackIdle < 1638) {
            switch (D_8007A378[p->strike].chain) {
            case CHAIN_PRESSED:
                if (!(p->stick & STICK_FORWARD)) {
                    then = NEXT;
                }
                break;
            case CHAIN_PRESSED_FORWARD:
                if (p->stick & STICK_FORWARD) {
                    then = NEXT;
                }
                break;
            }
        }
    }
    if (then == NEXT) {
        if (((p->stick & STICK_BACK) && tryBeginPlayerMeleeBlock() == 1) || tryBeginPlayerShotBlock() == 1) {
            then = ENDS;
        } else if ((p->stick & STICK_RIGHT) && p->rightTime > 2048) {
            startPlayerMeleeStrike(20);
        } else if ((p->stick & STICK_LEFT) && p->leftTime > 2048) {
            startPlayerMeleeStrike(21);
        } else {
            startPlayerMeleeStrike(D_8007A378[p->strike].next);
        }
    }
    if (then == ANOTHER && !tryBeginPlayerSaberAttack()) {
        then = ENDS;
    }
    if (then == ENDS) {
        endPlayerMeleeStrike();
        enterPlayerStandState();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPanakaUnarmedAttack);
#else
/* Panaka's blows, with his hands */
void beginPanakaUnarmedAttack(void) {
    Player* p = D_8007A7A8;
    if (p->action == NULL) {
        p->state = STATE_PANAKA_ATTACK;
        startPlayerMeleeStrike(p->stick & STICK_FORWARD ? 3 : 0);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePanakaUnarmedAttack);
#else
void updatePanakaUnarmedAttack(void) {
    Player* p = D_8007A7A8;
    if (ON_FACE(p, FACE_SLIDES)) {
        endPlayerMeleeStrike();
        enterPlayerStandState();
    }
    resolvePlayerStrikeAgainstLevel();
    easePlayerSpeedLimits(D_8007A378[p->strike].speed, 0, 64);
    if (!anim_marks(p, MARK_ENDED)) {
        return;
    }
    if (D_80086814 & ACTION_ATTACK) {
        if (D_8007A378[p->strike].chain == CHAIN_STAND) {
            startPlayerMeleeStrike(p->stick & STICK_FORWARD ? 3 : D_8007A378[p->strike].next);
        } else {
            startPlayerMeleeStrike(p->stick & STICK_FORWARD ? D_8007A378[p->strike].next : 0);
        }
    } else {
        endPlayerMeleeStrike();
        enterPlayerStandState();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", resolvePlayerStrikeAgainstLevel);
#else
s32 getBoneBoundingSphere(Body* b, s32 bone, SVec* at); /* where a bone is */
s32 findSphereSweepHitFace(SVec* from, SVec* to, s32 radius, s32 radius2, s32 e, s32 f, s32 g); /* the face that is hit; 0 */
void playPlayerCombatSoundWithCooldown(s32 cry);
void playerSaberImpactHookNoOp(SVec* at);
void spawnImpactEffectAtCoords(s32 unused, s32 x, s32 y, s32 z, s32 what); /* what is seen where something is hit */
void requestControllerVibration(u32 vibration);
/* does what he strikes with hit the level? That throws him back */
void resolvePlayerStrikeAgainstLevel(void) {
    Player* p = D_8007A7A8;
    SVec at;
    getBoneBoundingSphere(p->body, p->strikeBone, &at);
    if ((p->strikeAt.x != 0 || p->strikeAt.y != 0 || p->strikeAt.z != 0) &&
        findSphereSweepHitFace(&p->strikeAt, &at, 0, D_8007A378[p->strike].reach, 19, 2, 1)) {
        s32 s = lookupFixedSine((p->around + 2048) & 0xFFF);
        s32 c = lookupFixedCosine((p->around + 2048) & 0xFFF);
        p->pushed.x += -s * 256 >> 12;
        p->pushed.y += c * 256 >> 12;
        if (IS_JEDI(p)) {
            playPlayerCombatSoundWithCooldown(1);
            playerSaberImpactHookNoOp(&at);
            spawnImpactEffectAtCoords(0, at.x, at.y, at.z, 1);
            requestControllerVibration(5);
        } else {
            playNonPositionalSound(0x814B, 0x200);
        }
    }
    COPY_XYZ(p->strikeAt, at);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", startPlayerMeleeStrike);
#else
s32 findBodyBoneByKind(Body* b, s32 kind);           /* the bone of a kind */
s32 playBodyOverlayAnimation(Body* b, s32 n, s32 how);     /* an animation at the same time as the other one */
void meleeTrailStartHook(Body* b);                    /* (does nothing) */
void startPlayerMeleeStrike(s32 n) {
    Player* p = D_8007A7A8;
    Strike* s = &D_8007A378[n];
    p->strike = n;
    p->strikeBone = findBodyBoneByKind(p->body, s->bone);
    p->body->part = p->strikeBone;
    p->body->reach = s->reach;
    p->body->unk3C = s->unk14;
    p->body->weapon = s->weapon;
    if (IS_JEDI(p)) {
        p->body->partWhat = 37;
        meleeTrailStartHook(p->body);
    } else {
        p->body->partWhat = 33;
    }
    if (s->anim == ANIM_BLOW_MIDAIR) {
        playBodyOverlayAnimation(p->body, ANIM_BLOW_MIDAIR, ANIM_BLENDS);
    } else {
        playBodyAnimation(p->body, s->anim, ANIM_BLENDS);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerCrateGrip);
#else
/* he takes hold of a crate */
void beginPlayerCrateGrip(void) {
    Player* p = D_8007A7A8;
    if (p->stick & STICK_FORWARD) {
        playBodyAnimation(p->body, ANIM_PUSH, ANIM_BLENDS);
    } else if (p->stick & STICK_BACK) {
        playBodyAnimation(p->body, ANIM_PULL, ANIM_BLENDS);
    }
    setPlayerSpeedLimits(0, 0);
    p->speed = 0;
    p->state = STATE_PUSH_BLOCK;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerCratePushPull);
#else
s32 tryPushCrate(Body* who, s32 n, s32 unused, SVec* move); /* a crate is pushed; 0: it cannot go there, or falls */
/* pushes it, or pulls, as long as the stick is not let go */
void updatePlayerCratePushPull(void) {
    Player* p = D_8007A7A8;
    SVec move;
    s32 radius;
    s32 s = lookupFixedSine(p->around);
    s32 c = lookupFixedCosine(p->around);
    move.x = p->time >> 5;
    move.y = p->time >> 5;
    move.z = 0;
    if (p->stick & STICK_FORWARD) {
        if (p->body->anim != ANIM_PUSH) {
            playBodyAnimation(p->body, ANIM_PUSH, ANIM_BLENDS);
        }
        move.x = move.x * -s >> 12;
        move.y = move.y * c >> 12;
        radius = 25;
    } else if (p->stick & STICK_BACK) {
        if (p->body->anim != ANIM_PULL) {
            playBodyAnimation(p->body, ANIM_PULL, ANIM_BLENDS);
        }
        move.x = move.x * s >> 12;
        move.y = move.y * -c >> 12;
        radius = 65;
    } else {
        enterPlayerStandState();
        return;
    }
    p->moves = 1;
    p->to.x = p->at.x + move.x;
    p->to.y = p->at.y + move.y;
    p->to.z = p->at.z + move.z;
    if (findSphereSweepHitFace(&p->at, &p->to, 128, radius, 3, 2, 1)) {
        p->moves = 0;
        return;
    }
    p->hero.under.crate = tryPushCrate(p->body, p->crate, (s32)&p->at, &move);
    if (p->hero.under.crate == 0) {
        enterPlayerStandState();
        return;
    }
    move_effects(p, MOVE_PUSH);
    /* (it may have gone another way) */
    p->to.x = p->at.x + move.x;
    p->to.y = p->at.y + move.y;
    p->to.z = p->at.z + move.z;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerJump);
#else
s32 findLowCeilingClearance(SVec* at, s32 up); /* how much room there is above; 0: enough */
extern s32 D_8007A798[4];
/* a jump begins, as fast as there is room for, and with the foot that is in front */
static void jump(Player* p) {
    if (findLowCeilingClearance(&p->at, 2048)) {
        p->up = 1228;
        p->lowJump = 1;
    } else {
        p->up = D_8007A798[p->who];
        p->lowJump = 0;
    }
    if ((getBodyAnimationTrack(p->body, 0)->time / 2) >> 12 < 16) {
        playBodyAnimation(p->body, ANIM_JUMP, ANIM_BLENDS);
    } else {
        playBodyAnimation(p->body, ANIM_JUMP_2, ANIM_BLENDS);
    }
}
void beginPlayerJump(void) {
    Player* p = D_8007A7A8;
    if (p->jumpWait > 0) {
        return;
    }
    p->state = STATE_JUMP;
    jump(p);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerJump);
#else
#define GRAVITY 5120
/* up, until he falls */
void updatePlayerJump(void) {
    Player* p = D_8007A7A8;
    p->up -= p->time * GRAVITY >> 12;
    p->at.z += p->up * p->time >> 12;
    if (p->up < 0) {
        beginPlayerFall();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerJediJump);
#else
/* the same for a Jedi */
void beginPlayerJediJump(void) {
    Player* p = D_8007A7A8;
    if (p->jumpWait > 0) {
        return;
    }
    p->state = STATE_JEDI_JUMP;
    p->jumpHolds += 4096; /* (this press is not the one for the flip) */
    jump(p);
    setPlayerSpeedLimits(614, 256);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerJediJump);
#else
s32 readStickAxis(s32 axis); /* how far the stick is to the left (1), up (2): -4096..4096 */
/* the button once more: a flip; the stick back right at the start: one backward */
void updatePlayerJediJump(void) {
    Player* p = D_8007A7A8;
    p->up -= p->time * GRAVITY >> 12;
    if (p->anim >= ANIM_JUMP && p->anim <= ANIM_JUMP_2 && !p->lowJump) {
        if (p->up < 1280 && p->jumpHolds > 0 && p->jumpHolds < 4096) {
            playBodyAnimation(p->body, ANIM_FLIP, ANIM_BLENDS);
            p->anim = ANIM_FLIP;
        } else if (p->up > 1792 && readStickAxis(2) < 0) {
            playBodyAnimation(p->body, ANIM_FLIP_BACK, ANIM_BLENDS);
            p->speed = -1024;
        }
    }
    p->at.z += p->up * p->time >> 12;
    if (p->up < 0) {
        beginPlayerFall();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerFall);
#else
/* he falls; slowly, as long as the flip lasts */
void beginPlayerFall(void) {
    Player* p = D_8007A7A8;
    if (p->state != STATE_HANG && p->anim != ANIM_FLIP) {
        playBodyAnimation(p->body, ANIM_FALL, ANIM_BLENDS);
    }
    if (p->anim != ANIM_FLIP) {
        p->gravity = GRAVITY * 2;
    } else {
        p->gravity = GRAVITY / 4;
    }
    p->state = STATE_FALL;
    p->unk7C = 0;
    p->fallTime = 0;
    p->falls = FALLS_DOWN;
    p->fallen = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerFallAndLanding);
#else
void copyLastHitNormal(SVec* unused, SVec* normal); /* the normal of the face that was hit last */
void configureLevelCamera(s32 number, s32 flags, SVec* offset, SVec* turn); /* one of the level's cameras gets a place, */
void overrideLevelCamera(s32 number);                 /* and is used from now on, */
void clearLevelCameraOverride(void);                       /* until here */
#define CAMERA_OWN 13
extern SVec D_8007A238, D_8007A240, D_8007A248, D_8007A250;
void beginPlayerDeath(s32 death);
void finishPlayerFrameWithAction(PlayerFunc last);            /* this, and nothing more in this frame */
void stopBodyOverlayAnimation(Body* b, s32 time, s32 fades); /* the animation at the same time ends */
void decreasePlayerHealth(s32 less);                   /* less health */
/* he comes down on the ground */
static void land(Player* p) {
    move_effects(p, MOVE_LAND);
    p->speed = 0;
    p->at.z += p->hero.under.nearest;
    if (isPlayerInDeepWater()) {
        beginPlayerSwim();
    } else if (p->fallen >= 1332) {
        p->to.z += p->hero.under.distance;
        beginPlayerDeath(DEATH_FALL);
    } else if (ON_FACE(p, FACE_SLIDES)) {
        p->jumpWait = 1638;
        finishPlayerFrameWithAction(FN(beginPlayerSlopeSlide));
    } else if (p->airStrike == 2) {
        stopBodyOverlayAnimation(p->body, 0, 0);
        p->action = NULL;
        p->airStrike = 0;
        tryBeginPlayerSaberAttack();
    } else if (p->up < -2816) {
        setPlayerSpeedLimits(256, 128);
        if (p->fallen > 896 && !IS_JEDI(p)) {
            decreasePlayerHealth(10);
        }
        playBodyAnimation(p->body, ANIM_LAND_HARD, ANIM_BLENDS);
        p->falls = FALLS_DOWN_HARD;
    } else {
        p->jumpWait = 819;
        enterPlayerStandState();
    }
}
void updatePlayerFallAndLanding(void) {
    Player* p = D_8007A7A8;
    if (p->anim == ANIM_FLIP && anim_marks(p, MARK_ENDED)) {
        p->gravity = GRAVITY * 2;
        playBodyAnimation(p->body, ANIM_FALL, ANIM_BLENDS);
    }
    if (p->falls == FALLS_DOWN && !isPlayerInDeepWater() && p->fallen > 2048) {
        /* too far: the camera looks after him from up here */
        p->falls = FALLS_TOO_FAR;
        p->fallTime = 4096;
        configureLevelCamera(CAMERA_OWN, 0, &D_8007A238, &D_8007A240);
        overrideLevelCamera(CAMERA_OWN);
        pinPlayerCameraTarget(&p->at);
        p->cameraAt.z += 1280;
    }
    if (p->falls == FALLS_DOWN_HARD) {
        if (anim_marks(p, MARK_ENDED)) {
            enterPlayerStandState();
        }
        return;
    }
    if (p->falls == FALLS_TOO_FAR) {
        p->turns = 0;
        p->fallTime -= p->time;
        if (p->fallTime <= 0) {
            p->at.z += p->hero.under.nearest;
            beginPlayerDeath(DEATH_DEPTH);
        }
    } else {
        s32 ground = p->hero.under.nearest;
        s32 hit;
        if ((ABS(ground) < 64 || ground > 0) && ground != FAR_AWAY) {
            if (!ON_FACE(p, FACE_NO_STAND)) {
                land(p);
                return;
            }
            if (ground > 0) {
                p->at.z += ground;
            }
        }
        /* away from a wall he touches, */
        hit = findSphereSweepHitFace(&p->at, &p->at, 0, 51, 3, 2, 0);
        if (hit != 0) {
            SVec normal, to;
            copyLastHitNormal(&normal, &normal);
            if (normal.z < 1228 && !(FACE_FLAGS(hit) & FACE_CRATE)) {
                to.x = p->at.x - ((p->up * p->time >> 12) * (normal.x * 4096 / 14336) >> 12);
                to.y = p->at.y - ((p->up * p->time >> 12) * (normal.y * 4096 / 14336) >> 12);
                to.z = p->at.z;
                if (findSphereSweepHitFace(&p->at, &to, 128, 65, 3, 2, 1) == 0) {
                    p->at.x = to.x;
                    p->at.y = to.y;
                }
            }
        }
        /* and down from what is too steep */
        if (ON_FACE(p, FACE_NO_STAND)) {
            SVec* normal = &p->hero.under.normal;
            if (p->hero.under.nearest > -128) {
                p->at.x -= (p->up * p->time >> 12) * (normal->x * 4096 / 6144) >> 12;
                p->at.y -= (p->up * p->time >> 12) * (normal->y * 4096 / 6144) >> 12;
            }
            p->fallen = 0;
            if (p->up < -2560) {
                p->up = -2560;
            }
        }
    }
    if (p->up < -10239) {
        p->fallen = 2049;
    } else {
        p->up -= p->gravity * p->time >> 12;
        p->at.z += p->up * p->time >> 12;
        p->fallen -= p->up * p->time >> 12;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerFixedJump);
#else
/* a jump that he cannot steer: up on an edge, over something */
void beginPlayerFixedJump(s32 anim, s32 up, s32 gravity, s32 speed, s32 around) {
    Player* p = D_8007A7A8;
    s32 s, c;
    p->state = STATE_FIXED_JUMP;
    p->gravity = gravity;
    p->turns = 0;
    p->gain = 0;
    around &= 0xFFF;
    s = lookupFixedSine(around);
    c = lookupFixedCosine(around);
    p->jump.x = speed * -s >> 12;
    p->jump.y = speed * c >> 12;
    p->jump.z = up;
    playBodyAnimation(p->body, anim, ANIM_BLENDS);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerFixedJump);
#else
void updatePlayerFixedJump(void) {
    Player* p = D_8007A7A8;
    p->jump.z -= p->gravity * p->time >> 12;
    p->at.x += p->jump.x * p->time >> 12;
    p->at.y += p->jump.y * p->time >> 12;
    p->at.z += p->jump.z * p->time >> 12;
    if (anim_marks(p, MARK_ENDED)) {
        beginPlayerFall();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerLedgeHang);
#else
/* he has got hold of an edge */
void beginPlayerLedgeHang(void) {
    Player* p = D_8007A7A8;
    p->state = STATE_HANG;
    p->unk7C = 0;
    playBodyAnimation(p->body, ANIM_HANG, ANIM_BLENDS);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerLedgeHang);
#else
void computePointAheadAtHeading(SVec* to, SVec* from, s32 ahead, s32 around);
/* the first edge of the level's on the way from `at` to `to`, and where (`edge`); how it lies (an angle), or NO_EDGE.
 * (It reads $s4: config/unset_regs.us.txt) */
s32 findNearestGrabbableEdge(SVec* at, SVec* to, SVec* edge, s32 radius, s32 e, s32 around, s32 most);
#define NO_EDGE 0x7FFFFFFF
#define EDGE_HEIGHT 243    /* so far the edge is above him, */
extern s32 D_8007A6F8[4];  /* and so far he is from it */
/* hangs: along the edge, up on it, or down */
void updatePlayerLedgeHang(void) {
    Player* p = D_8007A7A8;
    s32 side = readStickAxis(1);
    SVec from, to, edge;
    if (side != 0) {
        s32 s, c;
        if (p->body->anim != ANIM_HANG_MOVE) {
            playBodyAnimation(p->body, ANIM_HANG_MOVE, ANIM_BLENDS);
        } else if (anim_marks(p, MARK_PASSED)) {
            playBodyAnimation(p->body, ANIM_HANG_MOVE, ANIM_AT_ONCE);
        }
        COPY_XYZ(p->to, p->at);
        s = lookupFixedSine(p->around - 1024);
        c = lookupFixedCosine(p->around - 1024);
        p->to.x -= side * (-s * 5 >> 12) >> 12;
        p->to.y -= side * (c * 5 >> 12) >> 12;
        computePointAheadAtHeading(&from, &p->at, 51, p->around);
        computePointAheadAtHeading(&to, &p->to, 51, p->around);
        if (findSphereSweepHitFace(&from, &to, 294, 12, 1, 2, 1) == 0) {
            s32 around;
            to.z += EDGE_HEIGHT;
            around = findNearestGrabbableEdge(&p->to, &to, &edge, 128, 51, p->around, 910);
            if (around != NO_EDGE) {
                COPY_XYZ(p->at, edge);
                p->around = around;
                s = lookupFixedSine(p->around);
                c = lookupFixedCosine(p->around);
                p->at.x -= D_8007A6F8[p->who] * -s >> 12;
                p->at.y -= D_8007A6F8[p->who] * c >> 12;
                p->at.z -= EDGE_HEIGHT;
            }
        }
    }
    if ((D_80086814 & ACTION_USE) || p->hurt > 0) {
        beginPlayerFall();
        p->at.z -= 128;
        p->to.z -= 128;
    }
    if (D_80086814 & ACTION_JUMP) {
        computePointAheadAtHeading(&from, &p->at, IS_JEDI(p) ? 128 : 51, p->around);
        if (findSphereSweepHitFace(&p->at, &from, 384, 65, 1, 2, 1) == 0) {
            if (IS_JEDI(p)) {
                beginPlayerFixedJump(ANIM_CLIMB, 2048, 5120, 256, p->around);
            } else {
                beginPlayerFixedJump(ANIM_CLIMB, 384, 256, 38, p->around);
            }
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerSidestepOrRoll);
#else
/* a leap to one side, or a roll */
void beginPlayerSidestepOrRoll(s32 anim) {
    Player* p = D_8007A7A8;
    s32 speed = 384;
    s32 around, s, c;
    if (p->unk12C != 0 || p->jumpWait > 0) {
        return;
    }
    p->turns = 0;
    p->gain = 0;
    p->state = STATE_SIDLE;
    if (anim == ANIM_ROLL) {
        playBodyAnimation(p->body, ANIM_ROLL, ANIM_BLENDS);
        around = p->around;
        if (p->stick & STICK_BACK) {
            around += 2048;
        }
        if (!IS_JEDI(p)) {
            speed = 0;
        }
    } else if (anim == ANIM_SIDLE_LEFT) {
        around = p->around + 1024;
    } else {
        around = p->around - 1024;
    }
    around &= 0xFFF;
    s = lookupFixedSine(around);
    c = lookupFixedCosine(around);
    p->jump.x = speed * -s >> 12;
    p->jump.y = speed * c >> 12;
    playBodyAnimation(p->body, anim, ANIM_BLENDS);
    stopPlayerFrame();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerSidestepOrRoll);
#else
void updatePlayerSidestepOrRoll(void) {
    Player* p = D_8007A7A8;
    if (anim_marks(p, MARK_ENDED)) {
        playBodyAnimation(p->body, p->anims->stands[0], ANIM_AT_ONCE);
        p->jumpWait = 204;
        enterPlayerStandState();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginPlayerDeath);
#else
void setPlayerHealthAndDisplay(s32 health);
void setFallbackMusicTrack(s32 id); /* the music ends (setPriorityMusicTrack begins some) */
void setPriorityMusicTrack(s32 id);
#define MUSIC_DEATH 131
void toggleSkeletonBreakup(Skeleton* s); /* it comes apart */
extern s32 D_800B88C4; /* how often he has died (level.c) */
extern s32 D_8007A718[4], D_8007A728[4]; /* the sounds of that; of his pieces */
/* he dies */
void beginPlayerDeath(s32 death) {
    Player* p = D_8007A7A8;
    SVec at;
    D_800B7790->touched = NULL;
    p->dead = 1;
    setPlayerHealthAndDisplay(0);
    D_800B88C4++;
    setFallbackMusicTrack(-1);
    setPriorityMusicTrack(MUSIC_DEATH);
    p->moves = 0;
    p->state = STATE_DEATH;
    p->death = death;
    p->body->flags &= ~2;
    switch (p->death) {
    case DEATH_HEALTH:
    case DEATH_FALL:
        playCustomSoundEffect(0, D_8007A718[p->who], NULL, NULL, SND_FIXED | 4);
        if (ON_FACE(p, FACE_WATER)) {
            playBodyAnimation(p->body, ANIM_DIE_WATER, ANIM_BLENDS);
        } else {
            computePointAheadAtHeading(&at, &p->at, 256, p->around);
            if (findSphereSweepHitFace(&p->at, &at, 128, 65, 19, 2, 1)) {
                playBodyAnimation(p->body, ANIM_DIE_WALL, ANIM_BLENDS);
            } else {
                playBodyAnimation(p->body, ANIM_DIE, ANIM_BLENDS);
            }
        }
        break;
    case DEATH_PIECES:
        playCustomSoundEffect(0, D_8007A718[p->who], NULL, NULL, SND_FIXED | 4);
        toggleSkeletonBreakup(p->body->skeleton);
        p->deathTime = 8192;
        playCustomSoundEffect(0, D_8007A728[p->who], NULL, &p->at.x, SND_FIXED | 4);
        break;
    case DEATH_DEPTH:
        playCustomSoundEffect(0, D_8007A718[p->who], NULL, NULL, SND_FIXED | 4);
        break;
    case DEATH_FAILED:
        playBodyAnimation(p->body, ANIM_DIE_FAILED, ANIM_BLENDS);
        break;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerDeath);
#else
extern s32 D_800B6AD8; /* how the level is: */
#define OVER_LOST 5
/* is dead: when that has been seen, the level is over */
void updatePlayerDeath(void) {
    Player* p = D_8007A7A8;
    p->at.z += p->hero.under.distance;
    if (p->deathTime > 0) {
        p->deathTime -= p->time;
    }
    switch (p->death) {
    case DEATH_HEALTH:
    case DEATH_FALL:
        if (anim_marks(p, MARK_ENDED)) {
            D_800B6AD8 = OVER_LOST;
            p->death = DEATH_OVER;
        }
        break;
    case DEATH_DEPTH:
        D_800B6AD8 = OVER_LOST;
        p->death = DEATH_OVER;
        break;
    case DEATH_PIECES:
        if (p->deathTime <= 0) {
            D_800B6AD8 = OVER_LOST;
            p->death = DEATH_OVER;
        }
        break;
    case DEATH_FAILED:
        if (anim_marks(p, MARK_ENDED)) {
            p->death = DEATH_OVER;
        }
        break;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", mountPlayerTripodGun);
#else
void suspendActor(Actor* actor); /* he does nothing any more, */
void restorePreviousActorState(Actor* actor); /* and is as he was before */
Actor* getActorBySpawnIndex(s32 n);      /* who has come from the level's nth spawn */
void planPlayerMoveToPose(SVec* at, s32 around, s32 time);
/* the bones of a gun, by their kinds: */
#define GUN_TURNS 24
#define GUN_SEAT 25      /* he stands there; */
#define GUN_BARREL_1 26
#define GUN_BARREL_2 27
/* he takes a gun that stands in the level (an actor's body), */
void mountPlayerTripodGun(Body* gun) {
    Player* p = D_8007A7A8;
    SVec at;
    p->gun = gun;
    p->state = STATE_TRIPOD_GUN;
    p->gunWait = 4096;
    p->moves = 0;
    p->gunShotWait = 0;
    p->gunUp = 0;
    p->gunAround = 0;
    p->gunAngle = p->gun->angles.y;
    p->gunBone = findBodyBoneByKind(p->gun, GUN_TURNS);
    configureLevelCamera(CAMERA_OWN, 0, &D_8007A248, &D_8007A250);
    overrideLevelCamera(CAMERA_OWN);
    suspendActor(p->gun->actor);
    p->gunActor = p->gun->actor->number;
    getBoneBoundingSphere(p->gun, findBodyBoneByKind(p->gun, GUN_SEAT), &at);
    planPlayerMoveToPose(&at, p->gun->angles.y, 2048);
    playBodyAnimation(p->body, ANIM_GUN_TAKE, ANIM_BLENDS);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", updatePlayerTripodGun);
#else
#define SHOT_TRIPOD_GUN 22
#define GUN_TURN_MOST 454 /* to each side, up, down */
void advancePlayerMoveToPose(void);
s32 setBoneRotationOffsetY(Body* b, u32 bone, s32 angle); /* a bone is turned: around, */
s32 setBoneRotationOffsetX(Body* b, u32 bone, s32 angle); /* up */
extern s32* D_800B2F10; /* what he has: the first is his health (hud.c) */
/* and fires it, until he goes or is dead */
void updatePlayerTripodGun(void) {
    Player* p = D_8007A7A8;
    SVec at;
    s32 stick;
    if (p->gun == NULL) {
        /* (a saved game has only the number) */
        p->gun = getActorBySpawnIndex(p->gunActor)->body;
    }
    if (p->body->anim == ANIM_GUN_TAKE) {
        advancePlayerMoveToPose();
        if (anim_marks(p, MARK_ENDED)) {
            playBodyAnimation(p->body, ANIM_GUN, ANIM_BLENDS);
        }
    }
    if (p->gunShotWait > 0) {
        p->gunShotWait -= p->time;
    } else if (D_80086814 & ACTION_ATTACK) {
        getBoneBoundingSphere(p->gun, findBodyBoneByKind(p->gun, GUN_BARREL_2), &at);
        fireShot(SHOT_TRIPOD_GUN, &at, p->gunUp, p->gunAround + p->gunAngle, BODY_PLAYER);
        getBoneBoundingSphere(p->gun, findBodyBoneByKind(p->gun, GUN_BARREL_1), &at);
        fireShot(SHOT_TRIPOD_GUN, &at, p->gunUp, p->gunAround + p->gunAngle, BODY_PLAYER);
        p->gunShotWait = ((rand() & 0xFFF) * 614 >> 12) + 409;
    }
    stick = readStickAxis(1);
    if (stick != 0) {
        s32 turn = (stick * p->time >> 12) * 71 >> 10;
        if ((turn < 0 && p->gunAround >= -GUN_TURN_MOST) || (turn > 0 && p->gunAround <= GUN_TURN_MOST)) {
            p->gunAround += turn;
        }
    }
    stick = readStickAxis(2);
    if (stick != 0) {
        s32 turn = (stick * p->time >> 12) * 71 >> 10;
        if ((turn > 0 && p->gunUp >= -GUN_TURN_MOST) || (turn < 0 && p->gunUp <= GUN_TURN_MOST)) {
            p->gunUp -= turn;
        }
    }
    setBoneRotationOffsetY(p->gun, p->gunBone, p->gunAround);
    setBoneRotationOffsetX(p->gun, p->gunBone, p->gunUp);
    if (((D_80086814 & ACTION_USE) || *D_800B2F10 <= 0) && p->gunWait <= 0) {
        restorePreviousActorState(p->gun->actor);
        clearLevelCameraOverride();
        p->gunWait = 4096;
        p->pushed.z = 0;
        p->pushed.y = 0;
        p->pushed.x = 0;
        enterPlayerStandState();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", computePointAheadAtHeading);
#else
/* a place so far ahead of another one */
void computePointAheadAtHeading(SVec* to, SVec* from, s32 ahead, s32 around) {
    s32 s, c;
    COPY_XYZ(*to, *from);
    s = lookupFixedSine(around);
    c = lookupFixedCosine(around);
    to->x += ahead * -s >> 12;
    to->y += ahead * c >> 12;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", endPlayerMeleeStrike);
#else
#define WEAPON_NONE 41
void bladeTrailResetHook(Body* b); /* (does nothing) */
/* his blow is over: nothing of him hits any more */
void endPlayerMeleeStrike(void) {
    Body* body = D_8007A7A8->body;
    body->unk3C = 0;
    body->weapon = WEAPON_NONE;
    body->part = 0;
    body->partWhat = 0;
    body->reach = 0;
    bladeTrailResetHook(body);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", planPlayerMoveToPose);
#else
s32 computeShortestAngleDelta(s32 from, s32 to); /* how far it is from one angle to another */
/* he is to be at a place, and look in a direction, after this time: how far that is in a frame */
void planPlayerMoveToPose(SVec* at, s32 around, s32 time) {
    Player* p = D_8007A7A8;
    COPY_XYZ(p->goal, *at);
    p->goalStep.x = at->x - p->at.x;
    p->goalStep.y = at->y - p->at.y;
    p->goalStep.x = p->goalStep.x * (p->time * 4096 / time) >> 12;
    p->goalStep.y = p->goalStep.y * (p->time * 4096 / time) >> 12;
    p->goalAngle = around;
    p->goalAngleStep = computeShortestAngleDelta(p->around, around) * (p->time * 4096 / time) >> 12;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", advancePlayerMoveToPose);
#else
/* a frame of that */
void advancePlayerMoveToPose(void) {
    Player* p = D_8007A7A8;
    s32 x = p->goal.x - p->at.x;
    s32 y = p->goal.y - p->at.y;
    s32 far = x * x + y * y;
    s32 step = p->goalStep.x * p->goalStep.x + p->goalStep.y * p->goalStep.y;
    s32 angle;
    if (step >= ABS(far)) {
        p->at.x = p->goal.x;
        p->at.y = p->goal.y;
    } else {
        p->at.x += p->goalStep.x;
        p->at.y += p->goalStep.y;
    }
    angle = p->goalAngle - p->around;
    if (ABS(p->goalAngleStep) >= ABS(angle)) {
        p->around = p->goalAngle;
    } else {
        p->around += p->goalAngleStep;
    }
    p->angles.y = p->around;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", findPlayerCallbackIndex);
#else
/* where an address is in a list that ends with NULL; -1: it is not */
s32 findPlayerCallbackIndex(void** list, void* what) {
    s32 i = 0;
    if (what == NULL) {
        return -1;
    }
    while (list[i] != NULL && list[i] != what) {
        i++;
    }
    return list[i] != NULL ? i : -1;
}
#endif

void playerTimerUpdateHookNoOp(void) {
}

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", playPlayerCombatSoundWithCooldown);
#else
extern s32 D_8007A738[4]; /* the first of three sounds each */
/* he cries out, but not again and again */
void playPlayerCombatSoundWithCooldown(s32 cry) {
    Player* p = D_8007A7A8;
    if (p->groans > 0) {
        return;
    }
    p->groans = 819;
    playNonPositionalSound(D_8007A738[cry] + rand() % 3, 0);
}
#endif

void playerSaberImpactHookNoOp(SVec* at) {
}

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", spawnPlayerSaberImpactSparks);
#else
void spawnPlayerSaberImpactSparks(SVec* at) {
    spawnImpactEffectAtCoords(0, at->x, at->y, at->z, 1);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", tryGiveScriptControlOfPlayer);
#else
/* he is not played for now, a script has him (updateActors); 0: not now: he does something else */
s32 tryGiveScriptControlOfPlayer(void) {
    Player* p = D_8007A7A8;
    if (p->body == NULL || p->mode == PLAYER_WAITS) {
        return 0;
    }
    if (p->state == STATE_SABRE_ATTACK || p->state == STATE_PANAKA_ATTACK) {
        endPlayerMeleeStrike();
        enterPlayerStandState();
        playBodyAnimation(p->body, p->anims->walks, ANIM_AT_ONCE);
    } else if (p->state != STATE_STAND) {
        return 0;
    }
    if (p->action != NULL) {
        return 0;
    }
    p->modeBefore = p->mode;
    p->mode = PLAYER_WAITS;
    p->saber = -1;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", restorePlayerControlAfterScript);
#else
void setPlayerSaberBladeLength(s32 length); /* the lightsaber's blade: 4096: all of it */
/* and he is played again, from where that has left him */
s32 restorePlayerControlAfterScript(void) {
    Player* p = D_8007A7A8;
    if (p->body == NULL) {
        return 0;
    }
    p->mode = p->modeBefore;
    p->step.z = 0;
    p->step.y = 0;
    p->step.x = 0;
    p->carried.z = 0;
    p->carried.y = 0;
    p->carried.x = 0;
    p->speed = 0;
    COPY_XYZ(p->at, *p->body);
    p->angles = p->body->angles;
    p->around = p->angles.y;
    p->body->flags |= 2;
    p->body->flags |= BODY_THERE;
    p->body->actor = NULL;
    if (IS_JEDI(p)) {
        /* what has been done with his lightsaber */
        if (p->saber == 0 && p->weapon == 1) {
            p->nextWeapon = 0;
            equipPendingPlayerWeapon();
        } else if (p->saber == 1) {
            p->nextWeapon = 1;
            equipPendingPlayerWeapon();
            p->bladeOut = 4096;
            setPlayerSaberBladeLength(4096);
        }
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", extinguishScriptedPlayerSaber);
#else
s32 disableChildBones(Body* b, u32 bone); /* what hangs on a bone is not drawn, */
s32 enableBodyBone(Body* b, u32 bone); /* a bone is */
/* a script has him put his lightsaber out, */
void extinguishScriptedPlayerSaber(void) {
    Player* p = D_8007A7A8;
    if (p->saber == 0) {
        return;
    }
    disableChildBones(p->body, p->handBone);
    if (p->weapon == 1) {
        playNonPositionalSound(0x8137, 0x200);
    }
    p->saber = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", igniteScriptedPlayerSaber);
#else
/* and light it */
void igniteScriptedPlayerSaber(void) {
    Player* p = D_8007A7A8;
    if (p->saber == 1) {
        return;
    }
    disableChildBones(p->body, p->handBone);
    enableBodyBone(p->body, findBodyBoneByKind(p->body, 8));
    if (p->weapon != 1) {
        playNonPositionalSound(0x8138, 0);
    }
    setPlayerSaberBladeLength(4096);
    p->saber = 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", setPlayerPositionAndHeading);
#else
void resetPlayerHeroAtPosition(SVec* at);
/* he is here now (a script, a saved game). (His body gets `to`, which he has from before: only for this frame) */
void setPlayerPositionAndHeading(SVec* at, s32 around) {
    Player* p = D_8007A7A8;
    Body* body;
    COPY_XYZ(p->at, *at);
    p->around = around;
    resetPlayerHeroAtPosition(at);
    p->angles.y = around;
    body = p->body;
    body->lastX = body->x;
    body->lastY = body->y;
    body->lastZ = body->z;
    body->x = p->to.x;
    body->y = p->to.y;
    body->z = p->to.z;
    COPY_XYZ(body->lastAngles, body->angles);
    COPY_XYZ(body->angles, p->angles);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", playPlayerSaberImpactEffects);
#else
/* sparks where the lightsaber hits something, and a sound */
void playPlayerSaberImpactEffects(SVec* at) {
    spawnImpactEffectAtCoords(0, at->x, at->y, at->z, 1);
    playNonPositionalSound(D_8007A738[3] + rand() % 3, 0);
}
#endif

void playerFrameCallbackNoOp(void) {
}

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", resetPlayerHeroAtPosition);
#else
void resetPlayerHeroAtPosition(SVec* at) {
    Player* p = D_8007A7A8;
    fillMemoryBytes(&p->hero, 0, sizeof(p->hero));
    COPY_XYZ(p->at, *at);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", isPlayerHangingFromLedge);
#else
s32 isPlayerHangingFromLedge(void) {
    return D_8007A7A8->state == STATE_HANG;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", getPlayerHero);
#else
extern Hero D_800B8448;
Hero* getPlayerHero(void) {
    return &D_800B8448;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", getPlayerForcePushStrength);
#else
/* how strong the Force's push is */
s32 getPlayerForcePushStrength(void) {
    return D_8007A7A8->pushForce;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", handleDialogMessage);
#else
/* ---- the talks (Talk): what begins and ends them; hud.c shows them ---- */
s32 clearDialogOverlay(void);
void updateDialogSelection(s32 time);
s32 drawDialogOverlay(void);
s32 saveDialogAudioState(s32 task);
s32 loadDialogAudioState(s32 what);
void endDialog(s32 speaks);
s32 releaseDialogInput(s32 important);
#define TALK_ANY 99
/* the part "Dialog" */
s32 handleDialogMessage(s32 message, s32 a, s32 b) {
    s32 answer = TASK_IGNORES;
    switch (message) {
    case MSG_BOOT:
        answer = clearDialogOverlay();
        break;
    case MSG_LEVEL:
    case MSG_LEVEL_END:
        endDialog(0);
        releaseDialogInput(TALK_ANY);
        answer = TASK_DONE;
        break;
    case MSG_QUIT:
        answer = TASK_DONE;
        break;
    case MSG_DRAW:
        updateDialogSelection(b);
        answer = drawDialogOverlay();
        break;
    case MSG_SAVE:
        answer = saveDialogAudioState(a);
        break;
    case MSG_LOAD:
        answer = loadDialogAudioState(a);
        break;
    }
    return answer;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", beginOrRefreshDialogLine);
#else
u32 strlen(const char* s);
void playDialogSpeechIfChanged(s32 text, s32 answer);
void resetDialogState(s32 all);
/* somebody says something (camera: the level's to look from; -1: none). 1: that is new */
s32 beginOrRefreshDialogLine(void* with, s32 camera, s32 text, s32 unused) {
    Talk* t = &D_800B84F4;
    s32 isNew = 0;
    /* the time it takes to read it: a twentieth of a second for each letter, but the end comes after two seconds at the earliest */
    s32 time = (strlen((char*)TALK_TEXT(text)) << 12) * 204 >> 12;
    if (t->with != with || t->unk3C != 0) {
        resetDialogState(0);
        t->with = with;
        playDialogSpeechIfChanged(text, 0);
        if (camera >= 0) {
            overrideLevelCamera(camera);
        }
        t->on = 1;
        t->answersAt = D_8009A9A0->time + time;
        isNew = 1;
    }
    t->count = 0;
    t->text = text;
    t->end = D_8009A9A0->time + (time < 8192 ? 8192 : time);
    return isNew;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", isDialogLineActive);
#else
/* is there still something to be heard (or read) of what has been said? */
s32 isDialogLineActive(void) {
    if (!D_80077B34.speechOn) {
        return D_8009A9A0->time < D_800B84F4.end;
    }
    return D_800B84F4.speech >= 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", isPlayerDialogAnswerActive);
#else
/* and of the player's answer? */
s32 isPlayerDialogAnswerActive(void) {
    if (!D_80077B34.speechOn) {
        return D_800B84F4.time > 0 && D_800B84F4.time < 2048;
    }
    return D_800B84F4.answerSpeech >= 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", playDialogSpeechIfChanged);
#else
void beginPlayerSpeech(s32 speech); /* he moves his hands as he speaks */
void startSpeechStream(s32 id, s32* over); /* speech; `over` gets -1 when it is over */
/* a text is spoken, if that is not the last one that was: the player's answer, or what the other one says */
void playDialogSpeechIfChanged(s32 text, s32 answer) {
    Talk* t = &D_800B84F4;
    TalkText* said;
    if (!D_80077B34.speechOn) {
        return;
    }
    said = &TALK_TEXTS[text];
    if (said == NULL || text == t->said) {
        return;
    }
    t->said = text;
    t->speech = -1;
    if (answer == 1) {
        t->answerSpeech = -1;
        beginPlayerSpeech(0);
        startSpeechStream(said->speech, &t->answerSpeech);
    } else {
        startSpeechStream(said->speech, &t->speech);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", playSpeechSampleIfEnabled);
#else
void playSpeechSampleIfEnabled(s32 speech) {
    if (D_80077B34.speechOn) {
        startSpeechStream(speech, NULL);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", resetDialogState);
#else
/* nothing is said, and nothing answered. all: nor is anything to be heard */
void resetDialogState(s32 all) {
    Talk* t = &D_800B84F4;
    s32 i;
    for (i = 0; i < t->count; i++) {
        t->answers[i].taken = 0;
    }
    t->count = 0;
    t->with = NULL;
    t->at = 0;
    t->chosen = -1;
    t->time = 0;
    t->unk1C = 0;
    t->blink = 0;
    t->answersAt = 0;
    t->color = ANSWER_1;
    t->answersNow = 0;
    t->unk3C = 0;
    t->asks = 0;
    if (all) {
        t->speech = -1;
        t->answerSpeech = -1;
        t->said = -1;
        t->down = 0;
        /* (when the game starts there is no level yet) */
        t->end = ((Level*)OR_RAM(D_8009A9A0))->time;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", endDialog);
#else
void clearLevelCameraOverride(void);
/* the talk is over (speaks: what is spoken goes on) */
void endDialog(s32 speaks) {
    if (speaks) {
        D_8007774C = 0;
    }
    if (releaseDialogInput(1) && D_800B84F4.asks) {
        clearLevelCameraOverride();
    }
    resetDialogState(speaks == 0);
    D_800B84F4.on = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", claimDialogInput);
#else
/* a talk takes the buttons, if none has them yet: 1 */
s32 claimDialogInput(s32 important) {
    s32 taken = 0;
    if (D_8007AAD0 == 0) {
        D_8007774C = INPUT_TALK;
        taken = 1;
    }
    if (D_8007AAD0 < important) {
        D_8007AAD0 = important;
    }
    return taken;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", releaseDialogInput);
#else
/* and gives them back, if it is not more important than this */
s32 releaseDialogInput(s32 important) {
    if (D_8007AAD0 > 0 && important >= D_8007AAD0) {
        D_8007AAD0 = 0;
        D_8007774C = 0;
        return 1;
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", hasDialogInputPriority);
#else
s32 hasDialogInputPriority(s32 important) {
    return D_8007AAD0 >= important;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/actor6", tryPrepareDialogForSpeaker);
#else
#define CAMERA_ANY 999
/* can somebody say something now? The talk before is over then */
s32 tryPrepareDialogForSpeaker(void* with, s32 camera) {
    Talk* t = &D_800B84F4;
    s32 can = 0;
    if (D_80077B34.speechOn && !t->asks && t->speech < 0) {
        endDialog(0);
        can = 1;
    }
    if (!t->on || camera == CAMERA_ANY || t->with == NULL || t->with == with) {
        t->with = NULL;
        can = 1;
    }
    return can;
}
#endif
