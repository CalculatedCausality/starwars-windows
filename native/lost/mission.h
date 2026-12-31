#ifndef NATIVE_LOST_MISSION_H
#define NATIVE_LOST_MISSION_H

/* The surviving takes describe the encounters. The routes, triggers and
   vehicle handling are new. All distances are metres, +Y down the course. */
enum { LM_SWAMP=1, LM_RIVER, LM_TANK };
enum { LM_PLAY, LM_WON, LM_FAILED };
enum { LM_RIFLE, LM_SCOUT, LM_ARMOUR, LM_BARRIER };
enum { LM_RED, LM_SHELL, LM_BLUE, LM_CANNON, LM_ROCKET };
enum { LM_FOES=48, LM_SHOTS=96, LM_SPARKS=32 };
typedef struct {
    SpaceVec p,home;
    float bearing,elevation;
    int kind,hp,wait,flash,hit,walking;
} LostEnemy;
typedef struct {
    SpaceVec p,v;
    int kind,life,owner;
    float range;
} LostRound;
typedef struct {SpaceVec p;int age,size;} LostSpark;
typedef struct {
    int mode,phase,ending,aboard,rocket,briefed,met,cued;
    int dialogue[5],line;
    int health,hull,shown,hit,guard,swing,gun,cannon,boost,walking;
    int foes,shots,kills,parries,breaks,collisions;
    unsigned tick;
    SpaceVec p,velocity,craft;
    float bearing,heading,turret,elevation,lean,chase;
    LostEnemy enemy[LM_FOES];
    LostRound rounds[LM_SHOTS];
    LostSpark sparks[LM_SPARKS];
    unsigned spark;
} LostMission;
typedef struct {int dx,dy,use,jump,hold,attack,block;} LostInput;
static const SpaceVec lostTroops[]={{-1.7f,4,0},{2,5,0}};
static const SpaceVec lostCaptain={-10,19,0},lostRally={0,182,0};
static const SpaceVec lostPickup={-8.85f,19.2f,0};
static const int lostGateY[]={54,110};

