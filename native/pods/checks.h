#ifndef NATIVE_POD_CHECKS_H
#define NATIVE_POD_CHECKS_H

/* Hidden Windows check: the same key messages and controls as the live
   driver. A slow 300 ms steering correction is sufficient to win. */
static void podCheckFrame(HDC dc,const char *path){
    podDraw(1280,720);
    captureTo(path,1280,720);
    CHECK(SwapBuffers(dc));
}
static void podChecks(HWND hwnd,HDC dc){
    CHECK(!IsWindowVisible(hwnd) && !device && !recording && !savePath[0]);
    PodRace *r=&circuit.race;
    Pod *p=r->pod;
    CHECK(r->phase==POD_GRID && r->tick==-POD_COUNTDOWN);
    podCheckFrame(dc,"native/build/pod-grid.bmp");
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(r->phase==POD_PAUSE);
    podAdvance((PodInput){1,1,0,1});
    CHECK(r->tick==-POD_COUNTDOWN);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(r->phase==POD_GRID);
    SendMessageA(hwnd,WM_KEYDOWN,VK_UP,0);
    SendMessageA(hwnd,WM_KEYDOWN,VK_RIGHT,0);
    for(int i=0;i<POD_COUNTDOWN+24;i++)podAdvance(podControlsNow());
    CHECK(r->phase==POD_RUN && p->speed>40 && p->side>-780);
    SendMessageA(hwnd,WM_KEYUP,VK_UP,0);
    SendMessageA(hwnd,WM_KEYDOWN,VK_DOWN,0);
    float speed=p->speed;
    podAdvance(podControlsNow());
    CHECK(p->speed==speed-6);
    /* Rear contact prolongs braking from the second row. Require a stop
       within 1.5 seconds, then no forward motion through further contact. */
    for(int i=1;i<3*POD_HZ/2 && p->speed;i++)podAdvance(podControlsNow());
    CHECK(!p->speed);
    float stopped=p->distance;
    for(int i=0;i<POD_HZ;i++){
        podAdvance(podControlsNow());
        CHECK(!p->speed && p->distance==stopped);
    }
    SendMessageA(hwnd,WM_KILLFOCUS,0,0);
    CHECK(r->phase==POD_PAUSE);
    podCheckFrame(dc,"native/build/pod-pause.bmp");
    int y=(79+24-5)*720/240;
    SendMessageA(hwnd,WM_LBUTTONDOWN,0,MAKELPARAM(640,y));
    CHECK(r->phase==POD_GRID && r->tick==-POD_COUNTDOWN && p->side==-780);
    CHECK(!podControlsNow().steer && !podControlsNow().brake);
    SendMessageA(hwnd,WM_KEYDOWN,'W',0);
    SendMessageA(hwnd,WM_KEYDOWN,VK_SPACE,0);
    int boost=0,cooling=0,behind=0;
    while(r->phase!=POD_RESULT){
        CHECK(r->tick<6000);
        if(r->tick>=0 && r->tick%9==0){
            float side=p->side+6*p->speed*p->yaw;
            SendMessageA(hwnd,side>340?WM_KEYDOWN:WM_KEYUP,'A',0);
            SendMessageA(hwnd,side< -340?WM_KEYDOWN:WM_KEYUP,'D',0);
        }
        podAdvance(podControlsNow());
        boost+=p->boosting;cooling+=p->hot;behind+=podRank(r,0)>1;
        if(r->tick==27)podCheckFrame(dc,"native/build/pod-straight.bmp");
        if(r->tick==137)podCheckFrame(dc,"native/build/pod-bend.bmp");
        if(r->tick==320)podCheckFrame(dc,"native/build/pod-canyon.bmp");
        if(r->tick==755)podCheckFrame(dc,"native/build/pod-return.bmp");
        if(r->tick>0 && r->tick%45==0){
            podDraw(1280,720);CHECK(SwapBuffers(dc));
        }
    }
    CHECK(boost && cooling && behind && p->laps==POD_LAPS && p->place==1);
    CHECK(p->split[0]>0 && p->split[0]<p->split[1] && p->split[1]<p->split[2] && p->split[2]==r->tick);
    for(int i=1;i<POD_COUNT;i++)CHECK(r->pod[i].laps==2 && r->pod[i].distance<p->distance);
    podCheckFrame(dc,"native/build/pod-result.bmp");
    if(speechFile)CHECK(audible[MUSIC_BUS] && audible[FX_BUS] && !startsAudio[SPEECH_BUS]);
    printf("Podrace keys: %d boost, %d hot, %d behind, %d rivals, place %d\n",
           boost,cooling,behind,POD_COUNT-1,p->place);
    cinemaKey(hwnd,VK_UP);cinemaKey(hwnd,VK_RETURN);
    CHECK(r->phase==POD_GRID && !r->finished && !p->laps && !p->speed && !p->heat);
    cinemaKey(hwnd,VK_ESCAPE);cinemaKey(hwnd,VK_UP);cinemaKey(hwnd,VK_RETURN);
    CHECK(circuit.input.leave && !savePath[0] && !recording);
    puts("Podrace controls, pause, restart, finish and exit passed");
}
#endif
