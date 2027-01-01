#ifndef NATIVE_SPACE_FLIGHT_H
#define NATIVE_SPACE_FLIGHT_H
#include "battle.h"
#include "capital.h"

static float sfClamp(float x,float limit){
    return fmaxf(-limit,fminf(limit,x));
}
static SpaceVec sfUnit(SpaceVec v){
    float d=spaceLength(v);
    return d>.0001f ? spaceScale(v,1/d) : (SpaceVec){0,1,0};
}
static SpaceVec sfHeading(const SpaceShip *s){
    return spaceForward(s->yaw,s->pitch);
}
static void sfFace(SpaceShip *s,SpaceVec dir){
    s->yaw=atan2f(dir.x,dir.y);
    s->pitch=asinf(sfClamp(sfUnit(dir).z,.995f));
}

/* First intersection along a finite segment, in metres. */
static float sfContact(SpaceVec start,SpaceVec dir,float range,SpaceVec centre,float radius){
    SpaceVec v=spaceSub(centre,start);
    float along=spaceDot(v,dir),outside=spaceDot(v,v)-radius*radius;
    if(outside<=0)return 0;
    if(along>0 && along*along>=outside){
        float entry=along-sqrtf(along*along-outside);
        if(entry<=range)return entry;
    }
    return range+1;
}
static float sfCover(const SpaceMatch *m,SpaceVec start,SpaceVec dir,float range,float margin){
    float first=m->assault?spaceHullRay(start,dir,range,1):range+1;
    if(m->map)for(int i=0;i<SPACE_ROCKS;i++){
        const SpaceRock *r=&spaceRocks[i];
        first=fminf(first,sfContact(start,dir,range,r->centre,r->radius+margin));
    }
    return first;
}

static void sfDamage(SpaceMatch *m,int seat,int owner,int damage){
    SpaceShip *s=&m->ship[seat];
    if(!s->hp || s->shield)return;
    s->hit=7;
    s->hp-=damage;
    if(s->hp>0)return;
    s->hp=0;
    s->respawn=SPACE_RESPAWN;
    s->deaths++;
    s->boost=s->lock=0;
    s->target=-1;
    if((unsigned)owner<SPACE_SEATS && ((owner^seat)&1))m->ship[owner].kills++;
    if(m->tickets[seat&1])m->tickets[seat&1]--;
}

#include "boarding.h"

static void sfSpawn(SpaceMatch *m,int seat){
    if(m->assault){sbSpawn(m,seat);return;}
    SpaceShip *s=&m->ship[seat];
    int wing=seat/2,side=(seat&1)?-1:1;
    int row=(wing+1)/2;
    float offset=(wing&1?1:-1)*row*60.0f;
    SpaceVec p={side*offset,side*(-800+row*37.0f),((wing%3)-1)*42.0f};
    if(!wing)p.z=0;
    if(s->deaths){
        /* Vary the launch lane and maximise clearance from enemy pilots.
           The seat offset keeps simultaneous replacements apart. */
        float best=-1;
        for(int j=0;j<5;j++){
            int lane=(j+s->deaths+wing)%5-2;
            SpaceVec v={lane*350.0f+offset*.4f,-side*(1020.0f+row*26),p.z+lane*85};
            float nearest=900;
            for(int k=1-(seat&1);k<SPACE_SEATS;k+=2)
                if(m->ship[k].hp)nearest=fminf(nearest,spaceLength(spaceSub(v,m->ship[k].pos)));
            if(nearest>best){best=nearest;p=v;}
        }
    }
    *s=(SpaceShip){.pos=p,.hp=100,.energy=100,.speed=4,.shield=SPACE_SHIELD,
                   .target=-1,.kills=s->kills,.deaths=s->deaths};
    if(s->deaths)sfFace(s,spaceScale(p,-1));
    else if(side<0)s->yaw=3.14159265f;
}
static void spaceReset(SpaceMatch *m,int map){
    memset(m,0,sizeof *m);
    m->map=map==1;
    m->winner=-1;
    m->tickets[0]=m->tickets[1]=SPACE_LIVES;
    for(int i=0;i<SPACE_SEATS;i++)sfSpawn(m,i);
}
static inline void spaceNewMatch(SpaceMatch *m,int map,int assault){
    spaceReset(m,map);
    if(!assault)return;
    m->assault=1;
    for(int team=0;team<2;team++){
        m->tickets[team]=SPACE_RESERVES;
        for(int j=0;j<SPACE_SYSTEMS;j++)
            m->system[team][j]=(SpaceSystem){.hp=100,.owner=-1,.target=-1};
        for(int j=0;j<SPACE_GUARDS;j++)m->guard[team][j].hp=100;
    }
    for(int i=0;i<SPACE_SEATS;i++)sbSpawn(m,i);
}

