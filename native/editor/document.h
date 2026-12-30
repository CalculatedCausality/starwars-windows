#ifndef ED_DOCUMENT_H
#define ED_DOCUMENT_H

/* Edit the original little-endian records, before the game relocates them.
   A revision owns both files. No actor, camera, trigger or script pointers
   survive a change of revision. */
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "terrain.h"
#include "movers.h"
#include "validate_mis.h"
#include "events.h"

enum { ED_PLAYER,ED_ACTOR,ED_WAY,ED_TRIGGER,ED_CAMERA,ED_EMITTER,ED_MOVER,ED_BLOCK,ED_EVENT,ED_TYPES };
enum { ED_HISTORY=32, ED_MAX_LEVEL=16*1024*1024, ED_MAX_MIS=512*1024, ED_MAX_FIELDS=12 };
typedef struct {int type,id,point;} EdRef;
typedef struct {
    uint8_t *lvl;
    size_t size;
    char *mis;
    EdRef selected;
    unsigned serial;
} EdVersion;
typedef struct {
    EdVersion now,history[ED_HISTORY];
    unsigned last,saved;
    int cursor,total,city;
    const char *name; /* Always from levels.h */
    EdTerrain terrain;
    EdEvent *events;
    int eventCount;
} EdDoc;

static int edFail(char error[160],const char *fmt,...){
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(error,160,fmt,ap);
    va_end(ap);
    return 0;
}
static uint32_t edCheck(const void *data,size_t size){
    const uint8_t *p=data;
    uint32_t hash=2166136261u;
    for(size_t i=0;i<size;i++)hash=(hash^p[i])*16777619u;
    return hash;
}
static int edShort(const uint8_t *p){return (int16_t)(p[0]+256u*p[1]);}
static uint32_t edWord(const uint8_t *p){return edTerrainWord(p);}
static void edPutShort(uint8_t *p,int value){
    p[0]=(uint8_t)value;p[1]=(uint8_t)((unsigned)value>>8);
}
static void edPutWord(uint8_t *p,uint32_t value){
    edPutShort(p,value&65535);edPutShort(p+2,value>>16);
}
static int edInRange(const EdVersion *v,size_t at,size_t n){
    return at>=0x1b8 && at<=v->size && n<=v->size-at;
}
static int edCount(const EdVersion *v,int head){return (int)edWord(v->lvl+head);}
static uint32_t edOffset(const EdVersion *v,int head,int id){
    return edWord(v->lvl+edWord(v->lvl+head+4)+id*4);
}
static uint8_t *edSpawn(const EdVersion *v,int id){
    if(id<0 || id>=edCount(v,0x14c))return NULL;
    return v->lvl+edOffset(v,0x14c,id);
}
static const char *edModel(const EdVersion *v,int id){
    const uint8_t *s=edSpawn(v,id);
    return s?(const char *)v->lvl+edOffset(v,0x18,s[0x41]):"";
}
static int edTable(const EdVersion *v,int head,int stride,int limit){
    uint32_t n=edWord(v->lvl+head);
    return !n || (n<=(uint32_t)limit && edInRange(v,edWord(v->lvl+head+4),n*stride));
}
/* Only local assets from the selected installation and checked editor saves
   enter here. Empty tables in the EU campaign can have nonzero offsets. */
static int edRecordsValid(const EdVersion *v,char error[160]){
    if(!v->lvl || v->size<0x1b8 || v->size>ED_MAX_LEVEL ||
       !edTable(v,0x08,4,65535) || !edTable(v,0x18,4,65535) || !edTable(v,0x20,4,65535) ||
       !edTable(v,0x14c,4,32768) || !edTable(v,0x158,12,65535) || !edTable(v,0x1b0,32,65535))
        return edFail(error,"The level has an incomplete record table.");
    const uint8_t *b=v->lvl;
    for(int i=0;i<edCount(v,0x18);i++){
        uint32_t at=edOffset(v,0x18,i);
        if(!edInRange(v,at,116) || !memchr(b+at,0,56))
            return edFail(error,"Model %d is incomplete.",i);
    }
    for(int i=0;i<edCount(v,0x20);i++){
        uint32_t at=edOffset(v,0x20,i);
        if(!edInRange(v,at,12))return edFail(error,"Missing script %d.",i);
        int steps=edShort(b+at),states=edShort(b+at+2);
        if(steps<2 || states<0 || !edInRange(v,at+12,4*steps) ||
           (states && !edInRange(v,edWord(b+at+4),2*states)) || edWord(b+at+8)>v->size)
            return edFail(error,"Script %d has incomplete steps or labels.",i);
    }
    for(int i=0;i<edCount(v,0x14c);i++){
        uint32_t at=edOffset(v,0x14c,i);
        if(!edInRange(v,at,100))return edFail(error,"Missing actor %d.",i);
        const uint8_t *s=b+at;
        int n=edShort(s+98);
        if(n<1 || !edInRange(v,at+100,n*8) || s[64]>=edCount(v,0x20) ||
           s[65]>=edCount(v,0x18) || (unsigned)edShort(s+96)>8)
            return edFail(error,"Check actor %d's route, model and script.",i);
    }
    return 1;
}
static void edVersionFree(EdVersion *v){
    free(v->lvl);free(v->mis);
    *v=(EdVersion){0};
}
static void edDocumentFree(EdDoc *d){
    edVersionFree(&d->now);
    for(int i=0;i<d->total;i++)edVersionFree(&d->history[i]);
    edTerrainFree(&d->terrain);
    free(d->events);
    *d=(EdDoc){0};
}
static int edDraft(const EdDoc *d,EdVersion *v,char error[160]){
    *v=d->now;
    size_t bytes=strlen(d->now.mis)+1;
    v->lvl=malloc(v->size);
    v->mis=malloc(bytes);
    if(!v->lvl || !v->mis){
        edVersionFree(v);
        return edFail(error,"There is not enough memory for this change.");
    }
    memcpy(v->lvl,d->now.lvl,v->size);
    memcpy(v->mis,d->now.mis,bytes);
    return 1;
}
/* Build the new view before releasing the old one, so bad input or an
   allocation failure leaves the user's work and history intact. */
