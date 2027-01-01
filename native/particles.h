// Visual snapshots only: no pointers into the actor pool, game RNG or updates
// on redraw. A hit during tick N first appears when play.h displays N+1.
typedef struct {
    Vec at;
    unsigned born;
    int vx,vy,gravity,age,life,drag,streak,blend;
    u32 color,tail;
} FxSpark;
static FxSpark fxSparks[32*16];
static u32 fxNoise(u32 *seed){
    *seed=(*seed+0x6437u)*0x731u;
    return *seed>>8;
}
void spawnSparkBurst(int lists,SVec *at,int gravity,int narrow,int aging,int blend,int streak,u32 color,u32 tail,int drag){
    static unsigned next;
    if(!at)return;
    Vec p=fxPoint(*at);
    int less=max(16,min(1023,fxDepth(p))*2);
    u32 seed=ticks*731u+next+(u16)at->x+((u32)(u16)at->y<<16);
    for(int i=0;i<min(32,lists)*16;i++){
        int angle=(fxNoise(&seed)&511)*8;
        int speed=((int)(fxNoise(&seed)&32767)>>narrow)-less;
        int life=fxNoise(&seed)&4095;
        int age=aging+(fxNoise(&seed)&255);
        fxSparks[next++%512]=(FxSpark){p,ticks,lookupFixedSine(angle)*speed>>12,
            lookupFixedCosine(angle)*speed>>12,gravity,age,life,drag,streak,blend,color,tail};
    }
}
// game_5B67C.c: screen offsets in 1/128 pixels, with the streak shift
// applied before drag. Replay only the short lifetime of a visible spark.
static void fxSpark(const FxSpark *s){
    unsigned age=max(1u,ticks-s->born);
    if(!s->life || age>4095u/max(1,s->age))return;
    int life=s->life-(int)age*s->age;
    if(life<=0 || fxDepth(s->at)>=1024)return;
    int x=s->vx,y=s->vy,vx=x,vy=y,tx=0,ty=0;
    for(unsigned j=0;j<age;j++){
        tx=x;ty=y;
        x+=vx;y+=vy;
        if(x<-32768 || x>32767 || y<-32768 || y>=32767)return;
        vx*=1<<s->streak;vy=(vy+s->gravity)*(1<<s->streak);
        tx-=vx;ty-=vy;
        vx=vx*s->drag>>12;vy=vy*s->drag>>12;
    }
    float px=fxPixel(s->at),fade=life/4096.f;
    Vec origin=fxOffset(s->at,fxForward,-px);
    Vec head=fxOffset(fxOffset(origin,fxRight,x*px/128),fxUp,-y*px/128);
    Vec tail=fxOffset(fxOffset(origin,fxRight,tx*px/128),fxUp,-ty*px/128);
    if(s->streak)fxLine(head,tail,s->tail,fade,0);
    float r=px*((life>>11)+1)*.5f;
    if(!s->blend)glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_TRIANGLE_STRIP);
    for(int i=0;i<4;i++)fxVertex(fxOffset(fxOffset(head,fxRight,i&1?r:-r),fxUp,i&2?r:-r),s->color,fade);
    glEnd();
    if(!s->blend)glBlendFunc(GL_SRC_ALPHA,GL_ONE);
}

