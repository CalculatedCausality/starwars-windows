// Host fixture adapted from check_restored_moments.c (b5edc1f). Flat floor, real
// script, actor creation, answer selection and speech ownership. No graphics.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "clones/actor_scripts.c"
#include "player.h"
#include "menu.h"
#include "gameplay.h"
CombatStats combatStats;
#include "clones/animation_tracks.h"

static Level level;
Level *D_8009A9A0 = &level;
static Level *actorLevel = &level;
#include "clones/actor_state.h"
PlayerChange pendingCharacter;
Player D_800B8248;
Process *D_800B7790,*D_800B84DC;
Touch D_800B77C4;
Shot *activeShots;
static Player player;
Player *D_8007A7A8 = &player;
PlayerFunc STATE_DEATH[1], STATE_FALL[1], STATE_STAND[1], STATE_SABRE_ATTACK[1], STATE_PANAKA_ATTACK[1];
static NativeStatus status;
NativeStatus *D_800B2F10=&status;
static NativeStatus *activePlayerStatus(void){return &status;}
int isLastHudMessageItem(int i){return 0;}
void showItemHudMessage(int i,int unused){assert(i==10 || i==13);}
#include "clones/player_status.h"
int createBodyHalo(Body *b,void *owner){abort();}
void nativeScatterRefill(void){abort();}
void handlePlayerItemPickup(int,Body *);
PlayerFunc STATE_SWIM[1],STATE_SIDLE[1];
Talk D_800B84F4;
Options D_80077B34;
Script nativeSpiderScript, nativeDrillScript;
List *D_8007A144;
Process *D_800B77F8;
Body *D_8007A1BC;
Actor *D_800B7820;
static Viewer viewer;
Viewer *D_8007A08C=&viewer;
SVec D_800B7810;
u8 D_800B7D0C[1250], *D_8009A9A4;
s16 D_800B77FC;
int D_800B7780, D_800B6AD4, D_800B6AD8, D_800B6AE8, D_800B7804, D_800B780C;
int D_8007A1B8, D_800B8208, D_800B8234, D_800B7824, D_800B7800, D_800B7818;
int D_800B81F8[4], D_800B8214[4], D_800B8224[4], D_800792FC[16][2];
int dialogueActiveForScripts, D_8007AAD0, D_8007774C, gameDifficulty;
char D_800801D4[1], D_800801E0[1], D_800801EC[1], D_800801F8[1], D_80080204[1];

static u8 image[1200000];
static u16 duration[2624];
static Actor actors[10];
typedef struct {ListNode node;Body body;} BodySlot;
static BodySlot bodies[10];
static AnimState poses[10];
static Spawn *slots[257];
static Script *scripts[256];
static BodyKind *kinds[256];
static int tick,count,bodyCount,failures;
static unsigned word(unsigned p){
    unsigned n;
    assert(p <= sizeof image-4);
    memcpy(&n,image+p,4);
    return n;
}

// Expand only the pointer-bearing records used by these scenes on a 64-bit host.
static void load(void){
    assert(fread(duration,sizeof duration,1,stdin)==1);
    assert(fread(image,1,sizeof image,stdin)>900000);
    level.dialogueIndex=(void *)(image+word(12));
    level.dialogueText=(void *)(image+word(16));
    level.scripts=(void **)scripts;
    level.spawns=slots;
    level.kinds=(void **)kinds;
    level.spawnCount=word(332);
    level.kindCount=word(24);
    level.scriptCount=word(32);
    level.soundCount=word(352);
    for(int i=0;i<level.scriptCount;i++){
        unsigned q=word(word(36)+4*i), n=word(q)&65535;
        Script *s=scripts[i]=calloc(1,sizeof *s+n*4);
        s->stepCount=n;
        s->labels=(void *)(image+word(q+4));
        s->data=(void *)(image+word(q+8));
        memcpy(s->steps,image+q+12,n*4);
    }
    for(int i=0;i<level.spawnCount;i++){
        unsigned q=word(word(336)+4*i), n=word(q+96)>>16;
        Spawn *s=slots[i]=calloc(1,sizeof *s+n*8);
        memcpy(s,image+q,76);
        memcpy(s->next,image+q+80,20+n*8);
    }
    for(int i=0;i<level.kindCount;i++){
        unsigned q=word(word(28)+4*i);
        BodyKind *k=kinds[i]=calloc(1,sizeof *k);
        memcpy(k,image+q,60);
        k->anims=calloc(k->animCount,sizeof *k->anims);
        for(int j=0;j<k->animCount;j++)
            k->anims[j].anim=(void *)(image+word(word(q+60)+36*j+32));
    }
}

