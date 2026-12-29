#ifndef NATIVE_SPACE_BOARDING_ART_H
#define NATIVE_SPACE_BOARDING_ART_H

#include "deck.h"

/* Snapshot the poses once. Draw all the opaque crew before any additive
   flashes so a closer pilot can mask a shot behind their back. */
typedef struct {
    SpaceVec feet,dir,end;
    int faction,phase,walking,aim,flash,hit,dead,age;
} SpaceBoarder;

static void spaceDeckShade(SpaceVec p,float width,float length,float alpha){
    SpaceVec x={width,0,0},y={0,length,0},ink={.014f,.023f,.055f};
    p.z=.012f;
    glEnable(GL_POLYGON_OFFSET_FILL);
    spaceGlow(p,x,y,1.45f,ink,alpha*.58f);
    spaceGlow(p,x,y,.86f,ink,alpha);
    glDisable(GL_POLYGON_OFFSET_FILL);
}

static void spaceBoarderPose(const SpaceBoarder *b,SpaceVec camera){
    SpaceVec p=b->feet;
    float fall=fminf(1,b->age/14.f),sink=fmaxf(0,(b->age-20)/12.f);
    SpaceVec shade=p;
    shade.x-=.78f*fall*b->dir.x;
    shade.y-=.78f*fall*b->dir.y;
    spaceDeckShade(shade,.59f+fall*.47f,.66f+fall*.4f,.76f*(1-sink));
    /* The chase camera can be pushed into the pilot at a bulkhead. */
    SpaceVec eyeDelta=spaceSub(camera,p);
    if(eyeDelta.z<2.05f && eyeDelta.x*eyeDelta.x+eyeDelta.y*eyeDelta.y<.36f)return;
    glPushMatrix();
    glTranslatef(p.x,p.y,p.z+.23f*fall-.8f*sink);
    glRotatef(-57.29578f*atan2f(b->dir.x,b->dir.y),0,0,1);
    if(b->dead)glRotatef(90*fall*fall,1,0,0);
    spaceCrewDraw(b->faction,b->phase,b->walking,b->aim);
    glPopMatrix();
}

static void spaceBoarderFire(const SpaceBoarder *b,SpaceVec camera,SpaceVec u,SpaceVec v){
    SpaceVec chest=b->feet;
    chest.z+=1.3f;
    if(b->hit>0){
        float a=fminf(1,b->hit*.16f);
        spaceGlow(chest,u,v,.69f,spaceFirelight,.78f*a);
        spaceGlow(chest,u,v,.29f,spaceWhite,.82f*a);
    }
    if(b->flash<=0 || b->flash>5)return;
    SpaceVec rgb=spacePlumes[b->faction],end=b->end;
    float a=b->flash*.2f;
    SpaceVec start=spaceAdd(chest,spaceScale(b->dir,
                         fminf(.84f,.65f*spaceLength(spaceSub(end,chest)))));
    SpaceVec d=spaceSub(end,start),eyeRay=spaceSub(camera,start);
    SpaceVec side={d.y*eyeRay.z-d.z*eyeRay.y,d.z*eyeRay.x-d.x*eyeRay.z,
                   d.x*eyeRay.y-d.y*eyeRay.x};
    float len=spaceLength(side);
    side=len>.0001f?spaceScale(side,1/len):u;
    /* Keep the leading edge at the actual hit. Retract the trail in
       three frames and let the flecks burn out over the last two. */
    if(b->flash>=3){
        SpaceVec tail=spaceAdd(start,spaceScale(d,(5-b->flash)*.37f));
        float width=.084f+fminf(.1f,spaceLength(eyeRay)*.0016f);
        spaceBeam(end,tail,spaceScale(side,width),rgb,a);
        spaceBeam(tail,end,spaceScale(side,width),rgb,a);
        spaceBeam(end,tail,spaceScale(side,width*.36f),spaceWhite,a);
        spaceBeam(tail,end,spaceScale(side,width*.36f),spaceWhite,a);
        spaceGlow(start,u,v,.34f*a,rgb,a);
        spaceGlow(start,u,v,.14f*a,spaceWhite,a);
    }
    spaceGlow(end,u,v,.49f,rgb,a);
    spaceGlow(end,u,v,.21f*a,spaceWhite,a);
    for(int k=0;k<5;k++){
        float t=b->phase+b->flash+k*2.4f;
        SpaceVec spoke=spaceAdd(spaceScale(u,cosf(t)),spaceScale(v,sinf(t)));
        SpaceVec tip=spaceAdd(end,spaceScale(spoke,(.9f-.69f*a)*(.6f+.1f*k)));
        spaceBeam(tip,end,spaceScale(k&1?u:v,.058f),spaceFirelight,a);
    }
}

static void spaceBoardersDraw(const SpaceMatch *m,int team,SpaceVec camera){
    SpaceBoarder crew[SPACE_SEATS+SPACE_GUARDS];
    int count=0;
    glPushAttrib(GL_ENABLE_BIT|GL_TRANSFORM_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|
                 GL_CURRENT_BIT|GL_LIGHTING_BIT|GL_POLYGON_BIT);
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_TEXTURE_2D);glDisable(GL_LIGHTING);glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);glDisable(GL_FOG);glShadeModel(GL_SMOOTH);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-.05f,-10);
    for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=m->ship+i;
        if(s->base!=team || s->mode==SPACE_FLYING)continue;
        SpaceVec p=spaceLocal(team,s->pos);
        if(s->hp>0){
            SpaceVec ship=spaceAboard(s)?spacePad(s->pad):p;
            float alpha=fminf(1,ship.y/12)*fminf(1,(19-ship.z)/16);
            if(alpha>0)spaceDeckShade(ship,7.4f,9.1f,.68f*alpha);
        }
        if(s->mode!=SPACE_FOOT)continue;
        int dead=s->hp<=0,age=dead?SPACE_RESPAWN-s->respawn:0;
        if(age>=32)continue;
        SpaceVec dir=spaceDeckDir(team,spaceForward(s->yaw,s->pitch));
        crew[count++]=(SpaceBoarder){p,dir,spaceLocal(team,s->beam),i&1,
            m->tick+7*i,!dead && s->speed>0,!dead && s->laser>0,
            dead?0:s->laser,dead?7-age:s->hit,dead,age};
    }
    for(int j=0;j<SPACE_GUARDS;j++){
        const SpaceGuard *g=&m->guard[team][j];
        int dead=g->hp<=0,age=dead?SPACE_GUARD_WAIT-g->respawn:0;
        if(age>=32)continue;
        /* Freeze the patrol at the tick of death. */
        int tick=m->tick-age;
        SpaceVec p=spaceWatch(j,tick),end=spaceLocal(team,g->beam);
        float step=spaceWatch(j,tick+1).x-p.x;
        SpaceVec dir={step<0?-1:1,0,0};
        if(g->cooldown>0){
            SpaceVec delta=spaceSub(end,p);
            delta.z-=1.3f;
            dir=sfUnit(delta);
        }
        crew[count++]=(SpaceBoarder){p,dir,end,team,tick+7*j,
            !dead && fabsf(step)>.015f,!dead && g->cooldown>0,
            dead?0:g->cooldown-40,dead?7-age:g->hit,dead,age};
    }
    for(int i=0;i<count;i++)spaceBoarderPose(crew+i,camera);
    GLfloat view[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    SpaceVec u={view[0],view[4],view[8]},v={view[1],view[5],view[9]};
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    for(int i=0;i<count;i++)spaceBoarderFire(crew+i,camera,u,v);
    glPopAttrib();
}
#endif
