#ifndef NATIVE_SPACE_DISPLAY_H
#define NATIVE_SPACE_DISPLAY_H

typedef struct {
    SpaceVec eye,right,up,forward;
    float focal;
} SpaceView;

/* Pull the shoulder camera up to cover before it sees through a wall.
   The muzzle stays on the player's line of aim when the view contracts. */
static SpaceVec spaceShoulder(const SpaceMatch *m,const SpaceShip *p,float *focal){
    int base=p->base;
    SpaceVec origin=spaceLocal(base,p->pos);
    origin.z=1.3f;
    SpaceVec arm=spaceScale(sfHeading(p),sortie.focus?-2.4f:-4.3f);
    arm=spaceAdd(arm,spaceScale(spaceRight(p->yaw),sortie.focus?.75f:1.03f));
    arm=spaceAdd(arm,spaceScale(spaceUp(p->yaw,p->pitch),sortie.focus?.59f:1.03f));
    SpaceVec dir=spaceDeckDir(base,sfUnit(arm));
    float length=spaceLength(arm);
    float room=sbDeckRay(m,base,origin,dir,length,.24f);
    for(int j=0;j<SPACE_PORT;j++)
        room=fminf(room,sfContact(origin,dir,length,spacePart(j),3.35f));
    /* At dismount the parked fighter can halve the camera distance.
       Widen the normal view until clear, keeping the same eye and aim. */
    if(!sortie.focus && p->hp && room<length){
        SpaceDeckBox berth=sbBerth(p->pad);
        if(spaceBoxRay(origin,dir,length,&berth,.24f)<=room)
            *focal=fmaxf(104,*focal*room/length);
    }
    return spaceWorld(base,spaceAdd(origin,spaceScale(dir,fminf(length,fmaxf(0,room-.06f)))));
}

/* Keep one projection for the reticle, the lead mark and the hulls.
   Bolt trajectories start at the fighter, below the chase camera. */
static SpaceView spaceView(const SpaceMatch *m,const SpaceShip *p,int hangar){
    float yaw=hangar?0:p->yaw,pitch=hangar?-.13f:p->pitch;
    float dead=hangar || p->hp?0:1.f-p->respawn/(float)SPACE_RESPAWN;
    float focal=hangar?210.f:p->boost?172.f:192.f;
    SpaceVec eye={0};
    if(!hangar && p->mode==SPACE_FOOT){
        focal=sortie.focus?246:174;
        eye=spaceShoulder(m,p,&focal);
        pitch-=sortie.focus?.045f:.09f;
    }else if(!hangar){
        float rear=34+42*dead+2*p->boost,above=10+12*dead;
        if(p->mode!=SPACE_FLYING){
            rear=29;above=9;
            pitch-=.054f;
        }
        SpaceVec arm=spaceAdd(spaceScale(spaceForward(yaw,pitch),-rear),
                              spaceScale(spaceUp(yaw,pitch),above));
        float length=spaceLength(arm);
        SpaceVec dir=spaceScale(arm,1/length);
        /* A guided launch and approach can cross the hangar's light screen. */
        float room=p->mode==SPACE_FLYING?sfCover(m,p->pos,dir,length,2):
                   spaceHullRay(p->pos,dir,length,0);
        eye=spaceAdd(p->pos,spaceScale(dir,fminf(length,fmaxf(0,room-.5f))));
        pitch-=.079f+.15f*dead;
    }
    SpaceView view={eye,spaceRight(yaw),spaceUp(yaw,pitch),spaceForward(yaw,pitch),focal};
    return view;
}