static int edViewVersion(EdDoc *d,const EdVersion *v,char error[160]){
    EdTerrain t;
    if(!edRecordsValid(v,error) || !edTerrainRead(&t,v->lvl,v->size,d->city,error))return 0;
    size_t len=strlen(v->mis);
    EdEvent *events=NULL;
    int n;
    if(len>ED_MAX_MIS || !edValidateMis(v->mis,len,v->lvl,v->size,t.materials,t.movers,d->name,error)){
        if(len>ED_MAX_MIS)edFail(error,"The mission file is too large.");
        edTerrainFree(&t);
        return 0;
    }
    if((n=edEvents(v->mis,len,&events))<0){
        edTerrainFree(&t);
        return edFail(error,"Could not read the mission events.");
    }
    edTerrainFree(&d->terrain);d->terrain=t;
    free(d->events);d->events=events;d->eventCount=n;
    return 1;
}
/* A Base revision uses an empty string in place of a mission file. */
static int edMissionMode(const char *mis,int original,char error[160]){
    if(original)return !*mis || edFail(error,"Base levels cannot store mission scripts.");
    return mis[strspn(mis," \t\r\n\v\f")]!=0 ||
           edFail(error,"Expanded levels need a nonblank mission script.");
}
/* Take ownership of the draft on success or failure. One drag, one edit. */
static int edCommit(EdDoc *d,EdVersion *v,char error[160]){
    if(!edMissionMode(v->mis,!*d->now.mis,error)){edVersionFree(v);return 0;}
    if(v->size==d->now.size && !memcmp(v->lvl,d->now.lvl,v->size) && !strcmp(v->mis,d->now.mis)){
        edVersionFree(v);
        return 1;
    }
    if(!edEventsPreserved(d->now.mis,v->mis)){
        edVersionFree(v);
        return edFail(error,"Keep the original objectives, ship logs, overlay markers and escort records unchanged.");
    }
    if(!edViewVersion(d,v,error)){edVersionFree(v);return 0;}
    while(d->total>d->cursor)edVersionFree(&d->history[--d->total]);
    if(d->cursor==ED_HISTORY){
        edVersionFree(d->history);
        memmove(d->history,d->history+1,(ED_HISTORY-1)*sizeof *d->history);
        d->cursor--;
    }
    d->history[d->cursor++]=d->now;d->total=d->cursor;
    d->now=*v;d->now.serial=++d->last;
    *v=(EdVersion){0};
    return 1;
}
static int edHistory(EdDoc *d,int undo,char error[160]){
    int pos=d->cursor-!!undo;
    if(pos<0 || pos>=d->total)return edFail(error,undo?"Nothing to undo.":"Nothing to redo.");
    EdVersion *v=&d->history[pos];
    if(!edViewVersion(d,v,error))return 0;
    EdVersion swap=*v;*v=d->now;d->now=swap;
    d->cursor+=undo?-1:1;
    return 1;
}
static int edChangeMis(EdDoc *d,char *mis,char error[160]){
    if(!mis)return 0;
    EdVersion next;
    if(!edDraft(d,&next,error)){free(mis);return 0;}
    free(next.mis);next.mis=mis;
    return edCommit(d,&next,error);
}
static int edBlockChange(EdDoc *d,int index,int donor,char error[160]){
    const EdTerrain *t=&d->terrain;
    if(index<0 || index>=t->slots || donor< -1 || donor>=t->slots)
        return edFail(error,"Select a block in this level.");
    const EdSlot *s=&t->slot[index];
    if(s->shared)return edFail(error,"Several cells share this block. Choose an unshared cell.");
    if(edWord(d->now.lvl+s->offset)!=s->word)return edFail(error,"Reselect the cell before changing it.");
    EdVersion next;
    if(!edDraft(d,&next,error))return 0;
    edPutWord(next.lvl+s->offset,donor<0?0:t->slot[donor].word);
    next.selected=(EdRef){ED_BLOCK,index,0};
    return edCommit(d,&next,error);
}

#endif
