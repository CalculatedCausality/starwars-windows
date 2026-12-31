// Shared movement and trigger rules use these host effect adapters.
Body *D_800B8958;
SVec *D_800B8964;
s32 D_800B895C,D_800B8960,D_800B8968,D_800B896C,D_800B8970,D_800B8974;
s32 D_800BBCC4[4],D_800BBCD4,D_800BBCD8,D_800BBCDC,D_800BBCE0;
s32 D_8007AB5C[16];
static u32 stepSeed;
int movementRandom(void){return fxNoise(&stepSeed)&32767;}

int movementReady(Body *b){
    return b && b->skeleton && b->skeleton->anim && (unsigned)b->track<4;
}
int movementBone(Body *b,int kind,SVec *at){
    if(!movementReady(b) || !b->skeleton->bones || !at)return 0;
    Model *m=(Model*)(uintptr_t)b->skeleton->model;
    if(!m || !m->bones || !m->parts || m->boneCount<=0 || m->boneCount>255)return 0;
    int i=findBodyBoneByKind(b,kind);
    if((unsigned)i>=32 || i>=m->boneCount || m->bones[i].kind!=kind ||
       !(b->skeleton->drawn&(1u<<i)))return 0;
    int part=m->bones[i].part;
    if(part<0 || part>=m->unk0)return 0;
    getBoneBoundingSphere(b,i,at);
    return 1;
}
// sound.c:827. Keep the caller's volume intact even when the bank has no sample.
int playNonPositionalSoundAtVolume(int id,int volume,int flags){
    int saved=audioVolume;
    setCustomSoundParameter(0,volume);
    int voice=playCustomSoundEffect(-1,id&65535,NULL,NULL,flags|SND_OWN_VOLUME);
    setCustomSoundParameter(0,saved);
    return voice;
}

typedef struct {SVec at; int time,life; u32 color;} StepRing;
typedef struct {SVec at,v; int time,active; u32 from,to;} StepDrop;
static StepRing stepRings[32];
static StepDrop stepDrops[32];
static SVec stepGravity;
static int stepLife;
static u16 stepScale,stepPicture[10];
static GLuint stepTexture;

static void stepsLoad(FILE *exe){
    // Fourteen entries only. 14 is silent and 15 has no material record.
    table(exe,0x7ab88-0xf800,D_8007AB5C,14*sizeof(s32));
    for(int i=1;i<14;i++)CHECK((unsigned)D_8007AB5C[i]<(i<6?5u:9u));
    D_8007AB5C[15]=256;
    table(exe,0x792ac-0xf800,&stepGravity,sizeof stepGravity);
    int picture;
    long kind=0x7919c-0xf800+7*24;
    table(exe,kind,&picture,sizeof picture);
    table(exe,kind+4,&stepLife,sizeof stepLife);
    table(exe,kind+8,&stepScale,sizeof stepScale);
    CHECK((unsigned)picture<16 && stepLife>0 && stepLife<=65535 && stepScale && stepScale<=32767);
    table(exe,0x79018-0xf800+picture*24,stepPicture,sizeof stepPicture);
    const u16 *p=stepPicture;
    CHECK(p[0]<=240 && p[1]<=240 && p[2]==16 && p[3]==16 && p[4]<=192 && !(p[4]&63)
          && p[5]<256 && !p[6] && p[7]==2 && p[8]==1 && p[9]==1);
    memset(stepRings,0,sizeof stepRings);
    memset(stepDrops,0,sizeof stepDrops);
    memset(D_800BBCC4,0,sizeof D_800BBCC4);
    D_800BBCD4=D_800BBCD8=D_800BBCDC=D_800BBCE0=D_800B8974=0;
    stepSeed=1;
}

// effects.c:1216,1506. Only the fixed size, unrotated water drop (kind 7).
void spawnRippleRing(SVec *at,int life,u32 color){
    if(!at || life<=0)return;
    for(int i=0;i<32;i++)if(!stepRings[i].life){
        stepRings[i]=(StepRing){{at->x,at->y,at->z,0},0,life,color};
        return;
    }
}
int movementDrop(SVec *at,u32 color,SVec *v){
    if(!at || !v || !stepLife || (unsigned)D_800B6AD4>=11)return -1;
    for(int i=0;i<32;i++)if(!stepDrops[i].active){
        stepDrops[i]=(StepDrop){{at->x,at->y,at->z,0},{v->x,v->y,v->z,0},
                                0,1,D_800792FC[D_800B6AD4][1],color};
        return i;
    }
    return -1;
}
#include "clones/movement_effects.h"
#include "clones/effect_triggers.h"

