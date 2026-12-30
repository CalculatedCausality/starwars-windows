/* Real fixtures, private revisions. No save or dialogue APIs. */
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif
#include "editor/records.h"
#include "levels.h"

static const char *fixture;
static char error[160];
#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"%s:%d: %s: %s\n",fixture,__LINE__,#expr,error); \
    exit(1); \
} } while(0)
#define REJECT(expr) do { error[0]=0; CHECK(!(expr) && error[0]); error[0]=0; } while(0)

static void *load(const char *dir,const char *name,const char *ext,size_t *length){
    char path[128];
    snprintf(path,sizeof path,"modding/%s/%s.%s",dir,name,ext);
    FILE *f=fopen(path,"rb");
    if(!f)perror(path);
    CHECK(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);
    CHECK(n>0 && !fseek(f,0,SEEK_SET));
    char *p=malloc(n+1);
    CHECK(p && fread(p,1,n,f)==(size_t)n && !fclose(f));
    p[n]=0;
    if(length)*length=n;
    else CHECK(strlen(p)==(size_t)n);
    return p;
}

/* Compare every byte, including padding, unused flags and script payloads. */
static void same(const EdDoc *d,const EdVersion *expected){
    CHECK(d->now.size==expected->size);
    CHECK(!memcmp(d->now.lvl,expected->lvl,expected->size));
    CHECK(!strcmp(d->now.mis,expected->mis));
}

static void change(EdDoc *d,EdRef ref,const char *label,int value){
    EdItem item;
    CHECK(edItem(d,ref,&item));
    int values[ED_MAX_FIELDS],index=-1;
    for(int i=0;i<item.count;i++){
        values[i]=item.field[i].value;
        if(!strcmp(item.field[i].label,label))index=i;
    }
    CHECK(index>=0 && values[index]!=value);
    values[index]=value;
    CHECK(edApply(d,ref,values,0,error));
    CHECK(edItem(d,ref,&item) && item.field[index].value==value);
}

static void translate(uint8_t *p){
    edPutShort(p,edShort(p)+3);
    edPutShort(p+2,edShort(p+2)-2);
    edPutShort(p+4,edShort(p+4)+1);
}

static void move(EdDoc *d,EdRef ref,int whole){
    EdItem item;
    CHECK(edItem(d,ref,&item));
    CHECK(edMove(d,ref,item.x+3,item.y-2,item.z+1,whole,error));
}

static int pickups,events,timers,blocks;

/* Each shipped pickup has a single-member group on the following line. */
static void expectPickup(char *mis,int id){
    char *p=strstr(mis,"pickup ");
    if(!p)return;
    char *group=strstr(p,"\ngroup ");
    CHECK(group);
    char *member=strchr(group+7,' ');
    CHECK(member);
    char old[16],next[16];
    int n=snprintf(old,sizeof old,"%d",id);
    CHECK(snprintf(next,sizeof next,"%d",id+1)==n);
    CHECK(!strncmp(p+7,old,n) && !strncmp(member+1,old,n));
    memcpy(p+7,next,n);
    memcpy(member+1,next,n);
    pickups++;
}

static void placements(EdDoc *d,EdVersion *want){
    int count=edCount(want,0x14c),actor=0;
    while(actor<count && (edWord(edSpawn(want,actor))&0x2000))actor++;
    CHECK(actor<count);
    uint8_t *src=edSpawn(want,actor);
    int ways=edShort(src+98);
    size_t bytes=100+8*ways,at=(want->size+3)&~(size_t)3,table=at+bytes;
    uint32_t old=edWord(want->lvl+0x150);
    CHECK(edAppend(d,actor,0,error));
    CHECK(d->now.selected.type==ED_ACTOR && d->now.selected.id==count);
    expectPickup(want->mis,count);
    uint8_t *b=calloc(1,table+4*(count+1));
    CHECK(b);
    memcpy(b,want->lvl,want->size);
    want->size=table+4*(count+1);
    memcpy(b+at,src,bytes);
    memset(b+at+66,0,2);
    memset(b+at+76,0,4);
    memset(b+at+96,0,2);
    memcpy(b+table,b+old,4*count);
    edPutWord(b+table+4*count,at);
    edPutWord(b+0x14c,count+1);
    edPutWord(b+0x150,table);
    free(want->lvl);
    want->lvl=b;
    same(d,want);

    CHECK(edAppend(d,count,1,error));
    CHECK(d->now.selected.type==ED_WAY && d->now.selected.point==ways);
    size_t route=want->size;
    want->size+=bytes+8;
    b=realloc(want->lvl,want->size);
    CHECK(b);
    want->lvl=b;
    memcpy(b+route,b+at,bytes);
    memcpy(b+route+bytes,b+at+bytes-8,8);
    edPutShort(b+route+98,ways+1);
    edPutWord(b+table+4*count,route);
    same(d,want);

    uint8_t *s=b+route;
    EdRef copy={ED_ACTOR,count,0};
    for(int whole=1;whole>=0;whole--){
        move(d,copy,whole);
        translate(s+68);
        for(int i=0;i<(whole?ways+1:1);i++)translate(s+100+i*8);
        same(d,want);
    }
    move(d,(EdRef){ED_WAY,count,0},0);
    translate(s+100);
    translate(s+68);
    same(d,want);
    move(d,(EdRef){ED_WAY,count,ways},0);
    translate(s+100+8*ways);
    same(d,want);
    change(d,copy,"Spawn nearby",!(s[0]&1));
    s[0]^=1;
    same(d,want);
}

