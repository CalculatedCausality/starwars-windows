"""Run with nice -n 10 python3 -ISB modding/tools/check_space_docking.py."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / "native"
source = r'''
#include <assert.h>
#include <stdio.h>
#include "space/flight.h"

static SpaceMatch m;
static SpaceInput controls[SPACE_SEATS];

static void run(int ticks){
    while(ticks--)spaceStep(&m,controls);
    assert(m.winner==-1);
}
static void parked(int seat,int base,int pad){
    SpaceShip *s=m.ship+seat;
    assert(s->hp && s->mode==SPACE_PARKED && s->base==base && s->pad==pad);
    assert(spaceLength(spaceSub(s->pos,spaceWorld(base,spacePad(pad))))<.01f);
    assert(spaceDeckDir(base,sfHeading(s)).y<-.99f && !s->speed);
}
static void reset(void){
    spaceNewMatch(&m,0,1);
    m.humans=(1u<<SPACE_SEATS)-1;
    memset(controls,0,sizeof controls);
    for(int i=0;i<SPACE_SEATS;i++)parked(i,i&1,i/2);
}
static void scramble(void){
    reset();
    for(int i=0;i<SPACE_SEATS;i++)controls[i].throttle=100;
    run(1);
    for(int i=0;i<SPACE_SEATS;i++)
        assert(m.ship[i].mode==(i<12?SPACE_LAUNCHING:SPACE_PARKED));
    run(SPACE_LAUNCH_TICKS-1);
    for(int i=12;i<SPACE_SEATS;i++)parked(i,i&1,i/2);
    run(1);
    for(int i=0;i<12;i++){
        assert(spaceFlying(m.ship+i) && m.ship[i].shield==SPACE_SHIELD);
        assert(m.ship[i+12].mode==SPACE_LAUNCHING);
    }
    run(SPACE_LAUNCH_TICKS);
    for(int i=0;i<SPACE_SEATS;i++){
        SpaceShip *s=m.ship+i;
        assert(spaceFlying(s) && s->hp==100 && spaceLocal(i&1,s->pos).y<0);
        for(int j=0;j<i;j++)assert(spaceLength(spaceSub(s->pos,m.ship[j].pos))>=24);
    }
    for(int b=0;b<2;b++)for(int p=0;p<6;p++)
        assert(sbFreePad(&m,b,spacePad(p).x,1)==p);
}
static void leg(int seat,int base){
    SpaceShip *s=m.ship+seat;
    controls[seat]=(SpaceInput){.throttle=100};
    run(1+SPACE_LAUNCH_TICKS);
    assert(spaceFlying(s));
    /* Vacate the destination berth while the visitor flies straight across. */
    if(base!=seat)controls[base].throttle=100;
    for(int i=0;i<450 && spaceLocal(base,s->pos).y< -390;i++)run(1);
    assert(spaceFlying(s) && spaceLocal(base,s->pos).y>=-390);
    controls[seat]=(SpaceInput){.buttons=SPACE_USE};
    run(1);
    assert(s->mode==SPACE_LANDING && s->base==base && !s->shield && !s->lock);
    assert(sbFreePad(&m,base,0,0)==-1);
    for(int i=0;i<SPACE_LAND_TICKS;i++){
        SpaceVec from=s->pos;
        run(1);
        assert(spaceLength(spaceSub(s->pos,from))<10);
    }
    run(3);
    parked(seat,base,0);
    controls[seat].buttons=0;
    run(1);
    int hull=s->hp;
    controls[seat].buttons=SPACE_USE;
    run(4);
    assert(s->mode==SPACE_FOOT && s->hull==hull && sbAtFighter(s));
    assert(sbFreePad(&m,base,0,0)==-1);
    controls[seat].buttons=0;
    run(1);
    controls[seat].buttons=SPACE_USE;
    run(4);
    parked(seat,base,0);
    assert(s->hp>=hull && s->pilot>0);
}
/* Place airborne participants for isolated approach and weapons cases. */
static SpaceShip *inbound(int seat,int base,SpaceVec local){
    SpaceShip *s=m.ship+seat;
    s->mode=SPACE_FLYING;
    s->pos=spaceWorld(base,local);
    s->yaw=spaceInward(base);
    s->speed=4.3f;
    return s;
}
static void heldLaunch(int b,SpaceInput thrust){
    reset();
    SpaceShip *s=inbound(b,b,scV(0,-300,19));
    controls[b]=thrust;
    controls[b].buttons|=SPACE_USE;
    run(1);
    assert(s->mode==SPACE_LANDING);
    run(SPACE_LAND_TICKS+5);
    parked(b,b,0);
    assert(s->held==(SPACE_USE_HELD|SPACE_WAIT_RELEASE));
    /* A fresh tap between steps still dismounts; holding Use cannot
       bounce the pilot straight back into the cockpit. */
    controls[b].buttons|=SPACE_USE_TAP;
    run(1);
    assert(s->mode==SPACE_FOOT);
    controls[b]=thrust;
    run(1);
    controls[b].buttons|=SPACE_USE;
    run(4);
    parked(b,b,0);
    assert(s->held&SPACE_WAIT_RELEASE);
    controls[b]=(SpaceInput){0};
    run(1);
    parked(b,b,0);
    assert(!s->held);
    controls[b]=thrust;
    run(1);
    assert(s->mode==SPACE_LAUNCHING);
}
static void rejected(int b){
    const SpaceVec starts[]={{0,-430,19},{0,-180,19},{0,2100,19},{130,-100,25}};
    for(int i=0;i<4;i++){
        reset();
        SpaceShip *s=inbound(b,b,starts[i]);
        if(i==1)s->yaw=spaceInward(1-b);
        if(i==3)assert(spaceHullRay(s->pos,sfHeading(s),150,0)<150);
        assert(sbFreePad(&m,b,0,1)>=0);
        controls[b].buttons=SPACE_USE;
        run(i==0?10:1);
        assert(spaceFlying(s));
        if(!i)assert(sbLand(&m,s)>=0); /* Holding E as range closes is insufficient. */
    }
}
static void capacity(int b){
    reset();
    int guest=1-b;
    SpaceShip *s=inbound(guest,b,scV(0,-300,19));
    controls[guest].buttons=SPACE_USE;
    run(1);
    assert(spaceFlying(s) && sbApproach(s)==b && sbLand(&m,s)==-1);
    controls[guest].buttons=0;
    controls[b].throttle=100;
    run(SPACE_LAUNCH_TICKS);
    assert(sbLand(&m,s)==-1);
    run(1);
    assert(sbLand(&m,s)==0);
    controls[b].throttle=0;
    controls[guest].buttons=SPACE_USE;
    run(1);
    assert(s->mode==SPACE_LANDING && s->pad==0);
    /* Infantry may pass alongside, but cannot stand under a descending
       ship and get trapped at touchdown. Shots still cross the empty pad. */
    SpaceVec lane=spacePad(0);lane.z=0;
    assert(!sbCanStand(&m,b,lane));
    assert(sbCanStand(&m,b,spaceAdd(lane,scV(9,0,0))));
    assert(sbClear(&m,b,spaceAdd(lane,scV(-9,0,1)),spaceAdd(lane,scV(9,0,1))));
    /* A replacement has to wait even while the last berth is only reserved. */
    SpaceShip *home=m.ship+b;
    home->hp=0;home->respawn=1;home->deaths=1;
    run(SPACE_LAND_TICKS);
    parked(guest,b,0);
    assert(!sbCanStand(&m,b,lane));
    assert(!sbClear(&m,b,spaceAdd(lane,scV(-9,0,1)),spaceAdd(lane,scV(9,0,1))));
    assert(!home->hp && home->respawn==1);
    controls[guest]=(SpaceInput){.throttle=100};
    run(SPACE_LAUNCH_TICKS);
    assert(!home->hp && home->respawn==1);
    run(2);
    parked(b,b,0);
    assert(home->hp==100 && home->deaths==1 && !home->respawn);
}
static void guns(int b){
    int enemy=1-b;
    for(int part=SPACE_PORT;part<SPACE_SYSTEMS;part++){
        reset();
        SpaceVec p=spacePart(part);
        p.y=-500;
        SpaceShip *s=inbound(enemy,b,p);
        SpaceSystem *gun=&m.system[b][part];
        controls[enemy].buttons=SPACE_FIRE;
        run(1);
        assert(gun->target==enemy && gun->cooldown && m.shot[0].owner==enemy);
        assert(m.shot[1].life && m.shot[1].owner==24+b);
        for(int i=0;i<25 && gun->hp==100;i++)run(1);
        assert(gun->hp==90 && gun->hit);
        run(50);
        assert(s->hp<100 && s->plants==1 && m.tickets[b]==SPACE_RESERVES-4);
        assert(!gun->hp && !gun->cooldown && gun->target==-1);
    }
    reset();
    SpaceShip *victim=inbound(enemy,b,scV(-130,-240,25));
    victim->hp=14;
    for(int i=0;i<15 && victim->hp;i++)run(1);
    assert(!victim->hp && victim->respawn==SPACE_RESPAWN && victim->deaths==1);
    assert(m.tickets[enemy]==SPACE_RESERVES-1);
    for(int i=0;i<SPACE_SEATS;i++)assert(!m.ship[i].kills);
    run(SPACE_RESPAWN-1);
    assert(!victim->hp && victim->respawn==1);
    run(1);
    parked(enemy,enemy,0);
    assert(victim->deaths==1 && victim->hp==100);
}
static void pursuit(int b){
    int attacker=1-b+22;
    reset();
    SpaceShip *target=inbound(b,b,scV(0,-380,19));
    SpaceShip *shooter=inbound(attacker,b,scV(0,-700,19));
    controls[attacker].buttons=SPACE_MISSILE;
    run(SPACE_LOCK);
    SpaceShot *missile=NULL;
    for(int i=0;i<SPACE_SHOTS;i++)
        if(m.shot[i].life && m.shot[i].target==b)missile=&m.shot[i];
    assert(missile && missile->owner==attacker);
    controls[b].buttons=SPACE_USE;
    run(1);
    assert(target->mode==SPACE_LANDING && !missile->life);
    assert(shooter->target==-1 && !shooter->lock);
    run(SPACE_LAND_TICKS);
    parked(b,b,0);
    assert(target->hp==100);

    reset();
    inbound(b,b,scV(0,-380,19))->hp=14;
    inbound(attacker,b,scV(0,-700,19));
    controls[attacker].buttons=SPACE_FIRE;
    run(12);
    assert(!target->hp && target->deaths==1 && shooter->kills==1);
    assert(m.tickets[b]==SPACE_RESERVES-1);
}
int main(void){
    assert(spaceShipsInit());
    scramble();
    for(int b=0;b<2;b++){
        reset();
        leg(b,1-b);
        leg(b,b);
        heldLaunch(b,(SpaceInput){.throttle=100});
        heldLaunch(b,(SpaceInput){.buttons=SPACE_BOOST});
        heldLaunch(b,(SpaceInput){.throttle=100,.buttons=SPACE_BOOST});
        rejected(b);
        capacity(b);
        guns(b);
        pursuit(b);
        printf("base %d: launch, docking, recovery, guns and pursuit passed\n",b);
    }
    spaceShipsFree();
}
'''

with TemporaryDirectory() as tmp:
    exe = Path(tmp) / "docking"
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", native, "-x", "c", "-", "-lm", "-o", exe],
                   input=source, text=True, check=True)
    subprocess.run([exe], check=True, cwd=tmp)
