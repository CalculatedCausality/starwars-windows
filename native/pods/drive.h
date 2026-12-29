#ifndef NATIVE_POD_DRIVE_H
#define NATIVE_POD_DRIVE_H

#include <math.h>
#include "race.h"

/* Only the canyon needs a table. The arena is analytic so its floor and
   bridge stay registered to the original geometry even at the lap seam. */
enum { POD_SAMPLES=4096, POD_EXIT=3584, POD_ENTRY=14336 };
static PodRoad podPath[POD_SAMPLES+1];
static float podCanyon;

static float podLimit(float x,float low,float high){
    return x<low?low:x>high?high:x;
}

static PodRoad podMix(PodRoad a,PodRoad b,float u){
    PodRoad p;
#define POD_BLEND(k) p.k=a.k+(b.k-a.k)*u
    POD_BLEND(x); POD_BLEND(y); POD_BLEND(z);
    POD_BLEND(rx); POD_BLEND(ry); POD_BLEND(grade);
    POD_BLEND(half); POD_BLEND(curve); POD_BLEND(bank);
#undef POD_BLEND
    return p;
}

/* Uniform cubic B-spline. Three collinear controls at either end give
   straight tangents and zero curvature. Heights are relative to the grid. */
static const float podKnots[][4]={
    {-5120,1168,0,1850}, {-5120,7168,0,1850}, {-5120,13168,0,1850},
    {-5120,22300,820,2070}, {4000,26400,2150,1730},
    {15000,23800,2750,1500}, {17100,13900,1650,1420},
    {28400,12900,1050,2180}, {31100,4000,200,1830},
    {26400,-3300,-1050,1660}, {15100,-3000,-1420,1350},
    {12700,-10600,-500,1250}, {23200,-17800,970,1770},
    {20900,-25600,1550,2150}, {11800,-28700,750,2450},
    {1300,-26800,50,1960}, {-5120,-22000,-400,1650},
    {-5120,-16752,0,1850}, {-5120,-10752,0,1850}, {-5120,-4752,0,1850}
};

static PodRoad podSpline(int i,float u){
    float v=1-u;
    float w[]={v*v*v,4-6*u*u+3*u*u*u,4-6*v*v+3*v*v*v,u*u*u};
    float dw[]={-3*v*v,9*u*u-12*u,12*v-9*v*v,3*u*u};
    float ddw[]={6*v,18*u-12,18*v-12,6*u};
    float pos[4]={0},d[3]={0},ax=0,ay=0;
    for(int j=0;j<4;j++){
        const float *k=podKnots[i+j];
        for(int l=0;l<4;l++)pos[l]+=k[l]*w[j];
        for(int l=0;l<3;l++)d[l]+=k[l]*dw[j];
        ax+=k[0]*ddw[j];
        ay+=k[1]*ddw[j];
    }
    float xy=d[0]*d[0]+d[1]*d[1],h=sqrtf(xy);
    float curve=6*(d[1]*ax-d[0]*ay)/(xy*sqrtf(xy+d[2]*d[2]));
    return (PodRoad){pos[0]/6,pos[1]/6,pos[2]/6-26112,d[1]/h,-d[0]/h,
                     d[2]/h,pos[3]/6,curve,-.24f*tanhf(4300*curve)};
}

static void podBuildPath(void){
    if(podCanyon>0)return;
    /* First measure the 3D chords, then resample at equal arc intervals. */
    enum { spans=sizeof podKnots/sizeof podKnots[0]-3 };
    for(int pass=0;pass<2;pass++){
        PodRoad a=podSpline(0,0);
        double s=0;
        int next=0;
        for(int i=0;i<spans;i++)for(int j=1;j<=256;j++){
            PodRoad b=podSpline(i,j/256.f);
            double x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
            double end=s+sqrt(x*x+y*y+z*z);
            if(pass)while(next<POD_SAMPLES){
                double target=(double)podCanyon*next/POD_SAMPLES;
                if(target>end)break;
                podPath[next++]=podMix(a,b,(float)((target-s)/(end-s)));
            }
            s=end;
            a=b;
        }
        podCanyon=(float)s;
        podPath[POD_SAMPLES]=a;
    }
}

