#ifndef NATIVE_SPACE_WIRE_H
#define NATIVE_SPACE_WIRE_H
#include "battle.h"

/* Fixed-size records: magic, kind, version, then little-endian fields.
   The first client record requests a team. Each reply carries the seat. */
enum {
    SL_HELLO='H', SL_INPUT='I', SL_FRAME='F', SL_VERSION=2,
    SL_SMALL=8, SL_SIZE=8+4*(9+30*SPACE_SEATS+9*SPACE_SHOTS+
                              2*(6*SPACE_SYSTEMS+7*SPACE_GUARDS))
};
static void slHeader(uint8_t *p,int kind){
    p[0]='S'; p[1]='B'; p[2]=kind; p[3]=SL_VERSION;
}
static int slKind(const uint8_t *p,int kind){
    return p[0]=='S' && p[1]=='B' && p[2]==kind && p[3]==SL_VERSION;
}
static int slControls(const uint8_t *p,SpaceInput *in){
    if(!slKind(p,SL_INPUT) || p[4]>200 || p[5]>200 || p[6]>200 ||
       (p[7]&~(SPACE_FIRE|SPACE_MISSILE|SPACE_BOOST|SPACE_USE|SPACE_LEFT|SPACE_RIGHT|SPACE_USE_TAP)) ||
       ((p[7]&SPACE_USE_TAP) && !(p[7]&SPACE_USE)))return 0;
    *in=(SpaceInput){p[4]-100,p[5]-100,p[6]-100,p[7]};
    return 1;
}

/* The encoder reads only named scalars. Decode into a private candidate;
   even an error in the last shot must leave the displayed match intact. */
