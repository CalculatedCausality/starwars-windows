#ifndef NATIVE_SPACE_FLEET_H
#define NATIVE_SPACE_FLEET_H

#include "battle.h"
#include "crew.h"

/* Display lists bind their own texture names. Keep both allocations alive
   together, leaving the editor's selected level untouched between calls. */
typedef struct {
    EdPreview *models;
    Material *textures;
    unsigned count,textureCount;
    int players[4];
} SpaceBank;
static SpaceBank spaceBanks[2];
static const int spaceFighters[]={1,10},spaceCarriers[]={20,3};

static void spaceSwapBank(SpaceBank *bank){
    SpaceBank old={edPreviews,edTextures,edPreviewCount,edTextureCount,{0}};
    memcpy(old.players,edPlayers,sizeof edPlayers);
    edPreviews=bank->models;edTextures=bank->textures;
    edPreviewCount=bank->count;edTextureCount=bank->textureCount;
    memcpy(edPlayers,bank->players,sizeof edPlayers);
    *bank=old;
}
static void spaceFleetFree(void){
    spaceCrewFree();
    for(int i=0;i<2;i++){
        spaceSwapBank(spaceBanks+i);
        editorModelsFree();
        spaceSwapBank(spaceBanks+i);
    }
}
static int spaceLoadBank(int i,int crew,char error[160]){
    static const char *names[]={"QUEEN","FEDSHIP"};
    char path[64];
    snprintf(path,sizeof path,"modding/extracted/%s.LVL",names[i]);
    FILE *f=fopen(path,"rb");
    long n=f && !fseek(f,0,SEEK_END)?ftell(f):-1;
    unsigned char *data=n>0 && n<=16*1024*1024?malloc(n):NULL;
    int ok=data && !fseek(f,0,SEEK_SET) && fread(data,1,n,f)==(size_t)n;
    if(f)fclose(f);
    if(!ok)snprintf(error,160,"Could not read %s.",path);
    else{
        spaceSwapBank(spaceBanks+i);
        ok=editorModelsLoad(data,(unsigned)n,names[i],0,NULL,error);
        if(ok && crew)ok=spaceCrewLoad(i,data,(unsigned)n,error);
        int indices[]={spaceFighters[i],spaceCarriers[0],spaceCarriers[1]};
        for(int j=0;ok && j<(i?3:1);j++){
            float lo[3],hi[3];
            int k=indices[j];
            ok=editorModelBounds(k,lo,hi) && hi[0]>lo[0];
            if(!ok)snprintf(error,160,"Missing ship %d in %s.",k,path);
        }
        spaceSwapBank(spaceBanks+i);
    }
    free(data);
    return ok;
}
static int spaceFleetLoad(char error[160]){
    spaceFleetFree();
    for(int i=0;i<2;i++)if(!spaceLoadBank(i,1,error)){spaceFleetFree();return 0;}
    return 1;
}

static void spaceHullState(void){
    glPushAttrib(GL_ENABLE_BIT|GL_TRANSFORM_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|
                 GL_CURRENT_BIT|GL_TEXTURE_BIT|GL_LIGHTING_BIT);
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_BLEND);
    glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.45f);
    glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glColor4f(1,1,1,1);
}
static void spaceHull(int team,int carrier){
    const EdPreview *p=carrier?spaceBanks[1].models+spaceCarriers[team]:
                               spaceBanks[team].models+spaceFighters[team];
    float span=p->high[0]-p->low[0];
    if(carrier)for(int i=1;i<3;i++)span=fmaxf(span,p->high[i]-p->low[i]);
    float scale=(carrier?1.f:14.f)/span;
    glPushMatrix();
    /* drdfitr bone 1 starts pitched down a quarter turn in animation 0.
       The long wing prongs and the nabfitr nose both point along local +Y. */
    if(!carrier && team)glRotatef(90,1,0,0);
    glScalef(scale,scale,scale);
    glTranslatef(p->dx-.5f*(p->low[0]+p->high[0]),
                 p->dy-.5f*(p->low[1]+p->high[1]),
                 p->dz-.5f*(p->low[2]+p->high[2]));
    glCallList(p->list);
    glPopMatrix();
}
static void spaceCarrier(int team){
    spaceHullState();
    spaceHull(team,1);
    glPopAttrib();
}
static void spaceHangar(int team,float angle){
    spaceHullState();
    glPushMatrix();
    glRotatef(-57.29578f*angle,0,0,1);
    spaceHull(team,0);
    glPopMatrix();
    glPopAttrib();
}
static void spaceShipPose(const SpaceShip *s){
    glTranslatef(s->pos.x,s->pos.y,s->pos.z);
    glRotatef(-57.29578f*s->yaw,0,0,1);
    glRotatef(57.29578f*s->pitch,1,0,0);
    glRotatef(57.29578f*s->bank,0,1,0);
}

