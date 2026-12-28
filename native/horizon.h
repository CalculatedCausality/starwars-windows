#ifndef NATIVE_HORIZON_H
#define NATIVE_HORIZON_H

/* Painted in camera-centred world space. At radius 1000 a unit is roughly
   one pixel at 1200p. The low bands fit under the follow camera's top edge. */
typedef struct {
    unsigned mist, blue, high, farRock, middle, nearRock, light;
    float start, end;
} HorizonPaint;

static const HorizonPaint horizonPaint[]={
    {0xbad4c9,0x73b6de,0x325f98,0x8faaba,0x638f97,0x487e72,0xa6b982,3800,11900},
    {0xf2c697,0xe39666,0x815871,0xce8b79,0xb36a58,0x934d41,0xf09c62,2400,7600},
    {0xa5b4bd,0x667d99,0x26364f,0x79899e,0x586e82,0x405669,0x829baa,2600,8200},
    {0xd89a70,0xb8643f,0x5a2a2c,0xa96550,0x8a4434,0x662c24,0xe39a68,5200,21000}
};

static void horizonFog(int worldID){
    const HorizonPaint *p=horizonPaint+worldID-1;
    GLfloat rgba[]={(p->mist>>16)/255.f,((p->mist>>8)&255)/255.f,(p->mist&255)/255.f,1};
    glFogfv(GL_FOG_COLOR,rgba);
    glFogi(GL_FOG_MODE,GL_LINEAR);
    glFogf(GL_FOG_START,p->start);
    glFogf(GL_FOG_END,p->end);
    glEnable(GL_FOG);
}

static void horizonInk(unsigned rgb,int alpha){
    glColor4ub(rgb>>16,rgb>>8,rgb,alpha);
}

/* Periodic value noise, independent of the game's random stream. */
static float horizonHash(unsigned x,unsigned y){
    unsigned n=x*374761393u+y*668265263u;
    n=(n^(n>>13))*1274126177u;
    return (n>>16)/65535.f;
}

static float horizonNoise(float x,float y,int period){
    int i=(int)x,j=(int)y,k=(i+1)%period;
    i%=period;
    float u=x-(int)x,v=y-j;
    u=u*u*(3-2*u);v=v*v*(3-2*v);
    return (1-v)*((1-u)*horizonHash(i,j)+u*horizonHash(k,j))
            +v*((1-u)*horizonHash(i,j+1)+u*horizonHash(k,j+1));
}

static GLuint horizonClouds(void){
    static GLubyte pixels[128][512][4];
    for(int y=0;y<128;y++)for(int x=0;x<512;x++){
        float u=x/512.f,v=y/127.f;
        float n=0;
        for(int s=1;s<=16;s*=2)
            n+=horizonNoise(u*12*s,v*5*s+17,12*s)/s;
        float density=fminf(1,fmaxf(0,(n-.82f-2.6f*(v-.5f)*(v-.5f))*4));
        int shade=40*fminf(1,v+.25f*n);
        GLubyte *c=pixels[y][x];
        c[0]=175+2*shade;c[1]=190+shade*3/2;c[2]=208+shade;
        c[3]=(int)(density*255);
    }
    GLuint id;
    glGenTextures(1,&id);
    glBindTexture(GL_TEXTURE_2D,id);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,512,128,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    return id;
}

static void horizonBand(float bottom,float top,unsigned low,unsigned high,int alpha,float offset){
    glBegin(GL_QUAD_STRIP);
    for(int i=0;i<=96;i++){
        float a=6.2831853f*i/96,x=1000*sinf(a),y=1000*cosf(a);
        horizonInk(low,alpha);glTexCoord2f(offset+i/48.f,0);glVertex3f(x,y,bottom);
        horizonInk(high,alpha);glTexCoord2f(offset+i/48.f,1);glVertex3f(x,y,top);
    }
    glEnd();
}

/* Local tangent plane: positive X on the right, Z up. */
static void horizonPanel(float x,float z,float w,float h,unsigned ink){
    horizonInk(ink,255);
    glBegin(GL_QUADS);
    glVertex3f(x,1000,z);glVertex3f(x+w,1000,z);
    glVertex3f(x+w,1000,z+h);glVertex3f(x,1000,z+h);
    glEnd();
}

