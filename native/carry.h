// actor1.c GameFlags and hud.c AllStatus, with no live player pointers.
typedef struct {
    unsigned level; // destination; zero means a fresh start
    NativeStatus player[4];
    u8 flags[1250];
    u8 reserved[2];
} CampaignCarry;
static CampaignCarry initialCarry;
enum { itemOffset=6, itemBytes=6, carryChars=2*sizeof(CampaignCarry) };
_Static_assert(sizeof(NativeStatus)==0x4c && sizeof D_800B7D0C==1250,"campaign layout");

// hud.c: D_800B7D12 is actually D_800B7D0C+6. Use the flags themselves
// so a script granting an item immediately before a switch is honoured.
void switchPlayerInventory(s32 who){
    CHECK((unsigned)who<4);
    u8 *items=D_800B7D0C+itemOffset;
    if(D_800B2F10)memcpy(D_800B2F10->items,items,itemBytes);
    D_800B8894=who;
    D_800B2F10=&D_800B8630[who];
    memcpy(items,D_800B2F10->items,itemBytes);
}

static int validCarry(const CampaignCarry *c,unsigned level){
    if(!c->level){
        static const CampaignCarry empty;
        return !memcmp(c,&empty,sizeof empty);
    }
    if(c->level!=level || level>=campaignCount)return 0;
    for(int i=0;i<4;i++){
        const NativeStatus *p=&c->player[i];
        if((unsigned)p->health>100 || (unsigned)p->force>100 ||
           (unsigned)p->weapon>=13 || (unsigned)p->first>=13)return 0;
    }
    return 1;
}

static CampaignCarry captureCarry(unsigned level,int original){
    CampaignCarry c={.level=level};
    CHECK(level && level<campaignCount);
    CHECK((unsigned)D_800B8894<4 && D_800B2F10==&D_800B8630[D_800B8894]);
    memcpy(c.player,D_800B8630,sizeof c.player);
    // The HUD percentage can lag a Force use on the winning tick.
    c.player[D_800B8894].force=D_8007A7A8->force*100/4096;
    memcpy(c.flags,D_800B7D0C,sizeof c.flags);
    // droid.script reserves DONE 970 and 971 while two riflemen fire.
    // Their owners stay behind. Only release turns on a new handoff: old
    // saves and restarts still need every bit of their recorded entrance.
    if(!original)c.flags[970/8]&=~(3u<<(970%8));
    memcpy(c.player[D_800B8894].items,c.flags+itemOffset,itemBytes);
    return c;
}

// Fixed-length hex fits CreateProcessW without quoting or inherited handles.
// No shared filename, global environment change or save slot is involved.
static void encodeState(char *out,const void *data,size_t size){
    const char digits[]="0123456789abcdef";
    const u8 *bytes=data;
    for(size_t i=0;i<size;i++){
        *out++=digits[bytes[i]>>4];
        *out++=digits[bytes[i]&15];
    }
    *out=0;
}
static int decodeState(const char *text,void *data,size_t size){
    if(strlen(text)!=2*size)return 0;
    u8 *bytes=data;
    for(size_t i=0;i<2*size;i++){
        int ch=text[i];
        int digit=ch>='0' && ch<='9'?ch-'0':ch>='a' && ch<='f'?ch-'a'+10:-1;
        if(digit<0)return 0;
        if(i&1)bytes[i/2]|=digit;
        else bytes[i/2]=digit<<4;
    }
    return 1;
}
static int decodeCarry(const char *text){
    if(initialCarry.level)return 0;
    CampaignCarry c;
    if(!decodeState(text,&c,sizeof c) || !c.level || !validCarry(&c,c.level))return 0;
    initialCarry=c;
    return 1;
}

// Before spawnPlayer: let recovered spawn select the new character,
// initialise their starter weapon and replace the six live item bytes.
static void beginCarry(void){
    if(!initialCarry.level)return;
    CHECK(campaignMap && initialCarry.level==(unsigned)D_800B6AD4);
    memcpy(D_800B8630,initialCarry.player,sizeof D_800B8630);
    memcpy(D_800B7D0C,initialCarry.flags,sizeof D_800B7D0C);
}
static void checkRestartEntry(void);
static void finishCarry(int test){
    if(initialCarry.level){
        CHECK(D_800B8894==D_8009A9A0->who && D_800B2F10==&D_800B8630[D_800B8894]);
        const NativeStatus *entry=&initialCarry.player[D_800B8894];
        // Spawn grants starter ammo even on a return to a previously
        // played character. Keep their actual balance, including zero.
        int first=D_800B2F10->first;
        if(first && first==entry->first)D_800B2F10->ammo[first]=entry->ammo[first];
        D_800B8620=D_800B2F10->health;
        D_800B8624=D_800B2F10->force;
        D_8007A7A8->force=(D_800B8624*4096+99)/100;
        D_800B2F10->weapon=D_8007A7A8->weapon; // starts holstered
        CHECK(D_800B8620==entry->health && D_800B8624==entry->force);
        CHECK(!memcmp(D_800B7D0C+itemOffset,entry->items,itemBytes));
        printf("Campaign entry %u character %d health %d force %d\n",
               initialCarry.level,D_800B8894,entry->health,entry->force);
    }
    if(test==2)checkRestartEntry();
    if(test==1){
        CHECK(initialCarry.level==1 && D_800B8894==0 && D_800B2F10->health==73);
        CHECK(!D_800B2F10->ammo[1] && D_800B2F10->ammo[2]==37 && (D_800B7D0C[itemOffset]&8));
        CHECK(D_800B8624==50 && D_8007A7A8->force==2048);
        CHECK(D_800B8630[2].health==61 && D_800B7D0C[1249]==0x52);
        CHECK(D_800B7D0C[121]==initialCarry.flags[121]);
        puts("Campaign carry passed: health 73 ammo 37 item 51 Panaka 61");
    }
}
