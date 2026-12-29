#ifndef NATIVE_SPACE_SYSTEMS_ART_H
#define NATIVE_SPACE_SYSTEMS_ART_H
#include "deck.h"
#include "shipyard.h"

/* The model bank owns the plating. The lathe and panel primitives also
   work without it, so a missing optional tile never hides a target. */
static void sysTile(int tile){
    const SpaceBank *b=spaceBanks+1;
    if(tile>=0 && b->textures && (unsigned)tile<b->textureCount && b->textures[tile].id){
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,b->textures[tile].id);
    }else glDisable(GL_TEXTURE_2D);
}
static void sysPanel(SpaceVec a,SpaceVec b,SpaceVec c,SpaceVec d,SpaceVec rgb){
    spaceTint(rgb,1);
    glTexCoord2f(0,0);spaceVertex(a);glTexCoord2f(1,0);spaceVertex(b);
    glTexCoord2f(1,1);spaceVertex(c);glTexCoord2f(0,1);spaceVertex(d);
}
static void sysBlock(float x,float y,float z,float w,float d,float h,int tile,SpaceVec rgb){
    SpaceVec p[8];
    for(int i=0;i<8;i++)p[i]=scV(x+(i&1?w:-w)*.5f,y+(i&2?d:-d)*.5f,z+(i&4?h:-h)*.5f);
    sysTile(tile);
    glBegin(GL_QUADS);
    sysPanel(p[0],p[1],p[5],p[4],rgb);
    sysPanel(p[3],p[2],p[6],p[7],spaceScale(rgb,.72f));
    sysPanel(p[2],p[0],p[4],p[6],spaceScale(rgb,.81f));
    sysPanel(p[1],p[3],p[7],p[5],spaceScale(rgb,.59f));
    sysPanel(p[4],p[5],p[7],p[6],rgb);
    sysPanel(p[2],p[3],p[1],p[0],spaceScale(rgb,.51f));
    glEnd();
}
static void sysDrum(float lo,float hi,float r,float R,int tile,SpaceVec rgb){
    static const float wave[]={1,.8660254f,.5f,0,-.5f,-.8660254f,-1,-.8660254f,-.5f,0,.5f,.8660254f,1,.8660254f,.5f,0};
    sysTile(tile);
    glBegin(GL_QUADS);
    for(int i=0;i<12;i++){
        float x=wave[i],y=wave[i+3],u=wave[i+1],v=wave[i+4];
        float shade=.76f-.11f*(x+y)+.1f*x*y;
        sysPanel(scV(r*x,r*y,lo),scV(r*u,r*v,lo),scV(R*u,R*v,hi),scV(R*x,R*y,hi),
                 spaceScale(rgb,shade));
    }
    glEnd();
    for(int j=0;j<2;j++){
        float radius=j?R:r,z=j?hi:lo;
        glBegin(GL_TRIANGLE_FAN);
        spaceTint(spaceScale(rgb,j?1:.48f),1);
        glTexCoord2f(.5f,.5f);glVertex3f(0,0,z);
        for(int i=0;i<=12;i++){
            float x=wave[i],y=wave[i+3];
            glTexCoord2f(.5f+.5f*x,.5f+.5f*y);glVertex3f(radius*x,radius*y,z);
        }
        glEnd();
    }
}
static void sysLight(void){
    glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);
}
static void sysSolid(void){
    glDisable(GL_BLEND);glDepthMask(GL_TRUE);
}

