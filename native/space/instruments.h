#ifndef NATIVE_SPACE_INSTRUMENTS_H
#define NATIVE_SPACE_INSTRUMENTS_H

static int spaceProject(const SpaceView *v,SpaceVec p,int width,float *x,float *y){
    SpaceVec d=spaceSub(p,v->eye);
    float z=spaceDot(d,v->forward);
    if(z<=1)return 0;
    *x=width*.5f+v->focal*spaceDot(d,v->right)/z;
    *y=120-v->focal*spaceDot(d,v->up)/z;
    return *x>10 && *x<width-10 && *y>26 && *y<218;
}
static void spaceBrackets(float x,float y,float r,float scale,unsigned ink){
    for(int pass=0;pass<2;pass++){
        glLineWidth(fmaxf(1,scale*(pass?.82f:1.6f)));
        hudInk(pass?ink:0x070e1a);
        for(int a=-1;a<=1;a+=2)for(int b=-1;b<=1;b+=2){
            glBegin(GL_LINE_STRIP);
            glVertex2f(x+a*r*.43f,y+b*r);
            glVertex2f(x+a*r,y+b*r);
            glVertex2f(x+a*r,y+b*r*.43f);
            glEnd();
        }
    }
}
static void spaceMeter(int right,int y,const char *label,int value,unsigned color){
    hudLabel(label,right-62,y,1,48,FONT_SMALL,HUD_ICE);
    hudInk(0x081222);glRecti(right-58,y-8,right,y+1);
    hudInk(0x2a415a);glRecti(right-56,y-6,right-2,y-1);
    if(value){hudInk(color);glRecti(right-56,y-6,right-56+(54*value+99)/100,y-1);}
}
/* Reserve the visible fighter's brackets, lock bar and range as one unit. */
enum { SPACE_TARGET_TEXT=50, SPACE_GATE_TEXT=84 };
typedef struct {int x,top,bottom;} SpaceLock;
#include "assault_hud.h"
static void spaceScope(const SpaceMatch *m,const SpaceView *v,const SpaceShip *p,int width,float scale){
    /* Project once. Hangar ranges need the visible lock's bounds, but
       the sight and lead marker must stay on top of the navigation HUD. */
    typedef struct {float x,y,range;int seat;} Contact;
    Contact seen[SPACE_SEATS/2];
    SpaceLock lock={0};
    int pilot=sortie.seat,nearest=-1,visible=0;
    float x,y,best=1e9f,r=0;
    for(int i=1-(pilot&1);i<SPACE_SEATS;i+=2){
        const SpaceShip *s=m->ship+i;
        if(!spaceFlying(s))continue;
        SpaceVec d=spaceSub(s->pos,p->pos);
        float range=spaceLength(d);
        if(range<best){nearest=i;best=range;}
        if(!spaceProject(v,s->pos,width,&x,&y) ||
           sfCover(m,p->pos,sfUnit(d),range,0)<=range)continue;
        seen[visible++]=(Contact){x,y,range,i};
        if(i==p->target){
            r=fminf(18,fmaxf(7,1800/(range+20)));
            lock=(SpaceLock){(int)x,(int)(y-r-5),(int)(y+r+11)+2};
        }
    }
    if(m->assault)spaceApproachHud(m,v,p,width,scale,lock);
    if(spaceProject(v,spaceAdd(p->pos,spaceScale(sfHeading(p),400)),width,&x,&y)){
        spaceBrackets(x,y,5,scale,HUD_ICE);
        hudBlip(x,y,.85f,HUD_GOLD);
    }
    for(int j=0;j<visible;j++){
        int i=seen[j].seat;
        const SpaceShip *s=m->ship+i;
        float range=seen[j].range;
        x=seen[j].x;y=seen[j].y;
        if(i==p->target){
            char text[32];
            unsigned ink=p->lock?HUD_GOLD:HUD_FIRE;
            spaceBrackets(x,y,r,scale,ink);
            snprintf(text,sizeof text,"%.0f m",range);
            hudLabel(text,lock.x,lock.bottom-2,0,SPACE_TARGET_TEXT,FONT_SMALL,ink);
            if(p->lock){
                hudInk(HUD_GOLD);
                glRectf(x-r,y-r-4,x-r+2*r*p->lock/SPACE_LOCK,y-r-2);
            }
            SpaceVec lead=spaceAdd(p->pos,sfLead(spaceSub(s->pos,p->pos),s));
            if(spaceProject(v,lead,width,&x,&y))hudBlip(x,y,1.7f,HUD_GREEN);
        }else if(range<1350){
            /* A small marker above, never on top of the craft. */
            hudBlip(x,y-fminf(15,3+1800/(range+40)),1.35f,s->shield?HUD_BLUE:HUD_FIRE);
        }
    }
    if(!visible && nearest>=0){
        SpaceVec d=spaceSub(m->ship[nearest].pos,p->pos);
        float a=atan2f(-spaceDot(d,v->up),spaceDot(d,v->right));
        glPushMatrix();glTranslatef(width*.5f,120,0);glRotatef(a*57.29578f,0,0,1);
        hudInk(HUD_FIRE);
        glBegin(GL_TRIANGLES);
        glVertex2i(59,0);glVertex2i(51,-4);glVertex2i(51,4);
        glEnd();glPopMatrix();
    }
}
static void spaceRadar(const SpaceMatch *m,const SpaceShip *p,float scale){
    const float x=37,y=202,r=25;
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0,.025f,.08f,.63f);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x,y);
    for(int i=0;i<=40;i++)glVertex2f(x+r*cosf(i*.15707963f),y+r*sinf(i*.15707963f));
    glEnd();
    glDisable(GL_BLEND);
    glLineWidth(fmaxf(1,scale*.65f));
    hudInk(0x7098ba);glBegin(GL_LINE_LOOP);
    for(int i=0;i<40;i++)glVertex2f(x+r*cosf(i*.15707963f),y+r*sinf(i*.15707963f));
    glEnd();
    glBegin(GL_LINE_STRIP);
    glVertex2f(x-17,y-18);glVertex2f(x,y);glVertex2f(x+17,y-18);
    glEnd();
    SpaceVec f=sfHeading(p),right=spaceRight(p->yaw);
    for(int i=0;i<SPACE_SEATS;i++){
        if(i==sortie.seat || !spaceFlying(m->ship+i))continue;
        SpaceVec d=spaceSub(m->ship[i].pos,p->pos);
        float dx=spaceDot(d,right),dy=-spaceDot(d,f);
        float s=(r-2)/fmaxf(840,hypotf(dx,dy));
        int enemy=(sortie.seat^i)&1;
        hudBlip(x+s*dx,y+s*dy,i==p->target?2:1.1f,enemy?HUD_FIRE:HUD_BLUE);
    }
    hudBlip(x,y,1.75f,HUD_GOLD);
}
static void spaceInstruments(const SpaceMatch *m,const SpaceView *v,int width,float scale){
    const SpaceShip *p=m->ship+sortie.seat;
    int right=width-12,mid=width/2;
    char text[64];
    if(p->hp && p->hit){
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(1,.08f,.02f,.02f*p->hit);glRecti(0,0,width,240);
        glDisable(GL_BLEND);
    }
    int team=sortie.seat&1;
    if(sortie.story){
        if(m->breach[1]){
            snprintf(text,sizeof text,"Detonation  %d s",(m->breach[1]+SPACE_HZ-1)/SPACE_HZ);
            hudLabel(text,mid,23,0,190,FONT_BIG,HUD_FIRE);
        }
    }else{
        snprintf(text,sizeof text,"%s  %d",spaceTeams[team],m->tickets[team]);
        hudLabel(text,12,23,-1,mid-44,FONT_BIG,HUD_BLUE);
        snprintf(text,sizeof text,"%d  %s",m->tickets[1-team],spaceTeams[1-team]);
        hudLabel(text,right,23,1,mid-44,FONT_BIG,HUD_FIRE);
        snprintf(text,sizeof text,"%d:%02d",m->tick/(SPACE_HZ*60),m->tick/SPACE_HZ%60);
        hudLabel(text,mid,20,0,56,FONT_SMALL,HUD_ICE);
        if(m->assault)spaceDamageReport(m,width);
    }
    if(!p->hp){
        if(m->assault && p->respawn==1 && sbFreePad(m,team,0,0)<0)
            strcpy(text,"Waiting for a free pad");
        else snprintf(text,sizeof text,"Respawning in %d",(p->respawn+SPACE_HZ-1)/SPACE_HZ);
        hudLabel(text,mid,83,0,200,FONT_BIG,HUD_GOLD);
        snprintf(text,sizeof text,"%d kills     %d lost",p->kills,p->deaths);
        hudLabel(text,mid,101,0,180,FONT_SMALL,HUD_ICE);
        return;
    }
    if(p->mode!=SPACE_FLYING){
        spaceDeckHud(m,v,p,width,scale);
        return;
    }
    spaceScope(m,v,p,width,scale);
    if(!sortie.story)spaceRadar(m,p,scale);
    spaceMeter(right,193,"Hull",p->hp,p->hp>25?HUD_GREEN:HUD_FIRE);
    spaceMeter(right,207,"Boost",p->energy,p->boost?HUD_GOLD:HUD_BLUE);
    if(!sortie.story)spaceMeter(right,221,"Missile",spaceOperational(m,team,SPACE_MAGAZINE)?
               100-100*p->missile/SPACE_RELOAD:0,p->missile?HUD_BLUE:HUD_GOLD);
    snprintf(text,sizeof text,"%.0f m/s",p->speed*SPACE_HZ);
    hudLabel(text,mid,225,0,72,FONT_SMALL,HUD_ICE);
    int warning=0;
    for(int i=0;i<SPACE_SHOTS;i++)
        if(m->shot[i].life && m->shot[i].target==sortie.seat)warning=1;
    int warnY=m->assault?52:43,room=m->assault?width-242:160;
    if(warning)hudLabel("Missile incoming",mid,warnY,0,room,FONT_SMALL,HUD_FIRE);
    else if(spaceLength(p->pos)>spaceRadius(m)-180 && spaceDot(p->pos,sfHeading(p))>0)
        hudLabel("Turn back",mid,warnY,0,room,FONT_SMALL,HUD_GOLD);
    else if(p->shield)hudLabel("Shields up",mid,warnY,0,room,FONT_SMALL,HUD_BLUE);
}
#endif
