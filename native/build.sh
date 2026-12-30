#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
# Advance all four meters at the simulation rate. A replay or a capture
# can run thousands of ticks before the first draw.
status_code(){
    sed -n '506,511p;519,546p;/^static void drawPlayerHealth(/,/^}/p' src/hud.c | sed 's/\bfollow(/hudFollow(/g'
    echo 'static void statusTick(s32 time){'
    sed -n '/D_800B8620 = follow(/,/D_800B861C += time;/p' src/hud.c | sed 's/follow(/hudFollow(/g'
    echo '    if(cinematicBars)return;'
    sed -n '/if (brighten(&D_800B85FC,/,/^        break;$/ {
        /if (D_800B85FC != 0) {/i\
} static void statusDraw(void){s32 bright;u8 color[4];
        /^        break;$/!p
    }' src/hud.c
    echo '}'
}
if [[ ${1:-} == --status ]]; then
    status_code
    exit
fi
# Keep effects.c's source lifetime, emission, drift and animation. Replace
# the packet writer with a snapshot for redraws. A reused source must not
# resize the fading particles from its previous effect. Coordinates can be
# negative, so use multiplication for the fixed-point conversion.
particle_code(){
    sed -n '
        420,469p;471,473p;479p
        479a\
static Particle fxPool[PARTICLES_MOST], *fxFree;\
static Billboard fxCloud[PARTICLES_MOST];\
static int fxCount;
        511a\    fxCount=0;
        511,516p
        528a\            Billboard *b=fxCloud+fxCount++;
        528,546p
        546a\            b->picture=life>>4; b->color=stepMix(p->to,p->from,life<<4);
        556,578p;582,583p
        589,591p;593,675p;681,716p
    ' src/effects.c | sed \
        -e 's/\bPlace\b/FxPlace/g;s/^extern /static /;s/^void /static void /' \
        -e 's/^FxPlace\* startParticleSource/static FxPlace* fxStartSource/' \
        -e 's/ << 8/ * 256/g' \
        -e 's/p = allocateGameMemory(sizeof(Particle));/p = fxFree; if(p)fxFree=p->next;/' \
        -e 's/freeGameMemory(p);/p->next=fxFree; fxFree=p;/' \
        -e 's/size = b->size \* src->kind->size;/size = b->size * p->unkC;/' \
        -e 's/p->unkC = kind->size + RANDOM(kind->randomSize);/p->unkC = kind->size;/'
    echo '#undef RANDOM'
}
if [[ ${1:-} == --particles ]]; then
    particle_code
    exit
fi
mkdir -p build
# Invalidate the previous receipt even if compilation fails before linking.
if [[ ${1:-} != --includes ]]; then
    : >build/level.exe.sha256
fi
{
    sed -n '415,417p;428,449p;768,810p;843,851p;857,861p;869,877p;883,888p' src/sound.c
    sed -n '248,276p' src/body.c
} >build/audio.inc
# Select only the relocation routines, leaving CD, sound and GPU calls out.
sed -n '1,4p;67p;161,263p;286,308p' src/load.c >build/relocate.inc
sed -n '90,118p;124,131p;137,150p;156,161p' src/sound.c >build/ground.inc
# World state and animation keys. Native interpolation replaces the GTE;
# no temporary console drawing links are inserted into the block table.
{
    sed -n '158p;1726,1785p;1824p;1994,2103p;2136,2175p' src/hand1.c
    cat <<'EOF'
#define BLEND(field,bit,base) do { int to=(what & bit)?*next++:(base); p->field+=((to-p->field)*part)>>12; } while(0)
        BLEND(x,KEY_X,x0); BLEND(y,KEY_Y,y0); BLEND(z,KEY_Z,z0);
        if(piece & PIECE_TURNS){
            BLEND(a,KEY_A,0); BLEND(b,KEY_B,0); BLEND(c,KEY_C,0);
        }
#undef BLEND
EOF
    sed -n '2199,2201p;2994,2999p;3000i\    worldChanged=1;
    3000,3005p;3013p;3015,3023p' src/hand1.c
    sed -n '11,27p;33,43p' src/sound.c | sed 's/D_8009A9A4\[/((u32*)D_8009A9A4)[/g;s/(what\[0\] \& 0xFFFFFF)/what[0]/;s/ADDR24(what\[0\])/(u32*)what[0]/'
} >build/moving.inc
status_code >build/status.inc
particle_code >build/particles.inc
# Animation timing, key interpolation and bone composition. Keep the full
# native model pointer, and avoid deriving keys from inactive null tracks.
{
    sed -n '367,370p;376,381p;387,394p;409,413p;419,469p;475,506p;512,519p' src/anim.c
    sed -n '332,361p' src/anim.c
    sed -n '294,309p;315,472p;473s/anim->keys/anim ? anim->keys : NULL/p;474,505p;506s/ADDR24(s->model)/(Model*)s->model/p;507,520p;541,545p;551,575p;581,607p;613,629p' src/game_57738.c
} >build/animation.inc
if [[ ${1:-} == --includes ]]; then exit 0; fi
export TMPDIR="$PWD/build" TEMP="$(wslpath -w "$PWD/build")"
export TMP="$TEMP"
cc=../toolchain/bin/i686-w64-mingw32-clang.exe
bash recovered.sh
export WSLENV="TEMP:TMP:${WSLENV:-}"
flags=(-O2 -std=gnu11 -fwrapv -fno-strict-aliasing -ffunction-sections -fdata-sections -Iinclude -I. -DNON_MATCHING -DTPM_PORT)
nice -n 10 "$cc" "${flags[@]}" -c viewer.c -o build/viewer.o
nice -n 10 "$cc" "${flags[@]}" -c editor/main.c -o build/editor.o
nice -n 10 "$cc" build/viewer.o build/editor.o build/game.o -o build/level.exe -lopengl32 -lgdi32 -luser32 -lwinmm -Wl,--gc-sections,-Map,build/level.map
sha256sum build/level.exe >build/level.exe.sha256
