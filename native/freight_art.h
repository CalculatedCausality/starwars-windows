#ifndef NATIVE_FREIGHT_ART_H
#define NATIVE_FREIGHT_ART_H

/* Expanded FEDSHIP only. Keep the small instrument pictures in spare atlas
   slots, after the city, blended and lighting copies. No changes to the
   level's material indices, artwork or save fingerprint. */
#include "world_draw.h"

enum {
    FT_BRIDGE, FT_SCAN=FT_BRIDGE+9, FT_RADIO=FT_SCAN+8,
    FT_SEAL=FT_RADIO+12, FT_BOLT, FT_RAIL=FT_BOLT+2, FT_COUNT
};
static unsigned freightReserve(WorldTiles *t){
    unsigned start=t->count+t->extra;
    for(unsigned i=0;i<t->count;i++){
        WorldTile a=t->tile[i];
        if(a.blend>=start)start=a.blend+1;
        if(a.split && a.split+2>start)start=a.split+2;
    }
    while(start+FT_COUNT>(t->size/64)*(t->size/64))t->size*=2;
    return start;
}

/* A 64-pixel glass tube. Draw in RGB, converting to the atlas order once.
   The brass trim and the glass are separate from the illuminated hand. */
typedef struct {uint32_t rgb[36][64];} FreightTile;
enum {
    FT_INK=0x091321, FT_GRID=0x123e52, FT_TEAL=0x2197a5, FT_ICE=0x7cf6eb,
    FT_GOLD=0xffb951, FT_RUST=0xbb552a, FT_MINT=0x91ed83, FT_METAL=0x536479
};
static void ftRect(FreightTile *t,int x,int y,int w,int h,unsigned rgb){
    for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)t->rgb[j][i]=rgb;
}
static void ftTube(FreightTile *t){
    for(int y=0;y<36;y++)for(int x=0;x<64;x++){
        int u=x<32?x:63-x,v=y<18?y:35-y;
        unsigned c=(x%6==2 || y%6==0)?0x103449:0x082237;
        if(u<4 || v<4 || u+v<11)c=0x020b14;
        if(u<2 || v<2 || u+v<7)c=y<2 || x<2?0x8397a6:0x364556;
        if(!u || !v)c=0x172338;
        t->rgb[y][x]=c;
    }
    for(int i=0;i<4;i++)ftRect(t,9+i*3,3,2,1,i==0?FT_GOLD:FT_TEAL);
    for(int i=0;i<6;i++)ftRect(t,39+i*3,32,2,1,FT_METAL);
}
static void ftBridge(FreightTile *t,int span){
    /* Cross section of the shaft. The two leaves meet at the centre. */
    for(int i=0;i<2;i++){
        int x=i?46:6;
        ftRect(t,x,16,12,10,FT_GRID);
        ftRect(t,x,15,12,2,FT_TEAL);
        for(int j=0;j<4;j++)ftRect(t,x+1+j*3,19,1,7,FT_TEAL);
        ftRect(t,i?43:17,12,4,16,FT_TEAL);
        ftRect(t,i?42:20,12,2,16,FT_ICE);
        for(int j=0;j<4;j++){
            int tip=i?41+j:22-j;
            ftRect(t,tip,9-j,2,1,FT_GOLD);
            ftRect(t,tip,9+j,2,1,FT_GOLD);
        }
        int start=i?48-2*span:16;
        for(int k=0;k<span;k++)ftRect(t,start+2*k,15,1,6,FT_TEAL);
        ftRect(t,start,15,span*2,2,FT_ICE);
        ftRect(t,start,20,span*2,1,FT_TEAL);
        ftRect(t,i?start:start+2*span-2,15,2,6,span==8?FT_MINT:FT_GOLD);
    }
    for(int x=24;x<42;x+=4)ftRect(t,x,26,2,2,span==8?FT_MINT:FT_RUST);
}
static void ftBacta(FreightTile *t,int x,int y){
    ftRect(t,x+1,y,4,10,FT_TEAL);
    ftRect(t,x,y+2,6,6,0x4ce4c4);
    ftRect(t,x+1,y+2,1,5,0xc3fff6);
    ftRect(t,x+2,y,2,1,FT_ICE);
}
static void ftScanner(FreightTile *t,int frame){
    /* Six ampoules above the false floor. The second layer disappears
       when the loader returns the undeclared cargo to stores. */
    for(int i=0;i<6;i++)ftBacta(t,9+8*i,7);
    ftRect(t,7,18,50,1,FT_TEAL);
    for(int i=0;i<3;i++){
        int x=10+i*16;
        if(frame<4){
            ftRect(t,x,21,7,3,FT_GOLD);
            ftRect(t,x+6,22,4,6,FT_RUST);
            ftRect(t,x+8,23,3,3,FT_GOLD);
            ftRect(t,x+1,25,4,2,FT_RUST);
            ftRect(t,x,28,10,1,FT_GOLD);
        }else ftRect(t,x,24,10,2,FT_MINT);
    }
    int scan=8+(frame%4)*6;
    ftRect(t,6,scan,52,1,0xb1f7ff);
    ftRect(t,5,scan-1,2,3,FT_ICE);ftRect(t,57,scan-1,2,3,FT_ICE);
}
static void ftRadio(FreightTile *t,int frame){
    /* A transmitter on the left, orbital track and wireframe globe on the
       right. Acknowledgement pulses travel out over the open channel. */
    for(int y=-11;y<=11;y++)for(int x=-11;x<=11;x++){
        int r=x*x+y*y;
        if(r>126)continue;
        unsigned c=r>100?0x4eabdf:0x184773;
        if(!x || !(y%5) || abs(4*x*x+y*y-110)<18)c=0x3594b7;
        if(r>99 && y+x<0)c=0x8bd8f1;
        t->rgb[17+y][46+x]=c;
    }
    for(int i=0;i<31;i++)ftRect(t,31+i,24-i/2,1,1,i%3?FT_TEAL:FT_ICE);
    ftRect(t,8,27,17,2,FT_TEAL);ftRect(t,14,20,4,7,FT_TEAL);
    for(int i=0;i<12;i++){
        ftRect(t,8+i,13+i,2,2,FT_ICE);
        if(i>0 && i<10)ftRect(t,9+i,16+i/2,1,3,FT_TEAL);
    }
    ftRect(t,17,13,3,3,FT_ICE);
    for(int j=0;j<3;j++){
        int x=20+4*j,y=12-2*j;
        unsigned c=frame<6?(j?FT_RUST:FT_GOLD):(frame%3==j?0xffffff:FT_MINT);
        for(int k=0;k<4;k++)ftRect(t,x+k,y+k,2,1,c);
    }
    if(frame>=6)ftRect(t,26+(frame-6)*3,13,3,2,FT_MINT);
    else ftRect(t,17,30,2+frame,1,FT_GOLD);
}
static void ftSeal(FreightTile *t){
    /* Each latch carries half the scanner's load. The consignment number
       belongs in the shipping records, away from the working switches. */
    ftRect(t,0,0,64,27,0x201e1d);
    ftRect(t,0,2,64,22,0x514737);
    ftRect(t,0,2,64,2,0x897557);
    ftRect(t,0,7,64,12,0x282724);
    ftRect(t,0,10,64,5,0x141518);
    for(int x=5;x<=53;x+=48){
        ftRect(t,x,1,6,24,0x272420);
        ftRect(t,x+1,2,4,21,0x6f6351);
        for(int y=4;y<=19;y+=15)ftRect(t,x+2,y,2,2,0xb2a187);
    }
    ftRect(t,16,3,32,21,0x17181b);
    ftRect(t,17,4,30,18,0x746c59);
    ftRect(t,18,5,28,16,0x3c4141);
    ftRect(t,19,6,26,14,0x182424);
    for(int i=0;i<3;i++)ftBacta(t,21+8*i,8);
}
static void ftStripe(FreightTile *t,int half){
    for(int y=0;y<12;y++)for(int x=0;x<64;x++){
        int d=abs(x-32),v=half?11-y:y;
        unsigned c=((d+v)%10<5)?0xa76527:0x312b2f;
        if(v==0 || v>=10)c=v==10?0x978f84:FT_INK;
        if(d<10)c=d*d+v*v<50?FT_RUST:0x283344;
        if(d*d+v*v<21)c=FT_GOLD;
        if(d>27)c=FT_METAL;
        t->rgb[y][x]=c;
    }
}
static int freightUpload(WorldDraw *g,unsigned start,const uint8_t *vrj,size_t n,
                         const unsigned *extra,unsigned total){
    if(!start)return worldUpload(g,vrj,n,extra,total);
    uint32_t *rgba=worldPixels(&g->tiles,vrj,n,extra,total);
    if(!rgba)return 0;
    for(int i=0;i<FT_COUNT;i++){
        FreightTile t={0};
        if(i<FT_SEAL)ftTube(&t);
        if(i<FT_SCAN)ftBridge(&t,i);
        else if(i<FT_RADIO)ftScanner(&t,i-FT_SCAN);
        else if(i<FT_SEAL)ftRadio(&t,i-FT_RADIO);
        else if(i==FT_SEAL)ftSeal(&t);
        else if(i<FT_RAIL)ftStripe(&t,i-FT_BOLT);
        else{
            ftRect(&t,0,0,64,8,0x343746);
            ftRect(&t,0,2,64,4,FT_INK);
            for(int x=2;x<64;x+=16)ftRect(&t,x,3,12,2,FT_GOLD);
        }
        uint32_t *at=rgba+worldSlot(&g->tiles,start+i);
        for(int y=0;y<36;y++)for(int x=0;x<64;x++){
            unsigned c=t.rgb[y][x];
            if(i<FT_SEAL && (y&1))c-=((c>>3)&0x1f1f1f);
            at[y*g->tiles.size+x]=0xff000000|(c>>16)|(c&0xff00)|((c&255)<<16);
        }
    }
    return worldUploadPixels(g,rgba);
}

