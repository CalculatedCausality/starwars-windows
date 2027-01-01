// Feed frame intervals into the actual race simulation. Log every tick,
// including the rivals, so equal final positions alone cannot pass.
#include <stdio.h>
#include <assert.h>
#include "../native/pods/drive.h"

typedef unsigned DWORD;
#define WINAPI
#define __EMSCRIPTEN__
#define EM_JS(ret,name,args,...) static ret name args
#define EM_ASM(...)
#define EM_ASM_INT(...) takeEdges()
static int edges;
static int takeEdges(void){int b=edges;edges=0;return b;}
#include "pad.h"
static DWORD webPadGet(DWORD port,XINPUT_STATE *state){
    *state=(XINPUT_STATE){0};
    return port!=0;
}
enum {VK_ESCAPE=1,VK_RETURN,VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT};
enum {ACTION_LAST_WEAPON=1,ACTION_NEXT_WEAPON=2,ACTION_SIDESTEP=4,ACTION_RUN=8,
      ACTION_FORCE=16,ACTION_USE=32,ACTION_JUMP=64,ACTION_ATTACK=128};
enum {BUTTON_SCATTER=1,BUTTON_UP=2,BUTTON_DOWN=4,BUTTON_CROSS=8};
#include "../native/gamepad.h"

static void controls(void){
    for(int dir=1;dir<=8;dir*=2){
        edges=dir|XINPUT_GAMEPAD_A;
        gamepadPoll(1,0,1);
        gamepadPoll(1,0,2); // another repaint before the first tick
        for(int i=0;i<2;i++){
            int x=0,y=0,actions=0,buttons=0,block=0;
            gamepadInput(&x,&y,&actions,&buttons,&block,0);
            assert(x==(i?0:4096*((dir==4)-(dir==8))));
            assert(y==(i?0:4096*((dir==1)-(dir==2))));
            assert(actions==(i?0:ACTION_JUMP));
        }
    }
    edges=1;gamepadPoll(1,0,3);gamepadPoll(0,0,4);
    assert(!padTaps && !padPlaying);
}
int main(void){
    controls();
    PodRace race;
    podReset(&race);
    unsigned pending=0,ms;
    int ticks=0;
    while(scanf("%u",&ms)==1){
        pending+=(ms<100?ms:100)*POD_HZ;
        while(pending>=1000){
            podStep(&race,podDemoInput(&race));
            pending-=1000;
            printf("%d",race.tick);
            for(int i=0;i<POD_COUNT;i++){
                Pod *p=&race.pod[i];
                printf(" %a %a %a %a %d",p->distance,p->side,p->speed,p->heat,podRank(&race,i));
            }
            puts("");
            ticks++;
        }
    }
    return !ticks || race.tick!=ticks-POD_COUNTDOWN;
}
