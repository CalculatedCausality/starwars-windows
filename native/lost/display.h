#ifndef NATIVE_LOST_DISPLAY_H
#define NATIVE_LOST_DISPLAY_H

/* The two blockades occupy separate ranges in the Garden atlas. Keep
   their side piers in the permanent scenery when the centre gives way. */
static void lostBuild(int mode){
    if(mode==LM_SWAMP)lostSwampBuild(battlefield==swampLevelId);
    else{
        riverSection(-16,190);
        lostTheedBuild(mode);
        if(mode==LM_TANK)for(int i=0;i<2;i++){
            float y=lostGateY[i],x=theedCentre(y),w=theedWidth(y);
            riverSection(y-1,y+1);
            for(int j=-3;j<=3;j++){
                lostPanel[i][j+3]=vertices;
                float left=x+j*2-1;
                theedBlock(714,left,y-.46f,2,.92f,.16f,3.12f,0xff909dab);
                theedBlock(313,left,y-.57f,.2f,1.14f,0,3.3f,0xff707985);
            }
            lostPanel[i][7]=vertices;
            for(int j=0;j<3;j++){
                float z=1.55f*j;
                theedBlock(17,x-w,y-.59f,2*w,1.18f,z,z+.2f,0xffa0b1ca);
            }
        }
    }
    riverGroup[riverGroups-1].end=vertices;
}
static void lostTerrain(const LostMission *m,SpaceView v,float pitch){
    SpaceVec p=v.eye;
    worldBegin(&terrainDraw,mesh,(Vec){p.x,p.y,p.z},0,pitch,0);
    for(int i=0;i<riverGroups;i++){
        RiverGroup g=riverGroup[i];
        if(g.hi<p.y-2 || g.lo>p.y+76)continue;
        if(m->mode==LM_TANK && i && !m->enemy[i-1].hp){lostPanels(i-1);continue;}
        if(m->mode==LM_SWAMP && i>=swampIslands && i<swampIslands+lostObstacles(LM_SWAMP)){
            const float *t=swampTrees[i-swampIslands];
            if(t[1]<m->p.y && fabsf(t[0]-m->p.x)<t[2]+.8f)continue;
        }
        worldOpaque(&terrainDraw,mesh,g.first,g.end-g.first);
    }
    worldEnd();
}
static void lostTankPart(int id,SpaceVec origin,SpaceVec pivot,float bearing,float elevation,float flash){
    riverCastBegin(origin,bearing,riverScale);
    glRotatef(57.29578f*elevation,1,0,0);
    glTranslatef(-pivot.x,-pivot.y,-pivot.z);
    glColor3f(1,1-.27f*flash,1-.52f*flash);
    glCallList(riverMesh[id].list);
    glPopMatrix();glPopAttrib();
}
static void lostTank(SpaceVec base,float heading,float yaw,float pitch,float flash){
    LostGun g=lostGun(base,heading,yaw,pitch);
    lostTankPart(RIVER_HULL,riverSocket(base,heading),riverPivot,heading,0,0);
    lostTankPart(AAT_TURRET,g.ring,aatRing,yaw,0,0);
    lostTankPart(RIVER_GUN,g.socket,riverPivot,yaw,pitch,flash);
}
static void lostShadow(SpaceVec p,float r){
    p.z=.041f;
    spaceGlow(p,scV(1,0,0),scV(0,1.12f,0),r,scV(.07f,.045f,.035f),.89f);
}
static void lostParty(const LostMission *m,SpaceView v){
    if(m->mode==LM_RIVER){
        for(int j=0;j<2;j++){
            SpaceVec p=lostTroops[j];
            float a=lostDistance(m->p,p)<4?lostDirection(p,m->p):lostDirection(p,m->enemy[0].p);
            lostActor(LOST_GUARD,p,a,0,0,m->tick+16*j);
            lostShadow(p,.85f);
        }
        lostShadow(lostCaptain,.87f);
        lostActor(LOST_CAPTAIN,lostCaptain,lostDirection(lostCaptain,m->p),0,0,m->tick);
        if(m->briefed && !m->rocket){
            SpaceVec p=lostAbove(lostPickup,.65f+.08f*sinf(m->tick*.11f));
            lostActor(LOST_PICKUP,p,.043f*m->tick,0,0,m->tick);
            lostShadow(p,.62f);
            glBlendFunc(GL_SRC_ALPHA,GL_ONE);
            spaceGlow(lostAbove(p,.2f),v.right,v.up,1.26f,scV(1,.75f,.21f),.58f);
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        }
    }else if(m->mode==LM_SWAMP && m->p.y>126){
        for(int i=0;i<2;i++){
            SpaceVec p=spaceAdd(lostRally,scV(i?1.35f:-1.35f,0,0));
            lostShadow(p,.92f);
            lostActor(i?LOST_JAR:LOST_QUI,p,lostDirection(p,m->p),0,0,m->tick);
        }
    }
}
static void lostShips(const LostMission *m){
    tdDrawDebris(NULL,1);
    if(!lostHP(m)){
        const EdPreview *p=deathFrame(&lostFall,lostFall.count-m->ending);
        SpaceVec feet=m->p;
        feet.z=0;
        riverCastBegin(feet,m->aboard?m->heading:m->bearing,lostScales[LOST_OBI]);
        glTranslatef(p->dx,p->dy,p->dz-p->low[2]);
        glCallList(p->list);
        glPopMatrix();glPopAttrib();
    }
    if(m->mode!=LM_RIVER && m->hull){
        lostShadow(m->craft,m->mode==LM_TANK?4:1.38f);
        if(m->mode==LM_TANK)
            lostTank(m->craft,m->heading,m->turret,m->elevation,fmaxf(0,(m->cannon-36)/6.f));
        else lostSTAP(m->craft,m->heading,m->lean,m->aboard,m->tick);
    }
    if(!m->aboard && m->health){
        lostShadow(m->p,.91f);
        int action=m->guard?13:m->swing;
        /* Lower the blade when approaching the captain or his men. */
        if(!action && m->mode==LM_RIVER && (lostByTroops(m->p) || lostDistance(m->p,lostCaptain)<2.8f))
            action=-1;
        lostActor(m->rocket?LOST_LAUNCHER:LOST_OBI,m->p,m->bearing,m->walking,action,m->tick);
    }
    for(int i=0;i<m->foes;i++){
        const LostEnemy *e=m->enemy+i;
        if(!e->hp || e->p.y>m->p.y+63 || e->p.y<m->p.y-9 || e->kind==LM_BARRIER)continue;
        if(e->kind==LM_ARMOUR){
            lostShadow(e->p,4);
            lostTank(e->p,3.14159265f,e->bearing,e->elevation,e->flash/6.f);
        }else if(e->kind==LM_SCOUT){
            lostShadow(e->p,1.26f);
            lostScout(e->p,e->bearing,m->tick+15*i);
        }else{
            lostShadow(e->p,.82f);
            lostActor(LOST_DROID,e->p,e->bearing,e->walking,e->flash,m->tick+7*i);
        }
    }
}
static void lostWake(const LostMission *m,SpaceView v){
    if(m->mode==LM_SWAMP && m->aboard && m->walking && m->p.y>10 && m->p.y<171){
        for(int j=0;j<12;j++)for(int side=-1;side<=1;side+=2){
            float d=(j+(m->tick%4)*.25f)*.26f;
            SpaceVec a=spaceAdd(m->p,lostRotate(scV(side*(.35f+.32f*d),-d,.065f),m->heading));
            spaceGlow(a,v.right,v.up,.27f+.14f*d,scV(.63f,.87f,.83f),.29f*(1-d*.29f));
        }
    }
}
static void lostEffects(const LostMission *m,SpaceView v){
    lostWreckEffects(v);
    lostWake(m,v);
    for(int i=0;i<m->foes;i++){
        const LostEnemy *e=m->enemy+i;
        if(!e->hp)continue;
        if(e->hit)spaceGlow(lostCentre(e),v.right,v.up,3,spaceFirelight,e->hit*.12f);
        if(e->kind!=LM_BARRIER)continue;
        for(int j=0;j<2;j++){
            SpaceVec a=spaceAdd(e->p,scV(-6.95f,-.63f,.86f+j*1.52f));
            SpaceVec b=spaceAdd(a,scV(13.9f,0,0));
            SpaceVec c=e->hp==2?spacePlumes[1]:spaceFirelight;
            spaceBeam(a,b,scV(0,0,.16f),c,.92f);
            for(int k=0;k<=7;k++)
                spaceGlow(spaceAdd(a,scV(k*1.985f,0,0)),v.right,v.up,.48f,c,.84f);
        }
    }
    for(int i=0;i<LM_SHOTS;i++){
        const LostRound *s=m->rounds+i;
        if(!s->life)continue;
        int heavy=s->kind!=LM_RED && s->kind!=LM_BLUE;
        SpaceVec c=s->owner>=0?spacePlumes[1]:heavy?spaceFirelight:spacePlumes[0];
        SpaceVec tail=spaceSub(s->p,spaceScale(s->v,1.5f));
        tdBolt(v,tail,s->p,c);
        spaceGlow(s->p,v.right,v.up,heavy?.75f:.33f,c,.87f);
        spaceGlow(s->p,v.right,v.up,heavy?.27f:.12f,spaceWhite,1);
    }
    for(int i=0;i<LM_SPARKS;i++){
        const LostSpark *s=m->sparks+i;
        if(!s->size)continue;
        if(s->age<12){
            float fade=1-s->age/12.f;
            spaceGlow(s->p,v.right,v.up,s->size*1.19f,spaceFirelight,fade);
            spaceGlow(s->p,v.right,v.up,fade*s->size*.62f,spaceWhite,fade);
        }
    }
}
static void lostScene(const LostMission *m){
    int swamp=m->mode==LM_SWAMP,tank=m->mode==LM_TANK;
    float chase=m->chase;
    float pitch=swamp?-.39f+.13f*chase:tank?-.4f+.098f*chase:-.32f;
    float back=5.7f+(tank?5.2f:1.35f)*chase;
    float lift=4.45f+.32f*m->p.z+(tank?2.4f:.28f)*chase;
    SpaceVec at=scV(m->p.x,m->p.y-back,lift);
    if(swamp)at.x=swampCentre(at.y)+sfClamp(at.x-swampCentre(at.y),swampWidth(at.y)-2);
    SpaceView v={at,spaceRight(0),spaceUp(0,pitch),spaceForward(0,pitch),213};
    GLfloat sky[]={swamp?.54f:.73f,swamp?.67f:.83f,swamp?.58f:.81f,1};
    glClearColor(sky[0],sky[1],sky[2],1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    double top=.2*120/v.focal,right=top*16/9;
    glFrustum(-right,right,-top,top,.2,97);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glRotatef(-90-57.29578f*pitch,1,0,0);
    glTranslatef(-at.x,-at.y,-at.z);
    glFogfv(GL_FOG_COLOR,sky);glFogi(GL_FOG_MODE,GL_LINEAR);
    glFogf(GL_FOG_START,swamp?13:26);glFogf(GL_FOG_END,swamp?46:85);
    glEnable(GL_FOG);
    lostTerrain(m,v,pitch);
    glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
    lostParty(m,v);
    lostShips(m);
    worldTransparent(&terrainDraw,mesh,0);
    glDisable(GL_FOG);glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    lostEffects(m,v);
    glDepthMask(GL_TRUE);glDisable(GL_BLEND);
}
static const char *lostGoal(const LostMission *m){
    if(m->mode==LM_SWAMP){
        if(m->p.y<7 && !m->aboard)return "Board the STAP at the water's edge.";
        if(m->aboard && m->p.y>170)return "Leave the STAP on the far bank.";
        return "Join Qui-Gon and Jar Jar at the end of the channel.";
    }
    if(m->mode==LM_RIVER){
        if(m->rocket)return "Move clear of the pillars and fire at the tank across the river.";
        if(!m->briefed)return "Find the Naboo soldiers near the entrance.";
        return "Find their captain on the left bank and take the launcher.";
    }
    if(!m->aboard)return "Climb aboard the AAT.";
    if(m->breaks<2)return "Use the main cannon to break through the barricades.";
    return "Drive the AAT through the palace arch.";
}
static void lostDraw(HWND hwnd){
    const LostMission *m=&lost.run;
    RECT box=menuBounds(hwnd),client;
    GetClientRect(hwnd,&client);
    glViewport(box.left,client.bottom-box.bottom,box.right-box.left,box.bottom-box.top);
    lostScene(m);
    hudBegin(MENU_W);
    if(lostMenu()){
        glScalef(1,240.f/MENU_HEIGHT,1);
        const char *won[]={"","Back with Qui-Gon","Tank destroyed","Palace reached"};
        const char *heading=lost.paused?"Paused":m->phase==LM_WON?won[m->mode]:"Mission failed";
        tdShade(0,0,1280,720,.74f);
        frontLine(heading,640,176,3.45f,3,720,FONT_BIG,HUD_GOLD);
        tdLabel(lost.paused?lostGoal(m):lostRows[m->mode-1].name,640,241,980,HUD_BLUE);
        for(int i=0;i<lostOptions();i++)
            tdChoice(lostChoice(i),640,tdOptionY(i),440,i==lost.row);
    }else{
        glScalef(MENU_W/320.f,1,1);
        drawPlayerHealth(BRIGHT,lostHP(m),m->shown,(m->tick%30)*4096/30,campaignHud.frameColors[0]);
    }
    hudEnd();
#ifdef __EMSCRIPTEN__
    EM_ASM({
        self.gameFrame=({tick:$0,x:$1,y:$2,z:$3,mode:$4,aboard:$5,shots:$6,paused:$7,
                         phase:$8,hp:$9,kills:$10,rocket:$11,boost:$12,cannon:$13});
    },m->tick,m->p.x,m->p.y,m->p.z,m->mode,m->aboard,m->shots,lost.paused,
      m->phase,lostHP(m),m->kills,m->rocket,m->boost,m->cannon);
    EM_ASM({
        Object.assign(self.gameFrame,{swing:$0,guard:$1,briefed:$2,breaks:$3,speech:$4});
    },m->swing,m->guard,m->briefed,m->breaks,startsAudio[SPEECH_BUS]);
#endif
}
#endif
