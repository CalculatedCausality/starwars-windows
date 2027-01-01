// One foreground player. Sample at the message pump; consume at 30 Hz.
#ifdef _WIN32
#include <xinput.h>
#endif

static DWORD (WINAPI *padGet)(DWORD,XINPUT_STATE *);
static DWORD (WINAPI *padSet)(DWORD,XINPUT_VIBRATION *);
static int padPort=-1,padPlaying,padHeld,padIgnore,padTaps;
static int padX,padHangX,padY,padFrames,padPriority=-1;
static int padLookX,padLookY,padSpaceActive;
// A fresh title can inherit a held confirmation from the previous game.
static int padRefocus=1,padPrompt,padMenuEdge;

#ifdef _WIN32
static void padLoad(void){
    static int tried;
    if(tried)return;
    tried=1;
    const wchar_t *names[]={L"xinput1_4.dll",L"xinput9_1_0.dll",L"xinput1_3.dll"};
    for(unsigned i=0;i<sizeof names/sizeof *names;i++){
        HMODULE dll=LoadLibraryExW(names[i],NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dll)continue;
        padGet=(__typeof__(padGet))GetProcAddress(dll,"XInputGetState");
        if(padGet){
            padSet=(__typeof__(padSet))GetProcAddress(dll,"XInputSetState");
            return; // keep the module for the lifetime of the viewer
        }
        FreeLibrary(dll);
    }
}
#endif

static void padQuiet(void){
    if(padFrames){
        XINPUT_VIBRATION off={0};
        padSet(padPort,&off);
    }
    padFrames=0;
    padPriority=-1;
}
static void gamepadDeactivate(void){
    padRefocus=1;
    padQuiet();
    padPort=-1;
    padPlaying=padHeld=padIgnore=padTaps=padX=padHangX=padY=0;
    padLookX=padLookY=padSpaceActive=0;
}

void requestControllerVibration(int kind){
    // SLES_020.34 0x67f8c: src/pad.c Shake, omitting name pointers.
    static const struct {int frames,small,large,priority;} shakes[]={
        {0,0,0,5},{2,0,64,0},{4,0,64,1},{4,255,64,1},
        {1,0,255,0},{2,255,128,1},{3,255,128,1},{2,255,0,2},
        {2,0,160,0},{6,255,64,1},{15,255,180,1},{10,255,80,0},
        {3,0,160,1},{3,0,80,0}
    };
    if(!padPlaying || !padSet || (unsigned)kind>=sizeof shakes/sizeof *shakes)return;
    if(!kind){padQuiet();return;}
    if(shakes[kind].priority<padPriority)return;
    XINPUT_VIBRATION v={shakes[kind].large*257,shakes[kind].small*257};
    if(!padSet(padPort,&v)){
        padPriority=shakes[kind].priority;
        padFrames=shakes[kind].frames;
    }
}

// Bits outside wButtons for analog controls.
enum { PAD_LT=1<<16,PAD_RT=1<<17,PAD_SIDE=1<<18,PAD_RUN=1<<19,PAD_LOOK_Y=1<<20 };
static int padLookAxis(int value){
    int magnitude=value<0?-value:value;
    if(magnitude<=9728)return 0;
    int amount=1+(magnitude-9729)*99/(32767-9729);
    return value<0?-amount:amount;
}
#ifdef __EMSCRIPTEN__
static int padPressed;
#endif
static int gamepadPoll(int enabled,int menu,DWORD now){
#ifdef __EMSCRIPTEN__
    padPressed=0;
#endif
    static DWORD lastScan;
    static int missed;
    padMenuEdge=0;
    if(!enabled){gamepadDeactivate();return 0;}
#ifdef _WIN32
    padLoad();
#elif defined(__EMSCRIPTEN__)
    padGet=webPadGet;padSet=webPadSet;
#endif
    if(!padGet)return 0;
    XINPUT_STATE state;
    if(padPort<0){
        if(missed && now-lastScan<500)return 0;
        lastScan=now;
        for(int i=0;i<4;i++){
            if(!padGet(i,&state)){padPort=i;break;}
        }
        missed=padPort<0;
        if(missed)return 0;
    }else if(padGet(padPort,&state)){
        gamepadDeactivate();
        return 0;
    }
    XINPUT_GAMEPAD g=state.Gamepad;
    int b=g.wButtons;
    // Keep the digital thresholds for menus and ordinary movement.
    if(!(b&(XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT))){
        if(g.sThumbLX<-9216)b|=XINPUT_GAMEPAD_DPAD_LEFT;
        if(g.sThumbLX>9216)b|=XINPUT_GAMEPAD_DPAD_RIGHT;
    }
    if(!(b&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN))){
        if(g.sThumbLY<-9216)b|=XINPUT_GAMEPAD_DPAD_DOWN;
        if(g.sThumbLY>9216)b|=XINPUT_GAMEPAD_DPAD_UP;
    }
    if(g.sThumbLY>=24576)b|=PAD_RUN;
    if(g.bLeftTrigger>30)b|=PAD_LT;
    if(g.bRightTrigger>30)b|=PAD_RT;
    padLookX=padLookAxis(g.sThumbRX);
    padLookY=padLookAxis(g.sThumbRY);
    if(padLookX)b|=PAD_SIDE;
    if(padLookY)b|=PAD_LOOK_Y;
    int edge=b&~padHeld;
