#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", requestMasterMute);
#else
void setSpuMasterAndCdVolumes(s32 volume); /* (all of the sound as loud as it can be; it does not look at the volume) */
/* 0 and 1 are the same in the end: the sound is on */
void requestMasterMute(s32 off) {
    switch (off) {
    case 0:
        setSpuMasterAndCdVolumes(14592);
        break;
    case 1:
        setSpuMasterAndCdVolumes(0);
        break;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", loadLevelAssets);
#else
char* strcpy(char* to, const char* from);
s32 sprintf(char* to, const char* format, ...);
s32 readDiscFile(char* name, void* to, s32* size, s32 wait); /* reads a file */
void loadLevelTexturePages(char* name, u32* buffer);
void loadAnimatedTextureStrip(char* name, u16* buffer);
void uploadEffectTexturesAndInitFrames(void* picture, s32 x, s32 y); /* to VRAM */
void loadLevelSoundBank(s32 level, char* name, void* buffer); /* the sounds */
void initLevelCameraView(Level* level);
void relocateActorKinds(void);
void relocateLevelSpawns(void);
void relocateActorScripts(void);
void relocateDialogueText(void);
void relocateEffectTriggers(void);
void relocateLevelSoundIds(void);
void relocateLevelEmitters(void);
void relocateLevelSounds(void);
void relocateWorldSections(void);
extern char D_80099118[];  /* the level's name */
extern s32 D_80077ADC;     /* the level whose pictures are in VRAM */
extern u8 D_80077938;      /* there is a bar that shows how far it is: */
extern s32 D_80077B4C;     /* the part of it that the next file is, */
extern s32 D_80077B50;     /* and all before */
extern char D_8007E24C[];  /* vram\TPAGE1.BTP */
extern char D_8007E270[];  /* levels\%s.LVL */
extern char D_8007E290[];  /* vram\%s.VRM */
extern char D_8007E2B0[];  /* vram\%s.VRJ */
extern u8 D_800BBCE4[];    /* files go here; the level stays */
extern u8 D_801FF800[];    /* the end of what can be used (the stack is after it) */
extern u8* D_80088A1C[3];  /* the packets' two buffers, and the end */
extern s32 D_8009A9A8;     /* a buffer's size, */
extern s32 D_8009912C;     /* where its second part starts */
extern s32 D_800B6F94, D_80059AC4;
/* for each level */
typedef struct {
    /* 0x0 */ s16 unk0, unk2; /* -> D_800B6F94, D_80059AC4 */
    /* 0x4 */ s32 packets; /* the most a buffer gets */
    /* 0x8 */ s32 part;    /* how much of one is the first part, / 128 */
} LevelSetup; /* size = 0xC */
SIZE(LevelSetup, 0xC);
extern LevelSetup D_80077A58[];
/* what is an offset in the file becomes an address */
#define RELOCATE(P) ((P) = (void*)((u32)(P) + (u32)D_8009A9A0))
#define NEXT_PART(PART) (D_80077B50 += D_80077B4C, D_80077B4C = (PART))
/* a level: its pictures, sounds, and itself; the memory after it is for the packets */
void loadLevelAssets(char* name) {
    char path[256];
    s32 size = 0;
    s32 level = D_800B6AD4;
    s32 room, most;
    u8* end;
    strcpy(D_80099118, name);
    D_80077938 = 1;
    D_80077B4C = 12;
    D_80077B50 = 0;
    if (D_80077ADC != level) {
        loadLevelTexturePages(name, (u32*)D_800BBCE4);
    }
    readDiscFile(D_8007E24C, D_800BBCE4, &size, 1);
    uploadEffectTexturesAndInitFrames(D_800BBCE4, 512, 256);
    size = 0;
    NEXT_PART(12);
    if (D_80077ADC != level) {
        loadAnimatedTextureStrip(name, (u16*)D_800BBCE4);
        D_80077ADC = level;
    }
    NEXT_PART(12);
    loadLevelSoundBank(level, name, D_800BBCE4);
    NEXT_PART(36);
    sprintf(path, D_8007E270, D_80099118);
    D_8009A9A0 = (Level*)D_800BBCE4;
    readDiscFile(path, D_800BBCE4, &size, 1);
    D_80077938 = 0;
    RELOCATE(D_8009A9A0->modelPoints);
    RELOCATE(D_8009A9A0->modelFaces);
    relocateActorKinds();
    relocateLevelSpawns();
    relocateActorScripts();
    relocateDialogueText();
    relocateLevelSoundIds();
    relocateLevelEmitters();
    relocateLevelSounds();
    relocateEffectTriggers();
    relocateWorldSections();
    size = (size + 3) & ~3;
    end = (u8*)D_8009A9A0 + size;
    D_80059AC4 = D_80077A58[level].unk2;
    D_800B6F94 = D_80077A58[level].unk0;
    room = (D_801FF800 - end) / 2;
    most = D_80077A58[level].packets;
    if (most < room) {
        room = most;
    }
    room &= ~3;
    D_8009A9A8 = room;
    D_80088A1C[0] = end;
    D_80088A1C[1] = end + room + 4;
    D_80088A1C[2] = D_80088A1C[1] + room;
    D_8009912C = (room * D_80077A58[level].part >> 9) * 4;
    initLevelCameraView(D_8009A9A0);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", loadLevelTexturePages);
#else
void* memcpy(void* to, const void* from, u32 n);
void DrawSync(s32 mode);               /* DrawSync */
void LoadImage(Rect* rect, void* data); /* LoadImage */
extern u32 D_80099130[][2]; /* where pictures are in VRAM (the hand-written code knows) */
/* a level's pictures: that table, and 64 x 256 words of VRAM at a time */
void loadLevelTexturePages(char* name, u32* buffer) {
    char path[256];
    Rect rect;
    s32 size = 0;
    s32 i, count;
    rect.x = 320;
    rect.y = 0;
    rect.w = 64;
    rect.h = 256;
    sprintf(path, D_8007E290, name);
    readDiscFile(path, buffer, &size, 1);
    size = *buffer++;
    memcpy(D_80099130, buffer, size);
    buffer += size >> 2;
    count = *buffer++;
    for (i = 0; i < count; i++) {
        rect.x = *(u16*)buffer++;
        rect.y = *(u16*)buffer++;
        LoadImage(&rect, buffer);
        buffer += 64 * 256 / 2;
        DrawSync(0);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", relocateActorKinds);
#else
/* what there is of an actor's kind, in the level's file */
typedef struct {
    /* 0x00 */ s32 unk0[14];
    /* 0x38 */ s16 unk38;
    /* 0x3A */ s16 animCount;
    /* 0x3C */ AnimSounds* anims;
    /* 0x40 */ Model model;
} ActorKind;
AT(ActorKind, anims, 0x3C);
AT(ActorKind, model, 0x40);
void relocateActorKinds(void) {
    s32 i, k;
    RELOCATE(D_8009A9A0->kinds);
    for (i = 0; i < D_8009A9A0->kindCount; i++) {
        ActorKind* kind;
        AnimSounds* sounds;
        RELOCATE(D_8009A9A0->kinds[i]);
        kind = D_8009A9A0->kinds[i];
        RELOCATE(kind->model.bones);
        RELOCATE(kind->model.parts);
        RELOCATE(kind->anims);
        sounds = kind->anims;
        for (k = 0; k < kind->animCount; k++) {
            RELOCATE(sounds[k].sounds);
            RELOCATE(sounds[k].anim);
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", relocateLevelSpawns);
#else
void relocateLevelSpawns(void) {
    s32 i;
    RELOCATE(D_8009A9A0->spawns);
    for (i = 0; i < D_8009A9A0->spawnCount; i++) {
        RELOCATE(D_8009A9A0->spawns[i]);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", relocateActorScripts);
#else
void relocateActorScripts(void) {
    s32 i;
    RELOCATE(D_8009A9A0->scripts);
    for (i = 0; i < D_8009A9A0->scriptCount; i++) {
        struct { s32 unk0; void* unk4; void* unk8; }* it;
        RELOCATE(D_8009A9A0->scripts[i]);
        it = D_8009A9A0->scripts[i];
        RELOCATE(it->unk8);
        if (it->unk4 != NULL) {
            RELOCATE(it->unk4);
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", relocateDialogueText);
#else
void relocateDialogueText(void) {
    RELOCATE(D_8009A9A0->dialogueIndex);
    RELOCATE(D_8009A9A0->dialogueText);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", relocateEffectTriggers);
#else
void relocateEffectTriggers(void) {
    RELOCATE(D_8009A9A0->triggers);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", relocateLevelSoundIds);
#else
void relocateLevelSoundIds(void) {
    RELOCATE(D_8009A9A0->soundIds);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", relocateLevelEmitters);
#else
void relocateLevelEmitters(void) {
    RELOCATE(D_8009A9A0->emitters);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", relocateLevelSounds);
#else
void relocateLevelSounds(void) {
    RELOCATE(D_8009A9A0->sounds);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", loadAnimatedTextureStrip);
#else
/* the level's pictures that change: as high as VRAM's upper half, from its column 320 on */
void loadAnimatedTextureStrip(char* name, u16* buffer) {
    char path[256];
    Rect rect;
    s32 size = 0;
    sprintf(path, D_8007E2B0, D_80099118);
    readDiscFile(path, buffer, &size, 1);
    rect.x = 320;
    rect.y = 0;
    rect.w = buffer[0];
    rect.h = 256;
    LoadImage(&rect, buffer + 2);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", relocateWorldSections);
#else
/* the world, which hand-written code draws and walks on: the places of its parts, from the header's end */
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ u8 unk4, unk5[3];
    /* 0x08 */ s32 unk8, unkC, unk10, unk14, unk18;
} World; /* size = 0x1C */
SIZE(World, 0x1C);
extern s32 D_8009A9AC;
extern u8 *D_8009A998, *D_8009A990, *D_8009A994, *D_80099128, *D_8009A99C, *D_8009A9A4;
void relocateWorldSections(void) {
    World* world;
    u8* parts;
    RELOCATE(D_8009A9A0->world);
    world = D_8009A9A0->world;
    parts = (u8*)(world + 1);
    D_8009A998 = parts;
    D_8009A9AC = world->unk4;
    D_8009A990 = parts + world->unk8;
    D_8009A994 = parts + world->unkC;
    D_80099128 = parts + world->unk10;
    D_8009A99C = parts + world->unk14;
    D_8009A9A4 = parts + world->unk18;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/load", fadeOutCurrentMusic);
#else
extern struct {
    /* 0x00 */ s32 state; /* 4: fades out */
    /* 0x04 */ s32 unk4[6];
} D_8009A9C0[2]; /* the music's two streams (music.c) */
extern s32 D_80077AE4, D_80077AF8, D_80077B14;
/* the music fades out, and there is no other */
void fadeOutCurrentMusic(void) {
    D_80077AE4 = 1;
    D_80077B14 &= ~1;
    D_8009A9C0[D_80077AF8].state |= 4;
}
#endif
