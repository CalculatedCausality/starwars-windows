// Expanded campaign child only. Keep BATTLE's original spawn numbers and
// mover states; the crews take their orders from the runner on the field.
enum { PLAINS_SOUTH, PLAINS_NORTH, PLAINS_CARRIER };

static void plainsStart(void){
    Level *l=D_8009A9A0;
    CHECK(battlefield==1 && l->spawnCount==271);
    CHECK(!mission.on);
    mission.on=1;
    mission.groups=3;
    mission.group[PLAINS_SOUTH]=(MissionGroup){.name="southTank",.count=1,.ids={259}};
    mission.group[PLAINS_NORTH]=(MissionGroup){.name="northTank",.count=1,.ids={260}};
    mission.group[PLAINS_CARRIER]=(MissionGroup){.name="carrier",.count=1,.ids={17}};
    for(int i=0;i<mission.groups;i++){
        MissionGroup *g=mission.group+i;
        const Spawn *s=l->spawns[g->ids[0]];
        int carrier=i==PLAINS_CARRIER;
        CHECK(s && (s->flags&1) && s->unk6>0 && s->kind<l->unk18 && l->unk1C[s->kind]);
        const BodyKind *kind=l->unk1C[s->kind];
        CHECK(s->what==(carrier?2:8) && s->script==(carrier?5:15) &&
              s->wayCount==(carrier?2:1) &&
              !_stricmp(kind->name,carrier?"mtt.baf":"tank.baf"));
        g->woken=1;
        g->order=ORDER_PENDING;
    }
    puts("Plains: 271 spawns, tanks 259 260, carrier 17");
}

static void plainsSignal(int index){
    mission.nextOrder=index;
    missionDo(&(MissionAction){.type=DO_BOMBARD,.index=index});
}

static void plainsTick(Player *p){
    // launcherTick places the four slings on tick zero. The outer pair
    // fires normally; the inner pair starts drawn, ready for the runner.
    if(!ticks || mission.actions)return;
    int playing=p->mode==PLAYER_PLAYS && !p->dead && !D_800B84F4.on && !levelFailed();
    for(int i=PLAINS_SOUTH;i<=PLAINS_NORTH;i++){
        if(mission.group[i].order==ORDER_MARKED)continue;
        FieldSling *s=slings+2*i;
        float dx=p->at.x-s->base.x,dy=p->at.y-s->base.y;
        if(playing && !fieldAboard() && fabsf(p->at.z-s->base.z)<320 && dx*dx+dy*dy<520*520){
            plainsSignal(i);
            s->wait=4; // aim now, then play the normal release and reload
        }else s->wait=5;
    }
    if(!playing || mission.group[PLAINS_SOUTH].order!=ORDER_MARKED ||
       mission.group[PLAINS_NORTH].order!=ORDER_MARKED)return;
    if(mission.group[PLAINS_CARRIER].order!=ORDER_MARKED){
        // The nearest rocks flank the aisle at y offsets -736 and +800.
        if(fieldAboard() || p->at.x<-3400 || p->at.x>-2920 || abs(p->at.y+10240)>580 ||
           abs(p->at.z+24576)>=320)return;
        plainsSignal(PLAINS_CARRIER);
    }
    for(int i=0;i<mission.groups;i++)
        if(!missionMet(&(MissionCondition){.type=WHEN_DEAD,.index=i},p))return;

    // Leave the last breakup in view. missionTick runs the normal guarded
    // win action after contacts, even if the last hit came from the player.
    printf("Plains %u: both tanks and carrier destroyed\n",ticks);
    mission.shake=12;
    mission.action[0]=(MissionAction){.type=DO_WIN,.due=(int64_t)ticks+36};
    mission.actions=1;
}
