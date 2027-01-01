#ifndef NATIVE_DEFENCE_SIM_H
#define NATIVE_DEFENCE_SIM_H

#include <math.h>
#include <stdint.h>
#include <string.h>
#include "../space/battle.h"
#include "../tick_delta.h"

/* The two doors and generator share a distance field. All positions are
   metres, in the same axes as the boarding deck. One step is 1/30 second. */
enum { TD_W=21, TD_H=15, TD_CELLS=TD_W*TD_H, TD_CAP=96 };
enum { TD_HANGAR,TD_GUNS,TD_SHAFT };
enum { TD_RIFLE,TD_RUNNER,TD_ROLLER,TD_HEAVY,TD_MAUL,TD_OBI,TD_QUI,
       TD_QUEEN,TD_PANAKA,TD_TRIPOD,TD_CAST };
enum { TD_EMPTY,TD_WALL,TD_GUN,TD_ION,TD_KNIGHT,TD_MASTER,TD_MARKSMAN,TD_CAPTAIN,TD_TYPES };
enum { TD_PLAN,TD_WAVE,TD_LOST };
enum { TD_OK,TD_RESERVED,TD_TAKEN,TD_RECRUITED,TD_BLOCKED,TD_FUNDS,TD_LOCKED,TD_MAX };
enum { TD_GUN_INTERVAL=12 };
static const struct {
    const char *name;
    int price,kind,cooldown,power;
    float range;
} tdKit[TD_TYPES]={
    {"",0,-1,0,0,0},{"Barricade",10,-1,0,0,0},
    {"Blaster",45,TD_TRIPOD,TD_GUN_INTERVAL,12,8.4f},{"Ion cannon",55,TD_TRIPOD,27,14,9},
    {"Obi-Wan",80,TD_OBI,11,37,4.1f},{"Qui-Gon",95,TD_QUI,26,42,4.6f},
    {"Amidala",85,TD_QUEEN,24,39,15},{"Panaka",90,TD_PANAKA,6,12,10.5f}
};
typedef struct {
    int type,rank,paid,wait,attack,jam;
    float yaw,tx,ty;
} TdPost;
typedef struct {
    int kind,hp,maxHp,shield,next,slow,stun,flash,attack,guard;
    float x,y,yaw,tx,ty;
    unsigned electricUntil;
    int heavyDeath;
} TdEnemy;
typedef struct {
    int life,parry;
    float x,y;
} TdSpark;
/* The loader caps shot life at 18 mounted pairs spaced four ticks apart.
   Flight runs before firing, so six slots per cell cover even the blaster. */
enum { TD_SHOT=22, TD_UNITS=100, TD_PAIRS=18,
       TD_PER_POST=(TD_PAIRS*4+TD_GUN_INTERVAL-1)/TD_GUN_INTERVAL,
       TD_AUTO_ROUNDS=TD_CELLS*TD_PER_POST, TD_ROUNDS=TD_AUTO_ROUNDS+2*TD_PAIRS };
typedef struct {
    SpaceVec at,dir;
    int age,power,type;
} TdRound;
/* Loaded from the campaign shot table and ASSAULT's two barrel bones. */
static struct {
    SpaceVec barrel[2];
    int speed,life,radius;
} tdTripod;
typedef struct {
    int mode,phase,core,credits,left,delay,spawned,alive,gun,wait,fire,breakTime;
    int bridge,travel;
    unsigned wave,kills,tick,volley;
    float yaw,pitch;
    int next[TD_CELLS],distance[TD_CELLS];
    TdPost post[TD_CELLS];
    TdEnemy enemy[TD_CAP];
    int destroyed[TD_CAP],destroyedCount;
    TdRound round[TD_ROUNDS];
    TdSpark spark[32];
    unsigned sparkIndex;
} TdMatch;
/* Both rooms use the same coordinates about the centre of the deck.
   Only the middle 13 by 9 squares have floor in the lower hangar. */
