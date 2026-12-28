// Standalone battle armour. Keep the battery's death script, but omit its
// SHOOT step: actor3's shootBigGun would reacquire WHOM_1 and snap the turret.
// The controller runs before moveActor, so a shot leaves the last displayed
// pose and the next pose incorporates the collision-resolved hull movement.
enum { TANK_NONE=-2, TANK_PLAYER=-1 };
typedef struct {
    int active,enemy,hp,flank,yaw,pitch,blocked;
    unsigned frame,scan,reload,evade,seen,reverse;
    SVec start,last,firstMuzzle;
    int travel,traverse,shots,muzzleTravel,locks;
} TankPilot;
static TankPilot *tankPilots;
static int tankSlots;

// Also called at the start of actor3's WHAT_TANK branch.
int nativeTankControls(Actor *a){
    // actor2 maps spawn type 8 to actor side 2.
    return (battlefield==1 || battlefield==2 || battlefield==4) && a->spawn && a->spawn->what==8 &&
        a->body && a->body->skeleton && a->kind && !_stricmp(a->kind->name,"tank.baf");
}
static int tankAngle(float y,float x){
    return (int)lroundf(651.8986469f*atan2f(y,x));
}
static int tankWrap(int angle){return ((angle+2048)&4095)-2048;}
static int tankLimit(int n,int limit){return max(-limit,min(n,limit));}
static int tankRange(SVec p,SVec q){return (int)hypotf(p.x-q.x,p.y-q.y);}
static SVec tankJoint(Actor *a,int bone){
    Matrix *m=a->body->skeleton->bones+bone;
    return (SVec){m->t[0],m->t[1],m->t[2]};
}
// Keep spawn numbers across ticks, never a pointer into the actor list.
static Body *tankEnemy(int id){
    if(id==TANK_PLAYER){
        Player *p=D_8007A7A8;
        return p && !p->dead && p->mode==PLAYER_PLAYS && D_800B2F10->health>0?p->body:NULL;
    }
    if((unsigned)id>=tankSlots)return NULL;
    Actor *a=D_8009A9A0->spawns[id]->actor;
    if(!a || !a->body || a->health<=0 || a->stateBefore || a->state==ACTOR_HALTED ||
       a->state==ACTOR_DEAD || a->state==ACTOR_DIES || !(a->body->flags&BODY_THERE) ||
       (a->flags&ACTOR_PLAYER) || (a->body->side!=1 && a->what!=9))return NULL;
    return a->body;
}
static SVec tankAimPoint(Body *b){
    return (SVec){b->x,b->y,b->z+max(32,b->height/2)};
}
// Reserve the MTT's long axis including its extended rack. Its disc body
// is only 64 units in radius, much smaller than the transport.
static float tankCarrierGap(Actor *carrier,SVec p){
    float dx=p.x-carrier->at.x,dy=p.y-carrier->at.y;
    float x=-lookupFixedSine(carrier->angle)/4096.f,y=lookupFixedCosine(carrier->angle)/4096.f;
    float along=fmaxf(-1100,fminf(2050,x*dx+y*dy));
    return hypotf(dx-x*along,dy-y*along)-490;
}
static int tankCarrier(Actor *a){
    return a->kind && !_strnicmp(a->kind->name,"mtt.",4);
}
static int tankSight(SVec from,SVec to){
    // Include terrain crests as well as solid walls and moving cover.
    if(findSphereSweepHitFace(&from,&to,0,0,0,2,1))return 0;
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *c=(Actor*)(n+1);
        if(!tankCarrier(c) || !c->body || c->health<=0)continue;
        int steps=tankRange(from,to)/200+1;
        for(int i=0;i<=steps;i++){
            SVec p={from.x+(to.x-from.x)*i/steps,from.y+(to.y-from.y)*i/steps,
                    from.z+(to.z-from.z)*i/steps};
            if(p.z<c->at.z+950 && tankCarrierGap(c,p)<0)return 0;
        }
    }
    return 1;
}
static void tankAcquire(Actor *a,TankPilot *t,SVec eye){
    int range=walkerOf(a)?7600:5400,drop=walkerOf(a)?2600:1800;
    int choice=TANK_NONE,best=INT_MAX;
    // Test the incumbent first; only cast rays for challengers that can win.
    for(int i=-2;i<tankSlots;i++){
        int id=i==-2?t->enemy:i;
        if(id==TANK_NONE || (i!=-2 && id==t->enemy))continue;
        Body *b=tankEnemy(id);
        if(!b)continue;
        SVec p=tankAimPoint(b);
        int d=tankRange(a->at,p);
        if(d>range || abs(p.z-eye.z)>drop)continue;
        int bearing=tankAngle(eye.x-p.x,p.y-eye.y);
        int score=d+abs(tankWrap(bearing-a->angle-t->yaw))/3;
        if(id==t->enemy)score-=520;
        if(id==TANK_PLAYER)score-=410;
        if(score>=best || !tankSight(eye,p))continue;
        best=score;choice=id;
    }
    if(choice!=t->enemy && choice!=TANK_NONE)t->locks++;
    t->enemy=choice;
    t->scan=ticks+12;
}
static void tankThink(void){
    if(battlefield!=1 && battlefield!=2 && battlefield!=4)return;
    if(!tankPilots){
        tankSlots=D_8009A9A0->spawnCount;
        tankPilots=calloc(tankSlots,sizeof *tankPilots);
        CHECK(tankPilots);
    }
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        if(!nativeTankControls(a) || a->health<=0 || (unsigned)a->number>=tankSlots)continue;
        TankPilot *t=tankPilots+a->number;
        if(!t->active || t->frame+1!=ticks){
            *t=(TankPilot){.active=1,.enemy=TANK_NONE,.start=a->at,.hp=a->health,
                .flank=a->at.y<-10240?1:-1,.reload=ticks+24+a->number%17,.reverse=ticks+125};
        }
        t->frame=ticks;
        int moved=tankRange(a->at,t->start);
        t->travel=max(t->travel,moved);
        if(a->health<t->hp){
            t->evade=ticks+48;t->scan=ticks;
            if(ticks+60>=t->reverse)t->flank=-t->flank;
            t->reverse=ticks+100;
        }
        t->hp=a->health;
        if(ticks>=t->reverse){t->flank=-t->flank;t->reverse=ticks+105+a->number%45;}
        if(a->state!=ACTOR_ACTS)continue;
        // GARDEN rig: 7 is a pivot without a mesh (the recovered part
        // centre lookup falls back to the hull there), 8 pitches the
        // barrel, 11 is the kind-28 muzzle; 10 is its unrolled parent.
        CHECK(a->kind->model.boneCount>11 && a->bones[0]==7 && a->bones[1]==8 &&
              a->bones[2]==11 && a->kind->model.bones[11].kind==28);
        SVec eye=tankJoint(a,7);
        eye.z+=64;
        Walker *w=walkerOf(a);
        if(w)eye=(SVec){a->at.x,a->at.y,a->at.z+(w->kind==TRANSPORT?1900:850)};
        Body *b=tankEnemy(t->enemy);
        if(ticks>=t->scan || (t->enemy!=TANK_NONE && !b)){
            tankAcquire(a,t,eye);
            b=tankEnemy(t->enemy);
        }
        if(b){
            SVec p=tankAimPoint(b);
            if(tankRange(a->at,p)<=(w?7600:5400) && tankSight(eye,p)){
                t->last=p;t->seen=ticks+1;
            }else{
                t->enemy=TANK_NONE;t->scan=ticks+1;
            }
        }
    }
}

