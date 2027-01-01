#pragma once

// Shot callbacks from object1.c (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
// The native renderer replaces the packet passes. Only homing still runs on
// ACT_FRAME; the other callbacks leave even their trail and wave state alone.
int aimAndDrawHomingLightningShot(Shot *shot,int action){
    if(action!=ACT_FRAME)return 0;
    Body *player=getTargetablePlayerBody();
    if(player){
        // Narrow the displacement before normalizing, including across map edges.
        s16 dx=player->x-shot->from.x;
        s16 dy=player->y-shot->from.y;
        s16 dz=player->z+player->height-8-shot->from.z;
        normalizeVectorAndGetLength(dx,dy,dz,&shot->speed);
    }
    return 0;
}

static int shotCanRicochet(Shot *shot){
    return shotSurfaceNormal.z<0xC00 && shot->bounces<8;
}

static void slowBouncingShot(Shot *shot){
    shot->speed.x=shot->speed.x*925>>10;
    shot->speed.y=shot->speed.y*925>>10;
    shot->speed.z=shot->speed.z*925>>10;
}

int handleThermalDetonatorShot(Shot *shot,int action){
    if(action!=ACT_BOUNCE || !shotCanRicochet(shot))return 0;
    slowBouncingShot(shot);
    return 1;
}

int handleGrenadeShot(Shot *shot,int action){
    if(action==ACT_BOUNCE){
        if(shotCanRicochet(shot)){
            slowBouncingShot(shot);
            return 1;
        }
    }else if(action!=ACT_HIT)return 0;

    // Consume all five random values even when the flyer pool is full.
    for(int i=0;i<12;i++){
        int size=(rand()&31)+32;
        int angle=rand()&0x1FF;
        SVec scatter={0};
        scatter.x=(rand()-0x4000)>>5;
        scatter.y=(rand()-0x4000)>>5;
        scatter.z=(rand()>>7)+422;
        int flyer=spawnFlyer(9,&shot->at,0x7F7F7F,0x7F7F7F,size,8,angle,angle+2048,
                              &scatter,&debrisAcceleration,NULL);
        if(flyer!=-1 && (i&1))startParticleSource(getActiveFlyer(flyer),NULL,grenadeSmokeKind,0);
    }
    spawnSparkBurst(4,&shot->at,128,1,256,1,1,0xFFFFFF,0x007FFF,2048);
    return 0;
}

void recordSpinShotTrailPoint(Shot *shot,int index){
    shot->own.trail.at[index]=(SVec){shot->at.x,shot->at.y,shot->at.z,shot->age};
}

static void stopShotMotion(Shot *shot){
    shot->speed.x=shot->speed.y=shot->speed.z=0;
}

int handleSpinShot(Shot *shot,int action){
    switch(action){
    case ACT_START:
        shot->own.trail.count=1;
        shot->own.trail.timer=256;
        recordSpinShotTrailPoint(shot,0);
        return 0;
    case ACT_BOUNCE:
        if(shot->bounces<8){
            int count=shot->own.trail.count;
            int index=count&7;
            int angle=(rand()&3)<<7;
            recordSpinShotTrailPoint(shot,index);
            shot->own.trail.timer=256;
            shot->own.trail.count=count+1;
            spawnFlyer(6,&shot->own.trail.at[index],0,0x7F7F7F,32,4,angle,angle+2048,NULL,NULL,NULL);
        }else stopShotMotion(shot);
        return 1;
    case ACT_HIT:
        stopShotMotion(shot);
        shot->body->what=0;
        shot->body->side=0;
        return 1;
    default:return 0;
    }
}

static void resetShotOrigin(Shot *shot){
    shot->time=0;
    shot->from.x=shot->at.x;
    shot->from.y=shot->at.y;
    shot->from.z=shot->at.z;
}

static int inBlastRadius(Vec point,Vec centre,int radius){
    Vec d=fxOffset(point,centre,-1);
    return d.x*d.x+d.y*d.y+d.z*d.z<=radius*radius;
}
static int lightningArea(Body *source,SVec *at){
    spawnSparkBurst(6,at,32,1,192,1,1,0x7F7F7F,0x3F3F3F,2048);
    int side=source->side;
    int hit=0;
    // Contact probes can supply a temporary body list.
    for(ListNode *node=D_8007A094->first;node;node=node->next){
        Body *target=(Body*)(node+1);
        if(target->what<=0 || target->what>=4 || target->what==side || !target->skeleton)continue;
        if(getScaledSquaredDistance(&target->x,&at->x)>64)continue;
        spawnShotLight(6,(SVec*)&source->x);
        lightningShock(target);
        startLightningBolt(source,target,0xFF7F3F,0,0x7F3F1F,0,0xC00);
        hit=1;
    }
    setCustomSoundParameter(3,0x1400);
    setCustomSoundParameter(0,255);
    playCustomSoundEffect(0,hit?0x8112:0x811B,NULL,&at->x,0x1826);
    return hit;
}
int handleLightningBallShot(Shot *shot,int action){
    if(action==ACT_BOUNCE){
        if(shotCanRicochet(shot))return 1;
    }else if(action!=ACT_HIT)return 0;
    stopShotMotion(shot);
    int hit=lightningArea(shot->body,&shot->at);
    shot->body->what=0;
    stopShotMotion(shot);
    resetShotOrigin(shot);
    shot->age=0;
    shot->lives=hit?2867:204;
    shot->flags=(shot->flags&~(SHOT_FALLS|SHOT_BOUNCES))|SHOT_NO_WALLS;
    return 1;
}

int handleMissileShot(Shot *shot,int action){
    if(action==ACT_TIME){
        u8 *smokeKind=shot->kind==SHOT_TANK?tankSmokeKind:missileSmokeKind;
        shot->own.smoke=startParticleSource(&shot->at,NULL,smokeKind,SOURCE_STAYS);
        shot->flags&=~SHOT_ACTS;
        resetShotOrigin(shot);
    }else if(action==ACT_END && shot->own.smoke){
        stopParticleSource(shot->own.smoke);
    }
    return 0;
}

int handleExplosionSphereShot(Shot *shot,int action){
    if(action==ACT_START)spawnSparkBurst(32,&shot->at,0,3,128,1,1,0xFFFFFF,0xFF7F00,2350);
    return 0;
}

void setForceWaveSize(Shot *shot,int size){
    shot->own.size=size;
}

static void prepareForceWave(void){
    for(int row=0;row<4;row++){
        for(int col=0;col<9;col++){
            int y=row*64-256+forceWaveOffsets[col]*6;
            forceWavePoints[row][col]=(SVec){col*64-256,y,0,0};
        }
    }
    // Only the player's palette is cleared in full.
    fillMemoryBytes(forceWaveColors[0],0,sizeof forceWaveColors[0]);
    for(int evil=0;evil<2;evil++){
        s32 *colors=forceWaveColors[evil];
        for(int i=10;i<17;i++)colors[i]=evil?0x102030:0x403020;
        for(int i=20;i<25;i++)colors[i]=evil?0x304080:0x706050;
        for(int i=29;i<34;i++)colors[i]=0;
        colors[19]=colors[25]=evil?0x1F2F6F:0x3F2F4F;
    }
    forceWavePending=0;
}

int handleForceWaveShot(Shot *shot,int action){
    if(action==ACT_FRAME)return 0;
    if(forceWavePending)prepareForceWave();
    if(action==ACT_START && shot->kind==SHOT_EVIL_FORCE)setForceWaveSize(shot,4096);
    return 0;
}