static float lostDistance(SpaceVec a,SpaceVec b){return hypotf(a.x-b.x,a.y-b.y);}
static int lostByTroops(SpaceVec p){
    return lostDistance(p,lostTroops[0])<3 || lostDistance(p,lostTroops[1])<3;
}
static SpaceVec lostAbove(SpaceVec p,float height){p.z+=height;return p;}
static float lostDirection(SpaceVec from,SpaceVec to){return atan2f(to.x-from.x,to.y-from.y);}
static float lostTurn(float now,float target,float speed){
    float d=target-now;
    return now+sfClamp(atan2f(sinf(d),cosf(d)),speed);
}
static int lostHP(const LostMission *m){return m->aboard?m->hull:m->health;}
static float lostRadius(int mode){return mode==LM_TANK?3.05f:.77f;}
static float lostTrack(int mode,float y){
    return mode==LM_SWAMP?swampCentre(y):mode==LM_TANK?theedCentre(y):0;
}
static float lostHalf(int mode,float y){
    return mode==LM_SWAMP?swampWidth(y):mode==LM_TANK?theedWidth(y):14;
}
static int lostObstacles(int mode){
    if(mode==LM_SWAMP)return sizeof swampTrees/sizeof *swampTrees;
    if(mode==LM_RIVER)return sizeof antiCover/sizeof *antiCover;
    return sizeof aatCover/sizeof *aatCover;
}
static SpaceDeckBox lostCover(int mode,int n){
    const float *r=mode==LM_RIVER?antiCover[n]:aatCover[n];
    return (SpaceDeckBox){{r[0],r[1],-1},{r[2],r[3],r[4]}};
}
static SpaceDeckBox lostBarrier(const LostEnemy *e){
    float width=theedWidth(e->p.y);
    return (SpaceDeckBox){{e->p.x-width,e->p.y-.59f,0},{e->p.x+width,e->p.y+.59f,3.3f}};
}
static int lostOverlaps(SpaceDeckBox b,SpaceVec p,float r){
    float dx=p.x-fmaxf(b.lo.x,fminf(p.x,b.hi.x));
    float dy=p.y-fmaxf(b.lo.y,fminf(p.y,b.hi.y));
    return dx*dx+dy*dy<r*r;
}
static int lostClear(int mode,SpaceVec p,float r){
    if(p.y< -6+r || p.y>(mode==LM_RIVER?24:mode==LM_TANK?172:190)-r)return 0;
    /* The avenue narrows to the arch's seven-metre half-width at the
       first column. Its road edges continue through the palace vault. */
    if(fabsf(p.x-lostTrack(mode,p.y))+r>lostHalf(mode,p.y))return 0;
    for(int i=0;i<lostObstacles(mode);i++){
        if(mode==LM_SWAMP){
            const float *t=swampTrees[i];
            if(hypotf(p.x-t[0],p.y-t[1])<r+t[2])return 0;
        }else if(lostOverlaps(lostCover(mode,i),p,r))return 0;
    }
    return 1;
}
/* The same solid corners and trunks stop a strafe, a round and a sight line. */
static float lostCoverRay(int mode,SpaceVec start,SpaceVec dir,float range){
    float nearHit=range+1;
    for(int i=0;i<lostObstacles(mode);i++){
        if(mode==LM_SWAMP){
            const float *t=swampTrees[i];
            float h=hypotf(dir.x,dir.y);
            if(h<.001f)continue;
            float d=sfContact(start,scV(dir.x/h,dir.y/h,0),range*h,
                              scV(t[0],t[1],start.z),t[2]);
            if(d<=range*h)nearHit=fminf(nearHit,d/h);
        }else{
            SpaceDeckBox box=lostCover(mode,i);
            nearHit=fminf(nearHit,spaceBoxRay(start,dir,range,&box,0));
        }
    }
    return nearHit;
}
static int lostFits(const LostMission *m,SpaceVec p,int riding){
    float r=riding?lostRadius(m->mode):.36f;
    if(!lostClear(m->mode,p,r))return 0;
    if(!riding && m->mode!=LM_RIVER && lostDistance(p,m->craft)<r+lostRadius(m->mode))return 0;
    if(m->mode==LM_SWAMP){
        if(!riding && p.y>6.8f && p.y<171.2f)return 0;
        if(riding && p.y>178)return 0;
    }
    if(m->mode==LM_RIVER){
        if(lostDistance(p,lostCaptain)<.8f)return 0;
        for(int i=0;i<2;i++)if(lostDistance(p,lostTroops[i])<.75f)return 0;
    }
    for(int i=0;i<m->foes;i++){
        const LostEnemy *e=m->enemy+i;
        if(!e->hp)continue;
        if(e->kind==LM_BARRIER && lostOverlaps(lostBarrier(e),p,r))return 0;
        if(e->kind==LM_ARMOUR && lostDistance(e->p,p)<r+3.05f)return 0;
    }
    return 1;
}
static void lostPlace(LostMission *m,int kind,float x,float y,int hp){
    CHECK(m->foes<LM_FOES);
    SpaceVec p={x,y,0};
    /* Keep each patrol in the open on its side of the lane. */
    if(kind!=LM_BARRIER && !(kind==LM_ARMOUR && m->mode==LM_RIVER)){
        float r=kind==LM_ARMOUR?3.05f:kind==LM_SCOUT?.9f:.45f;
        for(int j=0;!lostClear(m->mode,p,r) && j<48;j++)
            p.x=x+(j%2?1:-1)*(1+j/2)*.5f;
        CHECK(lostClear(m->mode,p,r));
    }
    int i=m->foes++;
    m->enemy[i]=(LostEnemy){.p=p,.home=p,.kind=kind,.hp=hp,.bearing=3.14159265f,
                            .wait=kind==LM_ARMOUR?62:14+i*13%33};
}
static void lostStart(LostMission *m,int mode){
    *m=(LostMission){.mode=mode,.health=100,.hull=100,.shown=100,.craft={0,3.9f,0}};
    if(mode==LM_RIVER){
        lostPlace(m,LM_ARMOUR,0,46,1);
        lostPlace(m,LM_RIFLE,-7,16,1);
        lostPlace(m,LM_RIFLE,-4,20,1);
        lostPlace(m,LM_RIFLE,10,19,1);
        lostPlace(m,LM_RIFLE,5,22,1);
    }else if(mode==LM_SWAMP){
        static const float patrol[][2]={
            {-4,25},{3,29},{2,49},{-5,54},{5,58},{-3,78},{4,85},
            {-6,99},{1,105},{6,109},{-2,127},{5,134},{-5,149},{2,156}
        };
        for(unsigned i=0;i<sizeof patrol/sizeof *patrol;i++){
            float y=patrol[i][1];
            lostPlace(m,LM_SCOUT,swampCentre(y)+patrol[i][0],y,2);
        }
        lostPlace(m,LM_RIFLE,-3.5f,175,1);
        lostPlace(m,LM_RIFLE,3.5f,175,1);
    }else{
        for(int i=0;i<2;i++){
            float y=lostGateY[i];
            lostPlace(m,LM_BARRIER,theedCentre(y),y,2);
        }
        /* Two guard posts and a last line of armour at the palace. */
        for(int i=0;i<3;i++){
            float y=32+56*i;
            lostPlace(m,LM_ARMOUR,theedCentre(y),y,i==2?3:2);
            for(int k=0;k<8;k++){
                float line=y-12+2.2f*(k/2);
                lostPlace(m,LM_RIFLE,theedCentre(line)+(k%2?1:-1)*(2+k/2),line,1);
            }
        }
    }
}