static int tdCell(int x,int y){return TD_CELLS/2+y*TD_W+x;}
static float tdX(int cell){return 3.f*(cell%TD_W-TD_W/2);}
static float tdY(int cell){return 3.f*(cell/TD_W-TD_H/2);}
static int tdCore(const TdMatch *m){return tdCell(0,m->mode==TD_SHAFT?-7:-4);}
static int tdDoor(const TdMatch *m,int d){
    int side=d?1:-1;
    return m->mode==TD_SHAFT?tdCell(7*side,7):tdCell(4*side,4);
}
static float tdGunX(const TdMatch *m,int gun){return (gun?1:-1)*(m->mode==TD_SHAFT?9:6);}
static float tdGunY(const TdMatch *m){return tdY(tdCore(m))-3;}
static float tdZ(const TdMatch *m,float y){
    if(m->mode!=TD_SHAFT)return 0;
    if(y>4.5f)return .5f*(fminf(13.5f,y)-4.5f);
    if(y< -7.5f)return (-7.5f-fmaxf(-16.5f,y))/3;
    return 0;
}
/* Plan from the generator (south) up to the two loading galleries. Each
   movable span fills all three ramp cells or none. Fixed outer walks let
   the player feed either column through a longer route. */
static const char tdDeck[TD_H][TD_W+1]={
    ".....###########.....",
    ".###################.",
    ".###################.",
    "..#...L.......R...#..",
    "..#...L.......R...#..",
    "..#...L.......R...#..",
    "###..###.###.###..###",
    "#####################",
    "###..###.###.###..###",
    ".#....#.......#....#.",
    ".#....#.......#....#.",
    ".##..###.....###..##.",
    "########.....########",
    "########.....########",
    ".#####.........#####."
};
static int tdBridge(int i){
    char a=tdDeck[i/TD_W][i%TD_W];
    return a=='L'?0:a=='R'?1:-1;
}
static int tdFloor(const TdMatch *m,int i){
    if((unsigned)i>=TD_CELLS)return 0;
    if(m->mode!=TD_SHAFT)return fabsf(tdX(i))<=18 && fabsf(tdY(i))<=12;
    return tdDeck[i/TD_W][i%TD_W]=='#' || tdBridge(i)==m->bridge;
}
static float tdSq(float x,float y){return x*x+y*y;}
static int tdReserved(const TdMatch *m,int i){
    return !tdFloor(m,i) || i==tdCore(m) || i==tdDoor(m,0) || i==tdDoor(m,1) ||
           (m->mode==TD_SHAFT && tdBridge(i)>=0);
}
static int tdJedi(int type){return type==TD_KNIGHT || type==TD_MASTER;}
static float tdRange(int type,int rank){return tdKit[type].range+(tdJedi(type)?.25f:.75f)*rank;}

/* Build into scratch for previews. A rejected click must leave routes,
   money and the available hero roster untouched. */
