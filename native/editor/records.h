#ifndef ED_RECORDS_H
#define ED_RECORDS_H

#include "document.h"

/* The property sheet and map drags use exactly the same writes. Fields with
   a bit mask preserve the rest of the word, including unknown disc flags. */
typedef struct {
    const char *label;
    int value,low,high;
    uint32_t at,mask;
    int bytes;
} EdField;
typedef struct {
    char title[96];
    EdField field[ED_MAX_FIELDS];
    int count,location,movable,x,y,z,radius;
} EdItem;

static void edField(EdItem *r,const EdVersion *v,const char *label,uint32_t at,
                    int bytes,int low,int high,unsigned mask){
    const uint8_t *p=v->lvl+at;
    int value=bytes==4?(int)edWord(p):bytes==2?edShort(p):*p;
    if(mask)value=!!((unsigned)value&mask);
    r->field[r->count++]=(EdField){label,value,low,high,at,mask,bytes};
}
static void edFieldPosition(EdItem *r,const EdVersion *v,uint32_t at,int absolute){
    edField(r,v,absolute?"X":"X offset",at,2,-32768,32767,0);
    edField(r,v,absolute?"Y":"Y offset",at+2,2,-32768,32767,0);
    edField(r,v,absolute?"Z":"Z offset",at+4,2,-32768,32767,0);
    r->location=r->movable=absolute;
    r->x=r->field[0].value;r->y=r->field[1].value;r->z=r->field[2].value;
}
static int edItem(const EdDoc *d,EdRef ref,EdItem *r){
    const EdVersion *v=&d->now;
    int id=ref.id;
    if(id<0)return 0;
    *r=(EdItem){0};
    switch(ref.type){
    case ED_PLAYER:
        if(id)return 0;
        strcpy(r->title,"Player start");
        edFieldPosition(r,v,0x2c,1);
        edField(r,v,"Facing",0x36,2,-4096,4096,0);
        break;
    case ED_ACTOR:
    case ED_WAY:{
        uint8_t *s=edSpawn(v,id);
        if(!s)return 0;
        uint32_t a=(uint32_t)(s-v->lvl);
        int n=edShort(s+98);
        if(ref.type==ED_WAY){
            if(ref.point<0 || ref.point>=n)return 0;
            snprintf(r->title,sizeof r->title,"Point %d   Actor %d   %.32s",ref.point,id,edModel(v,id));
            edFieldPosition(r,v,a+100+8*ref.point,1);
            break;
        }
        snprintf(r->title,sizeof r->title,"%d   %.36s   Script %d",id,edModel(v,id),s[64]);
        edFieldPosition(r,v,a+68,1);
        edField(r,v,"Facing",a+18,2,-4096,4096,0);
        /* SPECIAL 15 divides by the spawn's starting health. Preserve
           untouched zero-health scenery, but never create a zero divisor. */
        edField(r,v,"Health",a+6,2,1,32767,0);
        edField(r,v,"Speed",a+8,2,-32768,32767,0);
        edField(r,v,"Sight angle",a+14,2,0,4096,0);
        edField(r,v,"Turn speed",a+12,2,0,4096,0);
        edField(r,v,"Spawn radius",a+20,2,0,32767,0);
        edField(r,v,"Min. skill",a+25,1,0,9,0);
        edField(r,v,"Spawn nearby",a,4,0,1,1);
        r->radius=edShort(s+20);
        break;
    }
    case ED_TRIGGER:{
        if(id>=edCount(v,0x158))return 0;
        uint32_t a=edWord(v->lvl+0x15c)+12*id;
        int effect=edShort(v->lvl+a+8);
        if(effect==-1)snprintf(r->title,sizeof r->title,"Trigger %d   Unused",id+1);
        else snprintf(r->title,sizeof r->title,"Trigger %d   Effect %d%s",id+1,effect&32767,effect<0?"   Off":"");
        edFieldPosition(r,v,a,1);
        edField(r,v,"Radius",a+10,2,0,32767,0);
        r->radius=edShort(v->lvl+a+10);
        if(effect!=-1){
            edField(r,v,"Disabled",a+8,2,0,1,0x8000);
            edField(r,v,"Armed",a+6,2,0,1,0);
        }
        break;
    }
    case ED_CAMERA:{
        if(id>16)return 0;
        if(id==16){
            strcpy(r->title,"Opening camera");
            edFieldPosition(r,v,0x3c,1);
            break;
        }
        uint32_t a=0x4c+16*id;
        int absolute=!!(edWord(v->lvl+a)&9);
        snprintf(r->title,sizeof r->title,"Camera %d   %s",id,absolute?"World position":"Relative to target");
        edFieldPosition(r,v,a+8,absolute);
        edField(r,v,"Tilt",a+4,2,-4096,4096,0);
        edField(r,v,"Facing",a+6,2,-4096,4096,0);
        edField(r,v,"Cut instantly",a,4,0,1,4);
        edField(r,v,"Fast move",a,4,0,1,16);
        break;
    }
    case ED_EMITTER:{
        if(id>=edCount(v,0x1b0))return 0;
        uint32_t a=edWord(v->lvl+0x1b4)+32*id;
        snprintf(r->title,sizeof r->title,"Emitter %d   Sound %u%s",id,edWord(v->lvl+a+20),
                 edWord(v->lvl+a+24)?"":"   Off");
        edFieldPosition(r,v,a,1);
        edField(r,v,"Sound ID",a+20,4,0,edCount(v,0x160)-1,0);
        edField(r,v,"Enabled",a+24,4,0,1,0);
        edField(r,v,"Interval",a+8,4,0,INT32_MAX,0);
        edField(r,v,"Variation",a+12,4,0,INT32_MAX,0);
        break;
    }
    case ED_MOVER:{
        EdMover m;
        if(!edGetMover(v->lvl,v->size,id,d->city,&m))return 0;
        snprintf(r->title,sizeof r->title,"Mover %d   %d frames   %s",m.id,m.frames,
                 m.mutableDelay?"Timed return":"Linked motion");
        r->location=1;r->x=m.x;r->y=m.y;r->z=m.z;
        if(m.mutableDelay)r->field[r->count++]=(EdField){"Return at",m.delay,4,2047,m.head,2047,0};
        break;
    }
    case ED_BLOCK:{
        if(id>=d->terrain.slots)return 0;
        const EdSlot *s=d->terrain.slot+id;
        r->location=1;r->x=s->x+128;r->y=s->y+128;r->z=s->z;
        snprintf(r->title,sizeof r->title,"Block %d   Z %d%s%s",id,s->z,s->word?"":"   Empty",
                 s->shared?"   Shared":"");
        break;
    }
    case ED_EVENT:{
        if(id>=d->eventCount)return 0;
        EdEvent *e=d->events+id;
        snprintf(r->title,sizeof r->title,"%d   %.82s",e->line,e->title);
        r->location=r->movable=e->shape!=0;
        r->x=e->x;r->y=e->y;r->z=e->z;
        if(e->shape==2 || e->shape==4){
            r->x=(e->x+e->x2)/2;r->y=(e->y+e->y2)/2;r->z=e->z2;
        }
        break;
    }
    default:return 0;
    }
    return 1;
}
static inline int edBelowCut(const EdItem *item,int ceiling){
    return item->location && item->z<=ceiling;
}
static inline EdRef edResolveSelection(EdDoc *d,EdItem *item){
    if(!edItem(d,d->now.selected,item)){
        d->now.selected=(EdRef){ED_PLAYER};
        edItem(d,d->now.selected,item);
    }
    return d->now.selected;
}
static inline int edBrowserCount(const EdDoc *d,int type){
    const EdVersion *v=&d->now;
    switch(type){
    case ED_PLAYER:return 1;
    case ED_ACTOR:return edCount(v,0x14c);
    case ED_WAY:{
        if(v->selected.type!=ED_ACTOR && v->selected.type!=ED_WAY)return 0;
        const uint8_t *s=edSpawn(v,v->selected.id);
        return s?edShort(s+98):0;
    }
    case ED_TRIGGER:return edCount(v,0x158);
    case ED_CAMERA:return 17;
    case ED_EMITTER:return edCount(v,0x1b0);
    case ED_MOVER:return d->terrain.movers;
    case ED_BLOCK:return d->terrain.slots;
    case ED_EVENT:return d->eventCount;
    default:return 0;
    }
}
static int edTranslate(uint8_t *p,int count,const int delta[3]){
    for(int j=0;j<count;j++,p+=8)for(int i=0;i<3;i++){
        int n=edShort(p+2*i)+delta[i];
        if(n< -32768 || n>32767)return 0;
        edPutShort(p+2*i,n);
    }
    return 1;
}
static int edApply(EdDoc *d,EdRef ref,const int values[],int wholeRoute,char error[160]){
    EdItem item;
    if(!edItem(d,ref,&item) || !item.count)return edFail(error,"Choose an editable record first.");
    for(int i=0;i<item.count;i++){
        EdField f=item.field[i];
        if(values[i]!=f.value && (values[i]<f.low || values[i]>f.high))
            return edFail(error,"%s must be between %d and %d.",f.label,f.low,f.high);
    }
    EdVersion next;
    if(!edDraft(d,&next,error))return 0;
    next.selected=ref;
    if(item.movable){
        int delta[3]={values[0]-item.x,values[1]-item.y,values[2]-item.z};
        int ok=1;
        if(ref.type==ED_PLAYER)ok=edTranslate(next.lvl+0x3c,1,delta);
        if(ref.type==ED_ACTOR){
            uint8_t *s=edSpawn(&next,ref.id);
            ok=edTranslate(s+100,wholeRoute?edShort(s+98):1,delta);
        }
        if(ref.type==ED_WAY && !ref.point)ok=edTranslate(edSpawn(&next,ref.id)+68,1,delta);
        if(!ok){
            edVersionFree(&next);
            return edFail(error,"This move takes the route or opening camera outside the level.");
        }
    }
    for(int i=0;i<item.count;i++){
        EdField f=item.field[i];
        if(values[i]==f.value)continue;
        if(!f.bytes){
            if(!edSetDelay(next.lvl,next.size,ref.id,d->city,values[i])){
                edVersionFree(&next);
                return edFail(error,"Only timed movers with independent return paths can change.");
            }
            continue;
        }
        uint8_t *p=next.lvl+f.at;
        uint32_t n=values[i];
        if(f.mask){
            uint32_t original=f.bytes==4?edWord(p):(uint16_t)edShort(p);
            n=n?original|f.mask:original&~f.mask;
        }
        if(f.bytes==1)*p=(uint8_t)n;
        else if(f.bytes==2)edPutShort(p,n);
        else edPutWord(p,n);
    }
    return edCommit(d,&next,error);
}
static int edEventPosition(int x,int y,int z){
    return x>=-32768 && x<=32767 && y>=-32768 && y<=32767 && z>=-32768 && z<=32767;
}
static int edMove(EdDoc *d,EdRef ref,int x,int y,int z,int wholeRoute,char error[160]){
    EdItem item;
    if(!edItem(d,ref,&item) || !item.movable)return edFail(error,"This record has no movable position.");
    if(ref.type==ED_EVENT){
        EdEvent e=d->events[ref.id];
        if(!edEventPosition(x,y,z) || !edEventMove(&e,x-item.x,y-item.y,z-item.z))
            return edFail(error,"Keep the whole event inside the map.");
        return edChangeMis(d,edEventEdit(d->now.mis,strlen(d->now.mis),&e,error),error);
    }
    int values[ED_MAX_FIELDS]={x,y,z};
    for(int i=3;i<item.count;i++)values[i]=item.field[i].value;
    return edApply(d,ref,values,wholeRoute,error);
}

