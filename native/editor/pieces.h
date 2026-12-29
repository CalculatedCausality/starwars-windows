#ifndef ED_PIECES_H
#define ED_PIECES_H

#include "document.h"

/* A view of a validated document at its authored positions. Keep the event
   index separate from the piece ordinal (including hidden pieces) used by
   missionRock. No fabricated block slots or changes to the terrain mesh. */
typedef struct {
    int (*emit)(void *,const EdTriangle *,int);
    void *ctx;
    int event;
} EdPieceSink;

typedef struct {
    int kind,texture;
    uint32_t flags;
    const uint8_t *uv;
} EdPieceMaterial;

static int edPieceMaterial(const EdDoc *d,const char *value,EdPieceMaterial *m){
    const uint8_t *lvl=d->now.lvl;
    if(!lvl || d->now.size<24 || d->terrain.materials<2 ||
       !edMisNumber(value,1,d->terrain.materials-1,&m->kind) ||
       !edMisMaterial(lvl,d->now.size,m->kind))return 0;
    const uint8_t *world=lvl+edWord(lvl+0x14);
    const uint8_t *mat=world+28+edWord(world+12)+8u*m->kind;
    m->flags=edWord(mat);
    m->texture=edWord(mat+4)&4095;
    m->uv=world+28+edWord(world+8)+24*m->texture+4;
    return 1;
}

/* viewer.c polygon order. A null fourth corner is a single triangle. */
static int edPieceQuad(const EdPieceSink *s,EdPieceMaterial m,const EdVertex *a,
                       const EdVertex *b,const EdVertex *c,const EdVertex *last){
    const EdVertex *v[]={a,b,c,last};
    static const int order[]={0,1,2,2,1,3};
    EdTriangle t={.flags=m.flags,.kind=m.kind,.texture=m.texture,.slot=-1};
    for(int i=0;i<(last?6:3);i+=3){
        for(int j=0;j<3;j++){
            int k=order[i+j];
            t.p[j]=*v[k];
            t.p[j].u=m.uv[2*k];
            t.p[j].v=m.uv[2*k+1];
        }
        if(!s->emit(s->ctx,&t,s->event))return 0;
    }
    return 1;
}

/* Quantise shared tile boundaries once in world space. EdVertex stores
   integers, while the runtime interpolates fractional tile widths. */
static int edPieceFace(const EdPieceSink *s,EdPieceMaterial mat,int axis,int x,int y,int z,
                       int width,int height){
    int n=(abs(width)+255)/256,m=(abs(height)+255)/256;
    for(int i=0;i<n;i++)for(int j=0;j<m;j++){
        EdVertex p[4];
        for(int k=0;k<4;k++){
            int u=(int)lround(x+(double)width*(i+(k&1))/n);
            int v=(int)lround(y+(double)height*(j+(k>>1))/m);
            if(axis==0)p[k]=(EdVertex){z,u,v,0,0};
            else if(axis==1)p[k]=(EdVertex){u,z,v,0,0};
            else p[k]=(EdVertex){u,v,z,0,0};
        }
        if(!edPieceQuad(s,mat,p,p+1,p+2,p+3))return 0;
    }
    return 1;
}

static int edPieceRock(const EdPieceSink *s,const EdEvent *e,int index,
                       EdPieceMaterial top,EdPieceMaterial side){
    static const float rim[7][3]={
        {.02f,.34f,.48f},{.31f,0,.69f},{.78f,.05f,.53f},{1,.43f,.75f},
        {.86f,.81f,.56f},{.41f,1,.70f},{0,.76f,.62f}};
    float w=e->x2-e->x,d=e->y2-e->y,h=e->z2-e->z;
    float bevel=fminf(h*.44f,fminf(w,d)*.17f);
    EdVertex v[14],peak={lroundf(e->x+w*.48f),lroundf(e->y+d*.54f),e->z2,0,0};
    for(int i=0;i<7;i++){
        float x=rim[i][0],y=rim[i][1],scale=rim[i][2];
        for(int k=0;k<(index&3);k++){float t=x;x=1-y;y=t;}
        v[i]=(EdVertex){lroundf(e->x+w*x),lroundf(e->y+d*y),e->z,0,0};
        v[i+7]=(EdVertex){lroundf(e->x+w*(.5f+(x-.5f)*scale)),
                          lroundf(e->y+d*(.5f+(y-.5f)*scale)),
                          lroundf(e->z2-bevel*(1-scale)*1.9f),0,0};
    }
    for(int i=0;i<7;i++){
        int j=(i+1)%7;
        if(!edPieceQuad(s,side,v+i,v+j,v+i+7,v+j+7) ||
           !edPieceQuad(s,top,v+i+7,v+j+7,&peak,NULL))return 0;
    }
    return 1;
}

static int edPieces(const EdDoc *d,int (*emit)(void *ctx,const EdTriangle *tri,int event),
                    void *ctx,char error[160]){
    error[0]=0;
    if(!d || !emit || (d->eventCount && !d->events))return edFail(error,"Invalid piece view.");
    int events[192],rock[192]={0},count=0;
    for(int i=0;i<d->eventCount;i++){
        const EdEvent *e=d->events+i;
        if(e->shape==4){
            if(count==192 || e->fields!=12)return edFail(error,"Invalid piece at line %d.",e->line);
            events[count++]=i;
        }else if(!strncmp(e->title,"rock ",5)){
            int k=0;
            while(k<count && strcmp(d->events[events[k]].values[0],e->values[0]))k++;
            if(k==count)return edFail(error,"Unknown rock at line %d.",e->line);
            rock[k]=1;
        }
    }
    for(int i=0;i<count;i++){
        EdPieceSink s={emit,ctx,events[i]};
        const EdEvent *e=d->events+s.event;
        EdPieceMaterial top,side;
        int hidden;
        if(!edMisNumber(e->values[9],0,1,&hidden) ||
           !edPieceMaterial(d,e->values[7],&top) || !edPieceMaterial(d,e->values[8],&side))
            return edFail(error,"Invalid piece visibility or material at line %d.",e->line);
        if(hidden)continue;
        int w=e->x2-e->x,depth=e->y2-e->y,h=e->z2-e->z;
        if(w<=0 || depth<=0 || h<=0)return edFail(error,"Invalid piece bounds at line %d.",e->line);
        int ok=rock[i]?edPieceRock(&s,e,i,top,side):
            edPieceFace(&s,top,2,e->x,e->y,e->z2,w,depth) &&
            edPieceFace(&s,side,0,e->y,e->z2,e->x,depth,-h) &&
            edPieceFace(&s,side,0,e->y2,e->z2,e->x2,-depth,-h) &&
            edPieceFace(&s,side,1,e->x2,e->z2,e->y,-w,-h) &&
            edPieceFace(&s,side,1,e->x,e->z2,e->y2,w,-h);
        if(!ok)return edFail(error,"Could not append piece at line %d.",e->line);
    }
    return 1;
}
#endif
