// Geonosis heavy infantry. The script identifies the actor; its spawn slot
// indexes a pose that can outlive both the actor and its collision body.
typedef struct {
    SVec at;
    int active,angle,clip,enemy;
    float phase;
    unsigned ready,scan;
} Assault;
static Assault *assaults;

static int assaultRequired(void){
    if(battlefield!=4)return 0;
    Level *l=D_8009A9A0;
    for(int i=0;i<l->spawnCount;i++){
        Spawn *s=l->spawns[i];
        CHECK(s->script<l->unk20);
        if(squadLabel(l->unk24[s->script],0,"b2"))return 1;
    }
    return 0;
}
static void assaultReset(void){
    free(assaults);
    assaults=NULL;
}
static int assaultBody(Body *b){
    return battlefield==4 && b->process==D_800B77F8 && b->actor &&
        b->actor->body==b && squadLabel(b->actor->script,0,"b2");
}
static Body *assaultEnemy(int id){
    Body *b=tankEnemy(id);
    return b && (id==TANK_PLAYER || troopSlot(b)>=0)?b:NULL;
}
static SVec assaultEye(SVec at){
    at.z+=208;
    return at;
}
static int assaultAcquire(Actor *a,int previous){
    int choice=TANK_NONE,best=INT_MAX;
    // Only the player and the six escort slots are valid targets.
    for(int id=TANK_PLAYER;id<6;id++){
        Body *b=assaultEnemy(id);
        if(!b)continue;
        SVec p=tankAimPoint(b);
        int d=tankRange(a->at,p),score=d-(id==previous?384:0);
        if(d>3800 || score>=best || !tankSight(assaultEye(a->at),p))continue;
        best=score;choice=id;
    }
    return choice;
}
static int assaultCanAct(Actor *a){
    return a->health>0 && a->state==ACTOR_ACTS && !a->stateBefore &&
        !(a->flags&(ACTOR_PUSHED|ACTOR_FALLING|ACTOR_JUMPING|ACTOR_FLIES));
}
static void assaultMove(Actor *a){
    if(battlefield!=4 || !a->body || !squadLabel(a->script,0,"b2") ||
       (unsigned)a->number>=(unsigned)D_8009A9A0->spawnCount)return;
    if(!assaults){
        assaults=calloc(D_8009A9A0->spawnCount,sizeof *assaults);
        CHECK(assaults);
    }
    Assault *d=assaults+a->number;
    if(!d->active)*d=(Assault){.active=1,.at=a->at,.angle=a->angle,
        .enemy=TANK_NONE,.ready=ticks+18+(a->number*13)%32};
    a->body->weight=a->weight=max(512,a->weight);
    a->body->radius=64;
    a->body->height=236;
    if(!assaultCanAct(a))return;
    a->v.x=a->v.y=0;
    // Keep the same opponent through the entire wind-up and burst.
    if(d->clip!=U_FIRE && ticks>=d->scan){
        d->enemy=assaultAcquire(a,d->enemy);
        d->scan=ticks+8;
    }
    Body *b=assaultEnemy(d->enemy);
    if(!b)return;
    SVec p=tankAimPoint(b);
    int range=tankRange(a->at,p);
    int turn=tankWrap(tankAngle(a->at.x-p.x,p.y-a->at.y)-a->angle);
    a->turnSpeed=44;
    a->angleTo=(a->angle+tankLimit(turn,44))&4095;
    if(d->clip==U_FIRE || abs(turn)>320)return;
    if(range>=320 && range<=2460 && abs(turn)<=72 && ticks>=d->ready &&
       tankSight(assaultEye(a->at),p)){
        d->clip=U_FIRE;d->phase=0;
        d->ready=ticks+96;
        return;
    }
    // One 1.21 m stride in 36 ticks. Leave actual displacement to moveActor.
    int speed=range>1240?112:range<480?-90:0;
    a->v.x=-lookupFixedSine(a->angleTo)*speed/4096;
    a->v.y=lookupFixedCosine(a->angleTo)*speed/4096;
}

