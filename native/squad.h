// Orders are snapshots. Only an eyewitness can refresh a contact; hearing
// the same report from a neighbour cannot keep it alive indefinitely.
typedef struct {
    SVec start,probe;
    unsigned deployed,rolling,lost,stuck;
    int flank,folds,raises,returns,lastHalo,oldHalo,newHalo,travel,folding,unfolding,obstructed;
} Wheel;
typedef struct {
    Actor *actor;
    SVec contact;
    unsigned seen,hurt,updated,aimed;
    int hp,officer,wheel,visible,leader,wing,help;
    const char *order;
    Wheel roll;
} SquadMember;
static SquadMember *squad;
static int squadCount;
// An actor can leave and return between orders, even at the same heap
// address. Drop its identity on removal; keep the roll counters for reports.
static void detachSquadActor(Actor *a){
    unsigned i=a->number;
    if(i<(unsigned)squadCount && squad[i].actor==a)squad[i].actor=NULL;
}
// One bit per spawn in ascending groups of 32. Each axis covers the full
// signed-short map in 2048-unit cells, plus two guard cells at either end.
typedef struct { unsigned x[36],y[36],officers,visible; } SquadBlock;
enum { SQUAD_COMMAND=2200 };
static int squadCell(int v){return (v+32768+2*2048)/2048;}

