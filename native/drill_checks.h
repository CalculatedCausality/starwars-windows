// Probe aim on a copy without moving the real player or any actors.
static void checkDrillSaber(void){
    int id=D_8009A9A0->spawnCount;
    Actor *a=drill->units[0].post.actor;
    CHECK(a && saberActor(id)==a && !saberActor(-1) && !saberActor(saberActorCount()));
    Player probe=*D_8007A7A8;
    probe.at=a->at;
    probe.at.x+=20;probe.at.y-=60;probe.around=0;
    saberFace(&probe);
    CHECK(probe.around==36);
    Body bolt={.unk80=id};
    Shot shot={.body=&bolt,.at=probe.at};
    int guard=saber.guard,stop=saber.stop;
    unsigned raised=saber.raised,deflections=saberDeflections;
    saber.guard=1;saber.raised=ticks-6;
    saberReturn(&shot,probe.body);
    CHECK(!shot.speed.x && !shot.speed.y);
    saber.raised=ticks;
    saberReturn(&shot,probe.body);
    CHECK(shot.speed.x<0 && shot.speed.y>0 && saber.stop==1);
    saber.guard=guard;saber.raised=raised;saber.stop=stop;saberDeflections=deflections;
    puts("Test droid: saber facing and timed bolt return passed");
}
// Exercise actual menu hit targets on the running level. No camera or
// character relocation, no save access and no control of another window.
static void drillCheckRanks(int placed,int batch){
    int moving=0,live=0,leaders=0,followers=0,aligned=0,overlap=0;
    for(int i=0;i<drill->count;i++){
        DrillUnit *u=drill->units+i;
        if(!drillAlive(u))continue;
        Actor *a=u->post.actor;
        CHECK(a->body->actor==a && a->script==&nativeDrillScript && a->spawn==&u->post);
        CHECK(a->kind==drillKind(u->kind) && a->body->kind==a->kind);
        CHECK(a->number==D_8009A9A0->spawnCount+i);
        CHECK(u->first<=u->leader && u->leader<=i && i-u->first<8);
        CHECK(a->anim!=2 || u->kind!=DR_ROLLER || a->body->halo<0);
        live++;
        if(a->at.x!=u->post.x || a->at.y!=u->post.y)moving++;
        DrillUnit *lead=drill->units+u->leader;
        if(lead==u)leaders++;
        else if(drillAlive(lead)){
            const Actor *b=lead->post.actor;
            followers++;
            if(abs(a->at.x-b->at.x-u->post.x+lead->post.x)<=80 &&
               abs(a->at.y-b->at.y-u->post.y+lead->post.y)<=80)aligned++;
        }
        for(int j=0;j<i;j++){
            Actor *b=drill->units[j].post.actor;
            if(!b || b->health<=0 || abs(a->at.z-b->at.z)>128)continue;
            if(squadNeighbour(a->at,b->at,a->body->radius+b->body->radius))overlap++;
        }
    }
    printf("Drill tick %u: %d live, %d squads, %d moved, %d/%d slots within 80, %d overlaps\n",
           ticks,live,leaders,moving,aligned,followers,overlap);
    CHECK(!overlap && !D_800B7818);
    if(placed)CHECK(live==drill->count && !moving && aligned==followers);
    if(!placed && battlefield==1)CHECK(moving && followers && aligned);
    if(batch>=2048){
        CHECK(live==batch && followers*4>=batch*3);
        if(!placed)CHECK(ticks==90 && moving*5>=4*batch && aligned*5>=4*followers);
    }
}
static void checkSmallBatches(HWND hwnd){
    cinemaKey(hwnd,VK_LEFT);
    CHECK(drillSizes[drillBatch]==8);
    clickMenuRow(hwnd,DR_ADD);
    CHECK(drill && drill->count>0 && drill->count<=8);
    checkDrillSaber();
    for(int i=0;i<drill->count;i++){
        Spawn *s=&drill->units[i].post;
        Player *p=D_8007A7A8;
        CHECK((s->y-p->at.y)*lookupFixedCosine(p->around)>(s->x-p->at.x)*lookupFixedSine(p->around));
    }
    clickMenuRow(hwnd,DR_WHERE);
    CHECK(!drillAhead);
    for(int k=DR_VULTURE;k>=DR_ROLLER;k--){
        int before=drill->count;
        clickMenuRow(hwnd,DR_ADD+k);
        CHECK(drill->count>before && drill->count<=before+8);
    }
    cinemaKey(hwnd,VK_HOME);
    for(int i=0;i<4;i++)cinemaKey(hwnd,VK_RIGHT);
    CHECK(drillSizes[drillBatch]==1024);
    clickMenuRow(hwnd,DR_MIX);
    CHECK(drill->count<=1048);
    if(battlefield==1)CHECK(drill->count>=1024);
}
static void checkDrill(HWND hwnd,HDC dc,int batch){
    CHECK(!IsWindowVisible(hwnd) && !savePath[0] && !recording && !device);
    // Counter units differ between Windows and the browser.
    CHECK(battleFrameWait(10000,1000000)==6 && battleFrameWait(100000,10000000)==6);
    CHECK(battleFrameWait(4000,1000000)==12 && battleFrameWait(15000,1000000)==1);
    CHECK(!battleFrameWait(16667,1000000) && !battleFrameWait(100000,1000000));
    CHECK(battleFrameWait(-1,1000000)==12 && battleFrameWait(1,0)==12);
    int spawns=D_8009A9A0->spawnCount;
    for(int i=0;i<30;i++){advanceMoving();runTick(0,0,0);audioTick();}
    menuEnabled=1;
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==ROOT_MENU && !titleScreen);
    clickMenuRow(hwnd,pauseDrillRow);
    CHECK(menuPage==DRILL_MENU && menuRows()==DR_ROWS && drillAhead);
    if(batch>=2048){
        CHECK(battlefield==1 && !drillStarted);
        clickMenuRow(hwnd,DR_WHERE);
        cinemaKey(hwnd,VK_HOME);
        for(int i=0;i<(batch==4096?5:4);i++)cinemaKey(hwnd,VK_RIGHT);
        CHECK(!drillAhead && drillSizes[drillBatch]==batch);
        clickMenuRow(hwnd,DR_MIX);
        CHECK(drill && drill->count==batch);
        int counts[DR_TYPES]={0};
        for(int i=0;i<batch;i++)counts[drill->units[i].kind]++;
        CHECK(counts[DR_VULTURE]==256 && counts[DR_ROLLER]==512 && counts[DR_RIFLE]==batch-768);
    }else checkSmallBatches(hwnd);
    CHECK(drillStarted && !recording && spawns==D_8009A9A0->spawnCount);
    drillCheckRanks(1,batch);
    cinemaCapture="native/build/drill-menu.bmp";
    drawMenu(hwnd,dc);
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==ROOT_MENU && menuRow==pauseDrillRow);
    clickMenuRow(hwnd,1);
    CHECK(!saveSuccess && menuNotice && !saveGame(ticks,menuOriginal,menuBattle));
    clickMenuRow(hwnd,pauseDrillRow);
    clickMenuRow(hwnd,DR_RESUME);
    CHECK(menuPage==PLAYING);
    LARGE_INTEGER freq,before,after;
    CHECK(QueryPerformanceFrequency(&freq) && QueryPerformanceCounter(&before));
    int steps=0;
    while(steps<60 && !D_8007A7A8->dead && !levelFailed()){
        advanceMoving();runTick(0,0,0);audioTick();steps++;
        CHECK(!D_800B7818);
    }
    CHECK(QueryPerformanceCounter(&after) && steps>0);
    printf("Drill: %d simulation ticks, %.3f ms/tick including audio, no drawing\n",
        steps,1000.0*(after.QuadPart-before.QuadPart)/freq.QuadPart/steps);
    printf("Drill projectiles: rifle %u, destroyer %u, Vulture %u\n",
           drill->shots[DR_RIFLE],drill->shots[DR_ROLLER],drill->shots[DR_VULTURE]);
    if(battlefield==1)for(int i=0;i<DR_TYPES;i++)CHECK(drill->shots[i]>0);
    drillCheckRanks(0,batch);
    follow();
    drawFrame(MENU_W,MENU_HEIGHT,battlefield,0,NULL);
    captureTo("native/build/drill-play.bmp",MENU_W,MENU_HEIGHT);
