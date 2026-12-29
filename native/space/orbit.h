#ifndef NATIVE_SPACE_ORBIT_H
#define NATIVE_SPACE_ORBIT_H

/* Sky lists are drawn about the eye. Only the fleets and collision mesh
   have parallax; leave the entire depth buffer available to the fight. */
enum { ORBIT_SIZE=512, ORBIT_STARS=2, ORBIT_FIELD, ORBIT_LISTS };
static GLuint orbitLists,orbitMaps[2];
static uint32_t orbitSeed;

static float orbitRand(void){
    orbitSeed=1664525u*orbitSeed+1013904223u;
    return (orbitSeed>>8)*(1.f/16777216.f);
}
static float orbitSat(float v){return v<0?0:v>1?1:v;}
static SpaceVec orbitMix(SpaceVec a,SpaceVec b,float t){
    return spaceAdd(a,spaceScale(spaceSub(b,a),orbitSat(t)));
}
static SpaceVec orbitCross(SpaceVec a,SpaceVec b){
    return (SpaceVec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static SpaceVec orbitUnit(SpaceVec v){return spaceScale(v,1.f/spaceLength(v));}
static void orbitVertex(SpaceVec v){glVertex3f(v.x,v.y,v.z);}

/* A local noise lattice keeps scenery independent of match randomness. */
static float orbitNoise(const float *grid,float x,float y){
    int i=(int)floorf(x),j=(int)floorf(y);
    float a=x-i,b=y-j;
    a*=a*(3-2*a); b*=b*(3-2*b);
    const float *p=grid+64*(j&63),*q=grid+64*((j+1)&63);
    int l=i&63,r=(i+1)&63;
    return (1-b)*(p[l]+a*(p[r]-p[l]))+b*(q[l]+a*(q[r]-q[l]));
}
static float orbitTerrain(const float *grid,float x,float y){
    float h=0;
    for(float weight=.52f;weight>.014f;weight*=.55f){
        h+=weight*orbitNoise(grid,x,y);
        float u=1.6f*x-1.2f*y;
        y=1.2f*x+1.6f*y; x=u;
    }
    return h;
}
static SpaceVec orbitSurface(const float *grid,float x,float y,int moon){
    float h=orbitTerrain(grid,x*6+7,y*6+22);
    float vein=orbitTerrain(grid,x*19,y*19);
    if(moon){
        float dust=.48f+.55f*h+.34f*vein;
        return orbitMix((SpaceVec){65,41,45},(SpaceVec){252,189,121},dust);
    }
    SpaceVec water=orbitMix((SpaceVec){7,24,76},(SpaceVec){17,90,158},.8f+h);
    water=orbitMix(water,(SpaceVec){38,167,177},(h+.04f)*12);
    SpaceVec land=orbitMix((SpaceVec){26,74,57},(SpaceVec){165,165,91},.33f+vein+h*.7f);
    land=orbitMix(land,(SpaceVec){216,193,138},1-fabsf(h-.06f)*38);
    SpaceVec base=h>.06f?land:water;
    /* Wind shears the cloud bands across the coast and its shadow. */
    float u=x*8+vein*.42f,v=y*16+2*sinf(x*6)+h*1.2f;
    float cloud=orbitTerrain(grid,u,v);
    float shadow=orbitNoise(grid,u+.08f,v-.09f);
    base=spaceScale(base,1-.28f*orbitSat(shadow));
    return orbitMix(base,(SpaceVec){221,236,241},(cloud-.035f)*2.4f);
}

static void orbitCraters(GLubyte *pixels){
    for(int i=0;i<210;i++){
        int cx=(int)(orbitRand()*ORBIT_SIZE),cy=(int)(orbitRand()*ORBIT_SIZE);
        int r=3+220/(i+5);
        for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++){
            int u=cx+x,v=cy+y;
            if(u<0||u>=ORBIT_SIZE||v<0||v>=ORBIT_SIZE)continue;
            float d=sqrtf((float)(x*x+y*y))/r;
            if(d>1)continue;
            float slope=(.6f*y-.8f*x)/r;
            float light=d>.83f?1+.38f*slope:d>.59f?.78f-.43f*slope:.77f;
            GLubyte *p=pixels+3*(v*ORBIT_SIZE+u);
            for(int k=0;k<3;k++)p[k]=(GLubyte)(255*orbitSat(p[k]*light/255));
        }
    }
}
static void orbitTexture(GLubyte *pixels,int moon){
    float grid[64*64];
    for(int i=0;i<64*64;i++)grid[i]=2*orbitRand()-1;
    for(int y=0;y<ORBIT_SIZE;y++)for(int x=0;x<ORBIT_SIZE;x++){
        SpaceVec c=orbitSurface(grid,2.f*x/ORBIT_SIZE-1,2.f*y/ORBIT_SIZE-1,moon);
        GLubyte *p=pixels+3*(y*ORBIT_SIZE+x);
        p[0]=(GLubyte)c.x;p[1]=(GLubyte)c.y;p[2]=(GLubyte)c.z;
    }
    if(moon)orbitCraters(pixels);
    glBindTexture(GL_TEXTURE_2D,orbitMaps[moon]);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,ORBIT_SIZE,ORBIT_SIZE,0,GL_RGB,GL_UNSIGNED_BYTE,pixels);
}

