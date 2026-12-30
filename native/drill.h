/* Opt-in combatants. Their spawn records stay at stable addresses outside
   the level tables, including while another batch is being placed. */
Actor *createActorWithKind(Spawn *,int,int,BodyKind *,Script *);
void despawnActor(Actor *,int);
int advanceActorScriptAnimation(Actor *,int);
int resolveActorTarget(Actor *,SVec *,int);
void aimAndFireActorWeapon(Actor *,int,int,int,int);

static const struct {
    int radius,hp,speed,walk,fire,rest,shot;
} drillTypes[DR_TYPES]={
    [DR_RIFLE]  ={55,20,470,1,4,0,1},
    [DR_ROLLER] ={105,55,905,2,1,1,SHOT_DEST},
    [DR_VULTURE]={168,60,439,3,2,8,8} // SHOOT 8 resolves spawn.shots[0].
};
typedef struct {
    Spawn post;
    int kind,first,leader,next;
    unsigned ready,blocked;
    int folded,transform,detour;
} DrillUnit;

// Reverse breadth-first search from the player. One shared route field per
// hull width; stagger expansion, and check actual geometry again on every
// step. A grid square on a different floor cannot attract a stranded unit.
enum { DR_STEP=128, DR_SIDE=57, DR_CELLS=DR_SIDE*DR_SIDE, DR_CENTRE=DR_CELLS/2 };
typedef struct {
    SVec pos[DR_CELLS];
    short queue[DR_CELLS],parent[DR_CELLS];
    unsigned built;
    int front,count;
} DrillRoute;
static struct {
    DrillUnit units[DR_LIMIT];
    int head[128][128],count;
    DrillRoute route[DR_TYPES];
    unsigned serial,frames,elapsed,updated,shots[DR_TYPES];
    float fps;
} *drill;

static int drillFooting(SVec *p){
    FaceHit hit={0};
    findGroundFaceAtPoint(p,&hit);
    if(!hit.face || abs(hit.distance)>44 ||
       (((Face*)hit.face)->flags&(FACE_NO_STAND|FACE_WATER|FACE_SLIDES|FACE_WATER_END)))return 0;
    int z=p->z+hit.distance;
    if(z<INT16_MIN || z>INT16_MAX-360)return 0;
    p->z=z;
    return !missionBelowFloor(*p);
}
static int drillPoint(SVec from,int dx,int dy,SVec *out){
    int x=from.x+dx,y=from.y+dy;
    if(x<INT16_MIN+180 || x>INT16_MAX-180 || y<INT16_MIN+180 || y>INT16_MAX-180)return 0;
    *out=(SVec){x,y,from.z};
    return 1;
}
static int drillPath(SVec from,SVec to,int radius){
    return abs(from.z-to.z)<=96 &&
        !findSphereSweepHitFace(&from,&to,max(104,radius+8),radius,3,2,1);
}
static void drillExpand(DrillRoute *r,SVec goal,int radius){
    if(!r->count || ticks-r->built>=120 ||
       !squadNeighbour(r->pos[DR_CENTRE],goal,288) || abs(goal.z-r->pos[DR_CENTRE].z)>96){
        r->front=r->count=0;
        if(!drillFooting(&goal))return;
        memset(r->parent,-1,sizeof r->parent);
        r->queue[r->count++]=DR_CENTRE;
        r->pos[DR_CENTRE]=goal;
        r->parent[DR_CENTRE]=DR_CENTRE;
        r->built=ticks;
    }
    for(int budget=48;budget && r->front<r->count;budget--){
        int i=r->queue[r->front++];
        SVec from=r->pos[i];
        for(int k=0;k<4;k++){
            int dx=(k==0)-(k==1),dy=(k==2)-(k==3);
            int j=i+dx+dy*DR_SIDE;
            if((unsigned)j>=DR_CELLS || (unsigned)(i%DR_SIDE+dx)>=DR_SIDE || r->parent[j]>=0)continue;
            SVec to,mid;
            if(!drillPoint(from,dx*DR_STEP,dy*DR_STEP,&to) || !drillFooting(&to) ||
               !drillPoint(from,dx*DR_STEP/2,dy*DR_STEP/2,&mid) || !drillFooting(&mid) ||
               !drillPath(to,from,radius))continue;
            r->parent[j]=i;
            r->pos[j]=to;
            r->queue[r->count++]=j;
        }
    }
}
static int drillWaypoint(int kind,SVec from,SVec *goal){
    DrillRoute *r=drill->route+kind;
    if(!r->count)return 0;
    SVec origin=r->pos[DR_CENTRE];
    int x=(from.x-origin.x+DR_SIDE*DR_STEP/2),y=(from.y-origin.y+DR_SIDE*DR_STEP/2);
    if((unsigned)x>=DR_SIDE*DR_STEP || (unsigned)y>=DR_SIDE*DR_STEP)return 0;
    int here=y/DR_STEP*DR_SIDE+x/DR_STEP;
    if(r->parent[here]<0 || abs(from.z-r->pos[here].z)>80)return 0;
    int next=r->parent[here],radius=drillTypes[kind].radius;
    // Cut short straight runs only where the actual hull clears the corner.
    if(!drillPath(from,r->pos[next],radius))next=here;
    else if(drillPath(from,r->pos[r->parent[next]],radius))next=r->parent[next];
    *goal=r->pos[next];
    return 1;
}
#include "drill_routes.h"

