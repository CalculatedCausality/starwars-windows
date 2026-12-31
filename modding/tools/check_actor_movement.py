"""Compare movement and attack traces against the released actor3 translation unit."""
from pathlib import Path
import re
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "native"
BASE = "31b372f1525caaf91ffc02f7d8f5d0afe463f6d0"


def released():
    def show(path):
        return subprocess.check_output(["git", "show", f"{BASE}:native/{path}"], cwd=ROOT, text=True)

    # Apply the release's actual tank and shooter substitutions.
    script = show("recovered.sh").split("elif [[ $unit == actor3 ]]; then", 1)[1]
    edits = re.findall(r"-e '([^']+)'", script.split(' "$source"', 1)[0])
    if len(edits) != 2:
        raise ValueError("Expected the two actor movement corrections")
    return subprocess.check_output(["sed", "-E", "-e", edits[0], "-e", edits[1]],
                                   input=show("src/actor3.c"), text=True)


HOST = r"""
#include <stdio.h>
#define M2CTX
#include "actor.h"
#define TPM_PORT
#define NON_MATCHING
#include "bridge.h"
#undef ADDR24
#define ADDR24(p) ((void*)(__UINTPTR_TYPE__)(p))
#define rand testRandom
#define D_800B6DDC activeShots
"""

