void spawnPlayer(int who,SVec *at,int angle);
int updatePlayerProcess(void),processBodyContacts(void);
int tryBeginPlayerShotBlock(void),tryBeginPlayerMeleeBlock(void);
static unsigned font;
static int glyphWidth[256];
#include "status.h"
#include "item_data.h"
static int scatterEnabled;
static void startScatterAmmo(void){
    // Keep the exact old loadout when replaying a pre-scatter save.
    // A campaign handoff already has a balance, which may be zero.
    if(scatterEnabled && !initialCarry.level && replayEffect(COMBO_SCATTER))
        for(int i=0;i<4;i++)characterStatus[i].ammo[WEAPON_SCATTER]=12;
}
void nativeScatterRefill(void){
    if(scatterEnabled && replayEffect(COMBO_SCATTER) &&
       D_800B2F10->ammo[WEAPON_SCATTER]<=INT_MAX-6)
        D_800B2F10->ammo[WEAPON_SCATTER]+=6;
}
static int scatterAction(int buttons){
    return scatterEnabled && (buttons&BUTTON_SCATTER) &&
           D_800B2F10->ammo[WEAPON_SCATTER]>0 ? ACTION_SCATTER : 0;
}
#include "clones/status_bars.h"
static unsigned parries,jumped,spoke,swings;
static int traceDialogue;
static Spawn *target;
static int balls,opposing;
static void noticeStart(int level);
static void stepsLoad(void);
static void fxSourcesLoad(void);
static void loadBarColours(void){
    CHECK(assetRead("HBAR",campaignHud.frameColors,sizeof campaignHud.frameColors));
}
#include "tick_delta.h"
#include "shocks.h"
Body *getTargetablePlayerBody(void);
int disableChildBones(Body *body,u32 bone),enableBodyBone(Body *body,u32 bone);
void extinguishScriptedPlayerSaber(void),igniteScriptedPlayerSaber(void);
void playPlayerSaberImpactEffects(SVec *point);
#define scriptOutcome D_800B6AD8
#include "clones/script_effects.h"
#undef scriptOutcome
#include "interaction_trace.h"
#include "spiders.h"
static void startGame(HDC dc,int encounter,int battle){
    interactionTraceInit();
    shockTrace=getenv("TPM_SHOCK_TRACE")!=NULL;
    traceDialogue=getenv("TPM_DIALOG_TRACE")!=NULL;
    loadTables();
    frameSkill(0,0);
    initStatusArt();
    loadItemArt();
    loadBarColours();
    CHECK(assetRead("HICO",campaignHud.weaponIcons,sizeof campaignHud.weaponIcons));
    if(scatterEnabled){
        D_8007A258[WEAPON_SCATTER]=D_8007A258[3];
        D_8007A258[WEAPON_SCATTER].wait=3072;
        campaignHud.weaponIcons[WEAPON_SCATTER]=campaignHud.weaponIcons[3];
    }
    CHECK(assetRead("WAVE",heights,sizeof heights));
    stepsLoad();
    fxSourcesLoad();
    CHECK(hazeLoad());
    noticeStart(campaignMap?D_800B6AD4:-1);
    campaignHud.shownHealth=100;
    D_80077B34.subtitles=1;
    Level *l=D_8009A9A0;
    CHECK((unsigned)l->who<4);
    for(int i=0;i<4;i++)characterStatus[i].health=characterStatus[i].force=100;
    SVec start=l->cameraAt;
    int angle=l->unk34.y;
    if(scenario){start=starts[scenario].at;angle=0;}
    if(scenario==GUARD)angle=1024;
    if(encounter>=0){
        CHECK(encounter<l->spawnCount);
        target=l->spawns[encounter];
        angle=(target->around+2048)&4095;
        start=(SVec){target->x+lookupFixedSine(angle)*450/4096,
            target->y-lookupFixedCosine(angle)*450/4096,target->z};
    }
    resetDialogState(1);
    D_800B7790=&controls;
    beginCarry();
    spawnPlayer(l->who,&start,angle);
    commitPlayerBodyTransform();
    yaw=-angle/651.89865f;pitch=scenario==DOOR?-.15f:battle==riverLevelId?-.32f:battle?-.29f:-.44f;follow();
#ifdef __EMSCRIPTEN__
    font=webFont(22,1,glyphWidth);
#else
    font=glGenLists(256);
    HFONT face=CreateFontA(-22,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,0,"Arial");
    HGDIOBJ old=SelectObject(dc,face);
    CHECK(wglUseFontBitmapsA(dc,0,256,font));
    if(!GetCharWidth32A(dc,0,255,glyphWidth))
        for(int i=0;i<256;i++)glyphWidth[i]=10;
    SelectObject(dc,old);DeleteObject(face);
#endif
    printf("Start %s at %d %d %d angle %d encounter %d\n",D_8007A7A8->kind->name,start.x,start.y,start.z,angle,encounter);
}
#include "sidestep.h"
#include "heading.h"
#include "route.h"
#include "squad.h"
static void missionItemNotice(int flag,int taken);
#include "mission.h"
#include "tanks.h"
// The Gungan battle has two rifle scripts: firing turns and MTT riders.
// Retain the original pack fingerprint and replay old deaths as recorded.
int battleRifleBreaks(Actor *a){
    return battlefield==1 && a->what==2 && (a->kind->model.flags&1) &&
           squadLabel(a->script,a->label,"di") &&
           (squadLabel(a->script,1,"hu") || squadLabel(a->script,0,"on")) &&
           replayPad(BREAK_RIFLE);
}
static int infantry(Actor *a){
    if(!a || a->health<=0 || !a->body || !a->body->kind)return 0;
    const char *name=a->body->kind->name;
    return !_stricmp(name,"baron.baf") || !_stricmp(name,"baroncom.baf");
}
static int blocksStep(int x,int y,int gap,int dx,int dy){
    int next=(x+dx)*(x+dx)+(y+dy)*(y+dy);
    return next<gap*gap && next<=x*x+y*y;
}
#ifdef __SSE2__
#include <emmintrin.h>
static inline int spacingXY(Actor *a){
    int xy;
    __builtin_memcpy(&xy,&a->at,sizeof xy);
    return xy;
}
// Read live positions after all callbacks. Every point in the 256 square
// fits this circle and its differences fit signed shorts. Wrapping distant
// differences can only admit extras, checked below in full precision.
static inline int skipDistant(Actor *a,int i){
    __m128i at=_mm_set1_epi32(spacingXY(a));
    while(i>=4){
        ListNode **p=actors.nodes+i;
        __m128i xy=_mm_set_epi32(spacingXY((Actor*)(p[-4]+1)),spacingXY((Actor*)(p[-3]+1)),
                                 spacingXY((Actor*)(p[-2]+1)),spacingXY((Actor*)(p[-1]+1)));
        __m128i d=_mm_sub_epi16(at,xy);
        __m128i nearMask=_mm_cmplt_epi32(_mm_madd_epi16(d,d),_mm_set1_epi32(2*256*256+1));
        unsigned mask=_mm_movemask_ps(_mm_castsi128_ps(nearMask));
        if(mask)return i-__builtin_ctz(mask);
        i-=4;
    }
    return i;
}
#endif
// Choose a clear step before the recovered wall, ground and body checks.
// Keep a lane between riflemen; let troops leave a crowded deployment rack.
static void drillShockStep(Actor *a);
void steerSquad(Actor *a){
    if(a->script==&nativeDrillScript){
        if(a->state==ACTOR_SHOCKED)drillShockStep(a);
        return;
    }
    tankMove(a);
    squadMove(a);
    if(!battlefield || !infantry(a) || (!a->v.x && !a->v.y) ||
       (a->flags&(ACTOR_FALLING|ACTOR_JUMPING|ACTOR_PUSHED|ACTOR_FLIES)))return;
    static const float turns[][2]={{1,0},{.866f,.5f},{.866f,-.5f},{.5f,.866f},
        {.5f,-.866f},{0,1},{0,-1}};
    // Remember nearby infantry only for this move. If the buffer fills,
    // resume the live list after the last recorded neighbour on every turn.
    struct Neighbour { int x,y,gap; } nearBy[16];
    unsigned count=0;
    int resume=actors.count;
    for(unsigned k=0;k<sizeof turns/sizeof *turns;k++){
        int vx=lroundf(a->v.x*turns[k][0]-a->v.y*turns[k][1]);
        int vy=lroundf(a->v.y*turns[k][0]+a->v.x*turns[k][1]);
        int dx=vx*D_800B7780>>12,dy=vy*D_800B7780>>12;
        int clear=1;
        for(unsigned i=0;i<count;i++){
            int x=nearBy[i].x,y=nearBy[i].y,gap=nearBy[i].gap;
            if(blocksStep(x,y,gap,dx,dy)){clear=0;break;}
        }
        if(!clear)continue;
        for(int i=resume;i>0;){
#ifdef __SSE2__
            i=skipDistant(a,i);
            if(!i)break;
#endif
            Actor *b=(Actor*)(actors.nodes[--i]+1);
            if(a==b || abs(a->at.z-b->at.z)>128)continue;
            int x=a->at.x-b->at.x,y=a->at.y-b->at.y;
            if(abs(x)>256 || abs(y)>256 || !infantry(b))continue;
            int gap=a->body->radius+b->body->radius+80;
            if(count<sizeof nearBy/sizeof *nearBy){
                nearBy[count++]=(struct Neighbour){x,y,gap};
                resume=i;
            }
            if(blocksStep(x,y,gap,dx,dy)){clear=0;break;}
        }
        if(clear){a->v.x=vx;a->v.y=vy;return;}
    }
    a->v.x=a->v.y=0;
}
static void checkRanks(void){
    int count=0,closest=INT_MAX;
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        if(!infantry(a) || abs(a->at.y+10240)>2200)continue;
        count++;
        for(ListNode *m=n->next;m;m=m->next){
            Actor *b=(Actor*)(m+1);
            if(!infantry(b) || abs(a->at.z-b->at.z)>128)continue;
            int dist=(int)hypotf(a->at.x-b->at.x,a->at.y-b->at.y);
            closest=min(closest,dist);
            CHECK(dist>=a->body->radius+b->body->radius);
        }
    }
    if(ticks==100){
        CHECK(count>=12);
        printf("Battlefield infantry: %d, nearest pair %d\n",count,closest);
    }
}
#include "saber.h"
static void text(int x,int y,const char *s){
#ifdef __EMSCRIPTEN__
    webText(font,x,y,s);
#else
    glRasterPos2i(x,y);glListBase(font);glCallLists(strlen(s),GL_UNSIGNED_BYTE,s);
#endif
}
#include "captions.h"
#include "hud_text.h"
#include "notices.h"
static void missionItemNotice(int flag,int taken){
    snprintf(notices.message,sizeof notices.message,"%s %s",
             taken?"Picked up":"Requires",itemName(flag));
    notices.lastItem=0;
    notices.messageLeft=90;
    if(taken)playNonPositionalSound(0x8136,0);
    if(traceItems)printf("Item %u %d %s\n",ticks+1,flag,taken?"collected":"required");
}
static void objectiveLine(int w,int y,const char *line){
    int width=0;
    for(const unsigned char *s=(const unsigned char *)line;*s;s++)width+=glyphWidth[*s];
    int x=max(12,(w-width)/2);
    glColor3f(0,0,0);text(x+2,y+2,line);
    glColor3f(1,.86f,.45f);text(x,y,line);
    glColor3f(1,1,1);
}
#include "effects.h"
#include "clones/shot_flight.h"
#include "clones/shot_firing.h"
#include "clones/shot_actions.h"
#include "footsteps.h"
#include "breakup.h"
#include "domes.h"
#include "launchers.h"
static void trackShots(void){
    for(Shot *s=activeShots;s;s=s->next){
        if(s->kind==SHOT_BALL && s->body->side==1)balls=1;
        if(s->body->side==2)opposing=1;
        if(s->kind==SHOT_MISSILE || s->kind==SHOT_MISSILE_2)emitMissileSmoke(s);
    }
}
// A frame that starts falling may end standing, with the last gap applied
// by both land() and grounded movement. Stop at the surface actually crossed
// under the new XY. Never create ground where there is a pit.
static void stopAtDeck(Player *p,int beforeZ){
    if(p->at.z>=beforeZ || p->mode!=PLAYER_PLAYS || p->dead)return;
    SVec from=p->at;
    from.z=beforeZ;
    FaceHit hit={0};
    findGroundFaceAtPoint(&from,&hit);
    if(!hit.face || (((Face*)hit.face)->flags&FACE_NO_STAND) || hit.distance>0)return;
    int floor=beforeZ+hit.distance;
    if(p->at.z>=floor)return;
    p->fallen=max(0,p->fallen-(floor-p->at.z));
    p->body->z=p->to.z=p->at.z=floor;
    findGroundFaceAtPoint(&p->at,&p->hero.under);
}
#include "dialogue_tick.h"
#include "reply_mouse.h"
// Observe a route or replay without changing the interpreter or speech clock.
static void dialogueTrace(unsigned frame){
    const Talk *t=&D_800B84F4;
    static int prompt=-1,selected=-1,chosen=-1,shown=-1,answered=-1;
    int line=t->on && t->asks?t->text:-1;
    int ready=line>=0 && t->answersNow && !t->wait;
    int taken=t->chosen>=0 && t->chosen<t->count && t->answers[t->chosen].taken;
    if(line==prompt && (line<0 || (selected==t->at && chosen==t->chosen &&
       shown==ready && taken==answered)))return;
    prompt=line;selected=t->at;chosen=t->chosen;shown=ready;answered=taken;
    if(line<0){printf("Dialogue %u ended\n",frame);return;}
    printf("Dialogue %u prompt %d:%d ready %d at %d chosen %d taken %d replies",frame,
           line,TALK_TEXTS[line].speech,ready,t->at,t->chosen,taken);
    for(int i=0;i<t->count;i++){
        int id=t->answers[i].text;
        printf(" %d:%d",id,TALK_TEXTS[id].speech);
    }
    puts("");
}
// main.c updates the camera transform before MSG_DRAW checks proximity.
// Use the authored eye even on replay ticks without a draw. The gameplay
// listener sits at the player's feet, inside FEDSHIP's floor spark trigger.
static void cameraEffectTriggers(void){
    Viewer *listener=D_8007A08C;
    D_8007A08C=&shotCamera.view;
    updateEffectTriggers();
    D_8007A08C=listener;
}