static SpaceView spaceLastView(int base,int width){
    float t=(SPACE_BREAKUP-sortie.aftermath)/(float)SPACE_BREAKUP;
    SpaceVec eye=spaceWorld(base,scV(TF_AXIS-1140+410*t,-1570-450*t,1510+280*t));
    SpaceVec aim=spaceWorld(base,scV(TF_AXIS,1050,226));
    SpaceVec forward=sfUnit(spaceSub(aim,eye));
    SpaceVec right=sfUnit(scCross(forward,scV(0,0,1)));
    return (SpaceView){eye,right,scCross(right,forward),forward,fminf(width*.76f,308)};
}
static void controlReactor(const SpaceMatch *m){
    const SpaceSystem *s=&m->system[1][SPACE_REACTOR];
    GLfloat view[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    spaceHullState();
    glDisable(GL_ALPHA_TEST);sysSolid();
    glPushMatrix();
    glTranslatef(controlCore.x,controlCore.y,0);
    glScalef(7,7,7);
    SpaceVec metal=s->hp?scV(.84f,.91f,1):scV(.36f,.32f,.33f);
    SpaceVec light=s->hp?scV(1,.13f,.04f):spaceScale(spaceFirelight,.24f);
    sysPlant(SPACE_REACTOR,s,m->tick,metal,light);
    glTranslatef(0,0,controlCore.z/7);
    sysDamage(s,m->tick,0,scV(view[0],view[4],view[8]),scV(view[1],view[5],view[9]));
    glPopMatrix();
    glPopAttrib();
}
static void spaceFlagships(const SpaceMatch *m,SpaceVec eye,int wreck){
    for(int team=0;team<2;team++){
        if(wreck>=0 && wreck!=team)continue;
        SpaceVec base=spaceWorld(team,scV(0,0,0)),local=spaceLocal(team,eye);
        glPushMatrix();
        glTranslatef(base.x,base.y,base.z);
        if(!team)glRotatef(180,0,0,1);
        if(wreck>=0)spaceBreakup(team,local,SPACE_BREAKUP-sortie.aftermath);
        else{
            if(sortie.story && team)controlReactor(m);
            spaceCapitalDraw(m,team,local);
            spaceDeckDraw(team);
            spaceSystemsDraw(m,team,local);
            if(spaceLength(local)<520)spaceBoardersDraw(m,team,local);
        }
        glPopMatrix();
    }
}

static void spaceScene(const SpaceMatch *m,const SpaceView *v,int width,int hangar,int wreck){
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    double top=120/v->focal,right=.5*width/v->focal;
    double zNear=!hangar && wreck<0 && m->ship[sortie.seat].mode==SPACE_FOOT?.12:1;
    glFrustum(-right*zNear,right*zNear,-top*zNear,top*zNear,zNear,36000);
    glMatrixMode(GL_MODELVIEW);
    GLfloat view[]={v->right.x,v->up.x,-v->forward.x,0,
                    v->right.y,v->up.y,-v->forward.y,0,
                    v->right.z,v->up.z,-v->forward.z,0,0,0,0,1};
    glLoadMatrixf(view);
    glTranslatef(-v->eye.x,-v->eye.y,-v->eye.z);
    spaceOrbitDraw(m,v->eye);
    if(!hangar){
        if(m->assault)spaceFlagships(m,v->eye,wreck);
        if(wreck<0)spaceFleetDraw(m,sortie.seat,v->eye);
        return;
    }
    /* Centre the model above its name. The widest turn must clear both
       the menu and the right edge, including in a 4:3 window. */
    int team=sortie.seat&1,centre=width/2+79;
    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glOrtho(-centre,width-centre,84-240,84,-240,240);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    if(m->assault){
        /* Show the actual vessel the player will launch from. A shallow
           sweep keeps the two arms and the entrance visible together. */
        float scale=fminf(width-centre-12,116)/1620.f;
        glScalef(scale,scale,scale);
        glRotatef(-69,1,0,0);
        glRotatef(24*sinf(sortie.preview*(6.28318531f/900)),0,0,1);
        glTranslatef(-TF_AXIS,-1090,-240);
        spaceCapitalDraw(m,team,scV(0,-3500,1400));
        spaceDeckDraw(team);
        spaceSystemsDraw(m,team,scV(0,-3500,1400));
        return;
    }
    const EdPreview *p=spaceBanks[team].models+spaceFighters[team];
    int length=team?2:1,height=team?1:2; /* drdfitr is posed nose down */
    float span=p->high[0]-p->low[0];
    float radius=7*hypotf(span,p->high[length]-p->low[length])/span;
    float rise=7*(p->high[height]-p->low[height])/span;
    /* At the fixed pitch and roll, horizontal rotation contributes at
       most half the radius to screen height. Use one scale for all turns. */
    float scale=fminf((width-centre-12)/hypotf(radius,rise),69/(.5f*radius+rise));
    glScalef(scale,scale,scale);
    glRotatef(-63,1,0,0);
    glRotatef(-13,0,1,0);
    spaceHangar(team,2.4f+sortie.preview*(6.28318531f/900));
}
static void spaceShade(int width,float alpha){
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(.01f,.025f,.075f,alpha);glRecti(0,0,width,240);
    glDisable(GL_BLEND);
}
static void spaceOption(int width,int row,const char *text){
    int x=spaceRowX(width),y=spaceRowY(row);
    if(row==sortie.row){
        hudInk(HUD_GOLD);
        glBegin(GL_TRIANGLES);
        glVertex2i(x-10,y-11);glVertex2i(x-4,y-6);glVertex2i(x-10,y-1);
        glEnd();
    }
    hudLabel(text,x,y,-1,145,FONT_BIG,row==sortie.row?HUD_GOLD:HUD_ICE);
}
static void spaceHelp(int mid){
    if(sortie.match.assault){
        int foot=sortie.page==SB_MENU && sortie.match.ship[sortie.seat].mode==SPACE_FOOT;
        if(spacePadPrompts()){
            hudLabel(foot?"Left stick  Move     Right stick  Aim     A  Sprint":
                          "A  Launch or boost     Left stick  Steer",
                     mid,211,0,300,FONT_SMALL,HUD_ICE);
            hudLabel(foot?"RT  Fire     LT  Focus     X  Use":
                          "X  Land or exit     RT  Fire     Hold LT  Missile",
                     mid,226,0,300,FONT_SMALL,HUD_ICE);
            return;
        }
        hudLabel(foot?"WASD  Move     Mouse  Aim     Space  Sprint":
                      "W  Launch     Mouse  Steer     Space  Boost",
                 mid,211,0,300,FONT_SMALL,HUD_ICE);
        hudLabel(foot?"Left  Fire     Right  Focus     E  Use":
                      "E  Land or exit     Left  Fire     Hold right  Missile",
                 mid,226,0,300,FONT_SMALL,HUD_ICE);
        return;
    }
    if(spacePadPrompts()){
        hudLabel("Left stick  Steer     RB / LB  Speed     A  Boost",
                 mid,211,0,300,FONT_SMALL,HUD_ICE);
        hudLabel("RT  Fire     Hold LT  Missile     Y  Scores",
                 mid,226,0,300,FONT_SMALL,HUD_ICE);
        return;
    }
    hudLabel("Mouse or arrows  Steer     W / S  Speed     Space  Boost",
             mid,211,0,300,FONT_SMALL,HUD_ICE);
    hudLabel("Left click  Fire     Hold right  Missile     Tab  Scores",
             mid,226,0,300,FONT_SMALL,HUD_ICE);
}
static void spaceBriefing(int width){
    int mid=width/2,team=sortie.seat&1;
    int assault=sortie.match.assault;
    char text[64];
    const char *model=assault?(team?"Droid control ship":"Captured battleship"):spaceCraft[team];
    hudLabel(model,mid+79,176,0,min(width-166,178),FONT_BIG,HUD_GOLD);
    if(sortie.page==SB_SETUP){
        hudLabel("Space battle",20,23,-1,160,FONT_BIG,HUD_BLUE);
        spaceOption(width,SB_TEAM,spaceTeams[team]);
        spaceOption(width,SB_MAP,spaceMaps[sortie.map]);
        spaceOption(width,SB_MODE,spaceRules[assault]);
        spaceOption(width,SB_START,"Fly solo");
        spaceOption(width,SB_CREATE,"Host on LAN");
        spaceOption(width,SB_CONNECT,"Join on LAN");
        spaceOption(width,SB_BACK,"Back to title");
        if(assault && sortie.row==SB_TEAM)
            hudLabel("Naboo holds a captured Federation battleship.",mid,193,0,300,FONT_SMALL,HUD_BLUE);
        else if(sortie.row==SB_MAP)
            hudLabel(sortie.map?"Use the asteroids as cover.":"Fight in open space above Naboo.",
                     mid,193,0,300,FONT_SMALL,HUD_BLUE);
        else if(sortie.row==SB_CREATE || sortie.row==SB_CONNECT)
            hudLabel("Up to 8 pilots on the same local network",mid,193,0,300,FONT_SMALL,HUD_BLUE);
        else if(assault)hudLabel("Board the enemy ship and destroy all three systems.",
                                 mid,193,0,300,FONT_SMALL,HUD_BLUE);
        else hudLabel("12 a side. Destroy 60 enemy fighters to win.",mid,193,0,300,FONT_SMALL,HUD_BLUE);
    }else if(sortie.page==SB_ADDRESS){
        hudLabel("Join on LAN",20,28,-1,155,FONT_BIG,HUD_BLUE);
#ifdef __EMSCRIPTEN__
        hudLabel("Enter the 8-digit room number",20,63,-1,145,FONT_SMALL,HUD_ICE);
#else
        hudLabel("Enter the host's address",20,63,-1,145,FONT_SMALL,HUD_ICE);
#endif
        snprintf(text,sizeof text,"%s%s",sortie.address,sortie.preview%30<19?"|":"");
        hudLabel(text,20,89,-1,145,FONT_BIG,HUD_GOLD);
        spaceOption(width,0,"Connect");
        spaceOption(width,1,"Back");
        hudLabel("Backspace to correct     Delete to clear",mid,193,0,295,FONT_SMALL,HUD_BLUE);
    }else{
        int host=sortie.role==SB_HOST;
        hudLabel(host?"Host on LAN":"Join on LAN",20,28,-1,155,FONT_BIG,HUD_BLUE);
#ifdef __EMSCRIPTEN__
        hudLabel(host?"Share this room number":"Room number",20,51,-1,150,FONT_SMALL,HUD_ICE);
#else
        hudLabel(host?"Share this address":"Host address",20,51,-1,150,FONT_SMALL,HUD_ICE);
#endif
        hudLabel(host?sortie.net.address:sortie.address,20,73,-1,145,FONT_BIG,HUD_GOLD);
        if(sortie.net.seat<0)hudLabel("Connecting...",20,103,-1,145,FONT_BIG,HUD_BLUE);
        else{
            hudLabel(spaceRules[assault],20,92,-1,145,FONT_BIG,HUD_ICE);
            hudLabel(spaceMaps[sortie.match.map],20,105,-1,145,FONT_SMALL,HUD_ICE);
            int pilots=0;
            for(uint32_t bits=sortie.match.humans;bits;bits&=bits-1)pilots++;
            snprintf(text,sizeof text,"%d pilots   %d computer",pilots,SPACE_SEATS-pilots);
            hudLabel(text,20,117,-1,145,FONT_SMALL,HUD_BLUE);
        }
        if(host)spaceOption(width,0,"Launch");
        spaceOption(width,host,host?"Close lobby":"Leave lobby");
        hudLabel(host?"Pilots can join during the battle.":sortie.net.seat<0?
                 "Esc to cancel":"Waiting for the host to launch",mid,193,0,300,FONT_SMALL,HUD_BLUE);
    }
    if(*sortie.error){
        hudLabel(sortie.error,mid,212,0,width-20,FONT_SMALL,HUD_FIRE);
        hudLabel("Esc to go back",mid,227,0,220,FONT_SMALL,HUD_ICE);
    }else spaceHelp(mid);
}
static void spaceScoreboard(const SpaceMatch *m,int width){
    int mid=width/2,done=m->winner>=0;
    char text[64];
    spaceShade(width,.81f);
    const char *title=!done?spaceMaps[m->map]:m->winner==2?"Draw":
                      m->winner==(sortie.seat&1)?"Victory":"Defeat";
    hudLabel(title,mid,21,0,220,FONT_BIG,HUD_GOLD);
    for(int team=0;team<2;team++){
        int x=mid+(team?8:-151);
        unsigned color=team?HUD_FIRE:HUD_BLUE;
        snprintf(text,sizeof text,"%s  %d",spaceTeams[team],m->tickets[team]);
        hudLabel(text,x,39,-1,140,FONT_SMALL,color);
        hudLabel("Pilot",x,53,-1,62,FONT_SMALL,HUD_ICE);
        int kills=m->assault?78:97;
        hudLabel("Kills",x+kills,53,1,30,FONT_SMALL,HUD_ICE);
        if(m->assault)hudLabel("Parts",x+110,53,1,29,FONT_SMALL,HUD_ICE);
        hudLabel("Lost",x+140,53,1,35,FONT_SMALL,HUD_ICE);
        for(int i=team;i<SPACE_SEATS;i+=2){
            int y=65+11*(i/2);
            const SpaceShip *s=m->ship+i;
            int human=!!(m->humans&(1u<<i));
            unsigned ink=i==sortie.seat?HUD_GOLD:human?HUD_GREEN:HUD_BLUE;
            snprintf(text,sizeof text,"%s %02d",i==sortie.seat?"You":human?"Pilot":"AI",i/2+1);
            hudLabel(text,x,y,-1,62,FONT_SMALL,ink);
            snprintf(text,sizeof text,"%d",s->kills);
            hudLabel(text,x+kills,y,1,28,FONT_SMALL,ink);
            if(m->assault){
                snprintf(text,sizeof text,"%d",s->plants);
                hudLabel(text,x+110,y,1,27,FONT_SMALL,ink);
            }
            snprintf(text,sizeof text,"%d",s->deaths);
            hudLabel(text,x+140,y,1,35,FONT_SMALL,ink);
        }
    }
    if(!done)hudLabel(spacePadPrompts()?"Release Y to return":"Release Tab to return",
                      mid,219,0,220,FONT_SMALL,HUD_ICE);
    else{
        if(sortie.role!=SB_GUEST)spaceOption(width,0,sortie.role==SB_HOST?"Reopen lobby":"Fly again");
        spaceOption(width,sortie.role!=SB_GUEST,sortie.role==SB_HOST?"Close lobby":"Back to hangar");
        if(sortie.role==SB_GUEST)
            hudLabel("Stay for a rematch if the host restarts.",mid,228,0,width-20,FONT_SMALL,HUD_BLUE);
    }
}
static void spaceMenu(int width){
    int mid=width/2;
    spaceShade(width,.75f);
    hudLabel(sortie.role==SB_SOLO?"Paused":"Battle in progress",mid,43,0,255,FONT_BIG,HUD_BLUE);
    if(sortie.role!=SB_SOLO)
        hudLabel(sortie.role==SB_HOST?sortie.net.address:sortie.address,mid,60,0,188,FONT_SMALL,HUD_ICE);
    spaceOption(width,0,"Resume");
    if(sortie.role==SB_SOLO)spaceOption(width,1,"Restart battle");
    spaceOption(width,spaceRows()-1,sortie.story?"Continue story":
                sortie.role==SB_HOST?"End LAN battle":"Leave battle");
    if(sortie.story){
        hudLabel(sortie.match.breach[1]?"Fly clear of the control ship.":
                 "Silence both guns. Fire into the hangar and turn away.",
                 mid,190,0,300,FONT_SMALL,HUD_BLUE);
        hudLabel(spacePadPrompts()?"Left stick  Steer     RT  Fire     A  Boost":
                 "Mouse or arrows  Steer     Ctrl  Fire     Space  Boost",
                 mid,211,0,300,FONT_SMALL,HUD_ICE);
        return;
    }
    if(sortie.role==SB_HOST)
        hudLabel("Ending the battle disconnects all pilots.",mid,154,0,300,FONT_SMALL,HUD_FIRE);
    hudLabel(sortie.match.assault?"Destroy three systems or exhaust enemy reserves.":
             spacePadPrompts()?"Start  Resume":"Ctrl  Fire     Hold F  Missile     Esc  Resume",
             mid,190,0,300,FONT_SMALL,HUD_BLUE);
    spaceHelp(mid);
}

#include "instruments.h"

static void spaceDraw(int w,int h){
    const SpaceMatch *m=&sortie.match;
    int width=hudWidth(w,h),hangar=sortie.page<=SB_WAIT;
    const SpaceShip *p=m->ship+sortie.seat;
    int wreck=sortie.page==SB_RESULTS?spaceWreck(m):-1;
    SpaceView view=wreck>=0?spaceLastView(wreck,width):spaceView(m,p,hangar);
    glViewport(0,0,w,h);
    glClearColor(0,0,0,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    spaceScene(m,&view,width,hangar,wreck);
    if(sortie.aftermath){CHECK(glGetError()==GL_NO_ERROR);return;}
    hudBegin(width);
    if(hangar)spaceBriefing(width);
    else if(sortie.page==SB_MENU)spaceMenu(width);
    else if(sortie.story && sortie.page==SB_RESULTS){
        spaceShade(width,.60f);
        hudLabel(m->winner?"Defeat":"Droid control ship destroyed",width/2,85,0,295,FONT_BIG,HUD_GOLD);
        spaceOption(width,0,"Fly again");
        spaceOption(width,1,"Continue story");
    }else if(!sortie.story && (sortie.page==SB_RESULTS || sortie.held[VK_TAB] ||
            (padPlaying && (padHeld&XINPUT_GAMEPAD_Y))))spaceScoreboard(m,width);
    else spaceInstruments(m,&view,width,h/240.f);
    hudEnd();
    CHECK(glGetError()==GL_NO_ERROR);
}
#endif
