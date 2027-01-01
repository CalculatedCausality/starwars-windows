#pragma once

// Skeletal sampling adapted from game_57738.c (MIT, see native/LICENSE).
#include "animation_interpolation.h"

typedef struct {
    AnimTrack *track;
    const u16 *offsets;
} PoseTrack;

// Only moving bones have offsets. Each starts with position and rotation;
// later keys store just the channels that vary.
static const AnimKey *nextBoneKeys(AnimSeq *seq,const u16 **offsets){
    unsigned words=**offsets;
    (*offsets)++;
    return (const AnimKey *)((const u8 *)seq+4*words);
}

static int boneKeyStride(const AnimKey *keys){
    unsigned channels=ANIM_PLACES|ANIM_ANGLES;
    return (keys[1].time&channels)==channels?2:1;
}

static void advanceBoneKeys(AnimTrack *track){
    AnimSeq *seq=track->anim;
    const u16 *offsets=seq->keys;
    unsigned now=(u32)track->time>>12;
    for(int bone=0;bone<seq->bones;bone++){
        if(!(seq->moves&(1u<<bone)))continue;
        const AnimKey *keys=nextBoneKeys(seq,&offsets);
        int count=(keys[0].time&127)-1,stride=boneKeyStride(keys);
        int n=track->passedKeys[bone];
        while(n!=count && keys[2+n*stride].time<=now)n++;
        track->passedKeys[bone]=n;
    }
}

typedef struct {Vec3 place,angles;} BoneDelta;

static BoneDelta sampleBoneDelta(AnimTrack *track,const AnimKey *keys,int bone,SVec rest){
    int channels=keys[1].time,stride=boneKeyStride(keys);
    int count=(keys[0].time&127)-1,n=track->passedKeys[bone];
    const AnimKey *next=keys+2+n*stride;
    const AnimKey *current=next-stride;
    const AnimKey *place=n && (channels&ANIM_PLACES)?current:keys;
    const AnimKey *angles=n && (channels&ANIM_ANGLES)?next-1:keys+1;
    int hold=(track->marks&MARK_HOLD) || (keys[0].time&ANIM_HOLDS);
    s32 part=0;
    if(count && !(n==count && hold)){
        int from=n?current->time:0;
        int to=n==count?(u8)track->anim->length:next->time;
        part=(s16)((track->time-(from<<12))/(to-from));
    }
    const AnimKey *endPlace=n!=count && (channels&ANIM_PLACES)?next:keys;
    const AnimKey *endAngles=n!=count && (channels&ANIM_ANGLES)?next+stride-1:keys+1;
    // Key positions are relative, angles absolute. Blend the rest-pose deltas.
    BoneDelta delta={
        {interpolateBonePosition(4*place->x,4*endPlace->x,part),
         interpolateBonePosition(4*place->y,4*endPlace->y,part),
         interpolateBonePosition(4*place->z,4*endPlace->z,part)},
        {interpolateBoneAngle(angles->x,endAngles->x,part)-rest.x,
         interpolateBoneAngle(angles->y,endAngles->y,part)-rest.y,
         interpolateBoneAngle(angles->z,endAngles->z,part)-rest.z}
    };
    if(track->blend!=4096){
        delta.place.x=delta.place.x*track->blend>>12;
        delta.place.y=delta.place.y*track->blend>>12;
        delta.place.z=delta.place.z*track->blend>>12;
        delta.angles.x=delta.angles.x*track->blend>>12;
        delta.angles.y=delta.angles.y*track->blend>>12;
        delta.angles.z=delta.angles.z*track->blend>>12;
    }
    return delta;
}

