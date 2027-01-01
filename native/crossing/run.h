#ifndef NATIVE_RIVER_RUN_H
#define NATIVE_RIVER_RUN_H

/* Metres, +Y towards the palace, 30 ticks per second. The two wide
   garden terraces separate the three channels and are safe to retry. */
typedef struct {float x,y,end,half;} RiverBank;
static const RiverBank riverBanks[]={
    {0,-8,4,8},{0,16,24,6.6f},{0,36,44,8},{-1,56,61,5.2f},
    {0,87,96,8},{0,120,128,6.6f},{0,152,169,9}
};
typedef struct {float x,y,scale;int side,lead;} RiverSpan;
/* The sign of scale mirrors the breakup. Lead is the distance (tenths
   of a metre) before the arch where the tank gets a clear shot. */
static const RiverSpan riverSpans[]={
    {0,4,1.25f,1,16},
    {-3,24,1.06f,-1,13},{3,24,-1.15f,1,21},
    {-2.5f,44,-1.1f,1,18},
    {.25f,63,-1.12f,-1,6},{1.85f,75,-1,1,15},
    {-3,96,1,-1,20},{3,96,-1,1,11},
    {-2.6f,108,-1,-1,11},{2.6f,108,1,1,20},
    {-1,128,-1.12f,1,18},{1,140,1.08f,-1,14}
};
enum { RIVER_SPANS=sizeof riverSpans/sizeof *riverSpans,
       RIVER_BANKS=sizeof riverBanks/sizeof *riverBanks,
       RIVER_WATER=-8, RIVER_FLIGHT=16, RIVER_GATE=159 };
