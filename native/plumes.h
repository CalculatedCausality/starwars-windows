// Only the visual generator from game.h advances in effects.c. The actor,
// shot and movement random streams are independent of particle counts.
u32 D_8005B678;
static u32 stepMix(u32 a,u32 b,int part);
#include "build/particles.inc"

// Indices in the EU ParticleKind table, starting at D_800789B4. The
// missile trails have their own batched storage for large battles.
static ParticleKind fxKinds[18];
static void fxSourcesLoad(FILE *art){
    SIZE(ParticleKind,88);
    AT(Trigger,state,6);
    AT(FxPlace,flags,6);
    table(art,0x691e0,fxKinds,2*sizeof *fxKinds);
    table(art,0x69398,fxKinds+5,6*sizeof *fxKinds);
    table(art,0x69600,fxKinds+12,6*sizeof *fxKinds);
    table(art,0x6b868,D_8007B03C,sizeof D_8007B03C);
    CHECK(fxKinds[0].every==2 && fxKinds[0].from==0x304030 && D_8007B03C[128]==512);
    fxCount=D_800B4EF8=D_8005B678=0;
    memset(D_800B4F08,0,sizeof D_800B4F08);
    fxFree=NULL;
    for(int i=0;i<PARTICLES_MOST;i++){
        fxPool[i].next=fxFree;
        fxFree=fxPool+i;
    }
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