#ifndef __EMSCRIPTEN__
    if(batch>=2048){
        // The volley at tick 90 used to bleach most of the player's
        // silhouette. Allow bright bolts and shield edges to cross it.
        enum { W=96,H=160 };
        static u8 pixels[W*H][4];
        glReadPixels((MENU_W-W)/2,(MENU_HEIGHT-H)/2,W,H,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        int white=0;
        for(int i=0;i<W*H;i++)
            if(pixels[i][0]>=248 && pixels[i][1]>=248 && pixels[i][2]>=248)white++;
        printf("Shield volley: %u interceptions, %d/%d white pixels over player\n",domeCount,white,W*H);
        CHECK(domeCount && white<W*H/4);
    }
#endif
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
    cinemaKey(hwnd,VK_ESCAPE);
    clickMenuRow(hwnd,pauseDrillRow);
    clickMenuRow(hwnd,DR_CLEAR);
    CHECK(!drill->count && D_8009A9A0->spawnCount==spawns && !recording);
    CHECK(saberActorCount()==spawns && !saberActor(spawns));
    for(ListNode *n=actors.first;n;n=n->next)CHECK(((Actor*)(n+1))->script!=&nativeDrillScript);
    for(Shot *s=activeShots;s;s=s->next)CHECK(s->body->unk80<spawns);
    clickMenuRow(hwnd,DR_BACK);
    CHECK(menuRow==pauseDrillRow);
    cinemaKey(hwnd,VK_ESCAPE);
    advanceMoving();runTick(0,0,0);audioTick();
    CHECK(!menuPage && !D_800B7818);
    puts("Performance Test: input, formations, collisions and clear passed");
}