typedef struct {uint8_t *p; int read,ok;} SlCodec;
static uint32_t slWord(SlCodec *c,uint32_t n){
    uint8_t *p=c->p;
    c->p+=4;
    if(c->read)return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
    p[0]=n; p[1]=n>>8; p[2]=n>>16; p[3]=n>>24;
    return n;
}
static void slInt(SlCodec *c,int *value,int low,int high){
    int n=(int32_t)slWord(c,c->read?0:(uint32_t)*value);
    if(n<low || n>high)c->ok=0;
    else if(c->read)*value=n;
}
static void slReal(SlCodec *c,float *value,float low,float high){
    uint32_t bits=0;
    float f;
    _Static_assert(sizeof f==sizeof bits,"wire requires binary32");
    if(!c->read)memcpy(&bits,value,sizeof bits);
    bits=slWord(c,bits);
    memcpy(&f,&bits,sizeof f);
    if(!(f>=low && f<=high))c->ok=0;
    else if(c->read)*value=f;
}
static void slVec(SlCodec *c,SpaceVec *v,float limit){
    slReal(c,&v->x,-limit,limit);
    slReal(c,&v->y,-limit,limit);
    slReal(c,&v->z,-limit,limit);
}
static int slFrame(uint8_t *data,SpaceMatch *match,int *seat,int read){
    SpaceMatch candidate;
    SpaceMatch *m=read?&candidate:match;
    SlCodec c={data+4,read,1};
    int id=read?-1:*seat;
    if(read){
        if(!slKind(data,SL_FRAME))return 0;
        memset(m,0,sizeof *m);
    }else slHeader(data,SL_FRAME);
    slInt(&c,&id,0,SPACE_SEATS-1);
    slInt(&c,&m->tick,0,1000000000);
    slInt(&c,&m->map,0,SPACE_MAPS-1);
    for(int i=0;i<2;i++)slInt(&c,&m->tickets[i],0,SPACE_RESERVES);
    slInt(&c,&m->winner,-1,2);
    uint32_t humans=slWord(&c,m->humans);
    if(!c.ok || (*seat>=0 && id!=*seat) || !(humans&(1u<<id)) ||
       humans>>SPACE_SEATS || !(humans&3&~(1u<<id)))return 0;
    int count=0;
    for(uint32_t h=humans;h;h&=h-1)count++;
    if(count<2 || count>SPACE_PLAYERS)return 0;
    if(read)m->humans=humans;
    for(int i=0;i<SPACE_SEATS;i++){
        SpaceShip *s=&m->ship[i];
        slVec(&c,&s->pos,SPACE_FLEET_RADIUS);
        slReal(&c,&s->yaw,-3.15f,3.15f);
        slReal(&c,&s->pitch,-1.58f,1.58f);
        slReal(&c,&s->bank,-1,1);
        slReal(&c,&s->speed,0,9);
        slInt(&c,&s->hp,0,100);
        slInt(&c,&s->energy,0,100);
        slInt(&c,&s->respawn,0,SPACE_RESPAWN);
        slInt(&c,&s->shield,0,SPACE_SHIELD);
        slInt(&c,&s->hit,0,7);
        slInt(&c,&s->laser,0,5);
        slInt(&c,&s->missile,0,SPACE_RELOAD);
        slInt(&c,&s->boost,0,1);
        slInt(&c,&s->target,-1,SPACE_SEATS-1);
        slInt(&c,&s->lock,0,SPACE_LOCK);
        slInt(&c,&s->kills,0,2*SPACE_RESERVES+SPACE_SEATS);
        slInt(&c,&s->deaths,0,SPACE_RESERVES+1);
        slInt(&c,&s->mode,SPACE_FLYING,SPACE_FOOT);
        slInt(&c,&s->base,0,1);
        slInt(&c,&s->pad,0,SPACE_PADS-1);
        slInt(&c,&s->phase,0,SPACE_LAND_TICKS);
        slInt(&c,&s->held,0,SPACE_USE_HELD|SPACE_WAIT_RELEASE);
        slInt(&c,&s->hull,0,100);
        slInt(&c,&s->plants,0,SPACE_SYSTEMS);
        slInt(&c,&s->pilot,0,100);
        slVec(&c,&s->beam,SPACE_FLEET_RADIUS);
    }
    slInt(&c,&m->assault,0,1);
    for(int team=0;team<2;team++){
        slInt(&c,&m->breach[team],0,SPACE_EVAC);
        for(int j=0;j<SPACE_SYSTEMS;j++){
            SpaceSystem *s=&m->system[team][j];
            slInt(&c,&s->hp,0,100);
            slInt(&c,&s->hit,0,SPACE_HZ);
            slInt(&c,&s->charge,0,SPACE_CHARGE);
            slInt(&c,&s->owner,-1,SPACE_SEATS-1);
            slInt(&c,&s->cooldown,0,3*SPACE_HZ);
            slInt(&c,&s->target,-1,SPACE_SEATS-1);
        }
        for(int j=0;j<SPACE_GUARDS;j++){
            SpaceGuard *g=&m->guard[team][j];
            slInt(&c,&g->hp,0,100);
            slInt(&c,&g->hit,0,SPACE_HZ);
            slInt(&c,&g->respawn,0,SPACE_GUARD_WAIT);
            slInt(&c,&g->cooldown,0,3*SPACE_HZ);
            slVec(&c,&g->beam,SPACE_FLEET_RADIUS);
        }
    }
    if(!c.ok)return 0;
    if(!m->assault && (m->tickets[0]>SPACE_LIVES || m->tickets[1]>SPACE_LIVES))return 0;
    for(int i=0;i<SPACE_SHOTS;i++){
        SpaceShot *s=&m->shot[i];
        slVec(&c,&s->pos,2*spaceRadius(m));
        slVec(&c,&s->vel,39);
        slInt(&c,&s->life,0,78);
        slInt(&c,&s->owner,0,SPACE_SEATS+1);
        slInt(&c,&s->target,-1,SPACE_SEATS-1);
    }
    if(!c.ok || c.p!=data+SL_SIZE)return 0;
    if(read){*match=candidate; *seat=id;}
    return 1;
}
#endif
