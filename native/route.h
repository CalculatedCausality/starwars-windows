// Input-only routes. Each line is x y arrival-radius tick-budget keys.
// A zero radius holds the specified inputs for the full duration.
// C: actor, attack range, remaining health at which to stop, timeout, keys.
// A scripted retreat can end combat while the opponent is still alive.
static FILE *route;
static HWND routeWindow;
static unsigned routeLine,routeUntil;
static int traceView;
// Observe a scripted defeat independently of movement. A C waypoint can
// finish on a retreat or a missing spawn. Neither proves a fight was won.
typedef struct {
    int id,script,label,health,done;
    unsigned first;
    uintptr_t actor;
} RouteDefeat;
enum { maxDefeats=3 };
static RouteDefeat defeats[maxDefeats];
static int defeatCount;

static int routeNumber(const char *text){
    CHECK(*text && !text[strspn(text,"0123456789")]);
    unsigned long n=strtoul(text,NULL,10);
    CHECK(n<=32767);
    return (int)n;
}

static void requireDefeat(char **args){
    CHECK(defeatCount<maxDefeats);
    RouteDefeat *d=&defeats[defeatCount];
    d->id=routeNumber(args[0]);
    d->script=routeNumber(args[1]);
    d->label=routeNumber(args[2]);
    for(int i=0;i<defeatCount;i++)CHECK(defeats[i].id!=d->id);
    defeatCount++;
}

static void observeDefeat(RouteDefeat *d){
    if(d->done)return;
    Spawn *s=D_8009A9A0->spawns[d->id];
    Actor *a=s?s->actor:NULL;
    // DIE 6 detaches the spawn in the same script pass as STEP_DEAD.
    // Its actor stays in the live list while its parts fall. Only inspect
    // that same actor; a vacant spawn or a replacement proves nothing.
    if(!a && d->health && s && s->made==2){
        for(ListNode *n=actors.first;n;n=n->next){
            Actor *corpse=(Actor*)(n+1);
            if((uintptr_t)corpse==d->actor && corpse->state==ACTOR_DEAD){
                a=corpse;
                break;
            }
        }
    }
    if(!a || a->spawn!=s || a->number!=d->id || a->scriptNumber!=d->script){
        d->health=0;
        return;
    }
    if(d->actor!=(uintptr_t)a)d->health=0;
    if(!d->health && a->health>0 && !a->unk11F){
        d->actor=(uintptr_t)a;
        d->first=ticks;
        d->health=a->health;
    }
    // STEP_DEAD sets unk11F. Sample every tick before the script can
    // remove the actor while its victory dialogue is still playing.
    if(d->health && a->health<=0 && a->unk11F && a->label==d->label){
        printf("Defeated actor %d script %d label %d: health %d at tick %u to %d at tick %u\n",
               d->id,d->script,d->label,d->health,d->first,a->health,ticks);
        d->done=1;
    }
}

static void traceInventory(const Player *p){
    printf("Weapon %d ammo",p->weapon);
    for(int i=1;i<13;i++)printf(" %d",D_800B2F10->ammo[i]);
    puts("");
}

