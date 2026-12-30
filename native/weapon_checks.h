// The Expanded reinforcement at 193 stands between spawn 10 and its
// usual test position. Face that reinforcement directly for the scatter test.
static int weaponEncounter(int slot){
    return slot==9?4:slot==WEAPON_SCATTER?193:10;
}
static int weaponPlayer(int slot){
    // Use the character whose actual model includes the weapon. For a
    // missing bone findBodyBoneByKind returns the root, which can still fire.
    if(slot==9)return QUEEN;
    if(slot==6 || slot==7 || slot==10 || slot==11)return PANAKA;
    return OBI_WAN;
}
static void checkWeaponPicture(int slot,int flight){
    Player *p=D_8007A7A8;
    float a=p->around/651.89865f,x=-sinf(a),y=cosf(a);
    float along=flight?-130:174,side=flight?335:250,front=flight?140:45;
    int height=flight?194:163,aim=116;
    if(flight && slot==WEAPON_SCATTER){along=-220;side=260;height=355;}
    if(flight==2){along=250;side=410;front=445;height=232;aim=192;}
    CameraView view={{p->at.x+along*x+side*y,p->at.y+along*y-side*x,p->at.z+height},
        atan2f((front-along)*x-side*y,(front-along)*y+side*x),
        atan2f(aim-height,hypotf(front-along,side))};
    unsigned before=fingerprint((u8*)terrainDraw.color,fixedVertices*sizeof *terrainDraw.color);
    drawFrame(1280,720,0,0,&view);
    CHECK(!weaponLight.changed && before==fingerprint((u8*)terrainDraw.color,fixedVertices*sizeof *terrainDraw.color));
    char path[64];
    snprintf(path,sizeof path,"native/build/weapon-%d-%s.bmp",slot,flight==2?"powered":flight?"fire":"held");
    captureTo(path,1280,720);
    CHECK(glGetError()==GL_NO_ERROR);
}
static void checkMissileTrail(void){
    // The close-range encounter can end before ignition. Fire a second
    // missile above the target, with the same heading and full flight logic.
    CHECK(fxMissile.count==20);
    for(int i=0;i<20;i++)CHECK((fxMissile.faces[i]>>31)==(i>=16));
    Player *p=D_8007A7A8;
    SVec at=p->at;
    at.z+=192;
    D_800B7790=&bolts;
    Shot *s=fireShot(SHOT_MISSILE,&at,0,p->around,BODY_PLAYER);
    CHECK(s && s->kind==SHOT_MISSILE_2);
    for(int t=1;t<=22;t++){
        D_800B7780=D_800B6B94=136+((ticks%15)*8%15>=7);
        updateShotFlight();
        CHECK(D_800B6DDC==s);
        trackShots();
        MissileSmoke *batch=missileSmoke+ticks%SMOKE_FRAMES;
        CHECK(!!(s->flags&SHOT_ACTS)==(t<15));
        if(t<15)CHECK(!batch->count || batch->born!=ticks);
        else{
            CHECK(batch->born==ticks && batch->count==3);
            CHECK(batch->points[0].x==(t==15?s->at.x:s->body->lastX));
        }
        ticks++;
    }
    checkWeaponPicture(4,2);
    destroyShot(s);
    puts("Weapon 4: EU missile mesh, ignition at tick 15 and powered flight passed");
}
static void checkWeaponModel(int slot){
    Player *p=D_8007A7A8;
    Body *body=p->body;
    Model *model=&body->kind->model;
    int kind=D_8007A258[slot].bone,i=findBodyBoneByKind(body,kind);
    SVec at;
    CHECK(p->weapon==slot && D_800B2F10->weapon==slot && D_8007AB04[slot] && D_800B8600>0);
    CHECK(i>0 && movementBone(body,kind,&at));
    ModelBone b=model->bones[i];
    CHECK(b.unk4==p->handBone && model->parts[b.part].faces>0);
    printf("Held %s bone %d kind %d part %d faces %d at %d,%d,%d\n",
           body->kind->name,i,kind,b.part,model->parts[b.part].faces,at.x,at.y,at.z);
}
static void weaponInput(int actions){
    noticeTick();
    D_80086374=D_80086814&~actions;D_80086814=actions;
    D_800B7780=D_800B6B94=136+((ticks%15)*8%15>=7);
    D_8009A9A0->time+=D_800B7780;
    animateTerrain();
    D_800B7790=&controls;
    updatePlayerProcess();
}
static void checkWeaponSwitch(int action,int expected){
    for(int t=0;t<30;t++){
        weaponInput(t?0:action);
        poses(D_800B7780);
        statusTick(D_800B7780);
        ticks++;
    }
    CHECK(!D_8007A7A8->action && D_8007A7A8->weapon==expected && D_800B2F10->weapon==expected);
}
static void checkScatterReplay(void){
    CHECK(!ticks && !inputs && !initialCarry.level);
    InputFrame frame={.combo=COMBO_ATTACK};
    inputs=&frame;
    restoring=1;
    startScatterAmmo();
    nativeScatterRefill();
    CHECK(!D_800B2F10->ammo[WEAPON_SCATTER]);
    restoring=0;
    recording=1;
    startScatterAmmo();
    CHECK(frame.combo==(COMBO_ATTACK|COMBO_SCATTER));
    recording=0;
    restoring=1;
    D_800B2F10->ammo[WEAPON_SCATTER]=0;
    startScatterAmmo();
    CHECK(D_800B2F10->ammo[WEAPON_SCATTER]==12);
    nativeScatterRefill();
    CHECK(D_800B2F10->ammo[WEAPON_SCATTER]==18);
    restoring=0;
    inputs=NULL;
    for(int i=0;i<4;i++)D_800B8630[i].ammo[WEAPON_SCATTER]=0;
}
static void checkWeapons(int slot){
    extern void handlePlayerItemPickup(int,Body*);
    // EU pickup counts (9 is starting stock), projectile, auto-aim mode,
    // counted hits and final droid health. Splash and shock can hurt without
    // counting as direct hits. Slot 8 is the Expanded scatter blaster.
    static const struct {int stock,shot,aim,hits,hp;} cases[]={
        [2]={250,0,2,1,4}, [3]={500,7,1,1,1}, [4]={5,23,1,1,-8},
        [5]={1,10,0,0,-18}, [6]={4,12,0,1,0}, [7]={5,5,0,0,-18},
        [8]={12,7,1,2,1}, [9]={1,14,1,0,0}, [10]={300,20,2,1,4}, [11]={100,19,1,1,1}
    };
    int scatter=slot==WEAPON_SCATTER;
    CHECK(slot>=2 && slot<=11 && scatter==scatterEnabled);
    CHECK(!recording && !restoring && discImage && !device && !getenv("TPM_ROUTE_SAFE"));
    CHECK(target==D_8009A9A0->spawns[weaponEncounter(slot)]);
    if(scatter)checkScatterReplay();
    for(int i=0;i<4;i++){advanceMoving();runTick(0,0,0);audioTick();}
    Player *p=D_8007A7A8;
    Actor *a=target->actor;
    CHECK(a && a->body && a->what==2 && a->health==(slot==9?6:7));
    CHECK(p->who==weaponPlayer(slot) && p->mode==PLAYER_PLAYS && !p->weapon && !p->action && !D_800B6DDC);
    // Let the level name fade before framing a close-up of the hand.
    while(notices.titleLeft)noticeTick();
    CHECK(!D_800B88A0[0] && !D_800B88A0[1] && D_8007A258[slot].aims==cases[slot].aim);
    CHECK(D_8007A258[slot].shot==cases[slot].shot);
    // object1.c fireShot defaults unsupported kind 20 to a standard bolt.
    int projectile=slot==10?0:cases[slot].shot;
    int hp=a->health,stock=cases[slot].stock;
    Body item={0};
    CHECK(D_800B2F10->ammo[WEAPON_SCATTER]==(scatter?12:0));
    if(scatter){
        CHECK(D_8007AB04[slot] && p->who==OBI_WAN);
    }else if(slot==9){
        CHECK(p->who==QUEEN && D_800B2F10->first==9);
    }else{
        CHECK(D_800B2F10->ammo[slot]==(slot==10?200:0));
        handlePlayerItemPickup(15+slot,&item);
        CHECK(item.flags&BODY_TAKEN);
        handlePlayerItemPickup(15+slot,&item); // repeated contact cannot refill
    }
    CHECK(D_800B2F10->ammo[slot]==stock);
    if(!scatter)CHECK(!D_800B2F10->ammo[WEAPON_SCATTER]);

    // Keep the actors stationary after spawn so no AI fire or scripts
    // influence damage. Follow runTick's simulation order and animation clock.
    int launched=0,moved=0,aimed=0,shocked=0,lit=0;
    unsigned effects=0,sounding=0;
    SVec muzzle={0};
    for(int t=0;t<180;t++){
        int actions=t==30?ACTION_ATTACK:0;
        if(!t)actions=scatter?scatterAction(BUTTON_SCATTER):slot==9?ACTION_LAST_WEAPON:0;
        if(t==30){
            CHECK(!p->action && !p->wait);
            checkWeaponModel(slot);
            checkWeaponPicture(slot,0);
            effects=startsAudio[FX_BUS];sounding=audible[FX_BUS];
        }
        unsigned before=startsAudio[FX_BUS];
        weaponInput(actions);
        if(t==30){
            CHECK(p->action==updatePlayerWeaponFire);
            CHECK(p->aimTime==(cases[slot].aim?4096:0));
        }
        if(p->aim<0)aimed=1;
        int count=0,heading=0;
        for(Shot *s=D_800B6DDC;s;s=s->next){
            if(s->kind!=projectile)continue; // flash or blast
            if(scatter && (!launched || launched==t)){
                CHECK(s->body->side==BODY_PLAYER && s->scatter && s->lives<=2048);
                if(count)CHECK(((heading-s->body->angles.y)&4095)==72);
                heading=s->body->angles.y;
                count++;
            }
            if(!launched){
                CHECK(s->body->side==BODY_PLAYER);
                CHECK(t>30 && p->wait>0 && D_800B88A0[0]==1);
                muzzle=s->at;
                launched=t;
            }else if(t>launched && s->at.x!=muzzle.x)moved=1;
        }
        if(launched && launched==t){
            if(scatter)CHECK(count==5 && startsAudio[FX_BUS]==before+1);
            if(D_80079354[projectile].sound>=0)CHECK(startsAudio[FX_BUS]>before);
        }
        CHECK(D_800B2F10->ammo[slot]==stock-(launched && slot!=9));
        if(!launched)CHECK(a->health==hp);
        D_800B7790=&bolts;
        updateShotFlight();
        trackShots();
        poses(D_800B7780);
        processBodyContacts();
        dispatchShotFrameEvents();
        tickShocks(D_800B7780);
        statusTick(D_800B7780);
        mixAudio(offlineMix[0]);mixAudio(offlineMix[1]);
        if(isBodyShocked(a->body))shocked=1;
        ticks++;
        if(launched && !lit && weaponLight.count){
            applyWeaponLights(terrainDraw.color);
            lit=!!weaponLight.changed;
            restoreWeaponLights(terrainDraw.color);
        }
        if(launched && t==launched+(slot>=4 && slot<=7?4:slot==9?0:1))
            checkWeaponPicture(slot,1);
    }
    printf("Weapon %d: ammo %d->%d aim %d shot %d->%d at %d hits %d shock %d hp %d->%d equipped %d\n",
           slot,stock,D_800B2F10->ammo[slot],cases[slot].aim,cases[slot].shot,
            projectile,launched,D_800B88A0[1],shocked,hp,a->health,p->weapon);
    printf("Weapon FX starts %u audible %u terrain lit %d\n",
           startsAudio[FX_BUS]-effects,audible[FX_BUS]-sounding,lit);
    CHECK(startsAudio[FX_BUS]>effects && audible[FX_BUS]>sounding);
    if(D_80079354[projectile].flags&(SHOT_LIGHT|SHOT_GLOWS|SHOT_GLOWS_2))CHECK(lit);
    CHECK(!D_800B7818 && launched && moved && aimed==!!cases[slot].aim);
    CHECK(D_800B88A0[0]==1 && D_800B88A0[1]==cases[slot].hits);
    CHECK(a->health==cases[slot].hp && p->weapon==(slot==5?0:slot));
    CHECK(shocked==(slot==6 || slot==9));
    if(scatter){
        CHECK(!D_800B6DDC);
        handlePlayerItemPickup(17,&item);
        handlePlayerItemPickup(17,&item);
        CHECK(D_800B2F10->ammo[2]==250 && D_800B2F10->ammo[slot]==17);
        Body repeat={0};
        handlePlayerItemPickup(18,&repeat);
        CHECK(D_800B2F10->ammo[3]==500 && D_800B2F10->ammo[slot]==23);
        checkWeaponSwitch(ACTION_NEXT_WEAPON,0);
        checkWeaponSwitch(ACTION_LAST_WEAPON,3);
        checkWeaponSwitch(scatterAction(BUTTON_SCATTER),WEAPON_SCATTER);
        checkWeaponSwitch(ACTION_LAST_WEAPON,3);
        checkWeaponSwitch(ACTION_NEXT_WEAPON,0);
        D_800B2F10->ammo[slot]=1;
        checkWeaponSwitch(scatterAction(BUTTON_SCATTER),slot);
        checkWeaponSwitch(ACTION_ATTACK,0);
        CHECK(!D_800B2F10->ammo[slot] && !scatterAction(BUTTON_SCATTER));
        puts("Scatter: five bolts, one charge, six-charge refill passed");
    }else if(slot!=5){
        int next=slot==6 || slot==7?10:0;
        checkWeaponSwitch(ACTION_NEXT_WEAPON,next);
        checkWeaponSwitch(ACTION_LAST_WEAPON,slot);
    }else{
        checkWeaponSwitch(ACTION_LAST_WEAPON,WEAPON_SABER);
        checkWeaponSwitch(ACTION_NEXT_WEAPON,0);
    }
    if(slot==4)checkMissileTrail();
    printf("Weapon %d passed\n",slot);
}