static void orbitStars(void){
    for(int j=0;j<24;j++){
        glBegin(GL_QUAD_STRIP);
        for(int i=0;i<=64;i++)for(int k=0;k<2;k++){
            SpaceVec v=spaceForward(i*.09817477f,(j+k-12)*.13089969f);
            float band=1-orbitSat(fabsf(v.z-.32f*v.x-.22f*v.y)*2.6f);
            float mist=band*band*(.4f+.6f*orbitRand());
            glColor3f(.008f+.043f*mist,.012f+.047f*mist,.035f+.11f*mist);
            orbitVertex(spaceScale(v,30000));
        }
        glEnd();
    }
    for(int j=0;j<3;j++){
        glPointSize(1.f+j);
        glBegin(GL_POINTS);
        for(int i=0;i<(j==0?5200:j==1?480:54);i++){
            float yaw=6.2831853f*orbitRand();
            SpaceVec v=spaceForward(yaw,asinf(2*orbitRand()-1));
            float b=.17f+.54f*orbitRand()+.14f*j,c=orbitRand();
            glColor3f(b*(.71f+.35f*c),b*.90f,b*(1.2f-.38f*c));
            orbitVertex(spaceScale(v,29000));
        }
        glEnd();
    }
}

/* Lay a disc out in angles on the sky sphere, so even a nearly
   hemisphere-wide planet keeps its curved limb when looking tangent. */
static void orbitGlobe(int moon){
    SpaceVec axis=orbitUnit(moon?(SpaceVec){.51f,1,-.21f}:(SpaceVec){.23f,.075f,-1});
    SpaceVec right=orbitUnit(orbitCross(axis,moon?(SpaceVec){0,0,1}:(SpaceVec){0,1,0}));
    SpaceVec up=orbitCross(right,axis);
    float radius=moon?.255f:1.26f;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,orbitMaps[moon]);
    for(int j=0;j<32;j++){
        glBegin(GL_QUAD_STRIP);
        for(int i=0;i<=144;i++){
            float a=i*.0436332313f,x=cosf(a),y=sinf(a);
            SpaceVec radial=spaceAdd(spaceScale(right,x),spaceScale(up,y));
            for(int k=0;k<2;k++){
                float t=(j+k)/32.f,r=t*(2-t),angle=r*radius;
                float uv=moon?r:.64f*r+.36f*t;
                float light=moon?.16f+.84f*orbitSat(1.55f*(r*(.64f*y-.76f*x)+
                    .32f*sqrtf(1-r*r))):.72f-.23f*x*r;
                glColor3f(light,light,light+.08f);
                glTexCoord2f(.5f+.495f*x*uv,.5f+.495f*y*uv);
                orbitVertex(spaceAdd(spaceScale(axis,22000*cosf(angle)),spaceScale(radial,22000*sinf(angle))));
            }
        }
        glEnd();
    }
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    static const float edge[][5]={
        {-.19f,.10f,.39f,.84f,0},{-.042f,.19f,.58f,.96f,.57f},
        {-.008f,.38f,.79f,1,.91f},{0,.81f,.98f,1,1},
        {.004f,.22f,.68f,1,.84f},{.021f,.11f,.35f,.95f,.31f},{.07f,.06f,.21f,.86f,0}
    };
    for(int j=0;j<6;j++){
        glBegin(GL_QUAD_STRIP);
        for(int i=0;i<=144;i++){
            float a=i*.0436332313f,x=cosf(a),y=sinf(a);
            SpaceVec radial=spaceAdd(spaceScale(right,x),spaceScale(up,y));
            for(int k=0;k<2;k++){
                const float *e=edge[j+k];
                float angle=radius+e[0]*(moon?.18f:1);
                if(moon)glColor4f(1,.64f,.32f,e[4]*.57f*orbitSat(.64f*y-.76f*x));
                else glColor4f(e[1],e[2],e[3],e[4]*(.86f-.14f*x));
                orbitVertex(spaceAdd(spaceScale(axis,22000*cosf(angle)),spaceScale(radial,22000*sinf(angle))));
            }
        }
        glEnd();
    }
    glDisable(GL_BLEND);
}

