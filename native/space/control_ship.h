#ifndef NATIVE_SPACE_CONTROL_SHIP_H
#define NATIVE_SPACE_CONTROL_SHIP_H

/* One fighter, no reserve pilots or boarding party. Both gun mounts feed
   the hangar screen. The reactor sits just inside the flight line. */
static const SpaceVec controlCore={0,21,20};
enum { CONTROL_CLEAR=950, CONTROL_ESCAPE=12*SPACE_HZ };

static void controlStart(SpaceMatch *m){
    memset(m->ship,0,sizeof m->ship);
    m->ship[0]=(SpaceShip){.pos=spaceWorld(1,scV(-130,-1060,25)),.speed=4,
                          .hp=100,.energy=100,.shield=SPACE_SHIELD,.target=-1};
    m->system[1][SPACE_PORT].hp=m->system[1][SPACE_STARBOARD].hp=60;
}

/* Once the screen drops, follow the actual bolts through the aperture.
   Armour still intercepts oblique shots. Fighters still bounce at the lip. */
static void controlBolt(SpaceMatch *m,SpaceShot *q){
    SpaceVec p=spaceLocal(1,q->pos),d=sfUnit(q->vel);
    float range=spaceLength(q->vel);
    if(p.y< -range || d.y<=0){
        sfAdvanceShot(m,q);
        return;
    }
    float wall=spaceHullRay(q->pos,d,range,0);
    float hit=sfContact(p,d,range,controlCore,15);
    if(hit<wall){
        sbHitSystem(m,1,SPACE_REACTOR,0,20);
        q->life=0;
    }else if(wall<=range || p.y>40)q->life=0;
    else{
        q->pos=spaceAdd(q->pos,q->vel);
        q->life--;
    }
}

static void controlStep(SpaceMatch *m,SpaceInput in){
    if(m->winner>=0)return;
    SpaceShip *p=m->ship;
    SpaceSystem *parts=m->system[1];
    m->tick++;
    in.buttons&=SPACE_FIRE|SPACE_BOOST;
    sfMove(m,0,in);
    if(p->hp){
        /* The same cone used by the fighter's gun sight, now on the core. */
        SpaceVec aim=sfUnit(spaceSub(spaceWorld(1,controlCore),p->pos));
        if(!parts[SPACE_SCREEN].hp && parts[SPACE_REACTOR].hp &&
           spaceDot(aim,sfHeading(p))>.992f && (in.buttons&SPACE_FIRE) && !p->laser &&
           sfLaunch(m,0,-1,aim))p->laser=5;
        sfWeapons(m,0,in);
    }
    for(int i=0;i<SPACE_SHOTS;i++){
        SpaceShot *q=m->shot+i;
        if(!q->life)continue;
        if(!q->owner && !parts[SPACE_SCREEN].hp)controlBolt(m,q);
        else sfAdvanceShot(m,q);
    }
    for(int j=0;j<SPACE_SYSTEMS;j++){
        if(parts[j].hit)parts[j].hit--;
        if(j>=SPACE_PORT)sbGunStep(m,1,j);
    }
    if(!parts[SPACE_PORT].hp && !parts[SPACE_STARBOARD].hp)
        parts[SPACE_SCREEN].hp=0;
    if(!p->hp)m->winner=1;
    else if(!parts[SPACE_REACTOR].hp){
        if(!m->breach[1]){
            parts[SPACE_MAGAZINE].hp=0;
            m->breach[1]=CONTROL_ESCAPE;
        }else if(spaceLength(spaceLocal(1,p->pos))>=CONTROL_CLEAR){
            m->breach[1]=m->tickets[1]=0;
            m->winner=0;
        }else if(!--m->breach[1])m->winner=1;
    }
}
#endif