// Real reserveActor/createActorFromSpawn, with a controllable full actor list.
void *prependListItem(List *list){
    if(failures){--failures; printf("full %d\n",tick); return NULL;}
    assert(count<10);
    return actors+count++;
}
static List nearby;
List *D_8007A094=&nearby;
void *firstListItem(List *l){return l->at=l->first;}
void *nextListItem(List *l){
    if(!l || !l->at)return NULL;
    ListNode *n=l->at;l->at=n->next;return n+1;
}
List *copyListCursor(List *l,List *copy){if(l)*copy=*l;return copy;}
void removeListItem(List *list,void *actor){printf("remove %d %d\n",((Actor*)actor)->number,tick);}
Body *createBody(int kind){
    static Skeleton rigs[10];
    static Model empty;
    assert(bodyCount<10);
    rigs[bodyCount].model=(uintptr_t)&empty;
    rigs[bodyCount].anim=poses+bodyCount;
    bodies[bodyCount].body.skeleton=rigs+bodyCount;
    return &bodies[bodyCount++].body;
}
int assignBodyKind(Body *b,BodyKind *k){b->kind=k;return 1;}
void destroyBody(Body *b){}
void clearBodyShocks(Body *b){}
void fillMemoryBytes(void *p,int v,int n){memset(p,v,n);}
int SquareRoot0(int n){return sqrt(n);}
int lookupFixedSine(int a){return lround(4096*sin(a*0.0015339807878856412));}
int lookupFixedCosine(int a){return lookupFixedSine(a+1024);}
int ratan2(int y,int x){return lround(atan2(y,x)/0.0015339807878856412);}
int computeShortestAngleDelta(int a,int b){return ((b-a+2048)&4095)-2048;}
void invalidateActorTargets(void){D_8007A1B8=-1;}
void setBodyTarget(Body *b,Body *t){}
int shouldActorTrackSoundChannel(int n){return 0;}
void playActorLevelSound(int n,s16 *c,s16 *p){printf("sound %d %d\n",n,tick);}
int nativeTankControls(Actor *a){return 0;}
int isBodyShocked(Body *b){return 0;}
int traceSegmentAgainstAllFaces(SVec *a,SVec *b){return 0;}
int traceSegmentAgainstActorBlockingFaces(SVec *a,SVec *b){return 0;}
int getWaterDepthAtPoint(SVec *a){return 0;}
// Unused engine callbacks referenced by other opcodes must never silently pass.
void copyLastHitNormal(SVec *p){abort();}
void __wrap_selectPlayerWeapon(int mode,int weapon){abort();}
void __wrap_playActorSaberBlockEffects(Actor *a,int impact){abort();}
int saberDamage(void *a,void *b,int n){abort();}
void drillDamage(Actor *a,Body *b,int n){abort();}
static void pickupTouch(void){handleActorTouch();}
void __wrap_equipPendingPlayerWeapon(void){abort();}
void playNonPositionalSound(int id,int flags){}
int D_8007A718[4],D_8007A728[4];
int playCustomSoundEffect(int u,int id,s16 *owner,s16 *at,int flags){return 0;}
void setFallbackMusicTrack(int n){}
void setPriorityMusicTrack(int n){}
Body *findNearestMatchingBody(Body *b,int a,int c,int d,int e,int f){abort();}
int findSphereSweepHitFace(SVec *a,SVec *b,int c,int d,int e,int f,int g){return 0;}
int getBoneRotationOffsetX(Body *b,u32 i){return 0;}
int getBoneRotationOffsetY(Body *b,u32 i){return 0;}
SVec *getLastHitFaceCorner(void){abort();}
int lookupHitDamageAndFlags(int a,int b,int *c,int *d,int *e,int *f){abort();}
int normalizeVectorAndGetLength(int x,int y,int z,SVec *v){
    int n=sqrt(x*x+y*y+z*z);
    if(n)*v=(SVec){4096*x/n,4096*y/n,4096*z/n};
    return n;
}
int playBodyOverlayAnimation(Body *b,int i,int j){abort();}
void registerActorCrate(Actor *a){abort();}
int setBoneRotationOffsetX(Body *b,u32 i,int v){return 0;}
int setBoneRotationOffsetY(Body *b,u32 i,int v){return 0;}
void squadAimed(Actor *a){abort();}
void unregisterActorCrate(Actor *a){abort();}
void releaseObjectList(List *l){}
void setBodyBoneVisibility(Body *b,int i,int v){assert(i==10 || i==8);}
void setWorldGlowEnabled(int i,int v){assert(0);}
void setSoundEmitterEnabledByIndex(int i,int v){assert(0);}
void spawnTriggeredEffect(SVec *p,int n){assert(0);}
int getBoneBoundingSphere(Body *b,int n,SVec *p){*p=(SVec){b->x,b->y,b->z};return 96;}
int drillCrossfire(Body *a,Body *b,int allowed){abort();}
int getScaledSquaredDistance(s16 *a,s16 *b){int d=0;for(int i=0;i<3;i++)d+=(a[i]-b[i])*(a[i]-b[i]);return d>>12;}
void drillAct(Actor *a){abort();}
int drillRespond(Actor *a,int i,int j){abort();}
int battleRifleBreaks(Actor *a){return 0;}
// Flat floor, no other bodies or walls. Face addresses are 32-bit (-no-pie).
void findGroundFaceAtPoint(SVec *p,FaceHit *f){
    static Face floor;
    assert((uintptr_t)&floor<=UINT32_MAX);
    f->face=(uintptr_t)&floor;
    f->distance=0;
}
int slideAlongWall(SVec *a,SVec *b,int c,int d){abort();}
int resolveBodyMovementCollisions(Body *b,SVec *p){return 0;}
void triggerMoversFromGroundFace(u32 *f){}
void steerSquad(Actor *a){}
void updateActorGroundLighting(SVec *p,FaceHit *f,u32 c){}
int findBodyAnimationByKind(Body *b,int kind){return 0;}
int findBodyBoneByKind(Body *b,int kind){return 0;}
void toggleSkeletonBreakup(Skeleton *s){printf("break %d\n",tick);}
Shot *fireShot(int kind,SVec *p,int up,int around,int side){
    printf("shot %d %d\n",kind,tick);
    return NULL;
}
AnimTrack *getBodyAnimationTrack(Body *b,int other){return &b->skeleton->anim->tracks[other];}
int playBodyAnimation(Body *b,int clip,int blend){
    if(b==player.body)return 0;
    assert(clip>=0 && clip<b->kind->animCount);
    AnimTrack *t=getBodyAnimationTrack(b,0);
    *t=(AnimTrack){.anim=b->kind->anims[clip].anim};
    t->speed=t->anim->speed;
    restartAnimationTrack(b->skeleton->anim,0);
    return 0;
}