#ifdef __EMSCRIPTEN__
    // Preserve released presses without turning them into held buttons
    // for every catch-up tick. The page also samples while Wasm is busy.
    padPressed=EM_ASM_INT({return self.takePadEdges();});
    edge|=padPressed;
    padIgnore&=~padPressed;
#endif
    // A missing sample (including a browser still reconnecting) is not a release.
    if(menu && padRefocus)edge=0;
    if(menu)padMenuEdge=edge;
    padRefocus=0;
    if(edge){
        padPrompt=1;
#ifdef __EMSCRIPTEN__
        EM_ASM({self.lastTouch=false;});
#endif
    }
    padHeld=b;
    padIgnore&=b;
    if(menu || (edge&XINPUT_GAMEPAD_START)){
        padQuiet();
        padPlaying=padTaps=0;
        padIgnore=b; // a held menu confirmation must not jump on resume
        if(edge&XINPUT_GAMEPAD_START)return VK_ESCAPE;
        if(edge&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_BACK))return VK_ESCAPE;
        if(edge&XINPUT_GAMEPAD_A)return VK_RETURN;
        if(edge&XINPUT_GAMEPAD_DPAD_UP)return VK_UP;
        if(edge&XINPUT_GAMEPAD_DPAD_DOWN)return VK_DOWN;
        if(edge&XINPUT_GAMEPAD_DPAD_LEFT)return VK_LEFT;
        if(edge&XINPUT_GAMEPAD_DPAD_RIGHT)return VK_RIGHT;
        return 0;
    }
    padPlaying=1;
#ifdef __EMSCRIPTEN__
    padTaps|=padPressed;
#endif
    b&=~padIgnore;
    padTaps|=edge&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_Y|
                   XINPUT_GAMEPAD_RIGHT_THUMB|PAD_LT|PAD_RT);
    padX=!!(b&XINPUT_GAMEPAD_DPAD_LEFT)-!!(b&XINPUT_GAMEPAD_DPAD_RIGHT);
    if(b&PAD_SIDE)padX=g.sThumbRX<0?1:-1;
    // pad.c: buttons drive the stick to 0 or 255. A masked direction stays neutral.
    padHangX=0;
    if(padX){
        int x=(g.sThumbLX+32768)>>8;
        if((b&PAD_SIDE) || (g.wButtons&(XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT)))
            x=padX>0?0:255;
        if(x<92 || x>164)padHangX=(128-x)*32;
    }
    padY=!!(b&XINPUT_GAMEPAD_DPAD_UP)-!!(b&XINPUT_GAMEPAD_DPAD_DOWN);
    return 0;
}

#ifdef __EMSCRIPTEN__
static int padMoveX(int taps){
    return padX?padX:!!(taps&XINPUT_GAMEPAD_DPAD_LEFT)-!!(taps&XINPUT_GAMEPAD_DPAD_RIGHT);
}
static int padMoveY(int taps){
    return padY?padY:!!(taps&XINPUT_GAMEPAD_DPAD_UP)-!!(taps&XINPUT_GAMEPAD_DPAD_DOWN);
}
#else
#define padMoveX(taps) padX
#define padMoveY(taps) padY
#endif
static void gamepadInput(int *x,int *y,int *actions,int *buttons,int *block,int hanging){
    if(!padPlaying)return;
    if(padFrames==1)padQuiet();
    else if(padFrames)padFrames--;
    int b=(padHeld&~padIgnore)|padTaps;
    if(!*x)*x=hanging && padX?padHangX:4096*padMoveX(padTaps);
    if(!*y)*y=4096*padMoveY(padTaps);
    padTaps=0;
    // Default layout at 0x6e9e4: L2/R2, L1/R1, triangle/circle/cross/square.
    if(b&PAD_LT)*actions|=ACTION_LAST_WEAPON;
    if(b&PAD_RT)*actions|=ACTION_NEXT_WEAPON;
    if(b&(XINPUT_GAMEPAD_LEFT_SHOULDER|PAD_SIDE))*actions|=ACTION_SIDESTEP;
    if(b&(XINPUT_GAMEPAD_RIGHT_SHOULDER|PAD_RUN))*actions|=ACTION_RUN;
    if(b&XINPUT_GAMEPAD_Y)*actions|=ACTION_FORCE;
    if(b&XINPUT_GAMEPAD_B)*actions|=ACTION_USE;
    if(b&XINPUT_GAMEPAD_A)*actions|=ACTION_JUMP;
    if(b&XINPUT_GAMEPAD_X)*actions|=ACTION_ATTACK;
    if(b&XINPUT_GAMEPAD_LEFT_THUMB)*block=1;
    if(b&XINPUT_GAMEPAD_RIGHT_THUMB)*buttons|=BUTTON_SCATTER;
    if(b&XINPUT_GAMEPAD_DPAD_UP)*buttons|=BUTTON_UP;
    if(b&XINPUT_GAMEPAD_DPAD_DOWN)*buttons|=BUTTON_DOWN;
    // B is Use. Keep its edge independent of A when answering a question.
    if(b&XINPUT_GAMEPAD_A)*buttons|=BUTTON_CROSS;
}
