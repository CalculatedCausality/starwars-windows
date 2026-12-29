#ifndef NATIVE_SPACE_BOARDING_H
#define NATIVE_SPACE_BOARDING_H

/* Host simulation. Airborne positions, pilots and beam endpoints stay in
   the same world. Only the deck layout and approach rules use local axes. */
static float sbAngle(float a){return remainderf(a,6.28318531f);}
static float sbRange(SpaceVec a,SpaceVec b){return hypotf(a.x-b.x,a.y-b.y);}
static float sbEase(float x){
    x=fmaxf(0,fminf(1,x));
    return x*x*(3-2*x);
}
static SpaceDeckBox sbBerth(int pad){
    SpaceVec p=spacePad(pad);
    return (SpaceDeckBox){{p.x-7,p.y-9,0},{p.x+7,p.y+9,5}};
}
static int sbBusy(const SpaceMatch *m,int base,int pad){
    for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=m->ship+i;
        if(s->hp && s->base==base && s->pad%6==pad%6 &&
           (s->mode==SPACE_LAUNCHING || s->mode==SPACE_LANDING))return 1;
    }
    return 0;
}
static int sbFreePad(const SpaceMatch *m,int base,float x,int landing){
    int used=0;
    for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=m->ship+i;
        if(!s->hp || s->base!=base || s->mode==SPACE_FLYING)continue;
        used|=1<<s->pad;
        if(s->mode==SPACE_FOOT){
            SpaceVec p=spaceLocal(base,s->pos);
            if(p.y<87)for(int j=0;j<SPACE_PADS;j++){
                SpaceDeckBox box=sbBerth(j);
                if(scInBox(p,&box,.65f))used|=1<<j;
            }
        }
    }
    int pad=-1;
    float best=1e9f;
    for(int j=0;j<SPACE_PADS;j++){
        if((used&(1<<j)) || (landing && sbBusy(m,base,j)))continue;
        SpaceVec p=spacePad(j);
        float cost=fabsf(p.x-x)+(j>=6?36:0);
        if(cost<best){best=cost;pad=j;}
    }
    return pad;
}
static void sbSpawn(SpaceMatch *m,int seat){
    int base=seat&1;
    SpaceShip *s=m->ship+seat;
    int pad=sbFreePad(m,base,spacePad(seat/2).x,0);
    /* Keep the replacement queued if the last berth is still occupied. */
    if(pad<0){s->respawn=1;return;}
    *s=(SpaceShip){.mode=SPACE_PARKED,.base=base,.pad=pad,.pos=spaceWorld(base,spacePad(pad)),
                   .yaw=spaceInward(1-base),.hp=100,.pilot=100,.hull=100,.energy=100,
                   .target=-1,.kills=s->kills,.deaths=s->deaths,.plants=s->plants};
}

/* Only offer a landing from the open side of the bay. The approach cone
   narrows to the cut-out, so a pilot behind a pincer cannot dock through it. */
