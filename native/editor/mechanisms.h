#ifndef ED_MECHANISMS_H
#define ED_MECHANISMS_H

#include "document.h"

/* One row per static (terrain slot, material). Targets are the game's
   one-based numbers, including holes with no moving geometry. */
typedef struct {
    int slot,kind,x,y,z,use,floor,shared,count; /* shared: multiple static slots */
    int target[4],signalOnly[4];
    EdMover mover[4]; /* id==0: no verified mover; never focus its box */
    uint32_t flags,offset,packed;
    unsigned serial;
} EdMechanism;

typedef struct {size_t base,textures,kinds,rows,lights,states;} EdMechWorld;

/* A list row identifies one occupied byte, even when two outputs coincide. */
enum { ED_MECH_ALL,ED_MECH_USE,ED_MECH_FLOOR,ED_MECH_OTHER,ED_MECH_SELECTED };
static int edMechMatch(const EdMechanism *m,int index,int filter,EdRef selected){
    if(index<0 || index>=m->count)return 0;
    switch(filter){
    case ED_MECH_ALL:return 1;
    case ED_MECH_USE:return m->use;
    case ED_MECH_FLOOR:return m->floor;
    case ED_MECH_OTHER:return !m->use && !m->floor;
    case ED_MECH_SELECTED:
        return (selected.type==ED_BLOCK && selected.id==m->slot) ||
               (selected.type==ED_MOVER && m->mover[index].id && selected.id==m->mover[index].id-1);
    default:return 0;
    }
}

static int edMechFollow(const EdMechanism *m,int index,int destination,EdRef *ref){
    if(!ref || index<0 || index>=m->count)return 0;
    if(destination && !m->mover[index].id)return 0;
    *ref=destination?(EdRef){ED_MOVER,m->mover[index].id-1,0}:(EdRef){ED_BLOCK,m->slot,0};
    return 1;
}

/* One-based switch destinations include signal-only states. An unreadable
   mover must never be offered as if it were a signal. */
static int edMechTarget(const EdDoc *d,const EdMechWorld *w,int id,EdMover *move){
    *move=(EdMover){0};
    if(id<1 || id>d->terrain.movers || id>255)return 0;
    if(!(edWord(d->now.lvl+w->states+4*(id-1))>>15))return 1;
    return edGetMover(d->now.lvl,d->now.size,id-1,d->city,move);
}

static int edMechWorld(const EdDoc *d,EdMechWorld *w){
    const EdVersion *v=&d->now;
    const EdTerrain *t=&d->terrain;
    if(!v->lvl || v->size<0x1b8 || v->size>ED_MAX_LEVEL)return 0;
    size_t world=edWord(v->lvl+20);
    if(!edInRange(v,world,28) || (world&3))return 0;
    w->base=world+28;
    size_t *sections[]={&w->textures,&w->kinds,&w->rows,&w->lights,&w->states};
    size_t prev=w->base;
    for(int i=0;i<5;i++){
        size_t off=edWord(v->lvl+world+8+4*i);
        if((off&3) || off>v->size-w->base || w->base+off<prev)return 0;
        prev=*sections[i]=w->base+off;
    }
    if(w->textures!=t->textureOffset || (w->kinds-w->textures)/24!=(size_t)t->textures ||
       w->rows-w->kinds!=8u*(size_t)t->materials || w->lights-w->rows<512 ||
       (unsigned)t->movers>255 || v->size-w->states<4u*(t->movers+1))return 0;
    for(int i=0;i<=t->movers;i++)
        if(!!edWord(v->lvl+w->states+4*i)!=(i<t->movers))return 0;
    return 1;
}

/* Return count or -1. Caller frees *out. The first triangle of the most
   useful class gives an actual point on the face, even for disjoint art. */
