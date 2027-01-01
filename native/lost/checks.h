#ifndef NATIVE_LOST_CHECKS_H
#define NATIVE_LOST_CHECKS_H

/* Hidden Windows runs use the play window's input, camera and HUD.
   The driver can read the route but never writes a simulation field. */
static void lostCapture(HWND hwnd,HDC dc,const char *name){
    const LostMission *m=&lost.run;
    char path[100];
    snprintf(path,sizeof path,"native/build/lost-%d-%s.bmp",m->mode,name);
    printf("Capture %s %s %08x tick %u position %.2f %.2f %.2f aboard %d health %d phase %d\n",
           lostRows[m->mode-1].name,name,levelHash,m->tick,m->p.x,m->p.y,m->p.z,
           m->aboard,lostHP(m),m->phase);
    lostDraw(hwnd);
    captureTo(path,1280,720);
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
}
enum { LC_FIRE=1,LC_SPECIAL=2,LC_USE=4,LC_BLOCK=8 };
static void lostDrive(HWND hwnd,int x,int y,int buttons){
    const int keys[]={'A','D','W','S',VK_SPACE};
    const int down[]={x<0,x>0,y>0,y<0,!!(buttons&LC_SPECIAL)};
    for(int i=0;i<5;i++)if(lost.held[keys[i]]!=down[i])
        SendMessageA(hwnd,down[i]?WM_KEYDOWN:WM_KEYUP,keys[i],0);
    if(lost.held[VK_LBUTTON]!=!!(buttons&LC_FIRE))
        SendMessageA(hwnd,buttons&LC_FIRE?WM_LBUTTONDOWN:WM_LBUTTONUP,0,0);
    if(lost.held[VK_RBUTTON]!=!!(buttons&LC_BLOCK))
        SendMessageA(hwnd,buttons&LC_BLOCK?WM_RBUTTONDOWN:WM_RBUTTONUP,0,0);
    if(buttons&LC_USE)tdPress(hwnd,'E');
    lostTick();
    const LostMission *m=&lost.run;
    printf("Input %u %d %d %d -> %.2f %.2f %.2f %d hp %d kills %d gates %d\n",
           m->tick,x,y,buttons,m->p.x,m->p.y,m->p.z,m->aboard,lostHP(m),m->kills,m->breaks);
}
static int lostAxis(float d,float threshold){return (d>threshold)-(d< -threshold);}
static void lostWalk(HWND hwnd,float x,float y,int buttons){
    const LostMission *m=&lost.run;
    for(int t=0;t<160 && !lostMenu();t++){
        int dx=lostAxis(x-m->p.x,.22f),dy=lostAxis(y-m->p.y,.22f);
        if(!dx && !dy)return;
        lostDrive(hwnd,dx,dy,buttons);
    }
    CHECK(0);
}
static void lostListen(HWND hwnd,int buttons,int a,int b,int c,int d){
    const LostMission *m=&lost.run;
    int takes[]={a,b,c,d,0};
    CHECK(!memcmp(takes,m->dialogue,sizeof takes));
    if(!speechFile)return;
    int n=d?4:3;
    for(int t=0;t<500 && !lostMenu();t++){
        if(m->line==n && !voices[SPEECH_BUS].clip.data)return;
        if(m->line && voices[SPEECH_BUS].clip.data)
            CHECK(voices[SPEECH_BUS].id==takes[m->line-1]);
        lostDrive(hwnd,0,0,buttons);
    }
    CHECK(0);
}
static void lostAcross(HWND hwnd,HDC dc,int detour){
    const LostMission *m=&lost.run;
    if(detour){
        lostWalk(hwnd,-5.9f,0,0);
        lostWalk(hwnd,-5.9f,6,0);
        lostWalk(hwnd,-7.18f,6,0);
        lostWalk(hwnd,-7.18f,18.8f,LC_BLOCK);
        lostWalk(hwnd,-8.7f,19,LC_BLOCK);
        lostDrive(hwnd,0,0,LC_USE);
        CHECK(!m->rocket && m->met && !m->briefed);
        lostCapture(hwnd,dc,"captain-first");
        lostListen(hwnd,LC_BLOCK,19,1532,1523,0);
        lostWalk(hwnd,-7.2f,19,LC_BLOCK);
        lostWalk(hwnd,-7.2f,14.6f,LC_BLOCK);
        lostWalk(hwnd,0,14.6f,LC_BLOCK);
        lostWalk(hwnd,0,5,LC_BLOCK);
        int hp=m->health;
        lostListen(hwnd,LC_BLOCK,16,1491,17,1492);
        CHECK(m->health==hp);
    }else{
        lostWalk(hwnd,0,4,0);
        lostCapture(hwnd,dc,"troops");
        lostListen(hwnd,0,16,1491,18,1493);
        CHECK(m->health==100);
    }
    CHECK(m->briefed && !m->rocket);
    lostWalk(hwnd,0,12,LC_BLOCK);
    if(!detour){
        for(int i=0;i<65;i++)lostDrive(hwnd,0,0,LC_BLOCK);
        CHECK(m->parries>0 && m->guard);
        lostCapture(hwnd,dc,"block");
    }
    lostWalk(hwnd,0,19,LC_FIRE);
    lostWalk(hwnd,-7.55f,19,LC_FIRE);
    if(!detour)lostCapture(hwnd,dc,"captain");
    if(detour)lostDrive(hwnd,0,0,LC_USE);
    else lostWalk(hwnd,-8.8f,19,0);
    CHECK(m->rocket && m->met);
    if(detour)lostListen(hwnd,0,1531,21,1529,0);
    else{
        lostListen(hwnd,0,19,1528,20,1529);
        lostCapture(hwnd,dc,"launcher");
        lostDrive(hwnd,0,0,LC_FIRE);
        for(int i=0;i<35;i++)lostDrive(hwnd,0,0,0);
        CHECK(m->enemy[0].hp && !m->ending);
    }
    lostWalk(hwnd,0,19,0);
    for(int i=0;i<150 && !lostMenu();i++){
        int shots=m->shots,ending=m->ending;
        lostDrive(hwnd,0,0,LC_FIRE);
        if(!detour && shots!=m->shots)lostCapture(hwnd,dc,"firing");
        if(!detour && !ending && m->ending)lostCapture(hwnd,dc,"impact");
    }
    CHECK(m->phase==LM_WON && !m->enemy[0].hp && m->shots);
}
static void lostRide(HWND hwnd,HDC dc,int detour){
    const LostMission *m=&lost.run;
    int swamp=m->mode==LM_SWAMP;
    for(int t=0;t<6;t++)lostDrive(hwnd,0,1,0);
    lostDrive(hwnd,0,0,swamp && detour?LC_SPECIAL:LC_USE);
    CHECK(m->aboard && !m->p.z);
    if(!detour){
        lostDrive(hwnd,0,0,LC_USE);
        CHECK(!m->aboard);
        lostDrive(hwnd,0,0,LC_USE);
        CHECK(m->aboard);
    }
    int island=0,blocked=0;
    for(int t=0;t<1400 && !lostMenu();t++){
        float y=m->p.y,x;
        int buttons=LC_FIRE;
        if(swamp){
            int n=lostObstacles(LM_SWAMP);
            if(island<n && y>swampTrees[island][1]+3.2f)island++;
            x=island==n?0:swampTrees[island][0]+(detour?-4.2f:4.2f);
            if(y>152 && !m->enemy[m->foes-1].hp && !m->enemy[m->foes-2].hp)buttons=0;
            if(detour && y<160)buttons|=LC_SPECIAL;
            if(y>=174 && m->aboard)buttons=LC_USE;
            if(!m->aboard)buttons=0;
            if(t==45){buttons|=LC_USE;CHECK(y>8 && y<25);}
        }else{
            x=theedCentre(y+2);
            if(detour)x+=y<142?-2:3;
            if(!detour || y<21 || blocked>6)buttons|=LC_SPECIAL;
            if(y>50 && !m->breaks){
                blocked++;
                if(blocked==5)lostCapture(hwnd,dc,"blocked");
            }
        }
        int breaks=m->breaks,aboard=m->aboard;
        int dx=lostAxis(x-m->p.x-m->velocity.x*(swamp?2.2f:3.9f),.32f);
        lostDrive(hwnd,dx,1,buttons);
        if(swamp && t==45)CHECK(m->aboard);
        if(!swamp && detour && y<161 && m->p.y>=161){
            CHECK(m->p.x>2.5f && m->p.x+lostRadius(LM_TANK)<=7);
            lostCapture(hwnd,dc,"arch-right");
        }
        if(!detour){
            if(t==15)lostCapture(hwnd,dc,"ride");
            if(y<17 && m->p.y>=17)lostCapture(hwnd,dc,"battle");
            if(y<79 && m->p.y>=79)lostCapture(hwnd,dc,"bend");
            if(y<156 && m->p.y>=156)lostCapture(hwnd,dc,"approach");
            if(m->breaks>breaks)lostCapture(hwnd,dc,breaks?"second-hit":"first-hit");
            if(y<51 && m->p.y>=51 && !swamp)lostCapture(hwnd,dc,"first-open");
            if(y<107 && m->p.y>=107 && !swamp)lostCapture(hwnd,dc,"second-open");
            if(aboard && !m->aboard)lostCapture(hwnd,dc,"shore");
        }
    }
    CHECK(m->phase==LM_WON && m->kills && m->shots);
    if(swamp)CHECK(!m->aboard && m->cued && m->p.y>179);
    else CHECK(m->aboard && m->breaks==2 && m->p.y>=161 &&
               (!detour || (blocked>6 && m->collisions && m->p.x>2.5f)));
}
static void lostChecks(HWND hwnd,HDC dc){
    const LostMission *m=&lost.run;
    int mode=m->mode;
    CHECK(!IsWindowVisible(hwnd) && terrainDraw.texture && trackByTile[mode==LM_SWAMP?34:7]);
    CHECK(!speechFile || mode==LM_TANK || voices[SPEECH_BUS].id==(mode==LM_SWAMP?2615:1490));
    lostCapture(hwnd,dc,"start");
    CHECK(campaignHud.frameColors[0][0] && !memcmp(statusSprites[PIECE_FRAME].now->tint,campaignHud.frameColors[0],3));
    lostDrive(hwnd,1,0,LC_FIRE);
    CHECK(m->swing && !m->aboard);
    SendMessageA(hwnd,WM_KILLFOCUS,0,0);
    lostTick();
    CHECK(lost.paused && m->tick==1 && !lost.held['D'] && !lost.held[VK_LBUTTON]);
    lostCapture(hwnd,dc,"pause");
    tdClick(hwnd,640,tdOptionY(0));
    CHECK(!lostMenu());
    tdPress(hwnd,VK_ESCAPE);tdPress(hwnd,VK_DOWN);tdPress(hwnd,VK_RETURN);
    CHECK(!lostMenu() && !m->tick && !m->p.x);
    if(mode!=LM_RIVER){
        lostDrive(hwnd,0,0,LC_USE);
        CHECK(m->aboard);
        for(int i=0;i<26;i++)lostDrive(hwnd,0,1,0);
    }
    for(int i=0;i<1100 && !lostMenu();i++)lostDrive(hwnd,0,0,0);
    CHECK(m->phase==LM_FAILED && !lostHP(m) && !strcmp(lostChoice(0),"Start over"));
    lostCapture(hwnd,dc,"failed");
    tdPress(hwnd,VK_RETURN);
    for(int detour=0;detour<=1;detour++){
        CHECK(!lostMenu() && !m->tick && lostHP(m)==100 && !m->aboard && !m->shots);
        if(mode==LM_RIVER)lostAcross(hwnd,dc,detour);
        else lostRide(hwnd,dc,detour);
        CHECK(m->phase==LM_WON && !lost.held['W']);
        printf("Completed %s %s, %u ticks, %d shots, %d kills, %d health\n",
               lostRows[mode-1].name,detour?"detour":"main",m->tick,m->shots,m->kills,lostHP(m));
        if(!detour){
            lostCapture(hwnd,dc,"finish");
            if(lostNext())tdPress(hwnd,VK_DOWN);
            tdPress(hwnd,VK_RETURN);
        }
    }
    if(mode==LM_TANK)tdPress(hwnd,VK_DOWN);
    tdPress(hwnd,VK_RETURN);
    CHECK(lost.launch && !strcmp(lost.launch,mode==LM_TANK?" --title":lostRows[mode].option));
    CHECK(!speechFile || (audible[FX_BUS] && audible[MUSIC_BUS] && (mode==LM_TANK || audible[SPEECH_BUS])));
    puts("Lost mission: both routes, failure, restart, pause and exit passed");
}
#endif
