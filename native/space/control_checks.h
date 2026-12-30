#ifndef NATIVE_SPACE_CONTROL_CHECKS_H
#define NATIVE_SPACE_CONTROL_CHECKS_H

static void controlFrame(HDC dc,const char *name){
    const SpaceMatch *m=&sortie.match;
    const SpaceSystem *s=m->system[1];
    printf("%s: tick %d hull %d guns %d/%d screen %d reactor %d escape %d aftermath %d\n",
           name,m->tick,m->ship[0].hp,s[SPACE_PORT].hp,s[SPACE_STARBOARD].hp,
           s[SPACE_SCREEN].hp,s[SPACE_REACTOR].hp,m->breach[1],sortie.aftermath);
    spaceFrame(dc,name);
}

static void controlKeys(HWND hwnd,int key,int ticks){
    if(key)SendMessageA(hwnd,WM_KEYDOWN,key,0);
    for(int i=0;i<ticks;i++)spaceTick(spaceControlsNow(hwnd));
    if(key)SendMessageA(hwnd,WM_KEYUP,key,0);
}

static void controlChecks(HWND hwnd,HDC dc){
    SpaceMatch *m=&sortie.match;
    const SpaceSystem *s=m->system[1];
    CHECK(sortie.page==SB_FLIGHT && !sortie.seat && !sortie.net.started && !m->tick);
    /* A straight, unarmed pass must be vulnerable to both batteries. */
    controlKeys(hwnd,'S',300);
    CHECK(sortie.page==SB_RESULTS && m->winner==1 && !m->ship[0].hp);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(sortie.page==SB_FLIGHT && !m->tick && m->ship[0].hp==100);
    cinemaKey(hwnd,VK_ESCAPE);
    controlKeys(hwnd,0,3);
    CHECK(sortie.page==SB_MENU && !m->tick);
    cinemaKey(hwnd,VK_ESCAPE);

    /* Coast in at low throttle. Turn across the bow, then come back
       four key frames to line up through the open hangar. */
    SendMessageA(hwnd,WM_KEYDOWN,'S',0);
    SendMessageA(hwnd,WM_KEYDOWN,VK_CONTROL,0);
    controlKeys(hwnd,0,85);
    CHECK(s[SPACE_PORT].hp && s[SPACE_PORT].hp<60 && s[SPACE_SCREEN].hp);
    controlFrame(dc,"control-approach");
    controlKeys(hwnd,0,25);
    CHECK(!s[SPACE_PORT].hp && s[SPACE_STARBOARD].hp && s[SPACE_SCREEN].hp);
    controlFrame(dc,"control-port");
    controlKeys(hwnd,VK_RIGHT,6);
    controlKeys(hwnd,0,54);
    SendMessageA(hwnd,WM_KEYUP,VK_CONTROL,0);
    CHECK(!s[SPACE_STARBOARD].hp && !s[SPACE_SCREEN].hp && s[SPACE_REACTOR].hp==100);
    controlFrame(dc,"control-open");
    controlKeys(hwnd,VK_LEFT,4);
    controlKeys(hwnd,0,94);
    controlKeys(hwnd,VK_CONTROL,15);
    CHECK(s[SPACE_REACTOR].hp>0 && s[SPACE_REACTOR].hp<100);
    controlFrame(dc,"control-reactor");
    controlKeys(hwnd,VK_CONTROL,20);
    CHECK(m->breach[1] && !s[SPACE_REACTOR].hp && m->winner<0);
    controlFrame(dc,"control-breach");
    controlKeys(hwnd,VK_RIGHT,60);
    SendMessageA(hwnd,WM_KEYUP,'S',0);
    controlKeys(hwnd,VK_SPACE,24);
    CHECK(m->winner<0 && m->ship[0].boost);
    controlFrame(dc,"control-escape");
    for(int i=0;i<210 && sortie.page==SB_FLIGHT;i++)controlKeys(hwnd,'W',1);
    CHECK(m->winner==0 && sortie.page==SB_RESULTS && sortie.aftermath==SPACE_BREAKUP);
    controlKeys(hwnd,0,36);
    controlFrame(dc,"control-breakup");
    controlKeys(hwnd,0,SPACE_BREAKUP-36);
    CHECK(!sortie.aftermath && !sortie.leave);
    controlFrame(dc,"control-results");
    cinemaKey(hwnd,VK_DOWN);cinemaKey(hwnd,VK_RETURN);
    CHECK(sortie.leave && !sortie.net.started);
    /* Simulate a second invocation to check the other return path. */
    sortie.leave=0;
    spaceNewRound();
    cinemaKey(hwnd,VK_ESCAPE);cinemaKey(hwnd,VK_END);cinemaKey(hwnd,VK_RETURN);
    CHECK(sortie.leave && sortie.page==SB_MENU && !sortie.net.started);
    printf("Control ship: defeat, retry, guns, reactor, escape, breakup and both story exits OK\n");
}
#endif