static int drillAlive(const DrillUnit *u){
    const Actor *a=u->post.actor;
    return a && a->health>0 && !a->stateBefore && a->body;
}
static int saberActorCount(void){
    return D_8009A9A0->spawnCount+(drill?drill->count:0);
}
static Actor *saberActor(int id){
    int base=D_8009A9A0->spawnCount;
    if(id<0)return NULL;
    if(id<base)return D_8009A9A0->spawns[id]->actor;
    if(!drill || id-base>=drill->count)return NULL;
    const DrillUnit *u=drill->units+(id-base);
    return drillAlive(u)?u->post.actor:NULL;
}
static void drillThink(Player *p){
    if(!drill->count)return;
    memset(drill->head,-1,sizeof drill->head);
    unsigned kinds=0;
    int leader=-1;
    for(int i=0;i<drill->count;i++){
        DrillUnit *u=drill->units+i;
        if(u->first==i)leader=-1;
        if(!drillAlive(u))continue;
        // Promote the first survivor without changing the remaining slots.
        if(leader<0)leader=i;
        u->leader=leader;
        Actor *a=u->post.actor;
        int *head=&drill->head[cell(a->at.y)][cell(a->at.x)];
        u->next=*head;*head=i;
        if(!battlefield && squadNeighbour(a->at,p->at,3800))kinds|=1u<<u->kind;
    }
    for(int k=0;k<DR_TYPES;k++)if(kinds&(1u<<k))
        drillExpand(drill->route+k,p->at,drillTypes[k].radius);
}

// The grid is built once before actors move. Include the largest hull and
// one tick of motion, but read each live position as its turn completes.
static int drillRoom(Actor *a,int dx,int dy){
    int span=a->body->radius+168+96;
    for(int y=cell(a->at.y-span);y<=cell(a->at.y+span);y++)
    for(int x=cell(a->at.x-span);x<=cell(a->at.x+span);x++)
    for(int i=drill->head[y][x];i>=0;i=drill->units[i].next){
        Actor *b=drill->units[i].post.actor;
        if(!b || b==a || abs(b->at.z-a->at.z)>256)continue;
        int rx=a->at.x-b->at.x,ry=a->at.y-b->at.y;
        if(abs(rx)>span || abs(ry)>span)continue;
        if(blocksStep(rx,ry,a->body->radius+b->body->radius+12,dx,dy))return 0;
    }
    return 1;
}
static int drillMove(Actor *a,DrillUnit *u,SVec goal){
    int x=goal.x-a->at.x,y=goal.y-a->at.y;
    float distance=hypotf(x,y);
    if(distance<24)return 0;
    int radius=a->body->radius;
    int speed=drillTypes[u->kind].speed;
    if(u->leader!=(int)(u-drill->units))speed+=speed/5;
    float scale=fminf(speed/distance,24);
    static const float turns[][2]={{1,0},{.866f,.5f},{.866f,-.5f},{.5f,.866f},{.5f,-.866f},{0,1},{0,-1}};
    for(int i=0;i<7;i++){
        // Commit to one passing side when queuing at a narrow opening.
        float c=turns[i][0],s=turns[i][1]*((u->first&1)?1:-1);
        int vx=lroundf((x*c-y*s)*scale),vy=lroundf((x*s+y*c)*scale);
        int dx=vx*D_800B7780>>12,dy=vy*D_800B7780>>12;
        SVec to;
        if(!drillRoom(a,dx,dy))continue;
        if(!drillPoint(a->at,dx,dy,&to) || !drillFooting(&to) || !drillPath(a->at,to,radius)){
            // A squad can slide along a wall for ever without actually
            // stopping. Start a search when its *forward* lane is cut off.
            if(!i)u->detour=1;
            continue;
        }
        a->angleTo=tankAngle(-vx,vy)&4095;
        a->v.x=vx;a->v.y=vy;a->walks=1;
        a->animNext=drillTypes[u->kind].walk;
        u->blocked=0;
        return 1;
    }
    u->blocked++;
    return 0;
}