static int squadLabel(Script *s,int i,const char *name){
    if(!s || !s->labels || i<0 || i>=s->unk2)return 0;
    int k=s->labels[i];
    return k>0 && k<s->stepCount && !memcmp(&s->steps[k].data,name,2);
}
static float squadDistance(SVec a,SVec b){
    return hypotf(a.x-b.x,a.y-b.y);
}
// Search in live list order, player first. Squared XY is exact in double
// even across the full signed-short map. Leave a whole map unit of slack
// (float spacing here is at most 1/128) and let hypotf decide close calls.
static SVec squadGoal(SVec from,SVec goal,const SVec *targets,int count){
    float best=squadDistance(from,goal);
    double limit=(best+1.0)*(best+1.0);
    for(int j=0;j<count;j++){
        SVec at=targets[j];
        int x=from.x-at.x,y=from.y-at.y;
        if(abs(x)>=best || abs(y)>=best)continue;
        if((double)x*x+(double)y*y>limit)continue;
        float d=squadDistance(from,at);
        if(d<best){
            best=d;
            goal=at;
            limit=(best+1.0)*(best+1.0);
        }
    }
    return goal;
}
static int squadNear(SVec a,SVec b,int reach){
    return abs(a.z-b.z)<448 && squadDistance(a,b)<reach;
}
// Only an uninterrupted sequence of clear SHOOTs at the player counts.
// A report from a neighbour or a shot at an ally cannot start one.
void squadAimed(Actor *a){
    unsigned i=a->number;
    if(battlefield || i>=(unsigned)squadCount || squad[i].actor!=a ||
       !a->target || a->target!=D_8007A7A8->body)return;
    SquadMember *m=squad+i;
    if(m->visible || (ticks && m->aimed==ticks && abs(a->at.z-a->target->z)<448 &&
                      hypotf(a->at.x-a->target->x,a->at.y-a->target->y)>=1792))
        m->aimed=ticks+1;
}
// Neighbour radii are at most 2400. Bound the deltas before squaring,
// and keep hypotf at the cutoff (including float rounding either way).
static int squadNeighbour(SVec a,SVec b,int reach){
    int x=a.x-b.x,y=a.y-b.y;
    if(abs(a.z-b.z)>=448 || abs(x)>reach || abs(y)>reach)return 0;
    int gap=x*x+y*y-reach*reach;
    return abs(gap)<=4?squadDistance(a,b)<reach:gap<0;
}
static int squadPacked;
static unsigned rollFrames,shieldedRolls;
static void verifyRolls(void){
    int count=0,folds=0,returns=0,repeat=0;
    for(int i=0;i<squadCount;i++){
        SquadMember *m=squad+i;
        if(!m->wheel)continue;
        Wheel *w=&m->roll;
        count++;folds+=w->folds;returns+=w->returns;
        if(w->returns>=2)repeat++;
        printf("Destroyer %d folds=%d shields=%d moved/rearmed=%d previousHalo=%d reraisedHalo=%d\n",
               i,w->folds,w->raises,w->returns,w->oldHalo,w->newHalo);
    }
    printf("Destroyers=%d folds=%d moved/rearmed=%d repeated=%d rollingFrames=%u shieldedRolls=%u\n",
           count,folds,returns,repeat,rollFrames,shieldedRolls);
    CHECK(count==8 && repeat && rollFrames && !shieldedRolls);
}
static void squadThink(Player *p){
    if(ticks%5)return;
    if(!squad){
        if(!battlefield && getenv("TPM_CLASSIC_SQUADS"))return;
        squadCount=D_8009A9A0->spawnCount;
        // Round up to blocks so calloc checks the entire scratch allocation.
        squad=calloc(((unsigned)squadCount+31)/32,
                     32*(sizeof *squad+sizeof(int))+sizeof(SquadBlock));
        CHECK(squad);
    }
    unsigned now=ticks+1;
    // No actors move during this pass. Rebuild in list order each time;
    // opponents need not have a squad slot or even a valid spawn number.
    SVec *targets=NULL;
    int targetCount=0;
    if(battlefield && actors.count){
        targets=malloc(actors.count*sizeof *targets);
        CHECK(targets);
        for(ListNode *n=actors.first;n;n=n->next){
            Actor *b=(Actor*)(n+1);
            if(b->body && b->body->side==1 && b->health>0)targets[targetCount++]=b->at;
        }
    }
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        if((unsigned)a->number>=squadCount || !a->body || !a->body->kind || a->health<=0)continue;
        Script *s=a->script;
        const char *name=a->body->kind->name;
        int wheel=!_strnicmp(name,"destroyr",8);
        // Only the mod's seven-state rifle script. Never commandeer a
        // mission actor, including the gas-room commander and MTT riders.
        if(!wheel){
            if(_strnicmp(name,"baron",5) || !squadLabel(s,1,"hu") ||
               !squadLabel(s,3,"sl") || !squadLabel(s,6,"di"))continue;
            squadPacked=1;
        }else if(!squadLabel(s,0,"wa") || !squadLabel(s,1,"mo") || !squadLabel(s,2,"un") ||
                 !squadLabel(s,3,"fi") || !squadLabel(s,4,battlefield?"co":"fi") ||
                 !squadLabel(s,5,"di") || !squadLabel(s,6,"fo") ||
                 (!battlefield && !squadLabel(s,7,"st")))continue;
        SquadMember *m=squad+a->number;
        if(m->actor!=a || m->updated+5!=now)
            *m=(SquadMember){.actor=a,.hp=a->health,.wheel=wheel,.officer=!_strnicmp(name,"baroncom",8),
                .roll={.lastHalo=-1,.oldHalo=-1,.newHalo=-1}};
        m->updated=now;
        if(a->health<m->hp)m->hurt=now;
        m->hp=a->health;
        m->visible=0;
        int reach=battlefield?3200:1792;
        SVec goal=p->at;
        if(battlefield){
            // The spearmen are also valid opponents in the open battle.
            goal=squadGoal(a->at,goal,targets,targetCount);
        }
        if(!p->dead && squadNear(a->at,goal,reach) && !findSphereSweepHitFace(&a->at,&goal,128,0,3,2,1)){
            m->visible=1;m->seen=now;m->contact=goal;
        }
        if(wheel){
            m->roll.obstructed=battlefield==2 && !m->visible && !p->dead &&
                               squadNear(a->at,goal,1600);
            if(m->visible)m->roll.lost=0;
            else if(!m->roll.lost)m->roll.lost=now;
        }
    }
    free(targets);
    int blocks=(squadCount+31)/32,hurtCount=0;
    SquadBlock *nearby=(SquadBlock*)(squad+squadCount);
    int *hurt=(int*)(nearby+blocks);
    memset(nearby,0,blocks*sizeof *nearby);
    for(int i=0;i<squadCount;i++){
        if(squad[i].updated!=now)continue;
        // Mark cells within the largest command radius. Exact tests follow.
        SVec at=squad[i].actor->at;
        unsigned bit=1u<<(i%32);
        if(squad[i].officer)nearby[i/32].officers|=bit;
        if(squad[i].visible)nearby[i/32].visible|=bit;
        for(int c=squadCell(at.x-SQUAD_COMMAND);c<=squadCell(at.x+SQUAD_COMMAND);c++)nearby[i/32].x[c]|=bit;
        for(int c=squadCell(at.y-SQUAD_COMMAND);c<=squadCell(at.y+SQUAD_COMMAND);c++)nearby[i/32].y[c]|=bit;
        if(squad[i].hurt && now-squad[i].hurt<=45)hurt[hurtCount++]=i;
    }
    for(int i=0;i<squadCount;i++){
        SquadMember *m=squad+i;
        if(m->updated!=now)continue;
        SVec at=m->actor->at;
        int leader=-1,witness=-1;
        float closest=0;
        int x=squadCell(at.x),y=squadCell(at.y);
        // Eyewitnesses never use another report. Keep both searches in spawn order.
        for(int k=0;k<blocks;k++){
            unsigned want=nearby[k].officers | (m->visible?0:nearby[k].visible);
            for(unsigned bits=nearby[k].x[x]&nearby[k].y[y]&want;bits;bits&=bits-1){
                int j=32*k+__builtin_ctz(bits);
                SquadMember *b=squad+j;
                if(!squadNeighbour(at,b->actor->at,b->officer?SQUAD_COMMAND:1400))continue;
                if(b->officer){
                    float d=squadDistance(at,b->actor->at);
                    if(leader<0 || d<closest){leader=j;closest=d;}
                }
                if(b->visible && (witness<0 || b->officer || b->hurt==now))witness=j;
            }
        }
        if(!m->order || m->leader!=leader || !m->seen){
            if(m->officer)m->wing=0;
            else if(leader>=0){
                // Mirror assignments between command groups.
                m->wing=(i-leader)%2?1:-1;
                if(leader&4)m->wing=-m->wing;
            }else{
                // Only a fresh uncommanded assignment depends on earlier riflemen.
                int rank=0;
                for(int k=0;k<=i/32;k++){
                    unsigned bits=nearby[k].x[x]&nearby[k].y[y]&~nearby[k].officers;
                    if(k==i/32)bits&=(1u<<(i%32))-1;
                    for(;bits;bits&=bits-1){
                        SquadMember *b=squad+32*k+__builtin_ctz(bits);
                        if(!b->wheel && squadNeighbour(at,b->actor->at,1400))rank++;
                    }
                }
                m->wing=rank%3==0?-1:rank%3==1?1:0;
            }
        }
        m->leader=leader;
        m->help=0;
        if(!m->visible && witness>=0){
            m->seen=now;m->contact=squad[witness].contact;m->help=1;
        }
        for(int n=0;n<hurtCount;n++){
            int j=hurt[n];
            SquadMember *b=squad+j;
            if(j==i || !squadNeighbour(at,b->actor->at,leader>=0?2400:1600))continue;
            if(!m->visible && !m->help){
                m->contact=b->actor->at;m->seen=b->hurt;
            }
            if(squadDistance(at,b->actor->at)>640)m->help=1;
            break;
        }
        if(ticks%30==0 && getenv("TPM_SQUAD_TRACE"))
            printf("squad %u id=%d xy=%d,%d hp=%d leader=%d order=%s contact=%d,%d label=%d anim=%d halo=%d\n",
                ticks,i,at.x,at.y,m->hp,leader,m->order?m->order:"start",m->contact.x,m->contact.y,
                m->actor->label,m->actor->anim,m->actor->body->halo);
    }
}
// Called after the disc interpreter and before normal movement/collision.
// The script owns both transformations. Only steer while the wheels turn.
static void moveWheel(SquadMember *m,unsigned now){
    Actor *a=m->actor;
    Wheel *w=&m->roll;
    int halo=a->body->halo;
    float d=squadDistance(a->at,m->contact);
    int recent=m->seen && now-m->seen<150;
    if(a->label==6){
        m->order="fold";
        if(a->anim==5 && halo<0)w->folding=1;
        return;
    }
    if(a->label==2){
        m->order="deploy";
        if(a->anim==3)w->unfolding=1;
        return;
    }
    if(a->label!=1){
        // Preserve the campaign's scripted wait, stun, death and recovery.
        if(halo<0 || (!battlefield && a->label!=3 && a->label!=4))return;
        m->order="shield";
        if(!w->deployed){
            NativeHalo *h=haloAt(halo);
            if(!h || h->owner!=a || h->body!=a->body)return;
            w->deployed=now;
            if(w->lastHalo>=0 && w->folding && w->unfolding && w->travel>=240){
                w->returns++;
                w->oldHalo=w->lastHalo;
                w->newHalo=halo;
            }
            w->lastHalo=halo;
            w->folding=0;
            w->raises++;
            w->rolling=0;
        }
        unsigned age=now-w->deployed;
        int danger=(m->hurt && now-m->hurt<60) || (m->visible && d<440);
        int lost=w->lost && now-w->lost>=35;
        int blocked=battlefield && a->vars[3]>=30;
        int far=m->visible && d>(battlefield?1800:1450);
        // Don't wake a distant canyon sentry, or divert a patrol with no contact.
        if(age<65 || (!battlefield && !recent) ||
           (battlefield==2 && !recent && !danger && !w->obstructed))return;
        if(!danger && !lost && !blocked && !far &&
           age<135+(a->number*17+w->folds*11)%46)return;
        if(!battlefield){
            // As in the patrol's own fi -> fo branch, reset pursuit and burst counts.
            if(d<360 || a->vars[4])return;
            a->vars[0]=a->vars[2]=0;
        }
        a->label=6;a->frames=0;
        m->order="fold";
        return;
    }
    if(!w->rolling){
        if(w->deployed && w->folding)w->folds++;
        w->deployed=w->stuck=w->travel=w->unfolding=0;
        w->rolling=now;
        w->probe=w->start=a->at;
        w->flank=(a->number+w->folds)&1?1:-1;
    }
    m->order="roll";
    unsigned age=now-w->rolling;
    if(a->anim!=2 || halo>=0)return;
    w->travel=(int)squadDistance(a->at,w->start);
    if(age && age%10==0){
        if(squadDistance(a->at,w->probe)<80){
            w->flank=-w->flank;
            w->stuck=now;
        }
        w->probe=a->at;
    }
    // Let initial campaign pursuit use GO, including its own pathfinding.
    int ready=age>=14 && w->travel>=300;
    if((m->visible && d<(battlefield?1350:670) && (ready || (!battlefield && !w->folds))) ||
       (battlefield && (age>=100 || (ready && age>=38 && !m->visible)))){
        a->label=2;a->frames=0;a->speed=a->v.x=a->v.y=0;
        m->order="deploy";
        return;
    }
    if(!battlefield && (!w->folds || !recent || age>=24))return;
    float x=recent?m->contact.x-a->at.x:-1,y=recent?m->contact.y-a->at.y:0;
    if(!m->visible)m->order="search";
    if(!x && !y)x=-1;
    float forward=!recent || d>1350?1:d<600?-.8f:.25f;
    float side=w->flank*(!recent?.55f:d>1350?.12f:1);
    if(w->stuck && now-w->stuck<10){forward=-.25f;side=w->flank;}
    float vx=forward*x-side*y,vy=forward*y+side*x;
    float speed=905/hypotf(vx,vy);
    a->v.x=lroundf(speed*vx);a->v.y=lroundf(speed*vy);
    a->angleTo=(int)lroundf(atan2f(-vx,vy)*651.89865f)&4095;
    a->walks=1;
}
static void squadMove(Actor *a){
    if((unsigned)a->number>=squadCount)return;
    SquadMember *m=squad+a->number;
    unsigned now=ticks+1;
    if(m->actor!=a || now-m->updated>=5)return;
    if(m->wheel && a->anim==2){
        rollFrames++;
        if(a->body->halo>=0)shieldedRolls++;
    }
    if((!squadPacked && !(battlefield && m->wheel)) || a->state!=ACTOR_ACTS ||
       a->health<=0 || (a->flags&(ACTOR_FALLING|ACTOR_JUMPING|ACTOR_PUSHED|ACTOR_FLIES)))return;
    m->order="patrol";
    if(m->wheel){
        moveWheel(m,now);
        return;
    }
    if(!m->seen)return;
    if(now-m->seen>150){
        if(a->label==1){a->v.x=a->v.y=0;a->label=0;}
        return;
    }
    float x=m->contact.x-a->at.x,y=m->contact.y-a->at.y;
    float d=fmaxf(1,hypotf(x,y)),forward=0,side=0;
    int wing=m->wing;
    int commanded=m->leader>=0;
    int retreat=m->hurt && now-m->hurt<42;
    // The rifle script can still aim a clear shot out to 2048 after the
    // player leaves our 1792 sight radius. Don't replace SHOOT with a walk
    // during either firing turn. It doesn't refresh or share the contact.
    if(!retreat && a->label==2 && a->vars[4]>0 && a->vars[4]<=130 &&
       (m->visible || (m->aimed==now && replayRifle(KEEP_BURST)))){
        m->order="fire";return;
    }
    m->aimed=0;
    if(retreat){
        forward=-400;side=wing*155;m->order="withdraw";
    }else if(!m->visible && !m->help){
        // Sweep opposite sides of the last sighting, then break contact.
        forward=d>230?330:0;side=(wing?wing:1)*(now-m->seen<75?145:-215);
        m->order="search";
    }else if(m->help && d>950){
        forward=445;side=wing*120;m->order="reinforce";
    }else if(d<490){
        forward=-310;side=wing*210;m->order="space";
    }else if(wing && d<1650){
        // Officers send the wings further around the target while holding
        // the centre themselves. Alternate movement with stationary aim.
        forward=d>940?255:d<690?-120:0;
        side=wing*(commanded?350:260);
        m->order=wing<0?"left":"right";
    }else{
        forward=d>(m->officer?1250:1000)?365:0;
        m->order=m->officer?"command":"hold";
    }
    a->v.x=lroundf((forward*x-side*y)/d);
    a->v.y=lroundf((forward*y+side*x)/d);
    if(a->v.x || a->v.y){
        a->animNext=2;a->walks=1;
        a->angleTo=(int)lroundf(atan2f(-x,y)*651.89865f)&4095;
    }
}
