// The shot matrix keeps the barrel position. `from` moves forward when
// the motor ignites, so using it would leave a gap at the tank.
static void missileExhaust(const Shot *s,Vec nozzle){
    Vec muzzle=transform(&s->matrix,0,0,0);
    Vec travel=fxOffset(nozzle,muzzle,-1);
    float distance=sqrtf(travel.x*travel.x+travel.y*travel.y+travel.z*travel.z);
    if(distance<1)return;
    float flash=max(0.f,1-s->age/1100.f);
    if(flash>0){
        fxGlow(muzzle,112,0x217dff,flash);
        fxGlow(muzzle,49,0xc7ffff,flash);
    }
    if(s->kind!=SHOT_TANK)return; // player missiles already emit their own smoke
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    // Anchor puffs in world space. The oldest rise and disperse first.
    for(float d=max(0.f,16*ceilf((distance-1500)/16));d<distance;d+=16){
        float age=(distance-d)/1500;
        Vec p=fxOffset(muzzle,travel,d/distance);
        p.z+=age*(18*age+6*sinf(.051f*d));
        p.y+=age*5*cosf(.034f*d);
        fxGlow(p,14+age*(35+9*sinf(.077f*d)),0xd6e1ec,.48f*(1-age));
    }
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
}

// effects.c emitAndUpdateParticles: the EU missile source has no random
// offsets or velocity. Keep one batch per age so smoke survives impact
// and a redraw never moves the trail or touches the game's random stream.
typedef struct {
    Vec *points;
    unsigned born,count,capacity,phase;
} MissileSmoke;
static MissileSmoke missileSmoke[SMOKE_FRAMES];
static void emitMissileSmoke(const Shot *s){
    if(s->flags&(SHOT_ACTS|SHOT_GONE))return;
    static unsigned phase;
    MissileSmoke *batch=&missileSmoke[ticks%SMOKE_FRAMES];
    if(batch->born!=ticks){
        batch->born=ticks;
        batch->count=0;
        batch->phase=phase;
    }
    if(batch->count+3>batch->capacity){
        CHECK(batch->capacity<=UINT32_MAX/(2*sizeof(Vec)));
        unsigned n=batch->capacity?2*batch->capacity:12;
        Vec *points=realloc(batch->points,n*sizeof(Vec));
        CHECK(points);
        batch->points=points;
        batch->capacity=n;
    }
    // ACT_TIME creates the source at the current position. Never draw
    // a streak back along the initial unpowered part of the flight.
    Vec at=fxPoint(s->at);
    Vec last=s->time?(Vec){s->body->lastX,s->body->lastY,s->body->lastZ}:at;
    Vec delta=fxOffset(at,last,-1);
    for(int i=0;i<3;i++)batch->points[batch->count++]=fxOffset(last,delta,i/3.f);
    phase+=3;
}
static void smokeQuad(Vec p,int size,u32 color){
    int depth=fxDepth(p)-16;
    if(depth<=16 || depth>=1024)return;
    float half=(size*(lookupFixedCosine(512)>>1)>>12)/192.f;
    for(int k=0;k<4;k++){
        int u=k==1 || k==2,v=k>=2;
        glTexCoord2f(u,v);
        fxVertex(fxOffset(fxOffset(p,fxRight,u?-half:half),fxUp,v?half:-half),color,1);
    }
}
// Both use picture group 7. Batch by animation frame so a room full of
// particles needs at most sixteen texture binds, even during a firefight.
static void drawSmoke(void){
    int first[SMOKE_FRAMES]={0},next[PARTICLES_MOST];
    for(int i=0;i<fxCount;i++){
        int frame=fxCloud[i].picture;
        next[i]=first[frame];first[frame]=i+1;
    }
    int drawing=0;
    for(unsigned age=0;age<SMOKE_FRAMES;age++){
        int frame=SMOKE_FRAMES-1-age;
        const MissileSmoke *batch=missileSmoke+(ticks-age-1)%SMOKE_FRAMES;
        unsigned count=ticks-batch->born-1==age?batch->count:0;
        if(!count && !first[frame])continue;
        if(!drawing){
            glBlendFunc(GL_ONE_MINUS_DST_COLOR,GL_ONE);
            glEnable(GL_TEXTURE_2D);
            drawing=1;
        }
        int life=255-16*age,sway=63-(life>>2);
        int size=min(0xfffe,(life<128?life+32:287-life)*smokeSize);
        u32 color=stepMix(smokeColors[1],smokeColors[0],life<<4);
        glBindTexture(GL_TEXTURE_2D,fxPictures[FX_SMOKE+frame]);
        glBegin(GL_QUADS);
        for(int j=first[frame];j;j=next[j-1]){
            const Billboard *b=fxCloud+j-1;
            smokeQuad((Vec){b->x,b->y,b->z},b->size,b->color);
        }
        for(unsigned j=0;j<count;j++){
            Vec p=batch->points[j];
            unsigned a=batch->phase+j;
            p.x+=sway*fxParticleSine(a*64)>>10;
            p.y+=sway*fxParticleSine((a+2)*64)>>10;
            smokeQuad(p,size,color);
        }
        glEnd();
    }
    if(drawing){
        glDisable(GL_TEXTURE_2D);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    }
}
