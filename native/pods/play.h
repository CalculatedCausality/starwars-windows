#ifndef NATIVE_POD_PLAY_H
#define NATIVE_POD_PLAY_H

#include "drive.h"
#include "stadium.h"
#include "landscape.h"
#include "vehicles.h"
#include "instruments.h"
#include "sound.h"

/* The race owns its window and mixer. It never boots the scripted Arena
   player, records story inputs or opens the campaign save slot. */
static struct {
    PodRace race;
    unsigned char held[256];
    int ready,leave,resetClock;
} circuit;

static int podMenuOpen(void){
    return circuit.race.phase==POD_PAUSE || circuit.race.phase==POD_RESULT;
}
static void podClearKeys(void){
    memset(circuit.held,0,sizeof circuit.held);
    padTaps=0;
    padIgnore=padHeld;
    padQuiet();
    circuit.resetClock=1;
}
static void podRestart(void){
    podClearKeys();
    podReset(&circuit.race);
    D_8009A9A0->time=0;
    animateTerrain();
    if(device)waveOutReset(device);
    podSoundReset();
    podSoundTick(&circuit.race);
    if(device)waveOutRestart(device);
}
static void podPause(void){
    if(podMenuOpen())return;
    podClearKeys();
    PodRace *r=&circuit.race;
    r->previous=r->phase;
    r->phase=POD_PAUSE;r->row=0;
    if(device)waveOutPause(device);
}
static void podChoose(void){
    PodRace *r=&circuit.race;
    if(r->phase==POD_PAUSE && r->row==0){
        podClearKeys();
        r->phase=r->previous;
        if(device)waveOutRestart(device);
    }else if(r->row==(r->phase==POD_PAUSE?1:0))podRestart();
    else circuit.leave=1;
}
static void podKey(int key){
    PodRace *r=&circuit.race;
    if(!podMenuOpen()){
        if(key==VK_ESCAPE)podPause();
        else if((unsigned)key<256)circuit.held[key]=1;
        return;
    }
    int rows=r->phase==POD_PAUSE?3:2;
    if(key==VK_ESCAPE){
        r->row=r->phase==POD_PAUSE?0:1;
        podChoose();
    }else if(key==VK_RETURN)podChoose();
    else if(key==VK_DOWN || key=='S')r->row=(r->row+1)%rows;
    else if(key==VK_UP || key=='W')r->row=(r->row+rows-1)%rows;
}
static LRESULT CALLBACK podProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_CLOSE){PostQuitMessage(0);return 0;}
    if(msg==WM_GETMINMAXINFO){
        ((MINMAXINFO*)l)->ptMinTrackSize=(POINT){640,416};
        return 0;
    }
    if(!circuit.ready)return DefWindowProcA(hwnd,msg,w,l);
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || (msg==WM_ACTIVATEAPP && !w)){
        gamepadDeactivate();
        podPause();
    }
    if(msg==WM_KEYDOWN){
        if(!(l&(1L<<30)))podKey((int)w);
        return 0;
    }
    if(msg==WM_KEYUP && w<256){circuit.held[w]=0;return 0;}
    if(podMenuOpen() && (msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN)){
        RECT box;GetClientRect(hwnd,&box);
        if(!box.right || !box.bottom)return 0;
        PodRace *r=&circuit.race;
        int result=r->phase==POD_RESULT;
        int width=hudWidth(box.right,box.bottom);
        int x=(short)LOWORD(l)*width/box.right-width/2;
        int y=(short)HIWORD(l)*240/box.bottom-(result?150:79)+18;
        if(x>=-88 && x<92 && y>=0 && y<24*(result?2:3)){
            r->row=y/24;
            if(msg==WM_LBUTTONDOWN)podChoose();
        }
        return 0;
    }
    return DefWindowProcA(hwnd,msg,w,l);
}
static PodInput podControlsNow(void){
    const unsigned char *k=circuit.held;
    int pad=padPlaying?((padHeld&~padIgnore)|padTaps):0;
    padTaps=0;
    if(padFrames==1)padQuiet();
    else if(padFrames)padFrames--;
    int steer=(k['D'] || k[VK_RIGHT])-(k['A'] || k[VK_LEFT]);
    if(!steer && padPlaying)steer=-padX;
    return (PodInput){steer,k['W'] || k[VK_UP] || (pad&(PAD_RT|XINPUT_GAMEPAD_DPAD_UP)),
                      k['S'] || k[VK_DOWN] || (pad&(PAD_LT|XINPUT_GAMEPAD_DPAD_DOWN)),
                      k[VK_SPACE] || (pad&XINPUT_GAMEPAD_A)};
}
static void podAdvance(PodInput input){
    PodRace *r=&circuit.race;
    if(r->phase==POD_PAUSE)return;
    if(r->phase!=POD_RESULT){
        int laps=r->pod[0].laps;
        podStep(r,input);
        D_8009A9A0->time=((int64_t)(r->tick+POD_COUNTDOWN)*4096/POD_HZ)&INT_MAX;
        animateTerrain();
        if(r->pod[0].impact==12)requestControllerVibration(6);
        if(laps!=r->pod[0].laps)
            printf("Podrace lap %d at tick %d place %d\n",laps+1,r->tick,podRank(r,0));
        if(r->phase==POD_RESULT){
            podClearKeys();
            r->row=1;
        }
    }
    podSoundTick(r);
}

/* Follow the centreline's arc behind the driver. Keeping the camera on the
   same side of the road as the pod prevents it cutting through cliff faces.
   Look slightly into the bend, with room under the low finish bridge. */