static int sbAligned(const SpaceShip *s,float distance){
    int base=s->pos.y>0;
    SpaceVec p=spaceLocal(base,s->pos);
    if(!spaceFlying(s) || p.y< -distance || p.y> -10 ||
       fabsf(p.x)>67-.46f*p.y || fabsf(p.z-19)>10-.29f*p.y)return -1;
    SpaceVec heading=spaceDeckDir(base,sfHeading(s));
    SpaceVec to=spaceSub(scV(0,28,19),p);
    if(heading.y<.38f || spaceDot(heading,sfUnit(to))<.45f)return -1;
    return base;
}
static int sbApproach(const SpaceShip *s){return sbAligned(s,410);}
static int sbLand(const SpaceMatch *m,const SpaceShip *s){
    int base=sbApproach(s);
    if(base<0)return -1;
    return sbFreePad(m,base,spaceLocal(base,s->pos).x,1);
}
static void sbResetWeapons(SpaceShip *s){
    s->laser=s->boost=s->lock=s->shield=s->hit=0;
    s->target=-1;
}
static void sbFlightLine(SpaceShip *s){
    int base=s->base;
    SpaceVec p=spacePad(s->pad);
    float out=spaceInward(1-base);
    if(s->mode==SPACE_LAUNCHING){
        float t=1-(s->phase-1.f)/SPACE_LAUNCH_TICKS;
        p.z+=16*sbEase(t*3.5f);
        float a=fmaxf(0,(t-.2f)/.8f);
        p.y-=(p.y+88)*a*a;
        if(!--s->phase)s->mode=SPACE_FLYING;
    }else{
        /* Align outside, clear both rows of fighters, turn, then settle.
           Interpolating the remaining delta needs no hidden guest state. */
        int left=s->phase;
        if(left>42){
            SpaceVec at=spaceLocal(base,s->pos),gate=scV(p.x,-27,19);
            float k=1.f/(left-42);
            p=spaceAdd(at,spaceScale(spaceSub(gate,at),k));
            s->yaw=sbAngle(s->yaw+sbAngle(spaceInward(base)-s->yaw)*k);
            s->pitch*=1-k;s->bank*=1-k;
        }else{
            float t=1-(left-1.f)/42.f;
            p.y=-27+(p.y+27)*sbEase(t*1.32f);
            p.z+=16*(1-sbEase((t-.69f)/.31f));
            s->yaw=sbAngle(spaceInward(base)+(s->pad&1?-1:1)*3.14159265f*sbEase((t-.28f)*1.7f));
        }
        if(!--s->phase){s->mode=SPACE_PARKED;s->yaw=out;}
    }
    SpaceVec to=spaceWorld(base,p);
    s->speed=s->mode==SPACE_PARKED?0:fminf(9,spaceLength(spaceSub(s->pos,to)));
    s->pos=to;
}
static int sbAtFighter(const SpaceShip *s){
    return sbRange(spaceLocal(s->base,s->pos),spacePad(s->pad))<=13.5f;
}
static int sbAtSystem(const SpaceShip *s){
    SpaceVec p=spaceLocal(s->base,s->pos);
    for(int i=0;i<SPACE_PORT;i++)if(sbRange(p,spacePart(i))<=6.5f)return i;
    return -1;
}
static void sbDismount(SpaceShip *s){
    sbResetWeapons(s);
    s->hull=s->hp;s->hp=s->pilot;
    s->mode=SPACE_FOOT;
    SpaceVec p=spacePad(s->pad);p.z=0;p.y+=11.5f;
    s->pos=spaceWorld(s->base,p);
    s->yaw=spaceInward(s->base);
}
static void sbInteract(SpaceMatch *m,int seat){
    SpaceShip *s=m->ship+seat;
    if(sbAtFighter(s)){
        sbResetWeapons(s);
        s->pilot=s->hp;s->hp=s->hull;
        s->mode=SPACE_PARKED;s->speed=s->pitch=0;
        s->yaw=spaceInward(1-s->base);
        s->pos=spaceWorld(s->base,spacePad(s->pad));
        return;
    }
    int part=sbAtSystem(s);
    if(part<0)return;
    SpaceSystem *q=&m->system[s->base][part];
    if(!q->hp)return;
    if(s->base==(seat&1)){q->owner=-1;q->charge=0;}
    else if(!q->charge){q->owner=seat;q->charge=SPACE_CHARGE;}
}

/* Shot, movement and shoulder-camera tests use the identical walls, parked
   ships and power plant footprints. Units here are metres on a single deck. */
