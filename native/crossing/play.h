#ifndef NATIVE_RIVER_PLAY_H
#define NATIVE_RIVER_PLAY_H

#include "cast.h"
#include "bridge.h"
#include "run.h"

static struct {
    RiverRun run;
    int ready,paused,row,leave,resetClock,jump;
    u8 held[256];
} river;
static int riverMenu(void){return river.paused || river.run.phase>=RIVER_LOST;}
#include "display.h"

static void riverRelease(void){
    memset(river.held,0,sizeof river.held);
    river.jump=padTaps=river.row=0;
    river.resetClock=1;
}
static void riverPause(int pause){
    riverRelease();
    river.paused=pause;
    if(device){
        if(pause)waveOutPause(device);
        else waveOutRestart(device);
    }
}
static void riverNew(int retry){
    riverStart(&river.run,retry);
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
static void riverKey(int key){
    if(!riverMenu()){
        if(key==VK_ESCAPE)riverPause(1);
        else if(key==VK_SPACE)river.jump=1;
        else if((unsigned)key<256)river.held[key]=1;
        return;
    }
    if(key==VK_ESCAPE){
        if(river.paused)riverPause(0);
        else river.leave=1;
    }else if(key==VK_UP || key==VK_DOWN){
        int n=riverOptions();
        river.row=(river.row+n+(key==VK_UP?-1:1))%n;
    }else if(key==VK_RETURN)switch(riverChoice(river.row)){
    case RIVER_RESUME:riverPause(0);break;
    case RIVER_RETRY:riverNew(1);break;
    case RIVER_RESTART:riverNew(0);break;
    case RIVER_EXIT:river.leave=1;break;
    }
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
    if(msg==WM_KEYUP && key<256){river.held[key]=0;return 0;}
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
static void riverTick(void){
    if(riverMenu())return;
    const u8 *k=river.held;
    int dx=(k['D'] || k[VK_RIGHT])-(k['A'] || k[VK_LEFT]);
    int dy=(k['W'] || k[VK_UP])-(k['S'] || k[VK_DOWN]);
    if(padPlaying){if(!dx)dx=-padX;if(!dy)dy=padY;}
    RiverRun *r=&river.run;
    int grounded=r->grounded,phase=r->phase;
    riverStep(r,dx,dy,river.jump || (padTaps&XINPUT_GAMEPAD_A));
    river.jump=padTaps=0;
    ticks=r->tick;
    D_800B7780=136+((ticks%15)*8%15>=7);
    D_8009A9A0->time+=D_800B7780;
    animateTerrain();
    for(int i=0;i<RIVER_SPANS;i++)if(r->fired[i]){
        int age=riverAge(r,i);
        float pan=riverSpans[i].side*.68f;
        if(age==-RIVER_FLIGHT)spaceCue(D_80079354[SHOT_MISSILE].sound,.19f,pan,.86f);
        if(!age)spaceCue(0x8116,.26f,pan*.35f,1);
        if(age==16 || age==62)spaceCue(D_8009A9A0->sounds[age==16?28:29].id,.13f,pan*.25f,1);
    }
    if(r->grounded && !grounded)spaceCue(0x8000+91,.13f,0,1);
    else if(r->grounded && r->running && r->tick%8==4)
        spaceCue(0x8000+99+(r->tick/8)%4,.075f,0,1);
    if(phase==RIVER_PLAY && r->phase==RIVER_SPLASH)riverSplash(r->feet);
    if(r->phase==RIVER_SPLASH)stepsTick();
    if(riverMenu())riverRelease();
    spaceMix();
}
#ifndef __EMSCRIPTEN__
#include "checks.h"
#endif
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
    FILE *art=fopen("disc/SLES_020.34","rb");CHECK(art);
    stepsLoad(art);
    fclose(art);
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
        DWORD before=GetTickCount();
        unsigned pending=0;
        for(;;){
            MSG msg;
            while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT)goto finished;
                TranslateMessage(&msg);DispatchMessageA(&msg);
            }
            DWORD now=GetTickCount();
            int key=gamepadPoll(GetForegroundWindow()==hwnd,riverMenu(),now);
            if(key)riverKey(key);
            if(river.leave){
                if(!launchGame("",original," --title"))break;
                river.leave=0;
                MessageBoxA(hwnd,"Windows could not open the main menu.","Theed river run",MB_ICONERROR);
            }
            if(river.resetClock || riverMenu()){
                pending=river.resetClock=0;
                if(!river.paused)pumpAudio();
            }else pending+=min(now-before,250u)*30;
            before=now;
            while(pending>=1000){riverTick();pending-=1000;}
            if(!IsIconic(hwnd)){
                riverDraw(hwnd);
                CHECK(SwapBuffers(dc));
            }
            MsgWaitForMultipleObjects(0,NULL,FALSE,10,QS_ALLINPUT);
        }
    }
finished:
    river.ready=0;
    riverCastFree();
    return 0;
}
#endif