enum { RIVER_PLAY,RIVER_SPLASH,RIVER_LOST,RIVER_WON };
typedef struct {
    SpaceVec feet,velocity;
    float bearing;
    int phase,bank,grounded,grace,buffer,air,started,running,splash,onDeck;
    unsigned tick,time,falls,fired[RIVER_SPANS];
} RiverRun;
static void riverStart(RiverRun *r,int retry){
    int bank=retry?r->bank:0;
    *r=(RiverRun){.bank=bank,.grounded=1,.grace=3,.time=retry?r->time:0,
                 .falls=retry?r->falls:0,.feet={0,bank?riverBanks[bank].y+3:0,0}};
}
static int riverAge(const RiverRun *r,int i){
    return r->fired[i]?(int)(r->tick-r->fired[i])-RIVER_FLIGHT:-RIVER_FLIGHT-1;
}
static int riverFrame(const RiverRun *r,int i){
    /* Keep the campaign's timing, starting on contact with the deck. */
    int age=riverAge(r,i);
    return age<=0?0:min(age,RIVER_FRAMES);
}
static int riverTerrace(int bank){return bank==2 || bank==4;}
static float riverRail(const RiverRun *r,float x,float y){
    /* Keep the player on the garden side of the planted parapets. */
    for(int i=0;i<RIVER_BANKS;i++){
        const RiverBank *b=riverBanks+i;
        if(y>=b->y && y<=b->end && fabsf(r->feet.x-b->x)<=b->half)
            return b->x+sfClamp(x-b->x,b->half-.2f);
    }
    for(int i=0;i<RIVER_SPANS;i++){
        const RiverSpan *s=riverSpans+i;
        float v=y-s->y,edge=fabsf(s->scale)*2;
        if(v<=0 || v>=12 || fabsf(r->feet.x-s->x)>edge || fabsf(x-s->x)<edge-.18f)continue;
        float u=copysignf(2.12f,(x-s->x)/s->scale);
        if(riverStone(riverFrame(r,i),u,v,0x90000u)>r->feet.z+.38f)
            return s->x+sfClamp(x-s->x,edge-.18f);
    }
    return x;
}
static float riverFloor(const RiverRun *r,float x,float y,int *bank){
    const float toe=.16f;
    float z=-100;
    *bank=-1;
    for(int i=0;i<RIVER_BANKS;i++){
        const RiverBank *b=riverBanks+i;
        if(y<b->y-toe || y>b->end+toe || fabsf(x-b->x)>b->half)continue;
        /* A foot can land on the lip before the runner's centre crosses it. */
        *bank=i;
        if(y>=b->y && y<=b->end)return 0;
        z=0;
        break;
    }
    for(int i=0;i<RIVER_SPANS;i++){
        const RiverSpan *s=riverSpans+i;
        float u=(x-s->x)/s->scale,v=y-s->y;
        if(fabsf(u)>=3 || v<-.25f || v>12.25f)continue;
        int f=riverFrame(r,i);
        /* Both feet can straddle a narrow crack between pitching slabs. */
        float d=.21f/fabsf(s->scale);
        z=fmaxf(z,riverDeck(f,u,v));
        z=fmaxf(z,riverDeck(f,u-d,v));
        z=fmaxf(z,riverDeck(f,u+d,v));
        z=fmaxf(z,riverDeck(f,u,v-toe));
        z=fmaxf(z,riverDeck(f,u,v+toe));
    }
    if(z>0)*bank=-1;
    return z;
}
static void riverStep(RiverRun *r,int dx,int dy,int jump){
    if(r->phase>=RIVER_LOST)return;
    r->tick++;
    SpaceVec *p=&r->feet,*v=&r->velocity;
    if(r->phase==RIVER_SPLASH){
        if(++r->splash>=26)r->phase=RIVER_LOST;
        return;
    }
    if(dx || dy || jump)r->started=1;
    r->time+=r->started;
    /* One press per leap. Buffer a tap just before landing and give a
       runner three ticks to spring from a slab slipping out from underfoot. */
    if(jump)r->buffer=5;
    if(r->buffer && r->grace){
        r->buffer=r->grace=r->grounded=r->air=0;
        v->z=.334f;
    }
    if(r->buffer)r->buffer--;
    float speed=dx && dy?.16263f:.23f;
    float accel=r->grounded?.085f:.039f;
    v->x+=sfClamp(dx*speed-v->x,accel);
    v->y+=sfClamp(dy*speed-v->y,accel);
    r->running=fabsf(v->x)+fabsf(v->y)>.02f;
    if(dx || dy){
        float d=atan2f(dx,dy)-r->bearing;
        r->bearing+=sfClamp(atan2f(sinf(d),cosf(d)),.44f);
    }
    p->x=riverRail(r,p->x+v->x,p->y+v->y);p->y+=v->y;
    /* The palace facade is closed on either side of the arch. */
    if(p->y>RIVER_GATE && fabsf(p->x)>3.6f && p->z>=0)p->y=RIVER_GATE;
    /* Each tank is cued by the approach, never by time spent in the
       level. On a fork both batteries cover the river. */
    for(int i=0;i<RIVER_SPANS;i++){
        const RiverSpan *s=riverSpans+i;
        if(!r->fired[i] && p->y>=s->y-.1f*s->lead && p->y<s->y+12 && p->z>=-1)
            r->fired[i]=r->tick;
    }
    int bank;
    float floor=riverFloor(r,p->x,p->y,&bank);
    v->z-=.022f;
    float reach=r->grounded?.41f:.15f;
    /* Carry a missed jump down to the water outside the quay wall. */
    if(bank>=0 && p->z < -reach){
        const RiverBank *b=riverBanks+bank;
        if(p->y>=b->y && p->y<=b->end){
            if(p->y-v->y<b->y)p->y=b->y-.01f;
            else if(p->y-v->y>b->end)p->y=b->end+.01f;
            else p->x=b->x+copysignf(b->half+.01f,p->x-b->x);
        }
    }
    if(floor>RIVER_WATER && v->z<=0 && floor>=p->z+v->z-reach && floor<=p->z+reach){
        p->z=floor;v->z=0;r->air=0;r->grounded=1;r->grace=3;
        r->onDeck=bank<0;
        if(riverTerrace(bank))r->bank=max(bank,r->bank);
        if(bank==RIVER_BANKS-1 && p->y>=RIVER_GATE && fabsf(p->x)<=3.6f)r->phase=RIVER_WON;
    }else{
        r->air++;r->grounded=0;
        if(r->grace)r->grace--;
        p->z+=v->z;
    }
    if(p->z<=RIVER_WATER){
        p->z=RIVER_WATER;r->phase=RIVER_SPLASH;r->falls++;
    }
}
#endif
