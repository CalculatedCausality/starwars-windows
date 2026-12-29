#ifndef ED_TRIPOD_H
#define ED_TRIPOD_H

#include "records.h"

/* TPD1 layout and reference writer: modding/tools/tripod.py. All offsets
   in the payload are relative until the final LVL append address is known. */
enum { ED_TPD_HEADER=48, ED_TPD_BYTES=2832, ED_TPD_KIND=2248, ED_TPD_SCRIPT=2784 };
typedef struct {
    uint32_t vertices,faces,end,models,table;
    uint8_t data[ED_TPD_BYTES];
} EdTripod;

/* Stock campaign levels can contain tripod.baf too. The imported kind is
   the final entry, immediately before the new model table and idle script table. */
static int edHasTripod(const EdVersion *v){
    if(!v || !v->lvl || v->size<440 || v->size>ED_MAX_LEVEL ||
       !edTable(v,24,4,256) || (edCount(v,24)!=36 && edCount(v,24)!=38))return 0;
    uint32_t k=edOffset(v,24,edCount(v,24)-1);
    return edInRange(v,k,116) && (k+ED_TPD_BYTES-ED_TPD_KIND==edWord(v->lvl+28) ||
                                 !memcmp(v->lvl+k,"tripod.baf",11));
}

static int edTripodRead(EdTripod *t,const EdVersion *v,const uint8_t *p,size_t size,
                        uint32_t oldVrmHash,uint32_t newVrmHash,char error[160]){
    if(!v || !p || size!=ED_TPD_HEADER+ED_TPD_BYTES || memcmp(p,"TPD1",4) ||
       edWord(p+44) || edWord(p+32)!=oldVrmHash || edWord(p+36)!=newVrmHash)
        return edFail(error,"Check the mounted gun supplement and both texture files.");
    if(!edRecordsValid(v,error))return 0;
    t->vertices=edWord(p+4);t->faces=edWord(p+8);t->end=edWord(p+12);
    t->models=edWord(p+16);t->table=edWord(p+20);
    /* Only three EU layouts exist. Pin the complete payload for each,
       including part offsets, texture indices, keys and all seven pointers.
       A damaged mesh must not pass just because its file checksum was updated. */
    uint32_t hash=0;
    if(t->vertices==440 && t->faces==28880){
        if(t->end==96304 && t->models==35)hash=0xd5f44b25u; /* Canyon, Relay */
        if(t->end==110920 && t->models==37)hash=0xa66cc3c6u; /* Battle + guard, MTT */
    }else if(t->vertices==356156 && t->faces==387980 && t->end==463396 && t->models==37)
        hash=0xc4538a20u; /* Geonosis with both creatures */
    if(!hash || edWord(p+40)!=hash || edCheck(p+ED_TPD_HEADER,ED_TPD_BYTES)!=hash ||
       !edInRange(v,t->vertices,t->end-t->vertices) ||
       (t->table&3) || !edInRange(v,t->table,4*t->models) ||
       edCheck(v->lvl+t->vertices,t->end-t->vertices)!=edWord(p+24) ||
       edCheck(v->lvl+t->table,4*t->models)!=edWord(p+28))
        return edFail(error,"The gun supplement does not match this map's original model data.");
    if(!edTable(v,32,4,256) || !edCount(v,32) || (edWord(v->lvl+36)&3) ||
       !edCount(v,332) || (edWord(v->lvl+336)&3))
        return edFail(error,"Check the map's script and actor tables.");
    memcpy(t->data,p+ED_TPD_HEADER,ED_TPD_BYTES);
    return 1;
}

static void edTripodRelocate(EdTripod *t,uint32_t base){
    static const int offsets[]={2308,2316,2328,2752,2756,2788,2792};
    for(size_t i=0;i<sizeof offsets/sizeof *offsets;i++){
        uint8_t *p=t->data+offsets[i];
        edPutWord(p,base+edWord(p));
    }
}

/* Accept subsequent editor appends. Find the dedicated script by its
   address, even if another script has since been added after it. */
static int edTripodExisting(EdTripod *t,const EdVersion *v,int *script,char error[160]){
    const uint8_t *b=v->lvl;
    uint32_t pool=edWord(b),length=t->end-t->vertices;
    if((pool&3) || pool<t->end || pool<t->table+4*t->models ||
       !edInRange(v,pool,length+ED_TPD_BYTES) || edWord(b+4)!=pool+(t->faces-t->vertices) ||
       memcmp(b+pool,b+t->vertices,length))
        return edFail(error,"The mounted gun's relocated model data is incomplete.");
    uint32_t base=pool+length,table=base+ED_TPD_BYTES;
    edTripodRelocate(t,base);
    if(edWord(b+24)!=t->models+1 || edWord(b+28)!=table ||
       memcmp(b+table,b+t->table,4*t->models) || edWord(b+table+4*t->models)!=base+ED_TPD_KIND ||
       memcmp(b+base,t->data,ED_TPD_BYTES))
        return edFail(error,"The mounted gun model or animation has changed.");
    *script=-1;
    for(int i=0;i<edCount(v,32);i++){
        if(edOffset(v,32,i)!=base+ED_TPD_SCRIPT)continue;
        if(*script>=0)return edFail(error,"Duplicate mounted gun scripts.");
        *script=i;
    }
    uint32_t original=table+4*(t->models+1);
    if(*script<1 || !edInRange(v,original,4*(*script+1)) ||
       memcmp(b+original,b+edWord(b+36),4*(*script+1)))
        return edFail(error,"The mounted gun's idle script is missing or out of order.");
    int found=0;
    for(int i=0;i<edCount(v,332);i++){
        const uint8_t *s=edSpawn(v,i);
        if(s[65]!=t->models && s[64]!=*script)continue;
        if(s[65]!=t->models || s[64]!=*script || !(s[24]&4))
            return edFail(error,"Check mounted gun actor %d's script and body type.",i);
        found=1;
    }
    return found || edFail(error,"The imported mounted gun has no actor.");
}

