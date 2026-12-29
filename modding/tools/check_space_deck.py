"""Run with nice -n 10 python3 -ISB modding/tools/check_space_deck.py."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / "native"
source = r'''
#include <assert.h>
#include <stdio.h>
#include "space/flight.h"

static SpaceMatch m;
static SpaceInput in[SPACE_SEATS];

static void reset(void){
    spaceNewMatch(&m,0,1);
    m.humans=(1u<<SPACE_SEATS)-1;
    memset(in,0,sizeof in);
    memset(m.guard,0,sizeof m.guard);
    for(int i=0;i<SPACE_SEATS;i++)m.ship[i].hp=m.ship[i].respawn=0;
}
static void run(int ticks){
    for(int i=0;i<ticks;i++)spaceStep(&m,in);
}
static SpaceShip *foot(int seat,int base,float x,float y){
    SpaceShip *s=&m.ship[seat];
    s->base=base;
    s->pad=seat;
    s->mode=SPACE_FOOT;
    s->hp=100;
    s->pos=spaceWorld(base,(SpaceVec){x,y,0});
    s->yaw=spaceInward(base);
    return s;
}

/* Fire at an opponent across the obstruction, then sprint into it. */
static void barrier(int base,float x,float from,float to,float edge){
    reset();
    int enemy=1-base;
    SpaceShip *a=foot(enemy,base,x,from),*b=foot(base,base,x,to);
    in[enemy].buttons=SPACE_FIRE;
    run(1);
    assert(a->laser && b->hp==100);
    assert(fabsf(spaceLocal(base,a->beam).y-edge)<.01f);
    in[enemy]=(SpaceInput){.throttle=100,.buttons=SPACE_BOOST};
    run(80);
    float y=spaceLocal(base,a->pos).y;
    assert(y>edge-1.1f && y<=edge-.59f && a->speed<.001f);
}
static void combat(int base){
    barrier(base,20,103,125,114);
    barrier(base,-25,124,143,134);
    barrier(base,0,141,155,147);
    barrier(base,-13,60,90,67); /* Fighter left behind on pad zero. */
    reset();
    int enemy=1-base;
    SpaceShip *a=foot(enemy,base,0,106),*b=foot(base,base,0,126);
    in[enemy].buttons=SPACE_FIRE;
    run(1);
    assert(b->hp==78);
    run(19);
    assert(b->hp==12);
    run(1);
    /* Both seat orders must get the entire three seconds from the fatal hit. */
    assert(!b->hp && b->deaths==1 && b->respawn==SPACE_RESPAWN && a->kills==1);
    assert(m.tickets[base]==SPACE_RESERVES-1 && m.tickets[enemy]==SPACE_RESERVES);
    in[enemy]=(SpaceInput){.throttle=100,.buttons=SPACE_BOOST};
    run(SPACE_RESPAWN-1);
    assert(!b->hp && b->respawn==1);
    run(1);
    assert(b->hp==100 && b->mode==SPACE_PARKED && !b->respawn && b->deaths==1);
    run(100-SPACE_RESPAWN);
    float y=spaceLocal(base,a->pos).y;
    assert(y>145.9f && y<147); /* Through both doors, stopped by baffle. */
    in[enemy]=(SpaceInput){.buttons=SPACE_RIGHT|SPACE_BOOST};
    run(24);
    in[enemy]=(SpaceInput){.throttle=100};
    run(65);
    assert(spaceLocal(base,a->pos).y>164);
}
static void guards(int base){
    reset();
    int enemy=1-base;
    SpaceShip *a=foot(enemy,base,0,100),*b=foot(base,base,-20,100);
    SpaceGuard *g=m.guard[base];
    for(int j=0;j<SPACE_GUARDS;j++)g[j].hp=100;
    run(1);
    assert(a->hp==86 && b->hp==100);
    assert(g[0].cooldown && g[1].cooldown && !g[2].cooldown && !g[3].cooldown);
    run(44);
    assert(a->hp==86);
    run(1);
    assert(a->hp==72);

    for(int powered=0;powered<=1;powered++){
        reset();
        m.system[base][SPACE_REACTOR].hp=100*powered;
        g->hp=100;
        a=foot(enemy,base,-22,94);
        in[enemy].buttons=SPACE_FIRE;
        run(10);
        assert(g->hp==30 && a->hp==93);
        run(1);
        assert(!g->hp && g->respawn>0);
        in[enemy].buttons=0;
        run(SPACE_GUARD_WAIT-2);
        assert(!g->hp && g->respawn==1);
        run(1);
        assert(g->hp==100*powered && !g->respawn);
        run(1);
        assert(a->hp==(powered?86:93));
    }
}
static void charges(int base){
    reset();
    int enemy=1-base;
    SpaceShip *a=foot(enemy,base,0,161),*b=foot(base,base,5,166);
    SpaceShip *far=foot(base+2,base,-11,166);
    SpaceSystem *q=&m.system[base][SPACE_REACTOR];
    in[enemy].buttons=SPACE_USE;
    run(SPACE_CHARGE-1);
    assert(q->owner==enemy && q->charge==1);
    in[base].buttons=SPACE_USE;
    run(1);
    assert(q->owner==-1 && !q->charge && q->hp==100);
    in[base].buttons=0;
    run(SPACE_CHARGE);
    assert(!q->charge && !a->plants && m.tickets[base]==SPACE_RESERVES);
    in[enemy].buttons=0;
    run(1);
    in[enemy].buttons=SPACE_USE;
    run(SPACE_CHARGE-1);
    assert(q->charge==1 && q->hp==100 && a->hp==100 && b->hp==100);
    run(1);
    assert(!q->hp && !q->charge && q->owner==-1 && a->plants==1);
    assert(a->hp==55 && b->hp==55 && far->hp==100);
    assert(m.tickets[base]==SPACE_RESERVES-12 && !m.breach[base]);
}
static void sabotage(int base){
    reset();
    int enemy=1-base;
    SpaceShip *a=foot(enemy,base,38,142);
    SpaceSystem *q=&m.system[base][SPACE_MAGAZINE];
    in[enemy].buttons=SPACE_FIRE;
    run(11);
    assert(q->hp==100);
    a->pos=spaceWorld(base,(SpaceVec){38,153,0});
    run(5);
    assert(q->hp==96);
    run(119);
    assert(q->hp==4 && !a->plants);
    run(6);
    assert(!q->hp && a->plants==1 && a->hp==100);
    assert(m.tickets[base]==SPACE_RESERVES-12);
}
static void reboard(int base){
    reset();
    int enemy=1-base;
    SpaceShip *s=m.ship+enemy;
    s->base=base;
    s->pos=spaceWorld(base,spacePad(s->pad));
    s->hp=61;
    in[enemy].buttons=SPACE_USE;
    run(2);
    assert(s->mode==SPACE_FOOT && s->hull==61 && s->hp==100);
    in[enemy]=(SpaceInput){.throttle=100};
    run(28);
    m.guard[base][0].hp=100;
    in[enemy]=(SpaceInput){.buttons=SPACE_USE};
    run(1);
    assert(s->mode==SPACE_FOOT && s->hp==93);
    in[enemy]=(SpaceInput){.throttle=-100};
    run(28);
    in[enemy]=(SpaceInput){.buttons=SPACE_USE};
    run(3);
    assert(s->mode==SPACE_PARKED && s->hp==61 && s->pilot==93);
    in[enemy].buttons=0;
    run(1);
    in[enemy].buttons=SPACE_USE;
    run(1);
    assert(s->mode==SPACE_FOOT && s->hp==93 && s->hull==61);
}
static void systems(int base){
    SpaceShip *s=&m.ship[base],*target=&m.ship[1-base];
    for(int on=0;on<=1;on++){
        reset();
        m.system[base][SPACE_SCREEN].hp=100*on;
        s->hp=100;
        in[base].throttle=100;
        run(1+SPACE_LAUNCH_TICKS);
        assert(spaceFlying(s) && s->shield==on*SPACE_SHIELD);

        reset();
        m.system[base][SPACE_REACTOR].hp=100*on;
        s->hp=s->energy=50;
        run(2);
        assert(s->hp==50+2*on && s->energy==50+2*on);

        reset();
        m.system[base][SPACE_MAGAZINE].hp=100*on;
        m.system[base][SPACE_REACTOR].hp=100*(1-on);
        s->mode=target->mode=SPACE_FLYING;
        s->hp=target->hp=100;
        s->energy=50;
        s->pos=(SpaceVec){0,-200,0};
        target->pos=(SpaceVec){0,200,0};
        s->yaw=target->yaw=0;
        in[base].buttons=SPACE_MISSILE;
        run(SPACE_LOCK-1);
        assert(s->target==1-base && s->lock==on*(SPACE_LOCK-1));
        run(1);
        assert(s->energy==50+(1-on)*(SPACE_LOCK/2));
        assert(s->missile==on*SPACE_RELOAD && !!m.shot[0].life==on);
        if(on)assert(m.shot[0].target==1-base && m.shot[0].owner==base);
    }
}
static void evacuation(int base,int both){
    reset();
    for(int team=0;team<2;team++)if(team==base || both){
        for(int j=0;j<SPACE_PORT;j++){
            int seat=2*j+1-team;
            foot(seat,team,spacePart(j).x,161);
            in[seat].buttons=SPACE_USE;
        }
    }
    run(SPACE_CHARGE-1);
    assert(!m.breach[0] && !m.breach[1]);
    run(1);
    for(int team=0;team<2;team++){
        int breached=team==base || both;
        assert(m.tickets[team]==SPACE_RESERVES-36*breached);
        assert(m.breach[team]==20*SPACE_HZ*breached);
    }
    run(20*SPACE_HZ-1);
    assert(m.winner==-1 && m.breach[base]==1 && m.tickets[base]>0);
    run(1);
    assert(m.winner==(both?2:1-base) && !m.tickets[base]);
    assert(m.tickets[1-base]==(both?0:SPACE_RESERVES));
}
int main(void){
    assert(spaceShipsInit());
    for(int base=0;base<2;base++){
        combat(base);
        guards(base);
        charges(base);
        sabotage(base);
        reboard(base);
        systems(base);
        evacuation(base,0);
    }
    evacuation(0,1);
    spaceShipsFree();
    puts("Both decks: cover, combat, guards, sabotage, reboarding, systems and evacuation passed");
}
'''

with TemporaryDirectory() as tmp:
    exe = Path(tmp) / "deck"
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", native, "-x", "c", "-", "-lm", "-o", exe],
                   input=source, text=True, check=True)
    subprocess.run([exe], check=True, cwd=tmp)
