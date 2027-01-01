// Native stereo PCM mixer. Only the main thread touches game objects.
static FILE *speechFile,*musicFile;
const char *audioSourcePath(void){
    return ASSET_PATH("speech.tpa");
}
enum { SPEECH_COUNT=2624, MUSIC_COUNT=168, BANK_COUNT=17 };
// TPA1 layout is defined in web/sound_data.py. Check kind and physical
// length before using any file-relative offset, including in editor previews.
static unsigned soundSize(FILE *fp,const char *kind,unsigned count){
    u8 header[16];
    if(!fp || fseek(fp,0,SEEK_SET) || fread(header,1,16,fp)!=16 ||
       memcmp(header,"TPA1",4) || memcmp(header+4,kind,4) ||
       word(header+8)!=count || fseek(fp,0,SEEK_END))return 0;
    long size=ftell(fp);
    return size>=16 && (uint64_t)size==word(header+12)?(unsigned)size:0;
}
#include "banks.h"

typedef struct {s16 *data;int frames,channels,loop;} Clip;
static int clampSample(int x){return max(-32768,min(32767,x));}
#include "stream.h"
static Stream streams[2],fadingStream;
#ifdef __EMSCRIPTEN__
EM_JS(void,hintStream,(int stereo,int id,int playing),{
    self.hintStream(stereo,id,playing);
});
static void prepareStreams(void){
    Level *l=D_8009A9A0;
    uintptr_t a=(uintptr_t)l->sounds-(uintptr_t)file;
    uintptr_t b=(uintptr_t)l->dialogueIndex-(uintptr_t)file;
    int sounds=a<=length && (unsigned)l->soundCount<=(length-a)/sizeof(SoundDef)?l->soundCount:0;
    int lines=b<=length && (unsigned)l->dialogueCount<=(length-b)/sizeof(TalkText)?l->dialogueCount:0;
    // Reserve the first slots for dialogue, then alternate with music.
    int line=0;
    while(line<lines && line<8)hintStream(0,TALK_TEXTS[line++].speech,0);
    for(int i=1;i<sounds;i++)if(l->sounds[i].flags&SND_SPEECH){
        hintStream(1,l->sounds[i].id,0);
        if(line<lines)hintStream(0,TALK_TEXTS[line++].speech,0);
    }
    for(int i=1;i<sounds;i++)if(l->sounds[i].flags&SND_MUSIC)hintStream(1,l->sounds[i].id,0);
    for(;line<lines;line++)hintStream(0,TALK_TEXTS[line].speech,0);
}
#endif
typedef struct {
    Clip clip;
    double pos,step;
    float left,right;
    s16 *owner;
    int id;
    const s16 *source;
    SVec at;
    SoundDef def;
} Voice;
enum { MUSIC_BUS, SPEECH_BUS, FX_BUS, VOICE_COUNT=130, FRAMES=735, QUEUE=5 };
static Voice voices[VOICE_COUNT];
static Voice outgoing;
static int fadeFrames;
static int *speechDone,backgroundMusic=-1,foregroundMusic=-1;
static int barkCooldown;
static int audioVolume=204,audioRange=4096;
static unsigned startsAudio[3],audible[3],submitted,returned;
static HWAVEOUT device;
static WAVEHDR buffers[QUEUE];
static s16 samples[QUEUE][FRAMES*2];
static unsigned nextBuffer;
static HANDLE audioEvent;
static int audioProof;

