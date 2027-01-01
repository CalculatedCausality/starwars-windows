#ifndef NATIVE_BANKS_H
#define NATIVE_BANKS_H

/* Both banks reference the same deduplicated ADPCM pool. */
typedef struct {
    const u8 *data;
    unsigned tones;
} EffectBank;
static EffectBank staticBank,levelBank;
/* A borrowed cast can have a different sound bank from its scenery. */
static EffectBank castBank;
static u8 *effectsData;
static unsigned effectsSize,sampleStart;

static void freeBanks(void){
    free(effectsData);
    effectsData=NULL;
    staticBank=levelBank=castBank=(EffectBank){0};
}

static void initBanks(const char *level){
    freeBanks();
    FILE *fp=fopen(ASSET_PATH("effects.tpa"),"rb");
    if(!fp)return;
    effectsSize=soundSize(fp,"EFCT",BANK_COUNT);
    sampleStart=16+20*BANK_COUNT;
    if(effectsSize>=sampleStart && effectsSize<=16000000 && !fseek(fp,0,SEEK_SET)){
        effectsData=malloc(effectsSize);
        if(effectsData && fread(effectsData,1,effectsSize,fp)!=effectsSize)freeBanks();
    }
    fclose(fp);
    if(!effectsData)return;
    const char *base=level?level:"";
    for(const char *p=base;*p;p++)if(*p=='/' || *p=='\\')base=p+1;
    for(unsigned i=0;i<BANK_COUNT;i++){
        const u8 *row=effectsData+16+20*i;
        unsigned count=word(row+12),offset=word(row+16);
        if(offset!=sampleStart || count>(effectsSize-offset)/12 || !memchr(row,0,12)){
            freeBanks();
            return;
        }
        sampleStart+=count*12;
        EffectBank bank={effectsData+offset,count};
        if(!_stricmp((const char *)row,"ASSAULT"))castBank=bank;
        if(!_stricmp((const char *)row,"STATIC"))staticBank=bank;
        else if(!_stricmp((const char *)row,base))levelBank=bank;
    }
}

static const u8 *bankTone(const EffectBank *bank,unsigned id,int *bytes,int *rate){
    if(id>=bank->tones)return NULL;
    const u8 *tone=bank->data+12*id;
    unsigned offset=word(tone),size=word(tone+4),hz=word(tone+8);
    if(offset<sampleStart || offset>effectsSize || !size || size%16 ||
       size>effectsSize-offset || !hz || hz>705600)return NULL;
    *bytes=size;
    *rate=hz;
    return effectsData+offset;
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
