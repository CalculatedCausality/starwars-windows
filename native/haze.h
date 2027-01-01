#ifndef NATIVE_HAZE_H
#define NATIVE_HAZE_H
#include "game_data.h"

typedef struct {unsigned color; int slope,bottom;} WorldHaze;

enum {hazeLevels=11,hazeRooms=47};
static struct {
    struct {unsigned color; short slope; unsigned char bottom,count;} level[hazeLevels];
    struct {
        unsigned char y1,y0,x1,x0,z1,z0;
        unsigned short bottom; // zero selects a color override
        unsigned color;
    } room[hazeRooms];
} hazeData;
static unsigned hazeFirst[hazeLevels];
static int hazeReady;

static int hazeLoad(void){
    _Static_assert(sizeof hazeData==8*hazeLevels+12*hazeRooms,"SHAZ layout");
    hazeReady=0;
    if(!assetRead("SHAZ",&hazeData,sizeof hazeData))return 0;
    unsigned count=0;
    for(int i=0;i<hazeLevels;i++){
        if(hazeData.level[i].slope>=0)return 0;
        hazeFirst[i]=count;
        count+=hazeData.level[i].count;
    }
    if(count!=hazeRooms)return 0;
    return hazeReady=1;
}

// hand1.c updateCameraHaze. Compare whole 256-unit cells, preserving signed
// header offsets after wrapping the camera coordinates to 16 bits.
static WorldHaze hazeAt(int level,int x,int y,int z,int offsetX,int offsetY){
    if(!hazeReady || (unsigned)level>=hazeLevels)return (WorldHaze){0};
    WorldHaze out={hazeData.level[level].color,hazeData.level[level].slope,
                   hazeData.level[level].bottom*256};
    x=(int)(((unsigned)x>>8&255)^128)+offsetX;
    y=(int)(((unsigned)y>>8&255)^128)+offsetY;
    z=(int)(((unsigned)z>>8&255)^128);
    for(unsigned i=hazeFirst[level];i<hazeFirst[level]+hazeData.level[level].count;i++){
        if(y<hazeData.room[i].y0 || y>=hazeData.room[i].y1 ||
           x<hazeData.room[i].x0 || x>=hazeData.room[i].x1 ||
           z<hazeData.room[i].z0 || z>=hazeData.room[i].z1)continue;
        if(hazeData.room[i].bottom){
            out.bottom=hazeData.room[i].bottom*256;
            break;
        }
        out.color=hazeData.room[i].color;
    }
    return out;
}
#endif