/* Reflect the nose into open space, including at a grazing impact. */
static void sfBounce(SpaceShip *s,SpaceVec normal){
    SpaceVec f=sfHeading(s);
    float dot=spaceDot(f,normal);
    sfFace(s,spaceAdd(f,spaceScale(normal,fmaxf(.4f,-dot)-dot)));
}
/* The same flight stick, banking and engine reserve in orbit and over the plains. */
static void sfSteer(SpaceShip *s,SpaceInput in,unsigned tick,int recharge,float pitchLimit){
    float turn=sfClamp(in.turn*.01f,1);
    s->boost=(in.buttons&SPACE_BOOST) && s->energy>=2;
    if(s->boost)s->energy-=2;
    else if(s->energy<100 && !(tick%2) && !(in.buttons&SPACE_BOOST) && recharge)s->energy++;
    float rate=.046f-.0035f*(s->speed-4);
    s->yaw+=turn*rate;
    if(s->yaw>3.14159265f)s->yaw-=6.28318531f;
    if(s->yaw< -3.14159265f)s->yaw+=6.28318531f;
    s->pitch=sfClamp(s->pitch+sfClamp(in.climb*.01f,1)*rate,pitchLimit);
    s->bank+=(turn*.95f-s->bank)*.16f;
}
static void sfMove(SpaceMatch *m,int seat,SpaceInput in){
    SpaceShip *s=&m->ship[seat];
    if(s->shield)s->shield--;
    if(s->hit)s->hit--;
    if(s->laser)s->laser--;
    if(s->missile)s->missile--;
    if(m->assault && sbControl(m,seat,in))return;
    SpaceVec from=s->pos;
    sfSteer(s,in,m->tick,spaceOperational(m,seat&1,SPACE_REACTOR),1.48f);
    float throttle=sfClamp(in.throttle*.01f,1);
    float speed=s->boost?9:4.3f+throttle*1.7f;
    s->speed+=(speed-s->speed)*.12f;
    s->pos=spaceAdd(s->pos,spaceScale(sfHeading(s),s->speed));
    if(spaceLength(s->pos)>spaceRadius(m)){
        SpaceVec n=sfUnit(s->pos);
        s->pos=spaceScale(n,spaceRadius(m)-1);
        sfBounce(s,spaceScale(n,-1));
    }
    SpaceVec normal;
    if(m->assault && spaceHullMove(from,&s->pos,&normal)){
        sfBounce(s,normal);
        s->speed=2;
        sfDamage(m,seat,-1,30);
    }
    if(m->map)for(int i=0;i<SPACE_ROCKS;i++){
        const SpaceRock *r=&spaceRocks[i];
        SpaceVec delta=spaceSub(s->pos,r->centre);
        if(spaceLength(delta)<r->radius+7){
            SpaceVec n=sfUnit(delta);
            s->pos=spaceAdd(r->centre,spaceScale(n,r->radius+8));
            sfBounce(s,n);
            s->speed=2;
            sfDamage(m,seat,-1,30);
        }
    }
}