static const SpaceVec spacePlumes[]={{.12f,.57f,1},{1,.16f,.055f}};
static const SpaceVec spaceWhite={1,1,1},spaceFirelight={1,.37f,.055f};
static void spaceTint(SpaceVec rgb,float a){glColor4f(rgb.x,rgb.y,rgb.z,a);}
static void spaceVertex(SpaceVec p){glVertex3f(p.x,p.y,p.z);}

/* Soft sprite in the plane spanned by u,v. Also used for engine apertures. */
static void spaceGlow(SpaceVec p,SpaceVec u,SpaceVec v,float radius,SpaceVec rgb,float a){
    glBegin(GL_TRIANGLE_FAN);
    spaceTint(rgb,a);spaceVertex(p);
    spaceTint(rgb,0);
    for(int j=0;j<=16;j++){
        float t=j*.39269908f;
        spaceVertex(spaceAdd(p,spaceAdd(spaceScale(u,radius*cosf(t)),spaceScale(v,radius*sinf(t)))));
    }
    glEnd();
}
static void spaceBeam(SpaceVec head,SpaceVec tail,SpaceVec side,SpaceVec rgb,float a){
    glBegin(GL_TRIANGLE_STRIP);
    for(int i=-1;i<=1;i++){
        SpaceVec offset=spaceScale(side,(float)i);
        spaceTint(rgb,i?0:a);spaceVertex(spaceAdd(head,offset));
        spaceTint(rgb,0);spaceVertex(spaceAdd(tail,offset));
    }
    glEnd();
}
static void spaceJets(const SpaceShip *s,int index,int tick,float distance){
    int team=index&1;
    SpaceVec rgb=spacePlumes[team],x={1,0,0},z={0,0,1};
    /* Frame-zero nozzle centres relative to the bounding box midpoint.
       The yellow fighter's long aft needles run through the hot cores. */
    float power=fminf(1,s->speed/6.f); /* metres per tick, full cruise */
    float reach=4+5*power+(s->boost?8:0);
    for(int side=-1;side<=1;side+=2){
        float pulse=1+.085f*sinf(tick*1.37f+index*3+side);
        SpaceVec p=team?(SpaceVec){side*1.16f,-9.38f,.25f}:
                        (SpaceVec){side*6.06f,4.12f,-.62f};
        float r=(team?.83f:.65f)*pulse*(s->boost?1.34f:1);
        SpaceVec tail=p;tail.y-=reach*pulse;
        spaceGlow(p,x,z,3*r,rgb,.63f);
        spaceGlow(p,x,z,r,spaceWhite,1);
        for(int j=0;j<2;j++){
            SpaceVec axis=j?z:x;
            spaceBeam(p,tail,spaceScale(axis,r*1.6f),rgb,.76f);
            spaceBeam(p,spaceAdd(p,spaceScale(spaceSub(tail,p),.55f)),
                      spaceScale(axis,r*.55f),spaceWhite,.69f);
        }
        for(int j=0;j<5;j++){
            float age=((tick+index+side+2*j+11)%10)*.1f;
            SpaceVec q=p;q.y-=reach*age;
            spaceGlow(q,x,z,r*(1.2f-.8f*age),rgb,.62f*(1-age));
        }
        if(distance>160)spaceGlow(p,x,z,fminf(7,distance*.006f),rgb,.68f);
    }
}
static void spaceImpact(const SpaceShip *s,int index,int tick,SpaceVec u,SpaceVec v){
    if(s->hp>0){
        float hit=fminf(1,s->hit*.2f);
        SpaceVec rgb=hit>0?spaceFirelight:(SpaceVec){.19f,.71f,1};
        float a=hit>0?.77f*hit:.34f*fminf(1,s->shield*.12f);
        float r=10+.28f*sinf(tick*.35f);
        spaceGlow(s->pos,u,v,r*1.6f,rgb,a*.45f);
        glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=48;i++){
            float t=i*.130899694f;
            SpaceVec dir=spaceAdd(spaceScale(u,cosf(t)),spaceScale(v,sinf(t)));
            spaceTint(rgb,0);spaceVertex(spaceAdd(s->pos,spaceScale(dir,r-2.3f)));
            spaceTint(rgb,a);spaceVertex(spaceAdd(s->pos,spaceScale(dir,r)));
        }
        glEnd();
        return;
    }
    float age=(SPACE_RESPAWN-s->respawn)/(1.25f*SPACE_HZ);
    if(age<0 || age>=1)return;
    float fade=1-age;
    spaceGlow(s->pos,u,v,15+age*46,spaceFirelight,fade);
    spaceGlow(s->pos,u,v,13*fade,spaceWhite,fade);
    for(int j=0;j<26;j++){
        float t=j*2.4f+index;
        float z=(j-12.5f)/13,xy=sqrtf(1-z*z);
        SpaceVec dir={xy*cosf(t),xy*sinf(t),z};
        float d=(4+age*(58-23*age))*(.55f+.11f*(j%7));
        SpaceVec p=spaceAdd(s->pos,spaceScale(dir,d));
        spaceGlow(p,u,v,4*fade,spaceFirelight,fade);
        spaceBeam(p,spaceSub(p,spaceScale(dir,8*age)),spaceScale(u,1.5f),spaceFirelight,fade);
        spaceGlow(p,u,v,1.5f*fade,spaceWhite,fade);
    }
}
static void spaceOrdnance(const SpaceShot *shot,SpaceVec u,SpaceVec v,float distance){
    int missile=shot->target>=0;
    SpaceVec rgb=missile?spaceFirelight:spacePlumes[shot->owner&1];
    SpaceVec p=shot->pos;
    SpaceVec dir=spaceScale(shot->vel,1/fmaxf(.001f,spaceLength(shot->vel)));
    SpaceVec tail=spaceSub(p,spaceScale(dir,missile?32:19));
    float r=(missile?1.25f:.63f)+fminf(2.4f,distance*.002f);
    for(int i=0;i<2;i++){
        SpaceVec axis=i?v:u;
        spaceBeam(p,tail,spaceScale(axis,2*r),rgb,.92f);
        spaceBeam(p,tail,spaceScale(axis,.56f*r),spaceWhite,1);
    }
    spaceGlow(p,u,v,3*r,rgb,.92f);
    spaceGlow(p,u,v,r,spaceWhite,1);
    if(missile)for(int j=1;j<=7;j++)
        spaceGlow(spaceSub(p,spaceScale(dir,4.f*j)),u,v,r*(1+.4f*j),rgb,.56f-.07f*j);
}
static void spaceFleetDraw(const SpaceMatch *m,int seat,SpaceVec camera){
    spaceHullState();
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    glDisable(GL_FOG);
    GLfloat view[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    SpaceVec u={view[0],view[4],view[8]},v={view[1],view[5],view[9]};
    for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=m->ship+i;
        if(s->hp<=0)continue;
        if(s->mode!=SPACE_FOOT && i==seat && spaceLength(spaceSub(camera,s->pos))<15)continue;
        glPushMatrix();
        if(s->mode==SPACE_FOOT){
            SpaceVec parked=spaceWorld(s->base,spacePad(s->pad));
            glTranslatef(parked.x,parked.y,parked.z);
            if(s->base)glRotatef(180,0,0,1);
        }else spaceShipPose(s);
        spaceHull(i&1,0);
        glPopMatrix();
    }
    glShadeModel(GL_SMOOTH);
    glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    glDepthMask(GL_FALSE);
    for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=m->ship+i;
        if(spaceAboard(s))continue;
        if(i==seat && s->hp && spaceLength(spaceSub(camera,s->pos))<15)continue;
        if(s->hp>0){
            glPushMatrix();
            spaceShipPose(s);
            spaceJets(s,i,m->tick,spaceLength(spaceSub(camera,s->pos)));
            glPopMatrix();
        }
        if(s->respawn || s->hit || s->shield)
            spaceImpact(s,i,m->tick,u,v);
    }
    for(int i=0;i<SPACE_SHOTS;i++){
        const SpaceShot *shot=m->shot+i;
        if(shot->life<=0)continue;
        float distance=spaceLength(spaceSub(camera,shot->pos));
        if(shot->owner!=seat && distance<4)continue;
        spaceOrdnance(shot,u,v,distance);
    }
    glPopAttrib();
}
#endif
