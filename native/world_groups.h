#ifndef WORLD_GROUPS_H
#define WORLD_GROUPS_H

#include <stdint.h>

/* Original static terrain only. Pass NULL for custom maps or when the
   original initial state is unavailable. The recovered C declares these
   globals as extern; zero initialization is NOT an all-visible default.
   body.c: D_80080A9C, D_8007A0A0 and D_8007A0A8 respectively. */
typedef struct WorldGroups {
    uint8_t brightness[8];
    int8_t step[8];
    uint8_t bits;
} WorldGroups;

/* renderWorldAndReflections, once per original world frame before any
   passes. game_5D970.c cell_faces tags each static hit with the LOW byte
   of its block word (TAG(kind, face)). Carry it alongside the hit, never
   extract it from a host pointer. For a hanging player use the winning
   ledge's tag (game_57738.c D_80057734); the guard still tests the ground
   hit and its first material word. No camera coordinates are involved. */
static inline void worldGroupsTick(WorldGroups *g, int hasGround,
                                   uint32_t groundFlags, uint8_t selectedTag){
    if(!g)return;
    unsigned changed=0;
    if(hasGround && !(groundFlags&0x80080u)){
        changed=g->bits^selectedTag;
        g->bits=selectedTag;
    }
    for(unsigned i=0;i<8;i++){
        if((changed&(1u<<i)) && g->step[i]!=INT8_MIN)
            g->step[i]=(int8_t)-g->step[i]; /* -128 wraps back to itself */
        int next=g->brightness[i]+g->step[i];
        g->brightness[i]=(uint8_t)(next<0?0:next>255?255:next);
    }
}

/* hand1.c brightness / draw_face. what is the SECOND face word; blocks
   is the SECOND cell word, distinct from the individual block tag. */
static inline unsigned worldGroupBrightness(const WorldGroups *g,
                                             uint32_t what, uint32_t blocks){
    unsigned mask=what>>24;
    if(!g || !mask)return 256;
    if(mask==255)mask=blocks>>24;
    unsigned left=255;
    for(unsigned i=0;i<8;i++)
        if((mask&(1u<<i)) && g->brightness[i]<left)left=g->brightness[i];
    return (left+1)&0x1f0u;
}

/* Packet parameters, not a single alpha. Skip both passes if scale==0.
   mode uses world_tiles.h's numbering: 0 opaque, 1 average, 2 add,
   3 subtract (4 is GPU quarter-add). Mixing applies only to STP texels.
   A nonzero gray means first draw the previous frame at gray/128, then
   the face with its vertex RGB scaled by scale/256 (raw stays raw).
   As in hand1.c fade_polygon, the previous frame is not the current
   depth buffer. Preserve the source texture's STP even for opaque pages. */
typedef struct {
    unsigned scale,gray,mode;
} WorldGroupDraw;

static inline WorldGroupDraw worldGroupFace(const WorldGroups *g, uint32_t what,
                                            uint32_t blocks, uint32_t page){
    unsigned left=worldGroupBrightness(g,what,blocks);
    unsigned mode=(page>>4)&3u;
    if(!(what&0xfffu) || !left)return (WorldGroupDraw){0,0,0};
    if(left==256)return (WorldGroupDraw){256,0,mode};
    if(what&0x800000u){ /* FACE_CUTS: force CODE_MIXED only in the middle band */
        if(left<0x7f)return (WorldGroupDraw){0,0,0};
        if(left<0xbf && !mode)mode=1;
        return (WorldGroupDraw){256,0,mode};
    }
    if(mode)left>>=1;
    /* fade_polygon ORs 0x20 into the GPU page, retaining bit 6. */
    return (WorldGroupDraw){left,((left^255u)+28u)>>1,mode==3?4u:2u};
}

#endif