static int missionKeeps(int id,float x,float y,float r);
static int tankClear(Actor *a,SVec to){
    Walker *w=walkerOf(a);
    int r=w?(w->kind==TRANSPORT?700:300):max(384,a->body->radius);
    if(battlefield==1){
        if(to.x<-11264+r || to.x>5120-r || to.y<-16384+r || to.y>-4096-r)return 0;
        for(int side=-1;side<=1;side+=2){
            SVec shield={-4660,-10240+side*1220,0};
            if(tankRange(to,shield)<1550+r && tankRange(to,shield)<=tankRange(a->at,shield))return 0;
        }
    }else if(battlefield==4){
        if(!missionKeeps(a->number,to.x,to.y,r))return 0;
    }else if(abs(to.x)>5120-r || abs(to.y)>3072-r)return 0;
    if(tankRange(to,D_8007A7A8->at)<r+125 &&
       tankRange(to,D_8007A7A8->at)<=tankRange(a->at,D_8007A7A8->at))return 0;
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *o=(Actor*)(n+1);
        if(o==a || !o->body || !(o->body->flags&BODY_THERE) || o->health<=0 ||
           abs(o->at.z-to.z)>600 || (w && !nativeTankControls(o)))continue;
        if(tankCarrier(o)){
            float gap=tankCarrierGap(o,to);
            if(gap<r+36 && gap<=tankCarrierGap(o,a->at))return 0;
            continue;
        }
        int clearance=r+o->body->radius+(nativeTankControls(o)?160:72);
        int dx=to.x-o->at.x,dy=to.y-o->at.y;
        if(abs(dx)>=clearance || abs(dy)>=clearance)continue;
        // Permit only separating motion when another unit crowds the hull.
        if(dx*dx+dy*dy<clearance*clearance && tankRange(to,o->at)<=tankRange(a->at,o->at))return 0;
    }
    // Probe the leading edge and both corners. moveActor still performs
    // the final body, wall, ground and slope tests on the real step.
    float dx=to.x-a->at.x,dy=to.y-a->at.y,len=fmaxf(1,hypotf(dx,dy));
    for(int side=-1;side<=1;side++){
        SVec edge=to;
        edge.x+=lroundf((dx-side*dy)*r/len*(side?.7071f:1.f));
        edge.y+=lroundf((dy+side*dx)*r/len*(side?.7071f:1.f));
        if(findSphereSweepHitFace(&a->at,&edge,145,0,3,2,1))return 0;
    }
    return 1;
}

