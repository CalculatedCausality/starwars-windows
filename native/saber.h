// Input is sampled after recording/replay, in simulation ticks. A tap keeps
// its direction even if the player releases the movement key before contact.
enum SaberMove { STILL, ADVANCE, RETREAT, LEFT_CUT, RIGHT_CUT, DASH };
int nativeMeleeGuard(void){return !restoring || (inputs[ticks].block&GUARD_MASK)==NATIVE_GUARD;}
typedef struct {unsigned until; int move;} SaberTap;
static struct {
    SaberTap taps[3];
    int count,held,guard,move,lastMove,step,stop;
    unsigned raised;
} saber;

// Performance Test keeps its actors outside the immutable mission tables.
// Resolve both kinds of target in spawn order, including the original shooter.
static int saberActorCount(void);
static Actor *saberActor(int id);
static unsigned saberStrikes,saberHits,saberDeflections;

static void saberFace(Player *p){
    int best=390*390,turn=0,count=saberActorCount();
    for(int i=0;i<count;i++){
        Actor *a=saberActor(i);
        if(!a || a->what!=2 || a->health<=0 || !a->body ||
           !(a->body->flags&BODY_THERE) || abs(a->at.z-p->at.z)>160)continue;
        int x=a->at.x-p->at.x,y=a->at.y-p->at.y;
        if(abs(x)>390 || abs(y)>390)continue;
        int d=x*x+y*y;
        if(!d || d>=best)continue;
        int angle=lroundf(atan2f(-x,y)*651.89865f);
        int diff=((angle-p->around+2048)&4095)-2048;
        if(abs(diff)>510 || findSphereSweepHitFace(&p->at,&a->at,96,0,3,2,0))continue;
        best=d;turn=diff;
    }
    p->around=(p->around+max(-36,min(36,turn)))&4095;
}
static int saberPop(void){
    int move=saber.taps[0].move;
    memmove(saber.taps,saber.taps+1,--saber.count*sizeof(SaberTap));
    return move;
}
static void saberInput(Player *p,int block){
    if(p->dead || !IS_JEDI(p) || p->mode!=PLAYER_PLAYS || D_800B84F4.asks ||
       p->weapon!=WEAPON_SABER || (D_80086814&(ACTION_NEXT_WEAPON|ACTION_LAST_WEAPON|ACTION_SCATTER))){
        memset(&saber,0,sizeof saber);
        return;
    }
    if(block && !saber.guard)saber.raised=ticks;
    saber.guard=block;
    int pressed=!!(D_80086814&ACTION_ATTACK);
    saber.move=stickX>0?LEFT_CUT:stickX<0?RIGHT_CUT:stickY<0?RETREAT:
        stickY>0?((D_80086814&ACTION_RUN)?DASH:ADVANCE):STILL;
    while(saber.count && ticks>=saber.taps[0].until)saberPop();
    if(block || (p->state!=STATE_STAND && p->state!=STATE_SABRE_ATTACK)){
        saber.count=0; // Jump/fall have their own tap and hold actions.
        if(block)D_80086814&=~ACTION_ATTACK;
    }else{
        if(pressed && !saber.held && saber.count<3)
            saber.taps[saber.count++]=(SaberTap){ticks+24,saber.move};
        if(saber.count && p->state==STATE_STAND)D_80086814|=ACTION_ATTACK;
        if(!stickX && (p->state==STATE_SABRE_ATTACK || pressed))saberFace(p);
    }
    saber.held=pressed;
}

// Preserve momentum through the running chain, including steering corrections.
int saberSpeed(int speed){
    return stickY>0 && (D_80086814&ACTION_RUN)?448:speed;
}

// Called only at the start of a ground strike or its animation's link key.
// All indices select complete disc records (animation, reach, weapon, speed).
int saberNext(int link){
    static const int chain[][6]={
        {12,13,14,6,7,8}, {15,16,17,9,10,11}, {18,19,21,18,19,20},
        {21,13,20,6,21,8}, {20,12,21,7,20,8}, {23,9,10,11,16,17}
    };
    Player *p=D_8007A7A8;
    if(p->action)return -1;
    if(!link && p->state==STATE_FALL)return 22;
    if(saber.guard || (!saber.count && !saber.held))return -1;
    int move=saber.count?saberPop():saber.move;
    if(!link || move!=saber.lastMove)saber.step=0;
    saber.lastMove=move;
    int n=saber.step;
    if(link && chain[move][n]==p->strike)n=(n+1)%6;
    saber.step=(n+1)%6;
    saberStrikes++;
    return chain[move][n];
}

// Flight has already sampled scatter. Aim back at the shooter only in
// the first six ticks of a block, before the velocity is normalized.
static void saberReturn(Shot *s,Body *blade){
    int id=s->body->unk80;
    if(blade!=D_8007A7A8->body || !saber.guard)return;
    saberDeflections++;
    if(scenario==GUARD)printf("Block tick %u age %u shooter %d\n",ticks,ticks-saber.raised,id);
    if(ticks-saber.raised>=6)return;
    Actor *a=saberActor(id);
    if(!a || !a->body || a->health<=0 || a->what!=2)return;
    int dx=a->at.x-s->at.x,dy=a->at.y-s->at.y,dz=a->at.z+a->body->height/2-s->at.z;
    if(!dx && !dy)return;
    normalizeVectorAndGetLength(dx,dy,dz,&s->speed);
    if(scenario==GUARD)printf("Returned bolt toward %d\n",id);
    saber.stop=1;
}

int saberDamage(void *victim,void *source,int damage){
    Actor *a=victim;
    Body *by=source;
    if(!by || damage<=0)return damage;
    int blade=by==D_8007A7A8->body && by->partWhat==TOUCH_BLOW_2;
    if(blade){
        if(a->what==2)saberHits++;
        spawnImpactEffectAtCoords(0,a->at.x,a->at.y,a->at.z+a->body->height/2,1);
        if(!saber.stop)playNonPositionalSound(D_8007A738[3]+ticks%3,0);
        saber.stop=2;
    }
    // Only old replays halved contacts. In actor2.c a defence can stop a
    // hit; the halo itself suppresses shot shock in resolveShotImpact.
    if(a->body->halo>=0 && (blade || by->what==BODY_SHOT) &&
       a->kind && !_strnicmp(a->kind->name,"destroyr",8) &&
       !replayRule(ORIGINAL_DESTROYER))return (damage+1)/2;
    return damage;
}
