#ifndef NATIVE_POD_VEHICLES_H
#define NATIVE_POD_VEHICLES_H

#include "race.h"

/* RACE.LVL frame-zero coordinates, before the common racing scale.
   Each pair is centred on mid, even where the mesh is slightly asymmetric.
   Link endpoints are inside the inboard walls, clear of the tow cables. */
typedef struct {
    float bottom,seat,mid;
    float jetX,jetY,jetZ,radius;
    float linkX,linkY,linkZ;
} PodRig;
static const PodRig podRigs[POD_COUNT]={
    {  9,-485, 0, 290,-136,145, 48, 227, 380,148}, /* aspodrac */
    {104,-611, 7, 309, 166,402, 89, 220,1092,405}, /* sebulpod */
    {  5,-410, 7, 215,  20,192, 45, 110, 396,184}, /* mawhpod */
    { -1,-544,-2, 329, 551,190, 55, 215, 870,190}, /* teemtpod */
    {  2,-489, 0, 324, -46,185, 64, 194, 762,185}, /* rattspod */
    { 27,-360, 0, 229,   0,235, 62, 125, 552,235}, /* gasgpod */
    {  6,-515, 3, 236,-116,192, 82, 155, 350,192}  /* dudpod */
};

/* Feathered octagon in the road plane (shadow) or tilted up into the wake. */
static void podPuff(float x,float y,float z,float w,float h,float lift,
                    float red,float green,float blue,float alpha){
    static const float rim[][2]={
        {1,0},{.72f,.71f},{0,1},{-.71f,.68f},{-1,0},
        {-.69f,-.73f},{0,-1},{.73f,-.69f},{1,0}
    };
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(red,green,blue,alpha);
    glVertex3f(x,y,z);
    glColor4f(red,green,blue,0);
    for(int i=0;i<9;i++)
        glVertex3f(x+w*rim[i][0],y+h*rim[i][1],z+lift*rim[i][1]);
    glEnd();
}

static void podWake(const Pod *p,const PodRig *g,int tick,unsigned seed){
    float speed=p->speed/205.f;
    podPuff(0,g->seat,6,215,344,0,.14f,.08f,.05f,.61f);
    for(int s=-1;s<=1;s+=2){
        float x=g->mid+s*g->jetX;
        float span=g->linkY-g->jetY;
        podPuff(x,g->jetY+.57f*span,6,130+g->radius,240+.63f*span,0,
                .13f,.08f,.06f,.62f);
        if(speed<.05f)continue;
        for(int i=0;i<6;i++){
            unsigned key=seed+17*i+(s>0);
            float age=(tick+POD_COUNTDOWN+i*2)%12/12.f;
            float size=60+age*(110+80*horizonHash(key,5));
            float drift=age*(90+180*horizonHash(key,6));
            podPuff(x+s*drift,g->jetY-age*(300+1150*speed),28+age*66,
                    size,size*.65f,size*.56f,.94f,.72f,.46f,
                    .34f*speed*(1-age));
        }
    }
}

/* Two nested tapered shells. Viewed from behind, the hot core remains
   visible through the cool outer flame; the tip fades along the jet axis. */
static void podFlame(const Pod *p,const PodRig *g,float x,float pulse){
    float boost=p->boosting?1.f:0.f,heat=p->hot?1.f:p->heat;
    float power=p->speed/205.f;
    float length=(85+350*power+270*boost)*pulse;
    float radius=g->radius*(.6f+.28f*power+.14f*boost);
    for(int core=0;core<2;core++){
        float width=radius*(core?.54f:1.f),reach=length*(core?.63f:1.f);
        float red=core?1.f:.22f+.76f*heat;
        float green=core?.91f:.48f+.36f*boost-.21f*heat;
        float blue=core?.68f:1.f-.79f*heat;
        float alpha=(core?.44f:.25f)*(.55f+.45f*power+.28f*boost);
        glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=8;i++){
            float a=i*.7853981634f,dx=width*cosf(a),dz=width*sinf(a);
            glColor4f(red,green,blue,alpha);
            glVertex3f(x+dx,g->jetY,g->jetZ+dz);
            glColor4f(red,green,blue,0);
            glVertex3f(x+.12f*dx,g->jetY-reach,g->jetZ+.12f*dz);
        }
        glEnd();
        podPuff(x,g->jetY-6,g->jetZ,width,0,width,red,green,blue,alpha);
    }
}

