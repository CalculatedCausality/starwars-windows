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
void func_8004DFDC(s32 who){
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
           (unsigned)p->weapon>=12 || (unsigned)p->first>=12)return 0;
    }
    return 1;
}

static CampaignCarry captureCarry(unsigned level){
    CampaignCarry c={.level=level};
    CHECK((unsigned)D_800B8894<4 && D_800B2F10==&D_800B8630[D_800B8894]);
    memcpy(c.player,D_800B8630,sizeof c.player);
    memcpy(c.flags,D_800B7D0C,sizeof c.flags);
    memcpy(c.player[D_800B8894].items,c.flags+itemOffset,itemBytes);
    return c;
}

// Fixed-length hex fits CreateProcessW without quoting or inherited handles.
// No shared filename, global environment change or save slot is involved.
static void encodeCarry(char *out,const CampaignCarry *c){
    const char digits[]="0123456789abcdef";
    const u8 *bytes=(const u8*)c;
    for(size_t i=0;i<sizeof *c;i++){
        *out++=digits[bytes[i]>>4];
        *out++=digits[bytes[i]&15];
    }
    *out=0;
}
static int decodeCarry(const char *text){
    if(initialCarry.level || strlen(text)!=carryChars)return 0;
    CampaignCarry c;
    u8 *bytes=(u8*)&c;
    for(unsigned i=0;i<carryChars;i++){
        int ch=text[i];
        int digit=ch>='0' && ch<='9'?ch-'0':ch>='a' && ch<='f'?ch-'a'+10:-1;
        if(digit<0)return 0;
        if(i&1)bytes[i/2]|=digit;
        else bytes[i/2]=digit<<4;
    }
    if(!c.level || !validCarry(&c,c.level))return 0;
    initialCarry=c;
    return 1;
}

// Before func_80042FA0: let recovered spawn select the new character,
// initialise their starter weapon and replace the six live item bytes.
static void beginCarry(void){
    if(!initialCarry.level)return;
    CHECK(campaignMap && initialCarry.level==(unsigned)D_800B6AD4);
    memcpy(D_800B8630,initialCarry.player,sizeof D_800B8630);
    memcpy(D_800B7D0C,initialCarry.flags,sizeof D_800B7D0C);
}
static void finishCarry(int test){
    if(initialCarry.level){
        D_800B8620=D_800B2F10->health;
        D_800B8624=D_800B2F10->force;
        D_8007A7A8->force=(D_800B8624*4096+99)/100;
        D_800B2F10->weapon=D_8007A7A8->weapon; // starts holstered
    }
    if(test){
        CHECK(initialCarry.level==1 && D_800B8894==0 && D_800B2F10->health==73);
        CHECK(D_800B2F10->ammo[2]==37 && (D_800B7D0C[itemOffset]&8));
        CHECK(D_800B8630[2].health==61 && D_800B7D0C[1249]==0x52);
        puts("Campaign carry passed: health 73 ammo 37 item 51 Panaka 61");
    }
}
