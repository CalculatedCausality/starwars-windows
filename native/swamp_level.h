static MissionSpeech channelSpeech;
static int channelCued;
static void channelObjectives(LostMission *m){
    if(m->p.y>152 && !channelCued){
        channelCued=1;
        lostTalk(&channelSpeech,1273,570,0,0);
    }
    if(!m->aboard && !m->p.z && lostDistance(m->p,scV(0,182,0))<2.6f){
        lostTalk(&channelSpeech,569,0,0,0);
        m->ending=48;
    }
}
static LostMission channel;
static s16 channelEngine=-1;
static double channelRate;
static unsigned channelFallen,channelDismounted;
static int channelAboard(void){return channel.aboard;}
// The actor retains its script, collision and health. On the lethal hit
// return its rig to drawModels for the game's own falling animation.
static int channelScout(const Actor *a){
    return channel.mode && a && a->number>=2 && a->number<16 && a->health>0 &&
           !(channelDismounted&(1u<<a->number));
}
static void channelStart(void){
    char error[160];
    CHECK(riverCastLoad(error,lostBakeBike));
    channel=(LostMission){.mode=LM_SWAMP,.craft={0,3.9f,0},.hull=100,.health=100};
    channelFallen=channelDismounted=0;
    tdClearDebris();
}
static void channelTick(Player *p){
    LostMission *m=&channel;
    tdDropPieces();
    if(!ticks){
        CHECK(mission.hasFloor && D_8009A9A0->spawnCount==20);
        channelCued=0;
        lostTalk(&channelSpeech,2615,0,0,0);
    }
    // Like the river's waiting party, keep the companions visible and
    // outside combat. Stray bolts must never remove the reunion target.
    const int party[]={0,1,18,19};
    for(int i=0;i<4;i++){
        Actor *a=getActorBySpawnIndex(party[i]);
        if(a && a->state==ACTOR_ACTS)suspendActor(a);
    }
    for(int i=2;i<18;i++){
        Actor *a=getActorBySpawnIndex(i);
        if(a && i<16 && (a->health<=0 || a->state==ACTOR_SHOCKED) &&
           !(channelDismounted&(1u<<i))){
            channelDismounted|=1u<<i;
            SVec at=a->at;
            SpaceVec base=scV(at.x/128.f,at.y/128.f,(at.z-mission.floor)/128.f);
            at.z+=195;
            TdWreck *w=breakBike(base,-a->angle/651.89865f,ticks+15*i,at);
            if(breakTrace)printf("STAP %u rider %d bike parts %d\n",ticks,i,w->count);
            if(a->body){
                a->body->radius=a->kind->radius;
                a->body->height=a->kind->height;
            }
        }
        // The mounted silhouette includes the footboard and steering vanes.
        // Use the original 1.14 m contact distance including the bolt.
        if(channelScout(a) && a->body){
            a->body->radius=146-shotKinds[TRIPOD_SHOT].radius;
            a->body->height=2*195;
        }
        if(a && a->health<=0 && !(channelFallen&(1u<<i))){
            channelFallen|=1u<<i;
            m->kills++;
        }
    }
    if(p->dead || D_800B2F10->health<=0 || levelFailed() || p->mode!=PLAYER_PLAYS)return;
    if(!m->aboard)m->p=scV(p->at.x/128.f,p->at.y/128.f,(p->at.z-mission.floor)/128.f);
    lostSay(&channelSpeech);
    if(!m->ending && !channelSpeech.dialogue[channelSpeech.line] &&
       (m->aboard || (getActorBySpawnIndex(0) && getActorBySpawnIndex(1))))
        channelObjectives(m);
    if(m->ending && !channelSpeech.dialogue[channelSpeech.line] && !--m->ending){
        printf("Swamp reunion at tick %u health %d kills %d shots %d\n",
               ticks,D_800B2F10->health,m->kills,m->shots);
        missionDo(&(MissionAction){.type=DO_WIN});
    }
}
static SVec channelPoint(SpaceVec p){
    return (SVec){lroundf(p.x*128),lroundf(p.y*128),mission.floor};
}
static float channelScore(Actor *a,SpaceVec from,SpaceVec dir,SpaceVec p,float range){
    SpaceVec d=spaceSub(p,from);
    if(d.y<0 || range>32*128 || fabsf(d.x)>6*128+.64f*d.y)return 0;
    float len=range/128;
    if(lostCoverRay(LM_SWAMP,spaceScale(from,1.f/128),sfUnit(d),len)<=len)return 0;
    return 40-len-.35f*fabsf(d.x)/128;
}
static void channelGuns(LostMission *m,int attack){
    if(m->gun)m->gun--;
    if(!attack || m->gun)return;
    SpaceVec sight=scV(m->craft.x*128,m->craft.y*128,mission.floor+1.6f*128);
    int target,other;
    float speed=lostSpeed[LM_BLUE]*128*30;
    SpaceVec aim=vehicleAim(sight,spaceForward(m->heading,0),45*128,speed,
                            0,channelScore,-1,&target);
    // Two hits in the same tick only hurt a rider once. Cover a second
    // rider with the other gun when both are in the forward arc.
    SpaceVec second=vehicleAim(sight,spaceForward(m->heading,0),45*128,speed,
                               0,channelScore,target,&other);
    for(int side=-1;side<=1;side+=2){
        SpaceVec to=side>0 && other>=0?second:aim;
        to.z-=mission.floor;
        SpaceVec from=lostSTAPMuzzle(m->craft,m->heading,m->lean,side,ticks);
        SVec muzzle=channelPoint(from);
        muzzle.z+=lroundf(128*from.z);
        SpaceVec d=spaceSub(spaceScale(to,1.f/128),from);
        Shot *bolt=fireMountedBarrel(&muzzle,floatHeading(d.z*128,hypotf(d.x,d.y)*128),
                                     floatHeading(-d.x*128,d.y*128));
        if(!bolt)continue;
        // Keep the STAP's muzzle velocity. The ordinary tripod bolt is
        // barely faster than a boosting rider, bunching hits into one tick.
        float scale=speed/shotKinds[TRIPOD_SHOT].speed;
        bolt->speed.x=lroundf(bolt->speed.x*scale);
        bolt->speed.y=lroundf(bolt->speed.y*scale);
        bolt->speed.z=lroundf(bolt->speed.z*scale);
        m->shots++;
    }
    m->gun=5;
}
static int channelPilot(Player *p,int use){
    LostMission *m=&channel;
    // The normal player process owns checkPlayerDeath and the animation.
    // Hand control back on zero health, before the dead flag is set.
    if(p->dead || D_800B2F10->health<=0){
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
    channelGuns(m,key.attack);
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
    tdDrawDebris(NULL,1);
    lostSTAP(channel.craft,channel.heading,channel.lean,channel.aboard,ticks);
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        if(!channelScout(a) || !a->body || !(a->body->flags&BODY_THERE))continue;
        SpaceVec at=scV(a->at.x/128.f,a->at.y/128.f,(a->at.z-mission.floor)/128.f);
        if(fabsf(at.y-eye.y/128.f)<48)lostScout(at,-a->angle/651.89865f,ticks+15*a->number);
    }
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT);
    glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    lostShadow(channel.craft,1.38f);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    channel.tick=ticks;
    lostWake(&channel,(SpaceView){.right=spaceRight(0),.up=spaceUp(0,pitch)});
    glPopAttrib();
    glPopMatrix();
}
// Keep the LVL collision deck in engine units. Append the authored SWAMP
// quads with their original vertex colours, UVs and section boundaries.
static void channelBuild(void){
    unsigned start=vertices;
    riverGroups=0;
    channelScenery();
    riverGroup[riverGroups-1].end=vertices;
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