static int tdRoutes(const TdMatch *m,int extra,int *next,int *distance){
    int core=tdCore(m),queue[TD_CELLS]={core},tail=1;
    for(int i=0;i<TD_CELLS;i++){next[i]=-1;distance[i]=0;}
    next[core]=core;
    for(int head=0;head<tail;head++){
        int at=queue[head],x=at%TD_W;
        int adj[]={at+TD_W,x?at-1:-1,x+1<TD_W?at+1:-1,at-TD_W};
        for(int j=0;j<4;j++){
            int a=adj[j];
            if(!tdFloor(m,a) || next[a]>=0 || a==extra || m->post[a].type)continue;
            next[a]=at;distance[a]=distance[at]+1;
            queue[tail++]=a;
        }
    }
    /* On equal paths, leave the threshold and take the longer axis
       first. This keeps the two incoming columns apart until the bend. */
    for(int i=TD_W;i<TD_CELLS;i++){
        int dx=i%TD_W-TD_W/2,j=i-TD_W;
        if(next[i]>=0 && next[j]>=0 && distance[j]+1==distance[i] &&
           i/TD_W-core/TD_W>2+(dx<0?-dx:dx))next[i]=j;
    }
    return next[tdDoor(m,0)]>=0 && next[tdDoor(m,1)]>=0;
}
static int tdSwitchBridge(TdMatch *m){
    if(m->mode!=TD_SHAFT || m->phase!=TD_PLAN || m->travel)return TD_LOCKED;
    int next[TD_CELLS],distance[TD_CELLS];
    m->bridge^=1;
    if(!tdRoutes(m,-1,next,distance)){
        m->bridge^=1;
        return TD_BLOCKED;
    }
    memcpy(m->next,next,sizeof next);
    memcpy(m->distance,distance,sizeof distance);
    m->travel=18;
    return TD_OK;
}
static void tdAim(TdMatch *m,int gun){
    m->gun=gun;m->yaw=gun?-.18f:.18f;m->pitch=-.17f;m->fire=0;
}
static void tdReset(TdMatch *m,int mode){
    *m=(TdMatch){.mode=mode,.core=100,.credits=180};
    tdAim(m,0);
    tdRoutes(m,-1,m->next,m->distance);
}
static int tdCost(const TdPost *p){
    return p->rank==2 || p->type<=TD_WALL?0:tdKit[p->type].price*(p->rank+2)/3;
}
static int tdHeroAt(const TdMatch *m,int type){
    for(int i=0;i<TD_CELLS;i++)if(m->post[i].type==type)return i;
    return -1;
}
static int tdPlace(TdMatch *m,int cell,int type,int commit){
    if(m->phase!=TD_PLAN || m->mode==TD_GUNS)return TD_LOCKED;
    if((unsigned)type>=TD_TYPES || tdReserved(m,cell))return TD_RESERVED;
    TdPost *p=m->post+cell;
    if(!type){
        if(!p->type)return TD_TAKEN;
        if(commit){
            m->credits+=p->paid;*p=(TdPost){0};
            tdRoutes(m,-1,m->next,m->distance);
        }
        return TD_OK;
    }
    if(p->type){
        if(p->type!=type)return TD_TAKEN;
        int price=tdCost(p);
        if(!price)return TD_MAX;
        if(m->credits<price)return TD_FUNDS;
        if(commit){p->rank++;p->paid+=price;m->credits-=price;}
        return TD_OK;
    }
    if(type>=TD_KNIGHT && tdHeroAt(m,type)>=0)return TD_RECRUITED;
    int price=tdKit[type].price;
    if(m->credits<price)return TD_FUNDS;
    int next[TD_CELLS],distance[TD_CELLS]={0};
    if(!tdRoutes(m,cell,next,distance))return TD_BLOCKED;
    if(commit){
        *p=(TdPost){.type=type,.paid=price};
        m->credits-=price;
        memcpy(m->next,next,sizeof next);
        memcpy(m->distance,distance,sizeof distance);
    }
    return TD_OK;
}
static int tdBoss(unsigned wave){return wave && wave%5==0;}
static int tdClass(unsigned wave,int n){
    if(tdBoss(wave) && n==3)return TD_MAUL;
    if(wave>=4 && n%6==4)return TD_HEAVY;
    if(wave>=3 && n%5==2)return TD_ROLLER;
    return wave>=2 && n%3==1?TD_RUNNER:TD_RIFLE;
}
static int tdStart(TdMatch *m){
    if(m->phase!=TD_PLAN || !m->core)return 0;
    m->phase=TD_WAVE;
    if(m->wave<UINT32_MAX)m->wave++;
    m->left=5+2*(int)(m->wave>60?60:m->wave);
    m->delay=12;m->spawned=m->breakTime=0;
    return 1;
}
static int tdTier(const TdMatch *m){return (int)(m->wave>10000?10000:m->wave)-1;}
static void tdSpawn(TdMatch *m){
    if(!m->left || m->alive==TD_CAP)return;
    if(m->delay){m->delay--;return;}
    int n=m->spawned++,door=tdDoor(m,(m->wave+n)&1),kind=tdClass(m->wave,n);
    int tier=tdTier(m);
    static const int health[]={29,20,41,82,185};
    int hp=health[kind]+(m->mode==TD_GUNS?2:4)*tier;
    if(kind==TD_MAUL)hp+=15*tier;
    for(int i=0;i<TD_CAP;i++)if(!m->enemy[i].hp){
        m->enemy[i]=(TdEnemy){.kind=kind,.hp=hp,.maxHp=hp,.shield=kind==TD_ROLLER?22+tier:0,
            .x=tdX(door),.y=tdY(door),.yaw=3.14159265f,.next=m->next[door]};
        m->alive++;m->left--;
        m->delay=7+(m->mode==TD_GUNS?40:30)*10/(10+tier);
        break;
    }
}
static void tdImpact(TdMatch *m,TdEnemy *e,int kill,int parry){
    /* No slot is reused until next tick's tdSpawn. Keep deaths separate
       from the short, overwritable ring of shield and other hit flashes. */
    if(kill){
        m->destroyed[m->destroyedCount++]=(int)(e-m->enemy);
        return;
    }
    m->spark[m->sparkIndex++%32]=(TdSpark){6,parry,e->x,e->y};
}
static void tdReward(TdMatch *m,int amount){
    if(m->mode!=TD_GUNS && m->credits<1000000)m->credits+=amount;
}
static void tdDamage(TdMatch *m,TdEnemy *e,int power,int type){
    if(!e->hp)return;
    if(e->kind==TD_MAUL && !tdJedi(type) && m->tick%54<30){
        e->guard=6;
        tdImpact(m,e,0,1);
        return;
    }
    if(type==TD_ION)e->slow=54;
    if(type==TD_MARKSMAN)e->electricUntil=m->tick+15;
    if(e->shield && !tdJedi(type)){
        if(type==TD_ION || type==TD_MARKSMAN)e->shield=0;
        else{
            int spent=e->shield<power?e->shield:power;
            e->shield-=spent;power-=spent;
        }
    }
    e->hp-=power;
    e->flash=4;
    if(e->hp<=0){
        e->heavyDeath=tdJedi(type);
        e->hp=0;m->alive--;m->kills++;
        tdReward(m,e->kind==TD_MAUL?45:3);
    }else if(type==TD_MASTER)e->stun=9;
    tdImpact(m,e,!e->hp,0);
}
static float tdPace(const TdMatch *m,const TdEnemy *e){
    static const float pace[]={.103f,.173f,.139f,.084f,.133f};
    int tier=tdTier(m);
    return pace[e->kind]*(1.f+.025f*(tier>28?28:tier))*(e->slow?.46f:1);
}
/* For the automatic guns and the offline gunner: estimate where the
   column will be when a shot arrives, including turns on the stairs. */
