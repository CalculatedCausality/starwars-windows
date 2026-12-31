#ifndef NATIVE_RIVER_DISPLAY_H
#define NATIVE_RIVER_DISPLAY_H

#include "gardens.h"

/* Aim from the pitched barrel at the joint in the middle of the crown. */
typedef struct {SpaceVec base,muzzle,hit;float bearing,elevation;} RiverGun;
static RiverGun riverAim(const RiverSpan *s){
    SpaceVec base=riverBase(s),hit=scV(s->x+s->side*.64f,s->y+6.8f,1.05f);
    float bearing=atan2f(hit.x-base.x,hit.y-base.y);
    SpaceVec d=spaceSub(hit,riverSocket(base,bearing));
    float angle=atan2f(d.z,hypotf(d.x,d.y));
    return (RiverGun){base,riverMuzzle(base,bearing,angle),hit,bearing,angle};
}
static void riverBurst(SpaceView view,SpaceVec hit,int age){
    float t=age/26.f;
    float size=1.7f+2.3f*t;
    spaceGlow(hit,view.right,view.up,size,spaceFirelight,(1-t)*(1-t));
    if(age<7)spaceGlow(hit,view.right,view.up,1.15f,spaceWhite,1-age/7.f);
    for(int i=0;i<22;i++){
        float a=2.4f*i,d=.8f+3.1f*horizonHash(i,0);
        float z=4.6f+4*horizonHash(i,1);
        SpaceVec dir={sinf(a)*d,cosf(a)*d,z-9*t};
        SpaceVec p=spaceAdd(hit,spaceScale(dir,t));
        spaceGlow(p,view.right,view.up,.06f+.18f*(1-t),spaceFirelight,1-t);
        dir.z-=9*t;
        spaceBeam(p,spaceAdd(p,spaceScale(dir,-.08f)),spaceScale(view.right,.06f),spaceFirelight,1-t);
    }
}
static void riverFire(SpaceView view,RiverGun gun,int age){
    if(age< -RIVER_FLIGHT || age>=26)return;
    if(age>=0){riverBurst(view,gun.hit,age);return;}
    float t=1+age/(float)RIVER_FLIGHT;
    SpaceVec path=spaceSub(gun.hit,gun.muzzle),head=spaceAdd(gun.muzzle,spaceScale(path,t));
    SpaceVec tail=spaceAdd(gun.muzzle,spaceScale(path,fmaxf(0,t-.23f)));
    if(t<.32f)spaceGlow(gun.muzzle,view.right,view.up,1.25f,spaceFirelight,1-t/.32f);
    tdBolt(view,tail,head,spacePlumes[1]);
    spaceGlow(head,view.right,view.up,.72f,spacePlumes[1],.8f);
    spaceGlow(head,view.right,view.up,.29f,spaceWhite,1);
}
static void riverScene(const RiverRun *r){
    SpaceVec p=r->feet;
    /* Keep the landing in sight throughout the jump. Tip down into the
       channel on a miss, without travelling through the arch behind us. */
    float fall=fminf(1,fmaxf(0,-p.z/8));
    float pitch=-.61f-.84f*fall;
    SpaceVec at={p.x*(.9f+.1f*fall),p.y-5.45f+fall*4.9f,7.1f+.3f*p.z};
    SpaceView view={at,spaceRight(0),spaceUp(0,pitch),spaceForward(0,pitch),215};
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    double top=.2*120/view.focal,right=top*16/9;
    glFrustum(-right,right,-top,top,.2,100);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glRotatef(-90-57.29578f*pitch,1,0,0);
    glTranslatef(-at.x,-at.y,-at.z);
    horizonFog(1);glFogf(GL_FOG_START,17);glFogf(GL_FOG_END,60);
    if(r->phase==RIVER_PLAY || r->phase==RIVER_WON)
        riverHero(p,r->bearing,r->running,r->grounded?0:r->velocity.z>0?1:-1,r->air,r->tick);
    riverLandscape(r,view,pitch);
    glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
    int bank;
    float z=riverFloor(r,p.x,p.y,&bank);
    if(z>RIVER_WATER && z<=p.z+.2f){
        SpaceVec shade={p.x,p.y,z+.05f};
        SpaceVec along=scV(0,.65f,0);
        float ahead=riverFloor(r,p.x,p.y+.65f,&bank);
        if(fabsf(ahead-z)<.35f)along.z=ahead-z;
        spaceGlow(shade,scV(.57f,0,0),along,1.35f,scV(.05f,.03f,.02f),.8f);
    }
    for(int i=0;i<RIVER_SPANS;i++){
        RiverGun gun=riverAim(riverSpans+i);
        if(gun.base.y<at.y-4 || gun.base.y>at.y+64)continue;
        SpaceVec shade=gun.base;shade.z-=.265f;
        spaceGlow(shade,scV(3.9f,0,0),scV(0,3.6f,0),1,scV(.05f,.027f,.01f),.95f);
        int age=riverAge(r,i)+RIVER_FLIGHT;
        riverTank(gun.base,gun.bearing,gun.elevation,age>=0 && age<4?1-age*.25f:0);
    }
    glDisable(GL_FOG);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    for(int i=0;i<RIVER_SPANS;i++)if(r->fired[i])
        riverFire(view,riverAim(riverSpans+i),riverAge(r,i));
    if(r->phase==RIVER_SPLASH || r->phase==RIVER_LOST){
        eye=tdEffectEye(view.eye);fxRight=fieldPoint(view.right);fxUp=fieldPoint(view.up);
        glPushMatrix();
        glScalef(1.f/TD_UNITS,1.f/TD_UNITS,1.f/TD_UNITS);
        stepsDraw();
        glPopMatrix();
    }
    glDepthMask(GL_TRUE);glDisable(GL_BLEND);
}
enum { RIVER_RESUME,RIVER_RETRY,RIVER_RESTART,RIVER_EXIT };
static int riverOptions(void){
    return 2+river.paused+(river.run.bank && river.run.phase!=RIVER_WON);
}
static int riverChoice(int row){
    if(!row && river.paused)return RIVER_RESUME;
    return RIVER_EXIT+1-riverOptions()+row;
}
static void riverDraw(HWND hwnd){
    RECT box=menuBounds(hwnd),client;
    GetClientRect(hwnd,&client);
    glViewport(box.left,client.bottom-box.bottom,box.right-box.left,box.bottom-box.top);
    glClearColor(.73f,.83f,.79f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    const RiverRun *r=&river.run;
    riverScene(r);
    hudBegin(MENU_W);glScalef(1,240.f/MENU_HEIGHT,1);
    char line[80];
    snprintf(line,sizeof line,"%u:%02u.%u",r->time/1800,r->time/30%60,r->time/3%10);
    if(riverMenu()){
        const char *title=river.paused?"Paused":r->phase==RIVER_WON?"Palace reached":"Lost in the river";
        tdShade(0,0,1280,720,.74f);
        frontLine(title,640,188,3.45f,3,680,FONT_BIG,HUD_GOLD);
        char score[100];
        snprintf(score,sizeof score,"%s       Falls   %u",line,r->falls);
        tdLabel(score,640,247,520,HUD_BLUE);
        const char *items[]={"Resume","Retry from terrace","Start over","Main menu"};
        for(int i=0;i<riverOptions();i++)tdChoice(items[riverChoice(i)],640,tdOptionY(i),440,i==river.row);
    }else{
        frontLine(line,642,42,2.55f,2.05f,190,FONT_BIG,0x13151c);
        frontLine(line,640,40,2.55f,2.05f,190,FONT_BIG,HUD_GOLD);
    }
    hudEnd();
#ifdef __EMSCRIPTEN__
    EM_ASM({
        self.gameFrame=({tick:$0,x:$1,y:$2,z:$3,phase:$4,bank:$5,paused:$6,air:$7,
                         impact:$8,pose:$9,falls:$10,time:$11});
    },r->tick,r->feet.x,r->feet.y,r->feet.z,r->phase,r->bank,river.paused,r->air,
      riverAge(r,0),riverFrame(r,0),r->falls,r->time);
#endif
}
#endif