CASES = r"""
Level level, *D_8009A9A0=&level;
Body player={.x=-50,.y=100,.z=300,.unk3C=2}, bolts[2];
Shot shots[2], *D_800B6DDC;
SVec D_800B7810, wall={500,10,100};
Body *D_8007A1BC;
s32 D_800B8208, D_8007A1B8, D_800B780C, D_800B7780=137, D_800B77F0;
int trial, draws, count, blockOffset, walls;
u32 seed=71;
int testRandom(void){ draws++; return seed=seed*1664525u+1013904223u; }
int ratan2(int y,int x){return ((y*3+x+2048)&4095)-2048;}
int computeShortestAngleDelta(int a,int b){return ((b-a+2048)&4095)-2048;}
int lookupFixedSine(int a){return (a*3&8191)-4096;}
int lookupFixedCosine(int a){return lookupFixedSine(a+1024);}
int SquareRoot0(int n){return n&4095;}
Body *getTargetablePlayerBody(void){return &player;}
ListNode **actorTargets(int w,int alt,int *n){*n=0;return NULL;}
int nearestBattleTarget(Actor*a,int w,ListNode**p,int n,Actor**o,int*d){return 0;}
int traceSegmentAgainstActorBlockingFaces(SVec*a,SVec*b){return trial&1;}
int traceSegmentAgainstAllFaces(SVec*a,SVec*b){return (a->z+b->z+trial)%3;}
void findGroundFaceAtPoint(SVec*at,FaceHit*hit){
    if(hit->distance!=FAR_AWAY)hit->distance+=at->x;
}
int compareActorScriptValues(int x,int how,int y){
    return (int[]){x==y,x>=y,x<=y,x!=y,x>y,x<y}[how];
}
SVec *getLastHitFaceCorner(void){return &wall;}
int findActorDetour(Actor*a,SVec*f,SVec*t,int d,int tries){t->x+=d;return trial&4;}
void setActorWaypoint(Actor*a,int i){a->place=i;}
int findSphereSweepHitFace(SVec*a,SVec*b,int h,int r,int skip,int how,int all){
    return trial & (1<<walls++);
}
int slideAlongWall(SVec*a,SVec*b,int x,int y){b->y++;return trial&4;}
int getWaterDepthAtPoint(SVec*at){return trial%5?12:FAR_AWAY;}
void copyLastHitNormal(SVec*a,SVec*b){*b=(SVec){128,-700,trial%1900};}
int findBodyAnimationByKind(Body*b,int k){return trial%4;}
AnimTrack *getBodyAnimationTrack(Body*b,int overlay){return &b->skeleton->anim->tracks[overlay];}
void squadAimed(Actor*a){printf(" squad");}
int nativeTankControls(Actor*a){printf(" tank");return trial%13==0;}
int setBoneRotationOffsetY(Body*b,u32 bone,int y){printf(" yaw:%u,%d",bone,y);return 1;}
int setBoneRotationOffsetX(Body*b,u32 bone,int x){printf(" pitch:%u,%d",bone,x);return 1;}
int findBodyBoneByKind(Body*b,int k){return k+10;}
int getBoneBoundingSphere(Body*b,int i,SVec*at){*at=(SVec){12,45,i};return 1;}
void getActorBonePosition(Actor*a,SVec*at,int i,int k){*at=(SVec){i,k,10};}
void aimActorBoneAtPoint(Actor*a,SVec*angles,SVec*at,SVec*t,int i,int k){
    printf(" aim:%d,%d,%d,%d",i,k,angles->x,angles->y);
    *at=(SVec){i,k,15}; angles->x+=i; angles->y-=k;
}
Shot *fireShot(int kind,SVec*at,int x,int y,int side){
    printf(" fire:%d,%d,%d,%d,%d,%d,%d",kind,at->x,at->y,at->z,x,y,side);
    int slot=count++;
    if((trial+slot)%11==0)return NULL;
    shots[slot].body=bolts+slot; bolts[slot].unk80=-1;
    return shots+slot;
}
void setBodyTarget(Body*b,Body*t){printf(" owner:%d,%d",b->unk80,t==&player);}
void heldShotTimerHook(Shot*s,int t){}
void heldShotAimHook(Shot*s,SVec*a,int x,int y){}
void shotOwnerLinkHook(Shot*s,Shot**by){}
Body *findNearestMatchingBody(Body*b,int what,int angle,int width,int range,int how){
    printf(" threat:%d,%d,%d,%d",what,width,range,how);
    return trial%3==0 || (how==3 && trial%3==1)?NULL:&player;
}
int prepareActorSaberBlock(Actor*a,Body*b,int*angle,int*off){
    *angle=270;*off=blockOffset;return trial%17==0;
}
int playBodyOverlayAnimation(Body*b,int anim,int how){printf(" block:%d,%d",anim,how);return 1;}
void selectActorForDebug(Actor*a){printf(" debug");}
void setCustomSoundParameter(int key,int value){printf(" param:%d,%d",key,value);}
int playCustomSoundEffect(int unused,int id,s16*owner,s16*at,int flags){
    printf(" sound:%d,%d,%d",id,*at,flags);return 1;
}
void spawnImpactEffectAtCoords(int unused,int x,int y,int z,int kind){
    printf(" impact:%d,%d,%d,%d",x,y,z,kind);
}

int main(void){
    int times[]={-1,0,204,205,1227,1228,1229,2456,2457,12287,12288};
    int offsets[]={-1025,-1024,-342,-341,-171,-170,-57,-56,-55,0,55,56,57,227,228,341,342,1024,1025};
    int gaps[]={FAR_AWAY,-102,-101,-90,-89,0,128,129};
    int kinds[]={2,3,4,5,7,9,10,11,12,16,18,24};
    for(trial=0;trial<8192;trial++){
        count=draws=walls=0;
        blockOffset=offsets[trial%19];
        AnimState state={0};
        AnimTrack *track=state.tracks;
        track->marks=(trial/3%8)*8;
        track->time=(trial/17%5)*8192;
        Skeleton skeleton={.anim=&state};
        BodyKind type={.animCount=trial%20};
        Body body={.kind=&type,.skeleton=&skeleton,.height=30,.bumps=1};
        Spawn spawn={.what=trial%5==0?8:2,.unk1A=315,.wayCount=1,.way={{-32768,110,72}}};
        spawn.shots[0]=kinds[trial/7%12];
        Actor a={.spawn=&spawn,.body=&body,.weight=1+trial%500,.what=2,.number=37,
                 .bones={trial%2,2,7,8},.anim=2,.animNext=trial%23?2:1,.sight=4096,
                 .turnSpeed=trial%67,.turns=trial%11-5,.speed=trial*79-220000,
                 .time=times[trial%11],.frames=trial%6,.moves=trial/5%8,.at={0,8,10},
                 .lean={-7,trial%7,20},.angle=trial-4096,.v={-6,4,trial%5000-3000}};
        a.flags=(trial%7?0:ACTOR_SHOCK)|(trial%13?0:ACTOR_STIFF);
        if(trial%2)a.shot=shots+1;
        printf("%d",trial);
        aimAndFireActorWeapon(&a,trial%3?8:trial/5%8,trial%7?0:32<<16,0,2);
        printf(" weapon:%d,%d,%d,%d,%d,%d",a.time,a.angleTo,a.animNext,track->marks,
               a.shot==shots?1:a.shot?2:0,draws);
        int strike=updateActorMeleeStrike(&a,0,2,trial%24,10);
        printf(" melee:%d,%d,%d,%d",strike,body.part,body.partWhat,body.weapon);
        int defend=defendActorAgainstShot(&a,3);
        int parry=defendActorAgainstStrike(&a,0,0,4);
        printf(" defend:%d,%d,%d,%d,%u",defend,parry,a.angleTo,draws,seed);
        state.tracks[1].marks=trial%2?MARK_ENDED:0;
        a.unk11C=trial%3==0;
        finishActorDefenseIfReady(&a);
        level.time=trial*170;
        playActorSaberBlockEffects(&a,trial%3);
        printf(" done:%d,%d,%d,%d",a.flags,state.tracks[1].marks,body.weapon,draws);
        bolts[0].side=trial%4;
        bolts[1].side=1;
        shots[0]=(Shot){.body=bolts,.next=shots+1,.what=BODY_SHOT,.at={10,30,40}};
        shots[1]=(Shot){.body=bolts+1,.what=trial%7?BODY_SHOT:0,.at={-280,50,0}};
        D_800B6DDC=trial%11?shots:NULL;
        int visible=checkActorViewCone(&a,trial%2?4<<16:0,trial*1048576,trial%3?512<<16:0);
        int near=checkActorHostileShotDistance(&a,trial%6,trial%360);
        printf(" sight:%d,%d,%d",visible,near,hasActorLineOfSight(&a,0));
        a.flags=ACTOR_LOOKS|(trial%7?0:ACTOR_PUSHED);
        a.goesRound=trial%3==0; a.stuck=trial%15;
        D_800B780C=trial%11==0;
        player.x=trial%4?-50:-32768;
        int reached=moveActorTowardGoal(&a,(trial/11%5)<<16,3,trial%120);
        printf(" route:%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",reached,a.flags,a.angleTo,
               a.turns,a.place,a.stuck,a.goesRound,a.to.x,a.to.y,a.to.z,D_800B780C);
        a.under.distance=gaps[trial/9%8]; a.under.nearest=gaps[trial/11%8];
        SVec to={7,8,9};
        printf(" traverse:%d",canActorTraverseGround(&a,&to));
        adjustActorAltitudeAndLean(&a,&to,&wall);
        int hit=resolveActorWallCollision(&a,&to);
        groundActorOrStartFall(&a,&to);
        printf(" ground:%d,%d,%d,%d,%d,%d,%d,%d",a.lean.x,a.lean.z,to.y,to.z,
               hit,a.unkE4,body.bumps,a.state);
        int jumped=updateActorJump(&a,2,0,trial%100-50);
        int stepped=updateActorSidestep(&a,2,trial%3-1);
        printf(" air:%d,%d,%d,%d,%d,%d,%d,%d,%d\n",jumped,stepped,a.flags,a.at.z,
               a.v.x,a.v.y,a.v.z,a.animNext,track->marks);
    }
}
"""


def main():
    with tempfile.TemporaryDirectory() as work:
        def trace(source):
            exe = Path(work) / "trace"
            subprocess.run(["clang", "-std=gnu11", "-O1", "-fno-inline", "-fwrapv",
                            "-fno-strict-aliasing", "-ffunction-sections", "-Wl,--gc-sections",
                            "-Iinclude", "-I.", "-x", "c", "-", "-o", exe],
                           cwd=NATIVE, text=True, input=HOST + source + CASES, check=True)
            return subprocess.check_output([exe], text=True).splitlines()

        baseline = trace(released())
        current = trace((NATIVE / "clones/actor_movement.c").read_text())
        for old, new in zip(baseline, current, strict=True):
            if old != new:
                raise AssertionError(f"released: {old}\ncurrent:  {new}")
        print(f"{len(current)} actor movement and attack traces matched")


if __name__ == "__main__":
    main()
