#ifndef NATIVE_WORLD_DATA_H
#define NATIVE_WORLD_DATA_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* TPRW v1, see web/world_data.py. Never interpret an archive key as a path. */
static inline uint32_t worldDataWord(const unsigned char *p){
    return p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

static inline uint32_t worldDataCRC(const unsigned char *p,size_t n){
    uint32_t table[256],crc=UINT32_MAX;
    for(unsigned i=0;i<256;i++){
        uint32_t v=i;
        for(unsigned j=0;j<8;j++)v=(v>>1)^((v&1)?0xedb88320u:0);
        table[i]=v;
    }
    while(n--)crc=table[(crc^*p++)&255]^(crc>>8);
    return ~crc;
}

enum { WORLD_ENTRY_BYTES=64, WORLD_REF_BYTES=12 };

/* Validate the bounded directory and all ranges before allocating a member.
   The returned entry and its references borrow the caller's index allocation. */
static inline const unsigned char *worldDataFind(FILE *file,const char *key,
                                                unsigned char **index,const unsigned char **parts){
    unsigned char h[24];
    if(!key || fread(h,1,sizeof h,file)!=sizeof h || memcmp(h,"TPRW",4) ||
       worldDataWord(h+4)!=1)return NULL;
    uint32_t end=worldDataWord(h+8),count=worldDataWord(h+12),refs=worldDataWord(h+16);
    if(!count || count>256 || refs<count || refs>8192 || end>0x7fffffffu)return NULL;
    size_t bytes=count*WORLD_ENTRY_BYTES+refs*WORLD_REF_BYTES;
    if(end<=sizeof h+bytes || fseek(file,0,SEEK_END) || ftell(file)!=(long)end ||
       fseek(file,sizeof h,SEEK_SET))return NULL;
    *index=(unsigned char *)malloc(bytes);
    if(!*index || fread(*index,1,bytes,file)!=bytes ||
       worldDataCRC(*index,bytes)!=worldDataWord(h+20))return NULL;
    const unsigned char *entry=*index,*found=NULL,*ref=entry+count*WORLD_ENTRY_BYTES;
    uint32_t used=0;
    for(uint32_t i=0;i<count;i++,entry+=WORLD_ENTRY_BYTES){
        const char *name=(const char *)entry;
        uint32_t left=worldDataWord(entry+48),n=worldDataWord(entry+60);
        if(!entry[0] || entry[47] || (i && strcmp(name-WORLD_ENTRY_BYTES,name)>=0) ||
           !left || left>16u*1024*1024 || worldDataWord(entry+56)!=used ||
           !n || n>refs-used)return NULL;
        if(!strcmp(key,name)){
            found=entry;
            *parts=ref;
        }
        if(!memcmp(ref,"STRP",4) &&
           (n!=3 || worldDataWord(ref+8)!=4 || memcmp(ref+12,"PAGE",4) ||
            memcmp(ref+24,"CLUT",4) || worldDataWord(ref+32)!=8192))return NULL;
        for(uint32_t j=0;j<n;j++,ref+=WORLD_REF_BYTES){
            uint32_t off=worldDataWord(ref+4),len=worldDataWord(ref+8);
            if(off<sizeof h+bytes || off>end || !len || len>end-off || len>left)return NULL;
            left-=len;
        }
        if(left)return NULL;
        used+=n;
    }
    return used==refs?found:NULL;
}

/* Restore 256 terrain rows, each starting with its original 16 colours. */
static inline int worldDataStrips(unsigned char *data,size_t bytes){
    unsigned char palettes[8192];
    size_t stride=2u*(data[0]+256u*data[1]);
    if(stride<=32 || 4+256*stride!=bytes)return 0;
    memcpy(palettes,data+bytes-sizeof palettes,sizeof palettes);
    for(int y=255;y>=0;y--){
        unsigned char *row=data+4+y*stride;
        memmove(row+32,data+4+y*(stride-32),stride-32);
        memcpy(row,palettes+y*32,32);
    }
    return 1;
}

/* Presence checks read the index only. worldRead also checks the decoded CRC. */
static inline int worldHas(const char *archive,const char *logical){
    FILE *file=archive?fopen(archive,"rb"):NULL;
    if(!file)return 0;
    unsigned char *index=NULL;
    const unsigned char *parts=NULL;
    int found=worldDataFind(file,logical,&index,&parts)!=NULL;
    free(index);
    fclose(file);
    return found;
}

static inline unsigned char *worldRead(const char *archive,const char *logical,
                                       size_t limit,size_t *size){
    if(size)*size=0;
    FILE *file=archive?fopen(archive,"rb"):NULL;
    if(!file)return NULL;
    unsigned char *index=NULL,*data=NULL;
    const unsigned char *parts=NULL,*entry=worldDataFind(file,logical,&index,&parts);
    size_t bytes=entry?worldDataWord(entry+48):0;
    if(bytes && bytes<=limit)data=(unsigned char *)malloc(bytes+1);
    if(data){
        const unsigned char *ref=parts;
        size_t pos=0;
        for(uint32_t n=worldDataWord(entry+60);n;n--,ref+=WORLD_REF_BYTES){
            size_t len=worldDataWord(ref+8);
            if(fseek(file,(long)worldDataWord(ref+4),SEEK_SET) ||
               fread(data+pos,1,len,file)!=len)break;
            pos+=len;
        }
        if(pos!=bytes || (!memcmp(parts,"STRP",4) && !worldDataStrips(data,bytes)) ||
           worldDataCRC(data,bytes)!=worldDataWord(entry+52)){
            free(data);
            data=NULL;
        }else{
            data[bytes]=0;
            if(size)*size=bytes;
        }
    }
    free(index);
    fclose(file);
    return data;
}

#endif
