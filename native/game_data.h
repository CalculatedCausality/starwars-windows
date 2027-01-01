#ifndef NATIVE_GAME_DATA_H
#define NATIVE_GAME_DATA_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Choose one asset root at startup, including for the standalone editor.
#define INSTALLED_ASSETS "native/build/assets/"
#ifdef __EMSCRIPTEN__
enum { packedGame=1 };
#else
static int packedGame;
#endif
#define ASSET_PATH(name) (packedGame ? "refs/" name : INSTALLED_ASSETS name)

// game.tpr is small. Validate once, then keep the immutable records for the
// lifetime of this process (one level or editor session). Both targets are LE.
enum { ASSET_LIMIT=65536, ASSET_SECTIONS=96 };
typedef struct {
    unsigned char bytes[ASSET_LIMIT];
    struct {char tag[4]; uint32_t offset,size;} index[ASSET_SECTIONS];
    unsigned count;
} GameData;

static inline uint32_t assetWord(const unsigned char *p){
    uint32_t n;
    memcpy(&n,p,sizeof n);
    return n;
}

static inline int assetIndex(GameData *g,size_t size){
    g->count=0;
    if(size<12 || size>sizeof g->bytes || memcmp(g->bytes,"TPR1",4))return 0;
    unsigned count=assetWord(g->bytes+4);
    if(!count || count>ASSET_SECTIONS)return 0;
    // Adler-32 of the tagged records, including every length field.
    uint32_t a=1,b=0;
    for(size_t i=12;i<size;i++){
        a=(a+g->bytes[i])%65521;
        b=(b+a)%65521;
    }
    if((a|(b<<16))!=assetWord(g->bytes+8))return 0;
    size_t pos=12;
    for(unsigned i=0;i<count;i++){
        if(size-pos<8)return 0;
        const unsigned char *tag=g->bytes+pos;
        for(unsigned j=0;j<4;j++)if(tag[j]<'A' || tag[j]>'Z')return 0;
        if(i && memcmp(g->index[i-1].tag,tag,4)>=0)return 0;
        uint32_t length=assetWord(tag+4);
        pos+=8;
        if(!length || length>size-pos)return 0;
        memcpy(g->index[i].tag,tag,4);
        g->index[i].offset=(uint32_t)pos;
        g->index[i].size=length;
        pos+=length;
    }
    if(pos!=size)return 0;
    g->count=count;
    return 1;
}

static inline const unsigned char *assetBlock(const char *tag,size_t *length){
    static GameData data;
    *length=0;
    if(!data.count){
        FILE *f=fopen(ASSET_PATH("game.tpr"),"rb");
        if(!f)return NULL;
        size_t n=fread(data.bytes,1,sizeof data.bytes,f);
        int complete=fgetc(f)==EOF && !ferror(f);
        fclose(f);
        if(!complete || !assetIndex(&data,n))return NULL;
    }
    for(unsigned i=0;i<data.count;i++){
        if(!memcmp(data.index[i].tag,tag,4)){
            *length=data.index[i].size;
            return data.bytes+data.index[i].offset;
        }
    }
    return NULL;
}

static inline int assetRead(const char *tag,void *out,size_t bytes){
    size_t n;
    const unsigned char *p=assetBlock(tag,&n);
    if(!p || n!=bytes)return 0;
    memcpy(out,p,n);
    return 1;
}

#endif