static float sbDeckRay(const SpaceMatch *m,int base,SpaceVec p,SpaceVec dir,float range,float pad){
    float first=spaceWallRay(p,dir,range,pad);
    if(p.y-range<86)for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=m->ship+i;
        if(s->base!=base || !s->hp || !spaceAboard(s))continue;
        SpaceDeckBox box=sbBerth(s->pad);
        first=fminf(first,spaceBoxRay(p,dir,range,&box,pad));
    }
    if(dir.z<-.0001f)first=fminf(first,(p.z-pad)/-dir.z);
    if(dir.z>.0001f)first=fminf(first,((p.y<114?40:8)-p.z-pad)/dir.z);
    if(dir.y<-.0001f)first=fminf(first,(p.y-pad)/-dir.y);
    return first;
}
static int sbClear(const SpaceMatch *m,int base,SpaceVec p,SpaceVec to){
    SpaceVec d=spaceSub(to,p);
    float r=spaceLength(d);
    return sbDeckRay(m,base,p,sfUnit(d),r,0)>r;
}
static int sbCanStand(const SpaceMatch *m,int base,SpaceVec p){
    if(p.y<.8f || p.y>177.4f || fabsf(p.x)>79.4f)return 0;
    for(int i=0;i<SPACE_WALLS;i++)if(scInBox(p,spaceDeckWalls+i,.6f))return 0;
    for(int i=0;i<SPACE_PORT;i++)if(sbRange(p,spacePart(i))<3.5f)return 0;
    if(p.y<86)for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=m->ship+i;
        /* sbFreePad only assigns clear berths. Keep the footprint clear
           until touchdown, or a walking pilot can end up stuck inside. */
        if(!s->hp || s->base!=base || (!spaceAboard(s) && s->mode!=SPACE_LANDING))continue;
        SpaceDeckBox box=sbBerth(s->pad);
        if(scInBox(p,&box,.6f))return 0;
    }
    return 1;
}
static void sbWalk(SpaceMatch *m,SpaceShip *s,SpaceInput in){
    int focus=!!(in.buttons&SPACE_MISSILE);
    float rate=focus?.00048f:.001f;
    s->yaw=sbAngle(s->yaw+in.turn*rate);
    s->pitch=sfClamp(s->pitch+in.climb*rate,.9f);
    float side=!!(in.buttons&SPACE_RIGHT)-!!(in.buttons&SPACE_LEFT);
    SpaceVec v=spaceAdd(spaceScale(spaceForward(s->yaw,0),in.throttle*.01f),
                        spaceScale(spaceRight(s->yaw),side));
    float speed=focus?.16f:in.buttons&SPACE_BOOST?.46f:.29f;
    v=spaceScale(spaceDeckDir(s->base,v),speed/fmaxf(1,spaceLength(v)));
    SpaceVec p=spaceLocal(s->base,s->pos),a=p;
    a.x+=v.x;
    if(!sbCanStand(m,s->base,a))a.x=p.x;
    a.y+=v.y;
    if(!sbCanStand(m,s->base,a))a.y=p.y;
    s->speed=sbRange(p,a);
    s->pos=spaceWorld(s->base,a);
}

static void sbHitSystem(SpaceMatch *m,int base,int part,int owner,int damage){
    SpaceSystem *q=&m->system[base][part];
    if(!q->hp)return;
    q->hp-=damage;
    q->hit=5;
    if(q->hp>0)return;
    q->hp=q->charge=q->cooldown=0;q->owner=q->target=-1;
    q->hit=SPACE_HZ;
    if((unsigned)owner<SPACE_SEATS)m->ship[owner].plants++;
    int penalty=part<SPACE_PORT?12:4;
    m->tickets[base]=m->tickets[base]>penalty?m->tickets[base]-penalty:0;
    if(part>=SPACE_PORT)return;
    for(int i=0;i<SPACE_SEATS;i++){
        SpaceShip *s=m->ship+i;
        if(!s->hp || s->mode!=SPACE_FOOT || s->base!=base)continue;
        SpaceVec at=spaceLocal(base,s->pos);
        if(sbRange(at,spacePart(part))<10 && sbClear(m,base,spaceAdd(at,scV(0,0,1)),spacePart(part)))
            sfDamage(m,i,owner,45);
    }
}

/* Hand blasters get a small amount of aim assistance, like the fighter
   guns. Check the centre line again before accepting an edge of a target. */
