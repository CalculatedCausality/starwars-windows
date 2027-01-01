// BATTLE only. The two fields protect one continuous volume.
enum { domeRadius=1550, domeLife=21, domeSlots=48 };
static const Vec domeCenters[2]={{-4660,-11460,-24576},{-4660,-9020,-24576}};
typedef struct {Vec point;unsigned born;int field;} DomeImpact;
static DomeImpact domeImpacts[domeSlots];
static unsigned domeHits[2],domeCount;

static int domeThreat(int side,int kind,int flags){
    if(side!=2 || (flags&SHOT_GONE))return 0;
    switch(kind){
    case 0:case 1:case SHOT_DEST:case SHOT_SMALL:case 13:case 22:case 25:case SHOT_SMALL_2:
    case SHOT_TANK:case SHOT_MISSILE:case SHOT_MISSILE_2:return 1;
    default:return 0;
    }
}

// First inward crossing, including a complete transit in one step. Never
// catch a round fired under either cap as it passes through the overlap.
static int domeEntry(Vec a,Vec b,Vec *hit){
    Vec v=sub(b,a);
    double length2=(double)v.x*v.x+(double)v.y*v.y+(double)v.z*v.z;
    if(!length2)return -1;
    double first=2;
    int field=-1;
    for(int i=0;i<2;i++){
        Vec q=sub(a,domeCenters[i]);
        double c=(double)q.x*q.x+(double)q.y*q.y+(double)q.z*q.z-domeRadius*domeRadius;
        if(c<0 && q.z>=0)return -1;
        double back=-((double)q.x*v.x+(double)q.y*v.y+(double)q.z*v.z);
        double disc=back*back-length2*c;
        if(back<=0 || disc<=0)continue;
        double t=c/(back+sqrt(disc));
        if(t<0 || t>1 || t>=first || q.z+t*v.z<0)continue;
        first=t;field=i;
    }
    if(field>=0)*hit=addScaled(a,v,(float)first);
    return field;
}

static void domeTick(void){
    if(!ticks)domeHits[0]=domeHits[1]=domeCount=0;
    for(Shot *s=activeShots,*next;s;s=next){
        next=s->next;
        Body *b=s->body;
        if(!b || !domeThreat(b->side,s->kind,s->flags))continue;
        Vec hit;
        int i=domeEntry((Vec){b->lastX,b->lastY,b->lastZ},fxPoint(s->at),&hit);
        if(i<0)continue;
        domeImpacts[domeCount++%domeSlots]=(DomeImpact){hit,ticks+1,i};
        domeHits[i]++;
        // Normal end callback releases missile smoke. Remove the body now,
        // before touch processing, without triggering a blast inside.
        destroyShot(s);
    }
}

static void verifyDomes(void){
    printf("BATTLE domes: %u + %u hostile shots intercepted\n",domeHits[0],domeHits[1]);
    Vec hit,c=domeCenters[0],a=c,b=c;
    a.x+=2000;b.x-=2000;
    CHECK(domeEntry(a,b,&hit)==0 && hit.x==c.x+domeRadius);
    CHECK(domeEntry(c,a,&hit)<0 && domeEntry(a,a,&hit)<0);
    CHECK(domeEntry(c,domeCenters[1],&hit)<0);
    a.z=b.z=c.z-1;
    CHECK(domeEntry(a,b,&hit)<0);
    a.z=b.z=c.z+domeRadius;
    CHECK(domeEntry(a,b,&hit)<0);
    a=c;a.z+=2000;
    CHECK(domeEntry(a,c,&hit)==0 && hit.z==c.z+domeRadius);
    a=c;a.y+=4500;
    CHECK(domeEntry(a,c,&hit)==1 && hit.y==domeCenters[1].y+domeRadius);
    CHECK(domeThreat(2,1,0) && domeThreat(2,SHOT_TANK,0) && domeThreat(2,SHOT_MISSILE,0));
    CHECK(!domeThreat(1,1,0) && !domeThreat(2,SHOT_BALL,0) && !domeThreat(2,SHOT_FORCE,0));
    CHECK(!domeThreat(2,SHOT_MISSILE_2,SHOT_GONE) && !domeThreat(0,SHOT_TANK,0));
    printf("BATTLE domes: swept entry, overlap, exits and projectile filters passed\n");
    CHECK(domeCount && domeCount==domeHits[0]+domeHits[1]);
}

