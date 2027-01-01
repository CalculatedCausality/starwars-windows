#ifndef NATIVE_LOST_ENCOUNTERS_H
#define NATIVE_LOST_ENCOUNTERS_H

/* Play the surviving EU voice takes in order. Reaching a later encounter
   cancels old, unspoken lines. Neither movement nor use waits for audio. */
static void lostTalk(LostMission *m,int a,int b,int c,int d){
    m->line=0;
    m->dialogue[0]=a;m->dialogue[1]=b;m->dialogue[2]=c;m->dialogue[3]=d;
    m->dialogue[4]=0;
}
static void lostSay(LostMission *m){
    if(!voices[SPEECH_BUS].clip.data && m->dialogue[m->line])
        startSpeechStream(m->dialogue[m->line++],NULL);
}
static void lostBriefing(LostMission *m,int use){
    int troops=lostByTroops(m->p);
    int captain=lostDistance(m->p,lostCaptain)<2.8f;
    if(m->rocket){
        if(use && troops)lostTalk(m,1496,0,0,0);
        return;
    }
    if(troops && !m->briefed){
        m->briefed=1;
        lostTalk(m,16,1491,m->met?17:18,m->met?1492:1493);
    }else if(troops && use && !m->dialogue[m->line]){
        lostTalk(m,1495,0,0,0);
    }
    if(!captain || m->p.z>0)return;
    if(!m->briefed){
        if(!m->met || (use && !m->dialogue[m->line] && !voices[SPEECH_BUS].clip.data))
            lostTalk(m,19,1532,1523,0);
        m->met=1;
    }else if(use || lostDistance(m->p,lostPickup)<1.25f){
        if(m->met)lostTalk(m,1531,21,1529,0);
        else lostTalk(m,19,1528,20,1529);
        m->met=m->rocket=1;
        m->swing=m->guard=0;
    }
}
static void lostObjectives(LostMission *m){
    if(m->mode==LM_SWAMP){
        if(m->p.y>152 && !m->cued){
            m->cued=1;
            lostTalk(m,1273,570,0,0);
        }
        if(!m->aboard && !m->p.z && lostDistance(m->p,lostRally)<2.6f){
            lostTalk(m,569,0,0,0);
            m->ending=48;
        }
    }else if(m->mode==LM_TANK && m->aboard && m->breaks==2 && m->p.y>=161){
        m->ending=32;
    }else if(m->mode==LM_RIVER && !m->enemy[0].hp){
        stopVoice(SPEECH_BUS);
        lostTalk(m,1497,0,0,0);
        m->ending=47;
    }
}
static void lostStep(LostMission *m,LostInput key){
    m->tick++;
    if(m->hit)m->hit--;
    for(int i=0;i<LM_SPARKS;i++)if(m->sparks[i].size && ++m->sparks[i].age>=26)
        m->sparks[i].size=0;
    if(m->ending){
        if(!--m->ending)m->phase=lostHP(m)?LM_WON:LM_FAILED;
    }else{
        int mount=m->mode==LM_SWAMP && !m->aboard && key.jump;
        if((key.use || mount) && lostBoard(m)){
            key.jump=0;
            spaceCue(m->mode==LM_SWAMP?56:67,.18f,0,m->aboard?1:.8f);
        }
        lostMove(m,key);
        if(m->mode==LM_RIVER){
            int had=m->rocket;
            lostBriefing(m,key.use);
            if(!had && m->rocket)spaceCue(0x805b,.14f,0,1);
        }
        lostWeapons(m,key);
        lostEnemies(m);
        for(int i=0;i<LM_SHOTS && !m->ending;i++)
            if(m->rounds[i].life)lostAdvanceRound(m,m->rounds+i);
        if(lostHP(m))lostObjectives(m);
        if(m->ending){
            m->walking=m->boost=0;
            memset(m->rounds,0,sizeof m->rounds);
        }
    }
    m->shown=hudFollow(m->shown,lostHP(m));
    lostSay(m);
}
#endif
