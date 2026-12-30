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
static void drillCheckRanks(int placed){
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
}
static void checkDrill(HWND hwnd,HDC dc){
    CHECK(!IsWindowVisible(hwnd) && !savePath[0] && !recording && !device);
    int spawns=D_8009A9A0->spawnCount;
    for(int i=0;i<30;i++){advanceMoving();runTick(0,0,0);audioTick();}
    menuEnabled=1;
    cinemaKey(hwnd,VK_ESCAPE);
    CHECK(menuPage==ROOT_MENU && !titleScreen);
    clickMenuRow(hwnd,pauseDrillRow);
    CHECK(menuPage==DRILL_MENU && menuRows()==DR_ROWS && drillAhead);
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
    CHECK(drillStarted && drill->count<=1048 && !recording && spawns==D_8009A9A0->spawnCount);
    if(battlefield==1)CHECK(drill->count>=1024);
    drillCheckRanks(1);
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
    drillCheckRanks(0);
    follow();
    drawFrame(MENU_W,MENU_HEIGHT,battlefield,0,NULL);
    captureTo("native/build/drill-play.bmp",MENU_W,MENU_HEIGHT);
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
    cinemaKey(hwnd,VK_ESCAPE);
    clickMenuRow(hwnd,pauseDrillRow);
    clickMenuRow(hwnd,DR_CLEAR);
    CHECK(!drill->count && D_8009A9A0->spawnCount==spawns && !recording);
    CHECK(saberActorCount()==spawns && !saberActor(spawns));
    for(ListNode *n=actors.first;n;n=n->next)CHECK(((Actor*)(n+1))->script!=&nativeDrillScript);
    for(Shot *s=D_800B6DDC;s;s=s->next)CHECK(s->body->unk80<spawns);
    clickMenuRow(hwnd,DR_BACK);
    CHECK(menuRow==pauseDrillRow);
    cinemaKey(hwnd,VK_ESCAPE);
    advanceMoving();runTick(0,0,0);audioTick();
    CHECK(!menuPage && !D_800B7818);
    puts("Performance Test: input, formations, collisions and clear passed");
}
