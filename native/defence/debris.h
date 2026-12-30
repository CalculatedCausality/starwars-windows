#ifndef NATIVE_DEFENCE_DEBRIS_H
#define NATIVE_DEFENCE_DEBRIS_H

/* The two cameras share one simulation. Copy the last live pose before
   the enemy slot can be reused and draw both views from that snapshot. */
enum { TD_WRECKS=32, TD_WRECK_TICKS=120 };
typedef struct {
    int kind,count,moving;
    unsigned born;
    float x,y,yaw;
    FallingPart part[TD_BONES];
} TdWreck;
static TdWreck tdWreck[TD_WRECKS];
static unsigned tdNextWreck;

static void tdClearDebris(void){
    ticks=tdNextWreck=0;
    memset(tdWreck,0,sizeof tdWreck);
    memset(fxSparks,0,sizeof fxSparks);
    memset(fxFlashes,0,sizeof fxFlashes);
}
static void tdDropPieces(void){
    for(int i=0;i<TD_WRECKS;i++){
        TdWreck *w=tdWreck+i;
        if(!w->count)continue;
        if(ticks-w->born>=TD_WRECK_TICKS){w->count=0;continue;}
        if(!w->moving)continue;
        TdDroid *d=tdDroid+(w->kind==TD_ROLLER);
        w->moving=0;
        for(int j=0;j<w->count;j++)w->moving|=fallPiece(w->part+j,d->scale);
    }
}
static int tdEnemyAttack(const TdEnemy *e){return e->attack>54?e->attack-54:e->guard;}
static void tdBreakDroid(const TdMatch *m,int index){
    const TdEnemy *e=m->enemy+index;
    int id=tdModelId(e->kind),frame=tdFrame(!e->stun,tdEnemyAttack(e),m->tick-1+3*index);
    const TdDroid *d=tdDroid+(id==TD_ROLLER);
    const EdPreview *mesh=&tdPoses[id][frame].mesh;
    TdWreck *w=tdWreck+tdNextWreck++%TD_WRECKS;
    *w=(TdWreck){.kind=e->kind,.born=ticks,.x=e->x,.y=e->y,.yaw=e->yaw,.moving=1};
    int ground=mesh->dz-lroundf(mesh->low[2]);
    float lift=(d->pose[frame][0].t[2]+ground+80)*tdModelScale(e->kind);
    SVec at={lroundf(e->x*TD_UNITS),lroundf(e->y*TD_UNITS),
             lroundf((tdZ(m,e->y)+lift)*TD_UNITS)};
    u32 seed=ticks*731u+(u16)at.x+((u32)(u16)at.y<<16);
    breakFlash(&at,&seed);
    for(int j=1;j<tdActors[id].bones;j++){
        if(!d->list[j])continue;
        FallingPart *p=w->part+w->count++;
        p->bone=j;
        p->pose=d->pose[frame][j];
        p->pose.t[0]+=mesh->dx;
        p->pose.t[1]+=mesh->dy;
        p->pose.t[2]+=ground;
        breakImpulse(p,&seed);
        launchPiece(p,d->shape+j,0,d->scale[2]);
    }
}
static void tdDrawDebris(const TdMatch *m,int close){
    for(int i=0;i<TD_WRECKS;i++){
        const TdWreck *w=tdWreck+i;
        if(!w->count)continue;
        const TdDroid *d=tdDroid+(w->kind==TD_ROLLER);
        float scale=tdModelScale(w->kind)*(close?1:1.21f);
        tdCastState(w->kind);
        glPushMatrix();
        glTranslatef(w->x,w->y,.024f);
        glRotatef(-57.29578f*w->yaw,0,0,1);
        glScalef(scale,scale,scale);
        for(int j=0;j<w->count;j++){
            const FallingPart *p=w->part+j;
            const Matrix *a=&p->pose;
            float y=w->y;
            if(p->flat)y+=scale*(cosf(w->yaw)*a->t[1]-sinf(w->yaw)*a->t[0]);
            GLfloat mat[16]={0};
            for(int k=0;k<3;k++){
                for(int n=0;n<3;n++)mat[4*k+n]=a->m[k][n]/4096.f;
                mat[12+k]=a->t[k];
            }
            mat[14]+=tdZ(m,y)/scale;mat[15]=1;
            glPushMatrix();
            glMultMatrixf(mat);
            glCallList(d->list[p->bone]);
            glPopMatrix();
        }
        glPopMatrix();
        glPopAttrib();
    }
}
#endif