static void poseLocalBone(Matrix *out,ModelBone *rest,int bone,PoseTrack *shown,int count){
    BoneDelta sum={0};
    int first=0,second=0,blend=0;
    for(int i=0;i<count;i++){
        AnimTrack *track=shown[i].track;
        AnimSeq *seq=track->anim;
        int rank=(seq->groups&rest->groups)?track->groupPriority:track->defaultPriority;
        // Consume the offset even if priority excludes this bone. Tracks
        // without a key still compete with a zero delta.
        const AnimKey *keys=NULL;
        if(seq->moves&(1u<<bone))keys=nextBoneKeys(seq,&shown[i].offsets);
        if(second>rank || (first>rank && (blend&0xf000)))continue;
        if(rank<first){
            // Compatibility: the runner-up comparison reads packed X/Y
            // instead of rank. This can exclude a later winning track.
            u32 packed=(u16)sum.place.x|((u32)sum.place.y<<16);
            if((s32)((s8)second-packed)<=0)second=(u8)packed;
            continue;
        }
        BoneDelta delta={0};
        if(keys)delta=sampleBoneDelta(track,keys,bone,rest->angles);
        if(rank>first){
            second=first;
            first=rank;
            sum=delta;
            blend=track->blend;
        }else{
            sum.place.x+=delta.place.x;
            sum.place.y+=delta.place.y;
            sum.place.z+=delta.place.z;
            sum.angles.x+=delta.angles.x;
            sum.angles.y+=delta.angles.y;
            sum.angles.z+=delta.angles.z;
            blend+=track->blend;
        }
    }
    SVec place={rest->place.x+sum.place.x,rest->place.y+sum.place.y,rest->place.z+sum.place.z,0};
    SVec angles={rest->angles.x+sum.angles.x,rest->angles.y+sum.angles.y,rest->angles.z+sum.angles.z,0};
    buildEulerTransformMatrix(out,&angles,&place);
}

static void poseBoneTree(Skeleton *s,ModelBone *bones,int bone,Matrix *parent){
    Matrix *world=&s->bones[bone];
    composeBoneTransforms(world,parent,world);
    int child=bones[bone].child;
    for(int i=0;i<bones[bone].children;i++){
        if(!(s->flags&(1u<<child)))poseBoneTree(s,bones,child,world);
        child=bones[child].next;
    }
}

// Share parent-relative transforms only within one pass over the bodies.
// A collision replaces the slot; verify every sampling input before reuse.
enum { POSE_SLOTS=256, POSE_BONES=32 };
typedef struct {
    Model *model;
    int count;
    AnimTrack tracks[4];
    Matrix bones[POSE_BONES];
} LocalPose;

static int samePoseTrack(const AnimTrack *a,const AnimTrack *b){
    return a->anim==b->anim && a->time==b->time && a->blend==b->blend
        && a->groupPriority==b->groupPriority && a->defaultPriority==b->defaultPriority
        && !((a->marks^b->marks)&MARK_HOLD)
        && !memcmp(a->passedKeys,b->passedKeys,sizeof a->passedKeys);
}

static const Matrix *sampleLocalPose(LocalPose *cache,Model *model,PoseTrack *shown,int count){
    unsigned key=(uintptr_t)model>>3;
    for(int i=0;i<count;i++){
        AnimTrack *t=shown[i].track;
        key=key*31+((uintptr_t)t->anim>>2)+t->time*2654435761u+t->blend;
    }
    LocalPose *p=&cache[(key^(key>>16))&(POSE_SLOTS-1)];
    if(p->model==model && p->count==count){
        int i=0;
        while(i<count && samePoseTrack(&p->tracks[i],shown[i].track))i++;
        if(i==count)return p->bones;
    }
    p->model=model;
    p->count=count;
    for(int i=0;i<count;i++)p->tracks[i]=*shown[i].track;
    for(int i=0;i<model->boneCount;i++)
        poseLocalBone(&p->bones[i],&model->bones[i],i,shown,count);
    return p->bones;
}

static void poseSkeleton(Skeleton *s,Matrix *root,LocalPose *cache){
    if(!s->anim || s->anim->paused)return;
    PoseTrack shown[4];
    int count=0;
    for(int i=0;i<4;i++){
        AnimTrack *track=&s->anim->tracks[i];
        if(!track->flags)continue;
        advanceBoneKeys(track);
        if(track->flags&TRACK_SHOWS)shown[count++]=(PoseTrack){track,track->anim->keys};
    }
    Model *model=(Model *)(uintptr_t)s->model;
    const Matrix *sample=cache && (unsigned)model->boneCount<=POSE_BONES
        ?sampleLocalPose(cache,model,shown,count):NULL;
    SVec *offsets=s->rotationOffsets;
    for(int i=0;i<model->boneCount;i++){
        Matrix *local=&s->bones[i];
        if(sample){
            // Euler construction leaves turn untouched, even on detached limbs.
            memcpy(local->m,sample[i].m,sizeof local->m);
            memcpy(local->t,sample[i].t,sizeof local->t);
        }else poseLocalBone(local,&model->bones[i],i,shown,count);
        if(offsets[i].x || offsets[i].y){
            Matrix rotation;
            buildEulerRotationMatrix(&rotation,&offsets[i]);
            composeBoneTransforms(local,local,&rotation);
        }
    }
    poseBoneTree(s,model->bones,0,root);
}

void updateSkeletonPose(Skeleton *s,Matrix *root){
    poseSkeleton(s,root,NULL);
}