/* The avoidance pass can press a wing against a rock or the perimeter.
   Constrain the correction without charging another impact for the move. */
static void sfSlide(const SpaceMatch *m,SpaceShip *s,SpaceVec shift){
    SpaceVec p=spaceAdd(s->pos,shift);
    if(spaceLength(p)>spaceRadius(m))p=spaceScale(sfUnit(p),spaceRadius(m)-1);
    if(m->map)for(int i=0;i<SPACE_ROCKS;i++){
        const SpaceRock *r=&spaceRocks[i];
        SpaceVec v=spaceSub(p,r->centre);
        if(spaceLength(v)<r->radius+7)p=spaceAdd(r->centre,spaceScale(sfUnit(v),r->radius+8));
    }
    SpaceVec normal;
    if(m->assault)spaceHullMove(s->pos,&p,&normal);
    s->pos=p;
}

/* Split a predicted near miss sideways, leaving thrust and aim alone.
   Pure radial separation would pin two nose-to-nose pilots together. */
static void sfSeparate(SpaceMatch *m){
    SpaceVec velocity[SPACE_SEATS];
    for(int i=0;i<SPACE_SEATS;i++)if(spaceFlying(m->ship+i))
        velocity[i]=spaceScale(sfHeading(m->ship+i),m->ship[i].speed);
    for(int pass=0;pass<8;pass++){
        int moved=0;
        for(int i=0;i<SPACE_SEATS;i++)for(int j=i+1;j<SPACE_SEATS;j++){
            SpaceShip *a=m->ship+i,*b=m->ship+j;
            if(!spaceFlying(a) || !spaceFlying(b))continue;
            SpaceVec d=spaceSub(b->pos,a->pos);
            float dd=spaceDot(d,d);
            if(dd>160*160)continue;
            SpaceVec n=d;
            float push;
            if(!pass){
                SpaceVec v=spaceSub(velocity[i],velocity[j]);
                float t=spaceDot(d,v)/fmaxf(.001f,spaceDot(v,v));
                if(t<=0 || t>7)continue;
                n=spaceSub(d,spaceScale(v,t));
                float miss=spaceLength(n);
                if(miss>=28)continue;
                if(miss<.01f)n=(SpaceVec){v.y,-v.x,0};
                push=(28-miss)*.5f/(1+t);
            }else{
                /* Settle crowded groups and coincident replacements in seat order. */
                if(dd>=24*24)continue;
                push=(24.1f-sqrtf(dd))*.5f;
            }
            SpaceVec shift=spaceScale(sfUnit(n),push);
            sfSlide(m,a,spaceScale(shift,-1));
            sfSlide(m,b,shift);
            moved=1;
        }
        if(pass && !moved)break;
    }
}

/* Estimate target travel during a laser's time of flight. */
static SpaceVec sfLead(SpaceVec v,const SpaceShip *target){
    return spaceAdd(v,spaceScale(sfHeading(target),target->speed*spaceLength(v)/38));
}
#include "raiders.h"

