// Host only. The runner supplies one verified LVL and the speech clock on stdin.
// Use the actual opcode dispatch, deferred removal and actor state machine.
// Audio completion is an input (one tick for skip). The host supplies a flat
// floor and an empty rig, and records SPECIAL calls even after level victory.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "clones/actor_scripts.c"
#include "player.h"
#include "menu.h"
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
NativeStatus *D_800B2F10;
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
int dialogueActiveForScripts, D_8007AAD0, D_8007774C;
CombatStats combatStats;
char D_800801D4[1], D_800801E0[1], D_800801EC[1], D_800801F8[1], D_80080204[1];

static u8 image[1200000];
static u16 duration[2624];
static Actor actors[10];
static Body bodies[10];
static AnimState poses[10];
static Spawn *slots[256];
static Script *scripts[256];
static BodyKind *kinds[256];
static int tick, count, bodyCount, camera, audioEnd, denied, failures, deathTick;
static const char *mode;
static int scenario(const char *name){return !strcmp(mode,name);}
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
void *firstListItem(List *list){return NULL;}
void *nextListItem(List *list){return NULL;}
List *copyListCursor(List *list,List *copy){return copy;}
void removeListItem(List *list,void *actor){printf("remove %d %d\n",((Actor*)actor)->number,tick);}
Body *createBody(int kind){
    static Skeleton rigs[10];
    static Model empty;
    assert(bodyCount<10);
    rigs[bodyCount].model=(uintptr_t)&empty;
    rigs[bodyCount].anim=poses+bodyCount;
    bodies[bodyCount].skeleton=rigs+bodyCount;
    return bodies+bodyCount++;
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
void equipPendingPlayerWeapon(void){abort();}
Body *findNearestMatchingBody(Body *b,int a,int c,int d,int e,int f){abort();}
int findSphereSweepHitFace(SVec *a,SVec *b,int c,int d,int e,int f,int g){return 0;}
int getBoneRotationOffsetX(Body *b,u32 i){return 0;}
int getBoneRotationOffsetY(Body *b,u32 i){return 0;}
SVec *getLastHitFaceCorner(void){abort();}
int lookupHitDamageAndFlags(int a,int b,int *c,int *d,int *e,int *f){abort();}
int normalizeVectorAndGetLength(int x,int y,int z,SVec *v){abort();}
int playBodyOverlayAnimation(Body *b,int i,int j){abort();}
void registerActorCrate(Actor *a){abort();}
int setBoneRotationOffsetX(Body *b,u32 i,int v){return 0;}
int setBoneRotationOffsetY(Body *b,u32 i,int v){return 0;}
void setPlayerSaberBladeLength(int n){abort();}
void squadAimed(Actor *a){abort();}
void unregisterActorCrate(Actor *a){abort();}
void releaseObjectList(List *l){assert(0);}
void setBodyBoneVisibility(Body *b,int i,int v){assert(0);}
void setWorldGlowEnabled(int i,int v){assert(0);}
void setSoundEmitterEnabledByIndex(int i,int v){assert(0);}
void spawnTriggeredEffect(SVec *p,int n){assert(0);}
int getBoneBoundingSphere(Body *b,int n,SVec *p){abort();}
void drillAct(Actor *a){abort();}
int drillRespond(Actor *a,int i,int j){abort();}
int battleRifleBreaks(Actor *a){return 0;}
void addDialogAnswer(int i){abort();}
void extendDialogTimeout(void){abort();}
void markDialogAnswerHandled(void *b){abort();}
int wasDialogAnswerChosen(int i){abort();}
// Flat floor, no other bodies or walls. Face addresses are 32-bit (-no-pie).
void findGroundFaceAtPoint(SVec *p,FaceHit *f){
    static Face floor;
    assert((uintptr_t)&floor<=UINT32_MAX);
    f->face=(uintptr_t)&floor;
    f->distance=0;
}
int slideAlongWall(SVec *a,SVec *b,int c,int d){abort();}
int resolveBodyMovementCollisions(Body *b,SVec *p){assert(b->actor->number!=201);return 0;}
void setPlayerSpeedLimits(int a,int b){abort();}
void triggerMoversFromGroundFace(u32 *f){}
void steerSquad(Actor *a){}
void updateActorGroundLighting(SVec *p,FaceHit *f,u32 c){}
int findBodyAnimationByKind(Body *b,int kind){return 0;}
int findBodyBoneByKind(Body *b,int kind){return 0;}
void toggleSkeletonBreakup(Skeleton *s){printf("break %d\n",tick);}
int rand(void){printf("draw %d\n",tick);return 123;}
Shot *fireShot(int kind,SVec *p,int up,int around,int side){
    printf("shot %d %d\n",kind,tick);
    return NULL;
}
AnimTrack *getBodyAnimationTrack(Body *b,int other){return &poses[b-bodies].tracks[other];}
int playBodyAnimation(Body *b,int clip,int blend){
    assert(clip>=0 && clip<b->kind->animCount);
    AnimTrack *t=getBodyAnimationTrack(b,0);
    *t=(AnimTrack){.anim=b->kind->anims[clip].anim};
    t->speed=t->anim->speed;
    restartAnimationTrack(&poses[b-bodies],0);
    return 0;
}
void overrideLevelCamera(int n){
    if(camera!=n)printf("camera %d %d\n",n,tick);
    camera=n;
}
void clearLevelCameraOverride(void){camera=-1;}
static int story;
void setCinematicLetterbox(int n){story=n;}
void startSpeechStream(int id,int *done){
    if((scenario("missing") && id==224) || (scenario("missing2") && id==225)){
        printf("missing %d\n",id);
        return;
    }
    *done=0;
    audioEnd=tick+(scenario("skip")?1:duration[id]);
    printf("play %d %d %d\n",id,tick,audioEnd-tick);
}
int __real_beginOrRefreshDialogLine(void *,int,int,int);
int __wrap_beginOrRefreshDialogLine(void *b,int cam,int text,int arg){
    int fresh=__real_beginOrRefreshDialogLine(b,cam,text,arg);
    printf("line %d %d %d\n",TALK_TEXTS[text].speech,tick,camera);
    if(fresh && !D_80077B34.speechOn)
        printf("caption %d %d %d\n",TALK_TEXTS[text].speech,tick,D_800B84F4.end-level.time);
    return fresh;
}
int applyLevelScriptEffect(Actor *a,u32 cmd,int value,int size){
    if(cmd==1){printf("win %d\n",tick);D_800B6AD8=3;}
    else if(cmd==14 && D_800B6AD8==2){printf("fail %d\n",tick);D_800B6AD8=5+value;}
    else assert(cmd==8 || cmd==19);
    return 0; // script_effects.h: SPECIAL always takes its false branch.
}
static Actor *spawn(int i){
    Actor *a=createActorFromSpawn(slots[i],i,-1);
    assert(a);
    slots[i]->made=1;
    return a;
}
static void clockStep(void){
    D_800B7780=136+((tick%15)*8%15>=7);
    level.time+=D_800B7780;
    if(tick==audioEnd && scenario("skip") && D_800B84F4.on)setDialogueSkippedFlag(1);
    if(tick>=audioEnd)D_800B84F4.speech=-1;
    if(D_800B84F4.on && !isDialogLineActive() && !D_800B84F4.asks)endDialog(0);
    dialogueActiveForScripts=D_800B84F4.on;
    for(int i=0;i<bodyCount;i++)
        updateAnimationTrackAndBlend(&poses[i],D_800B7780,0,0);
}
// Simulate a competing SAY using the game's priority override and a real
// long recording. This replaces the previous owner, including its audio.
static void otherVoice(int text){
    assert(tryPrepareDialogForSpeaker(&viewer,999));
    assert(__real_beginOrRefreshDialogLine(&viewer,-1,text,0));
    assert(D_800B84F4.with==&viewer && isDialogLineActive());
    dialogueActiveForScripts=D_800B84F4.on;
    printf("other %d %d\n",tick,audioEnd);
}
// Same external input on both levels. Never release the prompt. In the
// race case the new owner takes the channel after the frame's ASK sample.
static void interrupt(Actor *a,int cue,int first){
    if((tick==cue-2 && scenario("speech")) || (tick==first+54 && scenario("speech2")) ||
       (tick==first+1 && scenario("cut1")) || (tick==first+55 && scenario("cut2"))){
        otherVoice(17);
        return;
    }
    if(!((scenario("busy") && tick==cue-2) ||
         (scenario("race") && tick==cue) ||
          (scenario("atLine") && tick==first) ||
          ((scenario("second") || scenario("race2")) && tick==first+54)))return;
    assert(a && !denied && !isDialogLineActive());
    denied=tick;
    D_800B84F4.with=&viewer;
    D_800B84F4.on=D_800B84F4.asks=1;
    assert(!tryPrepareDialogForSpeaker(a->body,15));
    if(!scenario("race") && !scenario("race2") && !scenario("atLine"))dialogueActiveForScripts=1;
    printf("denied %d\n",tick);
}
static void run(int n){
    Actor *a=slots[n]->actor;
    if(!a)return;
    if(a->state==ACTOR_NO_BODY){
        if(!tryGiveScriptControlOfPlayer())return;
        bindActorToPlayerBody(a);
        a->state=ACTOR_ACTS;
        printf("bound %d\n",tick);
    }
    prepareActorFrame(a);
    if(a->anim==40 && n==58 && a->label==10 && animEnded(a))
        printf("deathEnd %d\n",tick);
    tickState(a);
    if(n==132 && a->state==ACTOR_DEAD)printf("boss %d %d\n",tick,D_800B81F8[3]);
    if(n==58 && a->label==8 && a->vars[1]==25 && D_800B81F8[0]==3)
        printf("fallen %d\n",tick);
    if(a->state==ACTOR_GOES && !a->stateBefore)printf("defer %d %d\n",n,tick);
    if(n==201 && scenario("stuck"))a->v=(SVec){0};
    applyActorMovementAndAnimation(a);
    if(n==201){
        assert(!a->body->what && a->moves==5 && (a->flags&ACTOR_THROUGH));
        printf("at %d %d %d %d %d\n",tick,a->at.x,a->at.y,a->at.z,camera);
    }
    checkRemoval(a,player.body);
}

static void reset(void){
    count=bodyCount=tick=audioEnd=denied=failures=story=0;
    camera=-1;
    D_800B6AD8=2;
    D_800B6AE8=0;
    level.time=0;
    memset(D_800B7D0C,0,sizeof D_800B7D0C);
    memset(D_800B81F8,0,sizeof D_800B81F8);
    memset(poses,0,sizeof poses);
    memset(bodies,0,sizeof bodies);
    for(int i=0;i<level.spawnCount;i++){slots[i]->actor=NULL;slots[i]->made=0;}
    player=(Player){.body=createBody(1),.state=STATE_STAND,.mode=PLAYER_PLAYS};
    D_8007AAD0=D_8007774C=0;
    setDialogueSkippedFlag(0);
    D_800B84F4=(Talk){0};
    resetDialogState(1);
    D_80077B34.speechOn=!scenario("muted");
}

static void flight(void){
    player.body->x=slots[49]->x;
    player.body->y=slots[49]->y;
    player.body->z=slots[49]->z;
    spawn(49);
    if(scenario("full"))failures=2;
    for(tick=0;tick<180;tick++){
        clockStep();
        if(tick==9 && scenario("cancel"))setDone(610,1);
        if(tick && level.spawnCount>201)run(201);
        run(49);
    }
}

static void death(void){
    if(tick==deathTick){
        player.dead=1;player.state=STATE_DEATH;player.death=DEATH_HEALTH;
        playBodyAnimation(player.body,1,0);
    }
    if(player.dead){
        int before=player.death;
        updatePlayerDeath();
        if(before!=player.death && D_800B6AD8==5)printf("loss %d\n",tick);
    }
}

static void finale(void){
    Spawn *start=slots[229];
    player.body->kind=kinds[start->kind];
    player.body->x=start->x;player.body->y=start->y;player.body->z=start->z;
    Actor *boss=spawn(132), *qui=spawn(58);
    // Enter the scripted fatal blow on the original boss path.
    boss->label=2;boss->vars[1]=1;
    qui->label=1;
    if(scenario("full"))failures=2;
    for(tick=0;tick<2400;tick++){
        clockStep();
        death();
        // Clip 30 takes 42 ticks; starting it on 30 makes both actors
        // finish their respective clips on 72. Neither end mark is injected.
        if(tick==(scenario("together")?30:1))boss->health=0;
        interrupt(slots[229]->actor,1689,1701);
        if(!scenario("reverse"))run(132);
        if(scenario("reverse"))run(229);
        run(58);
        if(!scenario("reverse"))run(229);
        if(scenario("reverse"))run(132);
        if(D_800B84F4.on && D_800B84F4.with==player.body && isDialogLineActive()){
            int id=TALK_TEXTS[D_800B84F4.text].speech;
            if(id==224 || id==225)assert(camera==14 && story && !hasDialogInputPriority(5));
        }
    }
    if(denied)assert(D_800B84F4.asks && D_800B84F4.with==&viewer);
    printf("result %d %d\n",D_800B6AD8,tick);
}
int main(int argc,char **argv){
    setbuf(stdout,NULL);
    assert(argc==4);
    load();
    mode=argv[2];deathTick=atoi(argv[3]);
    reset();
    assert(!strcmp(argv[1],"final") || !strcmp(argv[1],"flight"));
    void (*scene)(void)=!strcmp(argv[1],"final")?finale:flight;
    scene();
    if(deathTick>=0){
        puts("restart");
        reset();deathTick=-1;
        scene();
    }
}