static void advanceLevel(int actions,int buttons,int block,int fight);
static void runTick(int keys,int walk,int fight){
    Player *p=D_8007A7A8;
    if(ticks)noticeTick();
    int actions=0,block=0;
    stickX=0;stickY=walk?4096:0;
    if(keys){
        stickX=4096*(down('A')-down('D'));stickY=4096*(down('W')-down('S'));
        actions|=sidestepAction(down(VK_MENU),stickX);
        if(down(VK_CONTROL))actions|=ACTION_ATTACK;
        if(down('Q'))actions|=ACTION_FORCE;
        if(down('X'))actions|=ACTION_NEXT_WEAPON;
        if(down('Z'))actions|=ACTION_LAST_WEAPON;
        if(down(VK_SPACE))actions|=ACTION_JUMP;
        if(down('E'))actions|=ACTION_USE;
        if(down(VK_SHIFT))actions|=ACTION_RUN;
        block=down('B');
    }
    int buttons=keys?(down(VK_UP)*BUTTON_UP | down(VK_DOWN)*BUTTON_DOWN |
        down(VK_RETURN)*BUTTON_CROSS | down('8')*BUTTON_SCATTER):0;
    if(route)routeInput(p,&actions,&buttons,&block);
    int asking=D_800B84F4.asks;
    if(p->dead || asking || p->mode!=PLAYER_PLAYS)resetCombatMouse();
    else if(keys || scenario==MOUSE || scenario==GUARD || routeWindow){
        block|=mouse.right || mouse.guard>0;
        if(mouse.guard>0)mouse.guard--;
        // A quick tap needs separate press and release ticks, including
        // when it arrived between frames or the saber still needs drawing.
        if(mouse.release)mouse.release=0;
        else if(mouse.clicks){
            actions|=ACTION_ATTACK;
            if(p->weapon || !IS_JEDI(p) || p->state==STATE_TRIPOD_GUN || fieldAboard() || channelAboard()){
                mouse.clicks--;
                mouse.release=!mouse.left || mouse.clicks;
            }
        }else if(mouse.left)actions|=ACTION_ATTACK;
    }
    if(fight){
        if(ticks>=12 && ticks<60)stickY=4096;
        if(ticks>=29 && ticks<95)actions|=ACTION_ATTACK;
        if(ticks==105)actions|=ACTION_JUMP;
        block=ticks>=95 && ticks<130;
    }
    if((scenario==DOOR || scenario==AUDIO) && ticks<18)actions|=ACTION_ATTACK;
    checkMoverInput(ticks);
    if(scenario==CRATE && ticks>=2 && ticks<16){stickY=4096;actions|=ACTION_USE;}
    if(keys && !restoring && !route && !fieldAboard())gamepadInput(&stickX,&stickY,&actions,&buttons,&block,p->state==STATE_HANG);
    if(battlefield==1 && !restoring)fieldInput(keys,&actions,&buttons);
    if(battlefield==swampLevelId){
        rideInput(keys,&actions);
        if(keys && !route){
            if(!stickX)stickX=4096*(down(VK_LEFT)-down(VK_RIGHT));
            if(!stickY)stickY=4096*(down(VK_UP)-down(VK_DOWN));
            if(channelAboard() && padPlaying && (padHeld&~padIgnore&PAD_RT))actions|=ACTION_ATTACK;
        }
    }
#ifdef __EMSCRIPTEN__
    if(keys)EM_ASM({self.touchTaps.clear();});
#endif
    replyButtons(keys && !restoring && !route && !p->dead,&actions,&buttons);
    recordInput(ticks,&actions,&buttons,&block,p);
    frameSkill(ticks,1);
    if(!ticks)startScatterAmmo();
    actions|=scatterAction(buttons);
    advanceLevel(actions,buttons,block,fight);
    if(!asking && D_800B84F4.asks && keys && !restoring){
        resetCombatMouse(); // restore the arrow and release browser aim before drawing
#ifndef __EMSCRIPTEN__
        GetCursorPos(&replyScreen);
#endif
    }
}
// Also used behind the failure menu, bypassing all input and recording.
static void riverLevelTick(Player *p,int use);
void spawnNearbyActors(void);
void applyActorMovementAndAnimation(Actor *a);
static void riverLevelStandby(void){
    // Spawn before the first script pass, so no droid barks over the greeting.
    spawnNearbyActors();
    for(int i=4;i<=8;i++){
        Actor *a=getActorBySpawnIndex(i);
        CHECK(a && a->state==ACTOR_ACTS);
        applyActorMovementAndAnimation(a); // place the body at its spawn before suspension
        suspendActor(a);
    }
}
static void advanceLevel(int actions,int buttons,int block,int fight){
    Player *p=D_8007A7A8;
    int use=(actions&~D_80086814&ACTION_USE)!=0;
    D_80086374=D_80086814&~actions;D_80086814=actions;
    D_800B7780=shotTick=tickDelta(ticks);
    D_8009A9A0->time+=D_800B7780;
    animateTerrain();
    D_800B7790=&controls;
    int before=p->around;
    if(D_800B84F4.on)spoke=1;
    // pad.c samples the owner before the dialogue advances. A scene can
    // hold the controls between lines and after a scripted walk finishes.
    // Historical replays only suppressed movement for questions.
    int taken=D_8007774C==INPUT_TALK && replayEffect(COMBO_TALK_INPUT);
    if(traceDialogue)
        printf("TalkInput %u owner %d priority %d dialog %d %d %d player %d mode %d camera %d taken %d\n",
               ticks+1,D_8007774C,D_8007AAD0,D_800B84F4.on,D_800B84F4.asks,D_800B84F4.text,
               D_800B84F4.with==p->body,p->mode,shotCamera.fixed,taken);
    if(dialogueTick(actions,buttons,D_800B7780) || taken)
        stickX=stickY=D_80086814=D_80086374=block=0;
    if(taken){resetCombatMouse();use=0;}
    dialogueActiveForScripts=D_800B84F4.on;
    int beforeZ=p->at.z,falling=p->state==STATE_FALL;
    int fading=p->mode==PLAYER_FADES;
    int piloting=battlefield==1 && fieldPilot(p,use,buttons);
    if(battlefield==swampLevelId)piloting=channelPilot(p,use);
    if(piloting)use=0;
    else{
        saberInput(p,block);
        if(block && p->mode==PLAYER_PLAYS && p->state==STATE_STAND && p->weapon==WEAPON_SABER)
            if(!tryBeginPlayerShotBlock())tryBeginPlayerMeleeBlock();
        updatePlayerProcess();
    }
    if(battlefield>=2 && falling)stopAtDeck(p,beforeZ);
    // Only the GOES -> FADES tick owns the replay bit. Older recordings
    // replaced the body on that tick and never dimmed the next picture.
    if(!fading && p->mode==PLAYER_FADES && !replayEffect(COMBO_FADE)){
        D_8008897C=0;
        updatePlayerProcess();
        CHECK(p->mode==PLAYER_PLAYS);
        D_8008897C=D_80088A10=0;
        D_80088A0C=32;
        fading=1;
    }
    if(fading && p->mode==PLAYER_PLAYS){
        commitPlayerBodyTransform();
        CHECK(p->at.x==pendingCharacter.at.x && p->at.y==pendingCharacter.at.y && p->at.z==pendingCharacter.at.z);
        printf("PLAYER_ACT arrived %d,%d,%d facing %d\n",p->at.x,p->at.y,p->at.z,p->around);
    }
    if(p->state==STATE_JEDI_JUMP)jumped=1;
    if(p->state==STATE_SABRE_ATTACK)swings=1;
    memcpy(camera.at,&p->at,sizeof p->at);
    camera.x=p->at.x;camera.y=p->at.y;camera.z=p->at.z;
    spiderWake(p);
    if(!ticks && battlefield==riverLevelId)riverLevelStandby();
    squadThink(p);
    tankThink();
    if(drillStarted)drillThink(p);
    battleTargetPass=battlefield==1;
    D_800B7790=&enemies;updateMovingActors();
    battleTargetPass=0;
    if(spider.trace)spiderTrace(p);
    packedSides=0;
    carrierTick();
    updateCratePhysics();
    D_800B7790=&bolts;updateShotFlight();
    if(battlefield==1){
        domeTick();
        fieldCombat();
        launcherTick(use);
    }
    trackShots();
    poses(D_800B7780);
    processBodyContacts();
    dispatchShotFrameEvents();
    tickShocks(D_800B7780);
    statusTick(D_800B7780);
    if(channelAboard())campaignHud.health.light=BRIGHT;
    tickHalos();
    missionTick(p);
    if(battlefield==riverLevelId)riverLevelTick(p,use);
    if(battlefield==swampLevelId)channelTick(p);
    // Scripts can turn the player again in updateActors(), including the
    // half turn in the ship's opening scene. Preserve the manual orbit
    // relative to the final heading when a floor camera hands control back.
    if(following && !piloting)yaw-=(p->around-before)/651.89865f;
    cameraTick();
    if(terrainFade.groups){
        const Face *ground=(const Face*)p->hero.under.face;
        worldGroupsTick(&terrainGroups,ground!=NULL,ground?ground->flags:0,playerGroupTag(p));
        terrainFadeRefresh();
    }
    cameraEffectTriggers();
    emitAndUpdateParticles();
    stepsTick();
    if(p->blocked && p->action==updatePlayerShotBlock)parries++;
    dialogueActiveForScripts=D_800B84F4.on;
    // video.c: advance once per simulation tick, even without a draw.
    if(D_8008897C){
        if(D_80088A0C==(D_8008897C>0?32:0)){
            if(++D_80088A10>=3)D_8008897C=0;
        }else D_80088A0C+=D_8008897C>0?2:-2;
    }
    if(traceDialogue)printf("Fade %u mode %d dir %d light %d hold %d pos %d %d %d\n",
        ticks+1,p->mode,D_8008897C,D_80088A0C,D_80088A10,p->at.x,p->at.y,p->at.z);
    if(traceDialogue)dialogueTrace(ticks+1);
    if(traceItems)traceItemChanges(ticks+1);
    if(encounterTrace.last)interactionTrace(ticks+1,p);
    if(++ticks==1 || ticks==31 || (fight && (ticks%60==0 || ticks==150))){
        Actor *a=target?target->actor:NULL;
        if(a)printf("target %d,%d,%d label %d anim %d v1 %d   ",a->at.x,a->at.y,a->at.z,a->label,a->anim,a->vars[1]);
        printf("tick %u actors %d pos %d,%d,%d hp %d anim %d shots %u hits %d kills %d target hp/state %d/%d talk %d errors %d\n",
            ticks,actors.count,p->at.x,p->at.y,p->at.z,D_800B2F10->health,p->body->anim,fired,
            combatStats.hits,combatStats.kills,a?a->health:-1,a?a->state:-1,D_800B84F4.on,D_800B7818);
    }
}
static void checkFight(int garden){
    Player *p=D_8007A7A8;
    printf("Fighting: blocked %u jumped %u spoke %u dead %d\n",parries,jumped,spoke,p->dead);
    CHECK(!D_800B7818 && fired && D_800B2F10->health<100 && jumped && swings && parries);
    CHECK(garden?(combatStats.kills>0 && p->dead && !D_800B2F10->health):spoke);
    CHECK(abs(p->at.z-target->z)<100);
}
// Light only plates whose other conditions are ready. The ring fills
// clockwise on contact. Redraws cannot advance the countdown.
static void drawHoldPlates(void){
    for(int i=0;i<mission.pieces;i++){
        const MissionPiece *p=mission.piece+i;
        if(!p->holdLeft || p->hidden)continue;
        Vec at={p->centre[0],p->centre[1],p->centre[2]+5};
        float r=fminf(224,fminf(p->max[0]-p->min[0],p->max[1]-p->min[1])*.46f);
        float pulse=.6f+.2f*sinf(ticks*.12f);
        int lit=(p->holdTotal-p->holdLeft)*32/p->holdTotal;
        glBegin(GL_QUADS);
        for(int j=0;j<32;j++){
            int a=j*128;
            for(int k=0;k<4;k++){
                int angle=a+(k==1 || k==2?110:0);
                float scale=(k<2?r:r*.82f)/4096;
                Vec v={at.x+lookupFixedSine(angle)*scale,at.y+lookupFixedCosine(angle)*scale,at.z};
                fxVertex(v,j<lit?0x76ff8e:0x39baff,j<lit?1:pulse);
            }
        }
        glEnd();
        if(p->holdLeft==p->holdTotal){
            Vec high=at;
            high.z+=300;
            fxBeam(at,high,42,0x3baaff,pulse,0);
            fxGlow(at,100,0x3baaff,pulse);
        }
    }
}
/* Bonus map placements use the same disc pictures as the inventory.
   Keep them in world space so a wall or a closed door occludes the item. */
