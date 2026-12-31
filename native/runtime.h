#include "ids.h"
#include "player.h"
#include "shot.h"
#include "talk.h"
#include "menu.h"
#include "clones/motion_math.h"
#define actorLevel D_8009A9A0
#include "clones/actor_state.h"
#undef actorLevel
int updateActors(void);

// Ordinary host objects for the globals referenced by the recovered C.
static List actors={.size=sizeof(Actor)}, bodies={.size=sizeof(Body)};
List *D_8007A144=&actors,*D_8007A094=&bodies;
static Process enemies,bolts,controls;
Process *D_800B7790=&enemies,*D_800B77F8=&enemies,*D_800B6AF0=&bolts,*D_800B84DC=&controls;
Touch D_800B77C4;
Player D_800B8248,*D_8007A7A8=&D_800B8248;
PlayerFunc D_8007A7AC[14],STATE_STAND[6],STATE_SWIM[10],STATE_SLIDE[9],STATE_SABRE_ATTACK[8],
    STATE_PANAKA_ATTACK[8],STATE_PUSH_BLOCK[11],STATE_JUMP[11],STATE_JEDI_JUMP[11],
    STATE_FALL[11],STATE_HANG[11],STATE_SIDLE[7],STATE_FIXED_JUMP[12],STATE_DEATH[14],STATE_TRIPOD_GUN[12];
PlayerAnims D_8007A1C8;
SVec D_8007A238,D_8007A240,D_8007A248,D_8007A250;
s32 D_8007788C,D_80077890,D_80077894,D_80077898,D_8007789C[28],D_8007790C;
s32 D_8007A6F8[4],D_8007AC48,D_80086374,D_800B6AC8,D_800B6AD0=FAR_AWAY,D_800B6AE4;
s16 D_8008897C,D_80088A10,D_80088A0C=32;
s32 D_800B8894;
char *D_8007A708[]={"obiwan.baf","quigon.baf","panaka.baf","queen.baf"};
static int stickX,stickY;
int readStickAxis(int axis){return axis==1?stickX:stickY;}
void *requireLevelModelByName(int unused,const char *name){
    for(int i=0;i<D_8009A9A0->kindCount;i++){
        BodyKind *k=D_8009A9A0->kinds[i];
        if(!strcmp(k->name,name))return k;
    }
    fprintf(stderr,"Missing player model: %s\n",name);exit(1);
}
static Viewer camera;
Viewer *D_8007A08C=&camera;
Options D_80077B34;
Talk D_800B84F4;
static NativeStatus characterStatus[4];
NativeStatus *D_800B2F10;
// Characters can switch during a level. Resolve the current inventory at use.
static NativeStatus *activePlayerStatus(void){return D_800B2F10;}
static s32 activeCharacterIndex(void){return D_800B8894;}
int isLastHudMessageItem(int item);
void showItemHudMessage(int item,int unused);
#include "clones/player_status.h"
PlayerWeapon D_8007A258[12];
static PlayerAnims stances[6];
ShotKind D_80079354[41];
typedef int (*ShotAction)(Shot *,int);
int aimAndDrawHomingLightningShot(Shot*,int),handleGrenadeShot(Shot*,int),handleSpinShot(Shot*,int),
    handleLightningBallShot(Shot*,int),handleThermalDetonatorShot(Shot*,int),handleMissileShot(Shot*,int),
    handleExplosionSphereShot(Shot*,int),handleForceWaveShot(Shot*,int);
static ShotAction shotAction(u32 eu){
    if(!eu)return NULL;
    switch(eu-0x30){
    case ID_aimAndDrawHomingLightningShot:return aimAndDrawHomingLightningShot;
    case ID_handleGrenadeShot:return handleGrenadeShot;
    case ID_handleSpinShot:return handleSpinShot;
    case ID_handleLightningBallShot:return handleLightningBallShot;
    case ID_handleThermalDetonatorShot:return handleThermalDetonatorShot;
    case ID_handleMissileShot:return handleMissileShot;
    case ID_handleExplosionSphereShot:return handleExplosionSphereShot;
    case ID_handleForceWaveShot:return handleForceWaveShot;
    // Draw-only callbacks.
    case 0x800256A4:case 0x80026498:case 0x80026B38:case 0x80026D84:
    case 0x8002788C:case 0x80027AC0:return NULL;
    default:fprintf(stderr,"Unknown shot callback %08x\n",eu);exit(1);
    }
}
Shot *D_800B6DDC;
SVec D_80079EDC[6],D_800B6B7C,D_800B6B84,D_800B6B8C,D_800B7810,nativeNormal,nativeContact;
s32 D_8007A378[28][8],D_8007AC4C[21][12],D_800792FC[16][2];
FirstWeapon D_8007A748[4];
s32 D_8007A718[4],D_8007A728[4],D_8007A738[4],D_8007A788[4],D_8007A798[4];
s32 D_8007774C,D_8007A148,D_8007A1B8,D_8007AAD0,D_80086814;
Body *D_8007A1BC;
char D_800801D4[]="obiwan.baf",D_800801E0[]="quigon.baf",D_800801EC[]="quiweap.baf",
     D_800801F8[]="panaka.baf",D_80080204[]="queen.baf";
