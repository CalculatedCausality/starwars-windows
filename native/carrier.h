// BATTLE only. The two banks share eight physical hooks on the carriage.
// Run after the recovered actor pass, before shots and poses.
Actor *createActorFromSpawn(Spawn *,int,int);
int playBodyAnimation(Body *,int,int);
int findSphereSweepHitFace(SVec *,SVec *,int,int,int,int,int);

static Actor *battleCarrier(void){
    Level *l=D_8009A9A0;
    if(battlefield!=1 || !l || l->spawnCount<=17)return NULL;
    Actor *a=l->spawns[17]->actor;
    if(!a || !a->body || a->spawn->wayCount!=2 || _stricmp(a->kind->name,"mtt.baf"))return NULL;
    return a;
}

// Part 0 bounds after bones 0 and 1, facing west: local X -1153..1879,
// Y -421..411, Z 81..1401. Keep the rack outside this solid hull.
static Face carrierWall={.flags=3|FACE_TWO_SIDES};
static Face *carrierSweep(Vec start,Vec dir,int radius,int mask,float *best){
    Actor *a=battleCarrier();
    if(!a || a->health<=0 || (mask && !(mask&carrierWall.flags)))return NULL;
    float p[]={start.x-a->at.x-363,start.y-a->at.y+5,start.z-a->at.z-741};
    float v[]={dir.x,dir.y,dir.z},extent[]={1516+radius,416+radius,660+radius};
    float enter=-1,leave=1;
    int axis=-1;
    for(int i=0;i<3;i++){
        if(!v[i]){
            if(fabsf(p[i])>extent[i])return NULL;
            continue;
        }
        float t=-p[i]/v[i],span=extent[i]/fabsf(v[i]);
        if(t-span>enter){enter=t-span;axis=i;}
        leave=fminf(leave,t+span);
    }
    // Let probes starting inside escape, including the MTT's own probes.
    if(enter<0 || enter>leave || enter>=*best)return NULL;
    int n=v[axis]>0?-4096:4096;
    nativeNormal=(SVec){axis==0?n:0,axis==1?n:0,axis==2?n:0};
    *best=enter;
    return &carrierWall;
}

static AnimTrack *carrierTrack(Body *b){
    return &b->skeleton->anim->tracks[b->track];
}

static int carrierSeat(int seat,int bank){
    Level *l=D_8009A9A0;
    int id=1+seat+8*bank;
    Spawn *s=l->spawns[id];
    if(s->actor || s->made==1)return 0;
    // A survivor can still be walking off either copy of this landing spot.
    Player *p=D_8007A7A8;
    if(abs(p->at.z-s->z)<=204 && hypotf(p->at.x-s->x,p->at.y-s->y)<p->body->radius+40)return 0;
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *b=(Actor*)(n+1);
        if(!b->body || b->body->skeleton->pieces || abs(b->at.z-s->z)>204)continue;
        if(hypotf(b->at.x-s->x,b->at.y-s->y)<b->body->radius+40)return 0;
    }
    return id;
}

static void carrierTick(void){
    Actor *a=battleCarrier();
    if(battlefield!=1 || D_8009A9A0->spawnCount<=17)return;
    Level *l=D_8009A9A0;
    // Riders finish their dismount even if the transport has been destroyed.
    for(int i=1;i<=16;i++){
        Actor *r=l->spawns[i]->actor;
        if(r && (r->flags&ACTOR_PICTURE) && r->label!=0 && r->body &&
           (r->anim==23 || r->anim==24)){
            r->flags&=~ACTOR_PICTURE;
            r->body->what=r->what;
        }
    }
    if(!a || a->health<=0)return;
    Body *b=a->body;
    AnimTrack *t=carrierTrack(b);
    if(b->anim==2){
        // Original approach: 416 units over 52 keys, then 88 over 24.
        float frame=t->time/4096.f;
        int stop=a->spawn->way[1].x;
        int x=frame<52?a->spawn->x-lroundf(8*frame):
            stop+lroundf(88*fmaxf(0,76-frame)/24);
        a->at.x=b->x=x;
    }
    // Latch permission through the entire 60-key reopening. Recheck the
    // actual seats on the first unload frame in case anyone walked back.
    int loading=b->anim==3 && !t->time;
    if(!loading && b->anim!=4)return;
    a->vars[0]=0;
    for(int seat=0;seat<8;seat++){
        int bank=a->vars[1];
        int id=carrierSeat(seat,bank);
        if(!id)id=carrierSeat(seat,1-bank);
        if(!id)continue;
        if(!loading){a->vars[0]=1;return;}
        Spawn *s=l->spawns[id];
        Actor *r=createActorFromSpawn(s,id,-1);
        if(!r)continue;
        s->made=1;
        // Start at full weight on exactly the carriage's first frame. Until
        // release the folded model is overhead, not a target on the ground.
        Body *p=r->body;
        p->x=p->lastX=s->x;p->y=p->lastY=s->y;p->z=p->lastZ=s->z;
        p->angles=p->lastAngles=r->lean;
        r->flags|=ACTOR_PICTURE;
        p->what=0;
        r->anim=r->animNext=23+seat/4;
        CHECK(playBodyAnimation(p,r->anim,2));
        carrierTrack(p)->marks|=MARK_HOLD;
    }
    if(loading)a->vars[1]^=1;
}

