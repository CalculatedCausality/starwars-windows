#!/usr/bin/env bash
# Compile complete translation units, retaining functions reached from the
# Windows frame loop. Host services are supplied by the native executable.
set -euo pipefail
cd "$(dirname "$0")"
# Share the exact platform substitutions with the portable simulations.
# Widen each product before summing, for both trigger entry and rearming.
# SOURCE_GOES_WITH clears the place's flags (effects.c). Only a proximity
# dispatch owns a Trigger; actor cues give the same routine a bone position.
level_effects(){
    sed -e '482,500s/ \* / * 1LL * /g' \
        -e '503a\            if (what == 6 || what == 11 || what == 23 || what == 25) t->state = 0;' \
        -e '527i\extern int movementRandom(void), movementReady(Body*), movementBone(Body*,int,SVec*), movementDrop(SVec*,u32,SVec*);' \
        -e '523,926s/rand()/movementRandom()/g' \
        -e '596,597c\        if (movementDrop(at,color,&v)==-1) {' \
        -e '604c\    SVec local={0}, *at=&local;' \
        -e '640c\    if(!movementBone(D_800B8958,kind,&at))return;' \
        -e '676i\    if(!movementReady(body))return;'
}
if [[ ${1:-} == --level-effects ]]; then
    level_effects <src/level.c
    exit
fi
build=build
target=i686-w64-mingw32
extra=()
if [[ ${1:-} == --web ]]; then
    build=build/web
    target=wasm32-unknown-emscripten
    extra=(-Drand=tpmRand -Dsrand=tpmSrand)
fi
mkdir -p "$build"
export TMPDIR="$PWD/$build"
units=(actor{1..6} body task level hud object2 object1 main game_57738)
objects=()
for unit in "${units[@]}"; do
    out="$build/$unit.bc"
    if [[ ! -f "$out" || src/$unit.c -nt "$out" || recovered.sh -nt "$out" || bridge.h -nt "$out" || rt_gte.h -nt "$out" || -n $(find include -name '*.h' -newer "$out" -print -quit) ]]; then
        source=src/$unit.c
        if [[ $unit == main ]]; then
            # The original reads a freed shot after leaving the world.
            sed -e '495s/destroyShot(s);.*/destroyShot(s); s = NULL;/' \
                -e '687i\        extern void saberReturn(void*,void*); saberReturn(s,by);' "$source" > "$build/main-native.c"
            source="$build/main-native.c"
        elif [[ $unit == actor6 ]]; then
            # Keep collision, motion, landing and animation setup in the game.
            sed -e '294,332c\    extern int saberNext(int); int strike=saberNext(0); if(strike<0)return 0; startPlayerMeleeStrike(strike);' \
                -e '347c\    extern int saberSpeed(int); easePlayerSpeedLimits(saberSpeed(D_8007A378[p->strike].speed),0,64);' \
                -e '348,401c\    if(anim_marks(p,MARK_ENDED) || (p->strike>=12 && p->strike<=17 && anim_marks(p,MARK_PASSED))){\
        extern int saberNext(int); int strike=saberNext(1);\
        if(strike>=0)startPlayerMeleeStrike(strike); else then=ENDS;\
    }' -e '1287s/PLAYER_WAITS/PLAYER_WAITS || p->mode == PLAYER_FADES/' \
                -e '1445c\    return \&D_8007A7A8->hero;' "$source" >"$build/actor6-native.c"
            source="$build/actor6-native.c"
        elif [[ $unit == actor3 ]]; then
            # Reserve the unused body word for the shooter's spawn index.
            sed -E -e '/if \(actor->spawn->what == WHAT_TANK\) \{/a\        extern int nativeTankControls(Actor*); if(nativeTankControls(actor)) return;' \
                -e 's/setBodyTarget\((actor->shot|s)->body, actor->target\);/\1->body->unk80=actor->number; &/' "$source" >"$build/actor3-native.c"
            source="$build/actor3-native.c"
        elif [[ $unit == actor2 ]]; then
            sed '/actor->health -= damage;/i\    extern int saberDamage(void*,void*,int); damage=saberDamage(actor,by,damage);' "$source" >"$build/actor2-native.c"
            source="$build/actor2-native.c"
        elif [[ $unit == level ]]; then
            # One slot per possible live spawn. Guard indices before forming
            # pointers; the original tests the slot past the end when full.
            # A fall used to attach to slot 2 unconditionally (unset register).
            # Use the actual floor hit. NULL requests all visible collision faces.
            # Wasm imports are typed. Both recovered units ignore the return
            # value, so use the viewer's actual void particle declarations.
            sed -e 's/^void\* spawnSparkBurst(/void spawnSparkBurst(/' -e '975,976c\
static u32 CRATES;\
static Crate *D_800B897C;\
void nativeCrateStorage(void *slots, u32 count) { D_800B897C = slots; CRATES = count; }' \
                -e '977a\
s32 crateVisible(s32 n) {\
    return (u32)n < (u32)D_8007AC48 && D_800B897C[n].used && !D_800B897C[n].hidden;\
}' \
                -e '1045,1050c\    if (n >= CRATES) return;' \
                -e '1144s/|| !NEAR/|| (at \&\& (!NEAR/' \
                -e '1145s/1280))/1280))))/' \
                -e '1242s/on >= 0/on >= 0 \&\& on < D_8007AC48 \&\& on != c->number \&\& D_800B897C[on].used/' \
                -e '1298c\            s32 index = getLastHitCrateIndex();\
            if ((u32)index >= (u32)D_8007AC48 || !D_800B897C[index].used) return 0;\
            Crate* other = &D_800B897C[index];' \
                -e '1334,1337c\    if (hit.face && (FACE_FLAGS(hit.face) & FACE_CRATE)) c->lands[0] = hit.crate;' \
                -e '1355i\    if ((u32)n >= (u32)D_8007AC48) return 0;' \
                "$source" | level_effects >"$build/level-native.c"
            source="$build/level-native.c"
        elif [[ $unit == object1 ]]; then
            # OpenGL replaces ACT_FRAME packet writes. Preserve homing before
            # the lightning draw, use a local grenade vector and wrap trail indices.
            sed -e 's/^s32 stopParticleSource(/void stopParticleSource(/' \
                -e '/^    s->body->side = side;$/a\    s->body->unk80=-1;' \
                -e '/^s32 aimAndDrawHomingLightningShot(/,/^}/ { /loadCachedWorldViewMatrix();/,/^        }/d; }' \
                -e '/^s32 handleGrenadeShot(/,/^}/s/SVec\* const v = SCRATCH(0);/SVec scatter, *v = \&scatter;/' \
                -e 's/own\.trail\.at\[count\]/own.trail.at[count \& 7]/' \
                -e '/^s32 handleGrenadeShot(/,/^s32 drawSingleBoltShot(/{ /^s32 \w*(Shot\* s, s32 what) {/a\    if (what == ACT_FRAME) return 0;
                }' "$source" >"$build/shots-native.c"
            source="$build/shots-native.c"
        elif [[ $unit == game_57738 ]]; then
            # Record the same winner as the original ledge face, including ties.
            sed '/D_80057734 = f->face;/a\                extern unsigned char nativeLedgeTag; nativeLedgeTag = f->corners[0].pad;' "$source" >"$build/game_57738-native.c"
            source="$build/game_57738-native.c"
        fi
        nice -n 10 clang --target="$target" "${extra[@]}" -std=gnu11 -ffreestanding -O1 \
            -fno-strict-aliasing -fwrapv -fno-inline -DTPM_PORT -DNON_MATCHING \
            -Iinclude -I. -include bridge.h -emit-llvm -c "$source" -o "$out"
    fi
    objects+=("$out")
