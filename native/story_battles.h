/* Keep the campaign's world, audio and GL context intact. The child has
   no save slot. A retry replaces only that child, never the waiting level.
   Return -1 on a parent close, 0 on launch/playback failure, 1 on success. */
static int visitBattle(HWND hwnd,const char *option,int test,int retry){
    resetMouse();gamepadDeactivate();
    if(device)waveOutPause(device);
    int quit=0,hidden=0;
    DWORD code=1;
    do{
        HANDLE child;
        if(launchProcess("",0,option,NULL,NULL,NULL,&child)){code=1;break;}
        if(!test && !hidden){ShowWindow(hwnd,SW_HIDE);hidden=1;}
        while(MsgWaitForMultipleObjects(1,&child,FALSE,INFINITE,QS_ALLINPUT)==WAIT_OBJECT_0+1){
            MSG msg;
            while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT || msg.message==WM_CLOSE)quit=1;
                else if(msg.message==WM_PAINT)DispatchMessageA(&msg);
            }
        }
        if(!GetExitCodeProcess(child,&code))code=1;
        CloseHandle(child);
    }while(!quit && retry && code==PLAINS_RETRY);
    if(quit){PostQuitMessage(0);return -1;}
    if(hidden){ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);}
    return !code;
}

static int visitHangar(HWND hwnd,int test){
    int result=defenceReady(0)?visitBattle(hwnd,test?" --test-hangar":" --hangar --return-ship",test,0):0;
    if(!result && !test)MessageBoxA(hwnd,"Check the extracted hangar files.","Hangar guns",MB_ICONERROR);
    if(device)waveOutRestart(device);
    return result>0;
}

// Only after the level's winning tick. Space, mouse and controller input
// from the fight must not carry through to the choice or the next level.
static int offerStoryBattle(HWND hwnd,int plains){
    int ready=plains?customLevelReady(1):spaceReady();
    if(!ready){CHECK(!testStoryBattle);return 1;}
    int page=plains?JOIN_PLAINS:FLY_ORBIT;
    HDC dc=wglGetCurrentDC();
    int enabled=menuEnabled;
    menuEnabled=1;
    storyMenu(hwnd,page);
    if(transitionTest){
        CHECK(!IsWindowVisible(hwnd) && !device);
        cinemaCapture=plains?"native/build/plains-offer.bmp":"native/build/orbit-offer.bmp";
        drawMenu(hwnd,dc);
        if(testStoryBattle){
            if(plains)clickMenuRow(hwnd,0);
            else cinemaKey(hwnd,VK_RETURN);
            CHECK(storyDecision==1);
        }else{
            if(plains)cinemaKey(hwnd,VK_ESCAPE);
            else clickMenuRow(hwnd,1);
            CHECK(storyDecision==-1);
        }
    }
    while(!storyDecision){
        MSG msg;
        while(!storyDecision && PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)return 0;
            DispatchMessageA(&msg);
        }
        if(storyDecision)break;
        int key=gamepadPoll(GetForegroundWindow()==hwnd,1,GetTickCount());
        if(key)menuInput(hwnd,WM_KEYDOWN,key,0);
        drawMenu(hwnd,dc);
        MsgWaitForMultipleObjects(0,NULL,FALSE,16,QS_ALLINPUT);
    }
    menuEnabled=enabled;
    menuShow(PLAYING);
    printf("Story battle: %s %s\n",plains?"plains":"orbit",storyDecision>0?"accepted":"skipped");
    if(storyDecision<0)return 1;
    const char *option=plains?(transitionTest?" --test-plains":" --plains"):
                              (transitionTest?" --test-control-ship":" --control-ship");
    int result=visitBattle(hwnd,option,transitionTest,plains && !transitionTest);
    if(transitionTest)CHECK(result==1);
    if(!result)MessageBoxA(hwnd,"The battle could not run. The story will continue.",
                           storyPages[page].title,MB_ICONWARNING);
    return result>=0;
}

// Hidden input checks use the normal follow camera, player health and HUD.
static void checkPlainsPause(HWND hwnd,HDC dc){
    CHECK(!IsWindowVisible(hwnd) && !device && !savePath[0] && !recording);
    CHECK(!mission.pieces && !mission.rules && !mission.actions && !mission.objective[0]);
    menuEnabled=1;
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==STORY_MENU && storyPage==PLAINS_PAUSE && menuRows()==2);
    cinemaCapture="native/build/plains-pause.bmp";
    drawMenu(hwnd,dc);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(!menuPage && !ticks);
}
static void checkPlainsFrame(HWND hwnd,HDC dc){
    static unsigned seen,release;
    CHECK(!mission.holdLeft && !mission.objective[0] && !mission.cameraTime);
    unsigned marked=0;
    for(int i=0;i<mission.groups;i++)marked+=mission.group[i].order==ORDER_MARKED;
    if(marked!=seen){seen=marked;release=ticks+9;}
    if(ticks!=release && !(mission.actions && mission.action[0].due==ticks+22))return;
    RECT r;GetClientRect(hwnd,&r);
    follow();
    drawFrame(r.right,r.bottom,1,0,NULL);
    char name[72];
    snprintf(name,sizeof name,"native/build/plains-%u.bmp",ticks==release?seen:4);
    printf("Plains frame %u: %s\n",ticks,name);
    captureTo(name,r.right,r.bottom);
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
}
static void checkPlainsResult(HWND hwnd,HDC dc){
    CHECK(!progressionAfterTick(hwnd,0));
    CHECK(storyPage==PLAINS_WON && menuPage==STORY_MENU && !menuRow);
    cinemaCapture="native/build/plains-won.bmp";
    drawMenu(hwnd,dc);
    cinemaKey(hwnd,VK_RETURN);
    // Windows generates WM_QUIT once earlier posted messages have drained.
    // Pump the same unfiltered queue as the player, with a bounded failure.
    MSG msg;
    DWORD start=GetTickCount();
    for(;;){
        CHECK(!plainsRetry && GetTickCount()-start<1000);
        if(!PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
            MsgWaitForMultipleObjects(0,NULL,FALSE,10,QS_ALLINPUT);
            continue;
        }
        if(msg.message==WM_QUIT)break;
        DispatchMessageA(&msg);
    }
    CHECK(msg.wParam==0);
    puts("Plains: pause, victory and return to story passed");
}