static void reinforcementTick(void){
    CHECK(!D_8007A7A8->dead && !levelFailed());
    advanceMoving();runTick(0,0,0);audioTick();
    CHECK(!D_800B7818);
}
static void reinforcementMenu(HWND hwnd){
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==ROOT_MENU && !titleScreen);
    clickMenuRow(hwnd,pauseDrillRow);
    CHECK(menuPage==DRILL_MENU && drillAhead);
}
static void reinforcementClear(HWND hwnd,int spawns){
    clickMenuRow(hwnd,DR_CLEAR);
    CHECK(!drill->count && !drill->shockHits && !drill->shockKills &&
          !drill->npcShots && !drill->npcHits && !drill->shots[DR_RIFLE]);
    CHECK(D_8009A9A0->spawnCount==spawns && !recording);
    for(ListNode *n=actors.first;n;n=n->next)CHECK(((Actor*)(n+1))->script!=&nativeDrillScript);
    for(Shot *s=activeShots;s;s=s->next)CHECK(s->body->unk80<spawns);
}
static void checkReinforcements(HWND hwnd,HDC dc){
    (void)dc;
    CHECK(!IsWindowVisible(hwnd) && !savePath[0] && !recording && !device && !route && !ticks);
    int battle=battlefield==1,spawns=D_8009A9A0->spawnCount;
    CHECK(battle || (!battlefield && D_800B6AD4==6));
    menuEnabled=1;
    if(!battle){
        const char *safe=getenv("TPM_ROUTE_SAFE");
        CHECK(!safe || strcmp(safe,"1"));
        route=tmpfile();
        CHECK(route && fputs("0 0 0 480 E\n",route)>=0);
        rewind(route);
    }
    for(int i=0;i<(battle?30:480);i++)reinforcementTick();
    if(route){fclose(route);route=NULL;}
    reinforcementMenu(hwnd);
    cinemaKey(hwnd,VK_LEFT);
    CHECK(drillSizes[drillBatch]==8);
    // Only count observed HP drops on drill hit ticks. A resident leaving
    // the scene or another actor taking its spawn does not prove damage.
    struct ResidentHP { uintptr_t actor; int hp; };
    struct ResidentHP *before=battle?NULL:calloc(spawns,sizeof *before);
    CHECK(battle || before);
    for(int batch=1;batch<=2;batch++){
        clickMenuRow(hwnd,DR_ADD+DR_RIFLE);
        CHECK(drill && drill->count==8);
        for(int i=0;i<8;i++)CHECK(drill->units[i].kind==DR_RIFLE && drillAlive(drill->units+i));
        clickMenuRow(hwnd,DR_RESUME);
        CHECK(menuPage==PLAYING);
        int loss=0;
        for(int step=0;step<(battle?450:180);step++){
            if(before)for(int i=0;i<spawns;i++){
                Actor *a=D_8009A9A0->spawns[i]->actor;
                before[i].actor=(uintptr_t)a;
                before[i].hp=drillResident(a) && a->what==2?a->health:0;
            }
            unsigned hits=drill->npcHits;
            reinforcementTick();
            if(before && drill->npcHits>hits)for(int i=0;i<spawns;i++){
                Actor *a=D_8009A9A0->spawns[i]->actor;
                if(before[i].hp && (uintptr_t)a==before[i].actor && a->health<before[i].hp)
                    loss+=before[i].hp-max(0,a->health);
            }
        }
        if(battle){
            printf("BATTLE batch %d tick %u: %u shock hits, %u kills\n",
                   batch,ticks,drill->shockHits,drill->shockKills);
            CHECK(drill->shockHits>=8 && drill->shockKills==8);
            for(int i=0;i<8;i++)CHECK(!drillAlive(drill->units+i));
        }else{
            printf("RACE batch %d tick %u: %u aimed NPC shots, %u hits, side 2 lost %d HP\n",
                   batch,ticks,drill->npcShots,drill->npcHits,loss);
            CHECK(drill->npcShots && drill->npcHits && loss>0);
        }
        reinforcementMenu(hwnd);
        reinforcementClear(hwnd,spawns);
    }
    free(before);
    if(battle){
        int slots[8];
        clickMenuRow(hwnd,DR_ADD+DR_ROLLER);
        int count=drill->count;
        CHECK(count>0 && count<=8);
        for(int i=0;i<count;i++){
            CHECK(drill->units[i].kind==DR_ROLLER && drillAlive(drill->units+i));
            Actor *a=drill->units[i].post.actor;
            slots[i]=a->body->halo;
            NativeHalo *h=haloAt(slots[i]);
            CHECK(h && h->body==a->body && h->owner==a);
        }
        reinforcementClear(hwnd,spawns);
        for(int i=0;i<count;i++)CHECK(!halos[slots[i]].body && !halos[slots[i]].owner);
        printf("BATTLE tick %u: cleared %d live droideka halos\n",ticks,count);
    }
    clickMenuRow(hwnd,DR_RESUME);
    CHECK(menuPage==PLAYING);
}
