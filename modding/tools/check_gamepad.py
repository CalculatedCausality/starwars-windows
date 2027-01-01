"""Run the viewer's pad adapter against fake XInput ports on Linux."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "native"
DEFINES = "\n".join(
    line for name in ("player.h", "menu.h")
    for line in (NATIVE / "include" / name).read_text().splitlines()
    if line.startswith(("#define ACTION_", "#define BUTTON_"))
)

# Compile the real axis mixer without the Win32 window procedure.
controls = (NATIVE / "space/controls.h").read_text()
axes = controls[controls.index("static int spacePadPrompts("):
                controls.index("static void flightMouse(")]

TEST = r"""
#include <assert.h>
#define WINAPI
typedef unsigned int DWORD;
typedef struct {
    unsigned short wButtons;
    unsigned char bLeftTrigger,bRightTrigger;
    short sThumbLX,sThumbLY,sThumbRX,sThumbRY;
} XINPUT_GAMEPAD;
typedef struct {DWORD packet; XINPUT_GAMEPAD Gamepad;} XINPUT_STATE;
typedef struct {unsigned short left,right;} XINPUT_VIBRATION;
enum { VK_ESCAPE=27,VK_RETURN=13,VK_UP=38,VK_DOWN=40,VK_LEFT=37,VK_RIGHT=39 };
enum {
    XINPUT_GAMEPAD_DPAD_UP=1,XINPUT_GAMEPAD_DPAD_DOWN=2,
    XINPUT_GAMEPAD_DPAD_LEFT=4,XINPUT_GAMEPAD_DPAD_RIGHT=8,
    XINPUT_GAMEPAD_START=16,XINPUT_GAMEPAD_BACK=32,XINPUT_GAMEPAD_LEFT_THUMB=64,
    XINPUT_GAMEPAD_RIGHT_THUMB=128,
    XINPUT_GAMEPAD_LEFT_SHOULDER=256,XINPUT_GAMEPAD_RIGHT_SHOULDER=512,
    XINPUT_GAMEPAD_A=4096,XINPUT_GAMEPAD_B=8192,
    XINPUT_GAMEPAD_X=16384,XINPUT_GAMEPAD_Y=32768
};
#include "gamepad.h"
static XINPUT_GAMEPAD g;
static int connected,reads,writes;
static XINPUT_VIBRATION motors;
static DWORD get(DWORD port,XINPUT_STATE *s){
    reads++;
    if(!connected || port!=2)return 1167;
    s->Gamepad=g;
    return 0;
}
static DWORD set(DWORD port,XINPUT_VIBRATION *v){
    assert(port==2);
    writes++;
    motors=*v;
    return 0;
}
static void frame(int dx,int dy,int actions,int buttons,int block){
    int x=0,y=0,a=0,b=0,k=0;
    gamepadInput(&x,&y,&a,&b,&k,0);
    assert(x==dx*4096 && y==dy*4096 && a==actions && b==buttons && k==block);
}
static void hangFrame(int x,int expected,int actions){
    int y=0,a=0,b=0,k=0;
    gamepadInput(&x,&y,&a,&b,&k,1);
    assert(x==expected && !y && a==actions && !b && !k);
}
static void hangPadTest(void){
    static const int samples[][2]={
        {-32768,4096},{-16384,2048},{-9217,37*32},{-9216,0},
        {0,0},{9217,0},{9471,0},{9472,-37*32},{16384,-2048},{32767,-4064}
    };
    for(unsigned i=0;i<sizeof samples/sizeof *samples;i++){
        g=(XINPUT_GAMEPAD){.sThumbLX=samples[i][0]};
        gamepadPoll(1,0,520);
        hangFrame(0,samples[i][1],0);
        frame((g.sThumbLX<-9216)-(g.sThumbLX>9216),0,0,0,0);
    }
    gamepadPoll(1,1,521);
    gamepadPoll(1,0,522);
    hangFrame(0,0,0);
    g.sThumbLX=-16384;
    gamepadPoll(1,0,523);
    hangFrame(-4096,-4096,0);
    g.wButtons=XINPUT_GAMEPAD_DPAD_RIGHT;
    gamepadPoll(1,0,524);
    hangFrame(0,-4064,0);
    g.sThumbRX=-32768;
    gamepadPoll(1,0,525);
    hangFrame(0,4096,ACTION_SIDESTEP);
    gamepadPoll(0,0,526);
    hangFrame(0,0,0);
}
#include "space/flight.h"
enum { VK_LBUTTON=1,VK_RBUTTON=2,VK_CONTROL=17,VK_SPACE=32,VK_TAB=9 };
static struct {SpaceMatch match;int seat,clicks;unsigned char held[256];} sortie;
""" + axes + r"""
static void spaceFrameInput(int turn,int climb,int throttle,int buttons){
    SpaceInput in=spaceControlAxes(0,0);
    assert(in.turn==turn && in.climb==climb && in.throttle==throttle && in.buttons==buttons);
}
static void spacePadTest(void){
    sortie.match.assault=1;
    sortie.match.ship[0].mode=SPACE_FOOT;
    g=(XINPUT_GAMEPAD){.sThumbRX=-9728,.sThumbRY=9728};
    gamepadPoll(1,0,600);
    spaceFrameInput(0,0,0,0);
    assert(!spacePadPrompts());
    g=(XINPUT_GAMEPAD){.sThumbLX=-20000,.sThumbLY=20000,.sThumbRX=21248,.sThumbRY=-21248};
    gamepadPoll(1,0,601);
    spaceFrameInput(50,-50,100,SPACE_LEFT);
    assert(spacePadPrompts());
    g.wButtons=XINPUT_GAMEPAD_DPAD_RIGHT|XINPUT_GAMEPAD_DPAD_DOWN;
    g.sThumbRX=-32768;g.sThumbRY=32767;
    gamepadPoll(1,0,602);
    spaceFrameInput(-100,100,-100,SPACE_RIGHT);
    sortie.match.ship[0].mode=SPACE_FLYING;
    spaceFrameInput(-100,-100,0,0);
    sortie.match.ship[0].mode=SPACE_FOOT;
    g.wButtons|=XINPUT_GAMEPAD_X;
    gamepadPoll(1,1,603);
    gamepadPoll(1,0,604);
    spaceFrameInput(0,0,0,0); // sticks and X still held after menu
    g=(XINPUT_GAMEPAD){.wButtons=XINPUT_GAMEPAD_LEFT_SHOULDER};
    gamepadPoll(1,0,605);
    spaceFrameInput(0,0,-100,0);
    g.wButtons=XINPUT_GAMEPAD_RIGHT_SHOULDER|XINPUT_GAMEPAD_X;
    gamepadPoll(1,0,606);
    spaceFrameInput(0,0,100,SPACE_USE|SPACE_USE_TAP);
    spaceFrameInput(0,0,100,SPACE_USE);
    g=(XINPUT_GAMEPAD){0};
    gamepadPoll(1,0,607);
    g=(XINPUT_GAMEPAD){.wButtons=XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_Y,
                       .bLeftTrigger=31,.bRightTrigger=31};
    gamepadPoll(1,0,608);
    assert(padPlaying && (padHeld&XINPUT_GAMEPAD_Y));
    g=(XINPUT_GAMEPAD){0};
    gamepadPoll(1,0,609);
    spaceFrameInput(0,0,0,SPACE_USE|SPACE_USE_TAP|SPACE_BOOST|SPACE_MISSILE|SPACE_FIRE);
    spaceFrameInput(0,0,0,0);
    assert(spacePadPrompts());
    sortie.held['A']=sortie.held['W']=1;
    SpaceInput in=spaceControlAxes(5,-11);
    assert(in.turn==20 && in.climb==44 && in.throttle==100 && in.buttons==SPACE_LEFT);
    assert(!spacePadPrompts());
    gamepadDeactivate();
}
static void padStep(int buttons){
    static DWORD now=700;
    g=(XINPUT_GAMEPAD){.wButtons=buttons};
    gamepadPoll(1,0,now++);
    SpaceInput inputs[SPACE_SEATS]={{0}};
    inputs[0]=spaceControlAxes(0,0);
    spaceStep(&sortie.match,inputs);
}
static void padLanding(int thrust){
    SpaceMatch *m=&sortie.match;
    spaceNewMatch(m,0,1);
    m->humans=(1u<<SPACE_SEATS)-1;
    SpaceShip *p=m->ship;
    p->mode=SPACE_FLYING;
    p->pos=spaceWorld(0,scV(0,-280,19));
    p->yaw=spaceInward(0);
    padStep(thrust|XINPUT_GAMEPAD_X);
    assert(p->mode==SPACE_LANDING && spacePadPrompts());
    for(int i=0;i<SPACE_LAND_TICKS+3;i++)padStep(thrust);
    assert(p->mode==SPACE_PARKED && p->held==SPACE_WAIT_RELEASE);
    padStep(thrust|XINPUT_GAMEPAD_X);
    assert(p->mode==SPACE_FOOT);
    /* Both samples arrive between two simulation ticks. */
    g.wButtons=thrust;
    gamepadPoll(1,0,800);
    padStep(thrust|XINPUT_GAMEPAD_X);
    padStep(thrust);
    assert(p->mode==SPACE_PARKED && p->held==SPACE_WAIT_RELEASE);
    padStep(0);
    padStep(thrust);
    assert(p->mode==SPACE_LAUNCHING);
    padStep(0);
}
int main(void){
    assert(!gamepadPoll(1,0,0)); // no library
    padGet=get;
    padSet=set;
    assert(!gamepadPoll(0,0,0) && !reads);
    assert(!gamepadPoll(1,0,0) && reads==4);
    connected=1;
    assert(!gamepadPoll(1,0,499) && reads==4);
    g.sThumbLX=-9216;g.sThumbLY=9216;g.bLeftTrigger=30;
    assert(!gamepadPoll(1,0,500) && reads==7);
    frame(0,0,0,0,0);
    g=(XINPUT_GAMEPAD){.wButtons=XINPUT_GAMEPAD_RIGHT_THUMB};
    gamepadPoll(1,0,500);
    g.wButtons=0;
    gamepadPoll(1,0,500);
    frame(0,0,0,BUTTON_SCATTER,0);
    frame(0,0,0,0,0);
    g=(XINPUT_GAMEPAD){.sThumbLX=-32768,.sThumbLY=32767,.wButtons=0x4040};
    gamepadPoll(1,0,501);
    frame(1,1,17,BUTTON_UP,1);
    int x=-4096,y=0,a=32,b=64,k=1;
    gamepadInput(&x,&y,&a,&b,&k,0);
    assert(x==-4096 && y==4096 && a==49 && b==(64|BUTTON_UP) && k);
    g=(XINPUT_GAMEPAD){.sThumbRX=32767,.wButtons=0xb002,.bLeftTrigger=31};
    gamepadPoll(1,0,502);
    frame(-1,-1,110,BUTTON_DOWN|BUTTON_CROSS,0);
    g=(XINPUT_GAMEPAD){.wButtons=XINPUT_GAMEPAD_B};
    gamepadPoll(1,0,503);
    frame(0,0,ACTION_USE,0,0);
    g.wButtons|=XINPUT_GAMEPAD_A;
    gamepadPoll(1,0,503);
    frame(0,0,ACTION_USE|ACTION_JUMP,BUTTON_CROSS,0);
    g=(XINPUT_GAMEPAD){.wButtons=0x308,.bRightTrigger=255};
    gamepadPoll(1,0,503);
    frame(-1,0,152,0,0);
    g=(XINPUT_GAMEPAD){.wButtons=16};
    assert(gamepadPoll(1,0,504)==VK_ESCAPE);
    assert(!gamepadPoll(1,1,505));
    g.wButtons=2;
    assert(gamepadPoll(1,1,506)==VK_DOWN && !gamepadPoll(1,1,507));
    g.wButtons=XINPUT_GAMEPAD_DPAD_LEFT;
    assert(gamepadPoll(1,1,507)==VK_LEFT && !gamepadPoll(1,1,507));
    g.wButtons=XINPUT_GAMEPAD_DPAD_RIGHT;
    assert(gamepadPoll(1,1,507)==VK_RIGHT);
    g.wButtons=4096;
    assert(gamepadPoll(1,1,508)==VK_RETURN);
    assert(!gamepadPoll(0,1,508));
    assert(!gamepadPoll(1,1,508) && !gamepadPoll(1,1,508));
    g.wButtons=0;
    assert(!gamepadPoll(1,1,508));
    g.wButtons=XINPUT_GAMEPAD_A;
    assert(gamepadPoll(1,1,508)==VK_RETURN && padPrompt);
    gamepadPoll(1,0,509);
    frame(0,0,0,0,0);
    g.wButtons=16384;
    gamepadPoll(1,0,510);
    g.wButtons=0;
    gamepadPoll(1,0,511);
    frame(0,0,1,0,0);
    frame(0,0,0,0,0);
    requestControllerVibration(-1);
    requestControllerVibration(14);
    assert(!writes);
    requestControllerVibration(7);
    requestControllerVibration(10);
    assert(!motors.left && motors.right==65535 && writes==1);
    frame(0,0,0,0,0);
    assert(motors.right);
    frame(0,0,0,0,0);
    assert(!motors.right);
    requestControllerVibration(10);
    for(int i=0;i<14;i++)frame(0,0,0,0,0);
    assert(motors.left==180*257 && motors.right==65535);
    frame(0,0,0,0,0);
    assert(!motors.left && !motors.right);
    requestControllerVibration(5);
    connected=0;
    gamepadPoll(1,0,512);
    assert(!motors.left && !motors.right);
    connected=1;
    gamepadPoll(1,0,513);
    requestControllerVibration(1);
    assert(motors.left);
    int before=reads;
    gamepadPoll(0,0,514);
    requestControllerVibration(5);
    assert(reads==before && !motors.left && !motors.right);
    frame(0,0,0,0,0);
    padSet=0;
    gamepadPoll(1,0,515);
    requestControllerVibration(7);
    gamepadDeactivate();
    hangPadTest();
    spacePadTest();
    sortie.held['A']=sortie.held['W']=0;
    assert(spaceShipsInit());
    padLanding(XINPUT_GAMEPAD_A);
    padLanding(XINPUT_GAMEPAD_RIGHT_SHOULDER);
    spaceShipsFree();
}
"""


def main():
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "check_gamepad"
        subprocess.run([os.getenv("CC", "cc"), "-std=c11", "-Wall", "-Wextra",
                        "-Werror", "-I", NATIVE, "-x", "c", "-", "-lm", "-o", exe],
                       input=DEFINES + TEST, text=True, check=True)
        subprocess.run([exe], check=True, cwd=tmp)
    print("Synthetic gamepad checks passed")


if __name__ == "__main__":
    main()
