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
    {"--test-platform","GARDEN",{1664,-10368,-24832}},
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
enum { GARDEN_BRIDGE=4, FEDSHIP_HALL_Y=9150 };
static int checkFrameCount(int battle,int fight,int garden){
    if(battle)return 180;
    if(fight)return garden?330:150;
    switch(scenario){
    case AUDIO: case MOUSE: case GUARD:return 120;
    // Check the door before the guards can push the player back out of the
    // hall. checkWorld runs the full return timer with the movers alone.
    case DOOR: case LIFT: case PLATFORM:return 170;
    default:return 31;
    }
}
static void checkMoverInput(unsigned tick){
    // Backing up stops on the plate. Follow the campaign route through the
    // open door and release the stick in the hall on the far side.
    if(scenario==DOOR && tick>=60 && D_8007A7A8->at.y<FEDSHIP_HALL_Y)stickY=4096;
    // The bridge extends from underneath the fixed floor. Board and release.
    if(scenario==PLATFORM && tick<45)stickY=4096;
}
static void prepareCheck(void){
    if(scenario==AUDIO){
        CHECK(device && levelBank.data && staticBank.data);
        audioProof=1;
    }
    if(scenario==DOOR)CHECK((*(u32*)D_8009A9A4&MOVER_FRAME)==0 && doorBlocked());
    if(scenario==LIFT)triggerPackedMoverList(21);
    if(scenario==PLATFORM){
        CHECK(moverCount>=GARDEN_BRIDGE);
        u32 state=((u32*)D_8009A9A4)[GARDEN_BRIDGE-1];
        CHECK((state>>15) && !(state&(MOVER_RUNS|MOVER_FRAME|MOVER_CALLED)));
        triggerPackedMoverList(GARDEN_BRIDGE);
    }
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
    if(scenario==DOOR && frame==0){
        Face *plate=(Face*)p->hero.under.face;
        CHECK(plate && (plate->flags&FACE_BUTTON) && (plate->blocks&255)==1);
        CHECK(*(u32*)D_8009A9A4&MOVER_CALLED);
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
    if(scenario==PLATFORM && frame>=60 && frame<=110){
        static int playerY,deckY;
        u32 state=((u32*)D_8009A9A4)[GARDEN_BRIDGE-1];
        CHECK((state&MOVER_RUNS) && (state&MOVER_FRAME)==frame+1);
        // The moving deck is the first child of the bridge's root piece.
        Mover *bridge=moverFromState(state);
        u8 *root=(u8*)&bridge->head+bridge->pieces;
        u32 flags=word(root);
        CHECK(moverChildCount(flags));
        u8 *keys=root+4+((flags&PIECE_SOUNDS)?12:0)+(flags&PIECE_CORNERS);
        CHECK(p->hero.under.face && p->hero.under.thing==(int)(keys+*(u16*)keys));
        CHECK(!stickX && !stickY);
        if(frame==60){
            playerY=p->at.y;
            deckY=p->hero.under.corner.y;
        }
        int travel=p->at.y-playerY;
        CHECK(travel==p->hero.under.corner.y-deckY);
        if(frame==110){
            CHECK(travel>64 && p->at.y>starts[PLATFORM].at.y+64);
            printf("Bridge %d carried player %d units without input\n",GARDEN_BRIDGE,travel);
            ride=1;
        }
    }
}
static void checkMeleeAfterShot(Player *p){
    extern int tryBeginPlayerMeleeBlock(void);
    Body *b=p->body;
    // Final proof frame: isolate one attacker at ordinary fighting distance.
    struct {ListNode node; Body body;} attacker={.body={
        .kind=b->kind,.flags=BODY_THERE,.unk3C=1,.x=b->x,.y=b->y-240,.z=b->z
    }};
    List threats={.first=&attacker.node,.count=1};
    List *world=D_8007A094;
    D_8007A094=&threats;
    p->around=0;
    p->action=NULL;
    p->blocked=1; // State left by updatePlayerShotBlock after contact.
    CHECK(!tryBeginPlayerMeleeBlock()); // behind
    attacker.body.y=b->y+384;
    CHECK(!tryBeginPlayerMeleeBlock()); // out of reach
    attacker.body.y=b->y+240;
    CHECK(tryBeginPlayerMeleeBlock());
    D_8007A094=world;
    CHECK(b->anim2==94 && (unsigned)b->track2<4);
    AnimState *anim=b->skeleton->anim;
    AnimTrack *overlay=&anim->tracks[b->track2];
    int steps=0;
    while(!(overlay->marks&MARK_ENDED)){
        CHECK(steps<120 && p->action==updatePlayerMeleeBlock);
        p->action();
        CHECK(!p->blocked && p->action==updatePlayerMeleeBlock);
        CHECK(b->part==p->bladeBone && b->partWhat==TOUCH_DEFENCE && b->reach==64);
        updateAnimationTrackAndBlend(anim,136,b->track2,0);
        steps++;
    }
    CHECK(steps>0 && p->action==updatePlayerMeleeBlock);
    p->action();
    CHECK(!p->action && !b->part && !b->partWhat && !b->reach);
    printf("Melee guard after shot: reach 64 for %d updates, then cleared\n",steps);
}
static void checkWorld(void){
    Player *p=D_8007A7A8;
    printf("World: pos %d %d %d ground %x owner %d water %d swim %d crates %d pushed %d hp %d\n",
        p->at.x,p->at.y,p->at.z,p->hero.under.face?*(u32*)p->hero.under.face:0,
        p->hero.under.thing,D_800B6AC8,swam,D_8007AC48,pushed,D_800B2F10->health);
    CHECK(!D_800B7818);
    if(scenario==DOOR){
        CHECK(!p->dead && D_800B2F10->health>0 && p->at.y>=FEDSHIP_HALL_Y);
        CHECK(p->hero.under.face && !(*(u32*)p->hero.under.face&FACE_BUTTON));
        CHECK(!doorBlocked());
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
    if(scenario==GUARD){
        CHECK(guarded);
        checkMeleeAfterShot(p);
    }
    if(scenario==AUDIO){
        printf("Played blocks: music %u speech %u effects %u returned %u\n",audible[0],audible[1],audible[2],returned);
        CHECK(audible[0] && audible[1] && audible[2] && returned>120);
    }
}
