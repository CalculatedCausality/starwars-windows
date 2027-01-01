static void riverLevelShadows(void){
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT);
    glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glPushMatrix();
    glTranslatef(0,0,mission.floor);
    glScalef(128,128,128);
    SVec p=D_8007A7A8->at;
    lostShadow(scV(p.x/128.f,p.y/128.f,0),.91f);
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        if(!a->body || a->health<=0 || !(a->body->flags&BODY_THERE))continue;
        lostShadow(scV(a->at.x/128.f,a->at.y/128.f,0),a->spawn && a->spawn->what==8?4:.82f);
    }
    glPopMatrix();
    glPopAttrib();
}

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
    if(p->dead && D_800B6AD8==2)D_800B6AD8=5; // generic loss; 6 onwards name NPCs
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