/* Two gimbals with open centres, each with an interrupted luminous track. */
static void sysShield(float t,SpaceVec metal,SpaceVec light){
    glPushMatrix();
    glTranslatef(0,0,3.07f);
    glRotatef(t*2,0,0,1);
    sysDrum(-1.48f,0,.18f,1.06f,-1,light);
    sysDrum(0,1.48f,1.06f,.18f,-1,spaceScale(light,1.36f));
    sysDrum(-.11f,.11f,1.12f,1.12f,213,metal);
    for(int j=0;j<2;j++){
        float r=1.75f+.46f*j;
        glPushMatrix();
        glRotatef((j?-3:1)*t,0,0,1);
        glRotatef(j?66:108,1,0,0);
        glRotatef(t,0,0,1);
        for(int i=0;i<16;i++){
            glRotatef(22.5f,0,0,1);
            sysBlock(0,-r,0,.4f*r,.25f,.29f,i%4?248:215,metal);
            if(i%4)sysBlock(0,-r-.13f,0,.36f*r,.035f,.1f,-1,light);
        }
        glPopMatrix();
    }
    glPopMatrix();
}

static void sysReactor(float t,SpaceVec metal,SpaceVec light){
    sysDrum(.65f,5,.9f,.9f,-1,light);
    for(int i=0;i<6;i++){
        float z=1.22f+i*.61f+.11f*sinf(t*.07f+i);
        sysDrum(z,z+.16f,1.32f,1.16f,213,metal);
        sysDrum(z+.16f,z+.22f,1.17f,1.17f,-1,spaceScale(light,1.55f));
    }
    sysDrum(4.85f,5.25f,1.35f,2.26f,215,metal);
    sysDrum(5.25f,5.66f,2.26f,1.8f,252,metal);
    for(int i=0;i<4;i++){
        glPushMatrix();
        glRotatef(45+90*i,0,0,1);
        sysBlock(0,-2,2.95f,.66f,.67f,4.58f,121,metal);
        for(int k=-1;k<=1;k+=2){
            glPushMatrix();
            glTranslatef(k*.45f,-2,0);
            sysDrum(.65f,5.19f,.12f,.12f,248,metal);
            sysDrum(1,1.48f,.18f,.18f,213,metal);
            glPopMatrix();
        }
        sysBlock(0,-2.35f,3,.16f,.05f,3.2f,-1,light);
        glPopMatrix();
    }
}

/* Breech carousel indexes a shell at a time, pausing at the feed slot. */
static void sysMagazine(float t,SpaceVec metal,SpaceVec light){
    sysDrum(.6f,5.46f,1.08f,.77f,121,metal);
    sysDrum(5.46f,5.65f,.81f,.81f,-1,light);
    glPushMatrix();
    glRotatef(t-7.16197f*sinf(t*.13962634f),0,0,1);
    for(int i=0;i<8;i++){
        glRotatef(45,0,0,1);
        glPushMatrix();
        glTranslatef(0,-1.82f,0);
        sysDrum(.62f,1.62f,.63f,.6f,215,metal);
        sysDrum(1.62f,4.14f,.53f,.53f,248,metal);
        sysDrum(1.85f,2.53f,.56f,.56f,-1,light);
        sysDrum(3.77f,4.1f,.57f,.57f,213,metal);
        sysDrum(4.14f,4.97f,.54f,.19f,-1,light);
        sysBlock(0,-.53f,3.17f,.32f,.1f,.78f,179,metal);
        glPopMatrix();
    }
    glPopMatrix();
}

static void sysPlant(int part,const SpaceSystem *s,float t,SpaceVec metal,SpaceVec light){
    sysDrum(.015f,.34f,3,2.86f,252,metal);
    sysDrum(.34f,.65f,2.81f,2.55f,215,metal);
    sysDrum(.65f,.76f,2.56f,2.56f,-1,light);
    sysDrum(.76f,1,2.57f,2.08f,123,metal);
    if(!s->hp){
        /* Crushed bearing, torn-away plates and bent pipe stubs. */
        sysDrum(.95f,2.47f,1.85f,1.13f,215,metal);
        sysDrum(2.47f,2.5f,.96f,.96f,-1,light);
        for(int i=0;i<9;i++){
            glPushMatrix();
            glRotatef(40*i+7*part,0,0,1);
            glTranslatef(0,-1.61f,.83f);
            glRotatef(16*(i%4)-28,1,0,0);
            sysDrum(0,1.25f+.54f*(i%5),.21f,.13f,213,metal);
            sysBlock(0,0,.7f,.89f,.21f,1.6f,121,metal);
            glPopMatrix();
        }
        return;
    }
    if(part==SPACE_SCREEN)sysShield(t,metal,light);
    else if(part==SPACE_REACTOR)sysReactor(t,metal,light);
    else sysMagazine(t,metal,light);
    if(s->charge){
        sysBlock(0,-2.53f,.99f,1.08f,.48f,.71f,179,spaceWhite);
        for(int i=0;i<3;i++)
            sysBlock((i-1)*.27f,-2.79f,1,.17f,.06f,.34f,-1,
                     s->charge>i*30?scV(1,.09f,.015f):scV(.12f,.04f,.03f));
    }
}

