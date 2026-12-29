// effects.c: repeated lightning contacts and four moving attachment points.
// Preserve first-free order and overlapping shocks, growing with the battle.
typedef struct {
    Body *body;
    unsigned older,newer,id;
    int left,life,timer,every,weapon;
    u32 color;
    int bones[4],next;
} NativeShock;
static NativeShock *shocks;
static unsigned shockSlots,shockCapacity,firstFreeShock,shockID;
static int shockTrace;
void notifyBodyOfContact(Body *who,Body *by,int what,int byPart,int part,int weapon);
int findBodyBoneByKind(Body *b,int kind),getBoneBoundingSphere(Body *b,int bone,SVec *at);

// Energy balls and explosions both use this range test. Across a large
// map the squared distance can exceed even an unsigned 32-bit word.
// Only old recorded inputs should see the former signed wraparound.
int getScaledSquaredDistance(s16 *a,s16 *b){
    int64_t sum=0;
    for(int i=0;i<3;i++){
        int64_t d=a[i]-b[i];
        sum+=d*d;
    }
    if(sum>INT_MAX && !replayEffect(COMBO_WIDE_DISTANCE))return (int32_t)sum>>12;
    return (int)(sum>>12);
}

int isBodyShocked(Body *b){
    return b && b->skeleton && b->skeleton->shock;
}
// A single Gungan volley can put dozens of charges on one droid. Link
// them by slot, so growing the array never invalidates a body's links.
static void dropShock(unsigned i){
    NativeShock *s=shocks+i;
    if(s->newer)shocks[s->newer-1].older=s->older;
    else s->body->skeleton->shock=s->older;
    if(s->older)shocks[s->older-1].newer=s->newer;
    s->body=NULL;
    firstFreeShock=min(firstFreeShock,i);
    while(shockSlots && !shocks[shockSlots-1].body)shockSlots--;
}
void clearBodyShocks(Body *b){
    while(isBodyShocked(b))dropShock(b->skeleton->shock-1);
}
void startBodyShock(Body *b,u32 color,int life,int every,int weapon){
    if(!b || !b->skeleton || !b->skeleton->model || life<=0 || every<=0 || !replayEffect(COMBO_SHOCK))return;
    unsigned i=firstFreeShock;
    while(i<shockSlots && shocks[i].body)i++;
    if(i==shockCapacity){
        CHECK(i<=SIZE_MAX/sizeof *shocks/2);
        shockCapacity=i?i*2:16;
        shocks=realloc(shocks,shockCapacity*sizeof *shocks);
        CHECK(shocks);
    }
    if(i==shockSlots)shockSlots++;
    firstFreeShock=i+1;
    NativeShock *s=shocks+i;
    *s=(NativeShock){.body=b,.older=b->skeleton->shock,.id=++shockID,
                     .left=life,.life=life,.every=every,.weapon=weapon,.color=color};
    if(s->older)shocks[s->older-1].newer=i+1;
    b->skeleton->shock=i+1;
    for(int k=0;k<4;k++)s->bones[k]=findBodyBoneByKind(b,rand()&3);
    s->next=rand()&3;
    if(shockTrace)printf("Shock %u slot %u start side %d at %d %d %d\n",ticks,i,b->side,b->x,b->y,b->z);
}
// The original keeps looking until it finds a drawn, non-root part.
// A one-bone or fully hidden model has none. Fall back to its centre.
static int shockBone(Skeleton *s){
    Model *m=(Model*)s->model;
    int random=rand(),n=min(m->boneCount,32);
    if(n<2)return -1;
    int i=random%n;
    for(int left=n;left;left--){
        if(i && ((u32)s->drawn&(1u<<i)) && m->bones[i].part>=0)return i;
        if(--i<0)i=n-1;
    }
    return -1;
}
static void tickShocks(int elapsed){
    for(unsigned i=0;i<shockSlots;i++){
        NativeShock *s=shocks+i;
        Body *b=s->body;
        if(!b)continue;
        s->left-=elapsed;
        s->timer-=elapsed;
        if(s->timer<=0){
            unsigned id=s->id;
            Touch previous=D_800B77C4;
            notifyBodyOfContact(b,NULL,36,0,0,s->weapon);
            D_800B77C4=previous;
            // A contact can remove its own victim. Never follow the old
            // pointer after a callback without checking the slot again.
            s=shocks+i;
            if(!s->body || s->id!=id)continue;
            s->timer=s->every;
            if(shockTrace && b->process==&enemies && b->actor)
                printf("Shock %u slot %u pulse actor %d hp %d state %d\n",
                       ticks,i,b->actor->number,b->actor->health,b->actor->state);
        }
        s->bones[s->next]=shockBone(b->skeleton);
        s->next=(s->next+1)&3;
        if(s->left<=0)dropShock(i);
    }
}
