/* Reuse the selectable mission's dialogue until the other Lost levels
   migrate. No Lost movement, actors, simulation clock or rendering. */
static void riverLevelTick(Player *p,int use){
    static LostMission conversation;
    LostMission *m=&conversation;
    if(!ticks){
        *m=(LostMission){.mode=LM_RIVER};
        lostTalk(m,1490,0,0,0);
    }
    if(p->dead || p->mode!=PLAYER_PLAYS || levelFailed())return;
    m->p=(SpaceVec){p->at.x/128.f,p->at.y/128.f,(p->at.z+24576)/128.f};
    Spawn *pickup=D_8009A9A0->spawns[3];
    int had=m->rocket;
    lostBriefing(m,use);
    if(m->briefed)pickup->flags|=SPAWN_ON;
    if(!had && m->rocket && pickup->actor && pickup->actor->body)
        handlePlayerItemPickup(19,pickup->actor->body);
    lostSay(m);
}
