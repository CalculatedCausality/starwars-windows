#!/usr/bin/env bash
# Compile complete translation units, retaining functions reached from the
# Windows frame loop. Host services are supplied by the native executable.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
export TMPDIR="$PWD/build"
units=(actor{1..6} body task level hud object2 object1 main game_57738)
objects=()
for unit in "${units[@]}"; do
    out="build/$unit.bc"
    if [[ ! -f "$out" || src/$unit.c -nt "$out" || recovered.sh -nt "$out" || bridge.h -nt "$out" || -n $(find include -name '*.h' -newer "$out" -print -quit) ]]; then
        source=src/$unit.c
        if [[ $unit == main ]]; then
            # The original reads a freed shot after leaving the world.
            sed -e '495s/func_80024850(s);.*/func_80024850(s); s = NULL;/' \
                -e '687i\        extern void saberReturn(void*,void*); saberReturn(s,by);' "$source" > build/main-native.c
            source=build/main-native.c
        elif [[ $unit == actor6 ]]; then
            # Keep collision, motion, landing and animation setup in the game.
            sed -e '294,332c\    extern int saberNext(int); int strike=saberNext(0); if(strike<0)return 0; func_800494B8(strike);' \
                -e '347c\    extern int saberSpeed(int); func_80045AF4(saberSpeed(D_8007A378[p->strike].speed),0,64);' \
                -e '348,401c\    if(anim_marks(p,MARK_ENDED) || (p->strike>=12 && p->strike<=17 && anim_marks(p,MARK_PASSED))){\
        extern int saberNext(int); int strike=saberNext(1);\
        if(strike>=0)func_800494B8(strike); else then=ENDS;\
    }' "$source" >build/actor6-native.c
            source=build/actor6-native.c
        elif [[ $unit == actor3 ]]; then
            # Reserve the unused body word for the shooter's spawn index.
            sed -E -e '/if \(actor->spawn->what == WHAT_TANK\) \{/a\        extern int nativeTankControls(Actor*); if(nativeTankControls(actor)) return;' \
                -e 's/func_8002A814\((actor->shot|s)->body, actor->target\);/\1->body->unk80=actor->number; &/' "$source" >build/actor3-native.c
            source=build/actor3-native.c
        elif [[ $unit == actor2 ]]; then
            sed '/actor->health -= damage;/i\    extern int saberDamage(void*,void*,int); damage=saberDamage(actor,by,damage);' "$source" >build/actor2-native.c
            source=build/actor2-native.c
        elif [[ $unit == level ]]; then
            # One slot per possible live spawn. Guard indices before forming
            # pointers; the original tests the slot past the end when full.
            # A fall used to attach to slot 2 unconditionally (unset register).
            # Use the actual floor hit. NULL requests all visible collision faces.
            sed -e '975,976c\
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
                -e '1298c\            s32 index = func_800573FC();\
            if ((u32)index >= (u32)D_8007AC48 || !D_800B897C[index].used) return 0;\
            Crate* other = &D_800B897C[index];' \
                -e '1334,1337c\    if (hit.face && (FACE_FLAGS(hit.face) & FACE_CRATE)) c->lands[0] = hit.crate;' \
                -e '1355i\    if ((u32)n >= (u32)D_8007AC48) return 0;' \
                "$source" >build/level-native.c
            source=build/level-native.c
        elif [[ $unit == object1 ]]; then
            # OpenGL replaces ACT_FRAME packet writes. Preserve homing before
            # the lightning draw, use a local grenade vector and wrap trail indices.
            sed -e '143a\    s->body->unk80=-1;' \
                -e '353,360d' -e '387c\    SVec scatter, *v = \&scatter;' \
                -e '457s/at\[count\]/at[count \& 7]/' \
                -e '386,1100{ /^s32 func_8002.*(Shot\* s, s32 what) {/a\    if (what == ACT_FRAME) return 0;
                }' "$source" >build/shots-native.c
            source=build/shots-native.c
        fi
        nice -n 10 clang --target=i686-w64-mingw32 -std=gnu11 -ffreestanding -O1 \
            -fno-strict-aliasing -fwrapv -fno-inline -DTPM_PORT -DNON_MATCHING \
            -Iinclude -I. -include bridge.h -emit-llvm -c "$source" -o "$out"
    fi
    objects+=("$out")
done
nice -n 10 llvm-link-14 "${objects[@]}" -o build/all.bc
roots=func_8003289C,func_80031E2C,func_80037E0C,func_80037F94,func_80048CCC,func_80048E4C,func_80049A8C,func_80049BA4,func_800483B4,func_8004703C,func_8002AE50,func_8002C6DC
roots+=,func_80042E58,func_80042FA0,func_800462E4
roots+=,func_8004D184,func_80042D40,func_8004E200
roots+=,nativeCrateStorage,crateVisible,func_8005055C,func_80050644,func_80050814,func_8005099C,func_80050BA4,func_8005139C,func_80043B70
roots+=,func_8004C834,func_8004CD80,func_8004C5D0
roots+=,func_800256DC,func_8002585C,func_80025B2C,func_80026074,func_80026358,func_800265E0,func_800266F0,func_80026FA4
for f in $(sed -n 's/^PLAYER(\([0-9A-F]*\)).*/\1/p' player-functions.inc); do
    roots+=,func_800$f
done
roots+=,func_80035048,func_80043600,func_800471FC,func_80046BCC,func_800470C4,func_8004837C,func_80029F10,func_8002AAC8,func_8002ADF0,func_80029FC4,func_8002ABD8,func_8004479C,func_8004B63C,func_8004C4BC
roots+=,func_800241D0,func_80024918,func_80024734,func_80024850,func_80024D1C,func_8004C55C,func_8004CE50,func_8004C360,func_8004C60C
# Keep camera, effects and linked-list storage on the Windows side.
host=()
for f in 28238 28E78 2995C 29974 29980 4DFDC 4E424 4E44C 4E498 4E4F8 4E50C 4E53C 4EB80 4ED1C 4ECE8 4FCE8 578F0 57A48 58E78 58E88 59AD4; do
    host+=("--func=func_800$f")
done
nice -n 10 llvm-extract-14 --delete "${host[@]}" build/all.bc -o build/logic.bc
nice -n 10 opt-14 -internalize -internalize-public-api-list="$roots" -globaldce build/logic.bc -o build/game.bc
nice -n 10 llvm-nm-14 -u build/game.bc >build/needs.txt
nice -n 10 clang --target=i686-w64-mingw32 -O2 -c build/game.bc -o build/game.o