static void routeInput(Player *p,int *actions,int *buttons,int *block){
    static int x,y,r;
    static char keys[32];
    // Mechanics runs: the scripted player cannot dodge.
    const char *safe=getenv("TPM_ROUTE_SAFE");
    if(safe && !strcmp(safe,"1")){
        if(!ticks)puts("Mechanics test: holding player health at 100");
        D_800B2F10->health=100;
    }
    for(;;){
        int dx=x-p->at.x,dy=y-p->at.y;
        int combat=!!strchr(keys,'C'),escort=!!strchr(keys,'V');
        int pending=r?hypotf(dx,dy)>r:ticks<routeUntil;
        if(combat || escort){
            CHECK(x>=0 && x<D_8009A9A0->spawnCount && (!escort || !r));
            Actor *a=D_8009A9A0->spawns[x]->actor;
            pending=escort?(!a || a->place<y):(a && a->health>r);
            if(combat && pending){
                dx=a->at.x-p->at.x;dy=a->at.y-p->at.y;
                if(hypotf(dx,dy)<y && ticks%11<8)*actions|=ACTION_ATTACK;
            }
        }
        if(routeLine && pending){
            if(ticks>=routeUntil){
                fprintf(stderr,"Waypoint %u timed out at %d %d %d heading %d button %d\n",
                    routeLine,p->at.x,p->at.y,p->at.z,p->around,p->button);
                exit(1);
            }
            if(r || combat){
                int angle=lroundf(atan2f(-dx,dy)*651.89865f);
                int delta=((angle-p->around+2048)&4095)-2048;
                if(abs(delta)>14)stickX=delta>0?4096:-4096;
                if(abs(delta)<320 && (!combat || hypotf(dx,dy)>y*.55f))stickY=4096;
            }
            break;
        }
        unsigned duration;
        int fields=fscanf(route,"%d%d%d%u%31s",&x,&y,&r,&duration,keys);
        if(fields==EOF && feof(route)){
            fprintf(stderr,"Route exhausted after waypoint %u at tick %u, position %d %d %d without a win\n",
                routeLine,ticks,p->at.x,p->at.y,p->at.z);
            exit(1);
        }
        CHECK(fields==5);
        CHECK(duration && duration<=18000 && ticks<180000 && r>=0);
        /* Lowercase m is one quick tap on entering this waypoint, even
           when both Windows messages arrive before the next game tick. */
        if(strchr(keys,'m')){
            CHECK(routeWindow && !IsWindowVisible(routeWindow));
            SendMessageA(routeWindow,WM_LBUTTONDOWN,MK_LBUTTON,0);
            SendMessageA(routeWindow,WM_LBUTTONUP,0,0);
            CHECK(mouse.clicks && !mouse.left);
        }
        routeUntil=ticks+duration;
        printf("Route %u tick %u at %d %d %d heading %d hp %d -> %d %d %s\n",
            ++routeLine,ticks,p->at.x,p->at.y,p->at.z,p->around,D_800B2F10->health,x,y,keys);
    }
    if(ticks%120==0 && (D_800B6AD4==4 || D_800B6AD4==8)){
        int id=D_800B6AD4==4?28:79;
        if(id<D_8009A9A0->spawnCount){
            Actor *a=D_8009A9A0->spawns[id]->actor;
            if(a)printf("Escort %u %d %d %d hp %d label %d place %d\n",ticks,a->at.x,a->at.y,a->at.z,a->health,a->label,a->place);
        }
    }
    traceView=strchr(keys,'I')!=NULL;
    if(strchr(keys,'R'))*actions|=ACTION_RUN;
    // Release between presses so a Jedi can flip during the ascent.
    if(strchr(keys,'J') || (strchr(keys,'K') && ticks%6<4))*actions|=ACTION_JUMP;
    if(strchr(keys,'A'))*actions|=ACTION_ATTACK;
    if(strchr(keys,'F'))*actions|=ACTION_FORCE;
    if(strchr(keys,'X'))*actions|=ACTION_NEXT_WEAPON;
    if(strchr(keys,'Z'))*actions|=ACTION_LAST_WEAPON;
    if(strchr(keys,'8'))*buttons|=BUTTON_SCATTER;
    if(strchr(keys,'B'))*block=1;
    if(strchr(keys,'W'))stickY=4096;
    if(strchr(keys,'S'))stickY=-4096;
    if(strchr(keys,'L'))stickX=4096;
    if(strchr(keys,'H'))stickX=-4096;
    *actions|=sidestepAction(strchr(keys,'M')!=NULL,stickX);
    if((strchr(keys,'E') && ticks%10==0) || strchr(keys,'O'))*actions|=ACTION_USE;
    if(strchr(keys,'N'))*buttons|=BUTTON_CROSS;
    if(strchr(keys,'U'))*buttons|=BUTTON_UP;
    if(strchr(keys,'D'))*buttons|=BUTTON_DOWN;
    if(strchr(keys,'P')){
        for(Shot *s=activeShots;s;s=s->next)if(s->body->side==BODY_PLAYER)
            printf("Shot %u %d %d %d angle %d\n",ticks,s->at.x,s->at.y,s->at.z,p->around);
    }
    if(strchr(keys,'Q')){
        printf("Ground %u at %d %d %d flags %x distance %d crate %d\n",ticks,
            p->at.x,p->at.y,p->at.z,p->hero.under.face?((Face*)p->hero.under.face)->flags:0,
            p->hero.under.distance,p->hero.under.crate);
    }
    if(strchr(keys,'T') && !(ticks%30)){
        printf("Trace %u %d %d %d anim %d button %d movers",ticks,p->at.x,p->at.y,p->at.z,p->body->anim,p->button);
        for(unsigned i=0;i<moverCount;i++){
            unsigned state=((u32*)D_8009A9A4)[i]&0x7fff;
            if(state)printf(" %u:%x",i+1,state);
        }
        puts("");
        traceInventory(p);
        for(int i=0;i<D_8009A9A0->spawnCount;i++){
            Actor *a=D_8009A9A0->spawns[i]->actor;
            if(a && (strchr(keys,'G') || (abs(a->at.x-p->at.x)<850 && abs(a->at.y-p->at.y)<850)))
                printf("Actor %d %d %d %d health %d state %d label %d place %d anim %d vars %d %d %d %d\n",
                    i,a->at.x,a->at.y,a->at.z,a->health,a->state,a->label,a->place,a->anim,
                    a->vars[0],a->vars[1],a->vars[2],a->vars[3]);
        }
    }
    if(ticks%100==0)printf("tick %u at %d %d %d heading %d mode %d hp %d talk %d\n",
        ticks,p->at.x,p->at.y,p->at.z,p->around,p->mode,D_800B2F10->health,D_800B84F4.on);
}