static void tankDrive(Actor *a,TankPilot *t){
    int contact=t->seen && ticks+1-t->seen<120;
    SVec goal=contact?t->last:t->start;
    // Walkers march on the player when nobody is in sight.
    if(walkerOf(a) && !contact){goal=D_8007A7A8->at;contact=1;}
    // When the pass is screened by rock stacks, probe the centre lane
    // and return to the spawn sector until a sight line opens.
    if(!contact && battlefield==2 && (ticks/240)%2==0)goal.y=0;
    float x=goal.x-a->at.x,y=goal.y-a->at.y,d=fmaxf(1,hypotf(x,y));
    float advance=d>3200?270:d<1950?-245:0;
    float drift=t->flank*(t->enemy==TANK_NONE?210:145);
    if(ticks<t->evade){advance=-200;drift=t->flank*250;}
    if(!contact){advance=d>160?165:0;drift=0;}
    a->v.x=a->v.y=0;
    if(!advance && !drift)return;
    float vx=(advance*x-drift*y)/d,vy=(advance*y+drift*x)/d;
    // Angle the hull into the drift; the gun must traverse against it.
    int turn=tankWrap(tankAngle(-x,y)+(drift?t->flank*180:0)-a->angle);
    a->turnSpeed=9;
    a->angleTo=(a->angle+tankLimit(turn,9))&4095;
    static const float turns[][2]={{1,0},{.866f,.5f},{.866f,-.5f},{.5f,.866f},
        {.5f,-.866f},{0,1},{0,-1},{-.707f,.707f},{-.707f,-.707f},{-1,0}};
    for(unsigned i=0;i<sizeof turns/sizeof *turns;i++){
        float c=turns[i][0],s=turns[i][1]*t->flank;
        int u=lroundf(c*vx-s*vy),v=lroundf(s*vx+c*vy);
        SVec to=a->at;
        to.x+=u*D_800B7780>>12;to.y+=v*D_800B7780>>12;
        if(!tankClear(a,to))continue;
        a->v.x=u;a->v.y=v;
        return;
    }
    if(++t->blocked%15==0)t->flank=-t->flank;
}
// The head follows the target; the shell leaves the cannon that is drawn.
static void walkerFire(Actor *a,TankPilot *t,Walker *w,Body *enemy){
    if(w->fired && ticks-w->fired<40)a->v.x=a->v.y=0; // halt for the recoil
    int yaw=0,pitch=0,bearing=0,up=0;
    SVec muzzle={0},aim={0};
    if(enemy){
        aim=tankAimPoint(enemy);
        muzzle=walkerMuzzle(w);
        bearing=tankAngle(muzzle.x-aim.x,aim.y-muzzle.y);
        up=tankAngle(aim.z-muzzle.z,tankRange(muzzle,aim));
        yaw=tankLimit(tankWrap(bearing-a->angle),600);
        pitch=max(-320,min(up,120));
    }
    w->yaw+=tankLimit(yaw-(int)w->yaw,28);
    w->pitch+=tankLimit(pitch-(int)w->pitch,12);
    t->traverse=max(t->traverse,abs((int)w->yaw));
    if(!enemy || ticks<t->reload || tankRange(muzzle,aim)<=600 || up<-420 ||
       abs(tankWrap(bearing-a->angle-(int)w->yaw))>48 || !tankSight(muzzle,aim))return;
    int correction=(D_80079354[SHOT_TANK].flags&SHOT_UP)?96:0;
    Shot *shot=fireShot(SHOT_TANK,&muzzle,up-correction,bearing,a->what);
    if(!shot)return;
    a->shot=shot;
    shot->body->unk80=a->number;
    shot->body->target=enemy;
    if(enemy==D_8007A7A8->body)D_800B88A0[3]++;
    w->fired=ticks;w->side^=1;w->clip=U_FIRE;w->phase=0;
    t->shots++;t->reload=ticks+(w->kind==TRANSPORT?66:44);
}
static void tankMove(Actor *a){
    if(!nativeTankControls(a) || !tankPilots || (unsigned)a->number>=tankSlots ||
       a->state!=ACTOR_ACTS || a->health<=0 ||
       (a->flags&(ACTOR_PUSHED|ACTOR_FALLING|ACTOR_JUMPING|ACTOR_FLIES)))return;
    TankPilot *t=tankPilots+a->number;
    if(!t->active || t->frame!=ticks)return;
    tankDrive(a,t);
    Body *enemy=tankEnemy(t->enemy);
    a->target=enemy;
    Walker *w=walkerOf(a);
    if(w){walkerFire(a,t,w,enemy);return;}
    SVec *turns=a->body->skeleton->unkC;
    if(!enemy){
        t->yaw-=tankLimit(t->yaw,22);t->pitch-=tankLimit(t->pitch,10);
    }else{
        SVec aim=tankAimPoint(enemy),pivot=tankJoint(a,7);
        SVec barrel=tankJoint(a,10),muzzle=tankJoint(a,11);
        int yaw=tankAngle(pivot.x-aim.x,aim.y-pivot.y);
        int bearing=tankAngle(muzzle.x-aim.x,aim.y-muzzle.y);
        int up=tankAngle(aim.z-muzzle.z,tankRange(muzzle,aim));
        int actual=tankAngle(barrel.x-muzzle.x,muzzle.y-barrel.y);
        int elevation=tankAngle(muzzle.z-barrel.z,tankRange(barrel,muzzle));
        // Servo against the actual barrel direction. Actor startup eases
        // all bones back every frame, so reapply the stored offsets here.
        t->yaw=tankWrap(t->yaw+tankLimit(tankWrap(yaw-a->angleTo-t->yaw),38));
        t->pitch+=tankLimit(up-elevation,14);
        t->pitch=max(-193,min(91,t->pitch));
        int traverse=abs(t->yaw);
        t->traverse=max(t->traverse,traverse);
        if(ticks>=t->reload && tankRange(muzzle,aim)>600 &&
           abs(tankWrap(bearing-actual))<=24 && abs(up-elevation)<=18 &&
           tankSight(pivot,muzzle) && tankSight(muzzle,aim)){
            // SHOT_TANK has no forward offset. Its matrix retains the
            // firing point even after ACT_TIME advances the smoke trail.
            int correction=(D_80079354[SHOT_TANK].flags&SHOT_UP)?96:0;
            Shot *shot=fireShot(SHOT_TANK,&muzzle,up-correction,bearing,a->what);
            if(shot){
                a->shot=shot;
                shot->body->unk80=a->number;
                shot->body->target=enemy;
                if(enemy==D_8007A7A8->body)D_800B88A0[3]++;
                CHECK(shot->kind==SHOT_TANK && shot->matrix.t[0]==muzzle.x &&
                      shot->matrix.t[1]==muzzle.y && shot->matrix.t[2]==muzzle.z);
                if(!t->shots)t->firstMuzzle=muzzle;
                t->shots++;t->reload=ticks+90;
                int moved=tankRange(muzzle,t->firstMuzzle);
                t->muzzleTravel=max(t->muzzleTravel,moved);
                if(getenv("TPM_TANK_TRACE"))
                    printf("tank %d tick %u hull %d,%d target %d muzzle %d,%d,%d yaw %d pitch %d\n",
                        a->number,ticks,a->at.x,a->at.y,t->enemy,muzzle.x,muzzle.y,muzzle.z,actual,elevation);
            }
        }
    }
    turns[7].y=t->yaw;turns[8].x=t->pitch;
}
static void verifyTanks(void){
    if(battlefield!=1)return;
    int count=0,engaged=0,tracked=0;
    for(int i=0;i<tankSlots;i++){
        TankPilot *t=tankPilots+i;
        if(!t->active)continue;
        count++;
        printf("Tank %d: displacement %d traverse %d locks %d shells %d muzzle displacement %d blocked %d\n",
            i,t->travel,t->traverse,t->locks,t->shots,t->muzzleTravel,t->blocked);
        if(t->travel>=96 && t->locks && t->shots && t->traverse>=12)engaged++;
        if(t->shots>=2 && t->muzzleTravel>=32)tracked++;
    }
    CHECK(count>=2 && engaged>=2 && tracked>=1);
}
