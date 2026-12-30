#ifndef NATIVE_SPACE_CHECKS_H
#define NATIVE_SPACE_CHECKS_H
#ifndef __EMSCRIPTEN__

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
    CHECK(!sortie.aftermath && spaceWreck(m)<0);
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
#include "modal_checks.h"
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
    spaceModalChecks(hwnd);
    cinemaKey(hwnd,VK_ESCAPE);
    spaceTick((SpaceInput){0});
    CHECK(sortie.page==SB_MENU && m->tick==5);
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
    spaceModalChecks(hwnd);
    spaceClose(&peer);
    for(int i=0;i<300 && sortie.net.started;i++)spaceTick(stick);
    CHECK(!sortie.net.started && sortie.page==SB_SETUP && *sortie.error);
    puts("Space LAN lobby, guest controls, rematch, disconnect and late join passed");
}
/* Naboo orbit has no rocks and the stars and blasts never write depth.
   Require moving, opaque pieces of the actual ship after the flash. */
static void spaceCheckWreckage(int base){
    enum { W=320,H=240 };
    static float depth[W*H];
    static unsigned char intact[W*H];
    CHECK(!sortie.match.map && sortie.aftermath==SPACE_BREAKUP);
    int pieces=0;
    for(int j=0;j<CA_PIECES;j++)if(glIsList(caLists+4+base*CA_PIECES+j))pieces++;
    CHECK(pieces>=CA_SECTORS);
    for(int pass=0;pass<2;pass++){
        sortie.aftermath=SPACE_BREAKUP-(pass?62:0);
        spaceDraw(W,H);
        glReadPixels(0,0,W,H,GL_DEPTH_COMPONENT,GL_FLOAT,depth);
        int visible=0,clear=0,spread=0;
        for(int i=0;i<W*H;i++){
            int solid=depth[i]<1;
            visible+=solid;
            if(!pass)intact[i]=solid;
            else{
                clear+=intact[i] && !solid;
                spread+=!intact[i] && solid;
            }
        }
        CHECK(visible>500 && (!pass || (clear>250 && spread>250)));
    }
    sortie.aftermath=SPACE_BREAKUP;
}
static void spaceBreakupCheck(HWND hwnd,HDC dc,int team){
    SpaceMatch final=sortie.match;
    int base=spaceWreck(&final);
    CHECK(sortie.aftermath==SPACE_BREAKUP && base>=0 && base!=final.winner);
    spaceCheckWreckage(base);
    /* An attrition victory during evacuation leaves the hull intact. */
    SpaceMatch attrition=final;
    attrition.breach[base]=1;
    CHECK(spaceWreck(&attrition)<0);
    if(!team){
        for(int i=0;i<SPACE_BREAKUP;i++){
            if(i==0)spaceFrame(dc,"breaking");
            if(i==23)spaceFrame(dc,"blast");
            if(i==47)spaceFrame(dc,"fragments");
            if(i==70)spaceFrame(dc,"wreckage");
            spaceTick((SpaceInput){0});
            CHECK(sortie.aftermath==SPACE_BREAKUP-i-1);
        }
        spaceFrame(dc,"raid-score");
    }else{
        cinemaKey(hwnd,VK_DOWN);
        CHECK(!sortie.row && sortie.aftermath==SPACE_BREAKUP);
        const int skip[]={VK_ESCAPE,VK_SPACE,VK_RETURN};
        for(unsigned i=0;i<sizeof skip/sizeof *skip;i++){
            sortie.aftermath=SPACE_BREAKUP;
            cinemaKey(hwnd,skip[i]);
            CHECK(!sortie.aftermath && !sortie.row && sortie.page==SB_RESULTS);
        }
        sortie.aftermath=SPACE_BREAKUP;
        spaceClick(hwnd,0);
    }
    CHECK(!sortie.aftermath && sortie.page==SB_RESULTS && !memcmp(&final,&sortie.match,sizeof final));
}
static void spaceWalkCheck(HWND hwnd){
    SpaceShip *p=sortie.match.ship+sortie.seat;
    CHECK(p->mode==SPACE_PARKED && p->hp==100);
    SendMessageA(hwnd,WM_KEYDOWN,'E',0);
    spaceTick(spaceControlsNow(hwnd));
    spaceTick(spaceControlsNow(hwnd));
    CHECK(p->mode==SPACE_FOOT && p->held==SPACE_USE_HELD && sbAtFighter(p));
    CHECK(sortie.shownHealth==100);
    CHECK(spacePilotHealth(100,74,1)==99 && spacePilotHealth(99,74,0)==99);
    CHECK(spacePilotHealth(99,74,3)==96 && spacePilotHealth(96,74,80)==74);
    SendMessageA(hwnd,WM_KEYUP,'E',0);
    SendMessageA(hwnd,WM_KEYDOWN,'A',0);
    SendMessageA(hwnd,WM_RBUTTONDOWN,0,0);
    SpaceInput in=spaceControlAxes(5,0);
    CHECK(in.turn==20 && !in.throttle && in.buttons==(SPACE_MISSILE|SPACE_LEFT));
    SpaceVec start=p->pos;
    spaceTick(in);
    CHECK(sortie.focus && sbRange(start,p->pos)>.14f && sbRange(start,p->pos)<.17f);
    CHECK(spaceView(&sortie.match,p,0).focal==246);
    SendMessageA(hwnd,WM_KEYUP,'A',0);
    SendMessageA(hwnd,WM_RBUTTONUP,0,0);
    SendMessageA(hwnd,WM_KEYDOWN,'D',0);
    SendMessageA(hwnd,WM_LBUTTONDOWN,0,0);
    SendMessageA(hwnd,WM_LBUTTONUP,0,0);
    in=spaceControlsNow(hwnd);
    CHECK(!in.turn && in.buttons==(SPACE_FIRE|SPACE_RIGHT));
    spaceTick(in);
    CHECK(!sortie.focus && p->laser==5 && !p->held);
    SendMessageA(hwnd,WM_KEYUP,'D',0);
    cinemaKey(hwnd,'E');
    spaceTick(spaceControlsNow(hwnd));
    CHECK(p->mode==SPACE_PARKED && p->held==SPACE_USE_HELD && !(spaceControlsNow(hwnd).buttons&SPACE_USE));
    CHECK(!sortie.shownHealth);
    /* Release/repress E between samples, and keep sprint held as we reboard. */
    cinemaKey(hwnd,'E');
    spaceTick(spaceControlsNow(hwnd));
    CHECK(p->mode==SPACE_FOOT);
    SendMessageA(hwnd,WM_KEYDOWN,VK_SPACE,0);
    cinemaKey(hwnd,'E');
    spaceTick(spaceControlsNow(hwnd));
    spaceTick(spaceControlsNow(hwnd));
    CHECK(p->mode==SPACE_PARKED && p->held==SPACE_WAIT_RELEASE);
    SendMessageA(hwnd,WM_KEYUP,VK_SPACE,0);
    spaceTick(spaceControlsNow(hwnd));
    CHECK(p->mode==SPACE_PARKED && !p->held);
    cinemaKey(hwnd,VK_ESCAPE);spaceClick(hwnd,1);
    CHECK(!sortie.match.tick && sortie.match.assault && p->mode==SPACE_PARKED);
}

