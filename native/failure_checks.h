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
static unsigned stagedAt;
static void stageFailure(int why){
    CHECK(ticks<(stagedAt?stagedAt+300:1500) && !D_800B7818);
    if(stagedAt || ticks<31)return;
    if(!menuBattle && (D_800B6AD4==0 || D_800B6AD4==3)){
        if(D_8007774C==INPUT_TALK || shotCamera.fixed>=0)return;
        printf("Opening released: %u\n",ticks);
    }
    stagedAt=ticks;
    CHECK(D_800B6AD8==2 && !D_8007A7A8->dead);
    if(why==5)decreasePlayerHealth(100);
    else{
        Actor a={.body=D_8007A7A8->body};
        applyLevelScriptEffect(&a,14,why-5,0);
        CHECK(D_800B6AD8==why && !D_8007A7A8->dead);
    }
}
static void checkFailureMenu(HWND hwnd,int why){
    CHECK(!IsWindowVisible(hwnd) && menuEnabled && !titleScreen && !device);
    CHECK(menuPage==LOSS_MENU && D_800B6AD8==why && menuRows()==3 && !cinemaCapture);
    CHECK(menuRow==!hasSave && !saveGame(ticks,menuOriginal,menuBattle));
    unsigned trigger=ticks-liveLoss;
    if(why==5){
        CHECK(stagedAt && trigger>stagedAt && D_8007A7A8->dead && !failureReason[0]);
        printf("Restart point: %s\n",currentLevelName());
    }
    else CHECK(stagedAt && trigger==stagedAt && failureReason[0]);
    if(liveLoss){
        CHECK(!recording && !restoring && !lossFirst && !lossLeaving);
        CHECK(!strcmp(menuText(0),"Load Game") && !strcmp(menuText(1),"Restart Level") &&
              !strcmp(menuText(2),"Quit"));
        // Bonus games have no campaign entry. Check the untouched slot
        // directly; computing a campaign result requires a campaign map.
        CampaignRating before=menuBattle?rating:resultRating(0);
        CampaignCarry entry=initialCarry;
        int sawFailure=0;
        SendMessageA(hwnd,WM_KILLFOCUS,0,0);
        cinemaKey(hwnd,'E');
        for(int i=0;i<8;i++){
            if(D_8007A7A8->body && D_8007A7A8->body->anim==42 && foregroundMusic==131)sawFailure=1;
            lossTick();
            CHECK(!D_80086814 && !stickX && !stickY && D_800B6AD8==why && !D_800B7818);
        }
        CampaignRating after=menuBattle?rating:resultRating(0);
        CHECK(why==5 || sawFailure);
        CHECK(ticks==trigger+9 && !memcmp(&before,&after,sizeof before) &&
              !memcmp(&entry,&initialCarry,sizeof entry) && !saveGame(ticks,menuOriginal,menuBattle));
        puts("Live failure: neutral frames, rating and entrance preserved");
    }
    printf("Failure menu: outcome %d tick %u reason",why,trigger);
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
