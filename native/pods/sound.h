#ifndef NATIVE_POD_SOUND_H
#define NATIVE_POD_SOUND_H

/* Direct RACE.PCV tones, not LVL sound numbers. Script 65's SOUND 78
   resolves to tone 84, a repeating sample shared by five of the pods. */
static struct {
    s16 motor[POD_COUNT];
    double step[POD_COUNT];
    float gap[POD_COUNT];
    int primed,boosting,impact,repair,boostWait,hitWait,passWait,result;
} podAudio;

static void podStereo(Voice *v,float gain,float pan){
    v->left=gain*(1.f-fmaxf(0.f,pan));
    v->right=gain*(1.f+fminf(0.f,pan));
}

static void podCue(int tone,float gain,float pan){
    int channel=effectVoice((SoundDef){.id=tone,.volume=128,.flags=1},NULL,NULL);
    if(channel>=0)podStereo(&voices[channel],gain,pan);
}

static void podSoundReset(void){
    /* This process owns the mixer. Retire previous cues before reusing
       their owner slots, including on a restart during the finish music. */
    for(int i=FX_BUS;i<VOICE_COUNT;i++)stopVoice(i);
    memset(&podAudio,0,sizeof podAudio);
    for(int i=0;i<POD_COUNT;i++){
        podAudio.motor[i]=-1;
        int channel=effectVoice((SoundDef){.id=84,.volume=128,.flags=1|SND_LOOPS},
                                &podAudio.motor[i],NULL);
        if(channel<0)continue;
        Voice *v=&voices[channel];
        podAudio.step[i]=v->step;
        v->pos=v->clip.frames*i/POD_COUNT;
        podStereo(v,0,0);
    }
    /* Script 77: SOUND 145. The disc has no repeat point; soften the
       boundaries below when a long race needs another play. */
    if(voices[MUSIC_BUS].id==136)stopVoice(MUSIC_BUS);
    setPriorityMusicTrack(136);
    Voice *music=&voices[MUSIC_BUS];
    if(music->clip.data){
        music->clip.loop=0;
        podStereo(music,0,0);
    }
}

static void podSoundTick(const PodRace *r){
    const Pod *player=&r->pod[0];
    int result=r->phase==POD_RESULT;
    if(podAudio.boostWait)podAudio.boostWait--;
    if(podAudio.hitWait)podAudio.hitWait--;
    if(podAudio.passWait)podAudio.passWait--;

    if(result && !podAudio.result){
        if(podRank(r,0)==1)setPriorityMusicTrack(161); /* SOUND 143 */
        podCue(110,.17f,0);
    }
    podAudio.result=result;
    Voice *music=&voices[MUSIC_BUS];
    if(music->clip.data){
        double edge=music->clip.frames-music->pos;
        if(music->id==136)edge=fmin(edge,music->pos);
        float gain=music->id==161?.23f:result?.10f:.16f;
        podStereo(music,gain*fmaxf(0.f,fminf(1.f,(float)edge/11025.f)),0);
    }

    if(!result){
        if(r->tick<0 && r->tick%POD_HZ==0)podCue(109,.18f,0);
        if(r->tick==0){
            podCue(105,.22f,0);
            podCue(110,.13f,0);
            podAudio.passWait=POD_HZ;
        }
        if(player->boosting && !podAudio.boosting && !podAudio.boostWait){
            podCue(106,.19f,0);
            podAudio.boostWait=38;
        }
        if((player->impact>podAudio.impact || player->repair>podAudio.repair)
           && !podAudio.hitWait){
            podCue(player->repair?104:102,player->repair?.26f:.17f,0);
            podAudio.hitWait=18;
        }
    }
    podAudio.boosting=player->boosting;
    podAudio.impact=player->impact;
    podAudio.repair=player->repair;

    for(int i=0;i<POD_COUNT;i++){
        const Pod *p=&r->pod[i];
        int channel=podAudio.motor[i];
        float speed=fminf(1.f,fmaxf(0.f,p->speed/205.f));
        float gain=.12f+.10f*speed,pan=0;
        float pitch=.78f+.76f*speed+(p->boosting?.12f:0);
        if(i){
            float distance;
            if(!podActiveDistance(r,i,&distance)){
                /* Fade in place, keeping the last pan until inaudible. */
                if(channel>=FX_BUS){
                    Voice *v=&voices[channel];
                    v->left*=.75f;
                    v->right*=.75f;
                    if(fmaxf(v->left,v->right)<.00001f)stopVoice(channel);
                }
                continue;
            }
            float gap=distance-player->distance;
            if(r->length>0)gap=remainderf(gap,r->length);
            float side=p->side-player->side;
            float d=hypotf(gap,side);
            pan=.9f*side/(d+100.f);
            gain=(.022f+.035f*speed)/(1.f+d*d/1000000.f);
            float relative=p->speed-player->speed;
            pitch*=.91f+.025f*i-.10f*relative/205.f*gap/(d+100.f);
            float last=podAudio.gap[i];
            if(!result && r->tick>0 && podAudio.primed && !podAudio.passWait
               && d<850 && fabsf(relative)>16 && fabsf(gap-last)<350
               && ((last<0 && gap>=0) || (last>0 && gap<=0))){
                podCue(101,.12f*(1.f-d/1000.f),pan);
                podAudio.passWait=POD_HZ;
            }
            podAudio.gap[i]=gap;
        }
        if(channel<FX_BUS)continue;
        Voice *v=&voices[channel];
        if(p->repair){gain*=.25f;pitch=.65f;}
        if(result)gain=0;
        v->step+=.24*(podAudio.step[i]*pitch-v->step);
        float current=fmaxf(v->left,v->right);
        podStereo(v,current+(gain-current)*(result?.09f:.25f),pan);
    }
    podAudio.primed=1;
    if(device)pumpAudio();
    else{
        mixAudio(offlineMix[0]);
        mixAudio(offlineMix[1]);
    }
}

#endif
