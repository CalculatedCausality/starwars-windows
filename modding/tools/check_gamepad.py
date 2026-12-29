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
enum { VK_ESCAPE=27,VK_RETURN=13,VK_UP=38,VK_DOWN=40 };
enum {
    XINPUT_GAMEPAD_DPAD_UP=1,XINPUT_GAMEPAD_DPAD_DOWN=2,
    XINPUT_GAMEPAD_DPAD_LEFT=4,XINPUT_GAMEPAD_DPAD_RIGHT=8,
    XINPUT_GAMEPAD_START=16,XINPUT_GAMEPAD_BACK=32,XINPUT_GAMEPAD_LEFT_THUMB=64,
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
    gamepadInput(&x,&y,&a,&b,&k);
    assert(x==dx*4096 && y==dy*4096 && a==actions && b==buttons && k==block);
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
    g=(XINPUT_GAMEPAD){.sThumbLX=-32768,.sThumbLY=32767,.wButtons=0x4040};
    gamepadPoll(1,0,501);
    frame(1,1,17,BUTTON_UP,1);
    int x=-4096,y=0,a=32,b=64,k=1;
    gamepadInput(&x,&y,&a,&b,&k);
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
    g.wButtons=4096;
    assert(gamepadPoll(1,1,508)==VK_RETURN);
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
}
"""


def main():
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "check_gamepad"
        subprocess.run([os.getenv("CC", "cc"), "-std=c11", "-Wall", "-Wextra",
                        "-Werror", "-I", NATIVE, "-x", "c", "-", "-o", exe],
                       input=DEFINES + TEST, text=True, check=True)
        subprocess.run([exe], check=True, cwd=tmp)
    print("Synthetic gamepad checks passed")


if __name__ == "__main__":
    main()
