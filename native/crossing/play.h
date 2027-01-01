#ifndef NATIVE_RIVER_PLAY_H
#define NATIVE_RIVER_PLAY_H

#include "../tick_delta.h"
#include "cast.h"
#include "bridge.h"
#include "run.h"

static struct {
    RiverRun run;
    u32 footSeed;
    int ready,paused,row,jump;
    BonusInput input;
} river;
static int riverMenu(void){return river.paused || river.run.phase>=RIVER_LOST;}
#include "display.h"

static void riverRelease(void){
    bonusClear(&river.input);
    river.jump=padTaps=river.row=0;
    river.input.resetClock=1;
}
static void riverPause(int pause){
    river.paused=pause;
    bonusPause(&river.input,&river.row,pause,riverRelease);
}
static void riverNew(int retry){
    riverStart(&river.run,retry);
    river.footSeed=1;
    D_800BBCE0=0;
    memset(stepRings,0,sizeof stepRings);
    memset(stepDrops,0,sizeof stepDrops);
    riverPause(0);
    if(device)waveOutReset(device);
    for(int i=FX_BUS;i<VOICE_COUNT;i++)stopVoice(i);
    if(!retry){
        /* GARDEN switches to track 99 at the campaign crossing. */
        setPriorityMusicTrack(99);
        Voice *music=voices+MUSIC_BUS;
        if(music->clip.data){
            if(music->clip.loop<0)music->clip.loop=0;
            music->left=music->right=.16f;
        }
    }
}
static void riverChoose(void){
    switch(riverChoice(river.row)){
    case RIVER_RESUME:riverPause(0);break;
    case RIVER_RETRY:riverNew(1);break;
    case RIVER_RESTART:riverNew(0);break;
    case RIVER_EXIT:river.input.leave=1;break;
    }
}
static int riverPaused(void){return river.paused;}
static void riverBack(void){
    if(river.paused)riverPause(0);
    else river.input.leave=1;
}
static void riverKey(int key){
    if(riverMenu())bonusMenuKey(key,&river.row,riverOptions(),0,riverChoose,riverBack);
    else if(key==VK_ESCAPE)riverPause(1);
    else if(key==VK_SPACE)river.jump=1;
    else if((unsigned)key<256)river.input.held[key]=1;
}
static LRESULT CALLBACK riverProc(HWND hwnd,UINT msg,WPARAM key,LPARAM l){
    if(msg==WM_CLOSE){PostQuitMessage(0);return 0;}
    if(!river.ready)return DefWindowProcA(hwnd,msg,key,l);
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || msg==WM_ENTERSIZEMOVE ||
       msg==WM_ENTERMENULOOP || (msg==WM_ACTIVATEAPP && !key)){
        gamepadDeactivate();
        if(!riverMenu())riverPause(1);
    }
    if(msg==WM_KEYDOWN){
        if(!(l&(1L<<30)))riverKey((int)key);
        return 0;
    }
    if(msg==WM_KEYUP && key<256){river.input.held[key]=0;return 0;}
    if(riverMenu() && (msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN)){
        int x,y;
        if(menuPoint(hwnd,l,&x,&y) && abs(x-640)<=220)
            for(int i=0;i<riverOptions();i++)if(abs(y-tdOptionY(i))<=23){
                river.row=i;
                if(msg==WM_LBUTTONDOWN)riverKey(VK_RETURN);
                break;
            }
        return 0;
    }
    return DefWindowProcA(hwnd,msg,key,l);
}
void spawnLandingDustOrSplash(void);
static void riverSplash(SpaceVec p){
    /* level.c's deep water landing: three rings and 32 drops. */
    SVec at={lroundf(p.x*TD_UNITS),lroundf(p.y*TD_UNITS),RIVER_WATER*TD_UNITS};
    D_800B6AC8=at.z;D_800B896C=13;D_800B8964=&at;
    spawnLandingDustOrSplash();
    D_800B8964=NULL;
    spaceCue(0x8000+221,.35f,0,.78f);
}
static void riverFootstep(const RiverRun *r,int landed){
    if(!r->grounded)return;
    if(!landed){
        if(!r->running)return;
        // The baked poses sample every second animation frame, like level.c.
        D_800BBCD4=riverRunFrame(r->tick-1);
        D_800B8968=riverRunFrame(r->tick);
        if(!movementRunStep(OBI_WAN))return;
    }
    // Generated quays have no contact faces. Their former landing (91)
    // and run (99..102) cues used material 1 with a different boot bank.
    int ground=r->onDeck?FACE_GROUND(RIVER_DECK_FLAGS):1;
    u32 splashSeed=stepSeed;
    stepSeed=river.footSeed;
    int tone=movementTone(landed?MOVE_LAND:MOVE_RUN,ground,D_8007A788[OBI_WAN],0);
    river.footSeed=stepSeed;
    stepSeed=splashSeed;
    if(tone>=0)spaceCue(tone,landed?.13f:.075f,0,1);
}
static void riverTick(void){
    if(riverMenu())return;
    const u8 *k=river.input.held;
    int dx=(k['D'] || k[VK_RIGHT])-(k['A'] || k[VK_LEFT]);
    int dy=(k['W'] || k[VK_UP])-(k['S'] || k[VK_DOWN]);
    if(padPlaying){if(!dx)dx=-padMoveX(padTaps);if(!dy)dy=padMoveY(padTaps);}
    RiverRun *r=&river.run;
    int grounded=r->grounded,phase=r->phase;
    riverStep(r,dx,dy,river.jump || (padTaps&XINPUT_GAMEPAD_A));
    river.jump=padTaps=0;
    ticks=r->tick;
    D_800B7780=tickDelta(ticks);
    D_8009A9A0->time+=D_800B7780;
    animateTerrain();
    for(int i=0;i<RIVER_SPANS;i++)if(r->fired[i]){
        int age=riverAge(r,i);
        float pan=riverSpans[i].side*.68f;
        if(age==-RIVER_FLIGHT)spaceCue(shotKinds[SHOT_MISSILE].sound,.19f,pan,.86f);
        if(!age)spaceCue(0x8116,.26f,pan*.35f,1);
        if(age==16 || age==62)spaceCue(D_8009A9A0->sounds[age==16?28:29].id,.13f,pan*.25f,1);
    }
    riverFootstep(r,!grounded);
    if(phase==RIVER_PLAY && r->phase==RIVER_SPLASH)riverSplash(r->feet);
    if(r->phase==RIVER_SPLASH)stepsTick();
    if(riverMenu())riverRelease();
    spaceMix();
}
#ifndef __EMSCRIPTEN__
#include "checks.h"
#endif
static void riverAdvance(HWND hwnd){(void)hwnd;riverTick();}
static int riverPlay(HWND hwnd,HDC dc,int original,int test){
    char error[160]={0};
    loadTables();
    if(!riverCastLoad(error,riverBakeCast)){
        fprintf(stderr,"Theed river run: %s\n",error);
        if(!test)MessageBoxA(hwnd,error,"Theed river run",MB_ICONERROR);
        return 1;
    }
    const char *garden="modding/extracted/GARDEN";
    relocate(garden);
    CHECK(levelHash==0x73266a1du);
    D_800B6AD4=3; /* GARDEN water colours */
    loadLights();
    stepsLoad();
    terrainGroupStart(0);
    textures(garden);
    riverBridges();
    riverCity();
    initStatusArt();
    initAudio("GARDEN",!test);
    river.ready=1;
    riverNew(0);
    if(test){
#ifndef __EMSCRIPTEN__
        riverChecks(hwnd,dc);
#else
        fprintf(stderr,"River checks require the Windows build.\n");
        riverCastFree();river.ready=0;return 1;
#endif
    }else{
        SetWindowTextA(hwnd,"Theed river run | The Phantom Menace");
        ShowWindow(hwnd,SW_SHOW);
        bonusPlay(hwnd,dc,original,(BonusHost){
            .leaveRequested=&river.input.leave,.resetClock=&river.input.resetClock,
            .menu=riverMenu,.paused=riverPaused,.key=riverKey,
            .tick=riverAdvance,.draw=riverDraw,.title="Theed river run",.limit=250,.menuWait=10
        });
    }
    river.ready=0;
    riverCastFree();
    return 0;
}
#endif