static SpaceVec tdLead(const TdMatch *m,const TdEnemy *e,SpaceVec from){
    SpaceVec at={e->x,e->y,tdZ(m,e->y)+1.1f};
    for(int pass=0;pass<2;pass++){
        float time=spaceLength(spaceSub(at,from))*30*TD_UNITS/tdTripod.speed;
        float left=tdPace(m,e)*fmaxf(0,time-e->stun-fmaxf(0,e->attack-54));
        float x=e->x,y=e->y;
        for(int i=e->next;;i=m->next[i]){
            float dx=tdX(i)-x,dy=tdY(i)-y,d=hypotf(dx,dy);
            if(left<d){x+=dx*left/d;y+=dy*left/d;break;}
            x=tdX(i);y=tdY(i);left-=d;
            if(i==tdCore(m) || m->next[i]<0)break;
        }
        at=(SpaceVec){x,y,tdZ(m,y)+1.1f};
    }
    return at;
}
static SpaceVec tdEye(const TdMatch *m){
    return (SpaceVec){tdGunX(m,m->gun),tdGunY(m)-1.5f,tdZ(m,tdGunY(m))+3.5f};
}
/* Intersect this tick's segment with an upright body, nearest first.
   A round keeps its original course even if a slot is reused or the
   player changes gun, turns away or goes back to the deck. */
