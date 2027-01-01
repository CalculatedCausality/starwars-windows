/* Cosmetic actors have no Body, contacts, path or shot pool. Keep the
   sampled matrices, never an enemy pointer (slots may be reused next tick). */
#include "clones/shock_motion.h"
enum { CAST_CHARGES=12 };
typedef struct {
    TdDroid *model;
    const Matrix *bones;
    const EdPreview *mesh;
    int kind;
    SpaceVec base;
    float yaw,scale;
} CastPose;
typedef struct {
    NativeShock charge;
    Actor motion;
    CastPose pose;
    int slot,shot;
    SVec at,aim;
    u32 seed;
} CastShock;
static CastShock castShocks[CAST_CHARGES];
static void clearCastShocks(void){memset(castShocks,0,sizeof castShocks);}
static s32 castRoll(u32 *seed){return fxNoise(seed)&4095;}
static int castBone(CastShock *c){
    TdDroid *d=c->pose.model;
    return shockVisibleBone(NULL,d->visible,d->bones,fxNoise(&c->seed));
}
static CastShock *castCharge(CastPose pose,int slot,u32 seed,int life){
    for(int i=0;i<CAST_CHARGES;i++){
        CastShock *c=castShocks+i;
        if(c->charge.left>0)continue;
        *c=(CastShock){.slot=slot,.pose=pose,.seed=seed,
            .charge={.color=SHOCK_COLOR,.left=life,.life=life,.every=SHOCK_INTERVAL}};
        for(int j=0;j<4;j++)shockAttach(&c->charge,castBone(c));
        c->motion.turnSpeed=64;
        shockStartMotion(&c->motion,256);
        return c;
    }
    return NULL;
}
static SpaceVec castOffset(const CastPose *p){
    return scV(p->mesh->dx,p->mesh->dy,p->mesh->dz-p->mesh->low[2]);
}
static void castRelease(CastPose p,SVec at){
    if(p.kind==TD_ROLLER)spawnTriggeredEffect(&at,22);
    TdWreck *w=tdSnapshot(p.model,p.kind,p.base,p.yaw,p.scale);
    tdLaunch(w,p.bones,castOffset(&p),at,1,~0u);
}
static void castDeath(CastPose p,SVec at,int heavy){
    u32 seed=ticks*731u+(u16)at.x+((u32)(u16)at.y<<16);
    /* At most one normal contact interval before breakup. A full visual
       pool always falls back to the immediate death. */
    if(!heavy && fxNoise(&seed)%3==0){
        CastShock *c=castCharge(p,-1,seed,SHOCK_INTERVAL);
        if(c){c->at=at;return;}
    }
    castRelease(p,at);
}
static CastShock *castLive(int slot){
    for(int i=0;i<CAST_CHARGES;i++)
        if(castShocks[i].charge.left>0 && castShocks[i].slot==slot)return castShocks+i;
    return NULL;
}
static int castStunned(const TdEnemy *e){
    return e->hp && e->kind!=TD_MAUL && (e->stun || e->slow || e->electricUntil>ticks);
}
static void tickCastShocks(const TdMatch *m){
    int elapsed=tickDelta(ticks);
    for(int i=0;i<CAST_CHARGES;i++){
        CastShock *c=castShocks+i;
        if(c->charge.left<=0)continue;
        if(c->slot>=0 && (!m || !castStunned(m->enemy+c->slot)))c->charge.left=0;
        if(shockClock(&c->charge,elapsed))c->charge.timer=c->charge.every;
        if(c->charge.left<=0 && c->slot<0)castRelease(c->pose,c->at);
    }
    if(m)for(int j=0;j<TD_CAP;j++){
        const TdEnemy *e=m->enemy+j;
        if(!castStunned(e))continue;
        int id=tdModelId(e->kind),frame=tdFrame(id!=TD_ROLLER,0,ticks+3*j);
        int roller=id==TD_ROLLER;
        CastPose p={tdDroid+roller,tdBones[roller][frame],&tdPoses[id][frame].mesh,
                    e->kind,scV(e->x,e->y,.024f),e->yaw,tdModelScale(e->kind)};
        CastShock *c=castLive(j);
        if(c)c->pose=p;
        else castCharge(p,j,ticks*731u+j,SHOCK_LIFE);
    }
    for(int i=0;i<CAST_CHARGES;i++){
        CastShock *c=castShocks+i;
        if(c->charge.left<=0)continue;
        shockAttach(&c->charge,castBone(c));
        Actor *a=&c->motion;
        if(a->time!=INT_MAX)a->time+=elapsed;
        a->v.x=a->v.y=0;
        int heading;
        if(c->shot)c->shot--;
        if(shockMotion(a,256,1,castRoll,&c->seed,NULL,&heading)){
            c->aim=shockAim(a,castRoll,&c->seed);
            c->shot=4;
        }
        a->angle=heading;
    }
}
static CastPose castPosition(const CastShock *c,const TdMatch *m,int close){
    CastPose p=c->pose;
    const Actor *a=&c->motion;
    float cs=cosf(p.yaw),sn=sinf(p.yaw);
    p.base.x+=(cs*a->v.x+sn*a->v.y)/1024.f;
    p.base.y+=(cs*a->v.y-sn*a->v.x)/1024.f;
    p.yaw-=a->angle/651.89865f;
    if(m)p.base.z+=tdZ(m,p.base.y);
    if(!close)p.scale*=1.21f;
    return p;
}
static void drawCastShocks(const TdMatch *m,int close){
    for(int i=0;i<CAST_CHARGES;i++){
        const CastShock *c=castShocks+i;
        if(c->charge.left<=0)continue;
        CastPose p=castPosition(c,m,close);
        SpaceVec offset=castOffset(&p);
        tdCastState(p.kind);
        glPushMatrix();
        glTranslatef(p.base.x,p.base.y,p.base.z);
        glRotatef(-57.29578f*p.yaw,0,0,1);
        glScalef(p.scale,p.scale,p.scale);
        glTranslatef(offset.x,offset.y,offset.z);
        glCallList(p.mesh->list);
        glPopMatrix();glPopAttrib();
    }
}
static void castArcs(const TdMatch *m,int close){
    for(int i=0;i<CAST_CHARGES;i++){
        const CastShock *c=castShocks+i;
        if(c->charge.left<=0)continue;
        CastPose p=castPosition(c,m,close);
        float cs=cosf(p.yaw),sn=sinf(p.yaw);
        SpaceVec offset=castOffset(&p);
        Vec points[4];
        for(int k=0;k<4;k++){
            int j=c->charge.bones[k];
            const ModelPart *shape=p.model->shape+j;
            SVec b=shape->center;
            Vec v=transform(p.bones+j,b.x,b.y,b.z);
            float x=v.x+offset.x,y=v.y+offset.y;
            Vec at={(p.base.x+p.scale*(cs*x+sn*y))*TD_UNITS,
                    (p.base.y+p.scale*(cs*y-sn*x))*TD_UNITS,
                    (p.base.z+p.scale*(v.z+offset.z))*TD_UNITS};
            points[k]=fxOffset(at,fxForward,-min(48,shape->radius));
        }
        fxShockArcs(&c->charge,points,i);
        if(c->shot){
            SpaceVec d=spaceForward(c->pose.yaw-c->aim.y/651.89865f,c->aim.x/651.89865f);
            Vec dir={d.x,d.y,d.z};
            Vec start=fxOffset(points[0],dir,90*(4-c->shot));
            fxBeam(start,fxOffset(start,dir,108),6,0x2040ff,1,.4f);
        }
    }
}
