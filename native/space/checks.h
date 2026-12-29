#ifndef NATIVE_SPACE_CHECKS_H
#define NATIVE_SPACE_CHECKS_H

/* Exercise the viewer's actual window procedure without moving the desktop
   pointer. The test host always binds to 127.0.0.1, never an adapter. */
static void spaceFrame(HDC dc,const char *name){
    char path[80];
    snprintf(path,sizeof path,"native/build/space-%s.bmp",name);
    spaceDraw(1280,720);
    captureTo(path,1280,720);
    CHECK(SwapBuffers(dc));
}
/* The preview clears the orbit's depth buffer. Only the rotating hull
   writes depth, so we can check its silhouette separately from the text. */
static void spaceCheckHangar(void){
    static float depth[427*240];
    unsigned start=sortie.preview;
    for(int width=320;width<=427;width+=107){
        for(sortie.preview=0;sortie.preview<900;sortie.preview+=75){
            spaceDraw(width,240);
            glReadPixels(0,0,width,240,GL_DEPTH_COMPONENT,GL_FLOAT,depth);
            int area=0;
            for(int i=0;i<width*240;i++)if(depth[i]<1){
                int x=i%width,y=239-i/width;
                CHECK(x>165 && x<width-8 && y>=10 && y<156);
                area++;
            }
            CHECK(area>100);
        }
    }
    sortie.preview=start;
}
static void spaceClick(HWND hwnd,int row){
    CHECK(row>=0 && row<spaceRows());
    int x=spaceRowX(hudWidth(1280,720))+35,y=spaceRowY(row)-6;
    SendMessageA(hwnd,WM_LBUTTONDOWN,0,MAKELPARAM(x*3,y*3));
    SendMessageA(hwnd,WM_LBUTTONUP,0,MAKELPARAM(x*3,y*3));
}
static void spaceSoloCheck(HWND hwnd,HDC dc,int team){
    SpaceMatch *m=&sortie.match;
    SpaceShip *p=m->ship+team;
    CHECK(sortie.page==SB_SETUP);
    if(team){
        cinemaKey(hwnd,VK_HOME);cinemaKey(hwnd,VK_RIGHT);
        cinemaKey(hwnd,VK_DOWN);cinemaKey(hwnd,VK_LEFT);
        spaceFrame(dc,"droid");
    }
    spaceCheckHangar();
    spaceClick(hwnd,SB_START);
    CHECK(sortie.page==SB_FLIGHT && sortie.seat==team && m->map==team && !m->tick);
    spaceFrame(dc,team?"field":"launch");
    SendMessageA(hwnd,WM_KEYDOWN,'W',0);
    SendMessageA(hwnd,WM_KEYDOWN,VK_RIGHT,0);
    SendMessageA(hwnd,WM_KEYDOWN,VK_UP,0);
    SendMessageA(hwnd,WM_KEYDOWN,VK_SPACE,0);
    SendMessageA(hwnd,WM_LBUTTONDOWN,0,0);
    SendMessageA(hwnd,WM_LBUTTONUP,0,0);
    SendMessageA(hwnd,WM_RBUTTONDOWN,0,0);
    SpaceInput in=spaceControlsNow(hwnd);
    CHECK(in.turn==100 && in.climb==100 && in.throttle==100 &&
          in.buttons==(SPACE_BOOST|SPACE_MISSILE|SPACE_FIRE));
    spaceTick(in);
    CHECK(p->laser && p->boost && p->bank>0 && p->pitch>0 && p->speed>4);
    CHECK(!(spaceControlsNow(hwnd).buttons&SPACE_FIRE));
    SendMessageA(hwnd,WM_KILLFOCUS,0,0);
    CHECK(sortie.page==SB_MENU && !spaceControlsNow(hwnd).buttons);
    spaceTick(in);
    CHECK(m->tick==1);
    if(!team)spaceFrame(dc,"pause");
    cinemaKey(hwnd,VK_ESCAPE);
    in=spaceControlAxes(-11,5);
    CHECK(sortie.page==SB_FLIGHT && in.turn==-44 && in.climb==-20 && !in.buttons);
    cinemaKey(hwnd,VK_ESCAPE);spaceClick(hwnd,1);
    CHECK(sortie.page==SB_FLIGHT && !m->tick && !p->laser && !p->boost);
    int deaths=0,respawns=0,missile=0,lasers=0;
    while(sortie.page==SB_FLIGHT){
        CHECK(m->tick<12000);
        int previous=p->hp;
        spaceTick(spaceBot(m,team));
        if(p->laser==5)lasers++;
        if(p->missile==SPACE_RELOAD && p->hp)missile++;
        if(!team && m->tick==110)spaceFrame(dc,"battle");
        if(previous && !p->hp){
            CHECK(p->respawn==SPACE_RESPAWN);
            if(!team && !deaths)spaceFrame(dc,"loss");
            deaths++;
        }
        if(!previous && p->hp){
            CHECK(p->hp==100 && p->shield==SPACE_SHIELD && !p->respawn);
            respawns++;
        }
        if(!team && m->tick==350){
            SendMessageA(hwnd,WM_KEYDOWN,VK_TAB,0);
            spaceFrame(dc,"scores");
            SendMessageA(hwnd,WM_KEYUP,VK_TAB,0);
        }
    }
    CHECK(sortie.page==SB_RESULTS && m->winner>=0 && (!m->tickets[0] || !m->tickets[1]));
    CHECK(deaths && deaths==p->deaths && respawns && lasers && missile);
    for(int side=0;side<2;side++){
        int losses=0;
        for(int i=side;i<SPACE_SEATS;i+=2)losses+=m->ship[i].deaths;
        CHECK(m->tickets[side]==max(0,SPACE_LIVES-losses));
    }
    printf("Space solo %d: tick %d, deaths %d, respawns %d, lasers %d, missiles %d, tickets %d:%d\n",
           team,m->tick,deaths,respawns,lasers,missile,m->tickets[0],m->tickets[1]);
    if(team)spaceFrame(dc,"result");
    cinemaKey(hwnd,VK_RETURN);
    CHECK(sortie.page==SB_FLIGHT && !m->tick && p->hp==100 && !p->deaths);
    cinemaKey(hwnd,VK_ESCAPE);cinemaKey(hwnd,VK_END);cinemaKey(hwnd,VK_RETURN);
    CHECK(sortie.page==SB_SETUP);
}
static void spaceLanCheck(HWND hwnd,HDC dc){
    static SpaceLan peer;
    SpaceMatch remote={0},*m=&sortie.match;
    SpaceInput stick={-100,75,100,SPACE_FIRE|SPACE_BOOST};
    char error[96];
    spaceClick(hwnd,SB_CREATE);
    CHECK(sortie.role==SB_HOST && sortie.page==SB_WAIT && sortie.seat==1);
    CHECK(!strcmp(sortie.net.address,"127.0.0.1"));
    CHECK(spaceJoin(&peer,sortie.net.address,0,error));
    for(int i=0;i<300 && !sortie.orders[0].buttons;i++){
        spaceTick((SpaceInput){0});
        CHECK(spaceClientPoll(&peer,&remote,stick,1,error));
    }
    CHECK(peer.seat==0 && m->humans==3 && !m->tick && !remote.tick);
    CHECK(!memcmp(sortie.orders,&stick,sizeof stick));
    spaceFrame(dc,"host");
    cinemaKey(hwnd,VK_RETURN);
    spaceTick((SpaceInput){0});
    CHECK(m->tick==1 && m->ship[0].boost && m->ship[0].laser && m->ship[0].pitch>0);
    cinemaKey(hwnd,VK_ESCAPE);
    spaceTick((SpaceInput){0});
    CHECK(sortie.page==SB_MENU && m->tick==2);
    cinemaKey(hwnd,VK_ESCAPE);
    for(int i=0;i<12000 && (m->winner<0 || remote.tick!=m->tick);i++){
        spaceTick(spaceBot(m,1));
        CHECK(spaceClientPoll(&peer,&remote,spaceBot(&remote,0),1,error));
    }
    CHECK(sortie.page==SB_RESULTS && remote.winner>=0 && !memcmp(m,&remote,sizeof remote));
    printf("Space LAN host and guest agreed at tick %d, tickets %d:%d\n",
           m->tick,m->tickets[0],m->tickets[1]);
    cinemaKey(hwnd,VK_RETURN);
    CHECK(sortie.page==SB_WAIT && !m->tick);
    spaceClose(&peer);
    for(int i=0;i<200 && m->humans!=2;i++)spaceTick((SpaceInput){0});
    CHECK(m->humans==2 && !sortie.orders[0].buttons);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(sortie.page==SB_SETUP && !sortie.net.started);

    /* Reverse roles. Type through Win32; join a match already in flight.
       Confirm a guest's simulation cannot run ahead of the host. */
    spaceClick(hwnd,SB_CONNECT);
    cinemaKey(hwnd,'9');cinemaKey(hwnd,VK_RETURN);
    CHECK(sortie.page==SB_ADDRESS && *sortie.error && !sortie.net.started);
    cinemaKey(hwnd,VK_DELETE);
    for(const char *s="127.0.0.11";*s;s++)cinemaKey(hwnd,*s=='.'?VK_OEM_PERIOD:*s);
    cinemaKey(hwnd,VK_BACK);
    CHECK(!strcmp(sortie.address,"127.0.0.1"));
    spaceFrame(dc,"join");
    spaceReset(&remote,0);
    SpaceInput orders[SPACE_SEATS]={0};
    for(int i=0;i<75;i++)spaceStep(&remote,orders);
    CHECK(spaceHost(&peer,0,1,error));
    cinemaKey(hwnd,VK_RETURN);
    CHECK(sortie.page==SB_WAIT && sortie.role==SB_GUEST);
    for(int i=0;i<300 && !orders[1].buttons;i++){
        CHECK(spaceServerPoll(&peer,&remote,orders,1,error));
        spaceTick(stick);
    }
    CHECK(sortie.page==SB_FLIGHT && sortie.seat==1 && remote.humans==3);
    CHECK(!memcmp(orders+1,&stick,sizeof stick) && !memcmp(&remote,m,sizeof remote));
    for(int i=0;i<5;i++)spaceTick(stick);
    CHECK(m->tick==75);
    spaceClose(&peer);
    for(int i=0;i<300 && sortie.net.started;i++)spaceTick(stick);
    CHECK(!sortie.net.started && sortie.page==SB_SETUP && *sortie.error);
    puts("Space LAN lobby, guest controls, rematch, disconnect and late join passed");
}
static void spaceChecks(HWND hwnd,HDC dc){
    CHECK(!IsWindowVisible(hwnd) && !device && !recording && !savePath[0]);
    spaceFrame(dc,"hangar");
    spaceSoloCheck(hwnd,dc,0);
    spaceSoloCheck(hwnd,dc,1);
    spaceLanCheck(hwnd,dc);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(sortie.leave && !recording && !savePath[0] && !ticks);
    if(discImage)CHECK(audible[FX_BUS] && audible[MUSIC_BUS] && !startsAudio[SPEECH_BUS]);
    puts("Space controls, both teams, respawns, scores and exit passed");
}
#endif