static void podCamera(const Pod *p){
    float speed=p->speed/205.f;
    PodRoad road=podRoad(p->distance);
    PodRoad rear=podRoad(p->distance-1120-190*speed);
    PodRoad ahead=podRoad(p->distance+1200+600*speed);
    float side=podLimit(.9f*p->side,240-rear.half,rear.half-240);
    eye=(Vec){rear.x+rear.rx*side,rear.y+rear.ry*side,
              rear.z+rear.bank*side+463+42*speed};
    float x=road.x+road.rx*p->side,y=road.y+road.ry*p->side;
    float z=road.z+road.bank*p->side;
    x+=.60f*(ahead.x+ahead.rx*p->side-x);
    y+=.60f*(ahead.y+ahead.ry*p->side-y);
    z+=.60f*(ahead.z+ahead.bank*p->side-z);
    yaw=atan2f(x-eye.x,y-eye.y)+p->yaw*.075f;
    pitch=atan2f(z+105-eye.z,hypotf(x-eye.x,y-eye.y));
}
static void podDraw(int w,int h){
    PodRace *r=&circuit.race;
    Pod *p=r->pod;
    podCamera(p);
    glViewport(0,0,w,h);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    double top=5.6+p->speed*.0035,right=top*w/h;
    if(right<top*4/3){right=top*4/3;top=right*h/w;}
    glFrustum(-right,right,-top,top,12,32000);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glRotatef(-90-pitch*57.29578f,1,0,0);
    glRotatef(yaw*57.29578f,0,0,1);
    glTranslatef(-eye.x,-eye.y,-eye.z);
    drawHorizon(2,r->tick+POD_COUNTDOWN);
    horizonFog(2);
    glFogf(GL_FOG_START,4600);glFogf(GL_FOG_END,17800);
    podLandscape(p->distance);
    if(eye.x<16000 && eye.y>=-28600 && eye.y<24900)podStadiumDraw();
    podVehicles(r);
    glDisable(GL_FOG);
    podInstruments(r,w,h,!!initialCarry.level);
    CHECK(glGetError()==GL_NO_ERROR);
}
static DWORD podLeave(int original,int test){
    transitionTest=test;
    if(initialCarry.level)
        return launchWithCarry(campaignLevels[afterArena],0,test?" --test-menu":"",
                               &initialCarry,&rating);
    return launchGame("",original,test?" --title --test-cinema":" --title");
}

#include "checks.h"

static int podPlay(HWND hwnd,HDC dc,int original,int test){
    const char *path="modding/extracted/RACE";
    char error[160];
    file=readFile(path,"LVL",&length);
    if(!editorModelsLoad(file,length,"RACE",0,NULL,error)){
        fprintf(stderr,"Podrace: %s\n",error);
        if(!test && !tourLast)MessageBoxA(hwnd,error,"Podrace",MB_ICONERROR);
        return 1;
    }
    relocate(path);
    progressionStart("RACE");
    CHECK(D_800B6AD4==arenaLevel);
    for(int i=0;i<POD_COUNT;i++){
        float lo[3],hi[3];
        CHECK(editorModelBounds(podKinds[i],lo,hi));
    }
    terrainGroupStart(0);
    textures(path);cells();
    initStatusArt();
    podReset(&circuit.race);
    podStadiumInit();
    podLandscapeInit(circuit.race.length);
    initAudio("RACE",!test && !tourLast);
    podRestart();
    circuit.ready=1;
    printf("Podrace: %d pods, %d laps, %.0f units, %u arena runs, %u canyon triangles\n",
           POD_COUNT,POD_LAPS,circuit.race.length,podStandCount,podGround.used/3);
    if(tourLast){
        for(unsigned i=1;i<=tourLast;i++){
            podAdvance(podDemoInput(&circuit.race));
            if(i>=tourFirst){
                podDraw(1280,720);tourWrite(1280,720);
                CHECK(SwapBuffers(dc));
            }
        }
        CHECK(!fclose(tourOut));
    }else if(test){
        podChecks(hwnd,dc);
        CHECK(!podLeave(original,1));
    }else{
        SetWindowTextA(hwnd,"Podrace | Mos Espa Arena");
        ShowWindow(hwnd,SW_SHOW);
        DWORD before=GetTickCount();
        unsigned pending=0;
        for(;;){
            MSG msg;
            while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT)goto finish;
                TranslateMessage(&msg);DispatchMessageA(&msg);
            }
            DWORD now=GetTickCount();
            int key=gamepadPoll(GetForegroundWindow()==hwnd,podMenuOpen(),now);
            if(key)podKey(key);
            if(circuit.leave){
                if(!podLeave(original,0))break;
                circuit.leave=0;
                MessageBoxA(hwnd,"Windows could not open the next screen. Please try again.",
                            "Podrace",MB_OK|MB_ICONWARNING);
            }
            if(circuit.resetClock || circuit.race.phase==POD_PAUSE){
                pending=0;circuit.resetClock=0;
            }else pending+=min(100u,now-before)*POD_HZ;
            before=now;
            while(pending>=1000){podAdvance(podControlsNow());pending-=1000;}
            RECT box;GetClientRect(hwnd,&box);
            if(box.right>0 && box.bottom>0 && !IsIconic(hwnd)){
                podDraw(box.right,box.bottom);
                CHECK(SwapBuffers(dc));
            }
            MsgWaitForMultipleObjects(0,NULL,FALSE,podMenuOpen()?25:10,QS_ALLINPUT);
        }
    }
finish:
    circuit.ready=0;
    podStadiumFree();
    free(podGround.v);free(podGround.batch);
    editorModelsFree();
    return 0;
}
#endif