static int edMechanisms(const EdDoc *d,EdMechanism **out,char error[160]){
    const EdTerrain *t=&d->terrain;
    const uint8_t *b=d->now.lvl;
    EdMechWorld w;
    *out=NULL;
    if(!edMechWorld(d,&w)){
        edFail(error,"Check the terrain and signal tables.");
        return -1;
    }
    int *last=calloc(t->materials,sizeof *last);
    int *uses=calloc(t->materials,sizeof *uses);
    int n=0,cap=0;
    EdMover movers[255]={0};
    int checked[255]={0};
    if(!last || !uses)goto memory;
    for(int i=0;i<t->triangles;i++){
        const EdTriangle *f=t->tri+i;
        if(!(f->flags&0x40000))continue;
        int k=f->kind;
        if((unsigned)k>=(unsigned)t->materials || k+1>=t->materials ||
           (unsigned)f->slot>=(unsigned)t->slots || edWord(b+w.kinds+8*k)!=f->flags){
            edFail(error,"Incomplete button material %d.",k);
            goto fail;
        }
        const EdVertex *a=f->p,*u=a+1,*v=a+2;
        double x=u->x-a->x,y=u->y-a->y,z=u->z-a->z;
        double dx=v->x-a->x,dy=v->y-a->y,dz=v->z-a->z;
        double nx=y*dz-z*dy,ny=z*dx-x*dz,nz=x*dy-y*dx;
        double len=sqrt(nx*nx+ny*ny+nz*nz);
        if(!len)continue;
        /* actor5.c uses a positive 0x100 sweep; world.h ground search
           excludes mask 9 and signed-negative static faces. */
        int floorHit=!(f->flags&0x80000009u) && fabs(nz)>.65*len;
        int fresh=!last[k] || (*out)[last[k]-1].slot!=f->slot;
        if(fresh){
            if(n==cap){
                cap=cap?2*cap:32;
                EdMechanism *p=realloc(*out,cap*sizeof *p);
                if(!p)goto memory;
                *out=p;
            }
            uint32_t off=(uint32_t)(w.kinds+8*k+8);
            EdMechanism *m=*out+n++;
            *m=(EdMechanism){.slot=f->slot,.kind=k,.flags=f->flags,.use=!!(f->flags&256),
                             .offset=off,.packed=edWord(b+off),.serial=d->now.serial};
            last[k]=n;
            uses[k]++;
            for(int j=0;j<4 && b[off+j];j++){
                int id=b[off+j];
                m->target[m->count++]=id;
                if(id>t->movers)continue; /* show unresolved bytes, never dereference them */
                if(!(edWord(b+w.states+4*(id-1))>>15))m->signalOnly[j]=1;
                else{
                    if(!checked[id-1]){
                        checked[id-1]=1;
                        edGetMover(b,d->now.size,id-1,d->city,&movers[id-1]);
                    }
                    m->mover[j]=movers[id-1];
                }
            }
        }
        EdMechanism *m=*out+last[k]-1;
        if(fresh || (floorHit && !m->floor && !m->use)){
            m->x=(int)lround((a->x+u->x+v->x)/3.);
            m->y=(int)lround((a->y+u->y+v->y)/3.);
            m->z=(int)lround((a->z+u->z+v->z)/3.);
        }
        m->floor|=floorHit;
    }
    for(int i=0;i<n;i++)(*out)[i].shared=uses[(*out)[i].kind]>1;
    free(last);free(uses);
    return n;
memory:
    edFail(error,"Not enough memory to list buttons.");
fail:
    free(*out);*out=NULL;
    free(last);free(uses);
    return -1;
}

/* Face.blocks occupies the flags word of kind+1. Check raw faces too:
   sprites never enter EdTerrain.tri, and movers exchange entire blocks. */
static int edMechBlock(const uint8_t *b,const EdMechWorld *w,uint32_t word,
                       int kind,int other,unsigned *budget){
    if(!word)return 1;
    size_t p=w->base+((word>>9)&0xffffc);
    uint32_t head;
    do{
        if(p>=w->textures || !*budget)return 0;
        --*budget;
        head=edWord(b+p);
        p+=4+4*(head&31);
        for(int i=(head>>6)&63;i>=0;i--){
            if(p>=w->textures)return 0;
            uint32_t face=edWord(b+p),k=face&4095;
            p+=4;
            if(!k){
                if(p>=w->textures)return 0;
                k=edWord(b+p);p+=4;
            }
            if(k==(unsigned)kind+1 || (other && k==(unsigned)kind))return 0;
            if(!(face>>27))p+=4;
        }
    }while(head&32);
    return p<=w->textures;
}

/* moving.h pieceMesh: check hidden faces and continuation groups as well. */
static int edMechPieces(const uint8_t *b,size_t p,size_t limit,int kind){
    unsigned pending=1;
    while(pending){
        pending--;
        if(p+4>limit)return 0;
        uint32_t flags=edWord(b+p);
        pending+=flags>>27;
        p+=4+((flags&2)?12:0);
        size_t keys=p+(flags&504);
        if(keys+2>limit)return 0;
        size_t next=keys+edMoverHalf(b+keys);
        if(next>limit)return 0;
        while(flags&504){
            p+=(flags&504)+((flags>>18)&510);
            unsigned face;
            do{
                if(p+6>next)return 0;
                face=edMoverHalf(b+p);
                int k=edWord(b+p+2)&8191;
                if(k==kind || k==kind+1)return 0;
                p+=6+(face&1022);
                if(p>next)return 0;
            }while(!(face&1));
            if(!(flags&1))break;
            if(p+4>next)return 0;
            flags=edWord(b+p);p+=4;
        }
        p=next;
    }
    return 1;
}

/* Reject overlapping tables even when the existing data happens to pass
   validation. The editor may append new records beyond the world. */
static int edMechTableAlias(const EdVersion *v,size_t at){
    static const int tables[][2]={{8,4},{24,4},{32,4},{0x14c,4},{0x158,12},{0x1b0,32}};
    for(unsigned i=0;i<sizeof tables/sizeof *tables;i++){
        int head=tables[i][0],n=edCount(v,head);
        size_t p=edWord(v->lvl+head+4);
        if(n && p<at+4 && at<p+(size_t)n*tables[i][1])return 1;
        if(tables[i][1]!=4)continue;
        for(int j=0;j<n;j++){
            size_t start=edOffset(v,head,j),len=1;
            if(head==24)len=116;
            if(head==32){
                len=12+4*edShort(v->lvl+start);
                size_t labels=edWord(v->lvl+start+4);
                int states=edShort(v->lvl+start+2);
                if(states && labels<at+4 && at<labels+2*states)return 1;
            }
            if(head==0x14c)len=100+8*edShort(v->lvl+start+98);
            if(start<at+4 && at<start+len)return 1;
        }
    }
    return 0;
}

