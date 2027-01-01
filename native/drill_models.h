// Private copies of the original EU casts for the Performance Test menu.
static u8 *drillRead(const char *path,unsigned bytes,unsigned hash){
    size_t n;
    u8 *data=gameResource(path,bytes,&n);
    int ok=data && n==bytes && fingerprint(data,bytes)==hash;
    if(!ok){free(data);return NULL;}
    return data;
}

static const char *const drillNames[DR_TYPES]={"baron.baf","destroyr.baf","drdfitr.baf"};
static unsigned drillBankId(int kind){return kind==DR_VULTURE?DR_FEDSHIP_BANK:DR_ASSAULT_BANK;}

#ifdef __EMSCRIPTEN__
// addPart reads every continuation, and shiny parts take the texture
// from the part itself. Include hidden weapons and all breakup pieces.
static int drillMaterials(const Level *level,unsigned bytes,int kind,unsigned count,u8 *used){
    if(count>8192)return 0;
    for(int i=0;i<level->kindCount;i++){
        const BodyKind *k=level->kinds[i];
        if(strncmp(k->name,drillNames[kind],sizeof k->name))continue;
        const Model *model=&k->model;
        size_t parts=(const u8*)model->parts-(const u8*)level;
        size_t faces=(const u8*)level->modelFaces-(const u8*)level;
        if(parts>bytes || faces>bytes || (unsigned)model->unk0>(bytes-parts)/sizeof(ModelPart))return 0;
        for(int j=0;j<model->unk0;j++){
            const ModelPart *part=model->parts+j;
            if(part->center.pad){
                unsigned tex=(u16)part->center.pad/8;
                if(tex>=count)return 0;
                used[tex]=1;
                continue;
            }
            unsigned offset=part->firstFace;
            for(int f=0;f<part->faces;f++){
                if(offset>=(bytes-faces)/4)return 0;
                unsigned word0=level->modelFaces[offset],tex=(word0>>16)&1023;
                if(tex>=count)return 0;
                used[tex]=1;
                offset+=word0>>31?4+((word0>>29)&1):3;
            }
        }
        return 1;
    }
    return 0;
}
#endif

static const struct {
    const char *lvl,*vrm;
    unsigned bytes,hash,textureBytes,textureHash;
} drillSource[DR_BANKS]={
        {"modding/extracted/ASSAULT.LVL","modding/extracted/ASSAULT.VRM",
         884116,0x267710e2,101392,0xad8774b3},
        {"modding/extracted/FEDSHIP.LVL","modding/extracted/FEDSHIP.VRM",
         644472,0xc2794d5a,67616,0xddae6d99}
};
// Two models share ASSAULT. Populate only missing slots, keeping the table
// address stable for parts already cached by the renderer.
static int drillDecode(ModelBank *bank,int kind,const u8 *vrm,unsigned size){
    Material *table=NULL;
    unsigned count=0;
    const u8 *filter=NULL;
#ifdef __EMSCRIPTEN__
    u8 used[8192]={0};
    if(size<8 || !drillMaterials(bank->data,bank->bytes,kind,word(vrm)/8,used))return 0;
    for(unsigned i=0;i<bank->count;i++)if(bank->table[i].id)used[i]=0;
    filter=used;
#endif
    glPushAttrib(GL_TEXTURE_BIT);
    int ok=decodeMaterials(vrm,size,&table,&count,filter);
    glPopAttrib();
    if(!ok)return 0;
    if(!bank->table){
        bank->table=table;bank->count=count;
    }else{
        if(count!=bank->count){freeMaterialData(table,count);return 0;}
        for(unsigned i=0;i<count;i++)if(table[i].id)bank->table[i]=table[i];
        free(table);
    }
    return 1;
}

static unsigned drillLoaded;
static int drillLoadBank(int kind){
    unsigned id=drillBankId(kind),bytes=drillSource[id].bytes;
    ModelBank bank=drillBanks[id];
    if(!bank.data){
        u8 *data=drillRead(drillSource[id].lvl,bytes,drillSource[id].hash);
        if(!data)return 0;
        bank.data=data;bank.bytes=bytes;
        Level *level=bank.data;
        if(level->kindCount<1 || level->kindCount>1024 ||
           !resolveLevelModels((LevelImage){data,bytes}))goto fail;
        bank.points=level->modelPoints;
        bank.faces=level->modelFaces;
        // Key sounds address the donor level's sound bank. Keep animation marks.
        for(int i=0;i<level->kindCount;i++){
            BodyKind *k=level->kinds[i];
            for(int j=0;j<k->animCount;j++)k->anims[j].count=0;
        }
    }
    u8 *vrm=drillRead(drillSource[id].vrm,drillSource[id].textureBytes,drillSource[id].textureHash);
    if(!vrm)goto fail;
    int ok=drillDecode(&bank,kind,vrm,drillSource[id].textureBytes);
    free(vrm);
    if(!ok)goto fail;
    drillBanks[id]=bank;
    drillLoaded|=1u<<kind;
    return 1;
fail:
    if(!drillBanks[id].data)free(bank.data);
    return 0;
}

static BodyKind *drillKind(int kind){
    if((unsigned)kind>=DR_TYPES)return NULL;
    unsigned id=drillBankId(kind);
#ifdef __EMSCRIPTEN__
    if(!(drillLoaded&(1u<<kind)) && !drillLoadBank(kind))return NULL;
#else
    if(!drillBanks[id].data && !drillLoadBank(kind))return NULL;
#endif
    Level *l=drillBanks[id].data;
    for(int i=0;i<l->kindCount;i++){
        BodyKind *k=l->kinds[i];
        if(!strncmp(k->name,drillNames[kind],sizeof k->name))return k;
    }
    return NULL;
}

// Called after freeModels has released all skeletons and cached part batches.
static void drillModelsFree(void){
    drillLoaded=0;
    for(unsigned i=0;i<DR_BANKS;i++){
        ModelBank *b=drillBanks+i;
        freeMaterialData(b->table,b->count);
        free(b->data);
        *b=(ModelBank){0};
    }
}
