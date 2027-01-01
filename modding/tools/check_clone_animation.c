// Run with check_clones.py animation.
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "game.h"

typedef struct {s16 sin,cos;} SinCos;
static SinCos modelAngles[1024];
#include "clones/animation_matrices.h"
#include "clones/animation_tracks.h"
#include "clones/animation_pose.h"

static unsigned nextWord(void){
    static unsigned n=73;
    n=n*1664525u+1013904223u;
    return n;
}
static Matrix randomMatrix(void){
    Matrix m;
    for(int i=0;i<3;i++){
        for(int j=0;j<3;j++)m.m[i][j]=(s16)(nextWord()>>16);
        m.t[i]=(s32)nextWord();
    }
    m.turn=nextWord();
    return m;
}

// Sum exactly, then wrap once before the arithmetic shift. The local
// translation uses only the low half of each word.
static Matrix referenceTransform(Matrix a,Matrix b){
    Matrix expected={0};
    for(int i=0;i<4;i++)for(int j=0;j<3;j++){
        long long sum=0;
        for(int k=0;k<3;k++)sum+=(long long)a.m[k][j]*(i<3?b.m[i][k]:(s16)b.t[k]);
        s32 n=(s32)(u32)sum>>12;
        if(i==3)expected.t[j]=(u32)a.t[j]+(u32)n;
        else expected.m[i][j]=(s16)n;
        if(i==2 && j==2)expected.turn=(u32)n>>16;
    }
    return expected;
}
static void checkComposition(void){
    for(int i=0;i<50000;i++){
        Matrix a=randomMatrix(),b=randomMatrix();
        if(!i){
            // Two -32768 * -32768 products overflow a signed 32-bit sum.
            for(int j=0;j<3;j++)for(int k=0;k<3;k++)a.m[j][k]=b.m[j][k]=-32768;
            b.t[0]=b.t[1]=-32768;b.t[2]=0;
        }
        Matrix z=referenceTransform(a,b),x=a,y=b,out;
        composeBoneTransforms(&out,&a,&b);
        composeBoneTransforms(&x,&x,&b);
        composeBoneTransforms(&y,&a,&y);
        assert(!memcmp(&out,&z,sizeof z) && !memcmp(&x,&z,sizeof z) && !memcmp(&y,&z,sizeof z));
        z=referenceTransform(a,a);
        composeBoneTransforms(&a,&a,&a);
        assert(!memcmp(&a,&z,sizeof a));
    }
}

static void checkLocalPoses(AnimSeq *clip){
    static LocalPose cache[POSE_SLOTS];
    static Model model;
    ModelBone rest[3]={{.groups=1,.children=2,.child=1},
                       {.place={8,0,0,0},.next=2},{.place={0,12,0,0}}};
    model=(Model){.bones=rest,.boneCount=3};
    AnimTrack track={.flags=TRACK_SHOWS,.anim=clip,.time=6<<12,.blend=4096,.groupPriority=2};
    for(int i=0;i<8;i++){
        // Priority and hold changes deliberately reuse the same hash slot.
        AnimState state={.tracks={track,track,track},.paused=i==7};
        state.tracks[1].groupPriority=i<2?1:3;
        state.tracks[1].blend=2048;
        if(i>=3)state.tracks[1].marks=MARK_HOLD;
        state.tracks[2].flags=TRACK_PLAYS;
        if(i>=5)state.tracks[0].flags=state.tracks[1].flags=0;
        AnimState expected=state;
        Matrix root={.m={{4096,0,0},{0,4096,0},{0,0,4096}},.t={100*i,1,-3}};
        SVec offsets[3]={{0},{.y=(i&1)?2048:0},{0}};
        Matrix bones[3]={{.turn=7},{.turn=8},{.turn=123}};
        Matrix reference[3];
        memcpy(reference,bones,sizeof bones);
        Skeleton s={.model=(uintptr_t)&model,.anim=&state,.bones=bones,
                    .rotationOffsets=offsets,.flags=(i&1)?4:0,.hidden=2};
        Skeleton other=s;
        other.bones=reference;
        other.anim=&expected;
        updateSkeletonPose(&other,&root);
        poseSkeleton(&s,&root,cache);
        assert(!memcmp(reference,bones,sizeof bones));
        for(int j=0;j<4;j++)
            assert(!memcmp(state.tracks[j].passedKeys,expected.tracks[j].passedKeys,
                           sizeof state.tracks[j].passedKeys));
        assert(state.tracks[2].passedKeys[0]==!state.paused);
        if(i&1)assert(bones[2].turn==123);
    }
}

