"""Run with nice -n 10 python3 -IB modding/tools/check_space_assault_lan.py.

One Windows probe, two Winsock endpoints. Only the host advances the match.
"""
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_space_lan import lan_probe

SOURCE = r"""
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "lan.h"
#include "flight.h"

static SpaceLan host,guest;
static SpaceMatch match,view;
static SpaceInput orders[SPACE_SEATS];
static char reason[96];
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"map %d tick %d line %d: %s: %s\n", \
    match.map,match.tick,__LINE__,#x,reason);exit(1);}}while(0)

static void snapshot(void){
    DWORD start=GetTickCount();
    REQUIRE(spaceServerPoll(&host,&match,orders,1,reason));
    REQUIRE(match.humans==3);
    do{
        REQUIRE(GetTickCount()-start<3000);
        REQUIRE(spaceClientPoll(&guest,&view,(SpaceInput){0},0,reason));
        REQUIRE(spaceServerPoll(&host,&match,orders,0,reason));
    }while(guest.seat<0 || view.tick!=match.tick || view.map!=match.map);
    REQUIRE(host.seat==0 && guest.seat==1 && match.humans==3);
    REQUIRE(!memcmp(&match,&view,sizeof match));
}

static void step(void){
    orders[0]=spaceBot(&match,0);
    SpaceInput remote=spaceBot(&view,1);
    REQUIRE(spaceClientPoll(&guest,&view,remote,1,reason));
    /* Even identical consecutive samples must arrive. Check readiness
       without consuming bytes; lan.h does all reads and decoding. */
    DWORD start=GetTickCount();
    u_long bytes=0;
    do{
        REQUIRE(GetTickCount()-start<3000);
        REQUIRE(spaceClientPoll(&guest,&view,remote,0,reason));
        REQUIRE(!ioctlsocket(host.peers[0].socket,FIONREAD,&bytes));
    }while(bytes<SL_SMALL);
    REQUIRE(spaceServerPoll(&host,&match,orders,0,reason));
    REQUIRE(match.humans==3 && !memcmp(&orders[1],&remote,sizeof remote));
    spaceStep(&match,orders);
    snapshot();
}

typedef struct {int launch,flight,landing,park,foot,armed,destroyed,escape,death;} Raid;

static void observe(Raid *r,int id,const SpaceMatch *previous){
    const SpaceShip *before=&previous->ship[id];
    const SpaceShip *s=&view.ship[id];
    int t=view.tick,enemy=1-id;
    if(!r->launch && s->mode==SPACE_LAUNCHING && s->base==id)r->launch=t;
    if(r->launch && !r->flight && spaceFlying(s))r->flight=t;
    if(r->flight && !r->landing && s->mode==SPACE_LANDING && s->base==enemy){
        REQUIRE(orders[id].buttons&SPACE_USE);
        r->landing=t;
    }
    if(r->landing && !r->park && s->mode==SPACE_PARKED && s->base==enemy)r->park=t;
    if(r->park && !r->foot && s->mode==SPACE_FOOT && s->base==enemy){
        REQUIRE(orders[id].buttons&SPACE_USE);
        r->foot=t;
    }
    if(!r->foot)return;
    for(int j=0;j<SPACE_PORT;j++){
        const SpaceSystem *q=&view.system[enemy][j];
        if(!r->armed && q->owner==id && q->charge){
            REQUIRE(orders[id].buttons&SPACE_USE);
            r->armed=t;
        }
        const SpaceSystem *old=&previous->system[enemy][j];
        if(!r->destroyed && old->owner==id && old->charge==1 && old->hp && !q->hp){
            REQUIRE(r->armed && s->plants>before->plants);
            r->destroyed=t;
        }
    }
    if(!r->destroyed)return;
    if(!r->death && !r->escape){
        if(s->deaths>before->deaths)r->death=t;
        if(before->mode==SPACE_LAUNCHING && before->base==enemy && spaceFlying(s))r->escape=t;
    }
}

static void play(void){
    Raid raids[2]={0};
    snapshot();
    REQUIRE(view.assault && !view.tick && view.winner==-1);
    for(int i=0;i<20000 && match.winner<0;i++){
        SpaceMatch before=view;
        step();
        for(int id=0;id<2;id++)observe(&raids[id],id,&before);
    }
    for(int id=0;id<2;id++){
        Raid r=raids[id];
        printf("map %d seat %d: launch %d flight %d landing %d parked %d foot %d "
               "armed %d destroyed %d escaped %d died %d; result %d at %d\n",
               view.map,id,r.launch,r.flight,r.landing,r.park,r.foot,r.armed,
               r.destroyed,r.escape,r.death,view.winner,view.tick);
        REQUIRE(r.destroyed && (r.escape || r.death));
    }
    REQUIRE(view.winner>=0 && (!view.tickets[0] || !view.tickets[1]));
}

int main(void){
    REQUIRE(spaceShipsInit());
    REQUIRE(spaceHost(&host,0,1,reason));
    REQUIRE(!strcmp(host.address,"127.0.0.1"));
    spaceNewMatch(&match,0,1);
    REQUIRE(spaceJoin(&guest,"127.0.0.1",1,reason));
    DWORD start=GetTickCount();
    while(match.humans!=3){
        REQUIRE(GetTickCount()-start<3000);
        REQUIRE(spaceClientPoll(&guest,&view,(SpaceInput){0},0,reason));
        REQUIRE(spaceServerPoll(&host,&match,orders,0,reason));
    }
    play();
    spaceNewMatch(&match,1,1);
    play();
    spaceClose(&guest);
    spaceClose(&host);
    spaceShipsFree();
    return 0;
}
"""


def main():
    with lan_probe(SOURCE) as (exe, folder, env):
        subprocess.run([exe], cwd=folder, env=env, check=True, timeout=60)
        print("Windows assault loopback passed: both maps, rematch, every snapshot matched")


if __name__ == "__main__":
    main()
