#ifndef NATIVE_SPACE_SOUND_H
#define NATIVE_SPACE_SOUND_H

/* Direct FEDSHIP.PCV tones. Track events from the pilot's perspective. */
static struct {
    SpaceShip previous[SPACE_SEATS];
    SpaceSystem system[2][SPACE_SYSTEMS];
    int guard[2][SPACE_GUARDS],breach[2],foot;
    float stride;
    int tick,result,warning,hit,lock,wing;
    s16 engine[2];
    double rate[2];
    float gain[2],left[VOICE_COUNT],right[VOICE_COUNT];
} spaceAudio;

static void spaceBankCue(const EffectBank *bank,int tone,float volume,float pan,float pitch){
    if(volume<.008f)return;
    if(liveLoss)return;
    int i=startEffect((SoundDef){.id=tone,.volume=128,.flags=1},NULL,NULL,bank);
    if(i<0)return;
    voices[i].step*=pitch;
    spaceAudio.left[i]=volume*(1.f-fmaxf(0,pan));
    spaceAudio.right[i]=volume*(1.f+fminf(0,pan));
}
static void spaceCue(int tone,float volume,float pan,float pitch){
    spaceBankCue(NULL,tone,volume,pan,pitch);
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

static void spaceAt(const SpaceShip *p,SpaceVec at,int tone,float gain,float range,float pitch){
    SpaceVec delta=spaceSub(at,p->pos);
    float d=spaceLength(delta);
    spaceCue(tone,gain/(1+d*d/(range*range)),
             .92f*spaceDot(delta,spaceRight(p->yaw))/(d+3),pitch);
}
/* FEDSHIP baronsec clip 5, keys 4 and 46. QUEEN nrguard clip 10
   uses the same body impact as ASSAULT's dying track, at key 66. */
static void spaceDeathSounds(const SpaceShip *p,SpaceVec at,int team,int age,int elapsed){
    if(team){
        if(age>=2 && age-2<elapsed)spaceAt(p,at,79,.16f,35,1);
        if(age>=23 && age-23<elapsed)spaceAt(p,at,134,.1f,35,1);
    }else if(age>=33 && age-33<elapsed){
        SpaceVec delta=spaceSub(at,p->pos);
        float d=spaceLength(delta);
        spaceBankCue(&castBank,63,.14f/(1+d*d/1225),.92f*spaceDot(delta,spaceRight(p->yaw))/(d+3),1);
    }
}

static void spaceDeckEvents(const SpaceMatch *m,int seat,int elapsed){
    const SpaceShip *p=m->ship+seat;
    int known=spaceAudio.tick>=0;
    for(int team=0;team<2;team++){
        int aboard=spaceAboard(p) && p->base==team;
        int timer=m->breach[team],before=spaceAudio.breach[team];
        int pulse=timer<=5*SPACE_HZ?SPACE_HZ/2:SPACE_HZ;
        if(timer>0 && (!before || (timer-1)/pulse!=(before-1)/pulse))
            spaceAt(p,spaceWorld(team,spacePart(SPACE_REACTOR)),103,.17f,550,
                    timer<=5*SPACE_HZ?1.12f:.85f);
        if(before && !timer && m->winner>=0)
            spaceAt(p,spaceWorld(team,spacePart(SPACE_REACTOR)),85,.36f,1600,.62f);
        spaceAudio.breach[team]=timer;
        for(int j=0;j<SPACE_SYSTEMS;j++){
            const SpaceSystem *s=&m->system[team][j];
            SpaceSystem *old=&spaceAudio.system[team][j];
            SpaceVec at=spaceWorld(team,spacePart(j));
            if(known && old->hp>s->hp){
                if(!s->hp)spaceAt(p,at,84,.29f,420,.82f);
                else spaceAt(p,at,223,.13f,j<SPACE_PORT?50:240,.92f);
            }
            /* Sound the charge once per second. */
            if(aboard && s->charge>0 && (!old->charge ||
               (s->charge-1)/SPACE_HZ!=(old->charge-1)/SPACE_HZ))
                spaceAt(p,at,111,.15f,65,1.5f-.6f*s->charge/SPACE_CHARGE);
            if(known && j>=SPACE_PORT && s->cooldown>0 && s->cooldown>old->cooldown-elapsed)
                spaceAt(p,at,team?235:218,spaceAboard(p)?.026f:.12f,380,.69f);
            *old=*s;
        }
        for(int j=0;j<SPACE_GUARDS;j++){
            const SpaceGuard *g=&m->guard[team][j];
            if(known && aboard && !g->hp){
                int age=SPACE_GUARD_WAIT-g->respawn;
                spaceDeathSounds(p,spaceWorld(team,spaceWatch(j,m->tick-age)),team,age,elapsed);
            }
            if(known && aboard && g->hp && g->cooldown>0 &&
               g->cooldown>spaceAudio.guard[team][j]-elapsed){
                spaceAt(p,spaceWorld(team,spaceWatch(j,m->tick)),team?235:218,.12f,48,1.19f);
                spaceAt(p,g->beam,223,.075f,10,1.35f);
            }
            spaceAudio.guard[team][j]=g->cooldown;
        }
    }
    if(p->hp && p->mode==SPACE_FOOT && p->speed>0){
        /* Two contacts per 23-tick walk cycle at full speed. Use the bank's
           impact at low gain, alternating the weight of each foot. */
        float step=.46f*11.5f;
        spaceAudio.stride+=p->speed*elapsed;
        if(spaceAudio.stride>=step){
            spaceAudio.stride=fmodf(spaceAudio.stride,step);
            float side=(spaceAudio.foot++&1)?.11f:-.11f;
            spaceCue(223,.043f,side,.74f+side);
        }
    }else spaceAudio.stride=0;
}

static void spaceEvents(const SpaceMatch *m,int seat){
    const SpaceShip *p=&m->ship[seat],*last=&spaceAudio.previous[seat];
    int elapsed=spaceAudio.tick<0?1:m->tick-spaceAudio.tick;
    int nearest=-1;
    float best=650,side=0;
    SpaceVec right=spaceRight(p->yaw);
    float exterior=m->assault && spaceAboard(p)?.2f:1.f;
    if(m->assault)spaceDeckEvents(m,seat,elapsed);
    for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=&m->ship[i],*old=&spaceAudio.previous[i];
        SpaceVec delta=spaceSub(s->pos,p->pos);
        float d=spaceLength(delta),pan=.92f*spaceDot(delta,right)/(d+16);
        if(spaceAudio.tick>=0 && (s->deaths>old->deaths || (!s->hp && old->hp))){
            /* 84 is the level's 0x8116 explosion; 85 is 0x8117. */
            if(m->assault && old->mode==SPACE_FOOT)
                spaceAt(p,s->pos,223,.18f,35,.71f);
            else spaceCue(d<480?84:85,i==seat?.30f:exterior*.18f/(1+d*d/360000.f),
                     pan,d<480?1.f:.74f);
        }
        if(!s->hp){
            if(m->assault && s->mode==SPACE_FOOT && spaceAboard(p) && p->base==s->base)
                spaceDeathSounds(p,s->pos,i&1,SPACE_RESPAWN-s->respawn,elapsed);
            continue;
        }
        if(m->assault){
            if(spaceAudio.tick<0)continue;
            if(s->mode!=old->mode){
                float power=i==seat?.18f:.09f*exterior;
                if(s->mode==SPACE_LAUNCHING)spaceAt(p,s->pos,224,power,150,.72f);
                if(s->mode==SPACE_LANDING)spaceAt(p,s->pos,109,power,150,.66f);
                if(old->mode==SPACE_LANDING && spaceAboard(s))
                    spaceAt(p,s->pos,223,power,90,.62f);
            }
            if(s->mode==SPACE_FOOT && s->laser>0 &&
               (old->mode!=SPACE_FOOT || s->laser>old->laser-elapsed)){
                if(i==seat)spaceCue(i&1?235:218,.16f,.1f,1.32f);
                else spaceAt(p,s->pos,i&1?235:218,.10f,38,1.24f);
                spaceAt(p,s->beam,223,.068f,12,1.42f);
            }
            if(s->mode!=SPACE_FLYING)continue;
        }
        /* A fresh shot resets the cooldown. */
        if(s->missile>0 && s->missile>old->missile-elapsed)
            spaceCue(224,i==seat?.20f:exterior*.09f/(1+d*d/160000.f),pan,.89f);
        if(s->laser<=0 || s->laser<=old->laser-elapsed)continue;
        if(i==seat){
            float wing=(spaceAudio.wing++&1)?.21f:-.21f;
            spaceCue(i&1?235:218,.16f,wing,(i&1?.84f:1.04f)+wing*.14f);
        }else if(d<best){
            nearest=i;best=d;side=pan;
        }
    }
    if(nearest>=0)
        spaceCue(nearest&1?235:218,exterior*.078f/(1+best*best/95000.f),side,
                 (nearest&1?.81f:1.f)+.015f*(nearest%5));
    if(p->hp){
        if(!last->hp && (!m->assault || spaceAudio.tick>=0))spaceCue(109,.14f,0,.84f);
        if((p->mode==SPACE_FOOT)==(last->mode==SPACE_FOOT) &&
           p->hp<last->hp && m->tick>=spaceAudio.hit){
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

static void spaceMix(void);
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
    if(m->assault && p->mode==SPACE_LAUNCHING)
        blend=speed=1.f-.65f*p->phase/SPACE_LAUNCH_TICKS;
    if(m->assault && p->mode==SPACE_LANDING)
        blend=speed=.72f*p->phase/SPACE_LAND_TICKS;
    for(int k=0;k<2;k++){
        int i=spaceAudio.engine[k];
        if(i<FX_BUS)continue;
        float target=k?.15f*blend:.24f*(1-blend);
        if(m->assault && p->mode==SPACE_PARKED)target*=.32f;
        if(!p->hp || spaceAudio.result)target=0;
        if(m->assault && p->mode==SPACE_FOOT)spaceAudio.gain[k]=0;
        else spaceAudio.gain[k]+=.17f*(target-spaceAudio.gain[k]);
        spaceAudio.left[i]=spaceAudio.right[i]=spaceAudio.gain[k];
        double rate=spaceAudio.rate[k]*(.76+.58*speed+(p->boost?.22:0));
        voices[i].step+=.18*(rate-voices[i].step);
    }
    spaceMix();
}
static void spaceMix(void){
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