s32 D_800B6AD4,D_800B6AD8=2,D_800B6AE8,D_800B6B74,D_800B6B94,D_800B7780,D_800B77F0;
s16 D_800B77FC;
s32 D_800B7800,D_800B7804,D_800B780C,D_800B7818,D_800B7824,D_800B81F0,D_800B81F4;
Actor *D_800B781C,*D_800B7820;
u8 D_800B7D0C[1250];
s32 D_800B81F8[4],D_800B8214[4],D_800B8224[4],D_800B8208,D_800B820C,D_800B8210,D_800B8234;
struct {s32 who,around;SVec at;} D_800B84E0;
s32 dialogueActiveForScripts;
s32 D_800B88A0[39],D_800B88B0,D_800B88C4,D_800B8938=4,D_800BBCC0;

// Read just the EU data records. File pointers are discarded; CPU code
// is never loaded. The EU strike, hit and jump tables are 44 bytes later.
static void table(FILE *exe,long offset,void *out,size_t n){
    CHECK(!fseek(exe,offset,SEEK_SET) && fread(out,1,n,exe)==n);
}
#define PLAYER(name) extern void name(void);
#include "player-functions.inc"
#undef PLAYER
static PlayerFunc playerFunction(u32 address){
    if(address<=2)return (PlayerFunc)address;
    switch(address){
#define PLAYER(name) case ID_##name:return name;
#include "player-functions.inc"
#undef PLAYER
    default:fprintf(stderr,"Unknown player callback %08x\n",address);exit(1);
    }
}
static void stateTable(FILE *exe,long at,PlayerFunc *dest,int count){
    for(int i=0;i<count;i++){
        u32 value;
        table(exe,at+44-0xf800+4*i,&value,4);
        dest[i]=playerFunction(value>2?value-0x30:value);
    }
    CHECK(dest[count-1]==USUAL_ALL);
}
static void loadTables(void){
    FILE *exe=fopen("disc/SLES_020.34","rb");
    CHECK(exe);
#define GET(at,dest) table(exe,(at)-0xf800,dest,sizeof(dest))
    GET(0x7a3a4,D_8007A378);
    GET(0x7ac78,D_8007AC4C);
    GET(0x7a7c4,D_8007A798);
    GET(0x7a1f4,stances);
    D_8007A1C8=stances[0];
    GET(0x7a724,D_8007A6F8);
    GET(0x7a7b4,D_8007A788);
#define STATE(at) stateTable(exe,0x##at,D_800##at,sizeof(D_800##at)/sizeof(PlayerFunc))
    STATE(7A7AC);STATE(7A7E4);STATE(7A7FC);STATE(7A824);STATE(7A848);
    STATE(7A868);STATE(7A888);STATE(7A8B4);STATE(7A8E0);STATE(7A90C);
    STATE(7A938);STATE(7A964);STATE(7A980);STATE(7A9B0);STATE(7A9E8);
#undef STATE
    GET(0x7ab58,campaignHud.ammoPerPickup);
    GET(0x7a744,D_8007A718);
    GET(0x7a754,D_8007A728);
    GET(0x7a764,D_8007A738);
    GET(0x7a774,D_8007A748);
    table(exe,0x7a264-0xf800,&D_8007A238,sizeof(SVec));
    table(exe,0x7a26c-0xf800,&D_8007A240,sizeof(SVec));
    table(exe,0x7a274-0xf800,&D_8007A248,sizeof(SVec));
    table(exe,0x7a27c-0xf800,&D_8007A250,sizeof(SVec));
    GET(0x7a284,D_8007A258);
    GET(0x79380,D_80079354);
    GET(0x79f08,D_80079EDC);
#undef GET
    fclose(exe);
    CHECK(D_8007A378[6][0]==71 && D_8007A798[0]==2048 && D_80079354[1].how==45);
    for(int i=0;i<12;i++){
        unsigned delta=(u32)D_8007A258[i].anims-0x8007a1f4;
        CHECK(delta<sizeof stances && delta%sizeof(PlayerAnims)==0);
        D_8007A258[i].anims=&stances[delta/sizeof(PlayerAnims)];
    }
    for(int i=0;i<41;i++){
        D_80079354[i].act=shotAction((u32)D_80079354[i].act);
        D_80079354[i].model=NULL;
    }
    D_800B88A0[38]=D_800B8938;
}