/* Boarding is an edge, including the original space-bar option on the
   STAP. A second press can only leave the craft on a clear, dry footing. */
static int lostBoard(LostMission *m){
    if(m->mode==LM_RIVER || m->p.z>0)return 0;
    if(!m->aboard){
        if(lostDistance(m->p,m->craft)>4.5f)return 0;
        SpaceVec a=lostAbove(m->p,1),d=spaceSub(m->craft,m->p);
        float len=spaceLength(d);
        if(lostCoverRay(m->mode,a,sfUnit(d),len)<=len)return 0;
        m->aboard=1;m->p=m->craft;
    }else{
        float r=lostRadius(m->mode)+.66f;
        int j;
        for(j=0;j<16;j++){
            float start=m->mode==LM_SWAMP && m->craft.y>169?1.17809725f:3.14159265f;
            float a=start+(j%2?-1:1)*((j+1)/2)*.39269908f;
            SpaceVec p=spaceAdd(m->craft,spaceScale(spaceForward(a,0),r));
            if(lostFits(m,p,0) &&
               lostCoverRay(m->mode,lostAbove(m->craft,1),spaceForward(a,0),r)>r){
                m->p=p;break;
            }
        }
        if(j==16)return 0;
        m->aboard=0;
    }
    m->shown=lostHP(m);
    m->swing=m->guard=m->boost=0;
    m->lean=0;
    m->velocity=scV(0,0,0);m->bearing=0;
    return 1;
}
static void lostMove(LostMission *m,LostInput key){
    SpaceVec *v=&m->velocity;
    int tank=m->aboard && m->mode==LM_TANK;
    m->boost=m->aboard && !tank && key.hold && key.dy>0;
    float speed=!m->aboard?.193f:tank?.245f:m->boost?.545f:.351f;
    float accel=!m->aboard?.08f:tank?.022f:.056f;
    float gain=key.dx && key.dy?.70710678f:1;
    v->x+=sfClamp(key.dx*gain*speed-v->x,accel);
    v->y+=sfClamp(key.dy*gain*speed-v->y,accel);
    if(!m->aboard){
        if(key.jump && m->p.z==0)v->z=.31f;
        v->z-=.023f;
        m->p.z+=v->z;
        if(m->p.z<=0)m->p.z=v->z=0;
        if(key.dx || key.dy)m->bearing=lostTurn(m->bearing,atan2f(key.dx,key.dy),.46f);
    }else{
        m->heading=lostTurn(m->heading,v->x*(tank?1.25f:.92f),tank?.036f:.085f);
        m->lean+=.22f*(v->x*.77f-m->lean);
    }
    /* Two short axis sweeps let the skirts slide along a corner. Neither
       the boost nor a diagonal step can tunnel through the thinnest cover. */
    for(int j=0;j<2;j++){
        SpaceVec p=m->p;p.x+=v->x*.5f;
        if(lostFits(m,p,m->aboard))m->p.x=p.x;
        else if(v->x){v->x=0;m->collisions++;}
        p=m->p;p.y+=v->y*.5f;
        if(lostFits(m,p,m->aboard))m->p.y=p.y;
        else if(v->y){v->y=0;m->collisions++;}
    }
    if(m->aboard)m->craft=m->p;
    m->walking=fabsf(v->x)+fabsf(v->y)>.01f;
    m->chase+=sfClamp(m->aboard-m->chase,.072f);
}
#endif