static void stepsTick(void){
    int dt=D_800B7780;
    for(int i=0;i<32;i++){
        StepDrop *d=stepDrops+i;
        if(!d->active){d->time=0;continue;}
        d->time+=dt;
        if(d->time>stepLife){*d=(StepDrop){0};continue;}
        d->at.x+=d->v.x*dt>>12;
        d->at.y+=d->v.y*dt>>12;
        d->at.z+=d->v.z*dt>>12;
        d->v.x+=stepGravity.x*dt>>12;
        d->v.y+=stepGravity.y*dt>>12;
        d->v.z+=stepGravity.z*dt>>12;
        if(d->at.z<D_800B8974 && d->v.z<0){
            spawnRippleRing(&d->at,3000,0x202020);
            d->active=0; // effects.c emits the final billboard before the hit.
        }
    }
    for(int i=0;i<32;i++){
        StepRing *r=stepRings+i;
        if(r->life && (r->time+=dt>>1)>r->life)r->life=0;
    }
}

// TPAGE1, 4-bit picture and palette as in fxart.h. Allocate only on first draw.
static void stepsTexture(void){
    unsigned size;
    u8 *page=readFile(useBuilt?"TPAGE1":"modding/extracted/TPAGE1","BTP",&size);
    CHECK(page && size==32768);
    const u16 *p=stepPicture,*palette=(const u16*)(page+128*p[5]+p[4]/2);
    u8 pixels[256][4];
    for(int i=0;i<256;i++){
        int u=p[0]+i%16,v=p[1]+i/16;
        u16 c=palette[(page[128*v+u/2]>>(4*(u&1)))&15];
        for(int k=0;k<3;k++)pixels[i][k]=((c>>(5*k))&31)*255/31;
        pixels[i][3]=c?255:0;
    }
    free(page);
    glGenTextures(1,&stepTexture);
    glBindTexture(GL_TEXTURE_2D,stepTexture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,16,16,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
}
static u32 stepMix(u32 a,u32 b,int part){
    u32 c=0;
    for(int k=0;k<24;k+=8)c|=((((a>>k)&255)*(4096-part)+((b>>k)&255)*part)>>12)<<k;
    return c;
}
static void stepsDraw(void){
    for(int i=0;i<32;i++){
        const StepDrop *d=stepDrops+i;
        if(!d->time)continue;
        Vec p=fxPoint(d->at);
        int depth=fxDepth(p)-16;
        if(depth<=16 || depth>=1024)continue;
        if(!stepTexture)stepsTexture();
        int part=(d->time*(65535/stepLife)>>8)<<4;
        u32 color=stepMix(d->from,d->to,part);
        float half=(stepScale*(lookupFixedCosine(512)>>1)>>12)/192.f;
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,stepTexture);
        glBegin(GL_TRIANGLE_STRIP);
        for(int k=0;k<4;k++){
            glTexCoord2f(k&1,k>>1);
            fxVertex(fxOffset(fxOffset(p,fxRight,k&1?-half:half),fxUp,k&2?half:-half),color*2,1);
        }
        glEnd();
        glDisable(GL_TEXTURE_2D);
    }
    // effects.c:1249-1289: two successive integer fades, 16 Gouraud edges.
    for(int i=0;i<32;i++){
        const StepRing *r=stepRings+i;
        if(!r->life || (unsigned)(fxDepth(fxPoint(r->at))-8)>=1024)continue;
        int fade=((r->time<<12)/r->life)*2;
        if(fade>=4096)continue;
        u32 color=stepMix(r->color,0,fade);
        int size=r->time*r->life>>12;
        glBegin(GL_LINE_LOOP);
        for(int k=0;k<16;k++){
            Vec p=fxPoint(r->at);
            p.x+=lookupFixedSine(k*256)*size>>17;
            p.y+=lookupFixedCosine(k*256)*size>>17;
            fxVertex(p,stepMix(color,0,k*16),1);
        }
        glEnd();
    }
}