static void properties(EdDoc *d,EdVersion *want){
    uint8_t *b=want->lvl,*s=edSpawn(want,0);
    EdRef actor={ED_ACTOR,0,0};
    change(d,actor,"Health",1234);
    edPutShort(s+6,1234);
    change(d,actor,"Min. skill",s[25]==3?2:3);
    s[25]=s[25]==3?2:3;
    same(d,want);
    int copy=edCount(want,0x14c)-1;
    CHECK(edSetLink(d,0,ED_POINT_LINK,0,s[48]?0:1,error));
    s[48]=s[48]?0:1;
    CHECK(edSetLink(d,0,ED_PART_LINK,0,s[56]?0:1,error));
    s[56]=s[56]?0:1;
    int slot=0;
    while(slot<12 && s[36+slot])slot++;
    CHECK(slot<12 && edSetLink(d,0,ED_OTHER,slot,copy,error));
    s[36+slot]=copy;
    CHECK(edSetLink(d,0,ED_TRIGGER_LINK,0,s[32]?0:1,error));
    s[32]=s[32]?0:1;
    CHECK(edSetLink(d,0,ED_SOUND_LINK,0,s[28]?0:1,error));
    s[28]=s[28]?0:1;
    int n=edShort(s+96);
    CHECK(edSetLink(d,0,ED_DEATH,n,1,error));
    edPutShort(s+80+2*n,1);
    edPutShort(s+96,n+1);
    same(d,want);
    CHECK(edSetLink(d,0,ED_DEATH,n,-1,error));
    edPutShort(s+96,n);
    same(d,want);

    int i=0;
    uint8_t *trigger=b+edWord(b+0x15c);
    while(i<edCount(want,0x158) && edShort(trigger+12*i+8)==-1)i++;
    CHECK(i<edCount(want,0x158));
    trigger+=12*i;
    change(d,(EdRef){ED_TRIGGER,i,0},"Disabled",!(trigger[9]&128));
    trigger[9]^=128;
    same(d,want);
    change(d,(EdRef){ED_EMITTER,0,0},"Interval",123456);
    edPutWord(b+edWord(b+0x1b4)+8,123456);
    same(d,want);
    change(d,(EdRef){ED_CAMERA,0,0},"Cut instantly",!(b[0x4c]&4));
    b[0x4c]^=4;
    same(d,want);
}

static void world(EdDoc *d,EdVersion *want){
    for(int i=0;!timers && i<d->terrain.movers;i++){
        EdMover m;
        if(!edGetMover(want->lvl,want->size,i,d->city,&m) || !m.mutableDelay)continue;
        int delay=m.delay==2047?4:2047;
        change(d,(EdRef){ED_MOVER,i,0},"Return at",delay);
        uint8_t *p=want->lvl+m.head;
        edPutWord(p,(edWord(p)&~2047u)|delay);
        same(d,want);
        timers++;
    }
    for(int i=0;!blocks && i<d->terrain.slots;i++){
        EdSlot slot=d->terrain.slot[i];
        if(slot.shared || !slot.word)continue;
        int j=0;
        while(j<d->terrain.slots && (!d->terrain.slot[j].word || d->terrain.slot[j].word==slot.word))j++;
        CHECK(j<d->terrain.slots);
        uint32_t word=d->terrain.slot[j].word;
        CHECK(edBlockChange(d,i,j,error));
        edPutWord(want->lvl+slot.offset,word);
        same(d,want);
        CHECK(edHistory(d,1,error));
        edPutWord(want->lvl+slot.offset,slot.word);
        same(d,want);
        blocks++;
    }
}

