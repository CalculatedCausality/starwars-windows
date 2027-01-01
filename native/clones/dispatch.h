#pragma once

// Saved states and transitions use these arrays by identity. Restore their
// contents in place, including the terminator, whenever the tables reload.
static void resetPlayerDispatch(void){
#define RESET(state,...) do { \
    static const PlayerFunc slots[]={__VA_ARGS__,USUAL_ALL}; \
    _Static_assert(sizeof slots==sizeof state,"Player state size: " #state); \
    memcpy(state,slots,sizeof slots); \
} while(0)
    RESET(D_8007A7AC,checkPlayerDeath,updatePlayerTimersAndAction,handlePlayerMovementStick,
          applyPlayerSlopeMotion,playerFrameCallbackNoOp,handlePlayerJumpSidestepAndUse,
          handlePlayerWeaponInput,computePlayerMovementStep,resolvePlayerGroundAndWater,
          resolvePlayerGroundedWallCollisions,resolvePlayerBodyCollisions,
          updateLevelAndCameraFromPlayer,commitPlayerBodyTransform);
    RESET(STATE_STAND,USUAL,USUAL,USUAL,USUAL,updatePlayerStandWalkRun);
    RESET(STATE_SWIM,USUAL,USUAL,handlePlayerSwimStick,applyPlayerGroundMotion,
          updatePlayerSwim,NOTHING,NOTHING,USUAL,NOTHING);
    RESET(STATE_SLIDE,USUAL,USUAL,USUAL,NOTHING,updatePlayerSlopeSlide,NOTHING,NOTHING,NOTHING);
    RESET(STATE_SABRE_ATTACK,USUAL,USUAL,USUAL,USUAL,updatePlayerSaberAttack,NOTHING,NOTHING);
    RESET(STATE_PANAKA_ATTACK,USUAL,USUAL,USUAL,USUAL,updatePanakaUnarmedAttack,NOTHING,NOTHING);
    RESET(STATE_PUSH_BLOCK,USUAL,USUAL,USUAL,NOTHING,updatePlayerCratePushPull,
          NOTHING,NOTHING,NOTHING,USUAL,NOTHING);
    RESET(STATE_JUMP,NOTHING,USUAL,USUAL,NOTHING,updatePlayerJump,
          NOTHING,USUAL,USUAL,NOTHING,resolvePlayerAirborneCollisions);
    RESET(STATE_JEDI_JUMP,NOTHING,USUAL,USUAL,NOTHING,updatePlayerJediJump,
          tryBeginPlayerMidairAttack,USUAL,USUAL,NOTHING,resolvePlayerAirborneCollisions);
    RESET(STATE_FALL,NOTHING,USUAL,USUAL,NOTHING,updatePlayerFallAndLanding,
          tryBeginPlayerMidairAttack,USUAL,USUAL,tryBeginPlayerLedgeGrab,resolvePlayerAirborneCollisions);
    RESET(STATE_HANG,NOTHING,USUAL,NOTHING,NOTHING,updatePlayerLedgeHang,
          NOTHING,NOTHING,NOTHING,NOTHING,NOTHING);
    RESET(STATE_SIDLE,USUAL,USUAL,NOTHING,USUAL,updatePlayerSidestepOrRoll,NOTHING);
    RESET(STATE_FIXED_JUMP,NOTHING,USUAL,NOTHING,NOTHING,updatePlayerFixedJump,
          NOTHING,NOTHING,USUAL,NOTHING,NOTHING,NOTHING);
    RESET(STATE_DEATH,NOTHING,USUAL,NOTHING,NOTHING,updatePlayerDeath,
          NOTHING,NOTHING,NOTHING,NOTHING,NOTHING,NOTHING,USUAL,USUAL);
    RESET(STATE_TRIPOD_GUN,NOTHING,USUAL,NOTHING,NOTHING,updatePlayerTripodGun,
          NOTHING,NOTHING,NOTHING,NOTHING,NOTHING,NOTHING);
#undef RESET
}

// Draw-only effects and shots without a gameplay action retain NULL.
static const ShotAction shotActions[41]={
    [5]=handleGrenadeShot,
    [8]=handleMissileShot,
    [9]=handleMissileShot,
    [10]=handleThermalDetonatorShot,
    [11]=handleForceWaveShot,
    [12]=handleLightningBallShot,
    [18]=handleForceWaveShot,
    [19]=handleSpinShot,
    [23]=handleMissileShot,
    [24]=aimAndDrawHomingLightningShot,
    [30]=handleExplosionSphereShot,
};