static PodRoad podRoad(float distance){
    float length=POD_ENTRY+POD_EXIT+podCanyon;
    float s=distance-floorf((distance+POD_ENTRY)/length)*length;
    if(s<=POD_EXIT)return (PodRoad){-5120,3584+s,-26112,1,0,0,1850,0,0};
    float index=(s-POD_EXIT)*POD_SAMPLES/podCanyon;
    if(index>=POD_SAMPLES)return podPath[POD_SAMPLES];
    int i=(int)index;
    return podMix(podPath[i],podPath[i+1],index-i);
}

static void podReset(PodRace *r){
    podBuildPath();
    *r=(PodRace){.phase=POD_GRID,.tick=-POD_COUNTDOWN,
                 .length=POD_ENTRY+POD_EXIT+podCanyon};
    /* Start in the second row. Leave a little extra room behind the
       driver so the next pair's engines clear the chase camera. */
    for(int i=0;i<POD_COUNT;i++){
        int slot=i==0?2:i<=2?i-1:i;
        r->pod[i].distance=-4096-650*(slot-2)-(slot>=4?320:0);
        r->pod[i].side=(slot&1)?780:-780;
    }
}

static int podRank(const PodRace *r,int id){
    const Pod *p=&r->pod[id];
    if(p->place)return p->place;
    int rank=1;
    for(int i=0;i<POD_COUNT;i++){
        const Pod *q=&r->pod[i];
        if(q->place || q->distance>p->distance ||
           (q->distance==p->distance && i<id))rank++;
    }
    return rank;
}

/* Local separation also works when lapping stationary traffic. */
static float podGap(float delta,float length){
    return delta-length*floorf(delta/length+.5f);
}

static PodInput podPilot(const PodRace *r,int id){
    const Pod *p=&r->pod[id];
    PodRoad ahead=podRoad(p->distance+4*p->speed);
    float bend=ahead.curve*p->speed;
    float target=440*sinf(p->distance*.00017f+id*2.4f)+5500*bend;
    float nearest=2600;
    for(int j=0;j<POD_COUNT;j++){
        const Pod *q=&r->pod[j];
        if(j==id || q->place)continue;
        float gap=podGap(q->distance-p->distance,r->length);
        if(gap>=0 && gap<nearest && fabsf(q->side-p->side)<900){
            nearest=gap;
            target=q->side+(p->side>q->side?950:-950);
            if(fabsf(target)>ahead.half-430)
                target=q->side+(q->side>0?-950:950);
        }
    }
    target=podLimit(target,430-ahead.half,ahead.half-430);
    float steer=(target-p->side)*.0015f-2.3f*p->yaw+10*bend;
    /* The demo saves its first burst until moving; rivals can win the
       launch. Each engine then cycles independently of race position. */
    int window=id?(r->tick+id*41)%(218+id*6):(r->tick+174)%210;
    int boost=window<(id?66:77) && p->heat<.94f && fabsf(bend)<.038f;
    return (PodInput){podLimit(steer,-1,1),1,0,boost};
}

static PodInput podDemoInput(const PodRace *r){
    return podPilot(r,0);
}