static SpaceInput spaceBot(const SpaceMatch *m,int seat){
    const SpaceShip *s=&m->ship[seat];
    SpaceInput in={0};
    if(!s->hp)return in;
    if(m->assault && sbBot(m,seat,&in))return in;
    SpaceVec f=sfHeading(s),goal=spaceScale(s->pos,-1);
    float best=1e9f,range=1e9f;
    for(int i=1-(seat&1);i<SPACE_SEATS;i+=2){
        const SpaceShip *t=&m->ship[i];
        if(!spaceFlying(t))continue;
        SpaceVec v=spaceSub(t->pos,s->pos);
        float d=spaceLength(v);
        float cost=d-420*spaceDot(f,sfUnit(v))+(t->shield?260:0)-(s->target==i?160:0);
        if(cost<best){
            best=cost;
            range=d;
            goal=sfLead(v,t);
        }
    }
    float aim=spaceDot(f,sfUnit(goal));
    /* Independent burst and tracking windows leave time to dodge between
       passes, without making the human pilot wait for the same cadence. */
    if(aim>.978f && range<850 && (m->tick+seat*17)%79<15)in.buttons|=SPACE_FIRE;
    if(aim>.93f && range<1000 && (m->tick+seat*29)%223<40)in.buttons|=SPACE_MISSILE;
    in.throttle=range>550?100:aim<.8f?-90:0;
    /* Stagger straight extensions so pursuers break tight turning fights. */
    int extend=(m->tick+seat*53)%263<42 && range<350 && aim<.6f;
    if(extend || (range>950 && aim>.92f && s->energy>40)){
        in.buttons|=SPACE_BOOST;
        if(extend)goal=f;
    }
    if(spaceLength(s->pos)>(m->assault?1560:SPACE_RADIUS-210))goal=spaceScale(s->pos,-1);
    if(sfCover(m,s->pos,f,135,15)<=135){
        goal=spaceAdd(f,spaceScale(spaceRight(s->yaw),seat%3?1:-1));
        in.throttle=-100;
        in.buttons&=~SPACE_BOOST;
    }
    float yaw=atan2f(spaceDot(goal,spaceRight(s->yaw)),
                     spaceDot(goal,spaceForward(s->yaw,0)));
    float pitch=asinf(sfClamp(sfUnit(goal).z,1))-s->pitch;
    in.turn=(int8_t)sfClamp(yaw*1800,100);
    in.climb=(int8_t)sfClamp(pitch*1800,100);
    return in;
}