static void tdFly(TdMatch *m,TdRound *r,int dt){
    r->age+=dt;
    if(r->age>=tdTripod.life){r->power=0;return;}
    SpaceVec d=r->dir;
    float step=tdTripod.speed*dt/(4096.f*TD_UNITS),best=step;
    float horizontal=fmaxf(1.e-8f,d.x*d.x+d.y*d.y);
    int id=-1;
    for(int i=0;i<TD_CAP;i++){
        TdEnemy *e=m->enemy+i;
        if(!e->hp)continue;
        float x=e->x-r->at.x,y=e->y-r->at.y;
        float radius=(e->kind==TD_ROLLER?.51f:.35f)+tdTripod.radius/(float)TD_UNITS;
        if(fabsf(x)>best+radius || fabsf(y)>best+radius)continue;
        float along=x*d.x+y*d.y,cross=x*d.y-y*d.x;
        float disc=horizontal*radius*radius-cross*cross;
        if(disc<0)continue;
        float root=sqrtf(disc);
        float start=fmaxf(0,(along-root)/horizontal),end=fminf(best,(along+root)/horizontal);
        if(start>end)continue;
        float z=tdZ(m,e->y)-r->at.z;
        if(fabsf(d.z)>.00001f){
            float lo=z/d.z,hi=(z+2.25f)/d.z;
            start=fmaxf(start,fminf(lo,hi));
            end=fminf(end,fmaxf(lo,hi));
        }else if(z>0 || z< -2.25f)continue;
        if(start<=end){best=start;id=i;}
    }
    r->at=spaceAdd(r->at,spaceScale(d,best));
    if(id>=0){
        TdEnemy *hit=m->enemy+id;
        tdDamage(m,hit,r->power,r->type);
        if(r->type==TD_ION)for(int j=0;j<TD_CAP;j++){
            TdEnemy *e=m->enemy+j;
            if(j!=id && e->hp && tdSq(hit->x-e->x,hit->y-e->y)<=10)
                tdDamage(m,e,r->power/2,TD_ION);
        }
        r->power=0;
    }else if(r->at.z<tdZ(m,r->at.y) ||
             (m->mode!=TD_SHAFT && (fabsf(r->at.x)>20 || r->at.y>13.5f || r->at.z>6)))
        r->power=0;
}
static void tdFlight(TdMatch *m){
    int dt=tickDelta(m->tick);
    for(int i=0;i<TD_ROUNDS;i++)if(m->round[i].power)tdFly(m,m->round+i,dt);
}
/* Prefer the enemy that has the shortest remaining path, even along a
   switchback. The two Jedi give Maul priority once he reaches their post. */
