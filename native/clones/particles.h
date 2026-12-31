#pragma once

// EU preset records. Each position offset and mask occupies a four-byte slot.
typedef struct {
    s32 every,count;
    s16 x,padX,y,padY,z,padZ;
    s16 randomX,padMaskX,randomY,padMaskY,randomZ,padMaskZ;
    s16 life,aging,randomLife,randomAging;
    s16 sway[6],randomSway[6]; // X/Y pairs: angle, speed, amplitude
    s16 size,randomSize,vz,randomVz;
    u32 from,to;
    s16 turnX,turnY,dragX,dragY;
} ParticleKind;
SIZE(ParticleKind,88);
AT(ParticleKind,dragX,0x54);

typedef struct {s16 x,y,z;u16 flags;} FxPlace;
typedef struct Particle {
    struct Particle *next;
    u32 from,to;
    s16 x,y,z,vx,vy,vz,dragX,dragY;
    s16 size,life,aging;
    s16 swayX,swayY,swaySpeedX,swaySpeedY,swaySizeX,swaySizeY;
} Particle;

typedef struct {
    FxPlace own,last,*source;
    ParticleKind *kind;
    Particle *first;
    SVec velocity;
    int timer,on,once;
} ParticleSource;

enum {SOURCE_GOES_WITH,SOURCE_ONCE,SOURCE_STAYS};
enum {PARTICLE_SOURCES=16,PARTICLES_MOST=256};
static ParticleSource fxSources[PARTICLE_SOURCES];
static Particle fxPool[PARTICLES_MOST],*fxFree;
static Billboard fxCloud[PARTICLES_MOST];
static int fxLive,fxCount;

static void fxResetParticles(void){
    fxLive=fxCount=0;
    memset(fxSources,0,sizeof fxSources);
    fxFree=NULL;
    for(int i=0;i<PARTICLES_MOST;i++){
        fxPool[i].next=fxFree;
        fxFree=fxPool+i;
    }
}

static FxPlace *fxStartSource(FxPlace *at,SVec *velocity,ParticleKind *kind,s32 mode){
    for(int i=0;i<PARTICLE_SOURCES;i++){
        ParticleSource *src=fxSources+i;
        if(src->on)continue;
        // A recycled slot still owns its fading list. Only replace the emitter.
        src->own=*at;
        src->source=mode==SOURCE_GOES_WITH?at:&src->own;
        src->source->flags=0;
        src->last=*src->source;
        src->velocity=velocity?*velocity:(SVec){0};
        src->kind=kind;
        src->timer=0;
        src->once=mode==SOURCE_ONCE;
        src->on=1;
        return src->source;
    }
    return NULL;
}

static void fxEmitParticle(ParticleSource *src,int x,int y,int z){
    ParticleKind *kind=src->kind;
    Particle *p=fxFree;
    fxFree=p->next;
    fxLive++;
    u16 noise[13];
    fxParticleNoise(noise);
    p->x=x+kind->x+(noise[0]&kind->randomX);
    p->y=y+kind->y+(noise[1]&kind->randomY);
    p->z=z+kind->z+(noise[2]&kind->randomZ);
    p->life=kind->life+(noise[3]&kind->randomLife);
    p->aging=kind->aging+(noise[4]&kind->randomAging);
    s16 sway[6];
    for(int i=0;i<6;i++)sway[i]=kind->sway[i]+(noise[i+5]&kind->randomSway[i]);
    p->swayX=sway[0]; p->swayY=sway[1];
    p->swaySpeedX=sway[2]; p->swaySpeedY=sway[3];
    p->swaySizeX=sway[4]; p->swaySizeY=sway[5];
    // The port consumes the size sample (11), but keeps the original preset size.
    p->size=kind->size;
    p->vz=kind->vz+(noise[12]&kind->randomVz);
    p->vx=src->velocity.x; p->vy=src->velocity.y;
    p->dragX=kind->dragX; p->dragY=kind->dragY;
    p->from=kind->from; p->to=kind->to;
    kind->sway[0]+=kind->turnX;
    kind->sway[1]+=kind->turnY;
    p->next=src->first;
    src->first=p;
}

static void fxTickSource(ParticleSource *src){
    if(!src->on)return;
    const FxPlace *at=src->source;
    if(at->flags&1){
        src->on=0;
        return;
    }
    if(++src->timer==src->kind->every){
        src->timer=0;
        int count=src->kind->count;
        int x=src->last.x*256,y=src->last.y*256,z=src->last.z*256;
        int dx=(at->x*256-x)/count,dy=(at->y*256-y)/count,dz=(at->z*256-z)/count;
        for(int i=0;i<count && fxFree;i++){
            fxEmitParticle(src,x>>8,y>>8,z>>8);
            x+=dx; y+=dy; z+=dz;
        }
    }
    src->last=*at;
    if(src->once)src->on=0;
}

static void fxSnapshotParticle(const Particle *p,int life){
    Billboard *b=fxCloud+fxCount++;
    int sway=63-(life>>2);
    b->x=p->x+((sway*fxParticleSine(2*p->swayX)*p->swaySizeX)>>19);
    b->y=p->y+((sway*fxParticleSine(2*p->swayY+128)*p->swaySizeY)>>19);
    b->z=p->z;
    u16 scale=life<128?life+32:287-life;
    u32 size=(scale?scale:1)*p->size;
    b->size=size>0xfffe?0xfffe:size;
    b->picture=life>>4;
    b->color=stepMix(p->to,p->from,life<<4);
}

static void emitAndUpdateParticles(void){
    // All emitters run before any expiring particle can return to the pool.
    for(int i=0;i<PARTICLE_SOURCES;i++)fxTickSource(fxSources+i);
    fxCount=0;
    for(int i=0;i<PARTICLE_SOURCES;i++){
        Particle **link=&fxSources[i].first;
        while(*link){
            Particle *p=*link;
            int life=p->life>255?255:p->life;
            fxSnapshotParticle(p,life);
            if(life<p->aging){
                *link=p->next;
                p->next=fxFree;
                fxFree=p;
                fxLive--;
                continue;
            }
            p->x+=p->vx; p->y+=p->vy; p->z+=p->vz;
            p->vx=p->vx*p->dragX>>8;
            p->vy=p->vy*p->dragY>>8;
            p->swayX+=p->swaySpeedX;
            p->swayY+=p->swaySpeedY;
            p->life-=p->aging;
            link=&p->next;
        }
    }
}