typedef struct {
    Vec at;
    unsigned born,delay,duration;
    float radius;
    u32 color;
    int smoke;
} FxFlash;
static FxFlash fxFlashes[32];
static void fxFlash(SVec *at,int size,int delay,int duration,u32 color,int smoke){
    static unsigned next;
    fxFlashes[next++%32]=(FxFlash){fxPoint(*at),ticks,delay,duration,size,color,smoke};
}
void spawnOrQueueExplosion(SVec *at,int size,int speed,int delay,int kind){
    if(!at)return;
    if(size<64)fxFlash(at,32,delay,8,0x7f7f7f,1);
    else fxFlash(at,size,delay,max(1,61440/max(speed,1)),kind?0x288aff:0x185aff,0);
}
// level.c has separate effect numbers for projectile hits and actor cues.
void spawnImpactEffectAtCoords(int n,int x,int y,int z,int what){
    SVec at={x,y,z,0};
    switch(what){
    case 0:spawnSparkBurst(2,&at,32,3,255,1,1,0x8fcfcf,0xef8f8f,2000);break;
    case 1:spawnSparkBurst(1,&at,32,3,192,1,1,0x0060ff,0xc08000,2000);break;
    case 5:fxSource(&at,14,0);break;
    case 8:spawnOrQueueExplosion(&at,128,2800,0,1);break;
    case 11:spawnOrQueueExplosion(&at,192,3200,0,0);break;
    case 13:spawnOrQueueExplosion(&at,12,5000,0,0);break;
    case 14:case 15:fxSource(&at,what-9,0);break;
    }
}
int spawnImpactEffectAtPoint(int n,SVec *v,int what){
    if(!v)return -1;
    spawnImpactEffectAtCoords(n,v->x,v->y,v->z,what);
    return 0;
}
static void triggerBlast(SVec *at){
    fxSource(at,16,0);
    spawnSparkBurst(4,at,32,1,192,1,1,0x3f7f7f,0xffffff,1500);
    spawnOrQueueExplosion(at,384,2048,15,ticks&1);
}
void spawnTriggeredEffect(SVec *at,int what){
    if(!at)return;
    switch(what){
    case 0:case 24:spawnSparkBurst(1,at,32,3,192,1,1,0xc08080,0xc08020,2000);break;
    case 5:fxSource(at,10,0);break;
    case 6:{
        // level.c selects the gas preset for these two FEDSHIP vents.
        int gas=D_800B6AD4==0 && ((at->x==-1907 && at->y==8077 && at->z==-22004) ||
                                  (at->x==-896 && at->y==8089 && at->z==-22016));
        fxSource(at,gas?0:1,1);break;
    }
    case 11:fxSource(at,8,1);break;
    case 12:case 21:fxSource(at,9,0);break;
    case 13:case 14:
        fxSource(at,what==13?13:15,0);
        spawnSparkBurst(1,at,32,3,192,1,1,0xff7f3f,0x007f00,2000);break;
    case 15:
        spawnOrQueueExplosion(at,1600,440,15,1);
        spawnSparkBurst(6,at,32,0,32,1,1,0x7fffff,0xff007f,1400);break;
    case 7:case 19:case 34:
        if(what==19)fxSource(at,17,0);
        spawnSparkBurst(1,at,32,1,192,1,1,0xffffff,0xffffff,2000);break;
    case 20:
        triggerBlast(at);
        fxTriggeredExplosionAudio(at);break;
    case 22:fxSource(at,12,0);break;
    case 23:fxSource(at,13,1);break;
    case 25:fxSource(at,16,1);break;
    case 29:fxSource(at,7,0);break;
    case 32:case 33:fxFlash(at,what==32?5:8,0,8,what==32?0x7f7f7f:0xffffff,0);break;
    }
}

typedef struct {
    Vec from,to;
    unsigned born,duration;
    u32 color,end,outer,outerEnd;
} FxArc;
static FxArc fxArcs[8];
int startLightningBolt(Body *a,Body *b,u32 c,u32 d,u32 e,u32 f,int life){
    static unsigned next;
    if(a && b && life>0)
        fxArcs[next++%8]=(FxArc){{a->x,a->y,a->z},{b->x,b->y,b->z+b->height*.5f},
                                ticks,(life+136)/137,c,d,e,f};
    return -1; // No simulation bolt handle or body flags.
}
static void fxParticles(void){
    for(int i=0;i<512;i++)fxSpark(fxSparks+i);
    for(int i=0;i<32;i++){
        FxFlash *f=fxFlashes+i;
        unsigned age=ticks-f->born-f->delay;
        if(age>=f->duration || fxDepth(f->at)>=1024)continue;
        float t=age/(float)f->duration,r=f->radius*(.35f+.9f*t);
        Vec p=fxOffset(f->at,fxForward,-fxPixel(f->at));
        if(f->smoke){
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            p.z+=r*t;
            fxGlow(p,r,f->color,.65f*(1-t));
            glBlendFunc(GL_SRC_ALPHA,GL_ONE);
        }else{
            fxGlow(p,r,f->color,1-t);
            fxGlow(p,r*(1-t),0xdfffff,(1-t)*(1-t));
        }
    }
    for(int i=0;i<8;i++){
        FxArc *a=fxArcs+i;
        unsigned age=ticks-a->born;
        if(age>=a->duration)continue;
        float t=age/(float)a->duration;
        Vec prev=a->from,delta=fxOffset(a->to,a->from,-1);
        u32 seed=ticks*731u+i;
        for(int j=1;j<=16;j++){
            Vec p=fxOffset(a->from,delta,j/16.f);
            if(j<16){
                p=fxOffset(p,fxRight,(int)(fxNoise(&seed)&31)-16);
                p=fxOffset(p,fxUp,(int)(fxNoise(&seed)&31)-16);
            }
            fxBeam(prev,p,10,a->outer,1-t,1-t);
            fxLine(prev,p,a->color,1-t,1-t);
            if(a->outerEnd)fxBeam(prev,p,10,a->outerEnd,t,t);
            if(a->end)fxLine(prev,p,a->end,t,t);
            prev=p;
        }
    }
}
