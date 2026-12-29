#ifndef NATIVE_HAZE_H
#define NATIVE_HAZE_H
#include <stdio.h>

typedef struct {unsigned color; int slope,bottom;} WorldHaze;

// EU SLES_020.34: eleven level records followed by shared room lists and colors.
enum {hazeLevels=11,hazeSize=0x1e8};
static unsigned char hazeData[hazeSize];
static int hazeReady;

static int hazeShort(int p){
    return hazeData[p]+256*((hazeData[p+1]^128)-128);
}

static unsigned hazeWord(int p){
    return hazeData[p] | (unsigned)hazeData[p+1]<<8 |
           (unsigned)hazeData[p+2]<<16 | (unsigned)hazeData[p+3]<<24;
}

static int hazeLoad(FILE *exe){
    hazeReady=0;
    if(!exe || fseek(exe,0x47890,SEEK_SET) ||
       fread(hazeData,1,hazeSize,exe)!=hazeSize)return 0;
    for(int h=0;h<8*hazeLevels;h+=8){
        int rooms=hazeShort(h+6);
        if(hazeShort(h+4)>=0)return 0;
        if(!rooms)continue;
        for(int p=h+4+rooms;;p+=8){
            if(p<8*hazeLevels || p>hazeSize-4 || p%4)return 0;
            if(!hazeWord(p))break; // only four bytes at the final terminator
            if(p>hazeSize-8)return 0;
            int what=hazeShort(p+6);
            if(what<=0 && (p+4-what>hazeSize-4 || what%4))return 0;
        }
    }
    return hazeReady=1;
}

// hand1.c updateCameraHaze. Compare whole 256-unit cells, preserving signed
// header offsets after wrapping the camera coordinates to 16 bits.
static WorldHaze hazeAt(int level,int x,int y,int z,int offsetX,int offsetY){
    if(!hazeReady || (unsigned)level>=hazeLevels)return (WorldHaze){0};
    int h=8*level,rooms=hazeShort(h+6);
    unsigned rgb=hazeWord(h)&0xffffff;
    WorldHaze out={rgb?rgb|0x040404:0,hazeShort(h+4),hazeData[h+3]*256};
    if(!rooms)return out;
    x=(int)(((unsigned)x>>8&255)^128)+offsetX;
    y=(int)(((unsigned)y>>8&255)^128)+offsetY;
    z=(int)(((unsigned)z>>8&255)^128);
    for(int p=h+4+rooms;hazeWord(p);p+=8){
        const unsigned char *r=hazeData+p;
        if(y<r[1] || y>=r[0] || x<r[3] || x>=r[2] || z<r[5] || z>=r[4])continue;
        int what=hazeShort(p+6);
        if(what>0){
            out.bottom=what*256;
            break;
        }
        out.color=hazeWord(p+4-what);
    }
    return out;
}
#endif