// 16-byte blocks: two header bytes, then 28 low-nibble-first residuals.
static Clip decodeClip(const u8 *src,unsigned bytes,int channels){
    Clip c={NULL,0,channels,-1};
    if(!bytes || bytes>16000000 || bytes%(16*channels))return c;
    int frames=bytes/16*28/channels;
    c.data=malloc(frames*channels*sizeof(s16));
    if(!c.data)return c;
    c.frames=frames;
    for(int ch=0;ch<channels;ch++){
        Predictor p={0};
        for(int j=0;j<c.frames/28;j++){
            int offset=ch*(bytes/channels)+j*16;
            const u8 *b=src+offset;
            if(channels==1 && (b[1]&4))c.loop=j*28;
            decodeBlock(b,&p,c.data+j*28*channels+ch,channels);
        }
    }
    return c;
}
// The standalone editor hands one complete buffer to the device.
static Clip readStream(FILE *fp,unsigned id,int stereo){
    Stream s;
    Clip info=streamInfo(&s,fp,id,stereo);
    if(!info.frames || fseek(fp,s.offset,SEEK_SET))return (Clip){0};
    unsigned bytes=s.plane*info.channels;
    u8 *raw=malloc(bytes);
    if(!raw)return (Clip){0};
    Clip clip={0};
    if(fread(raw,1,bytes,fp)==bytes){
        clip=decodeClip(raw,bytes,stereo?2:1);
        if(stereo)clip.loop=info.loop;
    }
    free(raw);
    return clip;
}
#include "editor/recording.h"
static void stopVoice(int i){
    Voice *v=voices+i;
    if(v->owner && *v->owner==i)*v->owner=-1;
    if(i==SPEECH_BUS && speechDone){*speechDone=-1;speechDone=NULL;}
    free(v->clip.data);*v=(Voice){0};
}
static void detachSounds(void *object,unsigned size){
    for(int i=FX_BUS;i<VOICE_COUNT;i++){
        if((uintptr_t)voices[i].source-(uintptr_t)object<size)voices[i].source=NULL;
        if((uintptr_t)voices[i].owner-(uintptr_t)object<size)stopVoice(i);
    }
}
static void streamClip(int bus,int id){
    Voice *v=voices+bus;
    if(bus==MUSIC_BUS && v->clip.data && v->id==id)return;
    if(bus==MUSIC_BUS && v->clip.data){
        free(outgoing.clip.data);outgoing=*v;*v=(Voice){0};
        fadingStream=streams[MUSIC_BUS];
        fadeFrames=22050;
    }
    stopVoice(bus);
    int stereo=bus==MUSIC_BUS;
    if(!speechFile || (unsigned)id>=(stereo?MUSIC_COUNT:SPEECH_COUNT))return;
    v->clip=streamInfo(streams+bus,stereo?musicFile:speechFile,id,stereo);
    if(v->clip.frames)v->clip.data=malloc(28*v->clip.channels*sizeof(s16));
    if(!v->clip.data)return;
#ifdef __EMSCRIPTEN__
    hintStream(stereo,id,1);
#endif
    v->step=.5;v->id=id;v->left=v->right=stereo?.28f:.8f;
    startsAudio[bus]++;
    printf("%s %d: %d frames\n",stereo?"Music":"Speech",id,v->clip.frames);
}
void setPriorityMusicTrack(int id){
    foregroundMusic=id;streamClip(MUSIC_BUS,id<0?backgroundMusic:id);
}
void setFallbackMusicTrack(int id){
    backgroundMusic=id;if(foregroundMusic<0)streamClip(MUSIC_BUS,id);
}
void startSpeechStream(int id,int *over){
    // Pack squad shouts share one cooldown. Never stop a line to play a bark:
    // streamClip would also signal completion to the interrupted script.
    int bark=useBuilt && id>=2274 && id<=2276 && over==&D_800B84F4.speech;
    if(bark && (barkCooldown || voices[SPEECH_BUS].clip.data || D_8007AAD0)){
        *over=speechDone==over?0:-1;
        return;
    }
    streamClip(SPEECH_BUS,id);
    if(bark && voices[SPEECH_BUS].clip.data)barkCooldown=3*30;
    if(over){
        *over=-1;
        if(voices[SPEECH_BUS].clip.data){*over=0;speechDone=over;}
    }
}
static int positionSound(Voice *v){
    SoundDef def=v->def;
    float gain=.42f*min(256,max(0,def.volume))/256.f,pan=0;
    if(v->source)memcpy(&v->at,v->source,6);
    if(!(def.flags&1) && def.range>0){
        SVec p=D_8007A7A8->at;
        float x=v->at.x-p.x,y=v->at.y-p.y,z=v->at.z-p.z,d=sqrtf(x*x+y*y+z*z);
        if(d>=def.range)return 0;
        if(def.flags&SND_FADES)gain*=1-d/def.range;
        pan=(x*cosf(yaw)-y*sinf(yaw))/(d+200);
    }
    v->left=gain*(1-max(0.f,pan));v->right=gain*(1+min(0.f,pan));
    return 1;
}
// menu3.c disables new level effects and emitter updates, but existing
// voices and streams keep playing. Menu tones come from the static bank.
static int liveLoss;
static int startEffect(SoundDef def,s16 *owner,const s16 *at,const EffectBank *bank){
    int bytes,rate;
    const u8 *data=bank?bankTone(bank,def.id,&bytes,&rate):bankSample(def.id,&bytes,&rate);
    if(!data || rate<=0)return -1;
    int i=-1;
    for(int j=FX_BUS;j<VOICE_COUNT;j++){
        Voice *v=voices+j;
        if(!v->clip.data){if(i<0)i=j;continue;}
        if((def.flags&SND_ONCE) && v->id==def.id)return -1;
    }
    if(i<0)return -1;
    Voice *v=voices+i;
    *v=(Voice){.def=def};
    if(at)memcpy(&v->at,at,6);
    else v->def.flags|=1;
    if(!positionSound(v))return -1;
    v->clip=decodeClip(data,bytes,1);
    if(!v->clip.data)return -1;
    if(!(def.flags&SND_LOOPS) || !owner)v->clip.loop=-1;
    else if(v->clip.loop<0)v->clip.loop=0;
    v->id=def.id;v->step=rate/44100.;
    v->owner=owner;
    if(owner)*owner=i;
    startsAudio[FX_BUS]++;
    return i;
}
static int effectVoice(SoundDef def,s16 *owner,const s16 *at){
    return liveLoss?-1:startEffect(def,owner,at,0);
}
static void lossTone(int id){
    startEffect((SoundDef){id,0,255,SND_FIXED,0},NULL,NULL,&staticBank);
}
void stopSoundChannel(int i){if(i>=FX_BUS && i<VOICE_COUNT)stopVoice(i);}
void setCustomSoundParameter(int what,int value){
    if(what==0)audioVolume=value;
    if(what==3)audioRange=value;
}
int playCustomSoundEffect(int unused,int id,s16 *owner,s16 *at,int flags){
    SoundDef def={id&65535,0,flags&SND_OWN_VOLUME?audioVolume:204,flags,audioRange};
    int i=effectVoice(def,owner,at);
    if(owner)*owner=i;
    return i;
}
void playNonPositionalSound(int id,int flags){playCustomSoundEffect(0,id,NULL,NULL,flags);}
void playSoundFromDefinition(void *sound,s16 *owner,s16 *at){
    SoundDef def;memcpy(&def,sound,sizeof def);
    int i=effectVoice(def,owner,at);
    // Animation calls always supply &body->x. Direct effects can instead
    // point at stack temporaries and retain only the copied position.
    if(i>=0 && !(def.flags&SND_FIXED))voices[i].source=at;
    if(owner)*owner=i;
}
static SndListener audioListener;
static s32 priorityTrackNumber=-1,priorityTrackId=-1,fallbackTrackNumber=-1,fallbackTrackId=-1;
static u8 levelTracksEnabled=1;
void requestLevelMusicOrSpeechTrack(int,s16*);
void playLevelSoundWithMode(int n,s16 *owner,s16 *at,int what){
    if(n<=0 || n>=D_8009A9A0->soundCount)return;
    SoundDef def=D_8009A9A0->sounds[n];
    if(def.flags&(SND_SPEECH|SND_MUSIC)){
        s16 dummy=-1;requestLevelMusicOrSpeechTrack(n,owner?owner:&dummy);
    }else{
        int i=effectVoice(def,owner,at);
        if(i>=0 && !(def.flags&SND_FIXED))voices[i].source=at;
    }
}
// Scripts and the mixer share the active level.
#define audioLevel D_8009A9A0
#include "clones/level_audio.h"
#undef audioLevel
#include "reverb.h"