static Vec domePolar(Vec c,float radius,float angle,float z){
    return (Vec){c.x+radius*cosf(angle),c.y+radius*sinf(angle),c.z+z};
}

// Fluted ceramic shell with a scalloped copper lip and a luminous pearl.
static void domeGenerator(Vec c){
    static const struct {float z,r;u32 paint;} rows[]={
        {-4,129,0x493531},{33,118,0x3979bc},{45,114,0x497451},
        {100,68,0x284a78},{111,66,0x519dd6},{124,69,0x62432a},
        {170,52,0x3d78ba},{216,106,0x68b3ed},{230,104,0x51382c},
        {204,0,0}
    };
    glBegin(GL_QUADS);
    for(int j=0;j<9;j++)for(int i=0;i<16;i++){
        u32 color=rows[j].paint;
        if(j==2 || j==5)color=i%4==0?0x77caef:i%2?0x766142:color;
        if(i>=8)color=(color&0xfefefe)>>1;
        for(int k=0;k<4;k++){
            int n=i+(k==1 || k==2),r=j+(k>=2);
            float lift=(r==7 || r==8) && !(n%4)?64:0;
            fxVertex(domePolar(c,rows[r].r,n*.39269908f,rows[r].z+lift),color,1);
        }
    }
    glEnd();
    c.z+=283;
    for(int j=-3;j<3;j++){
        glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=12;i++)for(int k=j;k<=j+1;k++){
            float t=k*.52359878f;
            fxVertex(domePolar(c,50*cosf(t),i*.52359878f,50*sinf(t)),k>0?0xfffcd7:0xdfa043,1);
        }
        glEnd();
    }
}

// Both domes use the same normals and wave, and adjacent strips share
// a row. Only position and grazing light depend on the individual dome.
typedef struct {Vec n;float wave;} DomeSample;
static DomeSample domeGrid[25][73];
static void domeWaves(float time){
    static int ready;
    for(int i=0;i<=72;i++){
        float angle=i*.08726646f,drift=sinf(7*angle+time);
        for(int k=0;k<=24;k++){
            DomeSample *sample=&domeGrid[k][i];
            if(!ready){
                float t=k*.06544985f;
                sample->n=domePolar((Vec){0},cosf(t),angle,sinf(t));
            }
            float z=sample->n.z;
            sample->wave=sinf(19*z+drift*(1-z)-time*2);
        }
    }
    ready=1;
}
static void domeSurface(Vec c,float power){
    Vec view=sub(eye,c);
    int inside=dot(view,view)<domeRadius*domeRadius;
    // Grazing angles catch the most light. A wave sweeps up the shell as
    // it energises; collision and the faint underlying glass stay full size.
    // Each strip replays the previous row before each new vertex.
    struct {Vec p;u32 color;float alpha;} row[73];
    for(int j=0;j<=24;j++){
        float crest=fmaxf(0,1-12*fabsf(power*1.2f-domeGrid[j][0].n.z));
        if(j)glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=72;i++){
            if(j)fxVertex(row[i].p,row[i].color,row[i].alpha);
            Vec n=domeGrid[j][i].n;
            Vec p=addScaled(c,n,domeRadius),ray=sub(eye,p);
            float edge=1-fabsf(dot(ray,n))/sqrtf(fmaxf(1,dot(ray,ray)));
            float wave=domeGrid[j][i].wave;
            float alpha=.035f+.025f*power+.015f*wave+.48f*edge*edge*edge+.34f*crest;
            row[i].p=p;
            row[i].color=wave>0?0xffac53:0xfa884a;
            row[i].alpha=inside?.48f*alpha:alpha;
            if(j)fxVertex(row[i].p,row[i].color,row[i].alpha);
        }
        if(j)glEnd();
    }
}