static void sbFire(SpaceMatch *m,int seat){
    SpaceShip *s=m->ship+seat;
    int base=s->base,enemy=base!=(seat&1);
    SpaceVec p=spaceLocal(base,s->pos);p.z+=1.3f;
    SpaceVec dir=spaceDeckDir(base,sfHeading(s));
    float first=fminf(125,sbDeckRay(m,base,p,dir,125,0));
    SpaceVec end=spaceAdd(p,spaceScale(dir,first));
    int target=-1;
    for(int i=0;i<SPACE_SEATS+SPACE_GUARDS+SPACE_PORT;i++){
        SpaceVec at;
        float radius;
        if(i<SPACE_SEATS){
            SpaceShip *t=m->ship+i;
            if(!((seat^i)&1) || !t->hp || t->base!=base || t->mode!=SPACE_FOOT)continue;
            at=spaceLocal(base,t->pos);at.z+=1.16f;radius=.94f;
        }else if(i<SPACE_SEATS+SPACE_GUARDS){
            int j=i-SPACE_SEATS;
            if(!enemy || !m->guard[base][j].hp)continue;
            at=spaceWatch(j,m->tick);at.z+=1.16f;radius=.94f;
        }else{
            at=spacePart(i-SPACE_SEATS-SPACE_GUARDS);
            radius=2.8f;
        }
        float d=spaceLength(spaceSub(at,p));
        float hit=sfContact(p,dir,125,at,radius+fminf(2.2f,.055f*d));
        if(hit>=first || !sbClear(m,base,p,at))continue;
        first=hit;target=i;
        end=spaceAdd(at,spaceScale(sfUnit(spaceSub(p,at)),radius*.6f));
    }
    s->beam=spaceWorld(base,end);
    s->laser=5;
    if(target<0)return;
    if(target<SPACE_SEATS)sfDamage(m,target,seat,22);
    else if(target<SPACE_SEATS+SPACE_GUARDS){
        SpaceGuard *g=&m->guard[base][target-SPACE_SEATS];
        g->hit=5;g->hp-=35;
        if(g->hp<=0){g->hp=g->cooldown=0;g->respawn=SPACE_GUARD_WAIT;}
    }else if(enemy)sbHitSystem(m,base,target-SPACE_SEATS-SPACE_GUARDS,seat,4);
}
static int sbControl(SpaceMatch *m,int seat,SpaceInput in){
    SpaceShip *s=m->ship+seat;
    int use=(in.buttons&SPACE_USE) &&
            (!(s->held&SPACE_USE_HELD) || (in.buttons&SPACE_USE_TAP));
    int thrust=in.throttle>0 || (in.buttons&SPACE_BOOST);
    /* Thrust carried through touchdown or boarding isn't a launch command.
       Keep a deliberate launch queued while a second fighter clears the lane. */
    int wait=thrust && (s->mode!=SPACE_PARKED || (s->held&SPACE_WAIT_RELEASE));
    s->held=(in.buttons&SPACE_USE)?SPACE_USE_HELD:0;
    if(s->mode==SPACE_FLYING){
        int pad=use?sbLand(m,s):-1;
        if(pad<0)return 0;
        sbResetWeapons(s);
        s->mode=SPACE_LANDING;s->phase=SPACE_LAND_TICKS;
        s->base=s->pos.y>0;s->pad=pad;
        return 1;
    }
    if(s->mode==SPACE_LANDING || s->mode==SPACE_LAUNCHING){
        sbFlightLine(s);
        if(s->mode==SPACE_FLYING && spaceOperational(m,seat&1,SPACE_SCREEN))s->shield=SPACE_SHIELD;
    }else if(s->mode==SPACE_PARKED){
        if(use)sbDismount(s);
        else if(thrust && !wait && !sbBusy(m,s->base,s->pad)){
            s->mode=SPACE_LAUNCHING;s->phase=SPACE_LAUNCH_TICKS;
        }else if(s->base==(seat&1) && spaceOperational(m,s->base,SPACE_REACTOR)){
            if(s->hp<100)s->hp++;
            if(s->energy<100)s->energy++;
        }
    }else{
        sbWalk(m,s,in);
        if(use)sbInteract(m,seat);
        if(s->mode==SPACE_FOOT && !s->laser && (in.buttons&SPACE_FIRE))sbFire(m,seat);
    }
    if(s->mode==SPACE_PARKED && wait)s->held|=SPACE_WAIT_RELEASE;
    return 1;
}

