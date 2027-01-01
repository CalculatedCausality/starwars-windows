// Host-only simulation. Compile the production input codec and rule helpers
// without loading either player, the renderer or the Windows save services.
import {execFileSync} from "node:child_process";
import {readFileSync,mkdtempSync,unlinkSync,rmdirSync} from "node:fs";
import {tmpdir} from "node:os";
import {fileURLToPath} from "node:url";
const cwd=fileURLToPath(new URL("../../native/",import.meta.url));
const source=name=>readFileSync(cwd+name,"utf8");
const section=(name,start,end)=>{
    const s=source(name),a=s.indexOf(start),b=s.indexOf(end,a);
    if(a<0 || b<0)throw Error(name+": missing "+start+" or "+end);
    return s.slice(a,b);
};
const code=String.raw`
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>
#define CHECK assert
#define min(x,y) ((x)<(y)?(x):(y))
typedef int8_t s8;
typedef uint8_t u8;
typedef uint16_t u16;
#include <math.h>
#define max(x,y) ((x)>(y)?(x):(y))
typedef int32_t s32;
typedef int16_t s16;
typedef uint32_t u32;
typedef struct {int x,y,z;} SVec;
typedef struct {SVec rotationOffsets[12];} Skeleton;
typedef struct Body { int what,partWhat,halo,height,unk80,radius; struct Body *target; Skeleton *skeleton; } Body;
typedef struct {Body *body; int kind; struct {int t[3];} matrix;} Shot;
typedef struct { char *name; } Kind;
typedef struct { int what; Body *body; Kind *kind; SVec at,v; Body *target; Shot *shot;
                 int number,time,state,health,flags,angleTo; } Actor;
typedef struct { int attackIdle; Body *body; } Player;
enum {campaignCount=11};
static unsigned ticks,inputCapacity;
static int campaignMap=1,D_800B6AD4,recording=1,restoring,stickX,stickY;
static struct {int deaths,skill;} combatStats;
static int D_800B6AD8;
${source("progression.h").match(/static int levelFailed[^\n]+/)[0]}
#include "rating.h"
${section("save.h","typedef struct {s8 x,y;","typedef struct {\n    unsigned version")}
static InputFrame *inputs;
${section("save.h","static void recordInput","static int replayEffect")}
#include "rule_frame.h"
#include <strings.h>
#define _strnicmp strncasecmp
#define spawnImpactEffectAtCoords(...) ((void)0)
#define playNonPositionalSound(...) ((void)0)
enum {BODY_SHOT=32,TOUCH_BLOW_2=2};
static struct {int stop;} saber;
static unsigned saberHits;
static Player hero,*D_8007A7A8=&hero;
${source("saber.h").slice(source("saber.h").indexOf("int saberDamage("))}
static void shield(void){
    Body roller={0},bolt={.what=BODY_SHOT},blade={.partWhat=TOUCH_BLOW_2};
    Kind kind={"destroyr.baf"};
    Actor actor={.body=&roller,.kind=&kind,.what=2};
    hero.body=&blade;
    // actor2.c hurt: a successful hit subtracts the full damage.
    for(int d=1;d<=50;d++){
        restoring=1;ticks=0;
        assert(saberDamage(&actor,&bolt,d)==(d+1)/2);
        assert(saberDamage(&actor,&blade,d)==(d+1)/2);
        ticks=1;restoring=0;
        assert(saberDamage(&actor,&bolt,d)==d);
        assert(saberDamage(&actor,&blade,d)==d);
        restoring=1;
        assert(saberDamage(&actor,&bolt,d)==d && (inputs[1].block&GUARD_MASK)==2);
    }
    assert(saberHits==100);
    roller.halo=-1;ticks=0;
    assert(saberDamage(&actor,&bolt,15)==15);
}
static int draw,rolls[2],pitch,yaw;
static Body shell,target;
static Shot shot={.body=&shell};
static int nextRoll(void){assert(draw<2);return rolls[draw++];}
static void setBodyTarget(Body *b,Body *t){b->target=t;}
enum {SHOT_TANK=9,SHOT_UP=0x8000000,ACTOR_ACTS=1,ACTOR_PUSHED=2,ACTOR_FALLING=4,
      ACTOR_JUMPING=8,ACTOR_FLIES=16};
static struct {int flags;} shotKinds[41];
static Shot *fireShot(int kind,SVec *at,int up,int around,int side){
    assert(kind==SHOT_TANK && side==2);
    shot.kind=kind;
    shot.matrix.t[0]=at->x;shot.matrix.t[1]=at->y;shot.matrix.t[2]=at->z;
    pitch=up;yaw=around;
    return &shot;
}
#define rand nextRoll
${section("clones/actor_movement.c","static s32 spread(","static void twinGuns(")}
${section("clones/actor_movement.c","Shot* fireTankCannon(","static void tankCannon(")}
#undef rand
${section("tanks.h","enum { TANK_NONE","// Also called")}
#include "heading.h"
${section("levels.h","enum { riverLevelId","static int fixedLevel")}
${section("levels.h","typedef struct {int left,right,south,north,parked;}","static int customIdAt")}
static int battlefield=1;
${section("tanks.h","static int tankWrap(","static SVec tankJoint(")}
static int nativeTankControls(Actor *a){return 1;}
static void tankDrive(Actor *a,TankPilot *t){}
static Body *tankEnemy(int id){return &target;}
static SVec tankAimPoint(Body *b){return (SVec){21,2200,150};}
static SVec tankJoint(Actor *a,int bone){return (SVec){21,bone==11?200:100,150};}
static int tankSight(SVec p,SVec q){return 1;}
${section("tanks.h","static void tankMove(","static void verifyTanks(")}
static void cannon(void){
    Skeleton rig={0};
    Body b={.skeleton=&rig};
    Actor a={.number=1,.what=2,.state=ACTOR_ACTS,.body=&b,.health=250};
    TankPilot pilots[2]={0};
    tankPilots=pilots;tankSlots=2;pilots[1].active=1;
    ticks=0;restoring=1;
    tankMove(&a);
    assert(!draw && !pitch && !yaw && pilots[1].shots==1);
    pilots[1].legacyReload=0;
    ticks=pilots[1].frame=1;restoring=0;
    a.time=12287;tankMove(&a);
    assert(!draw && pilots[1].shots==1);
    a.time=12288;tankMove(&a);
    assert(draw==2 && pitch==56 && yaw==22 && !a.time && pilots[1].shots==2);
    assert(a.shot==&shot && shell.target==&target && shell.unk80==1);
    assert(shot.matrix.t[0]==21 && shot.matrix.t[1]==200 && shot.matrix.t[2]==150);
    assert((inputs[1].block&ORIGINAL_TANK) && !(inputs[0].block&ORIGINAL_TANK));
    draw=0;rolls[0]=rolls[1]=4095;restoring=1;a.time=12288;tankMove(&a);
    assert(draw==2 && pitch==-56 && yaw==-22 && !a.time);
    // Weight every pair of 12-bit RNG draws. Stationary circular target
    // centred on the aim line, radius 80 plus 20 for the shell. No splash.
    unsigned counts[113]={0},sides[45]={0},hits[3]={0};
    for(int i=0;i<4096;i++){counts[i*113>>12]++;sides[i*45>>12]++;}
    for(int i=0;i<113;i++)for(int j=0;j<45;j++){
        rolls[0]=(i*4096+112)/113;rolls[1]=(j*4096+44)/45;draw=0;
        a.time=12288;tankMove(&a);
        assert(pitch==56-i && yaw==22-j);
        double angle=M_PI/2048,dx=tan(yaw*angle),dz=tan(pitch*angle)/cos(yaw*angle);
        for(int k=0;k<3;k++)if(hypot(dx,dz)*(1000<<k)<=100)hits[k]+=counts[i]*sides[j];
    }
    for(int k=0;k<3;k++)printf("%d: 100%% -> %.2f%%\n",1000<<k,hits[k]*100./16777216);
    assert(hits[0]==16777216 && hits[1]<hits[0] && hits[2]<hits[1]);
}
static void step(unsigned tick,int guard,int expect){
    int actions=0,buttons=0;
    Player p={0};
    ticks=tick;
    recordInput(tick,&actions,&buttons,&guard,&p);
    frameSkill(tick,1);
    assert(combatStats.skill==expect && guard==(restoring?2:1));
}
static void campaign(int deaths){
    rating=startRating(0,1);
    for(D_800B6AD4=0;D_800B6AD4<11;D_800B6AD4++){
        for(int i=0;i<deaths;i++){
            combatStats.deaths=1;
            CampaignRating retry=resultRating(0);
            assert(resultRating(0).deaths==retry.deaths); // failed launch
            rating=retry;
            assert(validRating(&rating,D_800B6AD4));
            assert(levelReductions(rating.failures)==(i>=2)+(i>=6));
            combatStats.deaths=0;
            rating=resultRating(0); // voluntary restart
        }
        frameSkill(0,0);
        rating=resultRating(1);
        assert(rating.skills[D_800B6AD4]==combatStats.skill);
        assert(rating.skill==(deaths?D_800B6AD4?0:2:min(5+D_800B6AD4,9)));
        printf("%u ",rating.skill);
    }
    assert(validRating(&rating,11));
    printf("rank %d\n",finalRating(&rating));
}
// Run the menu load's real child command builder and argument decoder.
static unsigned menuRetry(void){
    int ready=1,original=0;
    char *next="",*option=" --load --restored=1";
    void *carry=NULL;
    enum {capacity=96,ERROR_INSUFFICIENT_BUFFER=-1};
    ${section("progression.h","char args[capacity];","if(carry)encodeState")}
    unsigned retry=0;
    char *argv[]={strstr(args,"--retry=")};
    int i=0;
    if(!argv[0])return 0;
    ${section("viewer.c",'else if(!strncmp(argv[i],"--retry="','else if(!strncmp(argv[i],"--restored="')}
    return retry;
}
static void retries(void){
    D_800B6AD4=1;
    CampaignRating slot={.next=1,.skill=5,.skills={4}};
    rating=slot;
    combatStats.deaths=1;
    unsigned carry=menuRetry();
    assert(!rating.deaths); // unsuccessful launch leaves the parent alone
    rating=slot;
    combatStats.deaths=0;
    applyRetry(&rating,carry);
    applyRetry(&rating,carry);
    assert(rating.levelDeaths==1 && rating.deaths==1);
    combatStats.deaths=1;
    rating=resultRating(0);
    assert(rating.levelDeaths==2 && rating.deaths==2 && rating.skill==5);
    combatStats.deaths=0;
    CampaignRating newer=rating;
    applyRetry(&newer,carry);
    assert(newer.deaths==2); // later save
    for(int n=3;n<=8;n++){
        combatStats.deaths=1;
        carry=menuRetry();
        combatStats.deaths=0;
        rating=slot;
        applyRetry(&rating,carry);
        assert(validRating(&rating,1) && rating.deaths==n && rating.levelDeaths==n);
        assert(rating.skill==(n<7?4:3));
        assert(resultRating(0).skill==rating.skill);
    }
    CampaignRating other=startRating(0,1);
    other.deaths=other.levelDeaths=other.failures=1;
    applyRetry(&other,carry);
    assert(other.deaths==1 && other.levelDeaths==1 && other.skill==4);
}
static void escort(int mixed){
    rating=startRating(0,1);
    for(D_800B6AD4=0;D_800B6AD4<9;D_800B6AD4++)rating=resultRating(1);
    CampaignRating slot=rating;
    assert(slot.skill==9);
    for(int n=1;n<=8;n++){
        D_800B6AD8=12;
        combatStats.deaths=mixed && n==2;
        if(n%2)rating=resultRating(0);
        else{
            unsigned snapshot=menuRetry();
            rating=slot;
            applyRetry(&rating,snapshot);
            applyRetry(&rating,snapshot);
        }
        D_800B6AD8=combatStats.deaths=0;
        rating=resultRating(0); // pause restart
        assert(rating.skill==9-(n>=3)-(n>=7));
        assert(rating.deaths==(mixed && n>=2));
    }
    rating=resultRating(1);
    assert(validRating(&rating,10) && rating.skill==(mixed?7:8));
    D_800B6AD4++;
    rating=resultRating(1);
    assert(validRating(&rating,11) && rating.skill==(mixed?7:9));
}
#include "vehicle_aim.h"
int main(void){
    assert(vehicleAimCost(0,-1,1,32)<0);
    assert(vehicleAimCost(0,32,32,32)==32);
    assert(vehicleAimCost(0,33,33,32)<0 && vehicleAimCost(0,33,33,37)==33);
    assert(vehicleAimCost(22,25,34,37)>0 && vehicleAimCost(-22.01f,25,34,37)<0);
    assert(vehicleAimCost(-4,10,11,26)==12.4f);
    escort(0);escort(1);
    retries();
    campaign(0);campaign(9);
    // Old SWAMP retry after a clean FEDSHIP. No per-level counts yet.
    D_800B6AD4=1;
    rating=(CampaignRating){.next=1,.skill=5,.skills={4},.deaths=1};
    assert(validRating(&rating,1));
    combatStats.deaths=1;
    for(int i=0;i<3;i++)rating=resultRating(0);
    assert(validRating(&rating,1) && rating.skill==4 && rating.deaths==4);
    combatStats.deaths=0;
    assert(winningSkill(3,2)==4 && winningSkill(3,3)==3 && winningSkill(4,1)==4);
    for(int run=0;run<500;run++){
        rating=startRating(0,1);
        for(D_800B6AD4=0;D_800B6AD4<11;D_800B6AD4++){
            combatStats.deaths=1;
            for(int n=rand()%12;n;n--)rating=resultRating(0);
            combatStats.deaths=0;
            rating=resultRating(1);
            assert(validRating(&rating,D_800B6AD4+1));
        }
    }
    rating=startRating(3,1);
    frameSkill(0,0);assert(combatStats.skill==4);
    rating.skill=8;campaignMap=0;
    frameSkill(0,0);assert(combatStats.skill==4);
    campaignMap=1;
    step(0,1,8);step(1,1,8);
    restoring=1;rating.skill=10; // no companion
    frameSkill(0,0);assert(combatStats.skill==8);
    step(0,0,8);step(1,0,8);
    inputs[0].block=NATIVE_GUARD; // pre-change prefix
    rating.skill=6;
    frameSkill(0,0);assert(combatStats.skill==4);
    step(0,0,4);
    restoring=0;step(1,1,6);
    restoring=1;step(0,0,4);step(1,0,6);
    restoring=0;rating.skill=0;step(2,1,0);
    restoring=1;step(2,0,0);
    shield();
    cannon();
    free(inputs);
}
`;
const dir=mkdtempSync(tmpdir()+"/original-rules-"),exe=dir+"/check";
try {
    execFileSync("cc",["-std=gnu11","-Iinclude","-I.","-x","c","-","-o",exe,"-lm"],{input:code,cwd,stdio:["pipe","inherit","inherit"]});
    execFileSync(exe,[],{cwd,stdio:"inherit"});
} finally {
    try {unlinkSync(exe);} catch(e){if(e.code!=="ENOENT")throw e;}
    rmdirSync(dir);
}
