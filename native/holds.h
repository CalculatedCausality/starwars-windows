#pragma once

// Collision polygons from game_5D970.c (cell_faces) and hand1.c (piece_faces).
// Copyright 2026 esp-cpp, MIT; see LICENSE. Only FACE_HOLD needs an intact
// perimeter. The two triangles used by the renderer share a diagonal that
// must never become a handhold.
typedef NativeCrateFace LedgeSurface;
typedef struct {
    LedgeSurface surface;
    s16 bounds[6];
    unsigned order;
} Hold;
static struct {
    Hold *items;
    unsigned count,capacity,fixed;
} holds;
static SVec narrow(Vec p);

static Hold *addHold(Face *kind,Vec a,Vec b,Vec c,Vec d){
    if(holds.count==holds.capacity){
        holds.capacity=holds.capacity?holds.capacity*2:32;
        CHECK(holds.capacity<=SIZE_MAX/sizeof(Hold));
        holds.items=realloc(holds.items,holds.capacity*sizeof(Hold));
        CHECK(holds.items);
    }
    Hold *h=holds.items+holds.count;
    h->order=holds.count++;
    h->surface=(LedgeSurface){(u32)kind,0,{narrow(a),narrow(b),narrow(c),narrow(d)},-1};
    return h;
}

static void blockHold(int x,int y,int z,u32 block,Face *kind,const Vec *points,const int *ids){
    if(!kind || (kind->flags&(0x80000000u|FACE_HOLD))!=FACE_HOLD)return;
    Vec a=points[ids[0]],b=points[ids[1]],c=points[ids[2]],d=points[ids[3]];
    // A triangle repeats its last corner, including in mirrored cells.
    Hold *h=worldWinding(block)?addHold(kind,a,b,d,c):addHold(kind,a,c,ids[2]==ids[3]?b:d,b);
    h->surface.corners[0].pad=block&255;
    // FACES_NEAR visits the source cell, even when a corner lies on its rim.
    h->bounds[0]=x;h->bounds[1]=x+255;
    h->bounds[2]=y;h->bounds[3]=y+255;
    h->bounds[4]=z;h->bounds[5]=z+255;
}

static int holdOrder(const void *left,const void *right){
    const Hold *a=left,*b=right;
    // cells() emits rows, columns and then heights. The search visits
    // heights first, preserving row, column and authored order on ties.
    if(a->bounds[4]!=b->bounds[4])return a->bounds[4]-b->bounds[4];
    return (int)a->order-(int)b->order;
}

static void moverHold(u32 data,Face *kind,const s16 *bounds,const Vec *points,const int *ids){
    // Hidden/cut corners and drawing-only faces are absent from the list.
    if((data&0xc1040000u) || !(kind->flags&FACE_HOLD))return;
    // The first two UVs are reversed for drawing. Collision uses n0..n3.
    Hold *h=addHold(kind,points[ids[1]],points[ids[0]],points[ids[2]],points[ids[3]]);
    memcpy(h->bounds,bounds,sizeof h->bounds);
}

typedef struct {
    int lowX,highX,lowY,highY,lowZ,highZ;
    unsigned next;
    const NativeCrateFace *crate;
} HoldSearch;

static HoldSearch nearbyHolds(SVec *a,const SVec *b,int margin){
    return (HoldSearch){
        min(a->x,b->x)-margin,max(a->x,b->x)+margin,
        min(a->y,b->y)-margin,max(a->y,b->y)+margin,
        min(a->z,b->z)-margin,max(a->z,b->z)+margin,0,crateFaces(a)
    };
}

static const LedgeSurface *nextHold(HoldSearch *search){
    // Equal-distance hits keep the first surface: cells, crates, movers.
    for(;;){
        if(search->next==holds.fixed){
            while(search->crate->face){
                const NativeCrateFace *c=search->crate++;
                if(((Face*)c->face)->flags&FACE_HOLD)return c;
            }
        }
        if(search->next==holds.count)return NULL;
        const Hold *h=holds.items+search->next++;
        const s16 *b=h->bounds;
        if(b[0]<=search->highX && b[1]>=search->lowX &&
           b[2]<=search->highY && b[3]>=search->lowY &&
           b[4]<=search->highZ && b[5]>=search->lowZ)return &h->surface;
    }
}
