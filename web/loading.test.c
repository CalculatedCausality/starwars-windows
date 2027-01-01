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
#include "editor/steps.h"

#include <errno.h>
#include <limits.h>
#include <wchar.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int32_t s32;
typedef int16_t SVec[4];
typedef wchar_t WCHAR;
static int restoring,answer,prompts;
static unsigned levelHash;
#define MAX_PATH 260
#define min(a,b) ((a)<(b)?(a):(b))
#define customLevelReady(id) 0
static FILE *_wfopen(const WCHAR *path,const WCHAR *mode){
    char name[MAX_PATH];
    assert(!wcscmp(mode,L"rb") && wcstombs(name,path,sizeof name)<sizeof name);
    return fopen(name,"rb");
}
#define IDYES 6
#define MessageBoxA(hwnd,message,title,flags) (++prompts,answer)
#include "restart_input.h"
_Static_assert(sizeof(SaveHeader)==1612 && offsetof(SaveHeader,initial)==52,"save layouts");

static void checkRestart(const char *folder){
    for(unsigned i=0;i<campaignCount;i++){
        char key[64],path[4096];
        snprintf(key,sizeof key,"modding/extracted/%s.LVL",campaignLevels[i]);
        snprintf(path,sizeof path,"%s/%s.LVL",folder,campaignLevels[i]);
        size_t n;
        u8 *data=gameResource(key,16<<20,&n);
        assert(data);
        for(unsigned j=0;j<edStep32(data+32);j++){
            EdStep step;
            assert(edStepRead(data,n,j,0,&step));
        }
        levelHash=fingerprint(data,n);
        free(data);
        FILE *f=fopen(path,"rb");
        assert(f);
        unsigned hash=2166136261u;
        u8 bytes[4096];
        while((n=fread(bytes,1,sizeof bytes,f)))hash=extendFingerprint(hash,bytes,n);
        assert(feof(f) && !fclose(f));
        if(i!=6 && i!=8 && i!=10){
            assert(hash==levelHash);
            continue;
        }
        for(int v=1;v<=(SAVE_VERSION&0xffff);v++){
            swprintf(savePath,MAX_PATH,L"%u-%d.sav",i,v);
            assert(readSave(0) && readSave(1) && restoring && inputs);
            assert(saved.levelHash==hash && hash!=levelHash && saved.level==i);
            prompts=0;
            assert(restartChangedSave(0)==(answer==IDYES?1:-1) && prompts==1);
            assert(rating.loads==(v>=2?3:0) && rating.deaths==(v>=2?2:0));
            if(v>=2){
                NativeStatus *p=initialCarry.player;
                assert(initialCarry.level==i && p->health==73 && p->ammo[2]==37 && p->items[0]==8);
            }else assert(!initialCarry.level);
            levelHash^=1;
            assert(!restartChangedSave(0) && prompts==1);
            levelHash^=1;
            if(answer==IDYES)assert(!inputs && !restoring && !inputCapacity);
            else{
                assert(inputs && restoring && inputCapacity==1);
                free(inputs);inputs=NULL;restoring=inputCapacity=0;
            }
        }
    }
}

int main(int argc,char **argv){
    archive=argv[1];
    if(argc==4){answer=!strcmp(argv[3],"Yes")?IDYES:7;checkRestart(argv[2]);return 0;}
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