static int tdTarget(const TdMatch *m,int cell){
    const TdPost *p=m->post+cell;
    float radius=tdRange(p->type,p->rank),best=10000;
    int target=-1;
    for(int i=0;i<TD_CAP;i++){
        const TdEnemy *e=m->enemy+i;
        if(!e->hp || tdSq(e->x-tdX(cell),e->y-tdY(cell))>radius*radius)continue;
        if(tdJedi(p->type) && e->kind==TD_MAUL)return i;
        float dist=3*m->distance[e->next]+hypotf(tdX(e->next)-e->x,tdY(e->next)-e->y);
        if(dist<best){best=dist;target=i;}
    }
    return target;
}
static void tdDefend(TdMatch *m,int cell){
    TdPost *p=m->post+cell;
    if(p->type<=TD_WALL)return;
    if(p->attack)p->attack--;
    if(p->jam){p->jam--;return;}
    if(p->wait){p->wait--;return;}
    int id=tdTarget(m,cell);
    if(id<0)return;
    TdEnemy *e=m->enemy+id;
    p->tx=e->x;p->ty=e->y;
    p->yaw=atan2f(e->x-tdX(cell),e->y-tdY(cell));
    p->attack=12;
    int type=p->type,damage=tdKit[type].power*(2+p->rank)/2;
    p->wait=tdKit[type].cooldown-1;
    if(type==TD_GUN || type==TD_ION){
        SpaceVec from={tdX(cell),tdY(cell),tdZ(m,tdY(cell))+1.37f};
        SpaceVec dir=spaceSub(tdLead(m,e,from),from);
        p->yaw=atan2f(dir.x,dir.y);
        for(int i=cell;i<TD_AUTO_ROUNDS;i+=TD_CELLS)if(!m->round[i].power){
            m->round[i]=(TdRound){from,spaceScale(dir,1/spaceLength(dir)),0,damage,type};
            break;
        }
        return;
    }
    tdDamage(m,e,damage,type);
    if(type==TD_MASTER){
        float range=tdRange(type,p->rank);
        for(int j=0;j<TD_CAP;j++){
            TdEnemy *other=m->enemy+j;
            if(!other->hp || j==id)continue;
            if(tdSq(tdX(cell)-other->x,tdY(cell)-other->y)<=range*range)
                tdDamage(m,other,damage/2,type);
        }
    }
}
/* Perspective gun sight. Use the same optical centre as the view matrix.
   The small angular allowance keeps the distant doorways playable. */
static int tdSight(const TdMatch *m){
    float c=cosf(m->yaw),s=sinf(m->yaw),v=cosf(m->pitch),u=sinf(m->pitch);
    float best=100;
    int id=-1;
    for(int i=0;i<TD_CAP;i++){
        const TdEnemy *e=m->enemy+i;
        if(!e->hp)continue;
        float x=e->x-tdGunX(m,m->gun),y=e->y-tdGunY(m)+1.5f,d=s*x+c*y;
        float z=tdZ(m,e->y)-tdZ(m,tdGunY(m))-2.4f,depth=v*d+z*u;
        if(depth<0 || depth>=best)continue;
        if(fabsf(c*x-s*y)>.58f+depth*.018f || fabsf(u*d-z*v)>1.f+depth*.012f)continue;
        best=depth;id=i;
    }
    return id;
}
static void tdShoot(TdMatch *m){
    SpaceVec eye=tdEye(m);
    SpaceVec dir=spaceForward(m->yaw,m->pitch),right=spaceRight(m->yaw),up=spaceUp(m->yaw,m->pitch);
    /* actor6.c: two parallel shots and a 409..1022 wait in 1/4096 s.
       Keep the bonus game's 27 damage per pair, independent of campaign RNG. */
    unsigned roll=((m->volley+1)*2654435761u)>>20;
    int wait=409+((roll*614)>>12);
    m->wait=1+(wait*30+4095)/4096;m->fire=4;
    TdRound *pair=m->round+TD_AUTO_ROUNDS+2*(m->volley++%TD_PAIRS);
    for(int i=0;i<2;i++){
        SpaceVec b=tdTripod.barrel[i];
        SpaceVec at=spaceAdd(eye,spaceAdd(spaceScale(dir,b.y),
                             spaceAdd(spaceScale(right,b.x),spaceScale(up,b.z))));
        pair[i]=(TdRound){at,dir,0,14-i,TD_GUN};
    }
}
/* Offline controls only. Lead the most urgent target, turning at the
   normal stick rate. The player's fire path never calls this. */