// Preserve the original fold/unfold tracks. A rolling destroyer cannot
// fire or keep its shield. Never restart a transition partway through.
static int drillRoll(Actor *a,DrillUnit *u,int move){
    if(!u->transform && u->folded!=move && ticks>=u->ready){
        u->transform=move?5:3;
        removeBodyHalo(a->body->halo);
    }
    if(u->transform){
        a->animNext=u->transform;
        if(advanceActorScriptAnimation(a,0)){
            u->folded=u->transform==5;
            u->transform=0;u->ready=ticks+20;
            if(!u->folded)a->body->halo=createBodyHalo(a->body,a);
        }
        return 1;
    }
    a->animNext=u->folded?2:1;
    return u->folded!=move;
}
void drillAct(Actor *a){
    DrillUnit *u=(DrillUnit*)a->spawn;
    int kind=u->kind;
    if(a->flags&(ACTOR_FALLING|ACTOR_JUMPING|ACTOR_PUSHED|ACTOR_FLIES))return;
    Player *p=D_8007A7A8;
    if(p->dead || p->mode!=PLAYER_PLAYS || D_800B6AD8!=2 || D_800B84F4.on)return;
    // In a battle, target the nearest opposing soldier or the player. Keep
    // a companion in a story mission out of this targeting rule.
    int whom=battlefield?1<<16:0;
    SVec target;
    if(!resolveActorTarget(a,&target,whom))return;
    int near=squadNeighbour(a->at,target,2100);
    int clear=near && !findSphereSweepHitFace(&a->at,&target,128,0,3,2,1);
    int wantsShot=clear && squadNeighbour(a->at,target,1350+u->first%5*112);
    SVec goal=target;
    DrillUnit *lead=drill->units+u->leader;
    if(!wantsShot && lead!=u && drillAlive(lead)){
        Actor *b=lead->post.actor;
        // Preserve the actual formation that fitted this floor. File in
        // behind the leader when a wall interrupts an outside lane.
        if(!drillPoint(b->at,u->post.x-lead->post.x,u->post.y-lead->post.y,&goal) ||
           !drillFooting(&goal) || !drillPath(b->at,goal,a->body->radius) ||
           !drillPath(a->at,goal,a->body->radius) || u->blocked>=5){
            goal=b->at;
            if(!drillPath(a->at,goal,a->body->radius))drillWaypoint(kind,a->at,&goal);
        }
    }else if(!wantsShot){
        // Player-relative waypoints cannot guide a squad attacking a
        // different soldier. Share longer routes by destination instead.
        int local=!battlefield && squadNeighbour(a->at,target,3800);
        if(local && !clear && drillWaypoint(kind,a->at,&goal))u->detour=0;
        else{
            if(clear && drillPath(a->at,target,a->body->radius))u->detour=0;
            if(u->detour || u->blocked>=5 || (local && !clear))
                drillDetour(kind,u->first,a->at,&goal);
        }
    }
    int move=!wantsShot && !squadNeighbour(a->at,goal,32);
    if(kind==DR_ROLLER){
        if(drillRoll(a,u,move))return;
    }
    if(move && drillMove(a,u,goal))return;
    if(!clear || ticks<u->ready || u->folded){
        if(kind!=DR_ROLLER)a->animNext=drillTypes[kind].rest;
        return;
    }
    a->angleTo=tankAngle(a->at.x-target.x,target.y-a->at.y)&4095;
    // Stagger volleys. Retain the real bone aim, fire key, projectiles,
    // blocking, contact damage and death handling.
    if((ticks+a->number*13)%90<54){
        // Aiming starts the clip on the first tick. Leave it selected until
        // the firing mark passes. Count only newly linked bolts, not flares.
        Shot *before=D_800B6DDC;
        aimAndFireActorWeapon(a,drillTypes[kind].shot,0,whom,drillTypes[kind].fire);
        for(Shot *s=D_800B6DDC;s && s!=before;s=s->next)
            if(s->body->unk80==a->number && s->kind==(kind==DR_VULTURE?13:drillTypes[kind].shot))
                drill->shots[kind]++;
    }else a->animNext=drillTypes[kind].rest;
}

