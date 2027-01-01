/* Reuse the selectable mission's dialogue until the other Lost levels
   migrate. No Lost movement, actors, simulation clock or rendering. */
static void riverLevelTick(Player *p,int use){
    static LostMission conversation;
    LostMission *m=&conversation;
    if(!ticks){
        CHECK(D_8009A9A0->spawnCount==9 && mission.rules==2 && mission.hasFloor);
        *m=(LostMission){.mode=LM_RIVER};
        lostTalk(m,1490,0,0,0);
    }
    if(p->dead || p->mode!=PLAYER_PLAYS || levelFailed())return;
    if(m->ending){lostSay(m);return;}
    if(mission.rule[1].fired){
        lostObjectives(m);
        lostSay(m);
        return;
    }
    m->p=(SpaceVec){p->at.x/128.f,p->at.y/128.f,(p->at.z-mission.floor)/128.f};
    Spawn *pickup=D_8009A9A0->spawns[3];
    int had=m->rocket;
    lostBriefing(m,use);
    if(m->briefed)pickup->flags|=SPAWN_ON;
    Actor *launcher=pickup->actor;
    if(!had && m->rocket && launcher && launcher->body)
        handlePlayerItemPickup(19,launcher->body);
    lostSay(m);
}