static int edMechExclusive(const EdDoc *d,const EdMechWorld *w,const EdMechanism *m,char error[160]){
    const uint8_t *b=d->now.lvl;
    const EdTerrain *t=&d->terrain;
    unsigned budget=16777216;
    if(m->shared)return edFail(error,"Several blocks share material %d. You can follow this link, but changing it would affect them all.",m->kind);
    if(!edRecordsValid(&d->now,error))return 0;
    if(edWord(b+m->offset+4) || edMechTableAlias(&d->now,m->offset))
        return edFail(error,"Material %d has no dedicated signal record.",m->kind);
    for(int i=0;i<t->slots;i++){
        const EdSlot *s=t->slot+i;
        if(!edInRange(&d->now,s->offset,4) || edWord(b+s->offset)!=s->word ||
           !edMechBlock(b,w,s->word,m->kind,i!=m->slot,&budget))
            return edFail(error,"Block %d shares or overlaps button material %d. Cannot edit it alone.",i,m->kind);
    }
    size_t bytes=w->textures-w->base;
    uint8_t *copy=malloc(bytes+bytes/4);
    if(!copy)return edFail(error,"Not enough memory to check mover blocks.");
    memcpy(copy,b+w->base,bytes);
    uint8_t *owner=copy+bytes;
    memset(owner,0,bytes/4);
    for(int i=0;i<t->movers;i++){
        if(!(edWord(b+w->states+4*i)>>15))continue;
        EdMover move;
        if(!edGetMover(b,d->now.size,i,d->city,&move)){
            free(copy);
            return edFail(error,"Cannot check mover %d for shared button materials.",i+1);
        }
        size_t h=move.head;
        if(!edMechPieces(b,h+edMoverHalf(b+h-4),w->textures,m->kind)){
            free(copy);
            return edFail(error,"Mover %d shares the button material or has unreadable faces.",i+1);
        }
        /* hand1.c swapMoverBlockFaces: start swaps remain in effect
           when the end swaps run. Accumulate their XORs in a private copy. */
        size_t lists[]={5,(edWord(b+h)>>11)&1023};
        for(int j=0;j<2 && lists[j];j++){
            size_t p=h-4*lists[j];
            while(p>=w->base && edWord(b+p)){
                uint32_t head=edWord(b+p);
                size_t at=4*(head>>15);
                for(int n=head&127;n>=0;n-=2,at+=4){
                    if(p<w->base+4 || at>=bytes)goto unsafe;
                    if(owner[at/4] && owner[at/4]!=i+1)goto unsafe;
                    owner[at/4]=(uint8_t)(i+1);
                    p-=4;
                    uint32_t word=edWord(copy+at)^edWord(b+p);
                    edPutWord(copy+at,word);
                    if(!edMechBlock(b,w,word,m->kind,1,&budget))goto unsafe;
                }
                if(head&1)break;
                if(p<w->base+4)goto unsafe;
                p-=4;
            }
        }
        continue;
unsafe:
        free(copy);
        return edFail(error,"Mover %d swaps in shared or unreadable button geometry.",i+1);
    }
    free(copy);
    return 1;
}

/* Pass a pointer to a row from the current revision, zero-based
   byte index and one-based destination. Never grow or truncate the list. */
static int edRetargetMechanism(EdDoc *d,const EdMechanism *source,int index,int target,char error[160]){
    EdMechWorld w;
    if(!source || source->serial!=d->now.serial || !edMechWorld(d,&w))
        return edFail(error,"Select the button again in this revision.");
    if(index<0 || index>=4 || target<1 || target>d->terrain.movers)
        return edFail(error,"Choose an existing signal and a target from 1 to %d.",d->terrain.movers);
    EdMechanism *rows=NULL;
    int count=edMechanisms(d,&rows,error);
    if(count<0)return 0;
    EdMechanism m={0};
    for(int i=0;i<count;i++)
        if(rows[i].slot==source->slot && rows[i].kind==source->kind){m=rows[i];break;}
    free(rows);
    if(index>=m.count || m.offset!=source->offset || m.packed!=source->packed)
        return edFail(error,"Select an existing button reference in this revision.");
    if(m.target[index]==target)return 1;
    EdMover move;
    if(!edMechTarget(d,&w,target,&move))
        return edFail(error,"Mover %d has no verified geometry.",target);
    if(!edMechExclusive(d,&w,&m,error))return 0;
    EdVersion next;
    if(!edDraft(d,&next,error))return 0;
    next.lvl[m.offset+index]=(uint8_t)target;
    next.selected=(EdRef){ED_BLOCK,m.slot,0};
    return edCommit(d,&next,error);
}
#endif
