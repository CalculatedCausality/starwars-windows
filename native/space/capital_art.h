#ifndef NATIVE_SPACE_CAPITAL_ART_H
#define NATIVE_SPACE_CAPITAL_ART_H
#include "capital.h"
#include "deck_art.h"
#include "hull_paint.h"

/* Keep the fighter bank untouched. Only the six original finishes used on
   the big ships need private mip chains, including the narrow lamp strips. */
static const int caMetal[]={121,123,203,213,223,252};
enum {CA_FLAT=SP_COUNT+sizeof caMetal/sizeof *caMetal,
      CA_SECTORS=24, CA_PIECES=3*CA_SECTORS, CA_LISTS=4+2*CA_PIECES};
static GLuint caPaint[CA_FLAT],caLists;
static SpaceVec caPivot[2][CA_PIECES];

static void spaceCapitalFree(void){
    if(caLists)glDeleteLists(caLists,CA_LISTS);
    glDeleteTextures(CA_FLAT,caPaint);
    memset(caPaint,0,sizeof caPaint);
    caLists=0;
}
static int caUpload(int id){
    uint8_t rgb[64*64*3];
    int w=64,h=64;
    if(id<SP_COUNT)spacePaint(id,rgb);
    else{
        unsigned slot=caMetal[id-SP_COUNT];
        if(!spaceBanks[1].textures || slot>=spaceBanks[1].textureCount)return 0;
        const Material *m=spaceBanks[1].textures+slot;
        if(!m->id || !m->width || !m->height || m->width>64 || m->height>64)return 0;
        w=m->width;h=m->height;
        glBindTexture(GL_TEXTURE_2D,m->id);
        glGetTexImage(GL_TEXTURE_2D,0,GL_RGB,GL_UNSIGNED_BYTE,rgb);
        if(glGetError()!=GL_NO_ERROR)return 0;
    }
    glBindTexture(GL_TEXTURE_2D,caPaint[id]);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    for(int level=0;;level++){
        glTexImage2D(GL_TEXTURE_2D,level,GL_RGB,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,rgb);
        if(w==1 && h==1)break;
        int dx=w>1?3:0,dy=h>1?3*w:0;
        int nw=w>1?w/2:1,nh=h>1?h/2:1;
        for(int y=0;y<nh;y++)for(int x=0;x<nw;x++)for(int k=0;k<3;k++){
            const uint8_t *p=rgb+6*(y*w+x)+k;
            rgb[3*(y*nw+x)+k]=(p[0]+p[dx]+p[dy]+p[dx+dy]+2)/4;
        }
        w=nw;h=nh;
    }
    return glGetError()==GL_NO_ERROR;
}
static int caFinish(int team,const ScFace *f){
    switch(f->tile){
    case 248:return SP_PLATE;
    case 215:return SP_VENT;
    case 179:return SP_STRIPE;
    case SC_PLAIN:return CA_FLAT;
    case 123:
        if(!team && (f->ink&SC_DETAIL))return SP_SILVER;
        break;
    case 203:
        if(!team && (f->ink&SC_DETAIL))return SP_GOLD;
        break;
    }
    for(int i=SP_COUNT;i<CA_FLAT;i++)if(caMetal[i-SP_COUNT]==f->tile)return i;
    return CA_FLAT;
}
static void caSigns(void){
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-.06f,-16);
    DeckUV uv={0,0,1,1};
    for(int part=0;part<3;part++){
        float x=(part-1)*38;
        glBindTexture(GL_TEXTURE_2D,caPaint[SP_SHIELDS+part]);
        glBegin(GL_QUADS);
        daQuad(DA_XZ,113.95f,x-3,12,x+3,18,uv,0xffffff,0xffffff);
        for(int side=-1;side<=1;side+=2){
            float panel=x+side*11;
            daQuad(DA_XZ,133.94f,panel-1.5f,3.5f,panel+1.5f,6.5f,uv,0xffffff,0xffffff);
        }
        glEnd();
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
}
static void caFace(const ScFace *f,unsigned ink){
    daColor(ink);
    /* a,b,c then a,c,d. Paint rows start at the top. */
    glTexCoord2f(0,f->v);spaceVertex(f->p[0]);
    glTexCoord2f(f->u,f->second?0:f->v);spaceVertex(f->p[1]);
    glTexCoord2f(f->second?0:f->u,0);spaceVertex(f->p[2]);
}
static void caCompile(int team,int lights){
    const ScMesh *mesh=scShips+team;
    glNewList(caLists+2*team+lights,GL_COMPILE);
    for(int id=0;id<=CA_FLAT;id++){
        int active=0;
        for(int i=0;i<mesh->count;i++){
            const ScFace *f=mesh->faces+i;
            if(((f->ink&SC_LIT)==SC_LIT)!=lights || caFinish(team,f)!=id)continue;
            if(!active){
                if(id==CA_FLAT)glDisable(GL_TEXTURE_2D);
                else{
                    glEnable(GL_TEXTURE_2D);
                    glBindTexture(GL_TEXTURE_2D,caPaint[id]);
                }
                glBegin(GL_TRIANGLES);
                active=1;
            }
            caFace(f,f->ink);
        }
        if(active)glEnd();
    }
    if(!lights)caSigns();
    glEndList();
}
/* Keep each panel intact when the command globe, upper armour and lower
   hull separate. The scorched sections reuse the actual ship triangles. */
