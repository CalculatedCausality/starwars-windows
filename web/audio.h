#ifndef TPM_WEB_AUDIO_H
#define TPM_WEB_AUDIO_H

/* PCM output subset used by the native mixer, movie viewer and editor. */
#define WAVE_MAPPER ((UINT)-1)
#define WAVE_FORMAT_PCM 1
#define MMSYSERR_NOERROR 0
#define CALLBACK_NULL 0
#define CALLBACK_EVENT 0x50000
#define WHDR_DONE 1
#define WHDR_PREPARED 2
#define WHDR_INQUEUE 16

typedef struct {
    WORD wFormatTag,nChannels;
    DWORD nSamplesPerSec,nAvgBytesPerSec;
    WORD nBlockAlign,wBitsPerSample,cbSize;
} WAVEFORMATEX;

typedef struct {
    char *lpData;
    DWORD dwBufferLength;
    volatile DWORD dwFlags;
} WAVEHDR;

typedef struct {
    UINT id,channels,rate;
    HANDLE event;
    volatile DWORD signaled;
} WebWave;
typedef WebWave *HWAVEOUT;
static WebWave webWaves[3];

/* Keep pointers in the worker. A late reply after reset/close must never
   touch a recycled mixer header or a movie header that has left the stack. */
EM_JS(void,webWaveOpen,(int id,int signal),{
    const channel = new MessageChannel();
    const pending = new Map();
    const port = channel.port1;
    const devices = Module['waveDevices'] || (Module['waveDevices'] = new Map());
    function finish(ticket) {
        const flags = pending.get(ticket);
        if (flags === undefined) return;
        pending.delete(ticket);
        HEAPU32[flags] = (HEAPU32[flags] & ~16) | 1;
        HEAPU32[signal >>> 2] = 1;
    }
    port.onmessage = function(e) { finish(e.data); };
    devices.set(id, {port, pending, finish, serial:0});
    self.postMessage({type:'audio', op:'open', id, port:channel.port2}, [channel.port2]);
});

EM_JS(int,webWaveSubmit,(int id,int flags,int ptr,int bytes,int channels,int rate),{
    const device = Module['waveDevices'].get(id);
    if (device.pending.size >= 5) return 1;
    const ticket = ++device.serial;
    const pcm = HEAPU8.slice(ptr >>> 0, (ptr >>> 0) + bytes).buffer;
    device.pending.set(ticket, flags >>> 2);
    self.postMessage({type:'audio', op:'write', id, ticket, pcm, channels, rate}, [pcm]);
    return 0;
});

EM_JS(void,webWaveControl,(int id,int command),{
    const devices = Module['waveDevices'];
    const device = devices.get(id);
    const op = ['pause','restart','reset','close'][command];
    if (op === 'reset' || op === 'close') {
        for (const ticket of device.pending.keys()) device.finish(ticket);
    }
    if (op === 'close') {
        device.port.close();
        devices.delete(id);
    }
    self.postMessage({type:'audio', op, id});
});

static inline UINT waveOutOpen(HWAVEOUT *out,UINT mapper,const WAVEFORMATEX *fmt,
                               DWORD_PTR callback,DWORD_PTR instance,DWORD mode){
    (void)instance;
    if(mapper!=WAVE_MAPPER || fmt->wFormatTag!=WAVE_FORMAT_PCM ||
       fmt->wBitsPerSample!=16 || fmt->nBlockAlign!=2*fmt->nChannels ||
       !((fmt->nChannels==2 && fmt->nSamplesPerSec==44100) ||
         (fmt->nChannels==1 && fmt->nSamplesPerSec==22050)) ||
       (mode!=CALLBACK_NULL && mode!=CALLBACK_EVENT))return 1;
    for(UINT i=0;i<sizeof webWaves/sizeof *webWaves;i++){
        HWAVEOUT d=webWaves+i;
        if(d->id)continue;
        *d=(WebWave){i+1,fmt->nChannels,fmt->nSamplesPerSec,
                     mode==CALLBACK_EVENT?(HANDLE)callback:NULL,0};
        webWaveOpen(d->id,(int)(uintptr_t)&d->signaled);
        *out=d;
        return 0;
    }
    return 1;
}

static inline UINT waveOutPrepareHeader(HWAVEOUT d,WAVEHDR *h,UINT size){
    if(!d || size<sizeof *h || !h->lpData || !h->dwBufferLength ||
       h->dwBufferLength%(2*d->channels) || h->dwBufferLength>56000000)return 1;
    h->dwFlags|=WHDR_PREPARED;
    return 0;
}
static inline UINT waveOutUnprepareHeader(HWAVEOUT d,WAVEHDR *h,UINT size){
    if(!d || size<sizeof *h || (h->dwFlags&WHDR_INQUEUE))return 1;
    h->dwFlags&=~WHDR_PREPARED;
    return 0;
}
static inline UINT waveOutWrite(HWAVEOUT d,WAVEHDR *h,UINT size){
    if(!d || size<sizeof *h || !(h->dwFlags&WHDR_PREPARED) ||
       (h->dwFlags&WHDR_INQUEUE))return 1;
    if(webWaveSubmit(d->id,(int)(uintptr_t)&h->dwFlags,(int)(uintptr_t)h->lpData,
                     h->dwBufferLength,d->channels,d->rate))return 1;
    h->dwFlags=(h->dwFlags&~WHDR_DONE)|WHDR_INQUEUE;
    return 0;
}
static inline UINT waveOutPause(HWAVEOUT d){webWaveControl(d->id,0);return 0;}
static inline UINT waveOutRestart(HWAVEOUT d){webWaveControl(d->id,1);return 0;}
static inline UINT waveOutReset(HWAVEOUT d){webWaveControl(d->id,2);return 0;}
static inline UINT waveOutClose(HWAVEOUT d){
    webWaveControl(d->id,3);
    *d=(WebWave){0};
    return 0;
}

/* WaitForSingleObject: -1 for unrelated handles, otherwise WAIT_OBJECT_0
   or WAIT_TIMEOUT. Yield so the worker can receive real completion events. */
static inline int webAudioWait(HANDLE event,DWORD ms){
    for(UINT i=0;i<sizeof webWaves/sizeof *webWaves;i++){
        HWAVEOUT d=webWaves+i;
        if(!event || d->event!=event)continue;
        double deadline=emscripten_get_now()+ms;
        while(!d->signaled){
            if(emscripten_get_now()>=deadline)return 258;
            emscripten_sleep(1);
        }
        d->signaled=0;
        return 0;
    }
    return -1;
}
#endif