static void horizonTown(int worldID){
    static const int towers[][3]={{-98,162,15},{-62,191,19},{-28,175,11},
                                  {9,214,22},{46,181,12},{80,157,19}};
    int relay=worldID==3;
    for(int i=0;i<6;i++){
        float x=towers[i][0],z=towers[i][1],r=towers[i][2];
        unsigned wall=relay?0x5d7081:0xebdfbd,shade=relay?0x425365:0x9fafac;
        if(relay && (i&1))r*=.43f;
        horizonPanel(x-r,0,2*r,z,wall);
        horizonPanel(x-r,0,r*.72f,z,shade);
        horizonPanel(x-r-2,z-12,2*r+4,6,relay?0xec9964:0x849598);
        horizonPanel(x-r-3,z-6,2*r+6,5,wall);
        if(relay){
            horizonPanel(x-r,z,2*r,9,shade);
            horizonPanel(x-1,z,2,34,shade);
            horizonPanel(x-2,z+32,4,3,0xffbc72);
        }else{
            glBegin(GL_TRIANGLE_FAN);
            horizonInk(0xffedc5,255);glVertex3f(x,1000,z);
            for(int j=0;j<=16;j++){
                float a=j*.19634954f;
                horizonInk(j<9?0xfff1cf:0xb6bdb2,255);
                glVertex3f(x+r*cosf(a),1000,z+.88f*r*sinf(a));
            }
            glEnd();
            if(i==3)horizonPanel(x-1,z+r-4,2,19,0xf6e3b1);
        }
    }
}

/* Geonosis: hive spires and two landed Federation core ships. */
static void horizonGeonosis(void){
    for(int ship=0;ship<2;ship++){
        float x=ship?-118:64,r=ship?38:66,base=ship?118:122;
        horizonPanel(x-r*.16f,0,r*.32f,base,0x5c2f2c);
        for(int half=0;half<2;half++){
            glBegin(GL_TRIANGLE_FAN);
            horizonInk(half?0x8d6158:0xc69278,255);glVertex3f(x,1000,base+r*.62f);
            for(int j=0;j<=24;j++){
                float a=(half?3.14159265f:0)+j*3.14159265f/24;
                horizonInk(half?0x5f3a3c:0xb07a66,255);
                glVertex3f(x+r*cosf(a),1000,base+r*.62f+.62f*r*sinf(a));
            }
            glEnd();
        }
        horizonPanel(x-r*1.18f,base+r*.56f,r*2.36f,r*.12f,0x4a272b);
        horizonPanel(x-3,base+r*1.2f,6,r*.45f,0x8d6158);
    }
    static const int spires[][3]={{-245,235,20},{-214,176,13},{-196,284,17},{-40,205,12},
                                  {-18,262,19},{6,171,10},{178,246,18},{206,190,14}};
    for(int i=0;i<8;i++){
        float x=spires[i][0],h=spires[i][1],r=spires[i][2];
        glBegin(GL_TRIANGLE_STRIP);
        for(int k=0;k<=8;k++){
            float z=h*k/8,w=r*(1-k/8.f*.85f)*(k&1?.66f:1);
            horizonInk(0x7a3b30,255);glVertex3f(x-w,1000,z);
            horizonInk(0xb26a4c,255);glVertex3f(x+w,1000,z);
        }
        glEnd();
    }
}

