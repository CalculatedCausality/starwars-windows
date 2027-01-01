// Real archive reader and presentation code, synthetic window and clock.
#include <assert.h>
#include <math.h>
#include <strings.h>
#include "world_data.h"
#define _stricmp strcasecmp
#include "levels.h"
typedef int HWND,HDC;
typedef unsigned DWORD;
typedef struct { int right,bottom; } RECT;
static const char *archive;
static unsigned shown,draws,now,lastBlue;
#define GetTickCount() now
typedef unsigned UINT,WPARAM,LPARAM;
typedef struct { UINT message; WPARAM wParam; LPARAM lParam; } MSG;
enum { WM_QUIT=18, WM_KEYDOWN=256, WM_KEYUP, WM_SYSKEYDOWN=260, WM_SYSKEYUP,
       WM_MOUSEMOVE=512, WM_LBUTTONDOWN, WM_RBUTTONDOWN=516, WM_MBUTTONDOWN=519,
       WM_XBUTTONDOWN=523, VK_RETURN=13,VK_MENU=18,VK_ESCAPE=27,VK_SPACE=32,
       VK_LEFT=37,VK_UP,VK_RIGHT,VK_DOWN };
static MSG queued;
static int background,quit,buttons;
static int nextMessage(MSG *msg){
    *msg=queued;
    queued.message=0;
    return msg->message!=0;
}
#define WINAPI
#define PeekMessageA(m,...) nextMessage(m)
#define DispatchMessageA(m) movieInput((m)->message,(m)->wParam,(m)->lParam)
#define PostQuitMessage(code) (quit=(code))
#define GetForegroundWindow() background
#define GetCapture() -1
#define ReleaseCapture()
#define resetMouse()
#include "movie_input.h"
static DWORD sample(DWORD port,XINPUT_STATE *state){
    *state=(XINPUT_STATE){{.wButtons=buttons}};
    return 0;
}
#define MsgWaitForMultipleObjects(n,h,a,ms,m) (now+=(ms))
#define playMovie(...) 1
#define ShowWindow(...) shown++
#define GetClientRect(h,r) (*(r)=(RECT){1280,720},1)
#define gameResource(...) worldRead(archive,__VA_ARGS__)
#define SwapBuffers(...) draws++
#define glPushAttrib(...)
#define glMatrixMode(...)
#define glPushMatrix(...)
#define glLoadIdentity(...)
#define glDisable(...)
#define glViewport(...)
#define glClearColor(...)
#define glClear(...)
#define glRasterPos2f(x,y) assert((x)==-.703125f && (y)==1)
#define glPixelZoom(x,y) assert((x)==2.8125f && (y)==-(x))
#define glDrawPixels(w,h,f,t,p) do {assert((w)==320 && (h)==256);lastBlue=(p)[3*(195*320+285)+2];} while(0)
#define glPopMatrix(...)
#define glPopAttrib(...)
#include "loading.h"

int main(int argc,char **argv){
    archive=argv[1];
    assert(beginPicture(0,0,"BATTLE",0));
    assert(!shown);
    if(argc==2){
        assert(beginPicture(0,0,"FEDSHIP",0) && pictureStep(0,0,1));
        assert(!shown && !draws);
        return 0;
    }
    for(int i=2;i<argc;i++){
        size_t n;
        unsigned char *p=gameResource(argv[i],245760,&n);
        assert(p && n==245760 && fwrite(p,1,n,stdout)==n);
        free(p);
    }
    srand(1);
    int expected=rand();
    srand(1);
    assert(beginPicture(0,0,"GARDEN",0));
    unsigned char *picture=loading.pixels;
    assert(shown==1 && draws==1);
    unsigned char before[245760];
    memcpy(before,picture,sizeof before);
    for(int length=36;length<72;length+=12){
        static const unsigned char blue[]={106,127,191,255,191,127,106};
        now=(length*2000+71)/72;
        assert(pictureStep(0,0,0));
        for(int y=192;y<199;y++)for(int x=214;x<214+length;x++){
            unsigned char *p=before+3*(y*320+x);
            p[0]=p[1]=0;p[2]=blue[y-192];
        }
        assert(!memcmp(before,picture,sizeof before));
    }
    assert(pictureStep(0,0,1) && !loading.pixels && now>=2000 && now<2016 && rand()==expected);
    assert(lastBlue==255);
    assert(beginPicture(0,0,"GARDEN",0));
    now+=3000;
    assert(pictureStep(0,0,0) && loading.pixels);
    assert(lastBlue!=255);
    assert(pictureStep(0,0,1) && !loading.pixels && lastBlue==255);
    padGet=sample;
    // touch.js sends Space for Skip and a positioned left click for a tap.
    MSG presses[]={{WM_KEYDOWN,'W',0},{WM_RBUTTONDOWN,2,0},{256,32,0},{513,1,640|(300<<16)}};
    for(unsigned i=0;i<sizeof presses/sizeof *presses;i++){
        assert(beginPicture(0,0,"GARDEN",0));
        unsigned start=now;
        queued=presses[i];
        assert(pictureStep(0,0,1) && movieSkipped && !moviePlaying && now==start);
        if(presses[i].message==WM_KEYDOWN){
            unsigned key=presses[i].wParam;
            assert(movieHeld[key]);
            movieInput(WM_KEYUP,key,0);
            assert(!movieHeld[key]);
        }
    }
    assert(beginPicture(0,0,"GARDEN",0));
    background=1;
    assert(pictureStep(0,0,0) && !movieSkipped);
    buttons=XINPUT_GAMEPAD_X;
    background=0;
    assert(pictureStep(0,0,0) && !movieSkipped);
    buttons=0;
    assert(pictureStep(0,0,0) && !movieSkipped);
    buttons=XINPUT_GAMEPAD_X;
    unsigned start=now;
    assert(pictureStep(0,0,1) && movieSkipped && !loading.pixels && now==start);
    gamepadPoll(1,0,now);
    assert(!((padHeld&~padIgnore)|padTaps));
    assert(beginPicture(0,0,"GARDEN",0));
    queued=(MSG){WM_QUIT,7,0};
    assert(!pictureStep(0,0,1) && quit==7 && now==start);
    free(loading.pixels);
}
