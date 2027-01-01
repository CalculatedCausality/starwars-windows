#ifndef NATIVE_LOST_ENCOUNTERS_H
#define NATIVE_LOST_ENCOUNTERS_H

static void lostStep(LostMission *m,LostInput key){
    m->tick++;
    if(m->hit)m->hit--;
    for(int i=0;i<LM_SPARKS;i++)if(m->sparks[i].size && ++m->sparks[i].age>=26)
        m->sparks[i].size=0;
    if(m->ending){
        if(!--m->ending)m->phase=lostHP(m)?LM_WON:LM_FAILED;
    }else{
        if(key.use && lostBoard(m)){
            key.jump=0;
            spaceCue(67,.18f,0,m->aboard?1:.8f);
        }
        lostMove(m,key);
        lostWeapons(m,key);
        lostEnemies(m);
        for(int i=0;i<LM_SHOTS && !m->ending;i++)
            if(m->rounds[i].life)lostAdvanceRound(m,m->rounds+i);
        if(lostHP(m) && m->aboard && m->breaks==2 && m->p.y>=161)m->ending=32;
        if(m->ending){
            m->walking=m->boost=0;
            memset(m->rounds,0,sizeof m->rounds);
        }
    }
    m->shown=hudFollow(m->shown,lostHP(m));
}
#endif