#define replayEffect(effect) 1
#include "dialogue_tick.h"
static int skip,missing,until,camera,notices,wins;
int D_800B81F0;
static unsigned parts[256];
static int bit(int i){return (D_800B7D0C[i>>3]>>(i&7))&1;}
void overrideLevelCamera(int n){camera=n;}
void clearLevelCameraOverride(void){camera=-1;}
void setCinematicLetterbox(int n){}
void startSpeechStream(int id,int *done){
    if(missing)return;
    *done=0;
    until=tick+duration[id];
}
int __real_beginOrRefreshDialogLine(void *,int,int,int);
int __wrap_beginOrRefreshDialogLine(void *b,int cam,int text,int arg){
    if(text==642)assert(bit(974) && b==((Actor*)slots[255]->actor)->body);
    int fresh=__real_beginOrRefreshDialogLine(b,cam,text,arg);
    if(fresh)printf("line %d %d\n",TALK_TEXTS[text].speech,text);
    return fresh;
}
int applyLevelScriptEffect(Actor *a,u32 cmd,int value,int size){
    if(cmd==18)notices+=value==164;
    else if(cmd==1)wins++;
    else assert(0);
    return 0;
}
static void reset(void){
    count=bodyCount=tick=until=failures=notices=wins=activatePressTicks=0;
    level.time=0;
    camera=-1;
    D_800B6AD8=2;
    D_8009A9A4=(u8*)parts;
    memset(D_800B7D0C,0,sizeof D_800B7D0C);
    memset(D_800B81F8,0,sizeof D_800B81F8);
    memset(poses,0,sizeof poses);
    memset(bodies,0,sizeof bodies);
    for(int i=0;i<level.spawnCount;i++){slots[i]->actor=NULL;slots[i]->made=0;}
    player=(Player){.body=createBody(1),.state=STATE_STAND,.mode=PLAYER_PLAYS};
    D_8007AAD0=D_8007774C=0;
    D_800B84F4=(Talk){0};
    resetDialogState(1);
    D_80077B34.subtitles=1;
    setDialogueSkippedFlag(0);
}
static void face(Actor *a){
    player.body->x=a->at.x-lookupFixedSine(a->lean.y)/32;
    player.body->y=a->at.y+lookupFixedCosine(a->lean.y)/32;
    player.body->z=a->at.z;
    player.body->angles.y=(a->lean.y+2048)&4095;
}
static Actor *spawn(int i){
    Actor *a=createActorFromSpawn(slots[i],i,-1);
    assert(a && a->number==i);
    slots[i]->made=1;
    face(a);
    return a;
}
static void frame(Actor *a,int buttons){
    assert(++tick<30000);
    D_800B7780=136+((tick%15)*8%15>=7);
    level.time+=D_800B7780;
    if(tick>=until)currentTalk->speech=currentTalk->answerSpeech=-1;
    if(skip && currentTalk->on && !currentTalk->asks && currentTalk->with!=&viewer && tick%2)
        buttons=BUTTON_CROSS;
    dialogueTick(0,buttons,D_800B7780);
    dialogueActiveForScripts=currentTalk->on;
    updateAnimationTrackAndBlend(a->body->skeleton->anim,D_800B7780,0,0);
    prepareActorFrame(a);
    tickState(a);
    if(a->number==255 || a->number==256)applyActorMovementAndAnimation(a);
    checkRemoval(a,player.body);
    advanceActivatePressBuffer();
}
static void waitFor(Actor *a,int n){while(n-->0 && a->spawn->actor==a)frame(a,0);}
static void use(Actor *a){bufferActivatePress();frame(a,0);}
static void chooseText(Actor *a,int text){
    int left=1400;
    while(!(currentTalk->asks && currentTalk->answersNow && currentTalk->chosen<0)){
        if(!--left){
            fprintf(stderr,"actor %d state %d prompt %d waiting for %d\n",
                    a->number,a->label,currentTalk->text,text);
            abort();
        }
        frame(a,0);
    }
    assert(currentTalk->with==a->body);
    while(currentTalk->answers[currentTalk->at].text!=text){
        assert(--left);
        frame(a,BUTTON_DOWN);
        frame(a,0);
    }
    frame(a,BUTTON_CROSS);
    assert(currentTalk->chosen>=0);
    while(currentTalk->chosen>=0){assert(--left);frame(a,0);}
}
static void busy(int prompt){
    endDialog(0);
    currentTalk->with=&viewer;
    currentTalk->on=1;
    if(prompt){
        currentTalk->asks=1;
        currentTalk->end=level.time+1000000;
        claimDialogInput(1);
    }else{
        currentTalk->speech=1;
        currentTalk->end=level.time+1000000;
        until=tick+1000;
    }
}
static void block(Actor *a){
    for(int prompt=0;prompt<2;prompt++){
        busy(prompt);
        use(a);waitFor(a,6);
        assert(currentTalk->with==&viewer);
        endDialog(0);
    }
}
enum {SECOND=454,REQUEST=973, GIVEN, HELD, RETURNED, PAID};
// Real step integration and spawn radii; interpolate elevation on the host floor.
static Actor *walk(int id,int offset){
    Spawn *s=slots[id];Body *b=player.body;
    player.frames=30;player.time=136;player.gain=128;player.most=768;
    for(int n=0;n<600;n++){
        int x=s->x+offset-b->x,y=s->y-b->y,z=s->z-b->z,d=hypot(x,y);
        if(d<26 && abs(z)<26){b->angles.y=1024;return s->actor;}
        player.around=ratan2(-x,y);
        player.at=(SVec){b->x,b->y,b->z};
        player.step.z=z*25/(d>25?d:25);
        computePlayerMovementStep();
        b->x=player.to.x;b->y=player.to.y;b->z=player.to.z;
        spawnNearbyActors();
        for(int i=255;i<=256;i++)if(slots[i]->actor)frame(slots[i]->actor,0);
    }
    abort();
}
void notifyBodiesOfExplosion(Body *,int);
int processBodyContacts(void);
static int impact;
static void recordImpact(void){impact=D_800B77C4.what;}
static void crossfire(Actor *a){
    // A collidable control at the same coordinates must register each attack.
    frame(a,0);
    BodySlot target={.body=*a->body},source={0};
    Process listener={.touched=recordImpact};
    Body *b=a->body,*s=&source.body;
    assert(b->x==a->at.x && b->y==a->at.y && b->z==a->at.z);
    Process *old=b->process;
    target.body.what=2;target.body.process=b->process=&listener;
    nearby=(List){.first=&source.node,.count=2};
    for(int control=1;control>=0;control--){
        source.node.next=control?&target.node:&bodies[b->skeleton->anim-poses].node;
        *s=(Body){.x=b->x+32,.y=b->y,.z=b->z,.what=BODY_PLAYER,.part=1,
                  .partWhat=37,.radius=64,.scaleZ=4096,.weapon=1};
        impact=0;notifyBodiesOfExplosion(s,128);assert(impact==control*BODY_EXPLOSION);
        impact=0;processBodyContacts();assert(impact==control*37);
        s->kind=BODY_BALL;s->part=0;s->what=BODY_SHOT;s->lastX=b->x-64;s->lastY=b->y;
        impact=0;processBodyContacts();assert(impact==control*BODY_SHOT);
    }
    b->process=old;nearby=(List){0};
    assert((a->body->flags&BODY_THERE) && a->spawn->actor==a && a->health>0);
}
static void frog(int fault){
    // Isolate the four new records in the normal proximity scan.
    for(int i=0;i<253;i++)slots[i]->made=2;
    player.body->x=slots[256]->x+128;
    player.body->y=slots[256]->y;
    player.body->z=slots[256]->z;
    failures=2;
    spawnNearbyActors();
    assert(!slots[256]->made);
    spawnNearbyActors();
    Actor *p=slots[256]->actor;
    assert(p && p->number==256 && count==1);
    crossfire(p);
    face(p);
    use(p);assert(!currentTalk->on);
    setDone(64,1);
    block(p);
    use(p);
    for(int n=0;n<400;n++)frame(p,BUTTON_CROSS);
    frame(p,0);
    assert(currentTalk->asks && !bit(REQUEST));
    chooseText(p,213);chooseText(p,215);chooseText(p,220);chooseText(p,221);
    chooseText(p,214);chooseText(p,217);chooseText(p,218);chooseText(p,219);
    assert(bit(REQUEST) && !bit(GIVEN));
    Actor *j=walk(255,150);
    assert(j && count==2 && !slots[256]->actor);
    crossfire(j);
    block(j);
    use(j);chooseText(j,621);chooseText(j,626);chooseText(j,624);
    chooseText(j,623);chooseText(j,627);
    if(fault)failures=2;
    chooseText(j,629);
    if(fault){
        waitFor(j,100);
        assert(!slots[253]->actor && !bit(GIVEN) && currentTalk->text!=642);
        use(j);
    }
    Actor *f=slots[253]->actor;
    assert(f && f->kind==kinds[46]);
    waitFor(f,2);
    assert(!slots[253]->actor);
    assert(bit(GIVEN) && bit(HELD) && notices==1);
    waitFor(j,400);use(j);assert(!currentTalk->on);
    p=walk(256,150);
    assert(p && !slots[255]->actor && bit(HELD));
    use(p);chooseText(p,631);
    waitFor(p,100);use(p);chooseText(p,630);
    assert(bit(RETURNED) && !bit(HELD));
    if(fault){busy(1);failures=2;}
    waitFor(p,800);
    if(fault){
        assert(currentTalk->with==&viewer && !slots[254]->actor);
        endDialog(0);use(p);
    }
    Actor *hp=slots[254]->actor;
    assert(hp && hp->what==13 && hp->kind==kinds[73]);
    frame(hp,0);waitFor(p,40);use(p);
    assert(bit(PAID) && count==5 && bit(64) && !bit(457));
    assert(!D_800B81F8[3] && !currentTalk->on && !D_8007AAD0);
    assert(walk(254,0)==hp);
    Process pickup={.touched=pickupTouch};
    hp->body->process=&pickup;
    setPlayerHealth(100);
    handlePlayerItemPickup(hp->what,hp->body);
    assert(status.health==100 && !(hp->body->flags&BODY_TAKEN));
    decreasePlayerHealth(40);
    handlePlayerItemPickup(hp->what,hp->body);
    handlePlayerItemPickup(hp->what,hp->body);
    assert(status.health==85 && (hp->body->flags&BODY_TAKEN));
    frame(hp,0);use(walk(256,150));assert(!slots[254]->actor && count==5);
    reset();
    assert(!bit(REQUEST) && !bit(PAID) && !slots[254]->made);
}
static void drinks(int extra){
    Actor *k=spawn(21);
    setDone(62,1);setDone(63,1);
    if(extra)chooseText(k,145);
    chooseText(k,140);
    assert(bit(453) && bit(62) && !bit(63));
    waitFor(k,450);
    endDialog(0);
    Actor *friend=spawn(20);
    friend->label=4;
    chooseText(friend,140);chooseText(friend,141);
    assert(bit(452) && !bit(62) && friend->label==14);
    endDialog(0);
    if(!extra)return;
    face(k);
    for(int n=0;n<600 && !(k->label==7 && k->vars[1]>10);n++)frame(k,0);
    assert(k->label==7);
    waitFor(k,4);use(k);waitFor(k,400);
    setDone(62,1);
    for(int n=0;n<600 && !(k->label==7 && k->vars[1]>10);n++)frame(k,0);
    block(k);
    use(k);chooseText(k,140);
    assert(!bit(62) && bit(SECOND) && bit(452) && bit(453));
    waitFor(k,550);
    for(int i=0;i<2;i++){
        for(int n=0;n<1200 && !(k->label==7 && k->vars[1]>10 && !currentTalk->on && !isDialogLineActive());n++)frame(k,0);
        use(k);waitFor(k,400);
    }
}
// Replay the supplied ticket, arena payout and wager paths at phase boundaries.
static void original(int phase){
    if(phase)setDone(REQUEST,1);
    if(phase==2)setDone(HELD,1);
    if(phase==3){setDone(RETURNED,1);setDone(PAID,1);}
    Actor *seller=spawn(4);
    seller->label=2;
    chooseText(seller,11);chooseText(seller,14);
    assert(bit(461));
    endDialog(0);
    Actor *stake=spawn(28);
    stake->label=4;
    frame(stake,0);
    assert(bit(64));
    Actor *watto=spawn(23);
    chooseText(watto,164);chooseText(watto,166);chooseText(watto,169);
    chooseText(watto,172);chooseText(watto,179);
    assert(!bit(64) && bit(457));
    endDialog(0);
    assert(bit(HELD)==(phase==2));
}
static void postWager(void){
    original(0);
    Actor *p=spawn(256);
    waitFor(p,300);use(p);
    assert(currentTalk->asks && currentTalk->with==p->body);
    chooseText(p,214);chooseText(p,217);chooseText(p,216);
    assert(bit(REQUEST) && bit(457) && !bit(64));
    static Process process;
    D_800B7790=&process;
    setPlayerHealth(100);
    beginPlayerDeath(DEATH_HEALTH);
    assert(player.dead && !status.health && combatStats.deaths==1);
    waitFor(p,40);use(p);
    assert(!getTargetablePlayerBody() && !currentTalk->asks && !bit(PAID));
    reset();
    assert(!bit(REQUEST) && !bit(457) && !slots[256]->made);
}
int main(int argc,char **argv){
    assert(argc==3);
    load();reset();
    skip=!strcmp(argv[2],"skip");missing=!strcmp(argv[2],"missing");
    D_80077B34.speechOn=strcmp(argv[2],"muted")!=0;
    int mode=atoi(argv[1]);
    if(mode<4)original(mode);
    else if(mode<6)drinks(mode==5);
    else if(mode==8)postWager();
    else frog(mode==7);
    return 0;
}