static int drillAdd(int kind,int want,int ahead){
    BodyKind *model=drillKind(kind);
    if(!model)return -1;
    if(!drill)drill=calloc(1,sizeof *drill);
    if(!drill)return -1;
    int count=drill->count,base=D_8009A9A0->spawnCount;
    want=min(want,DR_LIMIT-count);
    want=min(want,INT16_MAX-base-count+1);
    if(want<1)return 0;
    DrillSite *sites=malloc(want*sizeof *sites);
    if(!sites)return -1;
    unsigned seed=levelHash^(++drill->serial*2654435761u)^ticks;
    int n=drillSites(sites,want,kind,ahead,seed);
    int first=count;
    for(int i=0;i<n;i++){
        if(i && sites[i].group!=sites[i-1].group)first=count+i;
        SVec at=sites[i].at;
        DrillUnit *u=drill->units+count+i;
        *u=(DrillUnit){.kind=kind,.first=first,.leader=first,.ready=ticks+9+i%12};
        u->post=(Spawn){.x=at.x,.y=at.y,.z=at.z,.around=sites[i].angle,.what=2,
            .flags=ACTOR_KNOWS_DEATH|ACTOR_KNOWS_HIT|ACTOR_NOT_ROUND|(kind?ACTOR_FIRM:0),
            .unk6=drillTypes[kind].hp,.unkA=kind?2304:256,.unkC=kind==DR_VULTURE?16:55,
            .unkE=1536,.speed=drillTypes[kind].speed,.made=1};
        if(kind==DR_VULTURE)u->post.shots[0]=13;
        Actor *a=createActorWithKind(&u->post,base+count+i,255,model,&nativeDrillScript);
        if(!a)break;
        Body *b=a->body;
        b->radius=drillTypes[kind].radius;
        b->lastX=b->x=at.x;b->lastY=b->y=at.y;b->lastZ=b->z=at.z;
        b->lastAngles=b->angles=a->lean;
        a->animNext=a->anim=drillTypes[kind].rest;
        if(a->anim)playBodyAnimation(b,a->anim,2);
        if(kind==DR_ROLLER)b->halo=createBodyHalo(b,a);
        drill->count++;
    }
    free(sites);
    if(drill->count>count){
        drillStarted=1;recording=0;
        drill->fps=0;
    }
    return drill->count-count;
}
static void drillRemoveAll(void){
    if(!drill)return;
    drillForgetRoutes();
    // Clear live test bolts too, before another batch can reuse their IDs.
    for(Shot *s=D_800B6DDC,*next;s;s=next){
        next=s->next;
        int id=s->body->unk80-D_8009A9A0->spawnCount;
        if((unsigned)id<(unsigned)drill->count)destroyShot(s);
    }
    // A dead actor may no longer own its spawn but still own falling parts.
    // The native despawn path frees the skeleton, shocks, halos and sounds.
    for(ListNode *n=actors.first,*next;n;n=next){
        next=n->next;
        Actor *a=(Actor*)(n+1);
        if(a->script==&nativeDrillScript)despawnActor(a,1);
    }
    drill->count=0;
    memset(drill->shots,0,sizeof drill->shots);
    memset(drill->route,0,sizeof drill->route);
    drill->fps=0;
}
static void drillFrame(void){
    if(!drillStarted)return;
    DWORD now=GetTickCount();
    if(drill->updated){
        drill->elapsed+=now-drill->updated;
        drill->frames++;
        if(drill->elapsed>=1000){
            drill->fps=drill->frames*1000.f/drill->elapsed;
            drill->frames=drill->elapsed=0;
        }
    }
    drill->updated=now;
}
