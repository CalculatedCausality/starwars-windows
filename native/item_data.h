#ifndef NATIVE_ITEM_DATA_H
#define NATIVE_ITEM_DATA_H
#include "items.h"

static int discLabel(unsigned index,WCHAR text[64]){
    size_t length;
    text[0]=0;
    if(index>TEXT_LOAD_GAME)return 0;
    const unsigned char *labels=assetBlock("SLBL",&length);
    if(!labels || length!=(TEXT_LOAD_GAME+1)*64)return 0;
    const unsigned char *label=labels+64*index;
    for(int i=0;i<64;i++){
        text[i]=label[i]; // widen Latin-1
        if(!label[i])return i;
        if(label[i]<32)break;
    }
    text[0]=0;
    return 0;
}

static struct {
    unsigned picture;
    char description[160];
} itemArt[ITEM_COUNT];
static int traceItems;

static void loadItemArt(void){
    _Static_assert(sizeof itemArt[0]==164,"SART layout");
    CHECK(assetRead("SART",itemArt,sizeof itemArt));
    for(int i=0;i<ITEM_COUNT;i++){
        const char *s=itemArt[i].description;
        CHECK(*s && memchr(s,0,sizeof itemArt[i].description));
        for(;*s;s++)CHECK((u8)*s>=32 || *s=='\n');
    }
    traceItems=getenv("TPM_ITEM_TRACE")!=NULL;
}

static int carryingItem(int flag){
    return (D_800B7D0C[flag>>3]>>(flag&7))&1;
}
static int carriedItems(int *flags){
    int n=0;
    for(int flag=ITEM_FIRST_FLAG;flag<=ITEM_LAST_FLAG;flag++)
        if(carryingItem(flag))flags[n++]=flag;
    return n;
}
static void traceItemChanges(unsigned frame){
    static u8 last[itemBytes];
    static int who=-1;
    if(who==D_800B8894 && !memcmp(last,D_800B7D0C+itemOffset,itemBytes))return;
    int flags[ITEM_COUNT],n=carriedItems(flags);
    printf("Inventory %u player %d flags",frame,D_800B8894);
    for(int i=0;i<n;i++)printf(" %d",flags[i]);
    puts("");
    who=D_800B8894;
    memcpy(last,D_800B7D0C+itemOffset,itemBytes);
}
#endif
