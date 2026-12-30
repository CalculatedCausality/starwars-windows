"""Run with nice -n 10 python3 -ISB modding/tools/check_space_flight.py."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / "native"
source = r'''
#include <assert.h>
#include <stdio.h>
#include "space/flight.h"

static SpaceInput controls[SPACE_SEATS];
static SpaceMatch m;

static void duel(int map){
    spaceReset(&m,map);
    memset(controls,0,sizeof controls);
    m.humans=(1u<<SPACE_SEATS)-1;
    for(int i=2;i<SPACE_SEATS;i++)m.ship[i].hp=0;
    m.ship[0].pos=(SpaceVec){0,-140,0};
    m.ship[1].pos=(SpaceVec){0,140,0};
    m.ship[0].shield=m.ship[1].shield=0;
}
static void run(int ticks){
    while(ticks--)spaceStep(&m,controls);
}
static void pilot(void){
    duel(0);
    SpaceShip *s=m.ship;
    controls[0]=(SpaceInput){100,100,-100,0};
    run(10);
    assert(s->pos.x>0 && s->pos.z>0 && s->pos.y>-140 && s->bank>0 && s->speed<3.2f);
    controls[0]=(SpaceInput){.throttle=100};
    run(25);
    assert(s->speed>5.7f && s->bank<.02f);
    controls[0]=(SpaceInput){.buttons=SPACE_BOOST};
    run(50);
    assert(s->speed>8 && !s->energy);
    controls[0]=(SpaceInput){0};
    run(200);
    assert(s->energy==100 && fabsf(s->speed-4.3f)<.01f);
    s->pos=(SpaceVec){0,SPACE_RADIUS-1,0};
    s->yaw=s->pitch=0;
    run(20);
    assert(spaceLength(s->pos)<SPACE_RADIUS-50);
}
static void weapons(void){
    duel(0);
    SpaceShip *a=m.ship,*b=a+1;
    controls[0].buttons=SPACE_MISSILE;
    run(4);
    assert(a->lock==4);
    controls[0].buttons=0;
    run(1);
    assert(!a->lock);
    controls[0].buttons=SPACE_MISSILE;
    run(SPACE_LOCK-1);
    assert(a->target==1 && a->lock==SPACE_LOCK-1 && !a->missile && !m.shot[0].life);
    run(1);
    assert(a->missile==SPACE_RELOAD && m.shot[0].target==1);
    b->pos.x+=30;
    run(1);
    assert(m.shot[0].vel.x>0);
    run(7);
    assert(b->hp==52);
    duel(0);
    b->pos.x=22;
    controls[0].buttons=SPACE_FIRE;
    run(8);
    assert(b->hp==86);
    /* Start a longer head-on pass so eight volleys fit before crossing. */
    b->pos=(SpaceVec){0,350,0};
    for(int i=0;i<40 && b->hp;i++)run(1);
    assert(!b->hp && b->respawn==SPACE_RESPAWN && b->deaths==1 && a->kills==1);
    assert(m.tickets[1]==SPACE_LIVES-1 && m.tickets[0]==SPACE_LIVES);
    controls[0].buttons=0;
    run(SPACE_RESPAWN-1);
    assert(!b->hp && b->respawn==1);
    run(1);
    assert(b->hp==100 && b->shield==SPACE_SHIELD && b->deaths==1);
    m.shot[0]=(SpaceShot){b->pos,{0,38,0},1,0,-1};
    run(1);
    assert(b->hp==100);
    duel(0);
    for(int i=0;i<2;i++){
        m.ship[i].hp=m.tickets[i]=1;
        m.shot[i]=(SpaceShot){m.ship[i].pos,{0,38,0},1,1-i,-1};
    }
    run(1);
    assert(m.winner==2 && !m.tickets[0] && !m.tickets[1]);
    SpaceMatch end=m;
    run(10);
    assert(!memcmp(&end,&m,sizeof m));
}
static void rocks(void){
    duel(1);
    SpaceShip *a=m.ship,*b=a+1;
    SpaceRock r=spaceRocks[0];
    a->pos=spaceAdd(r.centre,(SpaceVec){0,-160,0});
    b->pos=spaceAdd(r.centre,(SpaceVec){0,160,0});
    controls[0].buttons=SPACE_FIRE|SPACE_MISSILE;
    run(10);
    assert(!a->lock && a->target==-1 && b->hp==100 && !m.shot[0].life);
    controls[0].buttons=0;
    run(18);
    assert(a->hp==70 && spaceLength(spaceSub(a->pos,r.centre))>r.radius+7);
}
static void traffic(int map){
    duel(map);
    controls[0].buttons=controls[1].buttons=SPACE_BOOST;
    for(int i=0;i<40;i++){
        run(1);
        assert(spaceLength(spaceSub(m.ship[0].pos,m.ship[1].pos))>=24);
    }
    assert(m.ship[0].pos.y>100 && m.ship[1].pos.y< -100);
    assert(m.ship[0].hp==100 && m.ship[1].hp==100);

    /* A friendly replacement arrives exactly where our next step ends. */
    duel(map);
    m.ship[1].hp=0;
    m.ship[2].deaths=m.ship[2].respawn=1;
    m.tickets[0]--;
    SpaceMatch preview=m;
    sfSpawn(&preview,2);
    m.ship[0].pos=spaceSub(preview.ship[2].pos,(SpaceVec){0,4.036f,0});
    m.ship[0].hp=1;
    run(1);
    assert(m.ship[0].hp==1 && m.ship[2].hp==100 && m.ship[2].shield==SPACE_SHIELD);
    assert(m.tickets[0]==SPACE_LIVES-1 && m.ship[2].deaths==1);
    assert(spaceLength(spaceSub(m.ship[0].pos,m.ship[2].pos))>=24);
}
static void battle(int map){
    spaceReset(&m,map);
    assert(m.ship[0].pos.y<m.ship[2].pos.y && m.ship[1].pos.y>m.ship[3].pos.y);
    SpaceMatch replay=m;
    int last=0,previous=0;
    while(m.winner==-1 && m.tick<SPACE_HZ*240){
        SpaceMatch before=m;
        spaceStep(&m,NULL);
        spaceStep(&replay,NULL);
        assert(!memcmp(&m,&replay,sizeof m));
        int lost[2]={0};
        for(int i=0;i<SPACE_SEATS;i++){
            SpaceShip *s=&m.ship[i];
            assert(spaceLength(s->pos)<=SPACE_RADIUS+.01f);
            assert(s->hp>=0 && s->hp<=100 && (!!s->hp!=!!s->respawn));
            lost[i&1]+=s->deaths;
            if(!s->hp)continue;
            if(map)for(int r=0;r<SPACE_ROCKS;r++)
                assert(spaceLength(spaceSub(s->pos,spaceRocks[r].centre))>=spaceRocks[r].radius+7);
            for(int j=0;j<i;j++)if(m.ship[j].hp){
                SpaceVec d=spaceSub(s->pos,m.ship[j].pos);
                assert(spaceLength(d)>=24);
                if(!before.ship[i].hp || !before.ship[j].hp)continue;
                /* Check the entire interval: fast jets cannot swap sides by
                   passing through one another between simulation ticks. */
                SpaceVec a=spaceSub(before.ship[i].pos,before.ship[j].pos);
                SpaceVec v=spaceSub(d,a);
                float t=fminf(1,fmaxf(0,-spaceDot(a,v)/fmaxf(.000001f,spaceDot(v,v))));
                assert(spaceLength(spaceAdd(a,spaceScale(v,t)))>=22);
            }
        }
        for(int i=0;i<2;i++)
            assert(m.tickets[i]==(lost[i]<SPACE_LIVES?SPACE_LIVES-lost[i]:0));
        int deaths=lost[0]+lost[1];
        if(!previous)assert(m.tick<SPACE_HZ*15);
        if(deaths!=previous){previous=deaths;last=m.tick;}
        assert(m.tick-last<SPACE_HZ*30);
    }
    int kills=0;
    for(int i=0;i<SPACE_SEATS;i++){
        kills+=m.ship[i].kills;
        assert(m.ship[i].kills+m.ship[i].deaths>0);
    }
    printf("map %d: %d ticks, %d:%d tickets, %d kills, winner %d\n",
           map,m.tick,m.tickets[0],m.tickets[1],kills,m.winner);
    assert((m.winner==0 || m.winner==1) && !m.tickets[1-m.winner]);
    assert(kills>=SPACE_LIVES && m.tick>SPACE_HZ*30);
}
int main(void){
    pilot();
    weapons();
    rocks();
    traffic(0);
    traffic(1);
    battle(0);
    battle(1);
}
'''

with TemporaryDirectory() as tmp:
    exe = Path(tmp) / "flight"
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", native, "-x", "c", "-", "-lm", "-o", exe],
                   input=source, text=True, check=True)
    subprocess.run([exe], check=True, cwd=tmp)
