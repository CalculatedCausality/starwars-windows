// Use a hidden game window and messages addressed only to that window.
// The campaign handoff checks the credits, results, title and fresh first tick.
static void cinemaKey(HWND hwnd,int key){
    SendMessageA(hwnd,WM_KEYDOWN,key,0);
    SendMessageA(hwnd,WM_KEYUP,key,0);
}
static void menuTestClick(HWND hwnd,int x,int y){
    RECT r=menuBounds(hwnd);
    int px=r.left+x*(r.right-r.left)/MENU_W,py=r.top+y*(r.bottom-r.top)/MENU_HEIGHT;
    SendMessageA(hwnd,WM_LBUTTONDOWN,0,MAKELPARAM(px,py));
    SendMessageA(hwnd,WM_LBUTTONUP,0,MAKELPARAM(px,py));
}
static void clickMenuRow(HWND hwnd,int row){
    menuTestClick(hwnd,MENU_MID,rowTop()+rowStep()*row+rowStep()/2);
}
static void checkLevelPages(HWND hwnd,HDC dc){
    CHECK(titleScreen && menuPage==ROOT_MENU && !strcmp(menuText(titleLevelsRow),"Campaign Levels"));
    CHECK(!strcmp(menuText(titleBonusRow),"Bonus Games") && !strcmp(menuText(loadRow()),"Load Game"));
    clickMenuRow(hwnd,titleLevelsRow);
    CHECK(menuPage==LEVELS && !menuRow && menuRows()==12);
    CHECK(!strcmp(menuText(0),"The Trade Federation Ship") && !strcmp(menuText(10),"The Final Battle"));
    CHECK(!strcmp(menuText(6),"Mos Espa Arena") && !strcmp(menuText(11),"Back"));
    drawMenu(hwnd,dc);
    for(int i=0;i<campaignCount;i++){
        clickMenuRow(hwnd,i);
        checkLaunch(campaignLevels[i],1,"");
    }
    clickMenuRow(hwnd,campaignCount);
    CHECK(menuPage==ROOT_MENU && menuRow==titleLevelsRow);
    cinemaKey(hwnd,VK_DOWN);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==BONUS_GAMES && !menuRow && menuRows()==11);
    CHECK(!customLevelName(4) && !customLevelReady(4));
    const char *const games[]={"Gungan battle","Canyon assault","Relay defence",
        "Podrace","Space battle","Tower defence","Hangar guns","Theed river run","Lost missions","Map editor","Back"};
    for(int i=0;i<menuRows();i++)CHECK(!strcmp(menuText(i),games[i]));
    drawMenu(hwnd,dc);
    for(int i=1;i<podRow;i++)if(customLevelReady(i+1)){
        clickMenuRow(hwnd,i);
        checkLaunch(customLevelName(i+1),0,"");
    }
    if(podRaceReady()){clickMenuRow(hwnd,podRow);checkLaunch("",0," --podrace");}
    if(spaceReady()){clickMenuRow(hwnd,spaceRow);checkLaunch("",0," --space --assault");}
    if(defenceReady(0)){clickMenuRow(hwnd,hangarRow);checkLaunch("",0," --hangar");}
    clickMenuRow(hwnd,riverRow);
    if(riverReady())checkLaunch("",0," --river");
    else CHECK(menuPage==BONUS_GAMES && menuNotice);
    cinemaKey(hwnd,VK_DOWN);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==LOST_MISSIONS && !menuRow && menuRows()==4);
    CHECK(!strcmp(menuText(0),"Swamp STAP") && !strcmp(menuText(1),"Across the river"));
    CHECK(!strcmp(menuText(2),"Obi-Wan's AAT") && !strcmp(menuText(3),"Back"));
    cinemaCapture="native/build/lost-missions.bmp";drawMenu(hwnd,dc);
    const char *const flags[]={" --stap"," --antitank"," --aat"};
    for(int i=0;i<3;i++){
        clickMenuRow(hwnd,i);
        if(lostReady(i+1))checkLaunch("",0,flags[i]);
        else CHECK(menuPage==LOST_MISSIONS && menuNotice && !testLaunch.level);
    }
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==BONUS_GAMES && menuRow==lostRow);
    clickMenuRow(hwnd,lostRow);
    clickMenuRow(hwnd,3);
    CHECK(menuPage==BONUS_GAMES && menuRow==lostRow);
    clickMenuRow(hwnd,editorRow);
    CHECK(openEditor && !testLaunch.level);
    openEditor=0;
    clickMenuRow(hwnd,defenceRow);
    CHECK(menuPage==DEFENCE_MAPS && !menuRow);
    if(defenceReady(1)){clickMenuRow(hwnd,0);checkLaunch("",0," --catwalks");}
    if(defenceReady(0)){clickMenuRow(hwnd,1);checkLaunch("",0," --defence");}
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==BONUS_GAMES && menuRow==defenceRow);
    clickMenuRow(hwnd,backRow);
    CHECK(menuPage==ROOT_MENU && menuRow==titleBonusRow);
    cinemaKey(hwnd,VK_UP);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==LEVELS && !menuRow);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==ROOT_MENU && menuRow==titleLevelsRow);
    cinemaKey(hwnd,VK_HOME);
    puts("Title: campaign and bonus lists, launches, tower defence and Back passed");
}
static void checkTitleInput(HWND hwnd,HDC dc){
    CHECK(titleScreen && menuPage==ROOT_MENU && !menuRow && !IsWindowVisible(hwnd));
    cinemaKey(hwnd,VK_UP);
    CHECK(menuRow==6 && !strcmp(menuText(menuRow),"Quit") && !menuSlide);
    cinemaKey(hwnd,VK_DOWN);
    CHECK(!menuRow && !menuSlide);
    cinemaKey(hwnd,VK_DOWN);
    CHECK(menuRow==1 && slideOffset(slideStart)==-rowStep() && slideOffset(slideStart+80)>-rowStep() &&
          slideOffset(slideStart+160)<0 && !slideOffset(slideStart+180));
    cinemaKey(hwnd,VK_UP);
    CHECK(!menuRow && slideOffset(slideStart)==rowStep());
    RECT old;
    CHECK(GetWindowRect(hwnd,&old));
    UINT flags=SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE;
    CHECK(SetWindowPos(hwnd,NULL,0,0,816,660,flags));
    menuTestClick(hwnd,950,345);
    CHECK(!menuRow && titleScreen && menuPage==ROOT_MENU);
    if(!hasSave){
        clickMenuRow(hwnd,titleLoadRow);
        CHECK(menuRow==titleLoadRow && menuNotice && !loadWait[0]);
        cinemaCapture="native/build/no-save.bmp";drawMenu(hwnd,dc);
    }
    clickMenuRow(hwnd,titleBonusRow);
    CHECK(menuPage==BONUS_GAMES && !menuRow);
    clickMenuRow(hwnd,backRow);
    CHECK(menuPage==ROOT_MENU && menuRow==titleBonusRow);
    CHECK(SetWindowPos(hwnd,NULL,0,0,old.right-old.left,old.bottom-old.top,flags));
    checkLevelPages(hwnd,dc);
    puts("Title slide, wrap, resized mouse targets and Back passed");
}

