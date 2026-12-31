// Bind the visual stream from game.h and the sine table shared with missile.h.
u32 D_8005B678;
static s16 particleSines[512];
static int fxParticleSine(int angle){return particleSines[angle&511];}
static void fxParticleNoise(u16 samples[13]){
    u32 state;
    RND_START(state);
    for(int i=0;i<13;i++){
        samples[i]=state&0x7fff;
        RND_NEXT(state);
    }
    RND_END(state);
}
static u32 stepMix(u32 a,u32 b,int part);
#include "clones/particles.h"

// Indices in the EU ParticleKind table, starting at D_800789B4. The
// missile trails have their own batched storage for large battles.
static ParticleKind fxKinds[18];
static void fxSourcesLoad(FILE *art){
    AT(Trigger,state,6);
    AT(FxPlace,flags,6);
    table(art,0x691e0,fxKinds,2*sizeof *fxKinds);
    table(art,0x69398,fxKinds+5,6*sizeof *fxKinds);
    table(art,0x69600,fxKinds+12,6*sizeof *fxKinds);
    table(art,0x6b868,particleSines,sizeof particleSines);
    CHECK(fxKinds[0].every==2 && fxKinds[0].from==0x304030 && particleSines[128]==512);
    D_8005B678=0;
    fxResetParticles();
}

static void fxSource(SVec *at,int preset,int follow){
    // Only level triggers own their fourth word. An actor can pass the
    // same cue with a temporary bone position; always copy that position.
    uintptr_t offset=(uintptr_t)at-(uintptr_t)D_8009A9A0->triggers;
    int attached=follow && offset%sizeof(Trigger)==0 &&
        offset/sizeof(Trigger)<(unsigned)D_8009A9A0->triggerCount;
    FxPlace pos={at->x,at->y,at->z,0};
    fxStartSource(attached?(FxPlace*)at:&pos,NULL,fxKinds+preset,
                  attached?SOURCE_GOES_WITH:SOURCE_ONCE);
}
