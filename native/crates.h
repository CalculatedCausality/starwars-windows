#ifndef NATIVE_CRATES_H
#define NATIVE_CRATES_H
#include "game_data.h"

// Include after runtime.h. Layouts adapted from src/level.c
// (Copyright 2026 esp-cpp, MIT; see LICENSE).
typedef struct {u32 face; s32 corners[4];} NativeCrateShape;
typedef struct {u32 face; s32 thing; SVec corners[4]; s32 crate;} NativeCrateFace;
typedef struct {u32 face; s32 crate; SVec corners[4];} CrateLocalFace;
typedef struct {
    s32 used, number, slot, hidden, reserved10, flags, kind;
    SVec at, last, target; // Fall destination or offset from the supporting crate.
    s32 support, reserved38, carries, floor, landing[3], radius;
    Actor *actor;
    s32 faceCount;
    CrateLocalFace faces[5];
    NativeCrateShape *shape;
    SVec corner;
    s32 mover;
} NativeCrate;
SIZE(NativeCrateShape, 20);
SIZE(NativeCrateFace, 44);
SIZE(CrateLocalFace, 40);
AT(NativeCrate, radius, 0x50);
AT(NativeCrate, faces, 0x5c);
AT(NativeCrate, shape, 0x124);
SIZE(NativeCrate, 0x134);
SVec D_8007ABA4[8];
NativeCrateShape D_8007ABE4[5];
static Face crateMaterials[5];
static NativeCrate *crateSlots;
static NativeCrateFace *crateResults;

void nativeCrateStorage(void *slots,u32 count);
// Cached triangles still need this check at query time during a push.
s32 crateVisible(s32 index);
s32 initializeCratePool(void),updateCratePhysics(void);
void collectNearbyCrateFaces(NativeCrateFace *out,SVec *at);
s32 tryPushCrate(Body *who,s32 index,s32 unused,SVec *move);
void handlePlayerItemPickup(s32 what,Body *item);

static void freeCrates(void){
    nativeCrateStorage(NULL,0);
    D_8007AC48=0;
    free(crateResults);crateResults=NULL;
    free(crateSlots);crateSlots=NULL;
}

static void initCrates(Level *level){
    freeCrates();
    CHECK(level->spawnCount>=0 && (u32)level->spawnCount<=0x7fffffff/sizeof *crateSlots);
    unsigned capacity=level->spawnCount;
    crateSlots=calloc(capacity?capacity:1,sizeof *crateSlots);
    crateResults=calloc(5*capacity+1,sizeof *crateResults);
    CHECK(crateSlots && crateResults);
    nativeCrateStorage(crateSlots,capacity);
    initializeCratePool();

    // EU data is 44 bytes later. Only the flags word of each pointed-to
    // material is needed. Never expose disc addresses to native FACE_FLAGS.
    FILE *exe=openEUTables();
    CHECK(exe);
    table(exe,0x7abd0-0xf800,D_8007ABA4,sizeof D_8007ABA4);
    table(exe,0x7ac10-0xf800,D_8007ABE4,sizeof D_8007ABE4);
    for(int i=0;i<5;i++){
        NativeCrateShape *shape=&D_8007ABE4[i];
        for(int k=0;k<4;k++)CHECK((u32)shape->corners[k]<8);
        u32 address=shape->face&0xffffff;
        CHECK(address>=0x10000);
        table(exe,address-0xf800,&crateMaterials[i].flags,sizeof(u32));
        CHECK(crateMaterials[i].flags&FACE_CRATE);
        shape->face=(u32)&crateMaterials[i];
    }
    fclose(exe);
}

// Call for each search: a crate hides its own faces while testing a push.
// NULL selects all visible crates. Results last until the next search;
// face points at a stable Face and zero ends the list.
static const NativeCrateFace *crateFaces(SVec *at){
    static const NativeCrateFace empty={0};
    if(!D_8007AC48)return &empty;
    collectNearbyCrateFaces(crateResults,at);
    return crateResults;
}

// The normal body pass (8002AE50 -> 80043600) already handles pickups.
// For host-detected player contacts use the same item and actor notification.
static inline int pickupTouch(Body *item){
    if(!item || item->what<BODY_WALKS_END || item->what>=28 ||
       item->what==BODY_CRATE || (item->flags&BODY_TAKEN))return 0;
    handlePlayerItemPickup(item->what,item);
    return !!(item->flags&BODY_TAKEN);
}

#include "clones/crate_physics.h"
#endif