done
nice -n 10 llvm-link-14 "${objects[@]}" -o "$build/all.bc"
roots=runActorScript,updateActors,spawnNearbyActors,createActorFromSpawn,tryBeginPlayerSaberAttack,updatePlayerSaberAttack,beginPlayerJediJump,updatePlayerJediJump,updatePlayerStandWalkRun,updatePlayerShotBlock,processBodyContacts,checkBodyPairContact
roots+=,updatePlayerProcess,spawnPlayer,equipPendingPlayerWeapon
roots+=,applyLevelScriptEffect,requestPlayerCharacterChange,decreasePlayerHealth
roots+=,nativeCrateStorage,crateVisible,initializeCratePool,registerActorCrate,unregisterActorCrate,collectNearbyCrateFaces,updateCratePhysics,tryPushCrate,handlePlayerItemPickup
roots+=,updateDialogSelection,areDialogAnswersReady,claimDialogInput
roots+=,aimAndDrawHomingLightningShot,handleGrenadeShot,handleSpinShot,handleLightningBallShot,handleThermalDetonatorShot,handleMissileShot,handleExplosionSphereShot,handleForceWaveShot
for f in $(sed -n 's/^PLAYER(\(\w*\)).*/\1/p' player-functions.inc); do
    roots+=,$f
done
roots+=,handleActorTouch,handlePlayerTouch,updatePlayerMeleeBlock,tryBeginPlayerShotBlock,tryBeginPlayerMeleeBlock,enterPlayerStandState,createBody,assignBodyKind,destroyBody,playBodyAnimation,findBodyBoneByKind,updatePlayerAttackAndJumpTimers,endPlayerMeleeStrike,resetDialogState
roots+=,updateShotFlight,handleShotTouch,dispatchShotFrameEvents,destroyShot,fireShot,endDialog,extendDialogTimeout,isDialogLineActive,releaseDialogInput
roots+=,notifyBodyOfContact,getBoneBoundingSphere,resolveShotImpact
roots+=,updatePlayerMovementEffects,updateEffectTriggers
roots+=,createActorWithKind,despawnActor,aimAndFireActorWeapon,advanceActorScriptAnimation,resolveActorTarget
# Keep camera, effects and linked-list storage on the Windows side.
host=()
for f in addWorldLight setCameraTarget overrideLevelCamera clearLevelCameraOverride configureLevelCamera switchPlayerInventory releaseObjectList copyListCursor prependListItem firstListItem nextListItem removeListItem spawnImpactEffectAtCoords spawnTriggeredEffect spawnImpactEffectAtPoint updateActorGroundLighting slideAlongWall rotateVectorByTranspose rotateByTransposeAndTranslate buildEulerTransformMatrix; do
    host+=("--func=$f")
done
nice -n 10 llvm-extract-14 --delete "${host[@]}" "$build/all.bc" -o "$build/logic.bc"
nice -n 10 opt-14 -internalize -internalize-public-api-list="$roots" -globaldce "$build/logic.bc" -o "$build/game.bc"
nice -n 10 llvm-nm-14 -u "$build/game.bc" >"$build/needs.txt"
nice -n 10 clang --target="$target" -O2 -c "$build/game.bc" -o "$build/game.o"
