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
    unsigned seen,hurt,updated;
    int hp,officer,wheel,visible,leader,wing,help;
    const char *order;
    Wheel roll;
} SquadMember;
static SquadMember *squad;
static int squadCount;

static int squadLabel(Script *s,int i,const char *name){
    if(!s || !s->labels || i<0 || i>=s->unk2)return 0;
    int k=s->labels[i];
    return k>0 && k<s->stepCount && !memcmp(&s->steps[k].data,name,2);
}
static float squadDistance(SVec a,SVec b){
    return hypotf(a.x-b.x,a.y-b.y);
}
static int squadNear(SVec a,SVec b,int reach){
    return abs(a.z-b.z)<448 && squadDistance(a,b)<reach;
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
        squad=calloc(squadCount,sizeof *squad);
        CHECK(squad);
    }
    unsigned now=ticks+1;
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
            float best=squadDistance(a->at,goal);
            for(ListNode *q=actors.first;q;q=q->next){
                Actor *b=(Actor*)(q+1);
                if(!b->body || b->body->side!=1 || b->health<=0)continue;
                float d=squadDistance(a->at,b->at);
                if(d<best){best=d;goal=b->at;}
            }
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
    for(int i=0;i<squadCount;i++){
        SquadMember *m=squad+i;
        if(m->updated!=now)continue;
        SVec at=m->actor->at;
        int leader=-1,witness=-1,rank=0;
        for(int j=0;j<squadCount;j++){
            SquadMember *b=squad+j;
            if(b->updated!=now || !squadNear(at,b->actor->at,b->officer?2200:1400))continue;
            if(b->officer && (leader<0 || squadDistance(at,b->actor->at)<
                squadDistance(at,squad[leader].actor->at)))leader=j;
            if(j<i && !b->wheel && !b->officer)rank++;
            if(b->visible && (witness<0 || b->officer || b->hurt==now))witness=j;
        }
        if(!m->order || m->leader!=leader || !m->seen){
            m->wing=m->officer?0:(rank%3==0?-1:rank%3==1?1:0);
            if(leader>=0 && !m->officer){
                // Mirror assignments between command groups.
                m->wing=(i-leader)%2?1:-1;
                if(leader&4)m->wing=-m->wing;
            }
        }
        m->leader=leader;
        m->help=0;
        if(!m->visible && witness>=0){
            m->seen=now;m->contact=squad[witness].contact;m->help=1;
        }
        for(int j=0;j<squadCount;j++){
            SquadMember *b=squad+j;
            if(j==i || b->updated!=now || !b->hurt || now-b->hurt>45 ||
               !squadNear(at,b->actor->at,leader>=0?2400:1600))continue;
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
    // Preserve uninterrupted fire spells and the script's two firing turns.
    if(!retreat && m->visible && a->label==2 && a->vars[4]>0 && a->vars[4]<=130){
        m->order="fire";return;
    }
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
