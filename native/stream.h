// Music and speech are planar ADPCM. Keep one decoded block, a small
// compressed read window per plane and the predictor at the loop point.
typedef struct {int prev,older;} Predictor;
#ifdef __EMSCRIPTEN__
EM_JS(int,strictStream,(void),{return self.strictAudio ? 1 : 0;});
EM_JS(int,streamFailed,(int stereo,unsigned offset),{
    return self.streamFailed(stereo,offset) ? 1 : 0;
});
EM_ASYNC_JS(int,waitStream,(int stereo,unsigned offset),{
    return (await self.waitStream(stereo,offset)) ? 1 : 0;
});
#endif
static void decodeBlock(const u8 *b,Predictor *p,s16 *out,int stride){
    static const int filters[][2]={{0,0},{60,0},{115,-52},{98,-55},{122,-60}};
    int shift=b[0]&15,filter=b[0]>>4;
    if(filter>4)filter=0;
    if(shift>12)shift=9;
    for(int i=0;i<28;i++){
        int nibble=(b[2+i/2]>>(4*(i&1)))&15;
        int x=((nibble^8)-8)*(4096>>shift);
        x+=(p->prev*filters[filter][0]+p->older*filters[filter][1]+32)>>6;
        p->older=p->prev;p->prev=clampSample(x);
        out[i*stride]=p->prev;
    }
}
typedef struct {
    FILE *fp;
    unsigned offset,plane;
    int frame,first,end,fade,repeatValid,failed;
    Predictor state[2],repeat[2];
    u8 raw[2][2048];
} Stream;
static Clip streamInfo(Stream *s,FILE *fp,unsigned id,int stereo){
    unsigned count=stereo?MUSIC_COUNT:SPEECH_COUNT;
    unsigned size=soundSize(fp,stereo?"MUSC":"SPCH",count);
    u8 entry[12];
    if(!size || id>=count || fseek(fp,16+id*12,SEEK_SET) ||
       fread(entry,1,12,fp)!=12)return (Clip){0};
    unsigned offset=word(entry),bytes=word(entry+4);
    int loop=(s32)word(entry+8),channels=1+stereo;
    if(offset<16+12*count || offset%16 || offset>size || !bytes || bytes>size-offset ||
       bytes>16000000 || bytes%(16*channels) || loop< -1 || (!stereo && loop!=-1) ||
       (loop>=0 && (loop%28 || (unsigned)loop>=bytes/32*28)))return (Clip){0};
    *s=(Stream){.fp=fp,.offset=offset,.plane=bytes/channels,.frame=-28};
    return (Clip){NULL,bytes/16*28/channels,channels,loop};
}
// A late start skipped predictor history. Prime it from up to 32 preceding
// blocks in this same resident part, never a whole track or another request.
static void primeStream(Stream *s,int channels,int pos){
    u8 raw[512];
    s16 scratch[28];
    for(int ch=0;ch<channels;ch++){
        unsigned at=s->offset+ch*s->plane+pos;
        int n=min(min(pos,512),(int)(at%1048576));
        s->state[ch]=(Predictor){0};
        if(n && !fseek(s->fp,at-n,SEEK_SET) && fread(raw,1,n,s->fp)==(unsigned)n)
            for(int j=0;j<n;j+=16)decodeBlock(raw+j,s->state+ch,scratch,1);
    }
}
static const s16 *streamFrame(Stream *s,Clip *c,int frame){
    int block=frame/28*28;
    if(s->failed)return c->data; // Last miss zeroed the block; clock still runs.
    if(s->frame!=block){
        int jumped=block!=s->frame+28;
        if(jumped){
            for(int ch=0;ch<c->channels;ch++)
                s->state[ch]=block?s->repeat[ch]:(Predictor){0};
        }
        s->frame=block;
        int pos=block/28*16;
        if(pos<s->first || pos>=s->end){
            int n=min((int)sizeof s->raw[0],(int)s->plane-pos);
            // Do not mute an available block just because the next part
            // has not arrived. TPA1 plane starts are 16-byte aligned.
            for(int ch=0;ch<c->channels;ch++){
                int left=1048576-((s->offset+ch*s->plane+pos)%1048576);
                n=min(n,left);
            }
            int ready=1;
            for(int ch=0;ch<c->channels;ch++){
                unsigned at=s->offset+ch*s->plane+pos;
                if(!fseek(s->fp,at,SEEK_SET) &&
                   fread(s->raw[ch],1,n,s->fp)==(unsigned)n)continue;
#ifdef __EMSCRIPTEN__
                if(strictStream()){
                    CHECK(waitStream(c->channels-1,at));
                    CHECK(!fseek(s->fp,at,SEEK_SET) && fread(s->raw[ch],1,n,s->fp)==(unsigned)n);
                    continue;
                }
                if(streamFailed(c->channels-1,at))s->failed=1;
#endif
                ready=0;
            }
            if(!ready){
                // Never advance the read window on a miss. The next block
                // seeks to its own time, even across a pause or loop.
                memset(c->data,0,28*c->channels*sizeof(s16));
                memset(s->state,0,sizeof s->state);
                s->first=s->end=0;
                s->fade=112;
                return c->data+(frame-block)*c->channels;
            }
            s->first=pos;s->end=pos+n;
        }
        if(s->fade==112 || (jumped && block && !s->repeatValid))
            primeStream(s,c->channels,pos);
        for(int ch=0;ch<c->channels;ch++){
            const u8 *b=s->raw[ch]+(pos-s->first);
            // Only the validated directory can loop a stream. A speech
            // payload must never change when the script receives completion.
            if(block==c->loop)s->repeat[ch]=s->state[ch];
            decodeBlock(b,s->state+ch,c->data+ch,c->channels);
        }
        if(block==c->loop)s->repeatValid=1;
        // About 5 ms at 22050 Hz. Keep the predictor at full amplitude.
        if(s->fade)for(int i=0;i<28;i++,s->fade--){
            for(int ch=0;ch<c->channels;ch++){
                s16 *sample=c->data+i*c->channels+ch;
                *sample=*sample*(112-s->fade)/112;
            }
        }
    }
    return c->data+(frame-block)*c->channels;
}
