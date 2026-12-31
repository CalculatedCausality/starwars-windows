#pragma once

// Four playback slots shared by body animation, scripts and key sounds.
// Adapted from anim.c (MIT, see native/LICENSE).
void clearAnimationTrack(AnimState *state,s32 slot){
    AnimTrack *track=&state->tracks[slot];
    track->flags=0;
    track->anim=NULL;
}

void restartAnimationTrack(AnimState *state,s32 slot){
    AnimTrack *track=&state->tracks[slot];
    memset(track->passedKeys,0,sizeof track->passedKeys);
    track->marks&=~(MARK_ENDED|MARK_PASSED);
    track->time=track->last=0;
    track->flags=TRACK_PLAYS|TRACK_SHOWS;
}

s32 startAnimationOnAvailableTrack(AnimState *state,AnimSeq *seq,s32 otherRank,s32 groupRank){
    int slot;
    for(slot=0;slot<4;slot++)if(!state->tracks[slot].flags)break;
    if(slot==4){
        for(slot=0;slot<4;slot++){
            unsigned flags=state->tracks[slot].flags;
            if((flags&TRACK_FADES_OUT) && !(flags&(TRACK_KEPT|TRACK_STAYS)))break;
        }
        if(slot==4)return -1;
    }
    AnimTrack *track=&state->tracks[slot];
    track->anim=seq;
    track->blend=0;
    track->defaultPriority=otherRank;
    track->groupPriority=groupRank;
    track->speed=seq->speed;
    restartAnimationTrack(state,slot);
    return slot;
}

void fadeInAnimationTrack(AnimState *state,s32 slot,s32 duration){
    AnimTrack *track=&state->tracks[slot];
    track->flags=(track->flags&~TRACK_FADES_OUT)|TRACK_SHOWS|TRACK_FADES_IN;
    track->blendSpeed=duration>0?0x100000/duration:4096;
}

void fadeOutAnimationTrack(AnimState *state,s32 slot,s32 duration){
    AnimTrack *track=&state->tracks[slot];
    track->flags&=~TRACK_FADES_IN;
    if(!track->anim)return;
    track->flags|=TRACK_FADES_OUT;
    track->blendSpeed=duration>0?0x100000/duration:4096;
}

void resumeAnimationTrackAtFullBlend(AnimState *state,s32 slot){
    AnimTrack *track=&state->tracks[slot];
    track->blend=4096;
    track->flags=(track->flags|TRACK_SHOWS)&~TRACK_STOPS;
}

void advanceAnimationTrackTime(AnimState *state,s32 slot,s32 step){
    AnimTrack *track=&state->tracks[slot];
    if(!track->anim || !step)return;
    s32 key=track->key<<12,end=track->anim->length<<12;
    track->time=track->last+step;
    if((track->marks&MARK_KEY) && track->last<key && track->time>=key)
        track->marks|=MARK_PASSED;
    if(track->time>=end){
        s32 elapsed=track->time,restart=-1;
        track->marks|=MARK_ENDED;
        track->time=end;
        if(track->flags&TRACK_ENDS){
            clearAnimationTrack(state,slot);
            return; // Sounds still use the previous time.
        }
        // HOLD pins time without stopping playback. Marks outrank slot defaults.
        if(!(track->marks&MARK_HOLD)){
            if(track->marks&MARK_STOP)track->flags|=TRACK_STOPS;
            else if(track->marks&MARK_FROM)restart=track->from<<12;
            else if(track->flags&TRACK_STAYS)track->flags|=TRACK_STOPS;
            else if(track->flags&TRACK_FADES_AT_END){
                fadeOutAnimationTrack(state,slot,1024);
                track->flags|=TRACK_STOPS;
            }else if(!(track->flags&TRACK_HOLDS))restart=elapsed%end;
        }
        if(restart!=-1){
            track->time=restart;
            if(state->skeleton)memset(track->passedKeys,0,sizeof track->passedKeys);
        }
    }
    track->last=track->time;
}

s32 updateAnimationTrackAndBlend(AnimState *state,s32 elapsed,s32 slot,s32 step){
    AnimTrack *track=&state->tracks[slot];
    if(state->paused || !track->flags)return 0;
    if(!(track->flags&TRACK_STOPS)){
        if(!step)step=elapsed*track->speed*2;
        advanceAnimationTrackTime(state,slot,step);
    }
    // Fades continue on stopped tracks, including a fade started this frame.
    if(track->flags&TRACK_FADES_IN){
        track->blend+=(elapsed*track->blendSpeed)>>8;
        if(track->blend>=4096){
            track->blend=4096;
            track->flags&=~TRACK_FADES_IN;
        }
    }else if(track->flags&TRACK_FADES_OUT){
        track->blend-=(elapsed*track->blendSpeed)>>8;
        if(track->blend<=0){
            if(track->flags&TRACK_KEPT)track->flags=(track->flags&~TRACK_FADES_OUT)|TRACK_STOPS;
            else clearAnimationTrack(state,slot);
        }
    }
    return step;
}