// Only in the hidden --test-menu fixture. Leave the save and character
// inventories byte-identical to the actual 100 ticks that will be saved.
static void checkInventoryInput(HWND hwnd,HDC dc){
    CHECK(!IsWindowVisible(hwnd) && !titleScreen && menuPage==ROOT_MENU && !playEdited);
    const char *rows[]={"Resume","Save Game","Load Game","Restart Level",
                        "Performance Test","Inventory","Main Menu"};
    CHECK(menuRows()==7 && !menuRow && rowTop()==252 && rowStep()==52);
    for(int i=0;i<menuRows();i++)CHECK(!strcmp(menuText(i),rows[i]));
    cinemaKey(hwnd,VK_UP);
    CHECK(menuRow==6 && !menuSlide);
    clickMenuRow(hwnd,6);
    checkLaunch("",1," --title");
    cinemaKey(hwnd,VK_DOWN);
    CHECK(!menuRow && menuPage==ROOT_MENU && !openEditor);
    puts("Pause: seven rows, wrap and Main Menu launch passed");
    NativeStatus players[4];
    memcpy(players,characterStatus,sizeof players);
    u8 flags[itemBytes];
    memcpy(flags,D_800B7D0C+itemOffset,itemBytes);
    int who=D_800B8894;
    memset(D_800B7D0C+itemOffset,0,itemBytes);
    for(int flag=ITEM_FIRST_FLAG;flag<=ITEM_LAST_FLAG;flag++)
        D_800B7D0C[flag>>3]|=1<<(flag&7);
    for(int i=0;i<inventoryRow();i++)cinemaKey(hwnd,VK_DOWN);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==INVENTORY_MENU && inventory.count==34 && !inventory.selected);
    for(int i=0;i<ITEM_COUNT;i++)CHECK(inventory.flags[i]==ITEM_FIRST_FLAG+i);
    cinemaKey(hwnd,VK_LEFT);
    CHECK(inventory.selected==3);
    cinemaKey(hwnd,VK_RIGHT);
    CHECK(!inventory.selected);
    menuTestClick(hwnd,BAG_X+BAG_SCALE*(BAG_LEFT+2*BAG_DX+12),BAG_SCALE*(BAG_TOP+BAG_DY+12));
    CHECK(inventory.selected==6 && inventory.flags[6]==57);
    cinemaCapture="native/build/inventory-full.bmp";drawMenu(hwnd,dc);
    cinemaKey(hwnd,VK_END);
    CHECK(inventory.selected==33 && inventory.first==20);
    cinemaKey(hwnd,VK_RIGHT);
    CHECK(inventory.selected==32);
    for(int i=0;i<8;i++)cinemaKey(hwnd,VK_UP);
    CHECK(!inventory.selected && !inventory.first);
    for(int i=0;i<8;i++)cinemaKey(hwnd,VK_DOWN);
    CHECK(inventory.selected==32 && inventory.first==20);
    menuTestClick(hwnd,300,624);
    CHECK(menuPage==ROOT_MENU && menuRow==inventoryRow());
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(!menuPage);
    switchPlayerInventory((who+1)%4);
    memset(D_800B7D0C+itemOffset,0,itemBytes);
    cinemaKey(hwnd,'I');
    CHECK(menuPage==INVENTORY_MENU && !inventory.count);
    cinemaCapture="native/build/inventory-empty.bmp";drawMenu(hwnd,dc);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(!menuPage);
    switchPlayerInventory(who);
    CHECK(carryingItem(51) && carryingItem(84));
    memcpy(characterStatus,players,sizeof players);
    memcpy(D_800B7D0C+itemOffset,flags,itemBytes);
    playEdited=1;
    cinemaKey(hwnd,VK_ESCAPE);cinemaKey(hwnd,VK_DOWN);cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==INVENTORY_MENU && !inventory.direct);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==ROOT_MENU && menuRow==1 && !strcmp(menuText(2),"End playtest"));
    playEdited=0;
    menuShow(ROOT_MENU);
    CHECK(ticks==100 && D_800B2F10==characterStatus+who);
    puts("Inventory: 34 slots, grid, paging, mouse, character switch, empty and playtest passed");
}
static void checkShipLog(HWND hwnd,HDC dc){
    if(!traceItems || !mission.logs)return;
    CHECK(saveTest==3 && !IsWindowVisible(hwnd) && !titleScreen && !device);
    CHECK(menuPage==INVENTORY_MENU && !inventory.direct && !inventory.logFocus);
    int enabled=menuEnabled,edited=playEdited,dirty=menuDirty;
    int selected=inventory.selected,first=inventory.first,n=mission.logs;
    unsigned frame=ticks;
    menuEnabled=1;
    menuTestClick(hwnd,300,210);
    CHECK(menuPage==SHIP_LOG && !logPage && shipLogEntry()==mission.log[n-1]);
    cinemaCapture="native/build/ship-log.bmp";
    drawMenu(hwnd,dc);
    CHECK(!cinemaCapture);
    cinemaKey(hwnd,VK_RIGHT);
    CHECK(logPage==(n>1));
    SendMessageA(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),0);
    CHECK(!logPage);
    if(n>1){
        menuTestClick(hwnd,426,525);
        CHECK(shipLogEntry()==mission.log[n-2]);
        menuTestClick(hwnd,174,525);
        CHECK(!logPage);
    }
    cinemaKey(hwnd,VK_END);
    CHECK(shipLogEntry()==mission.log[0]);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==INVENTORY_MENU && inventory.selected==selected && inventory.first==first);
    cinemaKey(hwnd,VK_HOME);
    cinemaKey(hwnd,VK_UP);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==SHIP_LOG && !logPage);
    menuTestClick(hwnd,300,624);
    CHECK(menuPage==INVENTORY_MENU && inventory.logFocus);
    cinemaKey(hwnd,VK_DOWN);
    cinemaKey(hwnd,VK_TAB);
    CHECK(menuPage==SHIP_LOG);
    cinemaKey(hwnd,VK_TAB);
    CHECK(menuPage==INVENTORY_MENU);
    // A playtest pause never opens the save slot.
    playEdited=1;
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==ROOT_MENU && menuRow==1);
    cinemaKey(hwnd,'J');
    CHECK(menuPage==SHIP_LOG);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==ROOT_MENU && menuRow==1);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==PLAYING);
    cinemaKey(hwnd,'J');
    CHECK(menuPage==SHIP_LOG && !logPage);
    SendMessageA(hwnd,WM_KEYDOWN,'J',1L<<30);
    CHECK(menuPage==SHIP_LOG);
    menuTestClick(hwnd,300,624);
    CHECK(menuPage==PLAYING && !mouse.left && !mouse.clicks && ticks==frame && mission.logs==n);
    playEdited=edited;
    menuShow(INVENTORY_MENU);
    inventory.selected=selected;inventory.first=first;
    menuEnabled=enabled;menuDirty=dirty;
    puts("Ship log: newest first, paging, inventory, pause and resume passed");
}
static void checkFreshTitle(HWND hwnd,HDC dc){
    CHECK(!IsWindowVisible(hwnd) && !ticks && !savePath[0] && !device && !restoring);
    CHECK(titleScreen && menuPage==ROOT_MENU && !menuRow && D_800B2F10->health==100);
    CampaignRating fresh=startRating(0,1);
    CHECK(!endingRating.next && !memcmp(&rating,&fresh,sizeof fresh));
    drawMenu(hwnd,dc);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(!titleScreen && !menuPage);
    advanceMoving();runTick(0,0,0);audioTick();
    CHECK(ticks==1 && !D_800B7818 && !D_8007A7A8->dead && D_800B6AD8==2);
    puts("Fresh FEDSHIP title and first tick passed");
}
static void checkRatingPage(HWND hwnd,HDC dc){
    CHECK(menuPage==RATING && hasResults() && titleScreen && !ticks);
    unsigned total=0;
    for(int i=0;i<campaignCount;i++)total+=endingRating.seconds[i];
    printf("Campaign rating %d seconds %u\n",finalRating(&endingRating),total);
    cinemaCapture="native/build/rating.bmp";
    drawMenu(hwnd,dc);
    CHECK(!cinemaCapture);
    SendMessageA(hwnd,WM_KEYDOWN,VK_RETURN,1L<<30);
    CHECK(menuPage==RATING);
    if(endingRating.first)SendMessageA(hwnd,WM_LBUTTONDOWN,0,0);
    else cinemaKey(hwnd,endingRating.loads?VK_ESCAPE:VK_RETURN);
    CHECK(menuPage==ROOT_MENU && !mouse.clicks && !mouse.left);
}
static void checkCinema(HWND hwnd,HDC dc,int ending){
    CHECK(!IsWindowVisible(hwnd) && titleScreen && !ticks && !savePath[0]);
    CHECK(!device && !restoring && D_800B2F10->health==100);
    if(ending){
        CHECK(menuPage==CREDITS && credits.ending);
        advanceCredits(credits.start+5000);
        CHECK(credits.position==320);
        drawMenu(hwnd,dc);
        if(endingRating.loads)cinemaKey(hwnd,VK_ESCAPE);
        else advanceCredits(credits.start+300000);
        if(endingRating.next)checkRatingPage(hwnd,dc);
        checkFreshTitle(hwnd,dc);
        puts("Credits returned to a fresh FEDSHIP title");
        return;
    }
    cinemaCapture="native/build/title.bmp";
    drawMenu(hwnd,dc);
    for(int i=0;i<moviesRow;i++)cinemaKey(hwnd,VK_DOWN);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==MOVIES && !menuRow && movieRows[0].id==11);
    cinemaCapture="native/build/movies.bmp";
    drawMenu(hwnd,dc);
    unsigned seen=0;
    for(int i=0;i<MOVIE_COUNT;i++){
        int id=movieRows[i].id;
        CHECK(menuRow==i && (unsigned)id<MOVIE_COUNT);
        if(movieRows[i].level)CHECK(levelMovie(movieRows[i].level)==id);
        seen|=1u<<id;
        if(!i){
            RECT r=menuBounds(hwnd);
            int x=r.left+MENU_MID*(r.right-r.left)/MENU_W;
            int y=r.top+(rowTop()+12)*(r.bottom-r.top)/MENU_HEIGHT;
            SendMessageA(hwnd,WM_LBUTTONDOWN,0,MAKELPARAM(x,y));
            cinemaCapture="native/build/reel.bmp";
        }else cinemaKey(hwnd,VK_RETURN);
        CHECK(openMovie==id);
        if(id==10)cinemaCapture="native/build/ending.bmp";
        int key=i%3==0?VK_SPACE:i%3==1?VK_RETURN:VK_ESCAPE;
        if(i<3)CHECK(PostMessageA(hwnd,WM_KEYDOWN,key,0));
        else CHECK(PostMessageA(hwnd,i%2?WM_LBUTTONDOWN:WM_RBUTTONDOWN,0,0));
        CHECK(menuPlayMovie(hwnd,dc)==2 && !moviePlaying && !cinemaCapture);
        CHECK(menuPage==MOVIES && menuRow==i && openMovie<0 && !menuNotice);
        CHECK(!mouse.left && !mouse.clicks && !mouse.right && !mouse.guard && !ticks);
        if(i<3){
            CHECK(movieHeld[key]);
            SendMessageA(hwnd,WM_KEYDOWN,key,1L<<30);
            CHECK(movieHeld[key] && menuPage==MOVIES && openMovie<0);
            SendMessageA(hwnd,WM_KEYUP,key,0);
            CHECK(!movieHeld[key]);
        }
        cinemaKey(hwnd,VK_DOWN);
    }
    CHECK(seen==(1u<<MOVIE_COUNT)-1 && menuRow==MOVIE_COUNT);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==ROOT_MENU && menuRow==moviesRow && !strcmp(menuText(menuRow),"Movies"));
    cinemaKey(hwnd,VK_DOWN);cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==CREDITS && !credits.ending && credits.first==11 && credits.end==357);
    advanceCredits(credits.start+5000);
    cinemaCapture="native/build/credits.bmp";
    drawMenu(hwnd,dc);
    advanceCredits(credits.start+60000);
    cinemaKey(hwnd,VK_SPACE);
    advanceCredits(credits.start+90000);
    CHECK(credits.paused && credits.position==3840);
    cinemaCapture="native/build/cast.bmp";
    drawMenu(hwnd,dc);
    cinemaKey(hwnd,VK_SPACE);
    CHECK(!credits.paused);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==ROOT_MENU && menuRow==creditsRow && !strcmp(menuText(menuRow),"Credits") && !ticks && titleScreen);
    unsigned full=statusCreditBytes;
    statusCreditBytes=full-1;
    cinemaKey(hwnd,VK_RETURN);
    CHECK(menuPage==ROOT_MENU && menuNotice);
    statusCreditBytes=full;
    // Close while playing: the outer message loop must also see the quit.
    CHECK(PostMessageA(hwnd,WM_CLOSE,0,0));
    CHECK(playMovie(hwnd,dc,10)==-1 && !moviePlaying);
    MSG quit;
    CHECK(PeekMessageA(&quit,NULL,WM_QUIT,WM_QUIT,PM_REMOVE) && quit.message==WM_QUIT);
    puts("Movie menu, input release, credits and close passed");
}
