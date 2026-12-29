#ifndef WORLD_LIGHT_H
#define WORLD_LIGHT_H
#include <stddef.h>

/* Static draw_blocks colors. Lengths are bytes, layer is relative to CELL_BOTTOM.
 * Slots 1..8 follow viewer.c's local points. For each extra point w, copy
 * out[w >> 27] = out[1 + (w & 7)]. Raw textures (page & 0x4000) use white
 * at face emission instead. Invalid references fall back to white. */
static void worldColors(unsigned out[32], const unsigned char *world, size_t worldLen,
                        const unsigned char *lights, size_t lightLen,
                        unsigned a, unsigned b, int layer){
    unsigned key=a&0x3ffff;
    const unsigned char *indices=NULL;
    if(key>=128){
        size_t first=key-128;
        if(layer>=0 && first<worldLen/4 && (size_t)layer<worldLen/4-first-1)
            indices=world+4*(first+layer);
        /* Bit 31 denotes a runtime pointer, never a static palette word. */
        if(!indices || ((indices[3]|indices[7])&128)){
            for(int i=1;i<=8;i++)out[i]=0xffffffffu;
            return;
        }
    }
    for(unsigned i=0;i<8;i++){
        unsigned index=indices?indices[i]:key;
        unsigned local=(b&0x20000000u)?((i&4)|((i&1)<<1)|((i&2)>>1)):i;
        local^=b>>30;
        unsigned rgba=0xffffffffu;
        if(index<lightLen/4){
            const unsigned char *rgb=lights+4*index;
            rgba=0xff000000u;
            for(unsigned k=0;k<3;k++)
                rgba|=(rgb[k]>=128?255u:2u*rgb[k])<<(8*k);
        }
        out[1+local]=rgba;
    }
}
#endif