static void orbitFacet(SpaceVec a,SpaceVec b,SpaceVec c){
    SpaceVec n=orbitUnit(orbitCross(spaceSub(b,a),spaceSub(c,a)));
    if(spaceDot(n,a)<0)n=spaceScale(n,-1);
    float light=orbitSat(spaceDot(n,(SpaceVec){-.78f,-.11f,.62f}));
    float mineral=.63f+.37f*orbitRand();
    glColor3f((.18f+.72f*light)*mineral,(.16f+.59f*light)*mineral,(.21f+.40f*light)*mineral);
    orbitVertex(a);orbitVertex(b);orbitVertex(c);
}
static void orbitField(void){
    for(int i=0;i<SPACE_ROCKS;i++){
        const SpaceRock *rock=spaceRocks+i;
        SpaceVec ring[9][16];
        for(int j=0;j<=8;j++)for(int k=0;k<16;k++){
            float yaw=(k+.5f*(j&1)+.28f*orbitRand())*.39269908f;
            SpaceVec v=spaceForward(yaw,(j-4+.32f*(orbitRand()-.5f))*.39269908f);
            if(j==0||j==8)v=(SpaceVec){0,0,j?1:-1};
            ring[j][k]=spaceScale(v,rock->radius*((j==0||j==8)?.98f:.92f+.08f*orbitRand()));
        }
        glPushMatrix();
        glTranslatef(rock->centre.x,rock->centre.y,rock->centre.z);
        glBegin(GL_TRIANGLES);
        for(int j=0;j<8;j++)for(int k=0;k<16;k++){
            int l=(k+1)&15;
            SpaceVec a=ring[j][k],b=ring[j][l],c=ring[j+1][k],d=ring[j+1][l];
            if(j)orbitFacet(a,b,(j&1)?d:c);
            if(j<7)orbitFacet(c,d,(j&1)?a:b);
        }
        glEnd();
        glPopMatrix();
    }
}

static void spaceOrbitFree(void){
    if(orbitLists)glDeleteLists(orbitLists,ORBIT_LISTS);
    glDeleteTextures(2,orbitMaps);
    orbitMaps[0]=orbitMaps[1]=orbitLists=0;
}
static int spaceOrbitInit(void){
    if(orbitLists)return 1;
    GLubyte *pixels=malloc(ORBIT_SIZE*ORBIT_SIZE*3);
    if(!pixels)return 0;
    orbitSeed=73937;
    glPushAttrib(GL_TEXTURE_BIT);
    glGenTextures(2,orbitMaps);
    orbitLists=glGenLists(ORBIT_LISTS);
    if(orbitMaps[0]&&orbitMaps[1]&&orbitLists){
        for(int i=0;i<2;i++){
            orbitTexture(pixels,i);
            glNewList(orbitLists+i,GL_COMPILE);orbitGlobe(i);glEndList();
        }
        glNewList(orbitLists+ORBIT_STARS,GL_COMPILE);orbitStars();glEndList();
        glNewList(orbitLists+ORBIT_FIELD,GL_COMPILE);orbitField();glEndList();
    }else spaceOrbitFree();
    glPopAttrib();
    free(pixels);
    return orbitLists!=0;
}

static void spaceOrbitDraw(const SpaceMatch *m,SpaceVec camera){
    if(!orbitLists)return;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    glShadeModel(GL_SMOOTH);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glPushMatrix();
    glTranslatef(camera.x,camera.y,camera.z);
    glCallList(orbitLists+ORBIT_STARS);
    glCallList(orbitLists+(m->map==1));
    glPopMatrix();
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);
    if(m->map==1)glCallList(orbitLists+ORBIT_FIELD);
    /* Keep the small background fleet outside the playable volume. */
    if(!m->assault)for(int team=0;team<2;team++){
        float side=team?1:-1;
        for(int i=0;i<3;i++){
            float scale=i==0?560:i==1?274:190;
            glPushMatrix();
            glTranslatef(side*(-1690-i*795),side*(3940+i*850),i==0?1020:i==1?580:1880);
            glRotatef(team?-118:62,0,0,1);
            glRotatef(team?-14:12,0,1,0);
            glScalef(scale,scale,scale);
            glColor3f(1,1,1);
            spaceCarrier(team);
            glPopMatrix();
        }
    }
    glPopAttrib();
}
#endif