static void sbGuardStep(SpaceMatch *m,int base,int j){
    SpaceGuard *g=&m->guard[base][j];
    if(!g->hp){
        if(g->respawn && !--g->respawn && spaceOperational(m,base,SPACE_REACTOR))
            *g=(SpaceGuard){.hp=100};
        return;
    }
    if(g->hit)g->hit--;
    if(g->cooldown && --g->cooldown)return;
    SpaceVec p=spaceWatch(j,m->tick);p.z+=1.3f;
    float best=54;
    int seat=-1;
    for(int i=1-base;i<SPACE_SEATS;i+=2){
        const SpaceShip *s=m->ship+i;
        if(s->mode!=SPACE_FOOT || !s->hp || s->base!=base)continue;
        SpaceVec at=spaceLocal(base,s->pos);at.z+=1.2f;
        float d=sbRange(p,at);
        if(d<best && sbClear(m,base,p,at)){best=d;seat=i;}
    }
    if(seat>=0){
        g->cooldown=45;
        g->beam=spaceAdd(m->ship[seat].pos,scV(0,0,1.2f));
        sfDamage(m,seat,-1,7);
    }
}
static void sbGunStep(SpaceMatch *m,int base,int part){
    SpaceSystem *q=&m->system[base][part];
    q->target=-1;
    if(!q->hp || !spaceOperational(m,base,SPACE_REACTOR)){q->cooldown=0;return;}
    if(q->cooldown)q->cooldown--;
    SpaceVec p=spaceWorld(base,spacePart(part)),dir={0};
    float best=850;
    for(int i=1-base;i<SPACE_SEATS;i+=2){
        const SpaceShip *s=m->ship+i;
        if(!spaceFlying(s) || s->shield)continue;
        SpaceVec d=spaceSub(s->pos,p);
        float r=spaceLength(d);
        if(r>=best || spaceDeckDir(base,d).y>-.43f*r || sfCover(m,p,sfUnit(d),r,0)<=r)continue;
        best=r;q->target=i;
        dir=sfUnit(spaceAdd(d,spaceScale(sfHeading(s),s->speed*r/28)));
    }
    if(q->target<0 || q->cooldown)return;
    for(int i=0;i<SPACE_SHOTS;i++)if(!m->shot[i].life){
        m->shot[i]=(SpaceShot){spaceAdd(p,spaceScale(dir,17)),spaceScale(dir,28),
                               32,SPACE_SEATS+base,-1};
        q->cooldown=45;
        break;
    }
}
static void sbSystems(SpaceMatch *m){
    for(int team=0;team<2;team++){
        for(int j=0;j<SPACE_SYSTEMS;j++){
            SpaceSystem *q=&m->system[team][j];
            if(q->hit)q->hit--;
            if(q->charge && !--q->charge)sbHitSystem(m,team,j,q->owner,100);
            if(j>=SPACE_PORT)sbGunStep(m,team,j);
        }
        for(int j=0;j<SPACE_GUARDS;j++)sbGuardStep(m,team,j);
        if(m->breach[team]){
            if(!--m->breach[team])m->tickets[team]=0;
        }else if(!m->system[team][SPACE_SCREEN].hp && !m->system[team][SPACE_REACTOR].hp &&
                 !m->system[team][SPACE_MAGAZINE].hp)m->breach[team]=SPACE_EVAC;
    }
}
#endif
