#ifndef NATIVE_SPACE_PLAY_H
#define NATIVE_SPACE_PLAY_H

#include "flight.h"
#include "control_ship.h"
#include "fleet.h"
#include "orbit.h"
#include "capital_art.h"
#include "systems_art.h"
#include "boarding_art.h"
#include "sound.h"
#include "../hud_text.h"

enum { SB_SETUP,SB_FLIGHT,SB_MENU,SB_RESULTS };
enum { SB_TEAM,SB_MAP,SB_MODE,SB_START,SB_BACK };
static const char *const spaceMaps[]={"Naboo orbit","Debris field"};
static const char *const spaceTeams[]={"Naboo","Trade Federation"};
static const char *const spaceCraft[]={"Naboo starfighter","Droid starfighter"};
static const char *const spaceRules[]={"Dogfight","Flagship assault"};
static struct {
    SpaceMatch match;
    int page,row,seat,map,team,ready,leave,resetClock,testing;
    int centreMouse,clicks,assault,focus,aftermath,shownHealth,story;
    unsigned preview;
    unsigned char held[256];
    char error[96];
} sortie;

static void spaceClearKeys(void){
    memset(sortie.held,0,sizeof sortie.held);
    sortie.clicks=sortie.focus=0;
    sortie.centreMouse=1;
    padTaps=0;padIgnore=padHeld;padQuiet();
}
static void spacePage(int page,int row){
    spaceClearKeys();
    sortie.aftermath=0;
    sortie.page=page;
    sortie.row=row;
    if(page!=SB_FLIGHT && !sortie.testing && !tourLast)SetCursor(LoadCursor(NULL,IDC_ARROW));
}
static void spaceStandby(void){
    if(device)waveOutReset(device);
    for(int i=FX_BUS;i<VOICE_COUNT;i++)stopVoice(i);
    setPriorityMusicTrack(145);
    if(device)waveOutRestart(device);
}
static void spaceSetup(int row){
    sortie.seat=sortie.team;
    spaceNewMatch(&sortie.match,sortie.map,sortie.assault);
    spacePage(SB_SETUP,row);
    spaceStandby();
}
static void spaceLaunch(void){
    if(device)waveOutReset(device);
    spaceSoundReset();
    if(device)waveOutRestart(device);
    spacePage(SB_FLIGHT,0);
    sortie.shownHealth=0;
    sortie.resetClock=1;
}
static void spaceNewRound(void){
    spaceNewMatch(&sortie.match,sortie.map,sortie.assault);
    sortie.seat=sortie.team;
    sortie.match.humans=1u<<sortie.seat;
    if(sortie.story)controlStart(&sortie.match);
    spaceLaunch();
}
static void spacePause(void){
    if(sortie.page!=SB_FLIGHT)return;
    spacePage(SB_MENU,0);
    if(device)waveOutPause(device);
}
static void spaceResume(void){
    spacePage(SB_FLIGHT,0);
    if(device)waveOutRestart(device);
    sortie.resetClock=1;
}

/* Start from pilot health on dismount, never from the fighter's hull. */
static int spacePilotHealth(int shown,int health,int elapsed){
    if(!shown || elapsed<0)return health;
    while(elapsed-->0 && shown!=health)shown=hudFollow(shown,health);
    return shown;
}

static void spaceTick(SpaceInput local){
    SpaceMatch *m=&sortie.match;
    if(sortie.page==SB_SETUP){
        sortie.preview=(sortie.preview+1)%900;
        pumpAudio();
        return;
    }
    if(sortie.page==SB_MENU)return;
    if(sortie.page!=SB_FLIGHT)local=(SpaceInput){0};
    int previous=m->tick,health=m->ship[sortie.seat].hp;
    int onFoot=m->ship[sortie.seat].mode==SPACE_FOOT;
    if(sortie.story)controlStep(m,local);
    else{
        SpaceInput orders[SPACE_SEATS]={0};
        orders[sortie.seat]=local;
        spaceStep(m,orders);
    }
    if(m->winner>=0 && sortie.page!=SB_RESULTS){
        spacePage(SB_RESULTS,0);
        if(spaceWreck(m)>=0)sortie.aftermath=SPACE_BREAKUP;
    }else if(sortie.aftermath)sortie.aftermath--;
    const SpaceShip *player=m->ship+sortie.seat;
    sortie.shownHealth=player->mode==SPACE_FOOT && player->hp?
        spacePilotHealth(sortie.shownHealth,player->hp,m->tick-previous):0;
    sortie.focus=player->mode==SPACE_FOOT && player->hp && (local.buttons&SPACE_MISSILE);
    if(sortie.page==SB_FLIGHT && (player->mode==SPACE_FOOT)==onFoot && player->hp<health)
        requestControllerVibration(player->hp?6:10);
    spaceSoundTick(m,sortie.seat);
}