static int caCutHull(int team){
    const ScMesh *mesh=scShips+team;
    int head[CA_PIECES]={0},count[CA_PIECES]={0},part=0;
    int *next=malloc(mesh->count*sizeof *next);
    if(!next)return 0;
    SpaceVec *pivot=caPivot[team];
    memset(pivot,0,sizeof caPivot[team]);
    for(int i=0;i<mesh->count;i++){
        const ScFace *f=mesh->faces+i;
        if((f->ink&SC_LIT)==SC_LIT)continue;
        SpaceVec p=spaceScale(spaceAdd(f->p[0],spaceAdd(f->p[1],f->p[2])),1.f/3);
        if(!f->second){
            float x=p.x-TF_AXIS,y=p.y-1000;
            int sector=(int)((atan2f(y,x)+3.14159265f)*(CA_SECTORS/6.28318531f));
            int layer=x*x+y*y<500*500?0:p.z>20+.206f*p.y?1:2;
            part=layer*CA_SECTORS+sector%CA_SECTORS;
        }
        next[i]=head[part];head[part]=i+1;
        pivot[part]=spaceAdd(pivot[part],p);
        count[part]++;
    }
    for(int j=0;j<CA_PIECES;j++)if(count[j]){
        pivot[j]=spaceScale(pivot[j],1.f/count[j]);
        glNewList(caLists+4+team*CA_PIECES+j,GL_COMPILE);
        glBegin(GL_TRIANGLES);
        for(int k=head[j];k;k=next[k-1]){
            const ScFace *f=mesh->faces+k-1;
            caFace(f,scShade(f->ink,.62f));
        }
        glEnd();
        glEndList();
    }
    free(next);
    return 1;
}
static int spaceCapitalInit(char error[160]){
    spaceCapitalFree();
    int ok=scShips[0].count && scShips[1].count;
    glPushAttrib(GL_TEXTURE_BIT);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStorei(GL_PACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glPixelStorei(GL_PACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
    glPixelStorei(GL_PACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
    glPixelStorei(GL_PACK_SKIP_PIXELS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
    glGenTextures(CA_FLAT,caPaint);
    for(int i=0;ok && i<CA_FLAT;i++)ok=caPaint[i] && caUpload(i);
    glPopClientAttrib();
    glPopAttrib();
    if(ok && (caLists=glGenLists(CA_LISTS))!=0){
        for(int team=0;team<2;team++){
            caCompile(team,0);
            caCompile(team,1);
            if(!caCutHull(team)){ok=0;break;}
        }
        if(ok && glGetError()==GL_NO_ERROR)return 1;
    }
    spaceCapitalFree();
    snprintf(error,160,"Could not prepare capital ship hulls and FEDSHIP materials.");
    return 0;
}

static void caThreshold(int tick,int screen,int alarm){
    SpaceVec x={1,0,0},z={0,0,1},blue={.12f,.54f,1};
    if(screen){
        /* Thin luminous edges leave a clear sight line down the approach. */
        static const float heights[]={0,1,5,35,39,40},alpha[]={.65f,.24f,.065f,.065f,.24f,.65f};
        glBegin(GL_QUAD_STRIP);
        for(int i=0;i<6;i++){
            spaceTint(blue,alpha[i]*(.94f+.06f*sinf(.22f*tick)));
            glVertex3f(-80,-.5f,heights[i]);glVertex3f(80,-.5f,heights[i]);
        }
        glEnd();
    }
    for(int s=-1;s<=1;s+=2){
        SpaceVec rgb=alarm?scV(1,.14f,.03f):scV(.24f,.93f,1);
        for(int j=0;j<5;j++){
            SpaceVec p=scV(s*(72-12*j),-1,.65f);
            float a=.35f+.65f*fmaxf(0,cosf(.21f*tick-j*1.1f));
            spaceGlow(p,x,z,6,rgb,a*.68f);
            spaceGlow(p,x,z,1.7f,spaceWhite,a);
        }
        if(screen)spaceGlow(scV(79*s,-.55f,20),x,spaceScale(z,3),9,blue,.53f);
    }
}

/* Fixed points on the two bows, command decks, engines and aft spine.
   Keep every burst in ship coordinates, even as the pilot flies past. */
static const SpaceVec caFires[]={
    {-103,-3,52},{2*TF_AXIS,-4,78},{TF_AXIS,1000-TF_BALL,226},
    {TF_AXIS-TF_RADIUS,1000,226},{TF_AXIS,1000,226+TF_BALL},
    {0,40,154},{TF_AXIS+TF_RADIUS,1000,226},{TF_AXIS,2340,572},
    {122,-3,-18},{TF_AXIS,1000,226-TF_BALL}
};
static void caDamage(int remaining,SpaceVec camera){
    int elapsed=SPACE_EVAC-remaining;
    float heat=elapsed/(float)SPACE_EVAC;
    SpaceVec centre=scV(TF_AXIS,1000,226);
    SpaceVec n=spaceSub(camera,centre);
    n=spaceScale(n,1/fmaxf(.001f,spaceLength(n)));
    SpaceVec u=scCross(n,fabsf(n.z)>.95f?scV(0,1,0):scV(0,0,1));
    u=spaceScale(u,1/fmaxf(.001f,spaceLength(u)));
    SpaceVec v=scCross(u,n);
    for(int i=0;i<(int)(sizeof caFires/sizeof *caFires);i++){
        int t=elapsed-33*i;
        if(t<0)break;
        SpaceVec p=caFires[i];
        float age=(t%47)/47.f,fade=1-age;
        float size=(i==0 || i==8?48:112)*(.6f+heat);
        if(remaining<0)size*=1-.075f*remaining;
        float r=size*(.4f+.65f*age);
        spaceGlow(p,u,v,r*1.8f,scV(1,.19f,.025f),.5f+fade*.5f);
        spaceGlow(p,u,v,r,spaceFirelight,.9f);
        spaceGlow(p,u,v,size*.56f*fade,spaceWhite,fade);
        for(int j=0;j<16;j++){
            float angle=j*2.4f+i+t/47;
            SpaceVec d=spaceAdd(spaceScale(u,cosf(angle)),spaceScale(v,sinf(angle)));
            SpaceVec across=spaceScale(scCross(n,d),size*.022f);
            float reach=size*(1.2f+.28f*(j%6));
            SpaceVec head=spaceAdd(p,spaceScale(d,age*reach));
            spaceBeam(head,spaceSub(head,spaceScale(d,.21f*reach)),across,spaceFirelight,fade);
            spaceGlow(head,u,v,size*.035f,spaceWhite,fade);
        }
    }
}
/* Only an expired evacuation clock destroys a hull. A side can also run
   out of pilots while its clock still has time left. */
enum { SPACE_BREAKUP=84 };
static int spaceWreck(const SpaceMatch *m){
    if(!m->assault || m->winner<0)return -1;
    for(int team=0;team<2;team++){
        const SpaceSystem *q=m->system[team];
        if(!m->tickets[team] && !m->breach[team] &&
           !q[SPACE_SCREEN].hp && !q[SPACE_REACTOR].hp && !q[SPACE_MAGAZINE].hp)return team;
    }
    return -1;
}

/* The simulation has ended. Use local display ticks so no extra match
   snapshots or input delays are needed before a LAN rematch. */
static void spaceBreakup(int team,SpaceVec camera,int tick){
    if(tick>=SPACE_BREAKUP)return;
    const SpaceVec centre={TF_AXIS,1000,226};
    SpaceVec n=sfUnit(spaceSub(camera,centre));
    SpaceVec u=sfUnit(scCross(scV(0,0,1),n)),v=scCross(n,u);
    spaceHullState();
    glDisable(GL_ALPHA_TEST);glDisable(GL_TEXTURE_2D);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glShadeModel(GL_SMOOTH);
    if(tick<23)glCallList(caLists+2*team);
    else{
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,caPaint[SP_PLATE]);
        for(int j=0;j<CA_PIECES;j++){
            SpaceVec p=caPivot[team][j];
            if(!p.x && !p.y && !p.z)continue;
            SpaceVec d=spaceSub(p,centre);
            float age=fmaxf(0,tick-22-spaceLength(d)/205.f);
            SpaceVec drift=spaceScale(sfUnit(d),9+(5*j)%13);
            drift.z+=j<CA_SECTORS?10*sinf(j):j<2*CA_SECTORS?7:-7;
            SpaceVec at=spaceAdd(p,spaceScale(drift,age));
            glPushMatrix();
            glTranslatef(at.x,at.y,at.z);
            glRotatef(age*(1+j%4),sinf(j*1.3f),cosf(j*1.3f),.5f);
            glTranslatef(-p.x,-p.y,-p.z);
            glCallList(caLists+4+team*CA_PIECES+j);
            glPopMatrix();
        }
    }
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);
    if(tick<26)caDamage(-tick,camera);

    /* A travelling front catches the two arms, then the aft engines.
       Each outward streak starts at a real piece of the armoured shell. */
    float t=fmaxf(0,tick-9)/17.f,fade=fminf(1,(SPACE_BREAKUP-tick)/53.f);
    float front=fminf(t,1.15f);
    const ScMesh *mesh=scShips+team;
    for(int i=0;i<mesh->count;i+=59){
        SpaceVec p=mesh->faces[i].p[0],d=spaceSub(p,centre);
        float age=t-spaceLength(d)/1650.f;
        if(age<=0)continue;
        SpaceVec velocity=spaceAdd(spaceScale(sfUnit(d),140+i%300),
                                   scV(78*cosf(i),78*sinf(i),190*sinf(i*.73f)));
        SpaceVec head=spaceAdd(p,spaceScale(velocity,age));
        float radius=(32+i%43)/(1+age);
        spaceGlow(head,u,v,radius,spaceFirelight,.84f*fade);
        spaceBeam(head,spaceSub(head,spaceScale(velocity,.33f)),spaceScale(u,radius*.28f),
                  spaceWhite,.95f*fade);
    }
    if(t>0){
        glDisable(GL_DEPTH_TEST);
        float a=front*fade;
        float pulse=a/(1+4*powf(fmaxf(0,t-1),2));
        spaceGlow(centre,u,v,1680*front,scV(1,.29f,.045f),.78f*pulse);
        spaceGlow(centre,u,v,1230*front,spaceFirelight,1.1f*pulse);
        spaceGlow(centre,u,v,880*front,spaceWhite,1.5f*pulse*pulse);
        spaceGlow(centre,u,spaceScale(v,.034f),2240*front,scV(1,.83f,.56f),pulse);
        glBegin(GL_QUAD_STRIP);
        for(int i=0;i<=80;i++){
            float phi=i*.078539816f;
            SpaceVec ray={cosf(phi),sinf(phi),.1f*sinf(phi)};
            spaceTint(spaceFirelight,0);
            spaceVertex(spaceAdd(centre,spaceScale(ray,t*1580)));
            spaceTint(spaceWhite,.57f*a);
            spaceVertex(spaceAdd(centre,spaceScale(ray,t*1630)));
        }
        glEnd();
    }
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    glPopAttrib();
}

static void spaceCapitalDraw(const SpaceMatch *m,int team,SpaceVec camera){
    if(!caLists || (unsigned)team>1)return;
    const SpaceSystem *systems=m->system[team];
    int timer=m->breach[team];
    spaceHullState();
    glPushAttrib(GL_POLYGON_BIT);
    glDisable(GL_ALPHA_TEST);glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);
    glShadeModel(GL_SMOOTH);
    glCallList(caLists+2*team);
    if(!timer || (timer>45 && timer%53>3))glCallList(caLists+2*team+1);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);
    caThreshold(m->tick,systems[SPACE_SCREEN].hp>0,timer>0);
    if(timer)caDamage(timer,camera);
    /* Restore writes while depth testing is still enabled. Some compatibility
       drivers otherwise retain the effect mask for the next frame's clear. */
    glDepthMask(GL_TRUE);
    glPopAttrib();
    glPopAttrib();
}
#endif
