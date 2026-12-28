#ifndef NATIVE_BANKS_H
#define NATIVE_BANKS_H

/* EU SLES_020.34: FILE.000 directory (modding/tools/extract.py) and
   the SPU pitch table used by setSpuPitchFromNote. All on-disc words are LE. */
typedef struct {
    u8 *data;
    unsigned tones, samples, offset[257];
} PcvBank;
static PcvBank staticBank, levelBank;
static u16 bankPitch[128];

static void freeBanks(void){
    free(staticBank.data);
    free(levelBank.data);
    memset(&staticBank,0,sizeof staticBank);
    memset(&levelBank,0,sizeof levelBank);
}

static int bankBcd(u8 b){
    return (b>>4)*10+(b&15);
}

static void loadBank(PcvBank *bank,const u8 *entry){
    int sector=(bankBcd(entry[0])*60+bankBcd(entry[1]))*75+bankBcd(entry[2])-150;
    unsigned size=word(entry+4);
    if(sector<0 || size<16 || size>1024*1024)return;
    u8 *data=malloc(size);
    if(!data)return;
    if(!discRead(0,sector*2048u,data,size))goto invalid;

    /* BankFile, SoundTone[], BankSamples, padded u16 sizes in 8-byte
       units, then the ADPCM. Cache both endpoints of each sample. */
    unsigned tones=word(data+4);
    if(tones>(size-16)/24)goto invalid;
    unsigned table=8+24*tones;
    unsigned count=word(data+table), bytes=word(data+table+4);
    table+=8;
    if(count>256)goto invalid;
    unsigned start=table+2*(count+(count&1));
    if(start>size || bytes>size-start)goto invalid;
    bank->offset[0]=start;
    for(unsigned i=0;i<count;i++){
        const u8 *p=data+table+2*i;
        bank->offset[i+1]=bank->offset[i]+8u*(p[0]+256*p[1]);
        if(bank->offset[i+1]>start+bytes)goto invalid;
    }
    bank->data=data;
    bank->tones=tones;
    bank->samples=count;
    return;
invalid:
    free(data);
}

static void initBanks(const char *level){
    freeBanks();
    FILE *exe=fopen("disc/SLES_020.34","rb");
    if(!exe)return;
    u8 directory[106][24];
    int ok=!fseek(exe,0x61de4,SEEK_SET) && fread(directory,sizeof directory,1,exe)==1
        && !fseek(exe,0x68184,SEEK_SET) && fread(bankPitch,sizeof bankPitch,1,exe)==1;
    fclose(exe);
    if(!ok)return;
    const char *base=level?level:"";
    for(const char *p=base;*p;p++)if(*p=='/' || *p=='\\')base=p+1;
    char name[17];
    int n=snprintf(name,sizeof name,"%s.PCV",base);
    for(unsigned i=0;i<sizeof directory/sizeof directory[0];i++){
        const char *member=(const char *)directory[i]+8;
        if(!staticBank.data && !_strnicmp(member,"STATIC.PCV",16))
            loadBank(&staticBank,directory[i]);
        else if(!levelBank.data && n>4 && n<(int)sizeof name && !_strnicmp(member,name,16))
            loadBank(&levelBank,directory[i]);
    }
}

static const u8 *bankTone(const PcvBank *bank,unsigned id,int *bytes,int *rate){
    if(id>=bank->tones)return NULL;
    const u8 *tone=bank->data+8+24*id;
    unsigned sample=tone[22]+256*tone[23];
    if(sample>=bank->samples)return NULL;
    unsigned size=bank->offset[sample+1]-bank->offset[sample];
    if(!size || size%16)return NULL;
    int pitch=104+tone[14]-tone[10];
    if(pitch<0)pitch=0;
    if(pitch>127)pitch=127;
    *bytes=size;
    *rate=(44100*bankPitch[pitch]+2048)/4096;
    return bank->data+bank->offset[sample];
}

/* resolveLevelSoundId, then playSpuBankSound with fixed=0: both direct and
   remapped gameplay IDs are relative to the level bank. Menu calls
   with fixed=1 use bankTone(&staticBank,...) directly. */
static const u8 *bankSample(int id,int *bytes,int *rate){
    if(id<0 || id>0xffff)return NULL;
    if(id&0x8000){
        Level *l=D_8009A9A0;
        unsigned index=id&0x7fff;
        /* EU LVL offset 0x1a8 is the count preceding soundIds. */
        if(!l || !l->soundIds || l->unk168[16]<0 || index>=(unsigned)l->unk168[16])return NULL;
        uintptr_t offset=(uintptr_t)l->soundIds-(uintptr_t)file;
        if(offset>length || index>=(length-offset)/2)return NULL;
        id=l->soundIds[index];
    }
    return bankTone(&levelBank,id,bytes,rate);
}

#endif
