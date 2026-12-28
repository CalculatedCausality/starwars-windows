/* Single EU GARDEN script and a moving cylinder to test contact callbacks.
 * All storage here is native. D_ names identify references in the US C. */
static List bodies;
static List *D_8007A094=&bodies;
Touch D_800B77C4;
Process *D_800B7790;
s32 D_800B8234,D_800B7824;
static int ticks,contacts;
static Actor npc;
static struct {ListNode node; Body b;} actorBody,probe;
static void touched(void){
    CHECK(D_800B77C4.who==npc.body && D_800B77C4.by==&probe.b);
    contacts++;
}
static Process reaction={.touched=touched};

// The list has actual pointers. Its cursor copy is local to the collision loop.
#undef ADDR24
#define ADDR24(p) (p)
#include "build/logic.inc"
void func_8004E424(List *copy){ CHECK(copy!=&bodies); }
// No skeletons or projectiles are created by this proof.
s32 func_8002B5F0(Body *b,s32 bone,SVec *at){CHECK(0);return 0;}
s32 func_8006031C(s32 x,s32 y,s32 z,SVec *to){CHECK(0);return 0;}

static void startActor(void){
    Level *l=D_8009A9A0;
    CHECK(l->spawnCount>7 && l->unk20>9);
    Spawn *s=l->spawns[7];
    CHECK(s->script==9 && s->kind<l->unk18 && s->unk4==0);
    Script *script=l->unk24[s->script];
    CHECK(script->stepCount>=14 && script->unk2>=3);
    span((u8*)script-file,12+4*script->stepCount);
    span((u8*)script->labels-file,6);
    CHECK(script->labels[0]==2 && script->labels[1]==6);
    // Validate the path executed in this bounded test before entering C.
    int ops[]={0,9,1,12,2,10,1,13,15,10,2,10};
    for(int i=1;i<=11;i++){
        ScriptStep *step=&script->steps[i];
        CHECK(STEP(step)==ops[i]);
        if(!(step->what&STEP_SHORT))
            span((u8*)script->data-file+2*(u16)step->data,6);
    }
    CHECK(script->steps[3].what==STEP_SET && script->steps[8].what==STEP_COMPARE);
    CHECK(script->steps[8].other==2);
    for(int i=3;i<=8;i++){
        ScriptStep *step=&script->steps[i];
        if(i==3 || i==7 || i==8){
            int var=step->what&STEP_SHORT?step->data:script->data[(u16)step->data];
            CHECK(var==1);
        }
    }
    npc=(Actor){.spawn=s,.number=7,.scriptNumber=s->script,.script=script,
        .kind=l->unk1C[s->kind],.what=s->what,.body=&actorBody.b,
        .at={s->x,s->y,s->z},.health=s->unk6,.flags=s->flags};
    actorBody.b=(Body){.actor=&npc,.kind=npc.kind,.process=&reaction,
        .what=npc.what,.side=npc.what,.x=s->x,.y=s->y,.z=s->z,
        .radius=npc.kind->radius,.height=npc.kind->height};
    probe.b=(Body){.what=2,.radius=32,.height=160,.y=s->y,.z=s->z};
    bodies.first=&actorBody.node;
    actorBody.node.next=&probe.node;
}
static void runTick(void){
    if(!ticks) startActor();
    func_8003289C(&npc);
    CHECK(npc.vars[1]==30-ticks && npc.label==(ticks==30?2:1));
    int before=contacts;
    probe.b.x=npc.at.x+(ticks-15)*16;
    func_8002AE50();
    CHECK(contacts-before==(abs(probe.b.x-npc.at.x)<npc.body->radius+probe.b.radius));
    ticks++;
    if(ticks==1 || ticks==31){
        printf("tick %d: spawn %d script %d label %d v1=%d, probe contacts=%d\n",
               ticks,npc.number,npc.scriptNumber,npc.label,npc.vars[1],contacts);
        fflush(stdout);
    }
    if(ticks==31) CHECK(contacts>0 && contacts<ticks);
}