static void podCoupling(const PodRig *g,int tick,unsigned seed,int boost){
    /* Use the same bends for the coloured fringe and the white filament. */
    for(int layer=0;layer<2;layer++){
        float width=layer?4.f:15.f;
        glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=10;i++){
            float t=i*.1f,envelope=4*t*(1-t);
            float x=g->mid+(2*t-1)*g->linkX;
            float z=g->linkZ+envelope*(horizonHash(seed+i,(unsigned)tick/2)-.5f)*54;
            for(int s=-1;s<=1;s+=2){
                glColor4f(layer?.91f:.42f,layer?.81f:.27f,1,
                          (layer?.8f:.22f)*(boost?1.f:.8f));
                glVertex3f(x,g->linkY,z+s*width);
            }
        }
        glEnd();
    }
}

static void podDamage(const Pod *p,const PodRig *g,int tick,unsigned seed){
    float side=p->side<0?-1.f:1.f,x=g->mid+side*g->jetX;
    if(p->repair){
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        for(int i=0;i<9;i++){
            float age=((tick+POD_COUNTDOWN+i*3)%27)/27.f;
            float w=42+105*age;
            podPuff(x+age*(horizonHash(seed,i)-.5f)*180,
                    g->jetY-age*(150+3*p->speed),g->jetZ+age*350,
                    w,w*.23f,w*1.18f,.25f,.21f,.19f,
                    .69f*(1-age)*fminf(1,p->repair/8.f));
        }
    }
    if(!p->impact)return;
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    glBegin(GL_TRIANGLES);
    for(int i=0;i<15;i++){
        float age=(12-p->impact)/12.f;
        float dx=(horizonHash(seed,i)-.45f)*470;
        float dy=180+620*horizonHash(seed+1,i);
        float dz=110+420*horizonHash(seed+2,i);
        float a=x+age*dx,b=g->jetY-age*dy,c=g->jetZ+age*(dz-335*age);
        glColor4f(1,.83f,.34f,1-age);
        glVertex3f(a-4,b,c-4);glVertex3f(a+4,b,c+4);
        glColor4f(1,.26f,.02f,0);
        glVertex3f(a-.16f*dx,b+.16f*dy,c-.16f*(dz-670*age));
    }
    glEnd();
}

static void podVehicles(const PodRace *r){
    const float degrees=57.2957795f,scale=.64f;
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|
                 GL_CURRENT_BIT|GL_POLYGON_BIT|GL_LIGHTING_BIT|GL_TRANSFORM_BIT);
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_ALPHA_TEST);
    glShadeModel(GL_SMOOTH);
    /* Complete the opaque depth buffer before laying in any translucent FX. */
    for(int fx=0;fx<2;fx++){
        glDepthMask(fx?GL_FALSE:GL_TRUE);
        if(fx)glEnable(GL_BLEND);
        for(int id=0;id<POD_COUNT;id++){
            const Pod *p=r->pod+id;
            const PodRig *g=podRigs+id;
            float distance=p->distance;
            if(id && p->laps>=POD_LAPS){
                int elapsed=r->tick-p->split[POD_LAPS-1];
                if(elapsed>POD_HZ)continue;
                distance=fmaxf(distance,r->length*POD_LAPS+elapsed*155.f);
            }
            PodRoad road=podRoad(distance);
            float x=road.x+p->side*road.rx,y=road.y+p->side*road.ry;
            float z=road.z+p->side*road.bank;
            float dx=x-eye.x,dy=y-eye.y,dz=z-eye.z;
            if(id && dx*dx+dy*dy+dz*dz>18000.f*18000.f)continue;
            float pitchAngle=atanf(road.grade);
            float lean=p->steer*(2+6*p->speed/205.f);
            float phase=.19f*r->tick+id*2.3f;
            float lift=60+6*sinf(phase)+fabsf(lean)*2-p->impact*.6f;
            unsigned seed=313u*(id+1);
            glPushMatrix();
            glTranslatef(x,y,z);
            glRotatef(degrees*atan2f(road.ry,road.rx),0,0,1);
            glRotatef(degrees*pitchAngle,1,0,0);
            glRotatef(-degrees*atanf(road.bank*cosf(pitchAngle)),0,1,0);
            glRotatef(-degrees*p->yaw,0,0,1);
            glScalef(scale,scale,scale);
            if(fx){
                glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
                podWake(p,g,r->tick,seed);
            }
            glTranslatef(0,0,lift/scale-g->bottom);
            glRotatef(lean+p->impact*.32f*sinf(phase*8),0,1,0);
            if(!fx){
                editorModelDraw(podKinds[id],0,0,0,0);
            }else{
                podDamage(p,g,r->tick,seed);
                glBlendFunc(GL_SRC_ALPHA,GL_ONE);
                podCoupling(g,r->tick,seed,p->boosting);
                for(int s=-1;s<=1;s+=2){
                    float pulse=.88f+.24f*horizonHash(seed+(s>0),(unsigned)r->tick);
                    podFlame(p,g,g->mid+s*g->jetX,pulse);
                }
            }
            glPopMatrix();
        }
    }
    glPopAttrib();
}

#endif