/* The disc stores a one-based trigger ID, a direct emitter index and
   byte-sized references. A death chain uses up to eight 16-bit IDs. */
enum { ED_OTHER,ED_POINT_LINK,ED_TRIGGER_LINK,ED_SOUND_LINK,ED_DEATH,ED_PART_LINK,ED_LINKS };
static const char *const edLinkNames[ED_LINKS]={"Actor","Route point","Trigger","Emitter","On death","Mover state"};
static int edLinkOffset(int kind,int slot){
    static const int offset[]={36,48,32,28,80,56};
    return offset[kind]+(kind==ED_DEATH?2:1)*slot;
}
static int edLinkCount(int kind){
    return kind==ED_OTHER?12:kind==ED_DEATH?8:4;
}
static int edGetLink(const uint8_t *s,int kind,int slot){
    int at=edLinkOffset(kind,slot);
    if(kind==ED_DEATH)return slot<edShort(s+96)?edShort(s+at):-1;
    return s[at];
}
static int edLinkSize(const EdDoc *d,int actor,int kind){
    const EdVersion *v=&d->now;
    switch(kind){
    case ED_POINT_LINK:return edShort(edSpawn(v,actor)+98);
    case ED_TRIGGER_LINK:return 1+edCount(v,0x158);
    case ED_SOUND_LINK:return edCount(v,0x1b0);
    case ED_PART_LINK:return d->terrain.movers;
    default:return edCount(v,0x14c);
    }
}
static int edLinkLimit(const EdDoc *d,int actor,int kind){
    int n=edLinkSize(d,actor,kind);
    return kind!=ED_DEATH && n>256?256:n;
}
static int edLinkCompatible(const EdVersion *v,int current,int id){
    const uint8_t *old=edSpawn(v,current),*p=edSpawn(v,id);
    return old && p && old[65]==p[65] && old[4]==p[4] && !((edWord(old)^edWord(p))&0x2000);
}
static int edLinkCandidate(int actor,int kind,int id){
    return kind!=ED_DEATH || id!=actor;
}
/* Only a real state word with no header is a signal-only entry. */
static int edLinkSignal(const EdVersion *v,int id){
    size_t world=edWord(v->lvl+20);
    if(world>v->size-28)return 0;
    size_t at=world+28+edWord(v->lvl+world+24);
    if(at<world+28 || at>v->size || (size_t)id>=(v->size-at)/4)return 0;
    uint32_t word=edWord(v->lvl+at+4*id);
    return word && !(word>>15);
}
enum { ED_LINK_MISSING,ED_LINK_UNUSED,ED_LINK_SIGNAL,ED_LINK_OBJECT };
static int edLinkTarget(const EdDoc *d,int actor,int kind,int id,EdRef *ref,EdItem *item){
    *ref=(EdRef){ED_ACTOR,id,0};
    if(!id && (kind==ED_TRIGGER_LINK || kind==ED_SOUND_LINK))return ED_LINK_UNUSED;
    if(kind==ED_POINT_LINK)*ref=(EdRef){ED_WAY,actor,id==edLinkSize(d,actor,kind)?0:id};
    else if(kind==ED_TRIGGER_LINK)*ref=(EdRef){ED_TRIGGER,id-1,0};
    else if(kind==ED_SOUND_LINK)*ref=(EdRef){ED_EMITTER,id,0};
    else if(kind==ED_PART_LINK){
        if((unsigned)id>=(unsigned)d->terrain.movers)return ED_LINK_MISSING;
        *ref=(EdRef){ED_MOVER,id,0};
        if(edLinkSignal(&d->now,id))return ED_LINK_SIGNAL;
    }
    return edItem(d,*ref,item)?ED_LINK_OBJECT:ED_LINK_MISSING;
}
static int edSetLink(EdDoc *d,int actor,int kind,int slot,int target,char error[160]){
    EdVersion *v=&d->now;
    uint8_t *s=edSpawn(v,actor);
    if(!s || kind<0 || kind>=ED_LINKS || slot<0 || slot>=edLinkCount(kind))
        return edFail(error,"Select an actor and link slot.");
    if(target==edGetLink(s,kind,slot))return 1;
    int limit=edLinkLimit(d,actor,kind)-1;
    if(target<-(kind==ED_DEATH) || target>limit)return edFail(error,"Choose a valid %s reference (up to %d).",edLinkNames[kind],limit);
    int deaths=edShort(s+96);
    if(kind==ED_DEATH && (slot>deaths || !edLinkCandidate(actor,kind,target)))
        return edFail(error,"Use the next free slot and a different actor.");
    if(kind==ED_PART_LINK){
        EdRef ref;EdItem item;
        if(edLinkTarget(d,actor,kind,target,&ref,&item)==ED_LINK_MISSING)
            return edFail(error,"Mover %d has no verified geometry.",target+1);
    }
    if(kind==ED_OTHER){
        /* MAKE can specify a different script. Retain the model and
           starting state it expects, including for actors made later. */
        if(!edLinkCompatible(v,edGetLink(s,kind,slot),target))
            return edFail(error,"Choose an actor with the same model and starting state. MAKE can override its script.");
    }
    EdVersion next;
    if(!edDraft(d,&next,error))return 0;
    s=edSpawn(&next,actor);
    uint8_t *p=s+edLinkOffset(kind,slot);
    if(kind!=ED_DEATH)*p=(uint8_t)target;
    else if(target<0){
        memmove(p,p+2,2*(deaths-slot-1));
        edPutShort(s+96,deaths-1);
    }else{
        edPutShort(p,target);
        if(slot==deaths)edPutShort(s+96,deaths+1);
    }
    return edCommit(d,&next,error);
}