// A volley can hit the shield between the chase camera and the player.
// Fade the correction out beyond the camera arm and the largest ripple
// (about 400 units). Isolated hits keep their full brightness.
static float domeForeground(Vec p){
    Vec d=sub(p,eye);
    float depth=dot(d,fxForward);
    float offset=fmaxf(fabsf(dot(d,fxRight)),fabsf(dot(d,fxUp)));
    float reach=fminf(depth+160,cameraDistance+240-depth);
    return fminf(1,fmaxf(0,fminf(reach,560-offset)/160));
}
static void domeRipple(DomeImpact hit,float age,float light){
    Vec c=domeCenters[hit.field],n=addScaled((Vec){0},sub(hit.point,c),1.f/domeRadius);
    Vec u=cross(n,fabsf(n.z)<.9f?(Vec){0,0,1}:(Vec){1,0,0});
    u=addScaled((Vec){0},u,1/sqrtf(dot(u,u)));
    Vec v=cross(n,u);
    fxGlow(hit.point,115+age*140,0xffebad,light*(1-age)*(1-age));
    // A small circle on the sphere, fading into the grass at the bottom.
    Vec center[3];
    float radius[3];
    for(int k=0;k<3;k++){
        float t=.02f+.24f*age+(k-1)*.018f;
        center[k]=addScaled(c,n,domeRadius*cosf(t));
        radius[k]=domeRadius*sinf(t);
    }
    for(int j=0;j<2;j++){
        glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=36;i++){
            float a=i*.17453293f;
            Vec dir=addScaled(addScaled((Vec){0},u,cosf(a)),v,sinf(a));
            for(int k=j;k<=j+1;k++){
                Vec p=addScaled(center[k],dir,radius[k]);
                fxVertex(p,0xffda84,k==1 && p.z>=c.z?.9f*light*(1-age):0);
            }
        }
        glEnd();
    }
}

static void drawDomes(void){
    float time=ticks*.092f,power=fminf(1,ticks/48.f);
    glDisable(GL_BLEND);glDepthMask(GL_TRUE);
    static GLuint generators;
    if(!generators){
        generators=glGenLists(1);
        if(generators)glNewList(generators,GL_COMPILE);
        for(int i=0;i<2;i++)domeGenerator(domeCenters[i]);
        if(generators)glEndList();
    }
    if(generators)glCallList(generators);
    glDepthMask(GL_FALSE);glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    domeWaves(time);
    for(int i=0;i<2;i++)domeSurface(domeCenters[i],power);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    for(int i=0;i<2;i++){
        Vec c=domeCenters[i],p=c;
        p.z+=283;
        fxGlow(p,185+20*sinf(time),0xffdc7a,.72f);
        fxBeam(p,addScaled(c,(Vec){0,0,1},domeRadius),32,0xffc270,.47f,.09f);
        for(int j=0;j<72;j++){
            float a=j*.08726646f;
            Vec x=domePolar(c,domeRadius,a,8),y=domePolar(c,domeRadius,a+.08726646f,8);
            float pulse=.31f+.11f*sinf(a*6-time);
            fxBeam(x,y,36,0xffac4e,pulse,pulse);
            fxBeam(x,y,7,0xffed96,.76f,.76f);
        }
    }
    // Additive blending can wash out the entire player. Share the light
    // across overlapping foreground flashes without dropping any rings.
    unsigned count=min(domeCount,domeSlots);
    float weight[domeSlots],total=0;
    for(unsigned i=0;i<count;i++){
        unsigned age=ticks-domeImpacts[i].born;
        if(age>=domeLife)continue;
        weight[i]=domeForeground(domeImpacts[i].point);
        total+=weight[i]*(1-age/(float)domeLife);
    }
    float dim=1-1/fmaxf(1,2*total-1);
    for(unsigned i=0;i<count;i++){
        unsigned age=ticks-domeImpacts[i].born;
        if(age<domeLife)domeRipple(domeImpacts[i],age/(float)domeLife,1-dim*weight[i]);
    }
}