void fillMemoryBytes(void *p,int c,int n){memset(p,c,n);}
static unsigned fired;
void *allocateZeroedGameMemory(int bytes){
    fired++;
    void *p=calloc(1,bytes);
    CHECK(p);
    return p;
}
static void detachSounds(void *object,unsigned size);
static void detachSquadActor(Actor *a);
void freeGameMemory(void *p){free(p);}
// A stable address per live list member. Unlinking while iterating is safe.
void *prependListItem(List *l){
    ListNode *n=calloc(1,sizeof(*n)+l->size);
    CHECK(n);
    if((unsigned)l->count==l->capacity){
        size_t capacity=l->capacity?2u*l->capacity:32;
        CHECK(capacity<=INT_MAX && capacity<=SIZE_MAX/sizeof *l->nodes);
        ListNode **nodes=realloc(l->nodes,capacity*sizeof *nodes);
        CHECK(nodes);
        l->nodes=nodes;
        l->capacity=capacity;
    }
    l->nodes[l->count]=n;
    n->next=l->first;l->first=n;l->count++;
    if(l==&actors)invalidateActorTargets();
    return n+1;
}
#include "body_grid.h"
// Only cache side membership, in the same oldest-first order as actors.nodes.
// A script can change another actor's side between two searches.
static unsigned validTargets;
static int battleTargetPass;
static unsigned packedSides;
void invalidateActorTargets(void){validTargets=packedSides=0;}
ListNode **actorTargets(s32 what,s32 alt,s32 *count){
    enum { CAPACITY=4096 };
    static ListNode *targets[3][CAPACITY];
    static int sizes[3];
    *count=actors.count;
    if(actors.count>CAPACITY || what<1 || what>3 || alt!=(what==1?9:-1))return actors.nodes;
    int k=what-1;
    if(!(validTargets&(1u<<k))){
        int n=0;
        for(int i=0;i<actors.count;i++){
            ListNode *p=actors.nodes[i];
            int side=((Actor*)(p+1))->what;
            if(side==what || side==alt)targets[k][n++]=p;
        }
        sizes[k]=n;
        validTargets|=1u<<k;
    }
    *count=sizes[k];
    return targets[k];
}

#ifdef __SSE2__
#include <emmintrin.h>
// Same order as actorTargets. Store |p|^2 and two pairs of signed shorts
// so |a-p|^2 = |a|^2 + |p|^2 - 2 a.p works even for a 65535 difference.
enum { BATTLE_TARGET_CAPACITY=2048 };
typedef struct {
    int xy[BATTLE_TARGET_CAPACITY],z[BATTLE_TARGET_CAPACITY],norm[BATTLE_TARGET_CAPACITY];
    ListNode **nodes;
    int pending;
} BattleSide;
static BattleSide packed[2];
static int targetXY(SVec p){return (u16)p.x | ((u32)(u16)p.y<<16);}
static int targetNorm(SVec p){return (u32)p.x*p.x+(u32)p.y*p.y+(u32)p.z*p.z;}
static void packTarget(BattleSide *s,int i,SVec p){
    s->xy[i]=targetXY(p);
    s->z[i]=(u16)p.z;
    s->norm[i]=targetNorm(p);
}
#endif

// Within updateActors only the current actor moves (and searches exclude
// self). Publish after grounding, before the next script. Halted and unbound
// actors can be skipped. Side changes, insertion and removal clear packedSides.
void refreshBattleTarget(Actor *a){
    refreshMover(a->body);
#ifdef __SSE2__
    if(!battleTargetPass || !packedSides)return;
    int k=a->what==9?0:a->what-1;
    if((unsigned)k>1 || !(packedSides&(1u<<k)))return;
    BattleSide *s=packed+k;
    while(s->pending){
        int i=--s->pending;
        if((Actor*)(s->nodes[i]+1)==a){packTarget(s,i,a->at);return;}
    }
    packedSides=0;
#endif
}