/* The Federation escape put Home 2510 m through the 441 m fighter range.
   Keep the normal position when the fighter disappears behind cover. */
static void spaceCheckRanges(void){
    const int widths[]={320,384,427,560};
    for(unsigned i=0;i<sizeof widths/sizeof *widths;i++){
        int w=widths[i];
        SpaceCaption none={0};
        SpaceLock lock={w/2+57,86,118};
        SpaceCaption clear=spaceGateCaption(w,w*.5f+1,105,7,(SpaceLock){0},none);
        SpaceCaption home=spaceGateCaption(w,w*.5f+1,105,7,lock,none);
        CHECK(clear.x>w/2 && clear.y==109 && home.x<w/2 && home.y==109);
        for(int edge=0;edge<2;edge++){
            SpaceLock close={edge?w-54:54,71,125};
            SpaceCaption other={close.x,153};
            SpaceCaption bay=spaceGateCaption(w,edge?w-11:11,63,22,close,other);
            CHECK(bay.x==close.x && bay.y>=169 && bay.y<=174);
        }
    }
}

/* Fly from the actual setup menu. All interactions, including the one-tick
   gap between landing and getting out, pass through the window procedure. */
static void spaceRaidCheck(HWND hwnd,HDC dc,int team){
    SpaceMatch *m=&sortie.match;
    CHECK(sortie.page==SB_SETUP && sortie.role==SB_SOLO);
    if(sortie.team!=team)spaceClick(hwnd,SB_TEAM);
    if(sortie.map)spaceClick(hwnd,SB_MAP);
    if(!sortie.assault){
        cinemaKey(hwnd,VK_HOME);cinemaKey(hwnd,VK_DOWN);cinemaKey(hwnd,VK_DOWN);
        CHECK(sortie.row==SB_MODE);cinemaKey(hwnd,VK_RIGHT);
    }
    CHECK(sortie.team==team && m->assault && !m->map && !m->tick);
    for(int a=0;a<2;a++)for(int i=0;i<=SPACE_CREW_STEPS;i++)
        CHECK(glIsList(spaceCrew[team][a][i].list));
    spaceCheckHangar();
    spaceFrame(dc,team?"control":"captured");
    if(!team){
        CHECK(sortie.row==SB_MODE);
        spaceKey(VK_DOWN,1);
        CHECK(sortie.row==SB_START && spacePadPrompts());
        spaceFrame(dc,"pad-help");
        spaceKey(VK_RETURN,1);
        CHECK(spacePadPrompts());
        spaceFrame(dc,"pad-launch");
    }else spaceClick(hwnd,SB_START);
    SpaceShip *p=m->ship+team;
    CHECK(sortie.page==SB_FLIGHT && m->humans==(1u<<team) && m->tickets[team]==SPACE_RESERVES);
    spaceWalkCheck(hwnd);
    spaceFrame(dc,team?"dock-fed":"dock-nab");
    SendMessageA(hwnd,WM_KEYDOWN,'W',0);
    spaceTick(spaceControlsNow(hwnd));
    SendMessageA(hwnd,WM_KEYUP,'W',0);
    CHECK(p->mode==SPACE_LAUNCHING);
    int linedUp=0,landed=0,walked=0,fired=0,armed=0,destroyed=0,escaped=0,evac=0;
    while(sortie.page==SB_FLIGHT){
        CHECK(m->tick<15000);
        SpaceInput in=spaceBot(m,team);
        if(!linedUp && sbAligned(p,820)==1-team){
            CHECK(sbApproach(p)<0);
            linedUp=m->tick;
            if(!team)spaceFrame(dc,"line-up");
        }
        if(in.buttons&SPACE_USE){
            if(p->mode==SPACE_FLYING && !landed){
                CHECK(linedUp && linedUp<m->tick && sbApproach(p)==1-team && sbLand(m,p)>=0);
                spaceFrame(dc,team?"approach-fed":"approach-nab");
            }
            cinemaKey(hwnd,'E');
            SpaceInput key=spaceControlsNow(hwnd);
            CHECK(key.buttons==(SPACE_USE|SPACE_USE_TAP));
            in.buttons=(in.buttons&~SPACE_USE)|key.buttons;
        }
        int mode=p->mode;
        if(mode==SPACE_LANDING && !landed){
            if(p->phase==SPACE_LAND_TICKS)SendMessageA(hwnd,WM_KEYDOWN,'W',0);
            in=spaceControlsNow(hwnd);
            CHECK(in.throttle==100);
        }
        spaceTick(in);
        if(p->mode==SPACE_LANDING && !landed && p->phase==54)
            spaceFrame(dc,team?"landing-fed":"landing-nab");
        if(mode==SPACE_LANDING && p->mode==SPACE_PARKED){
            CHECK(p->base==1-team && p->held==SPACE_WAIT_RELEASE);
            if(!team)spaceFrame(dc,"release");
            SendMessageA(hwnd,WM_KEYUP,'W',0);
            landed=m->tick;
        }
        if(p->mode==SPACE_FOOT && p->hp){
            CHECK(landed && p->base==1-team);
            if(p->speed>0)walked=1;
            if(p->laser==5 && !fired){
                fired=m->tick;
                /* The trailing boot must clear the Board fighter prompt,
                   even when the fighter itself blocks the chase camera. */
                SpaceView v=spaceView(m,p,0);
                SpaceVec foot=spaceSub(p->pos,spaceScale(spaceForward(p->yaw,0),.4f));
                float x,y;
                CHECK(sbAtFighter(p) && spaceProject(&v,foot,427,&x,&y) && y<212);
                CHECK(spaceProject(&v,p->beam,427,&x,&y));
                spaceFrame(dc,team?"gunner-fed":"gunner-nab");
                CHECK(statusSprites[PIECE_FRAME].texture && statusSprites[PIECE_BAR].texture);
                CHECK(!memcmp(statusSprites[PIECE_FRAME].tint,D_8007AB1C[0],3));
            }
            for(int j=0;j<SPACE_PORT;j++){
                SpaceSystem *q=&m->system[p->base][j];
                if(!armed && q->owner==team && q->charge){
                    armed=m->tick;
                    CHECK(sbAtSystem(p)==j);
                    CHECK(spaceView(m,p,0).focal==174);
                    spaceFrame(dc,team?"charge-fed":"charge-nab");
                }
                if(armed && p->plants && !destroyed){
                    destroyed=m->tick;
                    CHECK(destroyed>armed);
                }
            }
        }
        if(m->breach[1-team] && !evac)evac=m->tick;
        if(mode==SPACE_LAUNCHING && spaceFlying(p) && p->base==1-team && !escaped){
            escaped=m->tick;
            spaceFrame(dc,team?"escape-fed":"escape-nab");
        }
    }
    CHECK(sortie.page==SB_RESULTS && m->winner>=0 && landed && walked && fired && armed &&
          destroyed && evac && escaped>destroyed);
    printf("Assault %d: landed %d, fired %d, armed %d, destroyed %d, evacuated %d, result %d at %d\n",
           team,landed,fired,armed,destroyed,escaped,m->winner,m->tick);
    spaceBreakupCheck(hwnd,dc,team);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(sortie.page==SB_SETUP && m->assault && !m->tick);
}
static void spaceChecks(HWND hwnd,HDC dc){
    CHECK(!IsWindowVisible(hwnd) && !device && !recording && !savePath[0]);
    spaceCheckRanges();
    spaceFrame(dc,"hangar");
    spaceSoloCheck(hwnd,dc,0);
    spaceSoloCheck(hwnd,dc,1);
    spaceLanCheck(hwnd,dc);
    spaceRaidCheck(hwnd,dc,0);
    spaceRaidCheck(hwnd,dc,1);
    spaceClick(hwnd,SB_MODE);
    CHECK(!sortie.match.assault && !sortie.assault);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(sortie.leave && !recording && !savePath[0] && !ticks);
    if(discImage)CHECK(audible[FX_BUS] && audible[MUSIC_BUS] && !startsAudio[SPEECH_BUS]);
    puts("Space controls, both teams, respawns, scores and exit passed");
}
#endif
#endif
