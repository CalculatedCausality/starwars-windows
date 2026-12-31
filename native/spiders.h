/* Ground patrols use the level's own transforming droid fighter. The mission
   scripts still own the three launches, the flybys and the wreck in Theed.
   Add one independent actor after relocation, never to the editor's LVL. */
Script nativeSpiderScript;
static struct {
    Spawn post;
    Spawn **spawns;
    void **scripts;
    int reach,trace;
} spider;

static void spiderInstall(Level *l,int original){
    if(!original || !campaignMap || playEdited)return;
    Spawn *s=&spider.post;
    if(D_800B6AD4==0 && levelHash==0xc2794d5au){
        /* Stay in the wide part of the lower junction. Leave room to
           pass between the lift and the walkway along the north rail. */
        *s=(Spawn){.kind=10,.x=2420,.y=-3312,.z=-24064,.around=0,
                   .way={{2420,-3216,-24064}}};
        spider.reach=1320;
    }else if(D_800B6AD4==3 && levelHash==0x73266a1du){
        /* West courtyard, beyond the bridge. Leave a lane to the levers. */
        *s=(Spawn){.kind=32,.x=-8832,.y=-6656,.z=-24576,.around=0,
                   .way={{-8832,-6420,-24576}}};
        spider.reach=2160;
    }else return;
    CHECK(s->kind<l->kindCount && l->scriptCount<256 && l->spawnCount<32767);
    BodyKind *k=l->kinds[s->kind];
    CHECK(!_stricmp(k->name,"drdfitr.baf") && k->animCount==10 &&
          k->bones[0]==16 && k->bones[2]==17 && k->model.boneCount>17);
    s->flags=ACTOR_FIRM|ACTOR_NOT_ROUND|ACTOR_KNOWS_DEATH|ACTOR_KNOWS_HIT;
    s->what=2;s->shots[0]=13;s->startingHealth=12;
    s->unkA=2304;s->unkC=12;s->unkE=2048; /* weight, turn speed and field of view */
    s->speed=439;s->wayCount=1;s->script=l->scriptCount;
    spider.spawns=malloc((l->spawnCount+1)*sizeof *l->spawns);
    spider.scripts=malloc((l->scriptCount+1)*sizeof *l->scripts);
    CHECK(spider.spawns && spider.scripts);
    memcpy(spider.spawns,l->spawns,l->spawnCount*sizeof *l->spawns);
    memcpy(spider.scripts,l->scripts,l->scriptCount*sizeof *l->scripts);
    l->spawns=spider.spawns;l->scripts=spider.scripts;
    l->spawns[l->spawnCount++]=s;
    l->scripts[l->scriptCount++]=&nativeSpiderScript;
    spider.trace=getenv("TPM_SPIDER_TRACE")!=NULL;
    if(spider.trace)printf("Spider post %d script %d model %s\n",l->spawnCount-1,s->script,k->name);
}

static void spiderWake(const Player *p){
    Spawn *s=&spider.post;
    if(!spider.reach || (s->flags&SPAWN_ON) || p->dead || p->mode!=PLAYER_PLAYS)return;
    int x=p->at.x-s->x,y=p->at.y-s->y,z=p->at.z-s->z;
    if(abs(x)>spider.reach || abs(y)>spider.reach || z>420 || z< -256)return;
    int d=x*x+y*y;
    /* Old saves may already be standing where a patrol would deploy. The
       one input that wakes it must survive loading, resuming and resaving. */
    if(d>=420*420 && d<=spider.reach*spider.reach && replayEffect(COMBO_SPIDER))
        s->flags|=SPAWN_ON;
}

static void spiderTrace(const Player *p){
    Actor *a=spider.post.actor;
    if(!a)return;
    printf("Spider %u id %d pos %d %d %d yaw %d hp %d label %d anim %d player %d %d %d hp %d\n",
           ticks+1,a->number,a->at.x,a->at.y,a->at.z,a->angle,a->health,a->label,a->anim,
           p->at.x,p->at.y,p->at.z,D_800B2F10->health);
    for(Shot *b=activeShots;b;b=b->next)if(b->body->unk80==a->number)
        printf("Spider bolt %u kind %d side %d pos %d %d %d\n",ticks+1,b->kind,b->body->side,
               b->at.x,b->at.y,b->at.z);
}
