#ifndef NATIVE_LOST_PLAY_H
#define NATIVE_LOST_PLAY_H

#include "../tick_delta.h"
#include "cast.h"
#include "swamp.h"
#include "theed.h"
#include "mission.h"
#include "combat.h"
#include "encounters.h"

static struct {
    LostMission run;
    int ready,testing,paused,row,resetClock;
    const char *launch;
    u8 held[256],tap[256];
    s16 engine;
    double rate;
} lost;
static int lostOption(const char *arg){
    const char *test[]={"--test-stap","--test-antitank","--test-aat"};
    for(int i=0;i<LM_TANK;i++)
        if(!strcmp(arg,lostRows[i].option+1) || !strcmp(arg,test[i]))return i+1;
    return 0;
}
static int lostMenu(void){return lost.paused || lost.run.phase!=LM_PLAY;}
static int lostNext(void){return lost.run.phase==LM_WON && lost.run.mode<LM_TANK;}
static int lostOptions(void){return 2+lost.paused+lostNext();}
static const char *lostChoice(int row){
    if(!row && lost.paused)return "Resume";
    if(!row && lostNext())return lostRows[lost.run.mode].name;
    return row==lostOptions()-2?"Start over":"Main menu";
}
#ifdef __EMSCRIPTEN__
static const char *lostControlMode(void){
    if(!lost.ready)return NULL;
    if(lostMenu())return "choices";
    if(lost.run.aboard)return lost.run.mode==LM_SWAMP?"lostSTAP":"lostAAT";
    return lost.run.rocket?"lostRocket":"lostFoot";
}
#endif
#include "display.h"