static void history(EdDoc *d,EdVersion *want){
    EdRef player={ED_PLAYER,0,0};
    EdItem item;
    CHECK(edItem(d,player,&item));
    move(d,player,0);
    translate(want->lvl+0x2c);
    translate(want->lvl+0x3c);
    same(d,want);
    unsigned serial=d->now.serial;
    CHECK(edHistory(d,1,error));
    int cursor=d->cursor;
    EdVersion before,bad;
    CHECK(edDraft(d,&before,error) && edDraft(d,&bad,error));
    EdSlot *slots=d->terrain.slot;
    EdEvent *rows=d->events;
    int dx=edShort(before.lvl+0x3c)-item.x;
    CHECK(dx);
    REJECT(edMove(d,player,dx>0?32767:-32768,item.y,item.z,0,error));
    REJECT(edSetLink(d,0,ED_TRIGGER_LINK,0,65536,error));
    edPutShort(edSpawn(&bad,0)+98,0);
    REJECT(edCommit(d,&bad,error));
    CHECK(edMove(d,player,item.x,item.y,item.z,0,error));
    same(d,&before);
    CHECK(d->now.serial==before.serial && d->cursor==cursor && d->total==cursor+1);
    CHECK(d->terrain.slot==slots && d->events==rows);
    CHECK(edHistory(d,0,error) && d->now.serial==serial);
    same(d,want);
    CHECK(edHistory(d,1,error));
    move(d,(EdRef){ED_CAMERA,16,0},0);
    translate(before.lvl+0x3c);
    same(d,&before);
    CHECK(d->now.serial>serial);
    REJECT(edHistory(d,0,error));
    edVersionFree(&before);
}

static void eventMove(EdDoc *d,const EdVersion *want){
    for(int i=0;i<d->eventCount;i++){
        EdEvent e=d->events[i];
        if(!e.shape)continue;
        move(d,(EdRef){ED_EVENT,i,0},0);
        EdEvent moved=d->events[i];
        CHECK(moved.x==e.x+3 && moved.y==e.y-2);
        if(e.shape!=1)CHECK(moved.x2==e.x2+3 && moved.y2==e.y2-2);
        CHECK(d->now.size==want->size && !memcmp(d->now.lvl,want->lvl,want->size));
        /* Everything outside the selected line (including dialogue) is verbatim. */
        const char *start=want->mis;
        for(int line=1;line<e.line;line++){
            const char *end=strchr(start,'\n');
            CHECK(end);
            start=end+1;
        }
        size_t prefix=start-want->mis;
        CHECK(!strncmp(d->now.mis,want->mis,prefix));
        const char *edited=d->now.mis+prefix;
        CHECK(!strcmp(start+strcspn(start,"\n"),edited+strcspn(edited,"\n")));
        CHECK(edHistory(d,1,error));
        same(d,want);
        events++;
        break;
    }
}

static void checkLevel(const char *name,const char *dir,const char *mission){
    fixture=name;
    EdDoc d={.name=name,.city=!strcmp(name,"BIGCITY")};
    d.now.lvl=load(dir,name,"LVL",&d.now.size);
    d.now.mis=mission?load("built",mission,"MIS",NULL):calloc(1,1);
    CHECK(d.now.mis);
    EdVersion want;
    CHECK(edDraft(&d,&want,error));
    CHECK(edViewVersion(&d,&d.now,error));
    same(&d,&want);
    CHECK(!d.total && !d.cursor && !d.now.serial);
    if(mission)eventMove(&d,&want);
    placements(&d,&want);
    if(!mission && !strcmp(name,"FEDSHIP"))properties(&d,&want);
    world(&d,&want);
    history(&d,&want);
    edVersionFree(&want);
    edDocumentFree(&d);
}

int main(void){
    int packed=0;
    for(int i=0;i<campaignCount;i++){
        const char *name=campaignLevels[i];
        checkLevel(name,"extracted",NULL);
        packed+=packedCampaignLevel(name);
        checkLevel(name,packedCampaignLevel(name)?"built":"extracted",name);
    }
    CHECK(campaignCount==11 && packed==6 && customCount==6);
    const int ids[]={1,2,3,5,6,7};
    CHECK(!customLevelName(4));
    for(int i=0;i<customCount;i++){
        int id=customIdAt(i);
        CHECK(id==ids[i] && customLevelName(id) && customLevelId(customLevelName(id))==id);
        checkLevel(customLevelName(id),"built",customLevelName(customMapId(id)));
    }
    CHECK(pickups==3 && events && timers && blocks);
    printf("Editor records: 11 original, 17 expanded; %d pickup groups, %d event moves, mover and terrain OK\n",pickups,events);
    return 0;
}