static int tdTrack(TdMatch *m){
    float nearest=INFINITY;
    const TdEnemy *target=NULL;
    for(int i=0;i<TD_CAP;i++){
        const TdEnemy *e=m->enemy+i;
        if(!e->hp)continue;
        float dist=3*m->distance[e->next]+hypotf(tdX(e->next)-e->x,tdY(e->next)-e->y);
        float time=dist/tdPace(m,e);
        if(time<nearest){nearest=time;target=e;}
    }
    if(!target)return 0;
    SpaceVec eye=tdEye(m),d=spaceSub(tdLead(m,target,eye),eye);
    float yaw=atan2f(d.x,d.y),pitch=atan2f(d.z+.5f,hypotf(d.x,d.y));
    m->yaw+=fminf(.045f,fmaxf(-.045f,yaw-m->yaw));
    m->pitch+=fminf(.034f,fmaxf(-.034f,pitch-m->pitch));
    return fabsf(m->yaw-yaw)<.01f && fabsf(m->pitch-pitch)<.02f;
}
static void tdAdvance(TdMatch *m,TdEnemy *e){
    if(e->flash)e->flash--;
    if(e->guard)e->guard--;
    if(e->stun){e->stun--;return;}
    if(e->attack)e->attack--;
    /* Heavy infantry suppress a post as they pass. Maul can duel a Jedi
       too, but a Jedi recovers faster than a disabled emplacement. */
    if(!e->attack && (e->kind==TD_HEAVY || e->kind==TD_MAUL)){
        float best=e->kind==TD_MAUL?12:60;
        int hit=-1;
        for(int j=0;j<TD_CELLS;j++){
            TdPost *p=m->post+j;
            if(p->type<=TD_WALL || p->jam)continue;
            float d=tdSq(e->x-tdX(j),e->y-tdY(j));
            if(d<best){hit=j;best=d;}
        }
        if(hit>=0){
            TdPost *p=m->post+hit;
            p->jam=tdJedi(p->type)?12:44;
            e->attack=66;e->tx=tdX(hit);e->ty=tdY(hit);
        }
    }
    if(e->attack>54){
        e->yaw=atan2f(e->tx-e->x,e->ty-e->y);
        return;
    }
    float step=tdPace(m,e);
    if(e->slow)e->slow--;
    float x=tdX(e->next)-e->x,y=tdY(e->next)-e->y,d=hypotf(x,y);
    e->yaw=atan2f(x,y);
    if(d>step){e->x+=step*x/d;e->y+=step*y/d;return;}
    e->x=tdX(e->next);e->y=tdY(e->next);
    if(e->next!=tdCore(m)){e->next=m->next[e->next];return;}
    static const int loss[]={12,9,17,22,40};
    m->core-=loss[e->kind];
    e->hp=0;m->alive--;
    e->heavyDeath=1;
    tdImpact(m,e,1,0);
    if(m->core<=0){m->core=0;m->phase=TD_LOST;}
}
static void tdStep(TdMatch *m,int trigger){
    if(m->phase==TD_LOST)return;
    m->destroyedCount=0;
    m->tick++;
    if(m->travel)m->travel--;
    for(unsigned i=0;i<32;i++)if(m->spark[i].life)m->spark[i].life--;
    if(m->fire)m->fire--;
    if(m->wait)m->wait--;
    if(m->phase==TD_PLAN){
        if(m->breakTime && !--m->breakTime)tdStart(m);
        return;
    }
    tdSpawn(m);
    tdFlight(m);
    if(trigger && !m->wait)tdShoot(m);
    for(int i=0;i<TD_CELLS;i++)tdDefend(m,i);
    for(int i=0;i<TD_CAP && m->core;i++)if(m->enemy[i].hp)tdAdvance(m,m->enemy+i);
    if(!m->core || m->left || m->alive)return;
    m->phase=TD_PLAN;
    memset(m->round,0,sizeof m->round);
    if(m->mode==TD_GUNS)m->breakTime=75;
    else{
        tdReward(m,35);
        for(int i=0;i<TD_CELLS;i++){
            TdPost *p=m->post+i;
            p->wait=p->jam=p->attack=0;
        }
    }
}
#endif
