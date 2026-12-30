#ifndef NATIVE_MISSION_H
#define NATIVE_MISSION_H
#include "mission_log.h"
// Scripted levels: NAME.MIS beside a built level adds moving, breaking and
// pressable pieces and the rules that drive them (modding/tools/mission.py
// writes it). Pieces join the ground and wall queries, so whoever stands on one
// is carried as on a disc lift. Everything advances with the 30 Hz ticks, so a
// reloaded save replays it.
enum { EMITTERS=64, PIECES=192, RULES=128, CONDITIONS=4, ACTIONS=256, GROUPS=32, SWITCHES=24, PICKUPS=32 };
typedef struct {
    char name[24];
    float min[3],max[3],at[3],from[3],to[3],swing[3];
    int top,side,hidden,restores,crushes,button,pressed,held,activated,rock;
    int time,length,period,pause,phase,running,delay,falls;
    float speed,centre[3];
    int holdLeft,holdTotal,lock;
} MissionPiece;
enum { WHEN_START, WHEN_ENTER, WHEN_PRESS, WHEN_DEAD, WHEN_STAND, WHEN_SEQUENCE, WHEN_MARKED };
typedef struct {
    int type,index,met;
    float box[4];
    int second,limit,left;
} MissionCondition;
enum { DO_SAY, DO_CHECKPOINT, DO_MOVE, DO_FALL, DO_SHOW, DO_HIDE, DO_RUN, DO_WAKE,
       DO_CAMERA, DO_BLAST, DO_SHAKE, DO_CHECKPOINT3, DO_DUST, DO_WIN, DO_EXIT, DO_BOMBARD, DO_LOG, DO_SIGNAL };
typedef struct {
    int type,delay,index;
    int64_t due;
    float v[7];
    union {char text[64];MissionLog entry;};
} MissionAction;
typedef struct {int conditions,first,count,fired;MissionCondition when[CONDITIONS];} MissionRule;
enum { ORDER_NONE, ORDER_PENDING, ORDER_MARKED };
typedef struct {char name[24];int count,woken,bounded,order,ids[24];float box[4];} MissionGroup;
typedef struct {int x0,x1,y0,y1,floor;} MissionPit;
// Steam, smoke and embers from fixed places; they never touch the game.
typedef struct {int embers,period,size;unsigned colour;SVec at;} MissionEmitter;
typedef struct {int flag,taken;SVec at;} MissionItem;
static struct {
    int on,floor,pieces,rules,actions,groups,switches,emitters,shake,cameraTime,falls,done;
    int pits,hasFloor,checkpointZ,countdown,retry,holdLeft,cityEscort,nextOrder;
    MissionPit pit[RULES];
    float camera[6],checkpoint[3];
    char objective[64];
    int logs;
    const MissionLog *log[ACTIONS];
    MissionPiece piece[PIECES];
    MissionRule rule[RULES];
    MissionAction action[ACTIONS];
    MissionGroup group[GROUPS];
    MissionEmitter emitter[EMITTERS];
    int items;
    MissionItem item[ITEM_COUNT];
    int pickups;
    Spawn pickup[PICKUPS],**spawns;
    u32 *states;
    unsigned first;
    Face buttons[SWITCHES];
} mission;
// Ground that moves with whoever stands on it, and a wall solid from both sides.
static Face missionFloor={.flags=0x10080000},missionWall={.flags=0x803};