/* The viewer and editor both emit a box as lid, west, east, south, north.
   Side quads run from screen right to left. Change only the operator-facing
   quad, leaving contacts, selection, the back and narrow sides untouched. */
typedef struct {int span,cleared,sent;unsigned tick;} FreightState;
static void freightUV(Vertex *v,unsigned size,unsigned slot,int h,int lid){
    static const int corners[]={0,1,2,2,1,3};
    for(int j=0;j<6;j++){
        int k=corners[j]^(lid?0:1);
        v[j].u=(slot*64%size+.5f+(k&1)*63)/size;
        v[j].v=(slot*64/size*64+.5f+(k>>1)*(h-1))/size;
    }
}
static void freightSkin(Vertex *v,unsigned count,unsigned size,unsigned start,
                        const char *name,int top,int side,FreightState s){
    if(count==48 && top==307 && (!strcmp(name,"edge0") || !strcmp(name,"edge1") ||
                                !strcmp(name,"rim0") || !strcmp(name,"rim1"))){
        for(int i=0;i<2;i++)freightUV(v+6*i,size,start+FT_RAIL,8,1);
        return;
    }
    if(count!=30 || side!=706)return;
    enum {WEST=1,SOUTH=3,NORTH=4};
    int face,h=36,tile;
    if(!strcmp(name,"freightDisplay")){
        face=NORTH;tile=FT_BRIDGE+s.span;
    }else if(!strcmp(name,"manifestDisplay")){
        face=WEST;tile=FT_SCAN+4*s.cleared+(s.tick/6)%4;
    }else if(!strcmp(name,"transmitterDisplay")){
        face=SOUTH;tile=FT_RADIO+6*s.sent+(s.tick/5)%6;
    }else if(!strcmp(name,"seal0") || !strcmp(name,"seal1")){
        face=WEST;tile=FT_SEAL;h=27;
    }else if(!strcmp(name,"bolt0") || !strcmp(name,"bolt1")){
        face=SOUTH;tile=FT_BOLT+(name[4]=='1');h=12;
    }else return;
    freightUV(v+6*face,size,start+tile,h,0);
}
#endif
