#ifndef NATIVE_SPACE_RAIDERS_H
#define NATIVE_SPACE_RAIDERS_H

/* Berths can fill while a boarding party is away. Plan around the whole
   row and use the gaps between ships on the way back to a fighter. */
static int sbLane(SpaceVec p,SpaceVec goal){
    p.z=goal.z=1;
    SpaceVec d=spaceSub(goal,p),dir=sfUnit(d);
    float r=spaceLength(d);
    if(spaceWallRay(p,dir,r,.92f)<=r)return 0;
    if(fminf(p.y,goal.y)<86)for(int i=0;i<SPACE_PADS;i++){
        SpaceDeckBox box=sbBerth(i);
        if(!scInBox(p,&box,.92f) && spaceBoxRay(p,dir,r,&box,.92f)<=r)return 0;
    }
    if(fmaxf(p.y,goal.y)>162)for(int i=0;i<SPACE_PORT;i++){
        SpaceVec centre=spacePart(i);centre.z=1;
        if(sfContact(p,dir,r,centre,3.9f)<=r)return 0;
    }
    return 1;
}
static SpaceVec sbRoute(SpaceVec p,SpaceVec goal){
    if(sbLane(p,goal))return goal;
    enum { N=7*3+3*10 };
    static SpaceVec node[N];
    static float cost[N][N];
    static int count;
    if(!count){
        for(int x=-78;x<=78;x+=26)
            for(int y=29;y<=93;y+=32)node[count++]=scV(x,y,0);
        for(int x=-38;x<=38;x+=38){
            node[count++]=scV(x,104,0);
            node[count++]=scV(x,126,0);
            node[count++]=scV(x,142,0);
            node[count++]=scV(x,160,0);
            for(int i=-1;i<=1;i+=2){
                node[count++]=scV(x+i*11,143,0);
                node[count++]=scV(x+i*11,154,0);
                node[count++]=scV(x+i*11,172,0);
            }
        }
        for(int i=0;i<N;i++)for(int j=0;j<N;j++)
            cost[i][j]=sbLane(node[i],node[j])?sbRange(node[i],node[j]):1e6f;
        for(int k=0;k<N;k++)for(int i=0;i<N;i++)for(int j=0;j<N;j++)
            cost[i][j]=fminf(cost[i][j],cost[i][k]+cost[k][j]);
    }
    float last[N];
    for(int i=0;i<N;i++)last[i]=sbLane(node[i],goal)?sbRange(node[i],goal):1e6f;
    float best=1e6f;
    SpaceVec next=goal;
    for(int i=0;i<N;i++){
        float first=sbRange(p,node[i]);
        if(first<.55f || first>best || !sbLane(p,node[i]))continue;
        float rest=1e6f;
        for(int j=0;j<N;j++)rest=fminf(rest,cost[i][j]+last[j]);
        /* Prefer looking past an intermediate point on the same straight. */
        float distance=first*.99f+rest;
        if(distance<best){best=distance;next=node[i];}
    }
    return next;
}
static int sbOrder(const SpaceMatch *m,int seat,int base){
    int defend=base==(seat&1);
    for(int k=0;k<SPACE_PORT;k++){
        int j=(seat/2+1+k)%SPACE_PORT;
        const SpaceSystem *q=&m->system[base][j];
        if(q->hp && !!q->charge==defend)return j;
    }
    return -1;
}
static SpaceInput sbInfantry(const SpaceMatch *m,int seat){
    const SpaceShip *s=m->ship+seat;
    int base=s->base,enemy=base!=(seat&1);
    SpaceVec p=spaceLocal(base,s->pos),goal=spacePad(s->pad);
    goal.z=0;goal.y+=11.5f;
    SpaceInput in={0};
    int part=sbOrder(m,seat,base);
    if(part>=0){
        goal=spacePart(part);goal.y-=5;goal.z=0;
        if(sbAtSystem(s)==part && !(s->held&SPACE_USE_HELD))in.buttons|=SPACE_USE;
    }
    SpaceVec eye=p;eye.z+=1.3f;
    float nearest=60;
    int seen=0,intruder=0;
    for(int i=0;i<SPACE_SEATS+SPACE_GUARDS;i++){
        SpaceVec at;
        if(i<SPACE_SEATS){
            const SpaceShip *t=m->ship+i;
            if(!((i^seat)&1) || t->base!=base || t->mode!=SPACE_FOOT || !t->hp)continue;
            at=spaceLocal(base,t->pos);
            if(!enemy && !seen && part<0){goal=at;intruder=1;}
        }else{
            int g=i-SPACE_SEATS;
            if(!enemy || !m->guard[base][g].hp)continue;
            at=spaceWatch(g,m->tick);
        }
        at.z=1.3f;
        float d=sbRange(p,at);
        if(d<nearest && sbClear(m,base,eye,at)){
            nearest=d;seen=1;goal=at;
        }
    }
    if(!seen && !intruder && part<0 && sbAtFighter(s)){
        if(!(s->held&SPACE_USE_HELD))in.buttons=SPACE_USE;
        return in;
    }
    SpaceVec aim=seen?goal:sbRoute(p,goal);
    SpaceVec d=spaceDeckDir(base,spaceSub(aim,p));
    float turn=sbAngle(atan2f(d.x,d.y)-s->yaw);
    in.turn=(int8_t)sfClamp(turn*1000,100);
    in.climb=(int8_t)sfClamp(-s->pitch*1000,100);
    if(seen){
        /* Let the defenders fire in short bursts. A boarder coming around
           a corner has time to break the line of fire. */
        if(fabsf(turn)<.14f && (enemy || (m->tick+seat*13)%43<12))in.buttons|=SPACE_FIRE;
    }else if(fabsf(turn)<.19f){
        /* Advance cautiously on hostile decks, sprint back to the pad.
           The tour supplies sprint inputs to the pilot's own seat. */
        if(enemy && part>=0 && !(m->humans&(1u<<seat)))in.throttle=55;
        else{in.throttle=100;in.buttons|=SPACE_BOOST;}
    }
    return in;
}
static SpaceInput sbRunIn(const SpaceMatch *m,int seat){
    const SpaceShip *s=m->ship+seat;
    int base=1-(seat&1);
    SpaceVec p=spaceLocal(base,s->pos);
    int side=(seat/2+s->deaths)%2?-1:1;
    /* Split off above the main formation, then approach the mouth on a
       shallow diagonal. Missed runs must turn clear before trying again. */
    SpaceVec goal=p.y< -1630?scV(side*495,-1540,320):
                  p.y< -1040?scV(side*465,-950,260):scV(0,-20,19);
    if(p.y> -200 && sbApproach(s)!=base)goal=scV(0,-580,240);
    SpaceVec d=spaceDeckDir(base,spaceSub(goal,p));
    float yaw=sbAngle(atan2f(d.x,d.y)-s->yaw);
    float pitch=asinf(sfClamp(sfUnit(d).z,1))-s->pitch;
    float aim=spaceDot(sfUnit(d),sfHeading(s));
    SpaceInput in={.turn=(int8_t)sfClamp(yaw*2200,100),
                   .climb=(int8_t)sfClamp(pitch*2200,100),
                   .throttle=aim>.72f?100:-100};
    if(sbApproach(s)==base && sbLand(m,s)>=0){
        if(!(s->held&SPACE_USE_HELD))in.buttons=SPACE_USE;
        return in;
    }
    if(aim>.95f && (s->energy>=30 || s->boost) && p.y< -390)in.buttons|=SPACE_BOOST;
    if(p.y> -900)in.buttons|=SPACE_FIRE;
    return in;
}
static int sbBot(const SpaceMatch *m,int seat,SpaceInput *in){
    const SpaceShip *s=m->ship+seat;
    int team=seat&1,wing=seat/2;
    if(s->mode==SPACE_FOOT){
        *in=sbInfantry(m,seat);
        return 1;
    }
    if(s->mode==SPACE_PARKED){
        if(s->base!=team){
            if(sbOrder(m,seat,s->base)>=0){if(!(s->held&SPACE_USE_HELD))in->buttons=SPACE_USE;return 1;}
        }else if(wing==11 && sbOrder(m,seat,team)>=0){
            if(!(s->held&SPACE_USE_HELD))in->buttons=SPACE_USE;
            return 1;
        }
        if(m->tick>=wing*4 && !(s->held&SPACE_WAIT_RELEASE))in->throttle=100;
        return 1;
    }
    if(s->mode!=SPACE_FLYING)return 1;
    /* Flight leaders raid first. Keep most seats in the dogfight. */
    if((!wing || (wing==8 && m->tick>900)) && sbOrder(m,seat,1-team)>=0){
        *in=sbRunIn(m,seat);
        return 1;
    }
    return 0;
}
#endif
