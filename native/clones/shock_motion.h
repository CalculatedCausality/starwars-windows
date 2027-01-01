#pragma once
/* actor4.c's malfunction. Cast poses supply a private random stream;
   actors still take the same rolls, damage and shots in the same order. */
typedef s32 (*ShockRoll)(u32 *);
static s32 fixedProduct(s32 a,s32 b){return a*b>>12;}
static void shockStartMotion(Actor *a,int speed){
    a->roundStep=256;
    a->animNext=1;
    a->time=0x7fffffff;
    a->roundAngle=speed;
}
static s32 shockHeading(Actor *a){
    s32 delta=computeShortestAngleDelta(a->angle,a->angleTo);
    s32 distance=delta<0?-delta:delta;
    if(distance<=a->turnSpeed){
        a->turns=0;
        return a->angleTo;
    }
    s32 sign=delta<0?-1:1;
    if(sign*a->turns<4)a->turns+=sign;
    s32 step=fixedProduct(a->turns,a->turnSpeed*4096);
    if(sign*fixedProduct(step,8192)>distance){
        step=fixedProduct(step+delta,2048);
        a->turns-=sign*2;
    }
    return a->angle+step;
}
static void shockPulse(Actor *a,int speed,ShockRoll roll,u32 *seed,void (*hit)(Actor *)){
    a->time=0;
    if(hit)hit(a);
    s32 change=roll(seed)>>3;
    a->angleTo+=a->roundStep<0?change:-change;
    if(roll(seed)<=0xccc)return;
    a->roundStep=roll(seed)>0x800?-256:256;
    speed=fixedProduct(roll(seed),speed);
    a->animNext=speed>50;
    a->roundAngle=speed>50?speed:0;
}
static int shockMotion(Actor *a,int speed,int armed,ShockRoll roll,u32 *seed,
                       void (*hit)(Actor *),int *heading){
    *heading=shockHeading(a);
    s32 sine=lookupFixedSine(*heading),cosine=lookupFixedCosine(*heading);
    a->v.x+=fixedProduct(a->roundAngle,-sine);
    a->v.y+=fixedProduct(a->roundAngle,cosine);
    if((u32)(roll(seed)+0x400)<(u32)a->time)shockPulse(a,speed,roll,seed,hit);
    /* The firing roll is consumed even during cooldown. */
    return armed && roll(seed)>0x800 && (u32)a->time>0x800;
}
static SVec shockAim(Actor *a,ShockRoll roll,u32 *seed){
    s16 pitch=227-fixedProduct(roll(seed),455);
    s16 yaw=a->angle+341-(roll(seed)*341>>11);
    return (SVec){pitch,yaw,0};
}