#include "controls.h"
#include "display.h"
#include "checks.h"
#ifdef __EMSCRIPTEN__
static void spaceFrame(HDC dc,const char *name){
    (void)name;
    spaceDraw(1280,720);
    CHECK(SwapBuffers(dc));
}
#endif
#include "control_checks.h"

static void spaceRelease(void){
    spaceCapitalFree();spaceDeckFree();spaceOrbitFree();spaceFleetFree();spaceShipsFree();
}
static int spacePlay(HWND hwnd,HDC dc,int original,int test,int map,int team,int assault,int story){
    char error[160]={0};
    if(!spaceShipsInit())strcpy(error,"Could not build the capital ships.");
    else if(spaceFleetLoad(error)){
        relocate("modding/extracted/FEDSHIP");
        if(spaceDeckInit(error) && spaceCapitalInit(error) && !spaceOrbitInit())
            strcpy(error,"Could not load the planets. Check the graphics driver.");
    }
    if(*error){
        fprintf(stderr,"Space battle: %s\n",error);
        if(!test && !tourLast)MessageBoxA(hwnd,error,"Space battle",MB_ICONERROR);
        spaceRelease();
        return 1;
    }
    initStatusArt();
    FILE *art=fopen("disc/SLES_020.34","rb");CHECK(art);
    loadBarColours(art);
    fclose(art);
    initAudio("FEDSHIP",!test && !tourLast);
    sortie.team=team;sortie.map=map;sortie.assault=assault;sortie.testing=test;
    sortie.story=story;
    sortie.ready=1;
    if(story)printf("Control ship: Naboo orbit\n");
    else printf("Space battle: %d fighters, %d reinforcements per side\n",
           SPACE_SEATS,assault?SPACE_RESERVES:SPACE_LIVES);
    if(tourLast){
        spaceNewRound();
        for(unsigned i=1;i<=tourLast;i++){
            SpaceInput input=spaceBot(&sortie.match,sortie.seat);
            spaceTick(input);
            if(i>=tourFirst){
                spaceDraw(1280,720);
                tourWrite(1280,720);
                CHECK(SwapBuffers(dc));
            }
        }
        CHECK(!fclose(tourOut));
    }else{
        if(story)spaceNewRound();
        else spaceSetup(SB_START);
        if(story && test)controlChecks(hwnd,dc);
        else if(test){
#ifndef __EMSCRIPTEN__
            spaceChecks(hwnd,dc);
            transitionTest=1;
            CHECK(!launchGame("",original," --title --test-cinema"));
#else
            fprintf(stderr,"Space battle checks require the Windows build.\n");
            spaceRelease();
            sortie.ready=0;
            return 1;
#endif
        }else{
            SetWindowTextA(hwnd,"Space battle | The Phantom Menace");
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
                int key=gamepadPoll(GetForegroundWindow()==hwnd,sortie.page!=SB_FLIGHT,now);
                if(key)spaceKey(key,1);
                if(sortie.leave){
                    if(story)break;
                    if(!launchGame("",original," --title"))break;
                    sortie.leave=0;
                    strcpy(sortie.error,"Windows could not open the main menu.");
                }
                if(sortie.resetClock || sortie.page==SB_MENU){
                    pending=0;sortie.resetClock=0;
                }else pending+=min(now-before,250u)*SPACE_HZ;
                before=now;
                while(pending>=1000){
                    spaceTick(spaceControlsNow(hwnd));
                    pending-=1000;
                }
                RECT box;GetClientRect(hwnd,&box);
                if(box.right>0 && box.bottom>0 && !IsIconic(hwnd)){
                    spaceDraw(box.right,box.bottom);
                    CHECK(SwapBuffers(dc));
                }
                MsgWaitForMultipleObjects(0,NULL,FALSE,10,QS_ALLINPUT);
            }
        }
    }
finished:
    sortie.ready=0;
    spaceRelease();
    return 0;
}
#endif
