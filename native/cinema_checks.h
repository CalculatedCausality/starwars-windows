// Use a hidden game window and messages addressed only to that window.
// The campaign handoff checks the credits, results, title and fresh first tick.
static void cinemaKey(HWND hwnd,int key){
    SendMessageA(hwnd,WM_KEYDOWN,key,0);
    SendMessageA(hwnd,WM_KEYUP,key,0);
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
    for(int i=0;i<3;i++)cinemaKey(hwnd,VK_DOWN);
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
            int x=r.left+900*(r.right-r.left)/MENU_W;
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
    CHECK(menuPage==ROOT_MENU && menuRow==3);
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
    CHECK(menuPage==ROOT_MENU && menuRow==4 && !ticks && titleScreen);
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
