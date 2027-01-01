static LostMission channel;
static s16 channelEngine=-1;
static double channelRate;
static int channelAboard(void){return channel.aboard;}
static void channelStart(void){
    char error[160];
    CHECK(riverCastLoad(error,lostBakeBike));
    channel=(LostMission){.mode=LM_SWAMP,.craft={0,3.9f,0},.hull=100,.health=100};
}
static SVec channelPoint(SpaceVec p){
    return (SVec){lroundf(p.x*128),lroundf(p.y*128),mission.floor};
}
static int channelPilot(Player *p,int use){
    LostMission *m=&channel;
    if(p->dead){
        if(m->aboard)stopSoundChannel(channelEngine);
        m->aboard=0;
        return 0;
    }
    if(!m->aboard){
        m->p=scV(p->at.x/128.f,p->at.y/128.f,(p->at.z-mission.floor)/128.f);
        m->chase=fmaxf(0,m->chase-.072f);
        if(!(use || (D_80086814&ACTION_JUMP)) ||
           !rideReady(p,scV(0,0,mission.floor)) || !lostBoard(m))return 0;
        // Keep the one live player body as the projectile target.
        rideBoard(p,0);
    }else if(use && fabsf(m->craft.x)<8){
        LostMission trial=*m;
        if(lostBoard(&trial)){
            SVec at=channelPoint(trial.p);
            if(abs(at.x)<1080 && rideClear(at,60) && fieldFloor(at.x,at.y)==mission.floor){
                *m=trial;
                rideExit(p,at);
                stopSoundChannel(channelEngine);
                rideCamera(p,0,-.39f);
                return 1;
            }
        }
    }
    LostInput key={.dx=(stickX<0)-(stickX>0),.dy=(stickY>0)-(stickY<0),
                   .hold=!!(D_80086814&ACTION_JUMP),.attack=!!(D_80086814&ACTION_ATTACK)};
    lostMove(m,key);
    p->at=p->to=channelPoint(m->craft);
    p->hurt=max(0,p->hurt-D_800B7780);
    rideEngine(&channelEngine,&channelRate,59,48,.8+spaceLength(m->velocity));
    rideCamera(p,0,-.26f);
    return 1;
}
static void channelView(void){
    SVec p=D_8007A7A8->at;
    float chase=channel.chase,y=p.y/128.f-5.7f-1.35f*chase;
    float x=swampCentre(y)+sfClamp(p.x/128.f-swampCentre(y),swampWidth(y)-2);
    eye=(Vec){128*x,128*y,mission.floor+128*(4.45f+.28f*chase)+.32f*(p.z-mission.floor)};
    yaw=0;pitch=-.39f+.13f*chase;
}
static void channelDraw(void){
    glPushMatrix();
    glTranslatef(0,0,mission.floor);glScalef(128,128,128);
    lostSTAP(channel.craft,channel.heading,channel.lean,channel.aboard,ticks);
    glPopMatrix();
}
// Keep the LVL collision deck in engine units. Append the authored SWAMP
// quads with their original vertex colours, UVs and section boundaries.
static void channelBuild(void){
    unsigned start=vertices;
    riverGroups=0;
    lostBuild(LM_SWAMP);
    for(unsigned i=start;i<vertices;i++){
        Vec *p=&mesh[i].p;
        p->x*=128;p->y*=128;p->z=p->z*128+D_8009A9A0->cameraAt.z;
    }
}
static void channelOpaque(void){
    SVec p=D_8007A7A8->at;
    for(int i=0;i<riverGroups;i++){
        RiverGroup g=riverGroup[i];
        if(g.hi*128<eye.y-256 || g.lo*128>eye.y+76*128)continue;
        if(i>=swampIslands && i<swampIslands+lostObstacles(LM_SWAMP)){
            const float *t=swampTrees[i-swampIslands];
            if(t[1]*128<p.y && fabsf(t[0]*128-p.x)<(t[2]+.8f)*128)continue;
        }
        worldOpaque(&terrainDraw,mesh,g.first,g.end-g.first);
    }
}