static void horizonLandscape(int worldID){
    const HorizonPaint *p=horizonPaint+worldID-1;
    unsigned ridge[]={p->farRock,p->middle,p->nearRock};
    for(int layer=0;layer<3;layer++){
        if(layer==1 && worldID==4){
            glPushMatrix();glRotatef(-90,0,0,1);horizonGeonosis();glPopMatrix();
        }
        if(layer==1 && (worldID==1 || worldID==3)){
            glPushMatrix();
            glRotatef(worldID==1?-68:-62,0,0,1);
            horizonTown(worldID);
            if(worldID==3){
                glRotatef(122,0,0,1);
                horizonTown(worldID);
            }
            glPopMatrix();
        }
        glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=768;i++){
            float u=i/768.f,a=u*6.2831853f,x=1000*sinf(a),y=1000*cosf(a);
            float n=0;
            for(int s=1;s<=16;s*=2)
                n+=(horizonNoise(u*13*s,4+layer*7,13*s)-.5f)/s;
            float h=154-43*layer+87*n;
            if(worldID==2 || worldID==4){
                /* Vertical scarps interrupt the erosion slopes. */
                h+=n>.14f?62:n>-.1f?24:0;
                h=floorf(h/7)*7;
            }
            if(worldID==3)h=12*floorf(h/12);
            h=fmaxf(16,h);
            horizonInk(p->mist,255);glVertex3f(x,y,0);
            horizonInk(ridge[layer],255);glVertex3f(x,y,h);
        }
        glEnd();
    }
}

static void drawHorizon(int worldID,unsigned tick){
    static GLuint clouds,land[4];
    int index=worldID-1;
    const HorizonPaint *p=horizonPaint+index;
    GLfloat view[16];
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|
                 GL_TEXTURE_BIT|GL_LIGHTING_BIT|GL_TRANSFORM_BIT);
    glMatrixMode(GL_MODELVIEW);
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    view[12]=view[13]=view[14]=0;
    glPushMatrix();glLoadMatrixf(view);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    glDisable(GL_ALPHA_TEST);glDisable(GL_FOG);glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glDisable(GL_BLEND);
    glShadeModel(GL_SMOOTH);
    /* Close both poles even when the free camera looks straight up/down. */
    for(int sign=-1;sign<=1;sign+=2){
        horizonInk(sign<0?p->mist:p->high,255);
        glBegin(GL_QUADS);
        glVertex3f(-1100,-1100,sign*1500);glVertex3f(1100,-1100,sign*1500);
        glVertex3f(1100,1100,sign*1500);glVertex3f(-1100,1100,sign*1500);
        glEnd();
    }
    horizonBand(-1500,90,p->mist,p->mist,255,0);
    horizonBand(90,415,p->mist,p->blue,255,0);
    horizonBand(415,1500,p->blue,p->high,255,0);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    if(worldID==4){
        /* The planet's rings, arched high across the sky. */
        glPushMatrix();glRotatef(-60,0,0,1);
        for(int ring=0;ring<3;ring++){
            float r=1180+ring*38,width=ring==1?26:9;
            glBegin(GL_QUAD_STRIP);
            for(int j=0;j<=64;j++){
                float a=3.14159265f*j/64,c=cosf(a),s=sinf(a);
                horizonInk(0xffe3c4,ring==1?70:105);
                glVertex3f(r*c,940,-260+r*s*.66f);
                glVertex3f((r+width)*c,940,-260+(r+width)*s*.66f);
            }
            glEnd();
        }
        glPopMatrix();
    }
    glPushMatrix();glRotatef(-108,0,0,1);
    for(int i=0;i<3;i++){
        float r=i==0?227:i==1?92:worldID==2?45:28;
        glBegin(GL_TRIANGLE_FAN);
        horizonInk(0xfff5ce,i==2?255:112);glVertex3f(0,1000,222);
        horizonInk(i==2?0xfff8d8:0xffce89,i==2?255:0);
        for(int j=0;j<=48;j++){
            float a=6.2831853f*j/48;
            glVertex3f(r*cosf(a),1000,222+r*sinf(a));
        }
        glEnd();
    }
    glPopMatrix();
    if(!clouds)clouds=horizonClouds();
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,clouds);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    horizonBand(112,365,p->light,0xfff6e2,125,(tick%36000)/36000.f);
    horizonBand(135,745,worldID==2?0xffb482:0xdde6fa,0xfff7ed,
                worldID==2?103:195,.37f+(tick%15000)/15000.f);
    glDisable(GL_TEXTURE_2D);glDisable(GL_BLEND);
    if(!land[index]){
        land[index]=glGenLists(1);
        if(land[index])glNewList(land[index],GL_COMPILE);
        horizonLandscape(worldID);
        if(land[index])glEndList();
    }
    if(land[index])glCallList(land[index]);
    glPopMatrix();
    glPopAttrib();
}
#endif