/* Native pickup IDs follow the last LVL spawn. A new spawn moves only
   those virtual IDs and the groups referencing them. */
static int edAdvancePickups(EdVersion *v,int base,char error[160]){
    char *p=v->mis;
    size_t length=strlen(p);
    while(*p){
        char *end=strchr(p,'\n');
        if(!end)end=p+strlen(p);
        char *cmd=p+strspn(p," \t");
        int pickup=!strncmp(cmd,"pickup",6) && (cmd[6]==' ' || cmd[6]=='\t');
        int group=!strncmp(cmd,"group",5) && (cmd[5]==' ' || cmd[5]=='\t');
        if(pickup || group){
            char *q=cmd+(pickup?6:5);
            if(group){
                q+=strspn(q," \t");
                q+=strcspn(q," \t\r\n");
            }
            while(q<end){
                q+=strspn(q," \t");
                if(q>=end || *q=='\r')break;
                char *after;
                long id=strtol(q,&after,10);
                if(q==after || id>=32767)return edFail(error,"No free actor ID remains for the mission pickup.");
                if(id>=base){
                    char number[16];int n=snprintf(number,sizeof number,"%ld",id+1);
                    size_t pos=q-v->mis,stop=end-v->mis,used=after-q;
                    size_t newLen=length-used+n;
                    char *m=malloc(newLen+1);
                    if(!m)return edFail(error,"Not enough memory to update pickup IDs.");
                    memcpy(m,v->mis,pos);memcpy(m+pos,number,n);
                    memcpy(m+pos+n,after,length-pos-used+1);
                    free(v->mis);v->mis=m;length=newLen;
                    end=m+stop-used+n;after=m+pos+n;
                }
                if(pickup)break;
                q=after;
            }
        }
        p=end+(*end!=0);
    }
    return 1;
}
/* Grow a route or copy an entire placement at the end of the LVL. Only
   the table changes address. Actor IDs in native scripts stay stable. */