// --test-carrier only. Count actual newly occupied slots, not door cycles.
static struct {
    unsigned occupied,ever,waves,boarded,reused,kills,probes;
    int firstX,lastX,rootOffset;
} carrierProof;

static void testCarrierTick(void){
    Actor *a=battleCarrier();
    CHECK(a && a->health>0);
    Body *b=a->body;
    int x=b->x,root=b->skeleton->bones[1].t[0];
    if(!carrierProof.probes){
        carrierProof.firstX=carrierProof.lastX=x;
        carrierProof.rootOffset=root-x;
    }
    CHECK(a->at.x==x && root-x==carrierProof.rootOffset);
    CHECK(x<=carrierProof.lastX && carrierProof.lastX-x<=17);
    carrierProof.lastX=x;
    SVec front={x-1250,b->y,b->z+350},inside={x-1050,b->y,b->z+350};
    CHECK(findSphereSweepHitFace(&front,&inside,0,0,3,2,1)==(int)&carrierWall);
    CHECK(nativeContact.x==x-1153 && nativeNormal.x==-4096);
    carrierProof.probes++;
    unsigned now=0,seats=0;
    for(int id=1;id<=16;id++){
        Spawn *s=D_8009A9A0->spawns[id];
        Actor *r=s->actor;
        CHECK(a->spawn->others[id-1]==id && !(s->flags&SPAWN_ON));
        CHECK(r?(r->number==id && s->made==1):s->made!=1);
    }
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *r=(Actor*)(n+1);
        int id=r->number;
        if(id<1 || id>16)continue;
        if(r->state==ACTOR_DEAD){
            CHECK(r->spawn->actor!=r && r->body->skeleton->pieces && !r->body->what);
            continue;
        }
        unsigned bit=1u<<(id-1),seat=1u<<((id-1)%8);
        CHECK(!(now&bit) && r->spawn==D_8009A9A0->spawns[id] && r->spawn->actor==r);
        now|=bit;
        if(r->flags&ACTOR_PICTURE){
            CHECK(!(seats&seat) && r->body->anim==23+((id-1)%8)/4);
            CHECK(b->anim==3 && r->body->x==r->spawn->x && r->body->y==r->spawn->y);
            CHECK(carrierTrack(r->body)->time==min(carrierTrack(b)->time,(152+12*((id-1)%8/4))*4096));
            seats|=seat;
        }
        if(!(carrierProof.occupied&bit)){
            CHECK(r->flags&ACTOR_PICTURE);
            carrierProof.boarded++;
            if(carrierProof.ever&bit)carrierProof.reused++;
        }
    }
    if(now&~carrierProof.occupied)carrierProof.waves++;
    carrierProof.occupied=now;
    carrierProof.ever|=now;
    // Mixed losses in both banks after the second delivery. Use the game's
    // explosion contact and allow normal breakup and removal.
    if(carrierProof.waves<2 || b->anim!=4)return;
    static Body blast={.what=BODY_EXPLOSION,.side=BODY_PLAYER};
    Touch saved=D_800B77C4;
    Process *running=D_800B7790;
    D_800B7790=&enemies;
    for(int i=1;i<=16;i++){
        Actor *r=D_8009A9A0->spawns[i]->actor;
        if(!r || r->health<=0 || r->label<2 || ((i+(i-1)/8+carrierProof.waves)&1))continue;
        blast.x=r->at.x+64;blast.y=r->at.y;blast.z=r->at.z;
        D_800B77C4=(Touch){.who=r->body,.by=&blast,.what=BODY_EXPLOSION};
        handleActorTouch();
        if(r->health<=0)carrierProof.kills++;
    }
    D_800B77C4=saved;
    D_800B7790=running;
}

static void verifyCarrier(void){
    printf("MTT waves=%u boarded=%u reused=%u test kills=%u x=%d..%d collision probes=%u\n",
        carrierProof.waves,carrierProof.boarded,carrierProof.reused,carrierProof.kills,
        carrierProof.firstX,carrierProof.lastX,carrierProof.probes);
    CHECK(carrierProof.firstX==632 && carrierProof.lastX==128);
    CHECK(carrierProof.waves>=3 && carrierProof.boarded>16 && carrierProof.reused && carrierProof.kills);
}
