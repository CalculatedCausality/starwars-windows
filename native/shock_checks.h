// End of FEDSHIP --test-shields. Exercise the recovered projectile callbacks
// with the real player shield and a small, isolated set of modelled bodies.
static int shockContacts;
static void checkPulse(void){
    CHECK(!D_800B77C4.by && D_800B77C4.what==36 && D_800B77C4.weapon==42);
    shockContacts++;
}
static void replaceDuringPulse(void){
    Body *b=D_800B77C4.who;
    clearBodyShocks(b);
    startBodyShock(b,0x6F2F1F,500,100,42);
}
static void checkBlastDistance(void){
    s16 west[]={-32768,0,0},east[]={32767,0,0},diagonal[]={32767,362,6};
    // The old signed square was negative for the first pair. The second
    // wraps past a whole 32-bit word to a small positive value.
    CHECK(!inputs && !recording && !restoring);
    inputs=calloc(ticks+1,sizeof *inputs);
    CHECK(inputs);
    inputs[ticks].combo=COMBO_ATTACK;
    restoring=1;
    CHECK(getScaledSquaredDistance(west,east)==-32);
    CHECK(getScaledSquaredDistance(west,diagonal)==0);
    restoring=0;recording=1;
    CHECK(getScaledSquaredDistance(west,east)==1048544);
    CHECK(inputs[ticks].combo==(COMBO_ATTACK|COMBO_WIDE_DISTANCE));
    CHECK(replayEffect(COMBO_SHOCK));
    recording=0;restoring=1;
    CHECK(getScaledSquaredDistance(west,diagonal)==1048576);
    CHECK(replayEffect(COMBO_SHOCK) && (inputs[ticks].combo&COMBO_ATTACK));
    restoring=0;
    free(inputs);inputs=NULL;
}
// One visible limb, a hidden one, a disabled one and an empty attachment.
// This runs at the end of a private shield test, after the last game tick.
static void checkBreakup(void){
    ModelBone bones[5]={{.part=-1},{.part=0},{.part=0},{.part=0},{.part=-1}};
    ModelPart part={.center={0,-4,0},.unk10={5,10,8}};
    BodyKind kind={.model={.boneCount=5,.bones=bones,.unk0=1,.parts=&part}};
    Body b={.kind=&kind,.flags=BODY_THERE,.z=-100,.offsetZ=2,
            .scaleX=4096,.scaleY=4096,.scaleZ=2048};
    Skeleton *s=b.skeleton=createBodySkeleton(&b);
    CHECK(allocateSkeletonBonesForModel(s,&kind.model));
    s->hidden=4;s->flags=8;s->drawn=~(s->hidden|s->flags);
    Matrix pose={.m={{4096,0,0},{0,4096,0},{0,0,2048}},.t={41,73,-20}};
    s->bones[1]=pose;
    unsigned now=ticks,fx=startsAudio[FX_BUS];
    srand(17);int expected=rand();srand(17);
    toggleSkeletonBreakup(s);
    CHECK(s->hidden==-1 && s->flags==8 && s->pieces && s->pieces->count==1);
    FallingPart *p=s->pieces->part;
    CHECK(p->bone==1 && p->floor==-91 && p->speed.z>=384 && p->speed.z<=447);
    CHECK(!memcmp(p->pose.m,pose.m,sizeof pose.m));
    CHECK(p->pose.t[0]==pose.t[0]+(p->speed.x>>4));
    CHECK(p->pose.t[1]==pose.t[1]+(p->speed.y>>4));
    CHECK(p->pose.t[2]==pose.t[2]+(p->speed.z>>4));
    FallingPart launched=*p;
    advanceBreakup(s);
    CHECK(!memcmp(&launched,p,sizeof launched));
    int bounced=0;
    for(ticks++;ticks-now<=120;ticks++){
        advanceBreakup(s);
        if(p->flat && p->speed.z>0)bounced=1;
    }
    CHECK(bounced && p->flat && !s->pieces->moving && p->pose.t[2]==p->floor);
    CHECK(p->pose.m[1][2]==2048 && !memcmp(&pose,s->bones+1,sizeof pose));
    CHECK(startsAudio[FX_BUS]==fx && rand()==expected);
    // A single piece can reach zero velocity above its landing height.
    p->pose.t[2]+=6;p->speed.z=40;s->pieces->moving=1;
    advanceBreakup(s);
    CHECK(!p->speed.z && s->pieces->moving);
    ticks=now;
    toggleSkeletonBreakup(s);
    CHECK(!s->pieces && s->hidden==4 && s->flags==8);
    toggleSkeletonBreakup(s);
    CHECK(s->pieces && !memcmp(&launched,s->pieces->part,sizeof launched));
    CHECK(allocateSkeletonBonesForModel(s,&kind.model) && !s->pieces && s->hidden==4);
    b.kind=BODY_BALL;
    toggleSkeletonBreakup(s);
    CHECK(!s->pieces);
    destroySkeleton(s);
    puts("Breakup: visibility, pose, bounce, random stream and reassignment passed");
}
static void checkArcLimit(Body *sample){
    Body group[FIELD_ARCS+1];
    Skeleton poses[FIELD_ARCS+1];
    Vec savedEye=eye;
    eye=(Vec){0};
    for(int i=0;i<=FIELD_ARCS;i++){
        poses[i]=*sample->skeleton;
        group[i]=*sample;
        group[i].skeleton=poses+i;
        poses[i].body=group+i;
        group[i].flags|=BODY_THERE;
        group[i].x=FIELD_ARCS-i;
        startBodyShock(group+i,0,500,100,42);
    }
    unsigned slots[FIELD_ARCS];
    CHECK(nearestShockSlots(slots)==FIELD_ARCS && shockSlots==FIELD_ARCS+1);
    for(int i=0;i<FIELD_ARCS;i++)CHECK(shocks[slots[i]].body->x==i);
    for(int i=0;i<=FIELD_ARCS;i++)clearBodyShocks(group+i);
    eye=savedEye;
}
static void checkDroidShockReplay(InputFrame *frame){
    int map=battlefield;
    BodyKind kind={.name="baron.baf"};
    Actor a={.what=2,.kind=&kind};
    battlefield=1;
    restoring=1;
    enableDroidShock(&a);
    CHECK(!a.flags);
    restoring=0;recording=1;
    enableDroidShock(&a);
    CHECK(a.flags==ACTOR_HELD_BY_SHOCK && frame->pad==(BREAK_RIFLE|SLING_SHOCK));
    recording=0;restoring=1;
    a.flags=0;
    battlefield=0;
    enableDroidShock(&a);
    CHECK(!a.flags);
    a.script=&nativeDrillScript;
    enableDroidShock(&a);
    CHECK(a.flags==ACTOR_HELD_BY_SHOCK);
    a.flags=0;
    strcpy(kind.name,"destroyr.baf");
    enableDroidShock(&a);
    CHECK(!a.flags);
    restoring=0;
    battlefield=map;
}
static void checkSlingReplay(List *test,Body *a,Body *b){
    unsigned now=ticks;
    List *world=D_8007A094,live=actors;
    D_8007A094=test;
    actors=(List){0};
    ticks=1;
    InputFrame frames[2]={{0},{.combo=COMBO_SHOCK,.pad=BREAK_RIFLE}};
    inputs=frames;
    checkDroidShockReplay(&frames[1]);
    a->x=515;b->x=516;
    for(int marked=0;marked<=1;marked++){
        FieldSling s={.marked=marked};
        frames[1].pad=BREAK_RIFLE;
        restoring=1;
        slingImpact(&s);
        CHECK(!shockSlots && s.landed==1);
        restoring=0;recording=1;
        frames[1].combo=0;
        slingImpact(&s);
        CHECK(frames[1].pad==(BREAK_RIFLE|SLING_SHOCK) && frames[1].combo==COMBO_SHOCK);
        CHECK(shockSlots==1 && isBodyShocked(a) && !isBodyShocked(b));
        CHECK(shocks->color==0x6f2f1f && shocks->weapon==42 && shocks->life==0x5000 && shocks->every==0x800);
        clearBodyShocks(a);
        recording=0;restoring=1;
        slingImpact(&s);
        CHECK(shockSlots==1 && isBodyShocked(a) && !isBodyShocked(b));
        clearBodyShocks(a);
    }
    restoring=0;inputs=NULL;ticks=now;
    actors=live;D_8007A094=world;
}
static void checkShocks(void){
    extern int resolveShotImpact(Shot*,int,Body*);
    Body *hero=D_8007A7A8->body;
    CHECK(!shockSlots && !recording && !restoring && haloAt(hero->halo));
    checkBlastDistance();
    Shot direct={.flags=SHOT_SHOCKS|SHOT_NOTHING};
    CHECK(!shotKinds[0].act && resolveShotImpact(&direct,1,hero)==1);
    CHECK(!isBodyShocked(hero));

    struct {ListNode link;Body body;} targets[5]={0};
    Skeleton skeleton[5];
    Process sensor={.touched=checkPulse};
    List test={.first=&targets[0].link,.count=5};
    for(int i=0;i<5;i++){
        if(i<4)targets[i].link.next=&targets[i+1].link;
        Body *b=&targets[i].body;
        *b=(Body){.what=i==2?1:i==3?BODY_CRATE:2,.halo=-1,.process=&sensor,.skeleton=skeleton+i};
        skeleton[i]=*hero->skeleton;
        skeleton[i].body=b;
    }
    Body *a=&targets[0].body,*b=&targets[1].body;
    a->halo=hero->halo; // Area lightning can still reach a shielded target.
    a->x=512;b->x=516;
    targets[4].body.what=0;
    Body ball={.side=1};
    Shot splash={.body=&ball,.kind=SHOT_BALL};
    List *world=D_8007A094;
    D_8007A094=&test;
    CHECK(handleLightningBallShot(&splash,ACT_HIT)==1);
    D_8007A094=world;
    CHECK(shockSlots==1 && isBodyShocked(a) && !isBodyShocked(b));
    CHECK(shocks[0].life==0x5000 && shocks[0].every==0x800);
    Touch before=D_800B77C4;
    for(int t=0;t<150;t++){
        CHECK(isBodyShocked(a));
        tickShocks(136+(t%15*8%15>=7));
        CHECK(shockContacts==1+t/15 && !memcmp(&before,&D_800B77C4,sizeof before));
    }
    CHECK(!shockSlots && !isBodyShocked(a));
    CHECK(resolveShotImpact(&direct,1,&targets[3].body)==1 && !shockSlots);
    CHECK(resolveShotImpact(&direct,1,b)==1 && isBodyShocked(b));
    clearBodyShocks(b);

    checkSlingReplay(&test,a,b);
    checkArcLimit(a);
    // Grow through several reallocations, leave holes and reuse the first.
    for(int i=0;i<67;i++)startBodyShock(i&1?b:a,0,4096,2048,42);
    CHECK(shockSlots==67 && a->skeleton->shock==67 && b->skeleton->shock==66);
    clearBodyShocks(a);
    CHECK(!isBodyShocked(a) && shockSlots==66 && isBodyShocked(b));
    startBodyShock(b,0,1,1,42);
    CHECK(b->skeleton->shock==1);
    tickShocks(136);
    CHECK(b->skeleton->shock==66 && shockContacts==44);
    clearBodyShocks(b);
    CHECK(!shockSlots && !firstFreeShock);
    sensor.touched=replaceDuringPulse;
    startBodyShock(a,0,1,1,42);
    tickShocks(136);
    CHECK(shockSlots==1 && shocks[0].left==500 && shocks[0].timer==0);
    a->skeleton->drawn=0;
    CHECK(shockBone(a->skeleton)==-1);
    toggleSkeletonBreakup(a->skeleton);
    CHECK(!shockSlots && !isBodyShocked(a));
    checkBreakup();
    puts("Shocks: direct shield, blast radius, ten pulses, overlapping hits and cleanup passed");
}
