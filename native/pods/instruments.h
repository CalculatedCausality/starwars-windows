#ifndef NATIVE_POD_INSTRUMENTS_H
#define NATIVE_POD_INSTRUMENTS_H

#include "../hud_text.h"

static void podTime(int ticks,int x,int y,int face,unsigned ink){
    char text[32];
    if(ticks<0)ticks=0;
    snprintf(text,sizeof text,"%d:%02d.%02d",ticks/(60*POD_HZ),
             ticks/POD_HZ%60,ticks%POD_HZ*100/POD_HZ);
    hudLabel(text,x,y,1,face==FONT_BIG?96:66,face,ink);
}

static void podCourse(const PodRace *r,float pixelScale){
    enum { N=192 };
    if(r->length<=0)return;
    float x[N],y[N],left=0,right=0,top=0,bottom=0;
    for(int i=0;i<N;i++){
        PodRoad road=podRoad(r->length*i/N);
        x[i]=road.x;y[i]=-road.y;
        if(!i || x[i]<left)left=x[i];
        if(!i || x[i]>right)right=x[i];
        if(!i || y[i]<top)top=y[i];
        if(!i || y[i]>bottom)bottom=y[i];
    }
    float scale=62.f/fmaxf(1.f,fmaxf(right-left,bottom-top));
    float dx=13-left*scale,dy=226-bottom*scale;
    for(int pass=0;pass<2;pass++){
        glLineWidth(fmaxf(1.f,pixelScale*(pass?1.f:2.5f)));
        hudInk(pass?HUD_ICE:0x081322);
        glBegin(GL_LINE_LOOP);
        for(int i=0;i<N;i++)glVertex2f(dx+x[i]*scale,dy+y[i]*scale);
        glEnd();
    }
    hudBlip(dx+x[0]*scale,dy+y[0]*scale,2.2f,HUD_GREEN);
    for(int i=POD_COUNT-1;i>=0;i--){
        const Pod *p=r->pod+i;
        float distance=fmodf(p->distance,r->length);
        PodRoad road=podRoad(distance<0?distance+r->length:distance);
        hudBlip(dx+(road.x+p->side*road.rx)*scale,dy-(road.y+p->side*road.ry)*scale,
                i?1.4f:2.8f,i?HUD_FIRE:HUD_GOLD);
    }
}

static void podEngine(const Pod *p,int right){
    char speed[24];
    snprintf(speed,sizeof speed,"%.0f",p->speed);
    hudLabel("Speed",right-46,194,1,45,FONT_SMALL,HUD_BLUE);
    hudLabel(speed,right,194,1,42,FONT_BIG,HUD_ICE);
    hudLabel("Heat",right-65,211,1,34,FONT_SMALL,HUD_BLUE);
    /* Same inset and bar travel as the player's health display. */
    u8 frame[3]={116,150,174},bar[3]={196,135,32};
    drawOverlaySprite(right-62,201,0,58,frame);
    int fill=(int)(52*p->heat+.5f);
    if(fill>0){
        if(p->hot || p->heat>=.8f)bar[1]=36;
        drawOverlaySprite(right-57,203,(fill<3?3:fill)-51,59,bar);
    }
    const char *state=p->hot?"Overheated":p->boosting?"Boosting":"Boost";
    hudLabel(state,right,227,1,95,FONT_SMALL,
             p->hot?HUD_FIRE:p->boosting?HUD_GREEN:HUD_BLUE);
}

static void podControls(int mid,int y){
    hudLabel("W / Up  Throttle     S / Down  Brake",mid,y,0,282,FONT_SMALL,HUD_ICE);
    hudLabel("A / D or arrows  Steer     Space  Boost     Esc  Pause",
             mid,y+14,0,292,FONT_SMALL,HUD_ICE);
}

static void podRaceMenu(const PodRace *r,int width,int campaign){
    int mid=width/2,result=r->phase==POD_RESULT;
    const Pod *p=r->pod;
    const char *leave=campaign?"Continue story":"Back to title";
    const char *rows[]={result?"Race again":"Resume",result?leave:"Restart race",leave};
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(.01f,.025f,.08f,.72f);
    glRecti(0,0,width,240);
    glDisable(GL_BLEND);
    if(result){
        char text[32];
        snprintf(text,sizeof text,"Place %d/%d",podRank(r,0),POD_COUNT);
        hudLabel(text,mid,38,0,180,FONT_BIG,HUD_GOLD);
        hudLabel("Time",mid-76,66,-1,50,FONT_BIG,HUD_ICE);
        podTime(p->split[POD_LAPS-1],mid+76,66,FONT_BIG,HUD_ICE);
        int previous=0;
        for(int i=0;i<POD_LAPS;i++){
            snprintf(text,sizeof text,"Lap %d",i+1);
            hudLabel(text,mid-76,85+i*14,-1,60,FONT_SMALL,HUD_BLUE);
            podTime(p->split[i]-previous,mid+76,85+i*14,FONT_SMALL,HUD_ICE);
            previous=p->split[i];
        }
    }else{
        hudLabel("Paused",mid,44,0,180,FONT_BIG,HUD_ICE);
        podControls(mid,170);
    }
    for(int i=0;i<(result?2:3);i++){
        int y=(result?150:79)+i*24;
        if(i==r->row){
            glBegin(GL_TRIANGLES);
            hudInk(HUD_GOLD);
            glVertex2i(mid-83,y-11);glVertex2i(mid-76,y-6);glVertex2i(mid-83,y-1);
            glEnd();
        }
        hudLabel(rows[i],mid-68,y,-1,155,FONT_BIG,i==r->row?HUD_GOLD:HUD_ICE);
    }
    hudLabel("Arrows to choose     Enter to select",mid,216,0,280,FONT_SMALL,HUD_BLUE);
}

static void podInstruments(const PodRace *r,int w,int h,int campaign){
    if(w<=0 || h<=0)return;
    int width=hudWidth(w,h),mid=width/2,right=width-12;
    hudBegin(width);
    if(r->phase==POD_PAUSE || r->phase==POD_RESULT){
        podRaceMenu(r,width,campaign);
    }else{
        char text[32];
        const Pod *p=r->pod;
        snprintf(text,sizeof text,"Place %d/%d",podRank(r,0),POD_COUNT);
        hudLabel(text,12,25,-1,100,FONT_BIG,HUD_GOLD);
        snprintf(text,sizeof text,"Lap %d/%d",p->laps<POD_LAPS?p->laps+1:POD_LAPS,POD_LAPS);
        hudLabel(text,12,41,-1,85,FONT_SMALL,HUD_ICE);
        podTime(r->tick,right,25,FONT_BIG,HUD_ICE);
        if(r->tick>=0){
            podCourse(r,h/240.f);
            podEngine(p,right);
        }
        if(r->tick<POD_HZ/2){
            if(r->tick<0){
                snprintf(text,sizeof text,"%d",1+(-r->tick-1)/POD_HZ);
                podControls(mid,211);
            }
            glPushMatrix();glTranslatef(mid,42,0);glScalef(2,2,1);
            hudLabel(r->tick<0?text:"Go",0,0,0,50,FONT_BIG,r->tick<0?HUD_GOLD:HUD_GREEN);
            glPopMatrix();
        }
    }
    hudEnd();
}

#endif