static int edTripodValid(const EdVersion *v,const uint8_t *patch,size_t size,
                         uint32_t oldVrmHash,uint32_t newVrmHash,char error[160]){
    EdTripod t;
    int script;
    return edTripodRead(&t,v,patch,size,oldVrmHash,newVrmHash,error) &&
           edTripodExisting(&t,v,&script,error);
}

static void edTripodTable(uint8_t *b,int head,uint32_t table,uint32_t entry){
    uint32_t n=edWord(b+head),old=edWord(b+head+4);
    if(n)memcpy(b+table,b+old,4*n);
    edPutWord(b+table+4*n,entry);
    edPutWord(b+head,n+1);edPutWord(b+head+4,table);
}

static int edAddTripod(EdDoc *d,int x,int y,int z,int facing,const uint8_t *patch,size_t size,
                       uint32_t oldVrmHash,uint32_t newVrmHash,const uint8_t *donor,
                       size_t donorSize,char error[160]){
    if(!d || !d->name || !edMisCustom(d->name) || !d->now.mis || !*d->now.mis)
        return edFail(error,"Choose a custom map to add a mounted gun.");
    if(x<INT16_MIN || x>INT16_MAX || y<INT16_MIN || y>INT16_MAX ||
       z<INT16_MIN || z>INT16_MAX || facing< -4096 || facing>4096)
        return edFail(error,"Check the mounted gun's position and facing.");
    /* SLES-02034 ASSAULT.LVL. Verify before following either disc offset. */
    if(!donor || donorSize!=884116 || edCheck(donor,donorSize)!=0x267710e2u ||
       edWord(donor+336)>donorSize-121*4 || edWord(donor+edWord(donor+336)+120*4)!=358348)
        return edFail(error,"The original EU ASSAULT level is required for the mounted gun.");
    const EdVersion *v=&d->now;
    EdTripod t;
    if(!edTripodRead(&t,v,patch,size,oldVrmHash,newVrmHash,error))return 0;
    int count=edCount(v,332),script=edCount(v,32),existing=edHasTripod(v);
    if(count>=32768)return edFail(error,"No free actor ID remains.");
    uint32_t pool=(v->size+3)&~3u,at=pool;
    uint32_t base=pool+(t.end-t.vertices),models=base+ED_TPD_BYTES,scripts=models+4*(t.models+1);
    if(existing){
        if(!edTripodExisting(&t,v,&script,error))return 0;
    }else{
        if(script>=256 || edWord(v->lvl)!=t.vertices || edWord(v->lvl+4)!=t.faces ||
           edWord(v->lvl+24)!=t.models || edWord(v->lvl+28)!=t.table)
            return edFail(error,"The map's model or script table cannot take this gun.");
        at=scripts+4*(script+1);
    }
    uint32_t table=at+108,total=table+4*(count+1);
    if(total>ED_MAX_LEVEL)return edFail(error,"This map is too large for another mounted gun.");
    EdVersion next;
    if(!edDraft(d,&next,error))return 0;
    uint8_t *b=realloc(next.lvl,total);
    if(!b){edVersionFree(&next);return edFail(error,"Not enough memory to add the mounted gun.");}
    memset(b+next.size,0,total-next.size);
    next.lvl=b;next.size=total;
    if(!existing){
        memcpy(b+pool,b+t.vertices,t.end-t.vertices);
        edTripodRelocate(&t,base);
        memcpy(b+base,t.data,ED_TPD_BYTES);
        edPutWord(b,pool);edPutWord(b+4,pool+(t.faces-t.vertices));
        edTripodTable(b,24,models,base+ED_TPD_KIND);
        edTripodTable(b,32,scripts,base+ED_TPD_SCRIPT);
    }
    uint8_t *s=b+at;
    memcpy(s,donor+358348,108); /* actor 120: no story links, one waypoint */
    edPutShort(s+18,facing);
    s[64]=(uint8_t)script;s[65]=(uint8_t)t.models;
    edPutShort(s+68,x);edPutShort(s+70,y);edPutShort(s+72,z);
    memcpy(s+100,s+68,6);
    edTripodTable(b,332,table,at);
    if(!edAdvancePickups(&next,count,error)){edVersionFree(&next);return 0;}
    next.selected=(EdRef){ED_ACTOR,count,0};
    return edCommit(d,&next,error);
}
#endif
