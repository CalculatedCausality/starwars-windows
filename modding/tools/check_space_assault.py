"""Run with nice -n 10 python3 -ISB modding/tools/check_space_assault.py."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / "native"
source = r'''
#include <assert.h>
#include <stdio.h>
#include "space/flight.h"
#include "space/wire.h"

/* The match consists entirely of the frame's 32-bit fields, without the
   header and seat. Don't compare padding if either layout changes. */
_Static_assert(sizeof(SpaceMatch)==SL_SIZE-8,"review match comparison");
_Static_assert(SPACE_SEATS==24,"expected two full squadrons");

static void snapshots(SpaceMatch *host){
    for(int seat=0;seat<2;seat++){
        uint8_t packet[SL_SIZE];
        SpaceMatch guest;
        int id=seat;
        assert(slFrame(packet,host,&id,0));
        id=-1;
        assert(slFrame(packet,&guest,&id,1));
        assert(id==seat && !memcmp(host,&guest,sizeof guest));
    }
}

/* Isolate navigation from the fuse clock. A defender in a full hangar
   must reach the only charged component, disarm it and board again. */
static void route(int base,int pad,int part){
    SpaceMatch m;
    spaceNewMatch(&m,0,1);
    int seat=2*pad+base;
    SpaceShip *s=m.ship+seat;
    assert(s->pad==pad);
    SpaceSystem *q=&m.system[base][part];
    q->charge=SPACE_CHARGE;
    q->owner=1-base;
    assert(sbControl(&m,seat,(SpaceInput){.buttons=SPACE_USE}));
    for(int i=0;i<60*SPACE_HZ && s->mode==SPACE_FOOT;i++){
        assert(sbCanStand(&m,base,spaceLocal(base,s->pos)));
        assert(sbControl(&m,seat,spaceBot(&m,seat)));
        m.tick++;
    }
    if(q->charge || s->mode!=SPACE_PARKED){
        SpaceVec p=spaceLocal(base,s->pos);
        fprintf(stderr,"base %d pad %d part %d: stuck %s at %.2f, %.2f\n",
                base,pad,part,q->charge?"outbound":"returning",p.x,p.y);
    }
    assert(!q->charge && q->owner==-1 && s->mode==SPACE_PARKED && s->pad==pad);
}

/* A pilot who takes a few seconds to launch should have a chance to
   intervene before the first raider has finished off the home ship.
   Use the normal host simulation and the same controls as the tour. */
static void scramble(int map,int seat){
    SpaceMatch m;
    spaceNewMatch(&m,map,1);
    m.humans=1u<<seat;
    SpaceInput input[SPACE_SEATS]={{0}};
    int landed=0,armed=0,underAttack=0;
    for(int tick=0;tick<180*SPACE_HZ && m.winner<0;tick++){
        if(tick>=5*SPACE_HZ)input[seat]=spaceBot(&m,seat);
        spaceStep(&m,input);
        const SpaceShip *p=m.ship+seat;
        if(p->hp && p->mode==SPACE_FOOT && p->base!=seat)landed=1;
        for(int i=0;i<SPACE_PORT;i++){
            const SpaceSystem *q=&m.system[1-seat][i];
            if(q->charge && q->owner==seat && !m.breach[seat])armed=1;
            if(m.system[seat][i].charge)underAttack=1;
        }
    }
    assert(m.winner>=0 && landed && armed && underAttack);
    printf("map %d seat %d: delayed launch, sabotage before home breach; result %d at %d\n",
           map,seat,m.winner,m.tick);
}

static void raid(int map){
    SpaceMatch m,replay;
    spaceNewMatch(&m,map,1);
    spaceNewMatch(&replay,map,1);
    m.humans=replay.humans=3;
    SpaceInput inputs[SPACE_SEATS]={{0}},received[SPACE_SEATS]={{0}};
    unsigned launched=0,down=0,returned=0;
    int landed=0,walked=0,kills=0,respawns=0,escaped=0;
    int planted[2]={0},lost[2]={0};
    snapshots(&m);
    for(int step=0;step<25000 && m.winner==-1;step++){
        SpaceMatch old=m;
        for(int i=0;i<2;i++){
            SpaceInput in=inputs[i]=spaceBot(&m,i);
            uint8_t packet[SL_SMALL];
            slHeader(packet,SL_INPUT);
            packet[4]=100+in.turn;
            packet[5]=100+in.climb;
            packet[6]=100+in.throttle;
            packet[7]=in.buttons;
            assert(slControls(packet,received+i));
        }
        spaceStep(&m,inputs);
        spaceStep(&replay,received);
        assert(!memcmp(&m,&replay,sizeof m));
        assert(m.tick==step+1 && m.map==map && m.assault && m.humans==3);
        if(!(m.tick%30) || m.winner!=-1)snapshots(&m);

        int boarding=0;
        for(int i=0;i<SPACE_SEATS;i++){
            SpaceShip *s=m.ship+i;
            if(s->hp && s->mode==SPACE_FOOT && s->base!=(i&1))boarding=1;
        }
        for(int i=0;i<SPACE_SEATS;i++){
            SpaceShip *s=m.ship+i,*was=old.ship+i;
            unsigned bit=1u<<i;
            int team=i&1;
            if(was->mode==SPACE_LAUNCHING && spaceFlying(s)){
                assert(spaceLocal(s->base,s->pos).y<0);
                if(s->base==team)launched|=bit;
                else if((returned&bit) && m.breach[s->base])escaped|=1<<team;
            }
            if(i<2 && s->base!=team && s->hp){
                if(was->mode==SPACE_LANDING && s->mode==SPACE_PARKED)landed|=bit;
                if((landed&bit) && was->mode==SPACE_FOOT && s->mode==SPACE_FOOT &&
                   sbRange(was->pos,s->pos)>0 && !sbAtFighter(s))walked|=bit;
            }
            if(was->mode==SPACE_FOOT && was->hp && s->mode==SPACE_PARKED &&
               s->base!=team && m.breach[s->base])returned|=bit;
            if(!s->hp) returned&=~bit;
            if(!boarding)continue;
            if(spaceFlying(was) && s->kills>was->kills)kills++;
            if(spaceFlying(was) && !s->hp){
                assert(s->respawn && s->deaths==was->deaths+1);
                down|=bit;
            }
            if((down&bit) && !was->hp && s->hp){
                assert(s->mode==SPACE_PARKED && s->base==team && !s->respawn);
                down&=~bit;
                respawns++;
            }
        }
        for(int b=0;b<2;b++){
            for(int j=0;j<SPACE_PORT;j++){
                SpaceSystem *q=m.system[b]+j,*prev=old.system[b]+j;
                if(q->charge && !prev->charge){
                    assert((unsigned)q->owner<SPACE_SEATS && (q->owner&1)!=b);
                    SpaceShip *s=m.ship+q->owner;
                    assert(s->mode==SPACE_FOOT && s->base==b && sbAtSystem(s)==j);
                    planted[b]|=1<<j;
                }
                if(prev->charge==1 && !q->hp){
                    assert(planted[b]&(1<<j));
                    assert(!q->charge && m.tickets[b]<old.tickets[b]);
                    assert(m.ship[prev->owner].plants>old.ship[prev->owner].plants);
                    lost[b]|=1<<j;
                }
            }
            if(m.breach[b]){
                for(int j=0;j<SPACE_PORT;j++)assert(!m.system[b][j].hp);
                assert(m.breach[b]==(old.breach[b]?old.breach[b]-1:SPACE_EVAC));
            }
        }
        if(m.winner!=-1){
            assert(m.winner==0 || m.winner==1);
            int loser=1-m.winner;
            assert(old.breach[loser]==1 && !m.breach[loser]);
            assert(old.tickets[loser]>0 && !m.tickets[loser] && m.tickets[m.winner]>0);
            assert(lost[loser]==(1<<SPACE_PORT)-1);
        }
    }
    assert(m.winner!=-1 && launched==(1u<<SPACE_SEATS)-1);
    assert(landed==3 && walked==3 && kills && respawns);
    assert(lost[0] && lost[1] && (escaped&(1<<m.winner)));
    printf("map %d: %d kills and %d respawns during boarding; team %d won "
           "by evacuation at %d; replay and both seats passed\n",
           map,kills,respawns,m.winner,m.tick);
}

int main(void){
    assert(spaceShipsInit());
    for(int map=0;map<2;map++){
        raid(map);
        for(int seat=0;seat<2;seat++)scramble(map,seat);
    }
    for(int b=0;b<2;b++)for(int p=0;p<SPACE_PADS;p++)
        for(int j=0;j<SPACE_PORT;j++)route(b,p,j);
    puts("All pad-to-objective round trips passed on both decks");
    spaceShipsFree();
}
'''

with TemporaryDirectory() as tmp:
    exe = Path(tmp) / "assault"
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", native, "-x", "c", "-", "-lm", "-o", exe],
                   input=source, text=True, check=True)
    subprocess.run([exe], check=True, cwd=tmp)