/* Turn the lathe axis out of the hull. In this frame +Y is deck up,
   +Z is downrange and the mounting plate is eight metres behind us. */
static void sysGun(const SpaceMatch *m,int team,int part,SpaceVec metal,SpaceVec light){
    const SpaceSystem *s=&m->system[team][part];
    glRotatef(90,1,0,0);
    sysBlock(0,0,-7.6f,32,32,.84f,252,metal);
    sysDrum(-7.1f,-5,15,13,215,metal);
    sysDrum(-5,-4.4f,12.7f,12.7f,-1,light);
    sysDrum(-4.4f,-1,13,9,248,metal);
    if(s->hp && (unsigned)s->target<SPACE_SEATS){
        SpaceVec d=spaceSub(spaceLocal(team,m->ship[s->target].pos),spacePart(part));
        float h=sqrtf(d.x*d.x+d.y*d.y);
        glRotatef(fmaxf(-65,fminf(65,57.29578f*atan2f(d.x,-d.y))),0,1,0);
        glRotatef(-57.29578f*atan2f(d.z,h),1,0,0);
    }else if(s->hp)glRotatef(14*sinf(m->tick*.025f+part),0,1,0);
    sysBlock(0,0,0,17,9,6,121,metal);
    sysBlock(0,0,3,5,6,2,215,metal);
    sysBlock(0,1,4,3,1,.3f,-1,light);
    float flash=s->hp?fmaxf(0,(s->cooldown-39)/6.f):0;
    for(int side=-1;side<=1;side+=2){
        glPushMatrix();
        glTranslatef(5.5f*side,0,2-1.45f*flash);
        if(!s->hp)glRotatef(side*38,1,1,0);
        sysDrum(0,4,3.6f,2.55f,252,metal);
        if(s->hp){
            sysDrum(4,13,1.65f,1.31f,215,metal);
            for(int i=0;i<4;i++)sysDrum(4+i,4.55f+i,2.24f,2.24f,248,metal);
            sysDrum(11,14,2.23f,2,121,metal);
            sysDrum(14,14.1f,1.45f,1.45f,-1,light);
        }else{
            for(int i=0;i<5;i++){
                glRotatef(72,0,0,1);
                sysBlock(0,1.6f,4,1.3f,.6f,3+i%3,215,metal);
            }
        }
        glPopMatrix();
    }
    if(flash>0){
        sysLight();
        for(int i=-1;i<=1;i+=2){
            SpaceVec p=scV(i*5.5f,0,16.2f-1.45f*flash);
            SpaceVec x=scV(1,0,0),y=scV(0,1,0),tip=spaceAdd(p,scV(0,0,18*flash));
            spaceGlow(p,x,y,11,spacePlumes[team],flash);
            spaceGlow(p,x,y,5,spaceWhite,flash);
            spaceBeam(p,tip,spaceScale(x,4),spaceWhite,flash);
            spaceBeam(p,tip,spaceScale(y,4),spaceWhite,flash);
        }
        sysSolid();
    }
}

