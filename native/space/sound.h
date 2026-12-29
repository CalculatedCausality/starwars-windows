#ifndef NATIVE_SPACE_SOUND_H
#define NATIVE_SPACE_SOUND_H

/* Direct FEDSHIP.PCV tones. Keep the listener and event history local to
   this pilot; the network can deliver the same simulation tick repeatedly. */
static struct {
    SpaceShip previous[SPACE_SEATS];
    int tick,result,warning,hit,lock,wing;
    s16 engine[2];
    double rate[2];
    float gain[2],left[VOICE_COUNT],right[VOICE_COUNT];
} spaceAudio;

static void spaceCue(int tone,float volume,float pan,float pitch){
    if(volume<.008f)return;
    int i=effectVoice((SoundDef){.id=tone,.volume=128,.flags=1},NULL,NULL);
    if(i<0)return;
    voices[i].step*=pitch;
    spaceAudio.left[i]=volume*(1.f-fmaxf(0,pan));
    spaceAudio.right[i]=volume*(1.f+fminf(0,pan));
}

static void spaceSoundReset(void){
    for(int i=FX_BUS;i<VOICE_COUNT;i++)stopVoice(i);
    memset(&spaceAudio,0,sizeof spaceAudio);
    spaceAudio.tick=-1;
    /* Keep the cockpit dry even if the corridor reverb was enabled. */
    reverb.size=0;
    for(int k=0;k<2;k++){
        spaceAudio.engine[k]=-1;
        int i=effectVoice((SoundDef){.id=k?117:77,.volume=128,.flags=1|SND_LOOPS},
                          &spaceAudio.engine[k],NULL);
        if(i<0)continue;
        spaceAudio.rate[k]=voices[i].step;
        voices[i].left=voices[i].right=0;
    }
    setPriorityMusicTrack(89); /* FEDSHIP SOUND 259 */
    Voice *music=&voices[MUSIC_BUS];
    if(music->clip.data && music->clip.loop<0)music->clip.loop=0;
}

static void spaceEvents(const SpaceMatch *m,int seat){
    const SpaceShip *p=&m->ship[seat],*last=&spaceAudio.previous[seat];
    int elapsed=spaceAudio.tick<0?1:m->tick-spaceAudio.tick;
    int nearest=-1;
    float best=650,side=0;
    SpaceVec right=spaceRight(p->yaw);
    for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=&m->ship[i],*old=&spaceAudio.previous[i];
        SpaceVec delta=spaceSub(s->pos,p->pos);
        float d=spaceLength(delta),pan=.92f*spaceDot(delta,right)/(d+16);
        if(spaceAudio.tick>=0 && (s->deaths>old->deaths || (!s->hp && old->hp))){
            /* 84 is the level's 0x8116 explosion; 85 is 0x8117. */
            spaceCue(d<480?84:85,i==seat?.30f:.18f/(1+d*d/360000.f),
                     pan,d<480?1.f:.74f);
        }
        if(!s->hp)continue;
        /* Compare to the cooldown expected after skipped snapshots. */
        if(s->missile>0 && s->missile>old->missile-elapsed)
            spaceCue(224,i==seat?.20f:.09f/(1+d*d/160000.f),pan,.89f);
        if(s->laser<=0 || s->laser<=old->laser-elapsed)continue;
        if(i==seat){
            float wing=(spaceAudio.wing++&1)?.21f:-.21f;
            spaceCue(i&1?235:218,.16f,wing,(i&1?.84f:1.04f)+wing*.14f);
        }else if(d<best){
            nearest=i;best=d;side=pan;
        }
    }
    if(nearest>=0)
        spaceCue(nearest&1?235:218,.078f/(1+best*best/95000.f),side,
                 (nearest&1?.81f:1.f)+.015f*(nearest%5));
    if(p->hp){
        if(!last->hp)spaceCue(109,.14f,0,.84f);
        if(p->hp<last->hp && m->tick>=spaceAudio.hit){
            spaceCue(223,.20f,0,1.12f);
            spaceAudio.hit=m->tick+5;
        }
        /* The launch tick clears lock; chime during final acquisition. */
        if(p->target>=0 && p->lock>=SPACE_LOCK-6 &&
           (last->lock<SPACE_LOCK-6 || last->target!=p->target) && m->tick>=spaceAudio.lock){
            spaceCue(111,.14f,0,1.15f);
            spaceAudio.lock=m->tick+12;
        }
        if(p->hp<=25 && m->tick>=spaceAudio.warning){
            spaceCue(103,.18f,0,.55f);
            spaceAudio.warning=m->tick+SPACE_HZ*2;
        }
    }
    memcpy(spaceAudio.previous,m->ship,sizeof m->ship);
    spaceAudio.tick=m->tick;
}

static void spaceSoundTick(const SpaceMatch *m,int seat){
    if((unsigned)seat>=SPACE_SEATS)seat=0;
    const SpaceShip *p=&m->ship[seat];
    if(!spaceAudio.result && m->tick>spaceAudio.tick)spaceEvents(m,seat);
    if(!spaceAudio.result && m->winner>=0){
        spaceAudio.result=1;
        /* FEDSHIP SOUND 121, 266 (death), or 289 for a draw. */
        int won=m->winner==(seat&1);
        setPriorityMusicTrack(m->winner==2?88:won?102:147);
        spaceCue(won?111:85,.16f,0,won?1.3f:.75f);
    }
    Voice *music=&voices[MUSIC_BUS];
    if(music->clip.data){
        double edge=music->clip.frames-music->pos;
        if(music->clip.loop==0)edge=fmin(edge,music->pos);
        music->left=music->right=(spaceAudio.result?.23f:.16f)*
            fmaxf(0,fminf(1,(float)edge/7350.f));
    }
    float speed=fminf(1,p->speed/9.f); /* metres per simulation tick */
    float blend=p->boost?1.f:.75f*speed;
    for(int k=0;k<2;k++){
        int i=spaceAudio.engine[k];
        if(i<FX_BUS)continue;
        float target=k?.15f*blend:.24f*(1-blend);
        if(!p->hp || spaceAudio.result)target=0;
        spaceAudio.gain[k]+=.17f*(target-spaceAudio.gain[k]);
        spaceAudio.left[i]=spaceAudio.right[i]=spaceAudio.gain[k];
        double rate=spaceAudio.rate[k]*(.76+.58*speed+(p->boost?.22:0));
        voices[i].step+=.18*(rate-voices[i].step);
    }
    /* Bound even coherent full-scale samples. Music crossfades are linear
       and occupy at most .23. Retain unscaled gains as voices finish. */
    float left=0,right=0;
    for(int i=FX_BUS;i<VOICE_COUNT;i++)if(voices[i].clip.data){
        left+=spaceAudio.left[i];right+=spaceAudio.right[i];
    }
    float scale=.75f/fmaxf(.75f,fmaxf(left,right));
    for(int i=FX_BUS;i<VOICE_COUNT;i++)if(voices[i].clip.data){
        voices[i].left=scale*spaceAudio.left[i];
        voices[i].right=scale*spaceAudio.right[i];
    }
    if(device)pumpAudio();
    else{
        mixAudio(offlineMix[0]);
        mixAudio(offlineMix[1]);
    }
}

#endif