int nearestBattleTarget(Actor *a,int what,ListNode **nodes,int count,Actor **winner,int *distance){
#ifdef __SSE2__
    if(!battleTargetPass || nodes==actors.nodes || what<1 || what>2 ||
       count<32 || count>BATTLE_TARGET_CAPACITY)return 0;
    int k=what-1;
    BattleSide *s=packed+k;
    if(!(packedSides&(1u<<k))){
        s->nodes=nodes;
        s->pending=count;
        for(int j=0;j<count;j++)packTarget(s,j,((Actor*)(nodes[j]+1))->at);
        packedSides|=1u<<k;
    }
    __m128i xy=_mm_set1_epi32(targetXY(a->at)),z=_mm_set1_epi32((u16)a->at.z);
    __m128i norm=_mm_set1_epi32(targetNorm(a->at));
    int best=FAR_AWAY;
    Actor *found=NULL;
    // Walk groups and lanes newest first. Only improving distances need
    // a pointer chase. Recheck against best after each preceding lane.
    for(int i=count;i>0;){
        int j=i>=4?i-4:0;
        __m128i dot=_mm_add_epi32(_mm_madd_epi16(xy,_mm_loadu_si128((const __m128i*)(s->xy+j))),
                                  _mm_madd_epi16(z,_mm_loadu_si128((const __m128i*)(s->z+j))));
        __m128i d=_mm_sub_epi32(_mm_add_epi32(norm,_mm_loadu_si128((const __m128i*)(s->norm+j))),
                                _mm_slli_epi32(dot,1));
        unsigned mask=_mm_movemask_ps(_mm_castsi128_ps(_mm_cmplt_epi32(d,_mm_set1_epi32(best))));
        mask&=(1u<<(i-j))-1;
        int distances[4];
        _mm_storeu_si128((__m128i*)distances,d);
        while(mask){
            int lane=31-__builtin_clz(mask);
            mask^=1u<<lane;
            Actor *b=(Actor*)(nodes[j+lane]+1);
            if(distances[lane]<best && b!=a && b->state==ACTOR_ACTS && !b->stateBefore && b->health>0){
                best=distances[lane];
                found=b;
            }
        }
        i=j;
    }
    *winner=found;
    *distance=best;
    return 1;
#else
    return 0;
#endif
}
void *firstListItem(List *l){l->at=l->first;return l->at?l->at+1:NULL;}
void *nextListItem(List *l){
    ListNode *n=l->at;
    l->at=n?n->next:l->first;
    return n?n+1:NULL;
}
List *copyListCursor(List *l,List *copy){*copy=*l;return copy;}
void releaseObjectList(List *copy){CHECK(copy!=&actors && copy!=&bodies);}
#include "halos.h"
void removeListItem(List *l,void *p){
    for(int i=l->count-1;i>=0;i--){
        ListNode *n=l->nodes[i];
        if(n+1!=p)continue;
        if(n==l->at)l->at=n->next;
        if(n==l->first)l->first=n->next;
        else{
            l->nodes[i+1]->next=n->next;
            memmove(l->nodes+i,l->nodes+i+1,(l->count-i-1)*sizeof *l->nodes);
        }
        if(l==&actors)invalidateActorTargets();
        if(l==&bodies)moves.count=0;
        if(l==&actors || l==&bodies)
            for(int i=0;i<haloCapacity;i++)
                if(halos[i].body==p || halos[i].owner==p)removeBodyHalo(i);
        if(l==&actors)detachSquadActor(p);
        detachSounds(n+1,l->size);
        free(n);
        if(!--l->count){
            free(l->nodes);l->nodes=NULL;l->capacity=0;
        }
        return;
    }
    CHECK(0);
}
Skeleton *createBodySkeleton(Body *b){
    Skeleton *s=calloc(1,sizeof *s);
    CHECK(s);
    s->body=b;s->anim=calloc(1,sizeof(AnimState));CHECK(s->anim);
    s->anim->skeleton=s;
    return s;
}
static void clearBreakup(Skeleton *s){
    if(s->pieces){
        s->hidden=s->pieces->hidden;
        free(s->pieces);s->pieces=NULL;
    }
}
int allocateSkeletonBonesForModel(Skeleton *s,Model *model){
    int n=model->boneCount;
    CHECK(n>0 && n<256);
    clearBreakup(s);
    free(s->bones);free(s->rotationOffsets);
    s->model=(u32)model;
    s->bones=calloc(n,sizeof(Matrix));s->rotationOffsets=calloc(n,sizeof(SVec));
    CHECK(s->bones && s->rotationOffsets);
    return 1;
}
void clearBodyShocks(Body *b);
void destroySkeleton(Skeleton *s){
    if(!s)return;
    clearBodyShocks(s->body);
    free(s->pieces);free(s->bones);free(s->rotationOffsets);free(s->anim);free(s);
}
int SquareRoot0(int n){return sqrt((unsigned)n);}
int ratan2(int y,int x){return (int)lround(atan2(y,x)*651.8986469);}
int lookupFixedSine(int angle){return lround(sin(angle/651.8986469)*4096);}
int lookupFixedCosine(int angle){return lround(cos(angle/651.8986469)*4096);}
int normalizeVectorAndGetLength(int x,int y,int z,SVec *v){
    double n=sqrt((double)x*x+(double)y*y+(double)z*z);
    if(v)*v=n?(SVec){x*4096/n,y*4096/n,z*4096/n}:(SVec){0,0,4096};
    return n;
}
void rotateVectorByTranspose(SVec *out,SVec *a,Matrix *m){
    int x=a->x,y=a->y,z=a->z;
    s16 *p=&out->x;
    for(int i=0;i<3;i++)p[i]=(m->m[0][i]*x+m->m[1][i]*y+m->m[2][i]*z)>>12;
}
void rotateByTransposeAndTranslate(SVec *out,SVec *a,Matrix *m){
    rotateVectorByTranspose(out,a,m);
    out->x+=m->t[0];out->y+=m->t[1];out->z+=m->t[2];
}
void buildDirectionMatrixRows(SVec *v,Matrix *m){
    m->m[1][0]=v->x;m->m[1][1]=v->y;m->m[1][2]=v->z;
}
int handlePlayerTouch(void),handleShotTouch(void);
void updatePlayerShotBlock(void),updatePlayerMeleeBlock(void);
static void enemyTouch(void){handleActorTouch();}
static void playerTouch(void){handlePlayerTouch();}
static void updateMovingActors(void){
    moves.player=D_8007A7A8->body;
    moves.actorTouch=enemyTouch;
    moves.playerTouch=playerTouch;
    updateActors();
    stopMovementIndex();
}
static void shotTouch(void){handleShotTouch();}
void *nativeFunction(u32 address){
    switch(address){
    case 0x80035048:return enemyTouch;
    case 0x80024918:return shotTouch;
    case 0x80043600:return playerTouch;
    case ID_updatePlayerShotBlock:return updatePlayerShotBlock;
    case ID_updatePlayerMeleeBlock:return updatePlayerMeleeBlock;
    default:return playerFunction(address);
    }
}
#include "gamepad.h"
static int cinematicBars;
void setCinematicLetterbox(int n){cinematicBars=!!n;}
SVec D_80079288,D_800B6B9C[4][9];
s32 D_8007A058[9],D_8007A07C,D_800B6CBC[2][36];
u8 D_80078A64[88],D_80078ABC[88],D_80078B14[88];
void spawnSparkBurst(int lists,SVec *at,int gravity,int narrow,int aging,int blend,int streak,u32 color,u32 tail,int drag);
SVec *startParticleSource(SVec *p,SVec *v,void *kind,int how){return NULL;}
void stopParticleSource(SVec *p){}
int startLightningBolt(Body *a,Body *b,u32 c,u32 d,u32 e,u32 f,int life);
SVec *getActiveFlyer(int i){return NULL;}
void spawnOrQueueExplosion(SVec *at,int size,int speed,int delay,int kind);
void stopLightningBoltsByMask(int n){}
int spawnFlyer(int k,SVec *at,u32 a,u32 b,int c,int d,int e,int f,SVec *v,SVec *w,void *fn){return -1;}
void spawnImpactEffectAtCoords(int n,int x,int y,int z,int what);
int spawnImpactEffectAtPoint(int n,SVec *v,int what);
void spawnTriggeredEffect(SVec *v,int what);
void updateEffectTriggers(void);
#include "lights.h"
