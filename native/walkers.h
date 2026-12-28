#ifndef NATIVE_WALKERS_H
#define NATIVE_WALKERS_H
// AT-AT and AT-ST. A hidden disc tank actor carries collision, health and the
// pilot; the walker model is drawn over it and its cannons fire the shells.
int nativeTankControls(Actor *a);
typedef struct {
    int kind,clip,side,dead;
    float phase,yaw,pitch;
    unsigned fired;
    SVec at;
    int angle;
    Body *body;
} Walker;
enum { WALKER_SLOTS=512 };
static Walker walkers[WALKER_SLOTS];
enum { TOPPLE_START=30, TOPPLE_END=75 };
// From the model's feet, in game units, after the heading.
static void walkerPlace(const Walker *w,float lift){
    glTranslatef(w->at.x,w->at.y,w->at.z+lift);
}
static void walkerTurn(const Walker *w){
    glRotatef(w->angle*(360.f/4096),0,0,1);glScalef(unitScale,unitScale,unitScale);
    float t=fmaxf(0,w->dead-TOPPLE_START)/(TOPPLE_END-TOPPLE_START),edge=w->kind==TRANSPORT?3.6f:1.6f;
    if(t<=0)return;
    glTranslatef(edge,0,0);glRotatef(84*t*t,0,1,0);glTranslatef(-edge,0,0);
}

static Walker *walkerOf(Actor *a){
    if(battlefield!=4 || !a->spawn || a->spawn->what!=8 || (unsigned)a->number>=WALKER_SLOTS)return NULL;
    Walker *w=walkers+a->number;
    if(!w->kind && a->health>0 && a->kind && !_stricmp(a->kind->name,"tank.baf"))
        *w=(Walker){.kind=a->health>=600?TRANSPORT:SCOUT,.at=a->at,.angle=a->angle};
    return w->kind?w:NULL;
}
static int walkerBody(Body *b){
    for(int i=0;i<WALKER_SLOTS;i++)if(walkers[i].body==b)return 1;
    return 0;
}
static void walkerPose(const Walker *w){
    unitAimYaw=w->yaw/651.89865f;unitAimPitch=w->pitch/651.89865f;
    unitPose(units+w->kind,w->clip,w->phase);
    unitAimYaw=unitAimPitch=0;
}
// The tip of a cannon in the world, from the pose on screen.
static SVec walkerMuzzle(Walker *w){
    walkerPose(w);
    Unit *u=units+w->kind;
    const char *name=w->side?"Cannon.R":"Cannon.L";
    for(unsigned j=0;j<u->count;j++){
        if(strcmp(u->parts[j].info.name,name))continue;
        float x=u->pose[j].m[12]*unitScale,y=u->pose[j].m[13]*unitScale,z=u->pose[j].m[14]*unitScale;
        float t=w->angle/651.89865f;
        return (SVec){w->at.x+lroundf(x*cosf(t)-y*sinf(t)),w->at.y+lroundf(x*sinf(t)+y*cosf(t)),
                      w->at.z+lroundf(z)};
    }
    CHECK(!"walker cannon");
    return w->at;
}
static void walkerTick(void){
    if(battlefield!=4)return;
    for(int i=0;i<D_8009A9A0->spawnCount && i<WALKER_SLOTS;i++){
        Actor *a=D_8009A9A0->spawns[i]->actor;
        if(a)walkerOf(a);
        Walker *w=walkers+i;
        if(!w->kind)continue;
        const Unit *u=units+w->kind;
        if(!w->dead && (!a || a->health<=0)){
            w->dead=1;w->clip=U_DOWN;w->phase=0;
            spawnImpactEffectAtCoords(0,w->at.x,w->at.y,w->at.z+(w->kind==TRANSPORT?1400:600),1);
        }
        w->body=a?a->body:NULL;
        if(w->dead){
            w->phase=fminf(w->phase+1,u->clips[U_DOWN].info.count-1);
            // The legs buckle, then it goes over on its side and blows.
            if(w->dead<TOPPLE_END && ++w->dead==TOPPLE_END)
                for(int k=-1;k<=1;k++)
                    spawnImpactEffectAtCoords(0,w->at.x+k*(w->kind==TRANSPORT?600:250),w->at.y,w->at.z+120,1);
            continue;
        }
        if(a->body){
            a->body->radius=w->kind==TRANSPORT?420:170;
            a->body->height=w->kind==TRANSPORT?2000:950;
        }
        float step=hypotf(a->at.x-w->at.x,a->at.y-w->at.y);
        int clip=step>1?U_WALK:w->fired && ticks-w->fired<u->clips[U_FIRE].info.count-1?U_FIRE:U_IDLE;
        if(clip!=w->clip){w->clip=clip;w->phase=0;}
        if(clip==U_WALK)w->phase+=step*(u->clips[clip].info.count-1)/(unitScale*u->clips[clip].info.stride);
        else w->phase++;
        w->at=a->at;w->angle=a->angle;
    }
}
static void drawWalkers(void){
    glPushAttrib(GL_ENABLE_BIT|GL_LIGHTING_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT|
                 GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT|GL_POLYGON_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    for(int i=0;i<WALKER_SLOTS;i++){
        Walker *w=walkers+i;
        if(!w->kind)continue;
        walkerPose(w);
        // A flat shadow, each pixel darkened once.
        glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_STENCIL_TEST);glClear(GL_STENCIL_BUFFER_BIT);
        glStencilFunc(GL_EQUAL,0,255);glStencilOp(GL_KEEP,GL_KEEP,GL_INCR);
        glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-2,-2);glDepthMask(GL_FALSE);
        glColor4f(.08f,.02f,0,.42f);
        glPushMatrix();
        walkerPlace(w,6);glScalef(1,1,0);walkerTurn(w);
        unitDraw(units+w->kind,1);
        glPopMatrix();
        glDisable(GL_STENCIL_TEST);glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);glEnable(GL_TEXTURE_2D);
        glColor4f(1,1,1,1);
        glEnableClientState(GL_NORMAL_ARRAY);unitLights();
        glPushMatrix();
        walkerPlace(w,0);walkerTurn(w);
        unitDraw(units+w->kind,0);
        glPopMatrix();
        glDisableClientState(GL_NORMAL_ARRAY);
    }
    glPopClientAttrib();
    glPopAttrib();
}
#endif