static int edAppend(EdDoc *d,int actor,int point,char error[160]){
    const uint8_t *s=edSpawn(&d->now,actor);
    if(!s)return edFail(error,"Select an actor.");
    int count=edCount(&d->now,0x14c),ways=edShort(s+98);
    if(!point && (edWord(s)&0x2000))return edFail(error,"A player control script cannot be duplicated.");
    if((point && ways>=32767) || (!point && count>=32768))return edFail(error,"No free record ID remains.");
    size_t at=(d->now.size+3)&~(size_t)3,bytes=100+8*ways;
    size_t table=at+bytes+8*!!point,size=table+(point?0:4*(count+1));
    if(size>ED_MAX_LEVEL)return edFail(error,"This level is too large for another record.");
    EdVersion next;
    if(!edDraft(d,&next,error))return 0;
    uint8_t *b=realloc(next.lvl,size);
    if(!b){edVersionFree(&next);return edFail(error,"Not enough memory to add the record.");}
    memset(b+next.size,0,size-next.size);
    next.lvl=b;next.size=size;
    uint32_t old=edWord(b+0x150);
    memcpy(b+at,s,bytes);
    if(point){
        memcpy(b+at+bytes,s+bytes-8,8);
        edPutShort(b+at+98,ways+1);
        edPutWord(b+old+4*actor,(uint32_t)at);
        next.selected=(EdRef){ED_WAY,actor,ways};
    }else{
        edPutShort(b+at+66,0);edPutWord(b+at+76,0);edPutShort(b+at+96,0);
        memcpy(b+table,b+old,count*4);
        edPutWord(b+table+count*4,(uint32_t)at);
        edPutWord(b+0x14c,count+1);edPutWord(b+0x150,(uint32_t)table);
        if(!edAdvancePickups(&next,count,error)){edVersionFree(&next);return 0;}
        next.selected=(EdRef){ED_ACTOR,count,0};
    }
    return edCommit(d,&next,error);
}

#endif
