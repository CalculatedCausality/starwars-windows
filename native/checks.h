// Staged starts for repeatable checks of existing level geometry and actors.
enum Scenario { NORMAL, DOOR, LIFT, WATER, CRATE, PICKUP, PLATFORM, MOUSE, GUARD, AUDIO, FINISH };
static enum Scenario scenario;
static const struct {const char *option,*level;SVec at;} starts[]={
    {NULL,NULL,{0}},
    {"--test-door","FEDSHIP",{-1536,8030,-22016}},
    {"--test-lift","FEDSHIP",{-384,-6272,-26880}},
    {"--test-water","SWAMP",{10624,-17280,-26112}},
    {"--test-crate","FINAL",{4480,440,-22272}},
    {"--test-pickup","FEDSHIP",{-333,14656,-22016}},
    {"--test-platform","GARDEN",{1664,-10368,-24844}},
    {"--test-mouse","FEDSHIP",{-384,-6272,-26880}},
    {"--test-guard","GARDEN",{5787,140,-25088}},
    {"--test-audio","FEDSHIP",{-1536,8030,-22016}},
    {"--test-finish","FEDSHIP",{-1460,6272,-22016}}
};
static int doorBlocked(void){
    SVec a={-1536,8150,-22016},b={-1536,8650,-22016};
    return !!findSphereSweepHitFace(&a,&b,124,8,3,2,0);
}
static int pushed,swam,ride,chain,guarded;
static void prepareCheck(void){
    if(scenario==AUDIO){
        CHECK(device && levelBank.data && staticBank.data);
        audioProof=1;
    }
    if(scenario==DOOR)CHECK(doorBlocked());
    if(scenario==LIFT)triggerPackedMoverList(21);
    if(scenario==PLATFORM)triggerPackedMoverList(4);
    if(scenario==PICKUP)D_800B2F10->health=40;
}
static void checkStep(int frame){
    Player *p=D_8007A7A8;
    if(scenario==MOUSE || scenario==GUARD){
        static int previous=-1;
        if(p->state==STATE_SABRE_ATTACK){
            if(previous!=p->strike)printf("Mouse tick %d strike %d\n",frame,p->strike);
            if(previous>=0 && previous!=p->strike)chain++;
            previous=p->strike;
        }else previous=-1;
        static int wasBlocked;
        if(mouse.right && p->blocked && !wasBlocked)guarded=1;
        wasBlocked=p->blocked;
    }
    if(scenario==DOOR && frame==59){
        CHECK((*(u32*)D_8009A9A4&MOVER_FRAME)==45 && !doorBlocked());
        puts("Door open, passage clear");
    }
    if(scenario==FINISH && frame==5){
        extern int applyLevelScriptEffect(Actor*,u32,int,int);
        Actor a={0};a.body=p->body;
        applyLevelScriptEffect(&a,1,0,0);
        CHECK(D_800B6AD8==3);
    }
    if(scenario==CRATE && p->state==STATE_PUSH_BLOCK){
        Actor *a=D_8009A9A0->spawns[239]->actor;
        if(a && a->at.y>640)pushed=1;
    }
    if(p->state==STATE_SWIM)swam=1;
    if(scenario==LIFT && p->hero.under.thing && p->at.z>starts[LIFT].at.z+64)ride=1;
    if(scenario==PLATFORM && p->hero.under.thing && p->at.y>starts[PLATFORM].at.y+64)ride=1;
}
static void checkWorld(void){
    Player *p=D_8007A7A8;
    printf("World: pos %d %d %d ground %x owner %d water %d swim %d crates %d pushed %d hp %d\n",
        p->at.x,p->at.y,p->at.z,p->hero.under.face?*(u32*)p->hero.under.face:0,
        p->hero.under.thing,D_800B6AC8,swam,D_8007AC48,pushed,D_800B2F10->health);
    CHECK(!D_800B7818);
    if(scenario==DOOR){
        CHECK(p->hero.under.face && !(*(u32*)p->hero.under.face&0x40000));
        // Isolate the return timer: nearby actors can keep calling the door.
        for(int i=0;i<410;i++)advanceMoving();
        printf("Door frame %d\n",*(u32*)D_8009A9A4&MOVER_FRAME);
        CHECK((*(u32*)D_8009A9A4&MOVER_FRAME)==0 && doorBlocked());
    }
    if(scenario==LIFT || scenario==PLATFORM)CHECK(ride);
    if(scenario==WATER)CHECK(swam);
    if(scenario==CRATE)CHECK(pushed);
    if(scenario==PICKUP)CHECK(D_800B2F10->health>40);
    if(scenario==MOUSE)CHECK(chain==2 && !mouse.clicks);
    if(scenario==GUARD)CHECK(guarded);
    if(scenario==AUDIO){
        printf("Played blocks: music %u speech %u effects %u returned %u\n",audible[0],audible[1],audible[2],returned);
        CHECK(audible[0] && audible[1] && audible[2] && returned>120);
    }
}