static void mixAudio(s16 *out){
    float mix[FRAMES*2]={0};
    float send[FRAMES*2];
    if(reverb.size)memset(send,0,sizeof send);
    for(int i=0;i<VOICE_COUNT;i++){
        Voice *v=voices+i;
        Clip *c=&v->clip;
        if(!c->data)continue;
        int sound=0;
        for(int j=0;j<FRAMES;j++){
            if(v->pos>=c->frames){
                if(c->loop>=0)v->pos=c->loop;
                else{
                    stopVoice(i);
                    if(i==MUSIC_BUS && foregroundMusic>=0)setPriorityMusicTrack(-1);
                    break;
                }
            }
            const s16 *pcm=i<FX_BUS?streamFrame(streams+i,c,(int)v->pos):c->data+(int)v->pos*c->channels;
            float l=pcm[0]*v->left,r=pcm[c->channels-1]*v->right;
            if(i==MUSIC_BUS && fadeFrames>j){
                float gain=1.f-(fadeFrames-j)/22050.f;
                l*=gain;r*=gain;
            }
            mix[2*j]+=l;mix[2*j+1]+=r;
            if(reverb.size && i>=FX_BUS){send[2*j]+=l;send[2*j+1]+=r;}
            if(fabsf(l)+fabsf(r)>16)sound=1;
            v->pos+=v->step;
        }
        audible[min(i,FX_BUS)]+=sound;
    }
    for(int j=0;j<FRAMES && fadeFrames;j++){
        int frame=(int)outgoing.pos;
        if(frame>=outgoing.clip.frames)fadeFrames=0;
        else{
            float a=fadeFrames/22050.f;
            const s16 *pcm=streamFrame(&fadingStream,&outgoing.clip,frame);
            for(int k=0;k<2;k++)mix[2*j+k]+=pcm[k]*outgoing.left*a;
            outgoing.pos+=outgoing.step;fadeFrames--;
        }
        if(!fadeFrames){free(outgoing.clip.data);outgoing=(Voice){0};}
    }
    if(reverb.size)mixReverb(mix,send);
    for(int j=0;j<2*FRAMES;j++)out[j]=clampSample((int)mix[j]);
}
static void pumpAudio(void){
    if(!device)return;
    for(int i=0;i<QUEUE;i++){
        WAVEHDR *h=buffers+nextBuffer;
        if(h->dwFlags&WHDR_INQUEUE)break;
        if(h->dwFlags&WHDR_DONE)returned++;
        mixAudio(samples[nextBuffer]);
        CHECK(waveOutWrite(device,h,sizeof *h)==MMSYSERR_NOERROR);
        submitted++;nextBuffer=(nextBuffer+1)%QUEUE;
    }
}
static int restoring;
// Two consecutive stereo blocks per tick. Keep both when mixing without
// a device so a route recording can use exactly the mix that advanced play.
static s16 offlineMix[2][FRAMES*2];
static void audioTick(void){
    if(barkCooldown)barkCooldown--;
    SVec p=D_8007A7A8->at;
    audioListener.x=p.x;audioListener.y=p.y;audioListener.z=p.z;
    if(!liveLoss){
        updateLevelSoundEmitters();
        for(int i=FX_BUS;i<VOICE_COUNT;i++)
            if(voices[i].clip.data && !positionSound(voices+i))stopVoice(i);
    }
    // Exactly 1/30 second per simulation tick, also during save restoration.
    for(int i=0;i<2;i++){
        WAVEHDR *h=buffers+nextBuffer;
        if(audioProof && device)while(h->dwFlags&WHDR_INQUEUE)
            CHECK(WaitForSingleObject(audioEvent,2000)==WAIT_OBJECT_0);
        if(!device || restoring || (h->dwFlags&WHDR_INQUEUE)){mixAudio(offlineMix[i]);continue;}
        if(h->dwFlags&WHDR_DONE)returned++;
        mixAudio(samples[nextBuffer]);
        CHECK(!waveOutWrite(device,h,sizeof *h));
        submitted++;nextBuffer=(nextBuffer+1)%QUEUE;
    }
}
static void initAudio(const char *level,int output){
    speechFile=fopen(audioSourcePath(),"rb");
#ifdef __EMSCRIPTEN__
    if(speechFile)setvbuf(speechFile,NULL,_IONBF,0);
#endif
    if(!soundSize(speechFile,"SPCH",SPEECH_COUNT)){
        if(speechFile)fclose(speechFile);
        speechFile=NULL;
        fprintf(stderr,"Speech resource unavailable: audio disabled\n");
        return;
    }
    musicFile=fopen(ASSET_PATH("music.tpa"),"rb");
#ifdef __EMSCRIPTEN__
    if(musicFile)setvbuf(musicFile,NULL,_IONBF,0);
    prepareStreams();
#endif
    initReverb(level);
    initBanks(level);
    D_80077B34.speechOn=D_80077B34.musicOn=D_80077B34.soundOn=1;
    for(int i=0;i<D_8009A9A0->emitterCount;i++)D_8009A9A0->emitters[i].channel=-1;
    if(!output)return;
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
    audioEvent=CreateEvent(NULL,FALSE,FALSE,NULL);CHECK(audioEvent);
    if(waveOutOpen(&device,WAVE_MAPPER,&fmt,(DWORD_PTR)audioEvent,0,CALLBACK_EVENT)){
        device=NULL;fprintf(stderr,"No Windows audio output available\n");return;
    }
    for(int i=0;i<QUEUE;i++){
        buffers[i].lpData=(char*)samples[i];buffers[i].dwBufferLength=sizeof samples[i];
        CHECK(!waveOutPrepareHeader(device,buffers+i,sizeof(WAVEHDR)));
    }
}
static void closeAudio(void){
    printf("Audio starts music/speech/fx %u/%u/%u, non-silent blocks %u/%u/%u, Windows returned %u of %u\n",
        startsAudio[0],startsAudio[1],startsAudio[2],audible[0],audible[1],audible[2],returned,submitted);
    if(device){
        waveOutReset(device);
        for(int i=0;i<QUEUE;i++)waveOutUnprepareHeader(device,buffers+i,sizeof(WAVEHDR));
        waveOutClose(device);device=NULL;
    }
    if(audioEvent)CloseHandle(audioEvent);
    for(int i=0;i<VOICE_COUNT;i++)stopVoice(i);
    free(outgoing.clip.data);
    outgoing=(Voice){0};fadeFrames=0;
#ifdef __EMSCRIPTEN__
    EM_ASM({self.stopStreams();});
#endif
    if(musicFile)fclose(musicFile);
    musicFile=NULL;
    freeBanks();
    if(speechFile)fclose(speechFile);
    speechFile=NULL;
}