static SVec assaultMuzzle(const Assault *d){
    Unit *u=units+ASSAULT_DROID;
    unitPose(u,U_FIRE,d->phase);
    for(unsigned j=0;j<u->count;j++){
        if(strcmp(u->parts[j].info.name,"Barrel"))continue;
        const float *m=u->pose[j].m;
        float t=d->angle/651.89865f,c=cosf(t),s=sinf(t);
        return (SVec){d->at.x+lroundf(unitScale*(m[12]*c-m[13]*s)),
                      d->at.y+lroundf(unitScale*(m[12]*s+m[13]*c)),
                      d->at.z+lroundf(unitScale*m[14])};
    }
    CHECK(!"missing B2 Barrel");
    return d->at;
}
static void assaultFire(Actor *a,const Assault *d){
    Body *b=assaultEnemy(d->enemy);
    if(!b)return;
    SVec p=tankAimPoint(b),m=assaultMuzzle(d);
    int yaw=tankAngle(m.x-p.x,p.y-m.y),range=tankRange(m,p);
    int up=tankAngle(p.z-m.z,range);
    if(range<160 || range>2600 || abs(tankWrap(yaw-d->angle))>160 || abs(up)>360 ||
       !tankSight(assaultEye(d->at),m) || !tankSight(m,p))return;
    enum { B2_BLASTER=1 }; // Standard baron bolt (droids.py).
    if(D_80079354[B2_BLASTER].flags&SHOT_UP)up-=96;
    Shot *shot=fireShot(B2_BLASTER,&m,up,yaw,a->what);
    if(!shot)return;
    CHECK(shot->from.x==m.x && shot->from.y==m.y && shot->from.z==m.z);
    shot->body->unk80=a->number;
    shot->body->target=b;
    if(d->enemy==TANK_PLAYER)D_800B88A0[3]++;
    if(getenv("TPM_ASSAULT_TRACE"))
        printf("assault %d tick %u frame %d target %d muzzle %d,%d,%d\n",
            a->number,ticks,(int)d->phase,d->enemy,m.x,m.y,m.z);
}
static void assaultTick(void){
    if(battlefield!=4 || !assaults)return;
    Unit *u=units+ASSAULT_DROID;
    for(int i=0;i<D_8009A9A0->spawnCount;i++){
        Assault *d=assaults+i;
        if(!d->active)continue;
        if(d->clip==U_DOWN){
            d->phase=fminf(d->phase+1,u->clips[U_DOWN].info.count-1);
            continue;
        }
        Spawn *spawn=D_8009A9A0->spawns[i];
        Actor *a=spawn->actor;
        if(!a && spawn->made!=2){*d=(Assault){0};continue;}
        float step=a?squadDistance(a->at,d->at):0;
        if(a){d->at=a->at;d->angle=a->angle;}
        if(!a || a->health<=0 || a->state==ACTOR_DIES || a->state==ACTOR_DEAD){
            d->clip=U_DOWN;d->phase=0;
            spawnImpactEffectAtCoords(0,d->at.x,d->at.y,d->at.z+174,1);
            if(getenv("TPM_ASSAULT_TRACE"))
                printf("assault %d tick %u death %d,%d,%d\n",i,ticks,d->at.x,d->at.y,d->at.z);
            continue;
        }
        // Sample after collision and turning, at the pose drawn this tick.
        if(d->clip==U_FIRE && assaultCanAct(a) && ++d->phase<u->clips[U_FIRE].info.count-1){
            if(d->phase==12 || d->phase==18 || d->phase==24)assaultFire(a,d);
            continue;
        }
        int clip=step>1?U_WALK:U_IDLE;
        if(clip!=d->clip){d->clip=clip;d->phase=0;}
        const ClipInfo *info=&u->clips[clip].info;
        float last=info->count-1;
        d->phase=fmodf(d->phase+(clip==U_WALK?step*last/(unitScale*info->stride):1),last);
    }
}
static void drawAssault(void){
    if(battlefield!=4 || !assaults)return;
    Unit *u=units+ASSAULT_DROID;
    glPushAttrib(GL_ENABLE_BIT|GL_LIGHTING_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glEnableClientState(GL_NORMAL_ARRAY);
    unitLights();
    for(int i=0;i<D_8009A9A0->spawnCount;i++){
        const Assault *d=assaults+i;
        if(!d->active)continue;
        unitPose(u,d->clip,d->phase);
        float burn=d->clip==U_DOWN?fminf(1,d->phase/30):0;
        const GLfloat tint[]={1-.65f*burn,1-.72f*burn,1-.77f*burn,1};
        glMaterialfv(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE,tint);
        glPushMatrix();
        glTranslatef(d->at.x,d->at.y,d->at.z);
        glRotatef(d->angle*(360.f/4096),0,0,1);
        glScalef(unitScale,unitScale,unitScale);
        unitDraw(u,0);
        glPopMatrix();
    }
    glPopClientAttrib();
    glPopAttrib();
}
