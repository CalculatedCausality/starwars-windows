#ifndef NATIVE_ITEM_DATA_H
#define NATIVE_ITEM_DATA_H
#include "items.h"

/* EU menu pointers address Latin-1 strings. Inventory descriptions keep
   their authored line breaks; single-line labels reject control codes. */
static int discString(FILE *f,unsigned index,char *text,size_t cap,int multiline){
    u32 address;
    text[0]=0;
    if(!f || index>223 || fseek(f,0x68844+index*4,SEEK_SET) ||
       fread(&address,sizeof address,1,f)!=1 || address<0x8000f800 ||
       fseek(f,address-0x8000f800,SEEK_SET))return 0;
    for(size_t n=0;n<cap;n++){
        int c=fgetc(f);
        if(!c){text[n]=0;return (int)n;}
        if(c<32 && !(multiline && c=='\n'))break;
        text[n]=(char)c;
    }
    text[0]=0;
    return 0;
}

static int discLabel(unsigned index,WCHAR text[64]){
    char bytes[64];
    FILE *f=fopen("disc/SLES_020.34","rb");
    int n=index<=TEXT_LOAD_GAME?discString(f,index,bytes,sizeof bytes,0):0;
    if(f)fclose(f);
    for(int i=0;i<n;i++)text[i]=(u8)bytes[i];
    text[n]=0;
    return n;
}

static struct {
    unsigned picture;
    char description[160];
} itemArt[ITEM_COUNT];
static int traceItems;

static void loadItemArt(FILE *f){
    /* EU D_80077D7C + 0x2c. Each entry is a FRONT picture and a text ID. */
    u16 pair[ITEM_COUNT][2];
    table(f,0x685a8,pair,sizeof pair);
    for(int i=0;i<ITEM_COUNT;i++){
        itemArt[i].picture=pair[i][0];
        CHECK(pair[i][1]>=196 && discString(f,pair[i][1],itemArt[i].description,
                                         sizeof itemArt[i].description,1));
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