static void lostRelease(void){
    memset(lost.held,0,sizeof lost.held);
    memset(lost.tap,0,sizeof lost.tap);
    lost.row=padTaps=0;
    padQuiet();
    lost.resetClock=1;
}
static void lostPause(int pause){
    lostRelease();
    lost.paused=pause;
    if(device){
        if(pause)waveOutPause(device);
        else waveOutRestart(device);
    }
}
static void lostNew(int mode){
    tdClearDebris();
    lostStart(&lost.run,mode);
    lostPause(0);
    if(device)waveOutReset(device);
    for(int i=SPEECH_BUS;i<VOICE_COUNT;i++)stopVoice(i);
    lost.engine=-1;
    setPriorityMusicTrack(mode==LM_SWAMP?105:mode==LM_RIVER?99:110);
    Voice *music=voices+MUSIC_BUS;
    if(music->clip.data){
        if(music->clip.loop<0)music->clip.loop=0;
        music->left=music->right=.15f;
    }
    if(mode!=LM_TANK)startSpeechStream(mode==LM_SWAMP?2615:1490,NULL);
}
static void lostKey(int key){
    if(!lostMenu()){
        if(key==VK_ESCAPE)lostPause(1);
        else if((unsigned)key<256)lost.held[key]=lost.tap[key]=1;
    }else if(key==VK_ESCAPE){
        if(lost.paused)lostPause(0);
        else lost.launch=" --title";
    }else if(key==VK_UP || key==VK_DOWN){
        int n=lostOptions();
        lost.row=(lost.row+n+(key==VK_UP?-1:1))%n;
    }else if(key==VK_RETURN){
        if(!lost.row && lost.paused)lostPause(0);
        else if(!lost.row && lostNext())lost.launch=lostRows[lost.run.mode].option;
        else if(lost.row==lostOptions()-2)lostNew(lost.run.mode);
        else lost.launch=" --title";
    }
}
static LRESULT CALLBACK lostProc(HWND hwnd,UINT msg,WPARAM key,LPARAM l){
    if(msg==WM_CLOSE){PostQuitMessage(0);return 0;}
    if(!lost.ready)return DefWindowProcA(hwnd,msg,key,l);
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || msg==WM_ENTERSIZEMOVE ||
       msg==WM_ENTERMENULOOP || (msg==WM_ACTIVATEAPP && !key)){
        gamepadDeactivate();
        if(!lostMenu())lostPause(1);
    }
    if(msg==WM_KEYDOWN){
        if(!(l&(1L<<30)))lostKey((int)key);
        return 0;
    }
    if(msg==WM_KEYUP && key<256){lost.held[key]=0;return 0;}
    if(msg==WM_CAPTURECHANGED)lost.held[VK_LBUTTON]=lost.held[VK_RBUTTON]=0;
    if(msg==WM_LBUTTONUP || msg==WM_RBUTTONUP){
        lost.held[msg==WM_LBUTTONUP?VK_LBUTTON:VK_RBUTTON]=0;
        if(!lost.held[VK_LBUTTON] && !lost.held[VK_RBUTTON] && GetCapture()==hwnd)ReleaseCapture();
        return 0;
    }
    if(lostMenu() && (msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN)){
        int x,y;
        if(menuPoint(hwnd,l,&x,&y) && abs(x-640)<=220)
            for(int i=0;i<lostOptions();i++)if(abs(y-tdOptionY(i))<=23){
                lost.row=i;
                if(msg==WM_LBUTTONDOWN)lostKey(VK_RETURN);
                break;
            }
        return 0;
    }
    if(!lostMenu() && (msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN)){
        if(!lost.testing)SetCapture(hwnd);
        lostKey(msg==WM_LBUTTONDOWN?VK_LBUTTON:VK_RBUTTON);
        return 0;
    }
    return DefWindowProcA(hwnd,msg,key,l);
}
static LostInput lostInput(void){
    const u8 *k=lost.held,*t=lost.tap;
    int dx=(k['D'] || k[VK_RIGHT])-(k['A'] || k[VK_LEFT]);
    int dy=(k['W'] || k[VK_UP])-(k['S'] || k[VK_DOWN]);
    if(padPlaying){if(!dx)dx=-padMoveX(padTaps);if(!dy)dy=padMoveY(padTaps);}
    if(padFrames==1)padQuiet();
    else if(padFrames)padFrames--;
    int pad=padPlaying?(padHeld&~padIgnore)|padTaps:0;
    LostInput input={
        dx,dy,t['E'] || (padTaps&XINPUT_GAMEPAD_B),
        t[VK_SPACE] || (padTaps&XINPUT_GAMEPAD_A),
        k[VK_SPACE] || (pad&XINPUT_GAMEPAD_A),
        k[VK_CONTROL] || k[VK_LBUTTON] || t[VK_CONTROL] || t[VK_LBUTTON] || (pad&(PAD_RT|XINPUT_GAMEPAD_X)),
        k['B'] || k[VK_RBUTTON] || t['B'] || t[VK_RBUTTON] || (pad&(PAD_LT|XINPUT_GAMEPAD_LEFT_THUMB))
    };
    memset(lost.tap,0,sizeof lost.tap);
    padTaps=0;
    return input;
}
static void lostSound(const LostMission *m){
    if(!lostHP(m)){
        int age=lostFall.count-m->ending;
        if(age==18)spaceCue(m->mode==LM_SWAMP?164:110,.13f,0,1);
        if(age==24 && m->mode==LM_SWAMP)spaceCue(167,.13f,0,1);
    }
    if(m->mode==LM_SWAMP)for(int i=0;i<TD_WRECKS;i++){
        const TdWreck *w=tdWreck+i;
        if(w->model==&lostVehicle && ticks-w->born==15)
            spaceCue(72,.15f,sfClamp((w->x-m->p.x)*.06f,.85f),1);
    }
    if(m->aboard && m->hull && !m->phase){
        if(lost.engine<0){
            int tone=m->mode==LM_SWAMP?59:67;
            int i=effectVoice((SoundDef){.id=tone,.volume=128,.flags=1|SND_LOOPS},&lost.engine,NULL);
            if(i>=0)lost.rate=voices[i].step;
        }
        int i=lost.engine;
        if(i>=0){
            float speed=spaceLength(m->velocity);
            voices[i].step=lost.rate*(.84f+speed);
            spaceAudio.left[i]=spaceAudio.right[i]=.044f+.12f*speed;
        }
    }else if(lost.engine>=0)stopVoice(lost.engine);
    if(!m->aboard && m->walking && !m->ending && !m->p.z && m->tick%8==4)
        spaceCue(0x8000+99+m->tick/8%4,.072f,0,1);
    spaceMix();
}
static void lostTick(void){
    if(lostMenu())return;
    LostMission *m=&lost.run;
    ticks=m->tick+1;
    tdDropPieces();
    eye=tdEffectEye(m->p);
    tickCastShocks(NULL);
    lostStep(m,lostInput());
    emitAndUpdateParticles();
    D_800B7780=tickDelta(ticks);
    D_8009A9A0->time+=D_800B7780;
    animateTerrain();
    lostSound(m);
    if(lostMenu())lostRelease();
}
#ifndef __EMSCRIPTEN__
#include "checks.h"
#endif
static int lostPlay(HWND hwnd,HDC dc,int original,int mode,int test){
    char error[160]={0};
    loadTables();
    fxSourcesLoad();
    if(!fxPictures[0])fxLoadArt();
    int swamp=mode==LM_SWAMP;
    if(!riverCastLoad(error,swamp?lostBakeSwamp:mode==LM_RIVER?lostBakePlaza:lostBakeAvenue)){
        fprintf(stderr,"Lost missions: %s\n",error);
        if(!test)MessageBoxA(hwnd,error,"Lost missions",MB_ICONERROR);
        lostCastFree();
        return 1;
    }
    const char *level=swamp?"modding/extracted/SWAMP":"modding/extracted/GARDEN";
    relocate(level);
    CHECK(levelHash==(swamp?0x2de596e1u:0x73266a1du));
    D_800B6AD4=swamp?1:3;
    loadLights();
    terrainGroupStart(0);
    textures(level);
    lostBuild(mode);
    initStatusArt();
    loadBarColours();
    initAudio(swamp?"SWAMP":"GARDEN",!test);
    lost.ready=1;lost.testing=test;
    lostNew(mode);
    int code=0;
    if(test){
#ifndef __EMSCRIPTEN__
        lostChecks(hwnd,dc);
#else
        fprintf(stderr,"Lost mission checks require the Windows build.\n");
        code=1;
#endif
    }else{
        SetWindowTextA(hwnd,lostRows[mode-1].name);
        ShowWindow(hwnd,SW_SHOW);
        DWORD before=GetTickCount();
        unsigned pending=0;
        for(;;){
            beginGameFrame();
            MSG msg;
            while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT)goto finished;
                TranslateMessage(&msg);DispatchMessageA(&msg);
            }
            DWORD now=GetTickCount();
            int key=gamepadPoll(GetForegroundWindow()==hwnd,lostMenu(),now);
            if(key)lostKey(key);
            if(lost.launch){
                int next=lostOption(lost.launch+1);
                if((!next || lostReady(next)) && !launchGame("",original,lost.launch))break;
                lost.launch=NULL;
                MessageBoxA(hwnd,next?"Could not start the next mission. Check the game files.":
                            "Could not open the main menu.","Lost missions",MB_ICONERROR);
            }
            if(lost.resetClock || lostMenu()){
                pending=lost.resetClock=0;
                if(!lost.paused)pumpAudio();
            }else pending+=min(now-before,250u)*30;
            before=now;
            while(pending>=1000){lostTick();pending-=1000;}
            if(!IsIconic(hwnd)){
                lostDraw(hwnd);
                CHECK(SwapBuffers(dc));
            }
            waitForGameFrame(10,lostMenu());
        }
    }
finished:
    lost.ready=0;
    lostCastFree();
    return code;
}
#endif
