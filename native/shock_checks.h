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
static void checkShocks(void){
    extern int resolveShotImpact(Shot*,int,Body*);
    Body *hero=D_8007A7A8->body;
    CHECK(!shockSlots && !recording && !restoring && haloAt(hero->halo));
    checkBlastDistance();
    Shot direct={.flags=SHOT_SHOCKS|SHOT_NOTHING};
    CHECK(!D_80079354[0].act && resolveShotImpact(&direct,1,hero)==1);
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
    puts("Shocks: direct shield, blast radius, ten pulses, overlapping hits and cleanup passed");
}