static void sysDamage(const SpaceSystem *s,int tick,int gun,SpaceVec u,SpaceVec v){
    float r=gun?5:1;
    SpaceVec origin=scV(0,gun?-7:0,0);
    sysLight();
    if(s->hit){
        float fade=fminf(1,s->hit/(s->hp?5.f:30.f)),age=1-fade;
        spaceGlow(origin,u,v,r*(6+age*6),spaceFirelight,fade);
        for(int i=0;i<(s->hp?7:36);i++){
            float a=i*2.4f,d=r*(2.4f+age*(3+i%6));
            SpaceVec dir=scV(cosf(a),sinf(a),.24f*(i%9-4));
            SpaceVec p=spaceAdd(origin,spaceScale(dir,d));
            if(!gun)p.z=fmaxf(-2.4f,fminf(5.3f,p.z));
            spaceGlow(p,u,v,r*(.4f+fade*1.4f),spaceFirelight,fade);
            spaceBeam(p,spaceSub(p,spaceScale(dir,r*1.6f)),spaceScale(u,r*.26f),spaceWhite,fade);
        }
    }
    if(s->hp<45){
        for(int i=0;i<(s->hp?4:16);i++){
            float age=((tick+13*i)%53)/53.f,a=i*2.4f+.6f*age;
            float d=r*(s->hp?2.34f:1.35f);
            SpaceVec p=spaceAdd(origin,scV(d*cosf(a),d*sinf(a),r*(5*age-.4f)));
            spaceGlow(p,u,v,r*(.14f+.86f*(1-age)),spaceFirelight,.81f*(1-age));
        }
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        for(int i=0;i<9;i++){
            float age=((tick+7*i)%61)/61.f;
            SpaceVec p=spaceAdd(origin,scV(r*sinf(i*4+age),r*cosf(i*3+age),r*(.7f+4*age)));
            spaceGlow(p,u,v,r*(.68f+age),scV(.16f,.14f,.14f),.54f*(1-age));
        }
    }
    sysSolid();
}

static void spaceSystemsDraw(const SpaceMatch *m,int team,SpaceVec camera){
    static const SpaceVec colours[]={{.06f,.91f,1},{1,.076f,.032f},{1,.59f,.04f}};
    GLfloat view[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    SpaceVec u=scV(view[0],view[4],view[8]),v=scV(view[1],view[5],view[9]);
    spaceHullState();
    glDisable(GL_ALPHA_TEST);glShadeModel(GL_SMOOTH);sysSolid();
    for(int part=0;part<SPACE_SYSTEMS;part++){
        int gun=part>=SPACE_PORT;
        SpaceVec p=spacePart(part);
        if(!gun && spaceLength(spaceSub(camera,p))>220)continue;
        const SpaceSystem *s=&m->system[team][part];
        float t=m->tick+part*19;
        float power=.94f+.12f*sinf(t*.18f);
        if(s->hp<45 && (m->tick%19)<4)power*=.18f;
        SpaceVec light=spaceScale(gun?spacePlumes[team]:colours[part],power);
        SpaceVec metal=team?scV(.84f,.91f,1):scV(1,.91f,.69f);
        if(!s->hp){
            metal=scV(.36f,.32f,.33f);
            light=spaceScale(spaceFirelight,.28f+.1f*sinf(t*.48f));
        }else{
            if(s->charge && s->charge%(s->charge>30?14:6)<3)light=spaceWhite;
            if(s->hp<45)metal=spaceScale(metal,.62f);
            if(s->hit)metal=spaceAdd(metal,spaceScale(spaceFirelight,s->hit*.42f));
        }
        glPushMatrix();
        glTranslatef(p.x,p.y,p.z);
        glPushMatrix();
        if(gun)sysGun(m,team,part,metal,light);
        else{
            glTranslatef(0,0,-p.z);
            sysPlant(part,s,t,metal,light);
        }
        glPopMatrix();
        if(s->hit || s->hp<45)sysDamage(s,m->tick,gun,u,v);
        glPopMatrix();
    }
    glPopAttrib();
}
#endif
