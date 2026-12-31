// Hidden-window checks run the normal loop, including the final tick of
// the death animation. No calls to saveLocation use the player's slot.
// Resume a real swim below the collapsing bridge and let the current
// carry the player over the western lip without touching the controls.
static void checkWaterfall(HWND hwnd){
    Player *p=D_8007A7A8;
    CHECK(!IsWindowVisible(hwnd) && !menuBattle && D_800B6AD4==3 && !restoring);
    CHECK(p->state==STATE_SWIM && p->at.x>=-9216 && D_800B2F10->health>0);
    unsigned fall=0;
    for(int i=0;i<240 && !p->dead;i++){
        advanceMoving();runTick(0,0,0);audioTick();
        CHECK(!D_800B7818 && !levelFailed() && D_800B6AD8!=3);
        if(!fall && p->state==STATE_FALL && p->at.x<-9216)fall=ticks;
    }
    CHECK(fall && p->dead && p->death==DEATH_DEPTH && D_800B2F10->health==0);
    advanceMoving();runTick(0,0,0);audioTick();
    CHECK(!D_800B7818 && D_800B6AD8==5 && !progressionAfterTick(hwnd,menuOriginal));
    CHECK(menuPage==LOSS_MENU && hasSave && !menuDisabled(0));
    printf("Waterfall: fall %u, depth death %u, loss menu %u\n",fall,ticks-1,ticks);
}
static void stageFailure(int why){
    CHECK(ticks<300 && !D_800B7818);
    if(ticks!=31)return;
    CHECK(D_800B6AD8==2 && !D_8007A7A8->dead);
    if(why==5)decreasePlayerHealth(100);
    else{
        extern int applyLevelScriptEffect(Actor*,u32,int,int);
        Actor a={.body=D_8007A7A8->body};
        applyLevelScriptEffect(&a,14,why-5,0);
    }
}
static void checkFailureMenu(HWND hwnd,int why){
    CHECK(!IsWindowVisible(hwnd) && menuEnabled && !titleScreen && !device);
    CHECK(menuPage==LOSS_MENU && D_800B6AD8==why && menuRows()==3 && !cinemaCapture);
    CHECK(menuRow==!hasSave && !saveGame(ticks,menuOriginal,menuBattle));
    if(why==5){
        CHECK(ticks>31 && D_8007A7A8->dead && !failureReason[0]);
        printf("Restart point: %s\n",currentLevelName());
    }
    else CHECK(ticks==31 && !D_8007A7A8->dead && failureReason[0]);
    printf("Failure menu: outcome %d tick %u reason",why,ticks);
    for(int i=0;failureReason[i];i++)printf(" %04x",(unsigned)failureReason[i]);
    puts("");
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==LOSS_MENU && !loadWait[0]);
    cinemaKey(hwnd,VK_HOME);
    if(!hasSave){
        cinemaKey(hwnd,VK_RETURN);
        CHECK(menuNotice && menuPage==LOSS_MENU && !loadWait[0]);
    }
    if(why==5 || initialCarry.level){
        transitionTest=1;
        cinemaKey(hwnd,VK_DOWN);
        cinemaKey(hwnd,VK_RETURN);
        CHECK(!menuNotice && !loadWait[0]);
    }else if(hasSave){
        cinemaKey(hwnd,VK_RETURN);
        CHECK(loadWait[0]);
    }else{
        transitionTest=1;
        RECT r=menuBounds(hwnd);
        int x=r.left+MENU_MID*(r.right-r.left)/MENU_W;
        int y=r.top+(rowTop()+2*rowStep()+12)*(r.bottom-r.top)/MENU_HEIGHT;
        SendMessageA(hwnd,WM_LBUTTONDOWN,0,MAKELPARAM(x,y));
        CHECK(menuRow==2 && !menuNotice && !loadWait[0]);
    }
}
