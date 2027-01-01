#ifndef NATIVE_LOST_COMBAT_H
#define NATIVE_LOST_COMBAT_H

/* Traverse about the AAT's ring, then elevate at the barrel trunnion.
   Both the draw and the simulation use the transforms from tank.baf. */
typedef struct { SpaceVec ring,socket,muzzle;float bearing,elevation; } LostGun;
static SpaceVec lostRotate(SpaceVec local,float angle){
    float s=sinf(angle),c=cosf(angle);
    return scV(local.x*c+local.y*s,local.y*c-local.x*s,local.z);
}
static SpaceVec lostAttachment(SpaceVec base,float heading,SpaceVec part){
    SpaceVec offset=spaceScale(spaceSub(part,riverPivot),riverScale);
    return spaceAdd(riverSocket(base,heading),lostRotate(offset,heading));
}
static LostGun lostGun(SpaceVec base,float heading,float bearing,float elevation){
    SpaceVec ring=lostAttachment(base,heading,aatRing);
    SpaceVec arm=spaceScale(spaceSub(riverPivot,aatRing),riverScale);
    SpaceVec socket=spaceAdd(ring,lostRotate(arm,bearing));
    SpaceVec muzzle=spaceAdd(socket,spaceScale(spaceForward(bearing,elevation),riverReach*riverScale));
    return (LostGun){ring,socket,muzzle,bearing,elevation};
}
static LostGun lostAim(SpaceVec base,float heading,SpaceVec target){
    SpaceVec ring=lostAttachment(base,heading,aatRing);
    float yaw=lostDirection(ring,target);
    LostGun g=lostGun(base,heading,yaw,0);
    float pitch=atan2f(target.z-g.socket.z,lostDistance(target,g.socket));
    return lostGun(base,heading,yaw,sfClamp(pitch,.54f));
}
static SpaceVec lostCentre(const LostEnemy *e){
    float z=e->kind==LM_RIFLE?1.1f:e->kind==LM_SCOUT?1.52f:1.9f;
    return lostAbove(e->p,z);
}
static void lostSpark(LostMission *m,SpaceVec p,int size){
    m->sparks[m->spark++%LM_SPARKS]=(LostSpark){p,0,size};
    float pan=sfClamp((p.x-m->p.x)*.06f,.85f);
    spaceCue(size>1?0x8116:0x8106,size>1?.24f:.07f,pan,size==3?.74f:1);
}
static void lostDamage(LostMission *m,int amount){
    if(m->hit || m->ending)return;
    int *hp=m->aboard?&m->hull:&m->health;
    *hp=max(0,*hp-amount);
    m->hit=9;
    requestControllerVibration(*hp?6:10);
    if(!*hp){
        lostSpark(m,lostAbove(m->p,1),3);
        m->ending=35;
    }
}
static void lostStrike(LostMission *m,LostEnemy *e,int heavy){
    SpaceVec p=lostCentre(e);
    if(e->kind>=LM_ARMOUR && !heavy)return;
    e->hit=7;
    if(--e->hp>0)return;
    if(e->kind==LM_BARRIER){
        for(int j=-2;j<=2;j++)lostSpark(m,spaceAdd(p,scV(j*theedWidth(p.y)*.38f,0,0)),3);
        m->breaks++;
    }else{
        lostSpark(m,p,e->kind==LM_ARMOUR?3:2);
        m->kills++;
    }
}
static const float lostSpeed[]={.72f,.62f,1.28f,1.43f,1.12f};
static void lostFire(LostMission *m,int kind,int owner,SpaceVec from,SpaceVec at){
    static const int sound[]={SHOT_SMALL,SHOT_TANK,SHOT_SMALL_2,SHOT_TANK,SHOT_MISSILE};
    for(int i=0;i<LM_SHOTS;i++)if(!m->rounds[i].life){
        SpaceVec delta=spaceSub(at,from);
        SpaceVec v=spaceScale(sfUnit(delta),lostSpeed[kind]);
        m->rounds[i]=(LostRound){from,v,kind,70,owner,spaceLength(delta)};
        int shot=(kind==LM_BLUE || kind==LM_RED) && m->mode==LM_SWAMP?13:sound[kind];
        float pan=sfClamp((from.x-m->p.x)*.061f,.8f);
        /* The tank round has a silent launch entry. Use the Garden
           missile report with a lower pitch for the large barrel. */
        int big=shot==SHOT_TANK;
        spaceCue(shotKinds[big?SHOT_MISSILE:shot].sound,
                 kind==LM_RED?.07f:kind==LM_BLUE?.105f:.25f,pan,big?.76f:1);
        if(owner<0)m->shots++;
        return;
    }
}
static float lostRay(const LostEnemy *e,SpaceVec from,SpaceVec dir,float range){
    if(e->kind==LM_BARRIER){
        SpaceDeckBox gate=lostBarrier(e);
        return spaceBoxRay(from,dir,range,&gate,0);
    }
    float r=e->kind==LM_RIFLE?.66f:e->kind==LM_SCOUT?1.14f:2.56f;
    return sfContact(from,dir,range,lostCentre(e),r);
}
static void lostAdvanceRound(LostMission *m,LostRound *s){
    float length=spaceLength(s->v);
    /* A shell bursts at the point the gunner aimed at. A missed shot
       must not follow a retreating player all the way back to the troops. */
    if(s->kind==LM_SHELL)length=fminf(length,s->range);
    SpaceVec dir=sfUnit(s->v);
    float hit=lostCoverRay(m->mode,s->p,dir,length);
    LostEnemy *victim=NULL;
    int player=0;
    if(s->owner>=0){
        float r=!m->aboard?.72f:m->mode==LM_SWAMP?1.07f:2.65f;
        SpaceVec aim=lostAbove(m->p,m->aboard?1.57f:1);
        float d=sfContact(s->p,dir,length,aim,r);
        if(d<hit){hit=d;player=1;}
    }
    for(int i=0;i<m->foes;i++){
        LostEnemy *e=m->enemy+i;
        if(!e->hp || (s->owner>=0 && e->kind!=LM_BARRIER))continue;
        float d=lostRay(e,s->p,dir,length);
        if(d<hit){hit=d;victim=e;player=0;}
    }
    s->p=spaceAdd(s->p,spaceScale(dir,fminf(hit,length)));
    if(s->kind==LM_SHELL)s->range-=length;
    if(hit>length && s->p.z>0 && (s->kind!=LM_SHELL || s->range>0)){s->life--;return;}
    if(player && m->guard && s->kind==LM_RED){
        const LostEnemy *source=m->enemy+s->owner;
        lostSpark(m,s->p,1);
        s->v=spaceScale(sfUnit(spaceSub(lostCentre(source),s->p)),1.2f);
        s->owner=-1;s->kind=LM_BLUE;s->life=40;m->parries++;
        m->bearing=lostDirection(m->p,source->p);
        return;
    }
    int heavy=s->kind==LM_CANNON || s->kind==LM_ROCKET;
    if(!victim || victim->hp>1 || (victim->kind>=LM_ARMOUR && !heavy))
        lostSpark(m,s->p,heavy || s->kind==LM_SHELL?2:1);
    s->life=0;
    if(player)lostDamage(m,s->kind==LM_SHELL?16:m->aboard?4:6);
    if(victim && s->owner<0){
        lostStrike(m,victim,heavy);
        if(heavy)for(int i=0;i<m->foes;i++){
            LostEnemy *e=m->enemy+i;
            if(e!=victim && e->hp && e->kind==LM_RIFLE && lostDistance(s->p,e->p)<3.6f)
                lostStrike(m,e,1);
        }
    }
}
/* Choose a visible target in the forward arc, with the main gun preferring
   armour and the two side guns sweeping infantry. Cover still stops shots. */
