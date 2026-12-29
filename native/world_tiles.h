#ifndef WORLD_TILES_H
#define WORLD_TILES_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Near textures have two descriptors; distant scenery can request either
   descriptor with its own UV adjustment. Keep extra copies of mixed tiles
   for the second pass, so filtering cannot turn a cutout into tinted glass. */
typedef struct {
    unsigned page,blend;
    const uint8_t *uv;
    unsigned split; /* optional non-STP/STP pair for an opaque group texture */
} WorldTile;
typedef struct {
    unsigned size,count,extra;
    WorldTile *tile;
} WorldTiles;

static unsigned worldWinding(unsigned block){
    return (block^(block<<1)^(block<<2))>>31;
}

static uint32_t worldPixel(unsigned c){
    if(!c)return 0;
    unsigned rgb=0xff000000u;
    for(int k=0;k<3;k++)rgb|=(((c>>(5*k))&31)*255/31)<<(8*k);
    return rgb;
}

/* Prepare before decoding the distant mesh, whose UVs need the final
   size. Its table has up to 128 entries, some using half-size pictures. */
static int worldTilesInit(WorldTiles *t,const uint8_t *table,unsigned count,unsigned farSlots){
    if(!count || count>4096 || farSlots>128)return 0;
    *t=(WorldTiles){1024,count,farSlots,calloc(count,sizeof *t->tile)};
    if(!t->tile)return 0;
    unsigned slots=count+farSlots;
    for(unsigned i=0;i<count;i++){
        WorldTile *tile=t->tile+i;
        memcpy(&tile->page,table+24*i,4);
        tile->uv=table+24*i+4;
        if(tile->page&0x30)tile->blend=slots++;
    }
    while(t->size<8192 && slots>(t->size/64)*(t->size/64))t->size*=2;
    return 1;
}
static unsigned worldSlot(const WorldTiles *t,unsigned i){
    unsigned row=t->size/64;
    return (i/row)*64*t->size+(i%row)*64;
}
static uint32_t *worldPixels(const WorldTiles *t,const uint8_t *vrj,size_t size,
                             const unsigned *extra,unsigned total){
    if(size<4 || total<t->count || total-t->count>t->extra ||
       (!extra && total!=t->count))return NULL;
    int stride=vrj[0]+256*vrj[1];
    if(stride<16 || size!=4+512u*stride || (total>t->count && stride<32))return NULL;
    uint32_t *rgba=calloc(t->size*t->size,sizeof *rgba);
    if(!rgba)return NULL;
    for(unsigned i=0;i<total;i++){
        int distant=i>=t->count;
        unsigned d=distant?extra[i-t->count]:2*i;
        if(d/2>=t->count){free(rgba);return NULL;}
        unsigned page;
        memcpy(&page,t->tile[0].uv-4+12*d,4);
        int left=((int)(page&15)-5)*256+((page>>15)&255),top=(page>>23)&255;
        const uint8_t *pal=vrj+4+2*(stride*((page>>6)&255)+16*(d&1));
        unsigned mix=distant?0:t->tile[i].blend;
        unsigned split=distant?0:t->tile[i].split;
        uint32_t colors[16],dest[16],pair[16],first=worldSlot(t,i),second=worldSlot(t,mix);
        for(int j=0;j<16;j++){
            unsigned c=pal[2*j]+256u*pal[2*j+1];
            colors[j]=worldPixel(c);
            dest[j]=mix && (c&0x8000)?second:first;
            if(split)pair[j]=worldSlot(t,split+(c>>15));
        }
        for(int y=0;y<64 && top+y<256;y++){
            const uint8_t *row=vrj+4+2*(top+y)*stride;
            for(int x=0;x<64;x++){
                int sx=left+x;
                if(sx<0 || sx>=4*stride)continue;
                int j=(row[sx/2]>>(4*(sx&1)))&15;
                rgba[dest[j]+y*t->size+x]=colors[j];
                if(split)rgba[pair[j]+y*t->size+x]=colors[j];
            }
        }
    }
    return rgba;
}
#endif
