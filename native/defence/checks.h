#ifndef NATIVE_DEFENCE_CHECKS_H
#define NATIVE_DEFENCE_CHECKS_H

static void tdCapture(HWND hwnd,HDC dc,const char *name){
    tdDraw(hwnd);
    char path[96];
    snprintf(path,sizeof path,"native/build/defence-%s.bmp",name);
    captureTo(path,1280,720);
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
}
static void tdPress(HWND hwnd,int key){
    SendMessageA(hwnd,WM_KEYDOWN,key,0);
    SendMessageA(hwnd,WM_KEYUP,key,0);
}
static void tdClick(HWND hwnd,int x,int y){
    SendMessageA(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
    SendMessageA(hwnd,WM_LBUTTONUP,0,MAKELPARAM(x,y));
}
static void tdBuy(HWND hwnd,int type,int x,int y){
    tdClick(hwnd,1100,tdRowY(type));
    int i=tdCell(x,y);
    CHECK(td.selected==type);
    tdClick(hwnd,lroundf(TD_MID+tdScale()*tdX(i)),lroundf(tdScreenY(tdY(i))));
    CHECK(td.match.post[i].type==type);
}
static void tdPlanWave(HWND hwnd){
    TdMatch *m=&td.match;
    if(m->mode==TD_SHAFT)switch(m->wave){
    case 0:
        tdBuy(hwnd,TD_WALL,-8,-3);
        tdBuy(hwnd,TD_WALL,8,-3);
        tdBuy(hwnd,TD_GUN,-5,-5);
        tdBuy(hwnd,TD_CAPTAIN,-3,-6);
        break;
    case 1:tdBuy(hwnd,TD_KNIGHT,-5,-1);break;
    case 3:tdBuy(hwnd,TD_MASTER,-3,-1);break;
    case 4:tdBuy(hwnd,TD_MARKSMAN,-5,1);break;
    case 5:tdBuy(hwnd,TD_ION,-4,-6);break;
    }else switch(m->wave){
    case 0:
        tdBuy(hwnd,TD_WALL,-2,2);
        tdBuy(hwnd,TD_GUN,-1,1);
        tdBuy(hwnd,TD_CAPTAIN,1,0);
        break;
    case 1:tdBuy(hwnd,TD_KNIGHT,1,2);break;
    case 3:tdBuy(hwnd,TD_MASTER,-1,-1);break;
    case 4:tdBuy(hwnd,TD_MARKSMAN,1,-2);break;
    case 5:tdBuy(hwnd,TD_ION,-1,0);break;
    }
    tdPress(hwnd,VK_SPACE);
    CHECK(m->phase==TD_WAVE);
}
static void tdCheckMenu(HWND hwnd,HDC dc){
    menuEnabled=titleScreen=1;
    menuShow(BONUS_GAMES);
    int y=rowTop()+defenceRow*rowStep()+rowStep()/2;
    menuInput(hwnd,WM_MOUSEMOVE,0,MAKELPARAM(640,y));
    CHECK(menuRow==defenceRow && !strcmp(menuText(hangarRow),"Hangar guns"));
    cinemaCapture="native/build/defence-levels.bmp";drawMenu(hwnd,dc);
    menuInput(hwnd,WM_LBUTTONDOWN,0,MAKELPARAM(640,y));
    CHECK(menuPage==DEFENCE_MAPS && !menuRow && !strcmp(menuText(0),"Generator catwalks"));
    cinemaCapture="native/build/defence-maps.bmp";drawMenu(hwnd,dc);
    menuInput(hwnd,WM_KEYDOWN,VK_DOWN,0);
    CHECK(menuRow==1 && !strcmp(menuText(menuRow),"Lower hangar"));
    menuInput(hwnd,WM_KEYDOWN,VK_ESCAPE,0);
    CHECK(menuPage==BONUS_GAMES && menuRow==defenceRow);
    menuInput(hwnd,WM_KEYDOWN,VK_RETURN,0);
    menuInput(hwnd,WM_KEYDOWN,VK_END,0);
    menuInput(hwnd,WM_KEYDOWN,VK_RETURN,0);
    CHECK(menuPage==BONUS_GAMES && menuRow==defenceRow);
    menuEnabled=titleScreen=menuPage=0;
}
static void tdCheckFinal(void){
    unsigned bytes;
    u8 *vrj=readFile(tdFinal,"VRJ",&bytes);
    unsigned hash=fingerprint(vrj,bytes);
    free(vrj);
    CHECK((length==938812 && levelHash==0x93186f02u) ||
          (length==945044 && levelHash==0xd7a47864u));
    CHECK(bytes==293380 && hash==0xe4d8ba45u && terrainDraw.texture);
    unsigned high=0;
    for(unsigned i=0;i<cityRuns;i++){
        CityRun r=cityRun[i];
        if(r.z==-82 && abs(r.x+53)<=2 && abs(r.y-19)<=2 && tdChamber(r,1))high++;
    }
    CHECK(high>=20 && trackByTile[419] && trackByTile[420]);
    const unsigned tile[]={110,365,413};
    for(int j=0;j<3;j++){
        const Vertex *v=mesh+tdWalk[j].first;
        CHECK((unsigned)(v->v*atlasSize/64)*(atlasSize/64)+(unsigned)(v->u*atlasSize/64)==tile[j]);
        for(int k=0;k<6;k++)CHECK(terrainDraw.color[tdWalk[j].first+k]&0xffffffu);
    }
    printf("Generator: FINAL.LVL %08x FINAL.VRJ %08x, %u upper deck blocks, spans 110/365/413\n",
           levelHash,hash,high);
}
static void tdChecks(HWND hwnd,HDC dc){
    TdMatch *m=&td.match;
    CHECK(tdTripod.speed==2560 && tdTripod.life==9216 && tdTripod.radius==30);
    CHECK(shotKinds[TD_SHOT].sound==0x8111);
    if(m->mode==TD_GUNS){
        tdCapture(hwnd,dc,"guns");
        tdClick(hwnd,1100,362);CHECK(m->gun==1);
        tdPress(hwnd,'E');CHECK(td.mounted && m->wave==1);
        tdPress(hwnd,VK_TAB);CHECK(!m->gun);
        tdClick(hwnd,640,360);CHECK(td.fire);
        tdTick(td.fire);td.fire=0;
        const TdRound *pair=m->round+TD_AUTO_ROUNDS;
        CHECK(m->fire==4 && pair[0].power==14 && pair[1].power==13);
        CHECK(fabsf(tdTripod.barrel[0].x-tdTripod.barrel[1].x)>.1f);
        for(int j=0;j<2;j++){
            SpaceVec b=tdTripod.barrel[j];
            printf("Barrel %d: %.4f %.4f %.4f\n",26+j,b.x,b.y,b.z);
        }
        int flight=0,launch=0,fall=0,rest=0,roller=0;
        for(int i=0;i<12000 && m->wave<6;i++){
            if(i==85)tdCapture(hwnd,dc,"sight");
            tdTick(i>100 && tdTrack(m));
            CHECK(m->phase!=TD_LOST);
            if(!flight && m->volley>=3 && !m->kills){
                const TdRound *p=pair+2*((m->volley-1)%TD_PAIRS);
                if(p->age>=540 && p->power && p[1].power){
                    CHECK(p[1].age==p->age && p->age<680);
                    tdCapture(hwnd,dc,"rounds");flight=1;
                }
            }
            if(tdNextWreck){
                const TdWreck *w=tdWreck+(tdNextWreck-1)%TD_WRECKS;
                if(w->kind==TD_ROLLER){CHECK(w->count==21 || !w->count);roller|=w->count==21;}
                w=tdWreck;
                if(!launch){
                    CHECK(w->born==ticks && w->count==19 && w->moving);
                    printf("Break at tick %u: %d parts\n",ticks,w->count);
                    tdCapture(hwnd,dc,"break");launch=1;
                }
                if(!fall && ticks-w->born==8){
                    CHECK(w->moving);
                    for(int j=0;j<w->count;j++)CHECK(!w->part[j].flat);
                    tdCapture(hwnd,dc,"air");fall=1;
                }
                if(!rest && ticks-w->born==90){
                    CHECK(!w->moving && w->count==19);
                    for(int j=0;j<w->count;j++)CHECK(w->part[j].flat && w->part[j].pose.t[2]==w->part[j].floor);
                    tdCapture(hwnd,dc,"rest");rest=1;
                }
            }
        }
        CHECK(flight && launch && fall && rest && roller);
        CHECK(m->wave==6 && m->kills>30 && td.mounted);
        tdPress(hwnd,'E');CHECK(td.paused);
        tdPress(hwnd,VK_DOWN);tdPress(hwnd,VK_DOWN);tdPress(hwnd,VK_RETURN);
        CHECK(td.input.leave);
    }else{
        int shaft=m->mode==TD_SHAFT;
        if(shaft){
            tdCheckFinal();
            tdCheckMenu(hwnd,dc);
            tdClick(hwnd,776,694);CHECK(m->bridge && m->travel==18);
            for(int i=0;i<18;i++){
                tdTick(0);
                if(i==8)tdCapture(hwnd,dc,"moving");
            }
            tdCapture(hwnd,dc,"right");
            CHECK(currentTile(419)!=419 && currentTile(420)!=420);
            tdPress(hwnd,'R');CHECK(!m->bridge);
            for(int i=0;i<18;i++)tdTick(0);
        }
        for(int i=0;i<TD_CELLS;i++){
            int pick=tdPick(TD_MID+tdScale()*tdX(i),tdScreenY(tdY(i)));
            CHECK(pick==(tdFloor(m,i)?i:-1));
        }
        tdCapture(hwnd,dc,shaft?"shaft":"planning");
        tdBuy(hwnd,TD_GUN,-1,-1);
        tdPress(hwnd,VK_RETURN);CHECK(m->post[tdCell(-1,-1)].rank==1);
        tdPress(hwnd,VK_DELETE);CHECK(m->credits==180);
        tdPress(hwnd,'E');CHECK(td.mounted && m->phase==TD_WAVE);
        if(shaft){
            for(int i=0;i<180;i++)tdTick(0);
            tdCapture(hwnd,dc,"gallery");
            tdPress(hwnd,VK_TAB);CHECK(m->gun==1);
            tdCapture(hwnd,dc,"gallery-right");
            tdPress(hwnd,VK_TAB);CHECK(m->gun==0);
            SendMessageA(hwnd,WM_KEYDOWN,VK_LEFT,0);
            SendMessageA(hwnd,WM_KEYDOWN,VK_UP,0);
            for(int i=0;i<18;i++){
                if(i==14)SendMessageA(hwnd,WM_KEYUP,VK_LEFT,0);
                tdTick(tdControl(hwnd));
            }
            SendMessageA(hwnd,WM_KEYUP,VK_UP,0);
            CHECK(td.mounted && m->pitch>.43f && m->yaw<-.44f);
            printf("Generator upper gallery: left gun, Left 14 ticks, Up 18 ticks, tick %u\n",m->tick);
            tdCapture(hwnd,dc,"upper");
        }
        tdPress(hwnd,'E');CHECK(!td.mounted && !td.paused);
        unsigned stop=m->tick;
        tdPress(hwnd,VK_ESCAPE);tdTick(1);
        CHECK(td.paused && m->tick==stop);
        tdClick(hwnd,640,tdOptionY(1));CHECK(!td.paused && !m->wave && !m->tick);
        CHECK(m->mode==(shaft?TD_SHAFT:TD_HANGAR));
        int maul=0;
        for(int n=0;n<6;n++){
            tdPlanWave(hwnd);
            printf("Tower wave %u starts at %u\n",m->wave,m->tick);
            for(int i=0;m->phase==TD_WAVE;i++){
                CHECK(i<3000);
                tdTick(0);
                if(n==4 && i==185)tdCapture(hwnd,dc,shaft?"crossing":"heroes");
                if(shaft && n==4 && i==325)tdCapture(hwnd,dc,"defenders");
                for(int j=0;j<TD_CAP;j++)if(m->enemy[j].hp && m->enemy[j].kind==TD_MAUL){
                    if(!maul)printf("Maul entered at %u\n",m->tick);
                    maul++;
                }
            }
            CHECK(m->phase==TD_PLAN && m->core>0);
        }
        CHECK(maul && m->kills>45);
        tdCapture(hwnd,dc,shaft?"bridges":"posts");
        tdNew(m->mode);
        for(int i=0;i<2500 && m->core;i++){
            if(m->phase==TD_PLAN)tdPress(hwnd,VK_SPACE);
            tdTick(0);
        }
        CHECK(m->phase==TD_LOST);
        tdPress(hwnd,VK_RETURN);CHECK(!m->wave && m->core==100);
    }
    if(speechFile)CHECK(audible[0] && audible[FX_BUS]);
    printf("%s controls, waves and rendering passed\n",m->mode==TD_GUNS?"Hangar":m->mode==TD_SHAFT?"Catwalk":"Tower");
}
static void tdFilm(HWND hwnd,HDC dc){
    TdMatch *m=&td.match;
    CHECK(speechFile && !device);
    if(m->mode==TD_GUNS)tdPress(hwnd,'E');
    for(unsigned n=1;n<=tourLast;n++){
        CHECK(m->core);
        if(m->mode!=TD_GUNS && m->phase==TD_PLAN)tdPlanWave(hwnd);
        tdTick(m->mode==TD_GUNS && tdTrack(m));
        if(n<tourFirst)continue;
        tdDraw(hwnd);tourWrite(1280,720);CHECK(SwapBuffers(dc));
    }
    CHECK(!fclose(tourOut));
}
#endif
