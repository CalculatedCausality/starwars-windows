/* Menus freeze the simulation except for the race results, where the
   other pods keep racing. Each mode still owns its phase and options. */
typedef struct {
    u8 held[256];
    int resetClock,leave;
} BonusInput;

static void bonusClear(BonusInput *input){
    memset(input->held,0,sizeof input->held);
}
static void bonusPause(BonusInput *input,int *row,int pause,void (*release)(void)){
    release();
    *row=0;
    input->resetClock=1;
    menuAudioPause(pause);
}
static void bonusMenuKey(int key,int *row,int count,int letters,
                         void (*choose)(void),void (*back)(void)){
    int direction=menuDirection(key,letters);
    if(direction)*row=menuNextRow(*row,count,direction);
    else if(key==VK_RETURN)choose();
    else if(key==VK_ESCAPE)back();
}
typedef struct {
    int *leaveRequested,*resetClock;
    int (*menu)(void),(*paused)(void);
    void (*key)(int),(*pad)(int,int),(*tick)(HWND),(*draw)(HWND);
    void (*drawSized)(int,int);
    const char *title;
    char *error;
    DWORD (*leave)(int,int);
    unsigned limit,menuWait;
    int runResults;
} BonusHost;

static void bonusPlay(HWND hwnd,HDC dc,int original,BonusHost host){
    DWORD before=GetTickCount();
    unsigned pending=0;
    for(;;){
        beginGameFrame();
        MSG msg;
        while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)return;
            TranslateMessage(&msg);DispatchMessageA(&msg);
        }
        DWORD now=GetTickCount();
        int menu=host.menu();
        int key=gamepadPoll(GetForegroundWindow()==hwnd,menu,now);
        if(host.pad)host.pad(menu,key);
        else if(key)host.key(key);
        if(*host.leaveRequested){
            if(!(host.leave?host.leave(original,0):launchGame("",original," --title")))return;
            *host.leaveRequested=0;
            if(host.error)strcpy(host.error,"Windows could not open the main menu.");
            else if(host.leave)MessageBoxA(hwnd,"Windows could not open the next screen. Please try again.",
                                      host.title,MB_OK|MB_ICONWARNING);
            else MessageBoxA(hwnd,"Windows could not open the main menu.",host.title,MB_ICONERROR);
        }
        int paused=host.paused();
        if(*host.resetClock || paused || (!host.runResults && host.menu())){
            pending=*host.resetClock=0;
            if(!paused && !host.runResults)pumpAudio();
        }else pending+=min(now-before,host.limit)*30;
        before=now;
        while(pending>=1000){host.tick(hwnd);pending-=1000;}
        RECT box;
        if(host.drawSized)GetClientRect(hwnd,&box);
        if((!host.drawSized || (box.right>0 && box.bottom>0)) && !IsIconic(hwnd)){
            if(host.drawSized)host.drawSized(box.right,box.bottom);
            else host.draw(hwnd);
            CHECK(SwapBuffers(dc));
        }
        int idle=host.menu();
        waitForGameFrame(idle?host.menuWait:10,idle);
    }
}