static void drawMissionItems(void){
    if(!mission.items)return;
    glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT);
    glEnable(GL_TEXTURE_2D);glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,0);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    glDisable(GL_BLEND);
    captionTables();
    GLfloat view[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    for(int i=0;i<mission.items;i++){
        const MissionItem *item=mission.item+i;
        if(item->taken || carryingItem(item->flag))continue;
        unsigned id=itemArt[item->flag-ITEM_FIRST_FLAG].picture;
        if(id>=statusCount)continue;
        const u8 *g=bindStatusArt(id,captionColors[20]);
        glPushMatrix();
        glLoadIdentity();
        float p[3],z=item->at.z+96+10*sinf(ticks*.12f);
        for(int j=0;j<3;j++)
            p[j]=view[j]*item->at.x+view[j+4]*item->at.y+view[j+8]*z+view[j+12];
        glTranslatef(p[0],p[1],p[2]);
        glScalef(5,-5,1);
        statusQuad(-g[7]/2,-g[6]/2,0,g);
        glPopMatrix();
    }
    glPopAttrib();
}
static void overlay(int w,int h,const ModelView *view){
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|
                 GL_CURRENT_BIT|GL_LIST_BIT|GL_TRANSFORM_BIT|GL_LIGHTING_BIT);
    glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glShadeModel(GL_SMOOTH);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    drawEffects(view);
    stepsDraw();
    drawHoldPlates();
    drawMissionItems();
    if(battlefield==1){drawLaunchers();drawDomes();}
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,320,240,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    if(fieldAboard())fieldHud(w,h);
    else if(!cinematicBars)statusDraw();
    // Captions can fill the rows down to 209. Keep the name below the
    // original ammo display and fade it with the weapon icon.
    if(!fieldAboard() && !cinematicBars && scatterEnabled && D_800B2F10->weapon==WEAPON_SCATTER && campaignHud.weapon.light>0){
        hudBegin(320);
        unsigned light=min(campaignHud.weapon.light,BRIGHT)*255/BRIGHT;
        hudLabel("Scatter blaster",294,236,1,88,FONT_SMALL,light*0x010101);
        hudEnd();
    }
    worldOverlayProjection(w,h,0);
    glColor3f(1,1,1);
    noticeDraw(w,h);
    if(!campaignMap && !battlefield && D_8007A7A8->dead)text(w/2-75,h/2,"Mission failed");
    if(mission.on && mission.objective[0] && !fieldAboard())objectiveLine(w,34,mission.objective);
    if(mission.countdown || mission.retry){
        char line[64]="Time's up. Try the first switch again.";
        int tenths=(mission.countdown+2)/3;
        if(tenths)snprintf(line,sizeof line,"Press the flashing switch: %d.%d s",tenths/10,tenths%10);
        objectiveLine(w,mission.objective[0]?62:34,line);
    }
    if(mission.holdLeft){
        char line[48];
        int tenths=(mission.holdLeft+2)/3;
        snprintf(line,sizeof line,"Stay on the plate: %d.%d s",tenths/10,tenths%10);
        int y=34+(mission.objective[0]?28:0)+(mission.countdown || mission.retry?28:0);
        objectiveLine(w,y,line);
    }
    if(cinematicBars)worldOverlayProjection(w,h,1);
    captionsDraw(w,h);
    if(D_80088A0C!=32){
        u8 shade=255-D_80088A0C*8;
        glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);
        glEnable(GL_BLEND);worldBlendMode(3);
        glColor3ub(shade,shade,shade);
        glRecti(0,0,w,h);
        worldBlendMode(1);
    }
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();
    glPopAttrib();
}