static SpaceVec lostTarget(const LostMission *m,int heavy){
    SpaceVec from=lostAbove(m->p,m->mode==LM_TANK?2.2f:1.6f);
    SpaceVec pick=spaceAdd(from,spaceScale(spaceForward(m->heading,0),45));
    float best=1000;
    for(int i=0;i<m->foes;i++){
        const LostEnemy *e=m->enemy+i;
        if(!e->hp || (heavy && e->kind<LM_ARMOUR))continue;
        SpaceVec to=lostCentre(e),delta=spaceSub(to,from);
        if(e->kind==LM_BARRIER){
            to.x+=sfClamp(from.x-to.x,theedWidth(e->p.y)-.5f);
            delta.x=to.x-from.x;
        }
        float len=spaceLength(delta);
        if(delta.y<0 || len>(heavy?37:26) || fabsf(delta.x)>6+.64f*delta.y)continue;
        float score=len+.35f*fabsf(delta.x)+(e->kind>=LM_ARMOUR && !heavy?36:0);
        if(score<best && lostCoverRay(m->mode,from,sfUnit(delta),len)>len){
            best=score;pick=to;
        }
    }
    return pick;
}
/* At point blank range a long barrel can stick through the target.
   Start at the first obstruction between the socket and the muzzle. */
static SpaceVec lostBore(const LostMission *m,LostGun g){
    SpaceVec dir=sfUnit(spaceSub(g.muzzle,g.socket));
    float reach=spaceLength(spaceSub(g.muzzle,g.socket));
    float d=lostCoverRay(m->mode,g.socket,dir,reach);
    for(int i=0;i<m->foes;i++)if(m->enemy[i].hp)
        d=fminf(d,lostRay(m->enemy+i,g.socket,dir,reach));
    return d>reach?g.muzzle:spaceAdd(g.socket,spaceScale(dir,fmaxf(0,d-.02f)));
}
static void lostWeapons(LostMission *m,LostInput key){
    if(m->gun)m->gun--;
    if(m->cannon)m->cannon--;
    if(m->swing)m->swing--;
    m->guard=!m->aboard && !m->rocket && key.block;
    if(m->guard){m->swing=0;return;}
    if(!m->aboard && !m->rocket){
        if(!m->swing && key.attack){
            m->swing=12;
            spaceCue(0x8107,.15f,0,1.26f);
        }
        if(m->swing==8)for(int i=0;i<m->foes;i++){
            LostEnemy *e=m->enemy+i;
            SpaceVec d=spaceSub(e->p,m->p);
            float len=lostDistance(m->p,e->p);
            if(!e->hp || e->kind!=LM_RIFLE || len>2.44f ||
               lostCoverRay(m->mode,lostAbove(m->p,1),sfUnit(d),len)<=len)continue;
            m->bearing=lostDirection(m->p,e->p);
            lostStrike(m,e,0);
        }
        return;
    }
    if(m->rocket){
        SpaceVec at=lostCentre(m->enemy);
        m->bearing=lostDirection(m->p,at);
        if(key.attack && !m->gun){
            SpaceVec from=lostRocketMuzzle(m->p,m->bearing,m->walking,m->tick);
            lostFire(m,LM_ROCKET,-1,from,at);
            m->gun=42;
        }
        return;
    }
    if(m->mode==LM_TANK){
        SpaceVec at=lostTarget(m,1);
        LostGun g=lostAim(m->p,m->heading,at);
        m->turret=lostTurn(m->turret,g.bearing,.088f);
        m->elevation+=sfClamp(g.elevation-m->elevation,.035f);
        if(!m->cannon && (key.jump || key.hold)){
            m->turret=g.bearing;m->elevation=g.elevation;
            lostFire(m,LM_CANNON,-1,lostBore(m,g),at);
            m->cannon=42;
            requestControllerVibration(5);
        }
    }
    if(!key.attack || m->gun)return;
    SpaceVec at=lostTarget(m,0);
    for(int i=0;i<2;i++){
        SpaceVec from=m->mode==LM_TANK?lostAttachment(m->p,m->heading,aatSide[i]):
                      lostSTAPMuzzle(m->p,m->heading,m->lean,i?1:-1,m->tick);
        lostFire(m,LM_BLUE,-1,from,at);
    }
    m->gun=m->mode==LM_TANK?9:5;
}
static void lostEnemies(LostMission *m){
    SpaceVec at=lostAbove(m->p,m->aboard?1.57f:1);
    int briefing=m->mode==LM_RIVER && m->briefed && lostByTroops(m->p);
    for(int i=0;i<m->foes;i++){
        LostEnemy *e=m->enemy+i;
        if(!e->hp || e->kind==LM_BARRIER)continue;
        if(e->hit)e->hit--;
        if(e->flash)e->flash--;
        float d=lostDistance(e->p,m->p);
        int tank=e->kind==LM_ARMOUR;
        if(m->mode!=LM_RIVER && (d>(tank?31:23) || e->p.y<m->p.y-5 || m->p.y<5))continue;
        if(m->mode==LM_RIVER && !tank && (m->p.y<5 || briefing))continue;
        if(tank){
            /* During the briefing the AAT shells the flanking pillars.
               It picks up the Jedi as soon as he leaves the soldiers. */
            SpaceVec aim=at;
            if(briefing)
                aim=scV((m->tick/90)%2?-5:5,9,1.8f);
            LostGun g=lostAim(e->p,3.14159265f,aim);
            e->bearing=g.bearing;e->elevation=g.elevation;
            if(e->wait){e->wait--;continue;}
            lostFire(m,LM_SHELL,i,g.muzzle,aim);
            e->flash=6;e->wait=89;
            continue;
        }
        if(m->aboard && d<lostRadius(m->mode)+.32f && m->walking){
            if(e->kind==LM_SCOUT)lostDamage(m,10);
            while(e->hp)lostStrike(m,e,1);
            continue;
        }
        SpaceVec next=e->p;
        e->bearing=lostDirection(e->p,at);
        if(e->kind==LM_SCOUT){
            next.x+=sfClamp(e->home.x+2.7f*sinf(.041f*m->tick+i)-e->p.x,.085f);
            next.y+=sfClamp(e->home.y+1.9f*cosf(.057f*m->tick+i)-e->p.y,.061f);
        }else if(d>2 && d<14 && e->p.y>m->p.y && m->mode!=LM_SWAMP){
            next=spaceAdd(next,spaceScale(spaceForward(e->bearing,0),.043f));
        }
        e->walking=lostDistance(next,e->p)>.01f && lostClear(m->mode,next,.48f);
        if(e->walking)e->p=next;
        if(e->wait){e->wait--;continue;}
        SpaceVec from=e->kind==LM_SCOUT?lostSTAPMuzzle(e->p,e->bearing,0,i%2?1:-1,m->tick+15*i):
                      spaceAdd(lostAbove(e->p,1.32f),spaceScale(spaceForward(e->bearing,0),.41f));
        lostFire(m,LM_RED,i,from,at);
        e->flash=5;e->wait=43+(i*7)%26;
    }
}
#endif
