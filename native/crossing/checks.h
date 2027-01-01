#ifndef NATIVE_RIVER_CHECKS_H
#define NATIVE_RIVER_CHECKS_H

/* All routes use normal window messages, physics, camera and HUD. */
static void riverCapture(HWND hwnd,HDC dc,const char *name){
    const RiverRun *r=&river.run;
    char path[96];
    snprintf(path,sizeof path,"native/build/river-%s.bmp",name);
    printf("GARDEN river %s tick %u time %u feet %.2f %.2f %.2f phase %d pose %d\n",
           name,r->tick,r->time,r->feet.x,r->feet.y,r->feet.z,r->phase,riverFrame(r,0));
    riverDraw(hwnd);
    captureTo(path,1280,720);
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
}
static void riverInput(HWND hwnd,int dx,int dy,int jump){
    int keys[]={'A','D','W'},down[]={dx<0,dx>0,dy};
    for(int i=0;i<3;i++)if(river.input.held[keys[i]]!=down[i])
        SendMessageA(hwnd,down[i]?WM_KEYDOWN:WM_KEYUP,keys[i],0);
    if(jump)tdPress(hwnd,VK_SPACE);
    riverTick();
    RiverRun *r=&river.run;
    printf("Input %u %d %d %d -> %.2f %.2f %.2f %d\n",r->tick,dx,dy,jump,
           r->feet.x,r->feet.y,r->feet.z,r->grounded);
}
static void riverRoute(HWND hwnd,HDC dc,int side){
    RiverRun *r=&river.run;
    const float x[]={0,side*3,-2.5f,.25f,1.85f,side*3.15f,side*2.65f,-1,.68f,0};
    const float turn[]={16,36,56,71,87,107,120,136,152,1000};
    const float leap[]={7.5f,27.5f,47.5f,58,66.5f,78.5f,99.5f,111.5f,131.5f,143.5f,1000};
    int i=0,j=0;
    for(int t=0;t<820 && r->phase==RIVER_PLAY;t++){
        float y=r->feet.y;
        if(y>=turn[i])i++;
        /* Take the right-hand arches three ticks later. The eighth leap
           lands with just the toes on the terrace at the end of the fork. */
        float late=side>0 && j!=3?3*.23f:0;
        int jump=y>=leap[j]+late;
        if(jump)j++;
        float delta=x[i]-r->feet.x;
        riverInput(hwnd,(delta>.24f)-(delta<-.24f),1,jump);
        if(side<0){
            if(riverAge(r,0)==-8)riverCapture(hwnd,dc,"incoming");
            if(riverAge(r,0)==3)riverCapture(hwnd,dc,"impact");
            if(riverAge(r,0)==22)riverCapture(hwnd,dc,"jump");
            if(y<20 && r->feet.y>=20)riverCapture(hwnd,dc,"fork");
            if(y<69 && r->feet.y>=69)riverCapture(hwnd,dc,"bend");
            if(y<155 && r->feet.y>=155)riverCapture(hwnd,dc,"gate");
        }else{
            if(y<103 && r->feet.y>=103)riverCapture(hwnd,dc,"right");
            if(y<120 && r->feet.y>=120)CHECK(r->grounded && r->feet.z==0);
        }
    }
    CHECK(r->phase==RIVER_WON && r->bank==4 && j==10 && !r->falls && !river.input.held['W']);
    for(int k=0;k<RIVER_SPANS;k++)CHECK(r->fired[k]);
    printf("River %s route complete in %u ticks\n",side<0?"left":"right",r->time);
}
static void riverChecks(HWND hwnd,HDC dc){
    RiverRun *r=&river.run;
    CHECK(!IsWindowVisible(hwnd) && terrainDraw.texture && trackByTile[7]);
    CHECK(riverPose[0].end-riverPose[0].first==232*3);
    CHECK(riverDeck(0,0,7)==1 && riverDeck(60,0,7)<-4 && riverDeck(60,0,5)>.5f);
    CHECK(riverDeck(RIVER_FRAMES,0,5)<RIVER_WATER);
    for(int i=0;i<RIVER_SPANS;i++){
        RiverGun g=riverAim(riverSpans+i);
        SpaceVec shot=spaceSub(g.hit,g.muzzle);
        CHECK(spaceLength(shot)>2 && spaceDot(sfUnit(shot),spaceForward(g.bearing,g.elevation))>.9999f);
    }
    printf("Theed river run GARDEN.LVL %08x, %u bridge vertices\n",levelHash,riverPose[RIVER_FRAMES-1].end);
    for(int t=0;t<35;t++)riverInput(hwnd,0,0,0);
    CHECK(!r->time && !r->fired[0]);
    riverCapture(hwnd,dc,"start");
    tdPress(hwnd,VK_ESCAPE);
    CHECK(river.paused && riverOptions()==3 && riverChoice(1)==RIVER_RESTART);
    tdPress(hwnd,VK_ESCAPE);
    for(int t=0;t<180 && !riverMenu();t++){
        riverInput(hwnd,0,r->feet.y<8.7f,0);
        if(riverAge(r,0)<0)CHECK(!riverFrame(r,0));
        if(riverAge(r,0)==1)CHECK(riverFrame(r,0)==1 && !riverFrame(r,1));
        if(riverAge(r,0)==37)riverCapture(hwnd,dc,"crumble");
        if(r->phase==RIVER_PLAY && r->feet.z < -3 && r->feet.z-r->velocity.z>=-3)
            riverCapture(hwnd,dc,"fall");
        if(r->phase==RIVER_SPLASH && r->splash==5){
            CHECK(stepRings[2].life && stepDrops[31].time);
            riverCapture(hwnd,dc,"splash");
        }
    }
    CHECK(r->phase==RIVER_LOST && r->falls==1 && riverChoice(0)==RIVER_RESTART);
    riverCapture(hwnd,dc,"lost");
    tdPress(hwnd,VK_RETURN);
    CHECK(r->phase==RIVER_PLAY && !r->tick && !r->falls);
    for(int t=0;t<130 && !riverMenu();t++)riverInput(hwnd,0,1,0);
    CHECK(r->phase==RIVER_LOST && r->feet.y<16 && !r->bank);
    tdPress(hwnd,VK_RETURN);
    riverRoute(hwnd,dc,-1);
    riverCapture(hwnd,dc,"finish");
    tdPress(hwnd,VK_RETURN);
    riverRoute(hwnd,dc,1);
    tdPress(hwnd,VK_RETURN);
    CHECK(!r->bank && !r->time && !r->falls);
    /* Jump the first arch, take the left branch, then run into a hole. */
    int leaps=0;
    for(int t=0;t<330 && !riverMenu();t++){
        int jump=leaps<2 && r->feet.y>=7.5f+20*leaps;
        leaps+=jump;
        riverInput(hwnd,r->feet.y>=16 && r->feet.x> -2.76f?-1:0,1,jump);
    }
    CHECK(r->phase==RIVER_LOST && r->bank==2 && riverChoice(0)==RIVER_RETRY);
    unsigned time=r->time;
    tdPress(hwnd,VK_RETURN);
    CHECK(!riverMenu() && r->phase==RIVER_PLAY && r->feet.y==39 && r->falls==1 && r->time==time);
    riverInput(hwnd,1,1,0);
    SendMessageA(hwnd,WM_KILLFOCUS,0,0);
    riverTick();
    CHECK(river.paused && r->tick==1 && !river.input.held['D'] && !river.input.held['W']);
    riverCapture(hwnd,dc,"pause");
    tdClick(hwnd,640,tdOptionY(0));
    CHECK(!riverMenu());
    tdPress(hwnd,VK_ESCAPE);tdPress(hwnd,VK_UP);tdPress(hwnd,VK_RETURN);
    CHECK(river.input.leave && (!speechFile || (startsAudio[FX_BUS] && startsAudio[MUSIC_BUS])));
    puts("River: both routes, collapse, fall, retry, pause and exit passed");
}
#endif