static void podDrive(Pod *p,int id,PodInput k){
    PodRoad road=podRoad(p->distance);
    if(p->impact)p->impact--;
    if(p->repair)p->repair--;
    p->boosting=k.throttle && k.boost && !k.brake && !p->hot && !p->repair;
    p->heat=podLimit(p->heat+(p->boosting?.012f:-.006f),0,1);
    if(p->heat>=1){p->hot=1;p->boosting=0;}
    if(p->heat<=.25f)p->hot=0;

    static const float cruise[POD_COUNT]={162,157,151,155,149,156,153};
    float cap=cruise[id]+(p->boosting?47:0)-road.grade*48;
    if(p->repair)cap*=.68f;
    if(k.brake)p->speed-=6;
    else if(!k.throttle)p->speed-=1.3f;
    else p->speed+=podLimit(cap-p->speed,-2.7f,p->boosting?4.8f:2.65f);
    p->speed=podLimit(p->speed,0,205);

    /* Follow most of the road's rotation; residual drift pushes outward
       faster at speed. Ease the nose back in near the shoulder. */
    p->steer+=.25f*(podLimit(k.steer,-1,1)-p->steer);
    float edge=p->side/(road.half-330);
    float aim=.36f*p->steer-6.0f*road.curve*p->speed-.14f*edge*edge*edge;
    p->yaw+=.24f*(aim-p->yaw);
    p->distance+=p->speed*cosf(p->yaw);
    p->side+=p->speed*sinf(p->yaw);
    float wall=podRoad(p->distance).half-330;
    if(fabsf(p->side)>wall){
        float sign=p->side>0?1.f:-1.f;
        p->side=sign*(wall-80);
        p->yaw=-sign*.23f;
        if(!p->impact){
            p->speed*=.62f;
            p->impact=12;
            p->repair=45;
            p->boosting=0;
        }
    }
}

static void podContact(Pod *a,Pod *b,float length){
    float gap=podGap(b->distance-a->distance,length),side=b->side-a->side;
    if(fabsf(gap)>=1100 || fabsf(side)>=760)return;
    float direction=side<0?-1.f:1.f;
    /* Split deep contact immediately. At a wall the other pod takes
       whatever part of the separation the trapped one cannot move. */
    if(fabsf(side)<400){
        float need=400-fabsf(side);
        float roomA=podRoad(a->distance).half-330+direction*a->side;
        float roomB=podRoad(b->distance).half-330-direction*b->side;
        float da=podLimit(need*.5f,need-roomB,roomA);
        a->side-=direction*da;
        b->side+=direction*(need-da);
    }
    float push=direction*(.04f+.08f*(1-fabsf(side)/760));
    a->yaw=podLimit(a->yaw-push,-.6f,.6f);
    b->yaw=podLimit(b->yaw+push,-.6f,.6f);
    Pod *rear=gap>0?a:b,*front=gap>0?b:a;
    float closing=rear->speed-front->speed;
    if(closing>0){
        rear->speed-=closing*.55f;
        /* A parked pod stays parked; the approaching driver deflects. */
        if(front->speed>0)front->speed+=closing*.25f;
        if(closing>45){
            rear->impact=front->impact=12;
            rear->repair=45;
            rear->boosting=0;
        }
    }
}

static void podStep(PodRace *r,PodInput keys){
    if(r->phase==POD_PAUSE || r->phase==POD_RESULT)return;
    if(r->phase==POD_GRID){
        if(++r->tick==0)r->phase=POD_RUN;
        return;
    }
    PodInput controls[POD_COUNT]={keys};
    for(int i=1;i<POD_COUNT;i++)controls[i]=podPilot(r,i);
    r->tick++;
    float crossing[POD_COUNT];
    for(int i=0;i<POD_COUNT;i++){
        Pod *p=&r->pod[i];
        crossing[i]=2;
        if(p->place)continue;
        float before=p->distance;
        podDrive(p,i,controls[i]);
        float line=(p->laps+1)*r->length;
        if(p->distance>=line){
            p->split[p->laps++]=r->tick;
            if(p->laps==POD_LAPS){
                crossing[i]=(line-before)/(p->distance-before);
                p->distance=line;
                p->boosting=0;
            }
        }
    }
    /* Break same-tick ties by the fraction of the tick to the line. */
    for(;;){
        int first=-1;
        for(int i=0;i<POD_COUNT;i++)
            if(crossing[i]<=1 && (first<0 || crossing[i]<crossing[first]))first=i;
        if(first<0)break;
        r->pod[first].place=++r->finished;
        crossing[first]=2;
    }
    for(int i=0;i<POD_COUNT;i++)for(int j=i+1;j<POD_COUNT;j++)
        if(!r->pod[i].place && !r->pod[j].place)
            podContact(&r->pod[i],&r->pod[j],r->length);
    if(r->pod[0].place)r->phase=POD_RESULT;
}
#endif
