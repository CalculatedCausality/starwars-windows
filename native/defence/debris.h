#ifndef NATIVE_DEFENCE_DEBRIS_H
#define NATIVE_DEFENCE_DEBRIS_H

/* The two cameras share one simulation. Copy the last live pose before
   the enemy slot can be reused and draw both views from that snapshot. */
/* die(BREAK) sets time to 0xa0000; ACTOR_DEAD expires past 0xb4000.
   A held corpse starts at zero. Recycle the oldest snapshot first. */
enum { TD_WRECKS=32, TD_WRECK_TICKS=20*30, TD_BODY_TICKS=180*30 };
typedef struct {
    int kind,count,moving;
    unsigned born;
    float x,y,z,yaw,scale;
    TdDroid *model;
    FallingPart part[TD_BONES];
} TdWreck;
static TdWreck tdWreck[TD_WRECKS];
static unsigned tdNextWreck;
static void clearCastShocks(void);

static void tdClearDebris(void){
    ticks=tdNextWreck=0;
    memset(tdWreck,0,sizeof tdWreck);
    memset(fxSparks,0,sizeof fxSparks);
    memset(fxFlashes,0,sizeof fxFlashes);
    memset(fxArcs,0,sizeof fxArcs);
    fxResetParticles();
    clearCastShocks();
}
static void tdDropPieces(void){
    for(int i=0;i<TD_WRECKS;i++){
        TdWreck *w=tdWreck+i;
        if(!w->count)continue;
        if(ticks-w->born>(w->model?TD_WRECK_TICKS:TD_BODY_TICKS)){w->count=0;continue;}
        if(!w->moving)continue;
        TdDroid *d=w->model;
        w->moving=settlePieces(w->part,w->count,castRig(d),0,d->scale,NULL);
    }
}
static TdWreck *tdSnapshot(TdDroid *d,int kind,SpaceVec base,float yaw,float scale){
    TdWreck *w=tdWreck+tdNextWreck++%TD_WRECKS;
    *w=(TdWreck){.kind=kind,.model=d,.born=ticks,.x=base.x,.y=base.y,.z=base.z,
                 .yaw=yaw,.scale=scale,.moving=d!=NULL,.count=!d};
    return w;
}
static void tdLaunch(TdWreck *w,const Matrix *bones,SpaceVec offset,SVec at,int flash,unsigned mask){
    TdDroid *d=w->model;
    u32 seed=ticks*731u+(u16)at.x+((u32)(u16)at.y<<16);
    if(flash)breakFlash(&at,&seed);
    SVec shift={lroundf(offset.x),lroundf(offset.y),lroundf(offset.z)};
    w->count=breakModel(w->part,castRig(d),bones,mask&d->visible,-1,shift,(Vec){0},d->scale[2],seed,-1);
}
static int tdEnemyAttack(const TdEnemy *e){return e->attack>54?e->attack-54:e->guard;}
#include "../cast_shock.h"
static void tdBreakDroid(const TdMatch *m,int index){
    const TdEnemy *e=m->enemy+index;
    int id=tdModelId(e->kind),frame=tdFrame(!e->stun,tdEnemyAttack(e),m->tick-1+3*index);
    TdDroid *d=id==TD_MAUL?NULL:tdDroid+(id==TD_ROLLER);
    SpaceVec base=scV(e->x,e->y,.024f);
    float scale=tdModelScale(e->kind);
    if(!d){tdSnapshot(NULL,e->kind,base,e->yaw,scale);return;}
    const Matrix *bones=tdBones[id==TD_ROLLER][frame];
    const EdPreview *mesh=&tdPoses[id][frame].mesh;
    int ground=mesh->dz-lroundf(mesh->low[2]);
    float lift=(bones[0].t[2]+ground+80)*scale;
    SVec at={lroundf(e->x*TD_UNITS),lroundf(e->y*TD_UNITS),
             lroundf((tdZ(m,e->y)+lift)*TD_UNITS)};
    castDeath((CastPose){d,bones,mesh,e->kind,base,e->yaw,scale},at,e->heavyDeath);
}
static void tdDrawDebris(const TdMatch *m,int close){
    drawCastShocks(m,close);
    for(int i=0;i<TD_WRECKS;i++){
        const TdWreck *w=tdWreck+i;
        if(!w->count)continue;
        const TdDroid *d=w->model;
        if(d && d->terrain)continue; /* Drawn with the level's terrain atlas. */
        float scale=w->scale*(close?1:1.21f);
        tdCastState(w->kind);
        glPushMatrix();
        glTranslatef(w->x,w->y,w->z);
        glRotatef(-57.29578f*w->yaw,0,0,1);
        glScalef(scale,scale,scale);
        if(!d){
            const EdPreview *p=deathFrame(&tdDeath,(int)(ticks-w->born));
            glTranslatef(p->dx,p->dy,p->dz-p->low[2]+tdZ(m,w->y)/scale);
            glCallList(p->list);
        }
        for(int j=0;d && j<w->count;j++){
            const FallingPart *p=w->part+j;
            const Matrix *a=&p->pose;
            float y=w->y;
            if(p->flat)y+=scale*(cosf(w->yaw)*a->t[1]-sinf(w->yaw)*a->t[0]);
            drawCastPiece(d,p,m?tdZ(m,y)/scale:0);
        }
        glPopMatrix();
        glPopAttrib();
    }
}
#endif