static int sfLaunch(SpaceMatch *m,int seat,int target,SpaceVec dir){
    for(int i=0;i<SPACE_SHOTS;i++)if(!m->shot[i].life){
        m->shot[i]=(SpaceShot){m->ship[seat].pos,spaceScale(dir,target<0?38:17),
                               target<0?24:78,seat,target};
        return 1;
    }
    return 0;
}
static const float fighterAssist=.992f;
static void sfWeapons(SpaceMatch *m,int seat,SpaceInput in){
    SpaceShip *s=&m->ship[seat];
    SpaceVec f=sfHeading(s),laser=f;
    int target=-1;
    float best=.945f,assist=fighterAssist;
    for(int i=1-(seat&1);i<SPACE_SEATS;i+=2){
        SpaceShip *t=&m->ship[i];
        if(!spaceFlying(t) || t->shield)continue;
        SpaceVec v=spaceSub(t->pos,s->pos);
        float d=spaceLength(v);
        if(d>1050)continue;
        SpaceVec dir=sfUnit(v),lead=sfUnit(sfLead(v,t));
        float aim=spaceDot(f,dir),alignment=fmaxf(aim,spaceDot(f,lead));
        if(aim<.945f && alignment<assist)continue;
        if(sfCover(m,s->pos,dir,d,0)<=d)continue;
        if(alignment>assist){assist=alignment;laser=lead;}
        if(aim>=.945f && i==s->target)aim+=.025f;
        if(aim>best){best=aim;target=i;}
    }
    if(m->assault){
        int enemy=1-(seat&1);
        for(int j=SPACE_PORT;j<SPACE_SYSTEMS;j++)if(m->system[enemy][j].hp){
            SpaceVec gun=spaceSub(spaceWorld(enemy,spacePart(j)),s->pos);
            float d=spaceLength(gun);
            SpaceVec dir=sfUnit(gun);
            float dot=spaceDot(f,dir);
            if(d<915 && dot>assist && sfCover(m,s->pos,dir,d,0)>d){
                assist=dot;
                laser=dir;
            }
        }
        if(!spaceOperational(m,seat&1,SPACE_MAGAZINE))in.buttons&=~SPACE_MISSILE;
    }
    if(target!=s->target || !(in.buttons&SPACE_MISSILE) || s->missile)s->lock=0;
    s->target=target;
    if(target>=0 && (in.buttons&SPACE_MISSILE) && !s->missile){
        if(s->lock<SPACE_LOCK)s->lock++;
        if(s->lock==SPACE_LOCK && sfLaunch(m,seat,target,f)){
            s->missile=SPACE_RELOAD;
            s->lock=0;
        }
    }
    if((in.buttons&SPACE_FIRE) && !s->laser && sfLaunch(m,seat,-1,laser))s->laser=5;
}
static void sfAdvanceShot(SpaceMatch *m,SpaceShot *q){
    if(q->target>=0){
        SpaceShip *t=&m->ship[q->target];
        if(!spaceFlying(t)){q->life=0;return;}
        SpaceVec want=sfUnit(spaceSub(t->pos,q->pos));
        q->vel=spaceScale(sfUnit(spaceAdd(q->vel,spaceScale(want,5))),17);
    }
    float range=spaceLength(q->vel);
    SpaceVec dir=sfUnit(q->vel);
    float first=sfCover(m,q->pos,dir,range,0);
    int victim=-1;
    for(int i=1-(q->owner&1);i<SPACE_SEATS;i+=2){
        SpaceShip *s=&m->ship[i];
        if(!spaceFlying(s) || s->shield)continue;
        float d=sfContact(q->pos,dir,range,s->pos,q->target<0?12:16);
        if(d<first){first=d;victim=i;}
    }
    if(m->assault && q->owner<SPACE_SEATS){
        int team=1-(q->owner&1),part=-1;
        for(int j=SPACE_PORT;j<SPACE_SYSTEMS;j++)if(m->system[team][j].hp){
            float d=sfContact(q->pos,dir,range,spaceWorld(team,spacePart(j)),15);
            if(d<first){first=d;part=j;}
        }
        if(part>=0){
            sbHitSystem(m,team,part,q->owner,spaceOperational(m,team,SPACE_SCREEN)?10:25);
            q->life=0;
            return;
        }
    }
    if(first<=range){
        if(victim>=0)sfDamage(m,victim,q->owner,q->target<0?14:48);
        q->life=0;
    }else{
        q->pos=spaceAdd(q->pos,q->vel);
        q->life--;
    }
}
static void spaceStep(SpaceMatch *m,const SpaceInput inputs[SPACE_SEATS]){
    if(m->winner!=-1)return;
    /* Decide from one snapshot. Resolve all impacts before deciding a draw. */
    SpaceInput orders[SPACE_SEATS];
    for(int i=0;i<SPACE_SEATS;i++)
        orders[i]=(m->humans&(1u<<i))?inputs[i]:spaceBot(m,i);
    m->tick++;
    /* A hand blaster can kill another pilot during movement. Only advance
       timers that existed at the start of this tick, regardless of seat. */
    uint32_t ready=0;
    for(int i=0;i<SPACE_SEATS;i++){
        SpaceShip *s=m->ship+i;
        if(!s->hp && s->respawn && !--s->respawn)ready|=1u<<i;
    }
    for(int i=0;i<SPACE_SEATS;i++){
        SpaceShip *s=&m->ship[i];
        if(s->hp)sfMove(m,i,orders[i]);
        else if(ready&(1u<<i))sfSpawn(m,i);
    }
    sfSeparate(m);
    for(int i=0;i<SPACE_SEATS;i++)if(spaceFlying(m->ship+i))sfWeapons(m,i,orders[i]);
    for(int i=0;i<SPACE_SHOTS;i++)if(m->shot[i].life)sfAdvanceShot(m,&m->shot[i]);
    if(m->assault)sbSystems(m);
    if(!m->tickets[0] || !m->tickets[1])
        m->winner=m->tickets[0]?0:m->tickets[1]?1:2;
}
#endif
