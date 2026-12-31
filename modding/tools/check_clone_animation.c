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

int main(void){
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
