/* Preserve the cast's last pose before removing the combat target. All
   motion, ground contact and expiry run through the defence snapshots. */
static TdDroid lostGate[2];
static unsigned lostPanel[2][8];
static void lostBreakGate(int gate,SpaceVec base,SVec at){
    TdDroid *d=lostGate+gate;
    Matrix bones[8]={0};
    d->bones=8;d->terrain=1;d->visible=0xfe;
    for(int k=0;k<3;k++)d->scale[k]=4096;
    for(int j=1;j<=7;j++){
        /* Each two-metre panel includes its left post. */
        d->shape[j].unk10[1]=57;
        buildEulerTransformMatrix(bones+j,&(SVec){0},&(SVec){(j-4)*200,0,165});
    }
    tdLaunch(tdSnapshot(d,TD_OBI,base,0,.01f),bones,scV(0,0,0),at,0,~0u);
    for(int i=-1;i<=1;i++){
        SVec blast=at;
        blast.x+=i*480;
        triggerBlast(&blast);
    }
}
static void lostPanels(int gate){
    for(int i=0;i<TD_WRECKS;i++){
        const TdWreck *w=tdWreck+i;
        if(w->model!=lostGate+gate)continue;
        for(int j=0;j<w->count;j++){
            const FallingPart *p=w->part+j;
            unsigned *range=lostPanel[gate]+p->bone-1;
            glPushMatrix();
            glTranslatef(w->x,w->y,w->z);
            glScalef(w->scale,w->scale,w->scale);
            tdPartMatrix(&p->pose,0);
            glScalef(100,100,100);
            glTranslatef(-w->x-2*(p->bone-4),-w->y,-1.65f);
            glDrawElements(GL_TRIANGLES,range[1]-range[0],GL_UNSIGNED_INT,terrainDraw.index+range[0]);
            glPopMatrix();
        }
    }
}
static void lostBreakTank(SpaceVec base,float heading,float yaw,float pitch,SVec at){
    Matrix pose[12];
    memcpy(pose,lostVehicleBones,sizeof pose);
    /* The mesh is in hull coordinates. Apply barrel elevation about
       the trunnion before turret traverse about the ring. */
    for(int j=9;j>=7;j-=2){
        SpaceVec pivot=j==9?riverPivot:aatRing;
        Matrix turn;
        SVec angles={j==9?lroundf(651.89865f*pitch):0,j==7?lroundf(651.89865f*(heading-yaw)):0,0};
        buildEulerRotationMatrix(&turn,&angles);
        Vec v=transform(&turn,pivot.x,pivot.y,pivot.z);
        turn.t[0]=lroundf(pivot.x-v.x);
        turn.t[1]=lroundf(pivot.y-v.y);
        turn.t[2]=lroundf(pivot.z-v.z);
        for(int k=j;k<12;k++)composeBoneTransforms(pose+k,&turn,pose+k);
    }
    SpaceVec offset=spaceScale(spaceSub(riverSocket(base,0),base),1/riverScale);
    tdLaunch(tdSnapshot(&lostVehicle,TD_OBI,base,heading,riverScale),pose,
             spaceSub(offset,riverPivot),at,0,~0u);
    triggerBlast(&at);
}
static TdWreck *breakBike(SpaceVec base,float yaw,unsigned tick,SVec at,int withPilot){
    TdWreck *w=tdSnapshot(&lostVehicle,TD_OBI,base,yaw,lostBikeScale);
    tdLaunch(w,lostVehicleBones,scV(0,0,stapLift(tick)/lostBikeScale),at,1,
             withPilot?~0u:STAP_BIKE_PARTS);
    return w;
}
static void lostBreak(LostMission *m,const LostEnemy *e,int heavy){
    int index=e?(int)(e-m->enemy):0;
    int kind=e?e->kind:m->mode==LM_SWAMP?LM_SCOUT:LM_ARMOUR;
    SpaceVec base=e?e->p:m->craft;
    float yaw=e?e->bearing:m->heading;
    SpaceVec p=e?lostCentre(e):lostAbove(base,1.5f);
    SVec at={lroundf(p.x*TD_UNITS),lroundf(p.y*TD_UNITS),lroundf(p.z*TD_UNITS)};
    if(kind==LM_RIFLE){
        const TdPose *frame=lostFrame(LOST_DROID,e->walking,e->flash,m->tick+7*index);
        const EdPreview *mesh=&frame->mesh;
        const Matrix *bones=lostRifleBones[frame-lostPoses[LOST_DROID]];
        castDeath((CastPose){&lostRifle,bones,mesh,TD_OBI,base,yaw,lostScales[LOST_DROID]},at,heavy);
    }else if(kind==LM_SCOUT){
        breakBike(base,yaw,m->tick+15*index,at,e!=NULL);
        triggerBlast(&at);
    }else if(kind==LM_ARMOUR){
        lostBreakTank(base,e?3.14159265f:m->heading,e?yaw:m->turret,e?e->elevation:m->elevation,at);
    }else lostBreakGate(index,base,at);
    spaceCue(0x8116,.24f,sfClamp((p.x-m->p.x)*.06f,.85f),1);
}
static void lostWreckEffects(SpaceView v){
    tdBeginEffects(v);
    castArcs(NULL,1);
    drawSmoke();
    fxParticles();
    glPopMatrix();
    /* Hull fire uses the original local units and camera-facing sprites. */
    for(int i=0;i<TD_WRECKS;i++){
        const TdWreck *w=tdWreck+i;
        if(!w->count || w->model!=&lostVehicle || !lostVehicle.points[1])continue;
        SpaceVec right=lostRotate(v.right,-w->yaw),up=lostRotate(v.up,-w->yaw);
        fxRight=(Vec){right.x,right.y,right.z};
        fxUp=(Vec){up.x,up.y,up.z};
        glPushMatrix();
        glTranslatef(w->x,w->y,w->z);
        glRotatef(-57.29578f*w->yaw,0,0,1);
        glScalef(w->scale,w->scale,w->scale);
        drawHullFire(&w->part[0].pose,ticks-w->born,0,0);
        glPopMatrix();
    }
}