static int missionActive(void){return mission.on;}
static int missionPiece(const char *name){
    for(int i=0;i<mission.pieces;i++)if(!strcmp(mission.piece[i].name,name))return i;
    fprintf(stderr,"Mission: no piece %s\n",name);exit(1);
}
static int missionGroup(const char *name){
    for(int i=0;i<mission.groups;i++)if(!strcmp(mission.group[i].name,name))return i;
    fprintf(stderr,"Mission: no group %s\n",name);exit(1);
}
// The overlay marker opts an existing packed LVL into the same save check
// as an extracted level with an editor script. Earlier scripts without this
// marker already ran with LVL-only saves; retain their original behaviour.
static int missionOverlay(const char *line){
    return !strcmp(line,"overlay\n") || !strcmp(line,"overlay\r\n");
}
static int missionRetained(const char *line){
    return !strcmp(line,"retain\n") || !strcmp(line,"retain\r\n");
}
enum { MISSION_FULL, MISSION_RETAINED, MISSION_FREIGHT_1CDBD94 };
#ifdef __EMSCRIPTEN__
#define missionGunOverlay webFreight
#elif defined(_WIN32)
// Only the pinned gun overlay has the record layout used below. Verify
// its exact bytes on the already locked stream before translating an old save.
static int missionGunOverlay(FILE *f){
    static const BYTE expected[32]={
        0x88,0xcf,0xe4,0xda,0xb0,0xa8,0xc9,0x5a,0x39,0xa3,0x5c,0x08,0x2b,0x99,0x0a,0xaa,
        0xd7,0xad,0x96,0x0b,0x9c,0x35,0x78,0xa4,0x53,0xa6,0xac,0xde,0x97,0xd5,0x8b,0x74
    };
    BYTE data[9576],digest[32];
    DWORD size=sizeof digest;
    if(ftell(f)!=sizeof data)return 0;
    CHECK(!fseek(f,0,SEEK_SET) && fread(data,1,sizeof data,f)==sizeof data);
    HMODULE dll=LoadLibraryExW(L"crypt32.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!dll)return 0;
    BOOL (WINAPI *hash)(LPCWSTR,DWORD,void*,const BYTE*,DWORD,BYTE*,DWORD*)=
        (__typeof__(hash))GetProcAddress(dll,"CryptHashCertificate2");
    int match=hash && hash(L"SHA256",0,NULL,data,sizeof data,digest,&size) &&
              size==sizeof digest && !memcmp(digest,expected,sizeof digest);
    FreeLibrary(dll);
    return match;
}
#endif
static FILE *missionOpen(const char *level,int standalone,int *mode){
    char path[MAX_PATH];
    CHECK(snprintf(path,sizeof path,"%s%s.MIS",useBuilt || standalone?"modding/built/":"",level)<MAX_PATH);
    if(standalone && restoring && levelHash==saved.levelHash)return NULL;
    // Keep the same file open from the save check through parsing.
    FILE *f=_fsopen(path,"rb",_SH_DENYWR);
    if(!f){CHECK(errno==ENOENT && battlefield<2);return NULL;}
    if(!standalone){
        char first[10];
        int overlay=fgets(first,sizeof first,f) && missionOverlay(first);
        CHECK(!ferror(f) && !fseek(f,0,SEEK_SET));
        if(!overlay)return f;
        if(restoring && levelHash==saved.levelHash){
            // Earlier Expanded ship saves already used the lockers and lift.
            // Replay just the retained sections, including on a second save.
            CHECK(fgets(first,sizeof first,f));
            int retain=fgets(first,sizeof first,f) && missionRetained(first);
            CHECK(!ferror(f));
            if(!retain){fclose(f);return NULL;}
            CHECK(!fseek(f,0,SEEK_SET));
            *mode=MISSION_RETAINED;
            return f;
        }
    }
    u8 bytes[4096];
    unsigned hash=levelHash;
    size_t n;
    while((n=fread(bytes,1,sizeof bytes,f))!=0)hash=extendFingerprint(hash,bytes,n);
    CHECK(!ferror(f));
    if(!ftell(f)){fclose(f);return NULL;}
    // v2 stores FNV(LVL + MIS). Keep the freight fingerprint on resave,
    // so continuing an old game never enables the new console mid-route.
    if(restoring && !standalone && useBuilt && !battlefield && !_stricmp(level,"FEDSHIP") &&
       saved.version==0x504d0002 && !saved.original && !saved.battle &&
       levelHash==0x812913c6u && saved.levelHash==0xe425b5b7u && hash==0x3c7fab5fu &&
       missionGunOverlay(f)){
        *mode=MISSION_FREIGHT_1CDBD94;
        hash=saved.levelHash;
    }
    CHECK(!fseek(f,0,SEEK_SET));
    levelHash=hash!=levelHash?hash:~hash;
    return f;
}
// Only extend the relocated pointer list. Leave the original pickup, its
// location and any actors it unlocks untouched. Actor.number is a signed short.
static void missionShorts(const char *rest,int *args,int count){
    for(int i=0;i<count;i++){
        CHECK(*rest==' ' || *rest=='\t');
        char *end;
        long n=strtol(rest,&end,10);
        CHECK(end!=rest && n>=-32768 && n<=32767);
        args[i]=(int)n;
        rest=end;
    }
    CHECK(!rest[strspn(rest," \t\r\n")]);
}
static void missionPickup(const char *level,const char *rest){
    int args[5];
    missionShorts(rest,args,5);
    Level *l=D_8009A9A0;
    int id=args[0],source=args[1],base=l->spawnCount-mission.pickups;
    CHECK(mission.pickups<PICKUPS && id==l->spawnCount && source>=0 && source<base);
    const Spawn *s=l->spawns[source];
    // handlePlayerItemPickup takes shields, health and weapon ammo only.
    // FEDSHIP's idle animation is script 2. Script 0 changes the gas-room state.
    int idle=!_stricmp(level,"FEDSHIP")?2:0;
    CHECK((s->what==10 || (s->what>=13 && s->what<28 && s->what!=BODY_CRATE)) &&
          s->script==idle && s->wayCount==1 && l->unk20>idle && s->kind<l->unk18);
    if(!mission.spawns){
        mission.spawns=calloc(base+PICKUPS,sizeof *mission.spawns);
        CHECK(mission.spawns);
        memcpy(mission.spawns,l->spawns,base*sizeof *mission.spawns);
        l->spawns=mission.spawns;
    }
    Spawn *item=mission.pickup+mission.pickups++;
    memcpy(item,s,offsetof(Spawn,way));
    item->flags&=~SPAWN_ON;
    item->made=item->nextCount=0;
    item->actor=NULL;
    item->x=args[2];item->y=args[3];item->z=args[4];
    item->way[0]=(SVec){item->x,item->y,item->z};
    l->spawns[l->spawnCount++]=item;
}
static void checkMissionRecord(const char *line){
    const char *eol=line+strcspn(line,"\r\n");
    CHECK(eol-line<=509 && !strpbrk(line,"\v\f") &&
          (!*eol || !strcmp(eol,"\n") || !strcmp(eol,"\r\n")));
}
static int missionDuration(const char *duration){
    CHECK(*duration && strspn(duration,"0123456789")==strlen(duration));
    unsigned long limit=strtoul(duration,NULL,10);
    CHECK(limit>=1 && limit<=32767);
    return (int)limit;
}
static void missionLoad(const char *level,FILE *f,int mode){
    char line[512];
    memset(&mission,0,sizeof mission);
    mission.on=1;
    MissionRule *rule=NULL;
    int number=0,overlay=0,retained=0,sawRetain=0;
    // A truncated line or embedded NUL must not hide extra exit arguments.
    for(;;){
        int ch,n=0;
        while((ch=fgetc(f))!=EOF){
            CHECK(ch && n<511);
            line[n++]=ch;
            if(ch=='\n')break;
        }
        if(!n)break;
        line[n]=0;
        if(++number==1){
            overlay=missionOverlay(line);
            if(overlay)continue;
        }
        if(overlay){
            int begin=missionRetained(line);
            if(begin || !strcmp(line,"endretain\n") || !strcmp(line,"endretain\r\n")){
                CHECK(begin!=retained && (sawRetain || number==2));
                CHECK(!rule || (rule->conditions && rule->count));
                rule=NULL;retained=begin;sawRetain=1;
                continue;
            }
            if(mode==MISSION_RETAINED && !retained)continue;
            if(mode==MISSION_FREIGHT_1CDBD94){
                // Omit both pieces, the button and both show actions.
                if((number>=75 && number<=77) || number==216 || number==217)continue;
                if(number==218){
                    char *tail=strstr(line,"||Lower hangar guns switched to|local control.");
                    CHECK(tail);
                    strcpy(tail,"||Receipt confirmed by Naboo|flight control.\n");
                }
            }
        }
        char word[24]={0},a[24]={0},b[24]={0};
        int used=0;
        if(sscanf(line,"%23s%n",word,&used)!=1)continue;
        const char *rest=line+used;
        if(!strcmp(word,"cityEscort")){
            CHECK(overlay && !rule && !mission.cityEscort && !_stricmp(level,"BIGCITY"));
            CHECK(!rest[strspn(rest," \t\r\n")]);
            mission.cityEscort=1;
        }else if(!strcmp(word,"floor")){
            CHECK(sscanf(rest,"%d",&mission.floor)==1 && !mission.hasFloor);
            CHECK(mission.floor>=-32768 && mission.floor<=32767);
            mission.hasFloor=1;
        }else if(!strcmp(word,"pit")){
            CHECK(mission.pits<RULES);
            MissionPit *p=mission.pit+mission.pits++;
            CHECK(sscanf(rest,"%d%d%d%d%d",&p->x0,&p->x1,&p->y0,&p->y1,&p->floor)==5);
            CHECK(p->x0<p->x1 && p->y0<p->y1 && p->floor>=-32768 && p->floor<=32767);
        }else if(!strcmp(word,"piece")){
            CHECK(mission.pieces<PIECES);
            MissionPiece *p=mission.piece+mission.pieces++;
            CHECK(sscanf(rest,"%23s %f %f %f %f %f %f %d %d %d %d %d",p->name,p->min,p->max,p->min+1,p->max+1,
                p->min+2,p->max+2,&p->top,&p->side,&p->hidden,&p->restores,&p->crushes)==12);
            p->button=-1;
        }else if(!strcmp(word,"rock")){
            char extra;
            CHECK(!rule && sscanf(rest,"%23s %c",a,&extra)==1);
            MissionPiece *p=mission.piece+missionPiece(a);
            // Crushing uses a box test, so it cannot be enabled on a rock.
            CHECK(!p->rock && !p->crushes && p->button<0);
            for(int k=0;k<3;k++)
                CHECK(p->min[k]>=-32768 && p->max[k]<=32767 && p->max[k]-p->min[k]>=1);
            p->rock=1;
        }else if(!strcmp(word,"button")){
            CHECK(sscanf(rest,"%23s",a)==1 && mission.switches<SWITCHES);
            MissionPiece *p=mission.piece+missionPiece(a);
            CHECK(!p->rock && p->button<0);
            p->button=mission.switches++;
        }else if(!strcmp(word,"item")){
            int v[4];
            checkMissionRecord(line);
            CHECK(!rule && mission.items<ITEM_COUNT);
            missionShorts(rest,v,4);
            CHECK(itemName(v[0]));
            for(int i=0;i<mission.items;i++)CHECK(mission.item[i].flag!=v[0]);
            mission.item[mission.items++]=(MissionItem){v[0],0,{v[1],v[2],v[3]}};
        }else if(!strcmp(word,"lock")){
            checkMissionRecord(line);
            CHECK(!rule && sscanf(rest,"%23s%n",a,&used)==1);
            MissionPiece *p=mission.piece+missionPiece(a);
            CHECK(p->button>=0 && !p->lock);
            missionShorts(rest+used,&p->lock,1);
            CHECK(itemName(p->lock));
        }else if(!strcmp(word,"shuttle")){
            MissionPiece *p;float s[3];int period,pause,on;
            CHECK(sscanf(rest,"%23s %f %f %f %d %d %d",a,s,s+1,s+2,&period,&pause,&on)==7 && period>0);
            p=mission.piece+missionPiece(a);
            memcpy(p->swing,s,sizeof s);p->period=period;p->pause=pause;p->running=on;
        }else if(!strcmp(word,"pickup")){
            CHECK(overlay && !rule);
            missionPickup(level,rest);
        }else if(!strcmp(word,"group")){
            CHECK(mission.groups<GROUPS);
            MissionGroup *g=mission.group+mission.groups++;
            int n;
            CHECK(sscanf(rest,"%23s%n",g->name,&used)==1);rest+=used;
            while(sscanf(rest,"%d%n",&n,&used)==1){
                CHECK(g->count<24 && (unsigned)n<D_8009A9A0->spawnCount);
                g->ids[g->count++]=n;rest+=used;
                if(D_8009A9A0->spawns[n]->flags&1)g->woken=1;
            }
        }else if(!strcmp(word,"smoke") || !strcmp(word,"embers")){
            CHECK(mission.emitters<EMITTERS);
            MissionEmitter *e=mission.emitter+mission.emitters++;
            int x,y,z;
            e->embers=word[0]=='e';
            CHECK(sscanf(rest,"%d %d %d %d %d %x",&x,&y,&z,&e->period,&e->size,&e->colour)==6 && e->period>0);
            e->at=(SVec){x,y,z};
        }else if(!strcmp(word,"keep")){
            float box[4];
            CHECK(sscanf(rest,"%23s %f %f %f %f",a,box,box+1,box+2,box+3)==5);
            MissionGroup *g=mission.group+missionGroup(a);
            memcpy(g->box,box,sizeof box);g->bounded=1;
        }else if(!strcmp(word,"when")){
            CHECK(mission.rules<RULES);
            rule=mission.rule+mission.rules++;
            rule->first=mission.actions;
        }else if(!strcmp(word,"if")){
            CHECK(rule && rule->conditions<CONDITIONS && sscanf(rest,"%23s%n",a,&used)==1);
            MissionCondition *c=rule->when+rule->conditions++;
            rest+=used;
            if(!strcmp(a,"start"))c->type=WHEN_START;
            else if(!strcmp(a,"enter")){
                c->type=WHEN_ENTER;
                CHECK(sscanf(rest,"%f %f %f %f",c->box,c->box+1,c->box+2,c->box+3)==4);
            }else if(!strcmp(a,"sequence")){
                char second[24],duration[512],extra;
                CHECK(sscanf(rest,"%23s%*[ \t]%23s%*[ \t]%511s %c",b,second,duration,&extra)==3);
                c->type=WHEN_SEQUENCE;
                c->index=missionPiece(b);c->second=missionPiece(second);c->limit=missionDuration(duration);
                CHECK(c->index!=c->second && mission.piece[c->index].button>=0 &&
                      mission.piece[c->second].button>=0);
            }else if(!strcmp(a,"marked")){
                char extra;
                CHECK(overlay && battlefield==1 && !campaignMap);
                checkMissionRecord(line);
                CHECK(sscanf(rest,"%23s %c",b,&extra)==1);
                c->type=WHEN_MARKED;c->index=missionGroup(b);
            }else if(!strcmp(a,"hold")){
                char duration[512],extra;
                checkMissionRecord(line);
                CHECK(sscanf(rest,"%23s%*[ \t]%511s %c",b,duration,&extra)==2);
                c->type=WHEN_STAND;c->index=missionPiece(b);c->limit=missionDuration(duration);
            }else{
                CHECK(sscanf(rest,"%23s",b)==1);
                c->type=!strcmp(a,"press")?WHEN_PRESS:!strcmp(a,"dead")?WHEN_DEAD:WHEN_STAND;
                CHECK(c->type!=WHEN_STAND || !strcmp(a,"stand"));
                c->index=c->type==WHEN_DEAD?missionGroup(b):missionPiece(b);
            }
            // A timed plate is the only surface the player can hold. Keep
            // the old reader's treatment of untimed, hand-written rules.
            if(c->type==WHEN_STAND)for(MissionCondition *prior=rule->when;prior<c;prior++)
                CHECK(prior->type!=WHEN_STAND || (!prior->limit && !c->limit));
        }else if(!strcmp(word,"do")){
            static const struct {const char *name;int named,numbers;} verbs[]={
                {"say",0,0},{"checkpoint",0,3},{"move",1,4},{"fall",1,1},{"show",1,0},{"hide",1,0},
                {"run",1,0},{"wake",2,0},{"camera",0,7},{"blast",0,3},{"shake",0,1},
                {"checkpoint3",0,4},{"dust",0,4},{"win",0,0},{"exit",0,0},{"bombard",2,0},{"log",0,0},
                {"signal",0,0}};
            CHECK(rule && mission.actions<ACTIONS);
            MissionAction *x=mission.action+mission.actions++;
            rule->count++;
            const char *start=rest+strspn(rest," \t");
            char *end;
            errno=0;
            long delay=strtol(start,&end,10);
            CHECK(end!=start && !errno && delay>=INT_MIN && delay<=INT_MAX);
            x->delay=(int)delay;
            CHECK(sscanf(end,"%23s%n",a,&used)==1);rest=end+used;
            for(x->type=0;x->type<=DO_SIGNAL && strcmp(a,verbs[x->type].name);x->type++);
            CHECK(x->type<=DO_SIGNAL);
            x->due=-1;
            if(x->type==DO_EXIT || x->type==DO_BOMBARD || x->type==DO_LOG || x->type==DO_SIGNAL){
                CHECK(start+strspn(start,"0123456789")==end && (*end==' ' || *end=='\t'));
                CHECK(*rest==' ' || *rest=='\t');
            }
            if(x->type==DO_EXIT){
                CHECK(battlefield && !campaignMap);
                CHECK(sscanf(rest,"%23s%n",b,&used)==1);
                rest+=used;
                x->index=customLevelId(b);
                CHECK(x->index && !strcmp(b,customLevelName(x->index)) &&
                      customMapId(x->index)!=battlefield && !rest[strspn(rest," \t\r\n")]);
            }
            if(x->type==DO_SAY){
                snprintf(x->text,sizeof x->text,"%s",rest+strspn(rest," "));
                x->text[strcspn(x->text,"\r\n")]=0;
            }
            if(x->type==DO_LOG){
                checkMissionRecord(line);
                rest+=strspn(rest," \t");
                CHECK(parseMissionLog(&x->entry,rest,strcspn(rest,"\r\n")));
            }
            if(x->type==DO_SIGNAL){
                // One original level output, never another mission switch.
                checkMissionRecord(line);
                CHECK(overlay && strspn(rest+strspn(rest," \t"),"0123456789"));
                missionShorts(rest,&x->index,1);
                CHECK(x->index>0 && (unsigned)x->index<=moverCount);
            }
            if(verbs[x->type].named){
                CHECK(sscanf(rest,"%23s%n",b,&used)==1);rest+=used;
                x->index=verbs[x->type].named==2?missionGroup(b):missionPiece(b);
            }
            if(x->type==DO_BOMBARD){
                CHECK(overlay && battlefield==1 && !campaignMap);
                checkMissionRecord(line);
                CHECK(mission.group[x->index].count && !rest[strspn(rest," \t\r\n")]);
                mission.group[x->index].order=ORDER_PENDING;
            }
            for(int i=0;i<verbs[x->type].numbers;i++){
                if(x->type==DO_DUST){
                    char *end;
                    CHECK(*rest==' ' || *rest=='\t');
                    long n=strtol(rest,&end,10);
                    CHECK(end!=rest && (i==3 ? n>=1 && n<=512 : n>=-32768 && n<=32767));
                    x->v[i]=n;rest=end;
                    continue;
                }
                CHECK(sscanf(rest,"%f%n",x->v+i,&used)==1);rest+=used;
            }
            if(x->type==DO_DUST)CHECK(x->delay>=0 && !rest[strspn(rest," \t\r\n")]);
        }else{
            fprintf(stderr,"Mission: unknown line %s",line);exit(1);
        }
    }
    CHECK(!ferror(f) && !retained);
    fclose(f);
    for(int i=0;i<mission.rules;i++){
        MissionRule *r=mission.rule+i;
        for(int j=0;j<r->conditions;j++){
            MissionCondition *c=r->when+j;
            if(c->type==WHEN_MARKED)CHECK(mission.group[c->index].order==ORDER_PENDING);
        }
    }
    // The disc's button action marks a number in the level's mover states.
    // Give ours numbers past the real movers, in a longer copy of that list.
    u32 *states=(u32*)D_8009A9A4;
    unsigned movers=0;
    while(states[movers])movers++;
    CHECK(movers+1+mission.switches<=255);
    mission.first=movers+1;
    mission.states=calloc(movers+1+SWITCHES,sizeof *mission.states);
    CHECK(mission.states);
    memcpy(mission.states,states,movers*sizeof *states);
    D_8009A9A4=(u8*)mission.states;
    for(int i=0;i<mission.switches;i++)
        mission.buttons[i]=(Face){.flags=0x40903,.blocks=mission.first+i+1};
    const SVec *start=&D_8009A9A0->cameraAt;
    mission.checkpoint[0]=start->x;mission.checkpoint[1]=start->y;mission.checkpoint[2]=D_8009A9A0->unk34.y;
    mission.checkpointZ=mission.hasFloor?mission.floor:start->z;
    printf("Mission %s: %d pieces, %d switches, %d rules\n",level,mission.pieces,mission.switches,mission.rules);
}
static float missionAt(const MissionPiece *p,int axis,int high){
    return (high?p->max:p->min)[axis]+p->at[axis];
}
// One 256 tile of a face: corner, then the two edges, facing edge1 x edge2.
static void missionQuad(Vec a,Vec u,Vec v,int kind,Contact contact){
    Vec points[4]={a,addScaled(a,u,1),addScaled(a,v,1),addScaled(addScaled(a,u,1),v,1)};
    polygon(points,(int[]){0,1,2,3},kind,contact);
}
static void missionFace(Vec a,Vec u,Vec v,int kind,Contact contact){
    int n=max(1,(int)ceilf(sqrtf(dot(u,u))/256)),m=max(1,(int)ceilf(sqrtf(dot(v,v))/256));
    Vec du=addScaled((Vec){0},u,1.f/n),dv=addScaled((Vec){0},v,1.f/m);
    for(int i=0;i<n;i++)for(int j=0;j<m;j++)
        missionQuad(addScaled(addScaled(a,du,i),dv,j),du,dv,kind,contact);
}
// The same triangles feed the renderer and the ground/wall grid. Rotate the
// asymmetric footprint by quarter turns without consuming gameplay randomness.
static void missionRock(const MissionPiece *p,int index,Vec base,float w,float d,float h,
                        Contact top,Contact side){
    static const float rim[7][3]={
        {.02f,.34f,.48f},{.31f,0,.69f},{.78f,.05f,.53f},{1,.43f,.75f},
        {.86f,.81f,.56f},{.41f,1,.70f},{0,.76f,.62f}};
    Vec v[15];
    float bevel=fminf(h*.44f,fminf(w,d)*.17f);
    for(int i=0;i<7;i++){
        float x=rim[i][0],y=rim[i][1];
        for(int k=0;k<(index&3);k++){float t=x;x=1-y;y=t;}
        v[i]=(Vec){base.x+w*x,base.y+d*y,base.z};
        float scale=rim[i][2];
        v[i+7]=(Vec){base.x+w*(.5f+(x-.5f)*scale),base.y+d*(.5f+(y-.5f)*scale),
                     base.z+h-bevel*(1-scale)*1.9f};
    }
    v[14]=(Vec){base.x+w*.48f,base.y+d*.54f,base.z+h};
    for(int i=0;i<7;i++){
        int j=(i+1)%7;
        polygon(v,(int[]){i,j,i+7,j+7},p->side,side);
        polygon(v,(int[]){i+7,j+7,14,14},p->top,top);
    }
}
// Called with the disc's movers, so the pieces are drawn and solid together.
static void missionEmit(void){
    if(!mission.on)return;
    for(int i=0;i<mission.pieces;i++){
        MissionPiece *p=mission.piece+i;
        if(p->hidden)continue;
        float x0=missionAt(p,0,0),x1=missionAt(p,0,1),y0=missionAt(p,1,0),y1=missionAt(p,1,1);
        float z0=missionAt(p,2,0),z1=missionAt(p,2,1),w=x1-x0,d=y1-y0,h=z1-z0;
        // Animation advances before drawing. Keep the centre of the mesh
        // actually emitted, including during a shuttle trip.
        p->centre[0]=(x0+x1)*.5f;p->centre[1]=(y0+y1)*.5f;p->centre[2]=z1;
        Contact top={&missionFloor,i+1,-1,{x0,y0,z0}},side={&missionWall,i+1,-1,{x0,y0,z0}};
        if(p->rock){
            missionRock(p,i,(Vec){x0,y0,z0},w,d,h,top,side);
            continue;
        }
        if(p->button>=0)side.kind=mission.buttons+p->button;
        missionFace((Vec){x0,y0,z1},(Vec){w,0,0},(Vec){0,d,0},p->top,top);
        missionFace((Vec){x0,y0,z1},(Vec){0,d,0},(Vec){0,0,-h},p->side,side);
        missionFace((Vec){x1,y1,z1},(Vec){0,-d,0},(Vec){0,0,-h},p->side,side);
        missionFace((Vec){x1,y0,z1},(Vec){-w,0,0},(Vec){0,0,-h},p->side,side);
        missionFace((Vec){x0,y1,z1},(Vec){w,0,0},(Vec){0,0,-h},p->side,side);
    }
}
static void fxFlash(SVec *at,int size,int delay,int duration,u32 colour,int smoke);

// Only a new press counts. Each pair owns its clock, even when two rules
// share a switch. The last tick is playable and pressing the first re-arms it.
static void missionSequence(MissionCondition *c){
    const MissionPiece *first=mission.piece+c->index,*second=mission.piece+c->second;
    if(first->activated){
        c->left=c->limit;
        mission.retry=0;
        printf("Switch pair %s %s armed at %u\n",first->name,second->name,ticks);
    }else if(!c->left)return;
    else if(second->activated){
        c->met=1;c->left=0;
        mission.retry=0;
        printf("Switch pair %s %s completed at %u\n",first->name,second->name,ticks);
        return;
    }else if(!--c->left){
        mission.retry=60;
        printf("Switch pair %s %s expired at %u\n",first->name,second->name,ticks);
        return;
    }
    if(!mission.countdown || c->left<mission.countdown)mission.countdown=c->left;
    if(!second->hidden && (c->limit-c->left)%10==0){
        float x=(missionAt(second,0,0)+missionAt(second,0,1))/2;
        float y=(missionAt(second,1,0)+missionAt(second,1,1))/2;
        float z=missionAt(second,2,1)+36;
        if(x>=-32768 && x<=32767 && y>=-32768 && y<=32767 && z>=-32768 && z<=32767){
            SVec lamp={x,y,z};
            fxFlash(&lamp,56,0,10,0x68eaff,0);
        }
    }
}
static int missionMet(MissionCondition *c,const Player *p){
    if(c->type==WHEN_START)return 1;
    if(c->type==WHEN_STAND){
        // The ground search can see a plate far below a jump. Use the
        // surface actually emitted this tick, before its next movement.
        const MissionPiece *q=mission.piece+c->index;
        const FaceHit *under=&p->hero.under;
        if(q->hidden || under->face!=(u32)&missionFloor || under->thing!=c->index+1)return 0;
        if(q->rock || c->limit){
            // Sample the actual triangle at the player's final position. A
            // rock slopes away from its peak, and the last stride off a timed
            // plate must not count as an extra tick on it.
            SVec at=p->at;
            FaceHit hit={0};
            findGroundFaceAtPoint(&at,&hit);
            return hit.face==under->face && hit.thing==under->thing && !hit.distance;
        }
        return p->at.z==under->corner.z+(int)(q->max[2]-q->min[2]);
    }
    // The others stay met once they have happened.
    if(c->met)return 1;
    if(c->type==WHEN_ENTER)
        c->met=p->at.x>=c->box[0] && p->at.x<c->box[1] && p->at.y>=c->box[2] && p->at.y<c->box[3];
    else if(c->type==WHEN_PRESS)c->met=mission.piece[c->index].pressed;
    else if(c->type==WHEN_SEQUENCE)missionSequence(c);
    else if(c->type==WHEN_MARKED)c->met=mission.group[c->index].order==ORDER_MARKED;
    else{
        const MissionGroup *g=mission.group+c->index;
        c->met=g->woken;
        for(int i=0;i<g->count && c->met;i++){
            Spawn *s=D_8009A9A0->spawns[g->ids[i]];
            Actor *a=s->actor;
            // Siege targets run a death script after the killing blow.
            // A live actor that simply left the area cannot complete it.
            if(g->order!=ORDER_NONE)c->met=a?(a->health<=0 && a->unk11F):s->made==2;
            else c->met=a?a->health<=0:s->made!=0;
        }
    }
    return c->met;
}
// Count contact only after the rest of the rule is ready. A fall, jump
// or interruption restarts the full wait. Only a fired rule stays complete.
static int missionHold(MissionCondition *c,int ready,const Player *p){
    MissionPiece *plate=mission.piece+c->index;
    if(!ready || p->mode!=PLAYER_PLAYS || p->dead || !missionMet(c,p)){
        if(c->left)printf("Plate %s released at %u\n",plate->name,ticks);
        c->left=0;
        if(!ready || plate->hidden)return 0;
    }else{
        if(!c->left){
            c->left=c->limit;
            printf("Plate %s started at %u for %d ticks\n",plate->name,ticks,c->limit);
        }
        if(!--c->left){
            printf("Plate %s completed at %u\n",plate->name,ticks);
            return 1;
        }
        if(!mission.holdLeft || c->left<mission.holdLeft)mission.holdLeft=c->left;
    }
    int remaining=c->left?c->left:c->limit;
    if(!plate->holdLeft || remaining<plate->holdLeft){
        plate->holdLeft=remaining;
        plate->holdTotal=c->limit;
    }
    return 0;
}
static void missionDo(MissionAction *x){
    MissionPiece *p=(x->type>=DO_MOVE && x->type<=DO_RUN)?mission.piece+x->index:NULL;
    switch(x->type){
    case DO_SAY:
        snprintf(mission.objective,sizeof mission.objective,"%s",x->text);
        printf("Mission %u: %s\n",ticks,x->text);break;
    case DO_LOG:
        // A rule can fire again on a checkpoint retry. Keep the original entry.
        for(int i=0;i<mission.logs;i++)if(mission.log[i]==&x->entry)return;
        mission.log[mission.logs++]=&x->entry;
        printf("Ship log %u: %s\n",ticks,x->entry.title);
        break;
    case DO_SIGNAL:
        // The level advances this on its next tick, as with a button press.
        dispatchButton(x->index);
        break;
    case DO_CHECKPOINT:
        memcpy(mission.checkpoint,x->v,sizeof mission.checkpoint);
        mission.checkpointZ=mission.hasFloor?mission.floor:D_8009A9A0->cameraAt.z;
        break;
    case DO_CHECKPOINT3:
        mission.checkpoint[0]=x->v[0];mission.checkpoint[1]=x->v[1];
        mission.checkpointZ=x->v[2];mission.checkpoint[2]=x->v[3];
        break;
    case DO_MOVE:
        memcpy(p->from,p->at,sizeof p->at);memcpy(p->to,x->v,sizeof p->to);
        p->length=max(1,(int)x->v[3]);p->time=0;break;
    case DO_FALL:p->falls=1;p->delay=x->v[0];p->speed=0;break;
    case DO_SHOW:p->hidden=0;break;
    case DO_HIDE:p->hidden=1;break;
    case DO_RUN:p->running=1;break;
    case DO_WAKE:{
        MissionGroup *g=mission.group+x->index;
        g->woken=1;
        for(int i=0;i<g->count;i++)D_8009A9A0->spawns[g->ids[i]]->flags|=1;
        break;}
    case DO_BOMBARD:{
        MissionGroup *g=mission.group+x->index;
        // Keep the order, never a pointer to a vehicle that may despawn.
        g->order=ORDER_MARKED;
        printf("Signal %u: catapults targeting %s\n",ticks,g->name);
        break;}
    case DO_CAMERA:memcpy(mission.camera,x->v,sizeof mission.camera);mission.cameraTime=x->v[6];break;
    case DO_BLAST:spawnImpactEffectAtCoords(0,x->v[0],x->v[1],x->v[2],1);break;
    case DO_DUST:{
        SVec at={x->v[0],x->v[1],x->v[2]};
        fxFlash(&at,x->v[3],0,36,0x507ba4,1);
        if(route)printf("Dust %u at %d %d %d size %d\n",ticks,at.x,at.y,at.z,(int)x->v[3]);
        break;}
    case DO_SHAKE:mission.shake=x->v[0];break;
    case DO_WIN:
    case DO_EXIT:
        if(!levelFailed() && D_800B6AD8!=3 && !D_8007A7A8->dead){
            customExit=x->type==DO_EXIT?x->index:0;
            D_800B6AD8=3;
        }
        break;
    }
}
void requestPlayerCharacterChange(int who,SVec *at,int around),decreasePlayerHealth(int amount);
static void missionReturn(Player *p){
    SVec to={mission.checkpoint[0],mission.checkpoint[1],mission.checkpointZ};
    requestPlayerCharacterChange(p->who,&to,(int)mission.checkpoint[2]);
    if(D_800B2F10->health>15)decreasePlayerHealth(15);
    mission.falls++;
    printf("Mission %u: back to the checkpoint from %d %d %d\n",ticks,p->at.x,p->at.y,p->at.z);
    // What broke under the player is whole again for the next try.
    mission.holdLeft=0;
    for(int i=0;i<mission.pieces;i++){
        MissionPiece *q=mission.piece+i;
        q->holdLeft=0;
        if(q->restores){q->falls=q->hidden=0;q->at[0]=q->at[1]=q->at[2]=0;}
    }
    for(int i=0;i<mission.rules;i++){
        MissionRule *r=mission.rule+i;
        for(int k=0;k<r->conditions;k++){
            MissionCondition *c=r->when+k;
            if(c->type!=WHEN_STAND)continue;
            c->left=0;
            if(mission.piece[c->index].restores){
                r->fired=0;
                for(int j=0;j<r->count;j++)mission.action[r->first+j].due=-1;
            }
        }
    }
}
void spawnSparkBurst(int lists,SVec *at,int gravity,int narrow,int aging,int blend,int streak,u32 colour,u32 tail,int drag);
static void missionAir(const Player *p){
    for(int i=0;i<mission.emitters;i++){
        MissionEmitter *e=mission.emitter+i;
        if((ticks+i*7)%e->period || abs(e->at.x-p->at.x)>3600 || abs(e->at.y-p->at.y)>3600)continue;
        if(e->embers)spawnSparkBurst(1,&e->at,-5,3,70,1,0,e->colour,e->colour,3900);
        else fxFlash(&e->at,e->size,0,45,e->colour,1);
    }
}
// Only the playable lower room gets a lower fall threshold. The surrounding
// chasms still return the player, and unmodified campaign floors stay intact.
static int missionBelowFloor(SVec at){
    for(int i=0;i<mission.pits;i++){
        const MissionPit *p=mission.pit+i;
        if(at.x>=p->x0 && at.x<p->x1 && at.y>=p->y0 && at.y<p->y1)
            return at.z<p->floor-220;
    }
    return mission.hasFloor && at.z<mission.floor-220;
}
/* A placed item is available once. A script can subsequently spend it or
   switch characters. The item must stay gone in both cases. */
static void missionCollect(Player *p){
    if(p->mode!=PLAYER_PLAYS || p->dead)return;
    for(int i=0;i<mission.items;i++){
        MissionItem *item=mission.item+i;
        if(item->taken || carryingItem(item->flag))continue;
        int x=p->at.x-item->at.x,y=p->at.y-item->at.y;
        if(abs(x)>144 || abs(y)>144 || x*x+y*y>144*144 || abs(p->at.z-item->at.z)>80)continue;
        if(findSphereSweepHitFace(&p->at,&item->at,96,0,3,2,0))continue;
        item->taken=1;
        D_800B7D0C[item->flag>>3]|=1u<<(item->flag&7);
        missionItemNotice(item->flag,1);
    }
}
static void missionTick(Player *p){
    if(!mission.on)return;
    missionAir(p);
    mission.holdLeft=mission.countdown=0;
    if(mission.retry)mission.retry--;
    // Drawing follows this tick. Count down the previous shot before a
    // new action takes over, so even a one-tick cut is visible.
    if(mission.cameraTime>0)mission.cameraTime--;
    for(int i=0;i<mission.pieces;i++){
        MissionPiece *q=mission.piece+i;
        q->holdLeft=0;
        // The press animation repeats MARK_PASSED for several frames.
        // A new activation starts only after the mover signal drops.
        int signal=q->button>=0 && mission.states[mission.first+q->button];
        q->activated=signal && !q->held;
        q->held=signal;
        if(signal)mission.states[mission.first+q->button]=0;
        // Consume a denied press, including its repeated animation frames.
        // Obtaining the key later must not operate the button remotely.
        if(q->activated && q->lock && !carryingItem(q->lock)){
            q->activated=0;
            missionItemNotice(q->lock,0);
        }
        if(q->activated)q->pressed=1;
        if(q->length){
            // Windows min() evaluates its smaller argument twice.
            q->time++;
            float t=q->time/(float)q->length;
            t=t*t*(3-2*t);
            for(int k=0;k<3;k++)q->at[k]=q->from[k]+(q->to[k]-q->from[k])*t;
            if(q->time>=q->length)q->length=0;
        }
        if(q->running && q->period){
            // Rest, cross, rest, come back.
            int half=q->pause+q->period,t=q->phase++%(2*half);
            float f=fminf(1,fmaxf(0,(t%half-q->pause)/(float)q->period));
            f=f*f*(3-2*f);
            if(t>=half)f=1-f;
            for(int k=0;k<3;k++)q->at[k]=q->swing[k]*f;
        }
        if(q->falls && !q->hidden){
            if(q->delay>0)q->delay--;
            else{q->speed+=7;q->at[2]-=q->speed;if(q->at[2]<-2200)q->hidden=1;}
        }
    }
    if(mission.items)missionCollect(p);
    for(int i=0;i<mission.rules;i++){
        MissionRule *r=mission.rule+i;
        if(r->fired)continue;
        int all=1;
        MissionCondition *plate=NULL;
        for(int k=0;k<r->conditions;k++){
            MissionCondition *c=r->when+k;
            if(c->type==WHEN_STAND && c->limit)plate=c;
            else if(!missionMet(c,p))all=0;
        }
        if(plate)all=missionHold(plate,all,p);
        if(!all)continue;
        r->fired=1;
        for(int k=0;k<r->count;k++){
            MissionAction *x=mission.action+r->first+k;
            x->due=(int64_t)ticks+x->delay;
        }
    }
    for(int i=0;i<mission.actions;i++){
        MissionAction *x=mission.action+i;
        if(x->due>=0 && ticks>=x->due){x->due=-1;missionDo(x);}
    }
    if(mission.shake)mission.shake--;
    if(p->mode!=PLAYER_PLAYS || p->dead)return;
    if(missionBelowFloor(p->at)){missionReturn(p);return;}
    for(int i=0;i<mission.pieces;i++){
        MissionPiece *q=mission.piece+i;
        if(q->crushes && !q->hidden && p->at.x>missionAt(q,0,0) && p->at.x<missionAt(q,0,1) &&
           p->at.y>missionAt(q,1,0) && p->at.y<missionAt(q,1,1) &&
           missionAt(q,2,0)<p->at.z+180 && missionAt(q,2,0)>p->at.z-60){
            spawnImpactEffectAtCoords(0,p->at.x,p->at.y,p->at.z+100,1);
            missionReturn(p);return;
        }
    }
}
// Whether spawn `id` may stand there with a body of that radius.
static int missionKeeps(int id,float x,float y,float r){
    for(int i=0;i<mission.groups;i++){
        const MissionGroup *g=mission.group+i;
        if(!g->bounded)continue;
        for(int k=0;k<g->count;k++)if(g->ids[k]==id)
            return x>=g->box[0]+r && x<=g->box[1]-r && y>=g->box[2]+r && y<=g->box[3]-r;
    }
    return 1;
}
#endif
