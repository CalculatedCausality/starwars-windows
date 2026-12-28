#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"
#include "video.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/video", clearFrameCounters);
#else
extern s32 D_800BBCBC[10]; /* counters; [0]: a demo's frames */
void clearFrameCounters(void) {
    fillMemoryBytes(D_800BBCBC, 0, sizeof(D_800BBCBC));
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/video", countVerticalBlank);
#else
extern s32 D_800B778C; /* vertical blanks */
/* each vertical blank (an interrupt) */
void countVerticalBlank(void) {
    D_800B778C++;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/video", initFrameTiming);
#else
void EnterCriticalSection(void);
void ExitCriticalSection(void);
s32 VSync(s32 mode); /* -1: how many there were, 0: waits for one */
void SetRCnt(u32 counter, s32 target, s32 mode); /* SetRCnt */
void StartRCnt(u32 counter);                       /* StartRCnt */
void VSyncCallback(void* function);                    /* VSyncCallback */
#define RCNT_HBLANK 0xF2000001
void initFrameTiming(void) {
    EnterCriticalSection();
    SetRCnt(RCNT_HBLANK, 0xFFFF, 0x2000);
    StartRCnt(RCNT_HBLANK);
    VSync(-1);
    VSyncCallback(FN(countVerticalBlank));
    ExitCriticalSection();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/video", presentFrameAndSwapBuffers);
#else
void DrawSync(s32 mode);                    /* DrawSync */
void ClearOTagR(u32* list, s32 n);            /* ClearOTagR */
void DrawOTag(u32* list);                   /* DrawOTag */
void PutDrawEnv(DrawEnv* env);                /* PutDrawEnv */
void PutDispEnv(DispEnv* env);                /* PutDispEnv */
void SetDefDrawEnv(DrawEnv* env, s32 x, s32 y, s32 w, s32 h); /* SetDefDrawEnv */
void SetDefDispEnv(DispEnv* env, s32 x, s32 y, s32 w, s32 h); /* SetDefDispEnv */
s32 drawOutlinedText(s32 font, s32 x, s32 y, u8* text, s32 color, s32 unused);
#define DEPTHS 1038
extern u32 D_80086824[2][DEPTHS]; /* the two frames' lists, */
extern u8* D_80088A1C[3];         /* packets, */
extern DispEnv D_80088898[2];     /* and places in VRAM */
extern DrawEnv D_800888C0[2];
extern s32 D_80077928;            /* which one is drawn into */
extern s32 D_8009A9A8;            /* the size of a buffer of packets */
extern u8 D_80057248[4];          /* the background's color */
extern s32 D_80088978;            /* how long the last frame took, in vertical blanks */
extern s32 D_80077918;            /* when it was shown, */
extern s32 D_80077914;            /* how long the next one is to be, */
extern s32 D_80077920;            /* and this one */
extern s32 D_8007791C;            /* so long it has been fast enough */
extern s16 D_80088A34;            /* half of the picture's height: 120, or 90 with bars, */
extern s16 D_80088A30;            /* that of the environments, */
extern s16 D_8007792C;            /* and the frames until they are changed */
extern s16 D_8008897C;            /* 1: the picture gets brighter, -1: darker */
extern s16 D_80088A0C;            /* 0: black, 32: as it is */
extern s16 D_80088A10;
extern s32 D_8007788C;            /* a demo plays */
extern u8 D_8007E218[];           /* "press start" */
typedef struct {
    /* 0x00 */ u32 tag;
    /* 0x04 */ u32 mode;
    /* 0x08 */ u32 boxTag;
    /* 0x0C */ u8 r, g, b, code;
    /* 0x10 */ s16 x0, y0, x1, y1, x2, y2, x3, y3;
} Shade; /* size = 0x20 */
SIZE(Shade, 0x20);
/* the frame that is ready is shown, and drawing of the next one starts */
void presentFrameAndSwapBuffers(void) {
    s32 change = 0;
    s32 now, took, late;
    DrawSync(0);
    now = VSync(-1);
    took = now - D_80077918;
    late = took - D_80077920 + 1;
    if (took != D_80088978 && late != -2) {
        D_8007791C = 0;
    }
    D_80088978 = took;
    while (took < D_80077920) {
        WAITS();
        now = VSync(-1);
        took = now - D_80077918;
    }
    /* a frame gets one more vertical blank (up to 4) when it was late, one less (2) after some time without that */
    if (late > 0 && D_80077914 < 4 && D_80077914 == D_80077920) {
        change = 1;
    } else if (late < 0 && D_80077914 >= 3 && D_80077914 == D_80077920 && D_8007791C > 80) {
        change = -1;
    }
    D_80077918 = now;
    D_80077920 = D_80077914;
    D_80077914 += change;
    D_8007791C += took;

    if (D_80088A34 != D_80088A30 || D_8007792C != 0) {
        if (D_8007792C == 0) {
            D_80088A30 = D_80088A34;
            D_8007792C = 3;
        }
        if (D_8007792C < 3) {
            DispEnv* env = &D_80088898[D_80077928];
            SetDefDispEnv(env, 0, (1 - D_80077928) * 256 - (D_80088A34 - 120), 320, D_80088A34 * 2);
            env->screen.h = D_80088A34 * 2;
            env->screen.y = 120 - D_80088A34;
        }
        D_8007792C--;
    }
    D_80077928 = (D_80077928 + 1) % 2;
    D_800888C0[D_80077928].r = D_80057248[0];
    D_800888C0[D_80077928].g = D_80057248[1];
    D_800888C0[D_80077928].b = D_80057248[2];
    PutDispEnv(&D_80088898[D_80077928]);
    PutDrawEnv(&D_800888C0[D_80077928]);
    DrawOTag(&D_80088A14[DEPTHS - 1]);
    D_80088A14 = ADDR24(D_80086824[D_80077928]);
    ClearOTagR(D_80088A14, DEPTHS);
    D_80088A08 = ADDR24(D_80088A1C[D_80077928]);
    D_80088A2C = D_80088A08 + D_8009A9A8;

    if (D_8008897C != 0) {
        if (D_80088A0C == (D_8008897C > 0 ? 32 : 0)) {
            if (++D_80088A10 >= 3) {
                D_8008897C = 0;
            }
        } else {
            D_80088A0C += D_8008897C > 0 ? 2 : -2;
        }
    }
    if (D_80088A0C != 32) {
        /* a box over it all, whose color is taken away from what is there */
        Shade* p = (Shade*)D_80088A08;
        D_80088A08 += sizeof(Shade);
        p->boxTag = 5 << 24;
        p->code = 0x2A;
        p->x0 = p->x2 = -160;
        p->x1 = p->x3 = 160;
        p->y0 = p->y1 = -120;
        p->y2 = p->y3 = 120;
        p->r = p->g = p->b = ~(D_80088A0C * 8);
        AddPrim(D_80088A14, &p->boxTag);
        p->mode = 0xE1000240;
        p->tag = TAG(1, D_80088A14[0]);
        D_80088A14[0] = TAG(0, p);
    }
    if (D_8007788C != 0) {
        D_800BBCBC[0]++;
        if (!(D_800BBCBC[0] >> 4 & 1)) {
            drawOutlinedText(60, -40, -6, D_8007E218, 20, 0);
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/video", updateDisplayEnableDelay);
#else
s32 SetDispMask(s32 on); /* SetDispMask */
extern s32 D_80088A18;
/* the screen is on again after so many frames */
void updateDisplayEnableDelay(void) {
    if (D_80088A18 != 0 && --D_80088A18 == 0) {
        SetDispMask(1);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/video", initFrameBuffers);
#else
void ClearImage(Rect* rect, s32 r, s32 g, s32 b); /* ClearImage */
void SetGeomOffset(s32 x, s32 y);
void SetGeomScreen(s32 distance);
/* black, and two empty frames */
void initFrameBuffers(s32 width, s32 height, s32 clears, s32 unused) {
    Rect all;
    D_80088A34 = 120;
    D_80088A30 = 120;
    D_80088A08 = ADDR24(D_80088A1C[D_80077928]);
    ClearOTagR(D_80086824[0], DEPTHS);
    ClearOTagR(D_80086824[1], DEPTHS);
    D_80088A14 = ADDR24(D_80086824[0]);
    D_80077928 = 0;
    all.x = 0;
    all.y = 0;
    all.w = 320;
    all.h = 512;
    ClearImage(&all, 0, 0, 0);
    DrawSync(0);
    VSync(0);
    SetDispMask(0);
    SetGeomOffset(0, 0);
    SetGeomScreen(256);
    SetDefDrawEnv(&D_800888C0[0], 0, 0, 320, 240);
    SetDefDrawEnv(&D_800888C0[1], 0, 256, 320, 240);
    SetDefDispEnv(&D_80088898[0], 0, 256, 320, 240);
    SetDefDispEnv(&D_80088898[1], 0, 0, 320, 240);
    D_800888C0[0].clears = D_800888C0[1].clears = clears;
    D_800888C0[0].dither = D_800888C0[1].dither = 1;
    D_800888C0[0].r = D_800888C0[1].r = 0;
    D_800888C0[0].g = D_800888C0[1].g = 0;
    D_800888C0[0].b = D_800888C0[1].b = 0;
    D_80088898[0].screen.y = D_80088898[1].screen.y = 0;
    D_80088898[0].screen.h = D_80088898[1].screen.h = 240;
    D_80088A18 = 2;
    D_800888C0[0].x += 160;
    D_800888C0[0].y += 120;
    D_800888C0[1].x += 160;
    D_800888C0[1].y += 120;
    D_80077918 = VSync(-1);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/video", setCinematicLetterbox);
#else
void setStatusBarsVisible(s32 on);
/* bars over and under the picture (scenes) */
void setCinematicLetterbox(s32 bars) {
    if (bars) {
        D_80088A34 = 90;
        setStatusBarsVisible(0);
    } else {
        D_80088A34 = 120;
        setStatusBarsVisible(1);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/video", findDiscFileByName);
#else
u32 strlen(const char* text);
/* the entry of a file, by what is after the last \ of its name; NULL: there is none */
FileEntry* findDiscFileByName(char* path) {
    s32 length = strlen(path);
    char* name;
    char* at;
    s32 i, k;
    while (path[length - 1] != '\\' && length > 0) {
        length--;
    }
    name = path + length;
    at = name;
    for (i = 0; i < NUM_FILES && *at != 0; i++) {
        at = name;
        if (g_FileTable[i].name[0] == *name) {
            k = 0;
            while (*at != 0) {
                k++;
                at = name + k;
                if (g_FileTable[i].name[k] != *at) {
                    break;
                }
            }
        }
    }
    return *at != 0 ? NULL : &g_FileTable[i - 1];
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/video", readDiscFile);
#else
s32 DsPosToInt(CdlLOC* pos);                                /* DsPosToInt, */
void DsRead(CdlLOC* pos, s32 sectors, void* to, s32 mode); /* DsRead, */
s32 DsReadSync(u8* result);                                 /* DsReadSync: the sectors left, -1: again */
void resetFileLoadProgress(s32 sectors, s32 pos);                      /* a bar that shows how far it is */
void updateFileLoadProgress(s32 left);
void gameExit(s32 result);                                /* exit */
extern s32 D_80088A38;
extern u8 D_80077938; /* there is such a bar */
extern s32 D_80077930;
/* Reads a file, or as much of it as *size says; 0: there is none of that name. wait: it is there when this is over */
s32 readDiscFile(char* name, void* to, s32* size, s32 wait) {
    u8 result[8];
    s32 bytes, left;
    FileEntry* file = findDiscFileByName(name);
    if (file == NULL) {
        return 0;
    }
    if (*(s32*)OR_RAM(size) != 0 && size != NULL) {
        bytes = *size;
    } else {
        bytes = file->size;
        if (size != NULL) {
            *size = bytes;
        }
    }
    if (to == NULL) {
        gameExit(0);
    }
    D_80088A38 = (bytes + 2047) / 2048;
    if (D_80077938) {
        resetFileLoadProgress(D_80088A38, DsPosToInt(&file->pos));
    }
    DsRead(&file->pos, D_80088A38, to, 0x80);
    if (wait) {
        do {
            WAITS();
            left = DsReadSync(result);
            if (left != -1 && D_80077938) {
                updateFileLoadProgress(left);
            }
        } while (left != 0);
    } else {
        D_80077930 = 1;
    }
    return 1;
}
#endif