int main(void){
    checkComposition();
    // A non-PIE static model fits the runtime's 32-bit pointer field.
    static Model model;
    assert((uintptr_t)&model<=UINT32_MAX);
    ModelBone rest={.groups=1};
    model=(Model){.bones=&rest,.boneCount=1};
    SVec offsets={0};
    AnimState state={0};
    Matrix bone={0},root={.m={{4096,0,0},{0,4096,0},{0,0,4096}}};
    Skeleton skeleton={.model=(uintptr_t)&model,.anim=&state,.bones=&bone,.rotationOffsets=&offsets};
    state.skeleton=&skeleton;
    modelAngles[0].cos=4096;
    modelAngles[512].cos=-4096;
    struct {AnimSeq seq; AnimKey keys[4];} clip={
        {.bones=1,.groups=1,.moves=1,.length=8,.keys={4}},
        {{2,0,0,0},{ANIM_PLACES|ANIM_ANGLES,120,0,0},{4,12,0,0},{0,-120,0,0}}
    };
    checkLocalPoses(&clip.seq);
    AnimTrack *t=state.tracks;
    t->marks=MARK_KEY|MARK_FROM|MARK_ENDED|MARK_PASSED;
    t->key=4;
    t->from=2;
    assert(startAnimationOnAvailableTrack(&state,&clip.seq,1,4)==0);
    assert(t->marks==(MARK_KEY|MARK_FROM));
    resumeAnimationTrackAtFullBlend(&state,0);
    advanceAnimationTrackTime(&state,0,4<<12);
    t->flags=TRACK_PLAYS;
    updateSkeletonPose(&skeleton,&root);
    assert(t->passedKeys[0]==1 && bone.t[0]==0);
    advanceAnimationTrackTime(&state,0,5<<12);
    assert(t->last==2<<12 && !t->passedKeys[0] && (t->marks&MARK_ENDED) && (t->marks&MARK_PASSED));
    t->flags|=TRACK_SHOWS;
    updateSkeletonPose(&skeleton,&root);
    assert(bone.t[0]==24 && bone.m[2][2]==-4096 && bone.turn==65535);

    // Packed X=12 becomes second priority and excludes the rank-5 track.
    t->blend=2048;
    assert(startAnimationOnAvailableTrack(&state,&clip.seq,8,2)==1);
    assert(startAnimationOnAvailableTrack(&state,&clip.seq,9,5)==2);
    updateSkeletonPose(&skeleton,&root);
    assert(bone.t[0]==12);
    t->flags=TRACK_STOPS|TRACK_KEPT;
    fadeOutAnimationTrack(&state,0,0);
    assert(updateAnimationTrackAndBlend(&state,256,0,7)==7);
    assert(t->blend==-2048 && t->flags==(TRACK_STOPS|TRACK_KEPT));

    root.t[0]=65537;
    composeBoneTransforms(&root,&root,&root);
    assert(root.t[0]==65538);
    scaleMatrixAxes(&root,(s16[]){4090,4101,4096});
    assert(root.m[0][0]==4096);
    scaleMatrixAxes(&root,(s16[]){4090,4102,-4096});
    assert(root.m[0][0]==4090 && root.turn==65535);
}
