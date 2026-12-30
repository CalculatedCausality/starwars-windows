#ifndef TPM_BROWSER_PAD_H
#define TPM_BROWSER_PAD_H
/* Standard Gamepad mapping, sampled on the page while the worker renders. */
enum {
    XINPUT_GAMEPAD_DPAD_UP=1,XINPUT_GAMEPAD_DPAD_DOWN=2,
    XINPUT_GAMEPAD_DPAD_LEFT=4,XINPUT_GAMEPAD_DPAD_RIGHT=8,
    XINPUT_GAMEPAD_START=16,XINPUT_GAMEPAD_BACK=32,
    XINPUT_GAMEPAD_LEFT_THUMB=64,XINPUT_GAMEPAD_RIGHT_THUMB=128,
    XINPUT_GAMEPAD_LEFT_SHOULDER=256,XINPUT_GAMEPAD_RIGHT_SHOULDER=512,
    XINPUT_GAMEPAD_A=4096,XINPUT_GAMEPAD_B=8192,XINPUT_GAMEPAD_X=16384,XINPUT_GAMEPAD_Y=32768
};
typedef struct {
    int wButtons,bLeftTrigger,bRightTrigger,sThumbLX,sThumbLY,sThumbRX,sThumbRY;
} XINPUT_GAMEPAD;
typedef struct {XINPUT_GAMEPAD Gamepad;} XINPUT_STATE;
typedef struct {int wLeftMotorSpeed,wRightMotorSpeed;} XINPUT_VIBRATION;
EM_JS(DWORD,webPadGet,(DWORD port,XINPUT_STATE *state),{
    if(port || !self.padState)return 1167;
    HEAP32.set(self.padState,state>>2);
    return 0;
});
static DWORD webPadSet(DWORD port,XINPUT_VIBRATION *v){
    EM_ASM({
        self.postMessage({type:"rumble", strong:$0/65535, weak:$1/65535});
    },v->wLeftMotorSpeed,v->wRightMotorSpeed);
    return 0;
}
#endif
