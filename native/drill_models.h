// Private copies of the original EU casts, loaded only on first request.
static u8 *drillRead(const char *path,unsigned bytes,unsigned hash){
    FILE *f=fopen(path,"rb");
    if(!f)return NULL;
    u8 *data=malloc(bytes);
    int ok=data && fread(data,1,bytes,f)==bytes && fgetc(f)==EOF && !ferror(f)
           && fingerprint(data,bytes)==hash;
    fclose(f);
    if(!ok){free(data);return NULL;}
    return data;
}

static int drillLoadBank(unsigned id){
    static const struct {
        const char *lvl,*vrm;
        unsigned bytes,hash,textureBytes,textureHash;
    } source[DR_BANKS]={
        {"modding/extracted/ASSAULT.LVL","modding/extracted/ASSAULT.VRM",
         884116,0x267710e2,101392,0xad8774b3},
        {"modding/extracted/FEDSHIP.LVL","modding/extracted/FEDSHIP.VRM",
         644472,0xc2794d5a,67616,0xddae6d99}
    };
    unsigned bytes=source[id].bytes;
    u8 *data=drillRead(source[id].lvl,bytes,source[id].hash);
    if(!data)return 0;
    ModelBank bank={.data=data,.bytes=bytes};
    Level *level=bank.data;
    // Check every table the recovered relocator walks, even for unused kinds.
    unsigned count=word(data+24),table=word(data+28);
    if(!count || count>1024 || table>bytes-4*count ||
       word(data)>bytes || word(data+4)>bytes)goto fail;
    for(unsigned i=0;i<count;i++){
        unsigned at=word(data+table+4*i);
        if(at>bytes-sizeof(BodyKind))goto fail;
        BodyKind *k=(BodyKind*)(data+at);
        if((unsigned)k->animCount>bytes/sizeof(AnimSounds) ||
           word(data+at+60)>bytes-k->animCount*sizeof(AnimSounds))goto fail;
    }
    u8 *vrm=drillRead(source[id].vrm,source[id].textureBytes,source[id].textureHash);
    if(!vrm)goto fail;
    glPushAttrib(GL_TEXTURE_BIT);
    int ok=decodeMaterials(vrm,source[id].textureBytes,&bank.table,&bank.count);
    glPopAttrib();
    free(vrm);
    if(!ok)goto fail;

    bank.points=level->modelPoints=(u32*)(data+word(data));
    bank.faces=level->modelFaces=(u32*)(data+word(data+4));
    Level *saved=D_8009A9A0;
    D_8009A9A0=level;
    relocateActorKinds();
    D_8009A9A0=saved;
    // Key sounds address the donor level's sound bank. Keep animation marks.
    for(unsigned i=0;i<count;i++){
        BodyKind *k=level->unk1C[i];
        for(int j=0;j<k->animCount;j++)k->anims[j].count=0;
    }
    drillBanks[id]=bank;
    return 1;
fail:
    free(data);
    return 0;
}

static BodyKind *drillKind(int kind){
    static const char *names[DR_TYPES]={"baron.baf","destroyr.baf","drdfitr.baf"};
    if((unsigned)kind>=DR_TYPES)return NULL;
    unsigned id=kind==DR_VULTURE?DR_FEDSHIP_BANK:DR_ASSAULT_BANK;
    if(!drillBanks[id].data && !drillLoadBank(id))return NULL;
    Level *l=drillBanks[id].data;
    for(int i=0;i<l->unk18;i++){
        BodyKind *k=l->unk1C[i];
        if(!strncmp(k->name,names[kind],sizeof k->name))return k;
    }
    return NULL;
}

// Called after freeModels has released all skeletons and cached part batches.
static void drillModelsFree(void){
    for(unsigned i=0;i<DR_BANKS;i++){
        ModelBank *b=drillBanks+i;
        freeMaterialData(b->table,b->count);
        free(b->data);
        *b=(ModelBank){0};
    }
}
