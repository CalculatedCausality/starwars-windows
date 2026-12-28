#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"
#include "music.h"
#include "text.h"
#include "menu.h"
#include "card.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", runMoviePlayerOverlay);
#else
/* The menus. The title's and the ones in a level are pages, one at a time, each drawn and worked by a function of its own
 * (updateActiveMenuPage calls it each frame). */
extern s32 D_8008640C;             /* those that do not count until they are let go */
void queueMenuRectangle(s32 x, s32 y, s32 w, s32 h, s32 color, s32 seeThrough);
void drawCrossButtonPrompt(s32 text, s32 x, s32 y); /* what a button does, and its picture: Cross, */
void drawTriangleButtonPrompt(s32 text, s32 x, s32 y); /* Triangle */
void drawGameTitleLogo(s32 x, s32 y);           /* the picture behind the pages */
void drawNineSliceMenuFrame(s32 x, s32 y, s32 width, s32 height, s32 piece, s32 color); /* a frame */
extern DispEnv D_800B3CF0[2]; /* kept while a movie plays */
extern DrawEnv D_800B3C38[2];
/* what the movie player gets */
typedef struct {
    /* 0x0 */ u16 unk0[7];
    /* 0xE */ u16 unkE;
} MovieDef; /* size = 0x10 */
typedef struct {
    /* 0x00 */ s32 unk0, unk4;
    /* 0x08 */ s32 movie;
    /* 0x0C */ s32 unkC, unk10;
    /* 0x14 */ StreamEntry* files;
    /* 0x18 */ s32 unk18[2];
    /* 0x20 */ MovieDef* defs;
    /* 0x24 */ s32 unk24[2];
    /* 0x2C */ s32 unk2C;
} MovieCall;
AT(MovieCall, files, 0x14);
AT(MovieCall, unk2C, 0x2C);
extern MovieDef D_8007868C[];
extern u32 D_80160000[50000]; /* it is loaded here */
extern char D_8007E2F8[];     /* fmv\obj\FMV.CPE */
extern s32 D_80077ADC;        /* the level whose pictures are in VRAM */
extern s32 D_80077B58;        /* the menus' are */
void suspendGameLibrariesForMovie(void);
void restoreGameLibrariesAfterMovie(void);
s32 readDiscFile(char* name, void* to, s32* size, s32 wait);
s32 locateMoviePlayerEntry(u32* program, u32** what);
void runMoviePlayerProgram(s32 program); /* calls it (it may use all registers) */
void SetDispMask(s32 on);      /* SetDispMask */
void loadFrontEndGraphics(void);        /* loads the menus' pictures */
void stopAndResetAudioStreams(void);        /* the music ends */
s32 VSync(s32 mode);
/* A movie plays (-1: none, only what is read from the disc ends). The player is a program of its own that takes the
 * level's place; what it is to play is where the program itself says (or in the scratchpad, if it does not: it does). */
void runMoviePlayerOverlay(s32 movie) {
    MovieCall* call = SCRATCH(0);
    s32 size = 0;
    s32 program;
    s32 i;
    D_80077ADC = -1;
    D_80077B58 = 0;
    for (i = 0; i < 2; i++) {
        D_800B3C38[i] = D_800888C0[i];
    }
    for (i = 0; i < 2; i++) {
        D_800B3CF0[i] = D_80088898[i];
    }
    stopAndResetAudioStreams();
    if (movie == -1) {
        return;
    }
    VSync(0);
    SetDispMask(0);
    for (i = 0; i < 50000; i++) {
        D_80160000[i] = 0;
    }
    readDiscFile(D_8007E2F8, D_80160000, &size, 1);
    program = locateMoviePlayerEntry(D_80160000, (u32**)&call);
    suspendGameLibrariesForMovie();
    call->movie = movie;
    if (movie == 2) {
        call->unk0 = 3;
        call->unkC = 0;
        call->unk10 = 3;
    } else {
        call->unk0 = 1;
    }
    call->unk2C = 224;
    call->files = g_MovieTable;
    call->unk24[1] = 0;
    call->defs = D_8007868C;
    runMoviePlayerProgram(program);
    restoreGameLibrariesAfterMovie();
    for (i = 0; i < 2; i++) {
        D_800888C0[i] = D_800B3C38[i];
    }
    for (i = 0; i < 2; i++) {
        D_80088898[i] = D_800B3CF0[i];
    }
    loadFrontEndGraphics();
    D_8008640C = 0xFFFF;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", playLevelIntroMovie);
#else
extern s8 D_80077C7C[]; /* which one; -1: none */
/* the movie before a level */
void playLevelIntroMovie(s32 level) {
    runMoviePlayerOverlay(D_80077C7C[level]);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", suspendGameLibrariesForMovie);
#else
typedef struct {
    u8 leftToLeft, leftToRight, rightToRight, rightToLeft;
} CdVolume; /* (CdlATV) */
s32 CdMix(CdVolume* volume);
void requestMasterMute(s32 off);
void stopAllSpuVoices(void);
void PadStopCom(void); /* PadStopCom */
void EnterCriticalSection(void);
void ExitCriticalSection(void);
void StopCallback(void); /* StopCallback */
void DsSyncCallback(void* f); /* (it is DsReadyCallback) */
void VSyncCallback(void* f);  /* VSyncCallback */
void DsClose(void); /* DsClose */
void SpuQuit(void);
/* The libraries let go of all the movie player will use, */
void suspendGameLibrariesForMovie(void) {
    CdVolume volume;
    volume.leftToLeft = 0;
    volume.leftToRight = 0;
    volume.rightToRight = 0;
    volume.rightToLeft = 0;
    CdMix(&volume);
    requestMasterMute(1);
    stopAllSpuVoices();
    PadStopCom();
    EnterCriticalSection();
    StopCallback();
    DsSyncCallback(NULL);
    VSyncCallback(NULL);
    DsClose();
    SpuQuit();
    ExitCriticalSection();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", restoreGameLibrariesAfterMovie);
#else
void ResetCallback(void); /* ResetCallback */
void initMemoryCardLibrary(void);
void initControllers(void);
void ResetGraph(s32 mode);  /* ResetGraph */
void SetGraphDebug(s32 level); /* SetGraphDebug */
void InitGeom(void);
void SpuInit(void); /* SpuInit */
void DsInit(void); /* DsInit */
void initFrameTiming(void);
void initFrameBuffers(s32 width, s32 height, s32 clears, s32 unused);
void initAudioStreaming(void);
/* and take it back */
void restoreGameLibrariesAfterMovie(void) {
    ResetCallback();
    initMemoryCardLibrary();
    initControllers();
    EnterCriticalSection();
    ResetGraph(3);
    SetGraphDebug(0);
    InitGeom();
    SpuInit();
    DsInit();
    initDiscAudioReader(0);
    initFrameTiming();
    initFrameBuffers(320, 256, 1, 1);
    ExitCriticalSection();
    initAudioStreaming();
    D_800888C0[0].r = 0;
    D_800888C0[0].g = 0;
    D_800888C0[0].b = 0;
    D_800888C0[1].r = 0;
    D_800888C0[1].g = 0;
    D_800888C0[1].b = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawTitleCopyright);
#else
/* the copyright, at the title's foot */
void drawTitleCopyright(void) {
    menu.blend = 2;
    drawMenuTextLine(6);
    drawMenuTextLine(7);
    drawMenuTextLine(8);
    menu.blend = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawTitleMenuChoices);
#else
/* the title's lines (the first ones of D_800783F8), and the page each leads to */
typedef struct {
    u8 page, line;
} TitleLine;
extern TitleLine D_8007856C[4];
extern u16 D_80078574; /* how many */
s32 getCenteredMenuTextX(s32 x, s32 font, u8* text);
/* the title's menu, with a bar around the line chosen */
void drawTitleMenuChoices(void) {
    u32 count = D_80078574;
    s32 y = 0;
    u32 i;
    for (i = 0; i < count; i++) {
        TextLine* line = &D_800783F8[i];
        u8* text = D_80078018[line->text];
        s32 color = line->color;
        if (i == menu.titleChoice && menu.slide == 0) {
            color = 17;
        }
        drawOutlinedText(line->font, getCenteredMenuTextX(160, 60, text), line->y, text, color, line->unk3);
    }
    if (menu.state < 3) {
        y = D_800783F8[menu.titleChoice].y - 22;
    }
    if (y != 0) {
        menu.blend = 2;
        drawGlyphRegion(7, 94, y + menu.slide + 6, 132, 18, 10, 0, 0);
        menu.blend = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawCardSpaceWarning);
#else
void manageTitleBackdrop(s32 what); /* the title's picture: 0: from the disc to VRAM, 1: as background, 2: drawn */
/* what the title says before anything else, if there is no room on the card */
void drawCardSpaceWarning(void) {
    s32 i;
    if (D_800B3F74.state & CARD_NOT_FORMATTED) {
        drawTextLines(60, 40, 100, D_80078018[TEXT_UNFORMATTED_1], 28);
    } else {
        for (i = 0; i < 3; i++) {
            drawTextLines(60, 40, 100 + i * 18, D_80078018[TEXT_NO_CARD_1 + i], 28);
        }
    }
    drawCrossButtonPrompt(111, 260, 168);
    drawNineSliceMenuFrame(30, 76, 260, 100, 0x4000, 15);
    drawTitleCopyright();
    for (i = 0; i < 2; i++) {
        queueMenuRectangle(0, 0, 320, 240, 21, 1);
    }
    manageTitleBackdrop(1);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", updateCardWarningPage);
#else
extern u8 D_80077B54; /* the title: 0: the card is not known yet, 1: that is over, 2: the music plays */
void popMenuHistory(void);
/* PAGE_CARD */
void updateCardWarningPage(void) {
    menu.idle = 0;
    drawCardSpaceWarning();
    if (D_80086368 & (BUTTON_START | BUTTON_CROSS)) {
        D_80077B54 = 1;
        popMenuHistory();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", playTitleLogoMovie);
#else
extern u8 D_80077B5C;  /* it has been seen */
extern u16 D_800B3D1C[256]; /* the picture's colors */
void controlMemoryCardService(s32 what);
s32 LoadClut(u16* clut, s32 x, s32 y); /* LoadClut2 */
void DrawSync(s32 mode);               /* DrawSync */
/* the logo's movie, once */
void playTitleLogoMovie(s32 again) {
    if (D_80077B5C != 0 && !again) {
        return;
    }
    D_80077B5C = 1;
    VSync(0);
    controlMemoryCardService(0);
    runMoviePlayerOverlay(2);
    controlMemoryCardService(1);
    menu.clut = LoadClut(D_800B3D1C, 320, 511);
    DrawSync(0);
    VSync(0);
    manageTitleBackdrop(0);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", updateTitleMenuPage);
#else
extern u8 D_80077B6A;
extern u32 D_80077B8C; /* the secret buttons have been found (stream.c) */
void checkSecretMenuButtonSequence(u32 buttons);
void pushMenuHistory(s32 page);
void playMenuSound(s32 sound, s32 volume); /* a sound: 0: back, 1: moved, 2: chosen */
void initLoadGameList(s32 unused, s32 seek);
void applyMusicOption(s32 title); /* music, if it is on */
/* PAGE_TITLE */
void updateTitleMenuPage(void) {
    s32 buttons = D_80086368;
    s32 count;
    D_80077B6A = 0;
    menu.idle++;
    if (buttons != 0) {
        menu.idle = 0;
        if (D_8007856C[menu.titleChoice].page == PAGE_OPTIONS) {
            checkSecretMenuButtonSequence(buttons);
        }
    }
    buttons &= BUTTON_START | BUTTON_CROSS;
    count = D_80078574;
    if (menu.deaf != 0) {
        buttons = 0;
    }
    if (D_80077B54 == 0) {
        s32 state;
        if (!menu.titleSeen) {
            menu.titleSeen = 1;
            playTitleLogoMovie(0);
            D_8007868C[0].unkE = 1;
            D_8007868C[2].unkE = 1;
            D_8007868C[3].unkE = 1;
        }
        menu.idle = 0;
        state = D_800B3F74.state;
        if (state & CARD_BAD) {
            D_80077B54 = 1;
        }
        if (state == CARD_OK && D_800B3F74.free != 0) {
            D_80077B54 = 1;
        }
        if (!(state & (CARD_NONE | CARD_NOT_FORMATTED))) {
            if (!(state & CARD_OK)) {
                return;
            }
            if (D_800B3F74.free != 0 || D_800B3F74.count != 1) {
                D_80077B54 = 1;
                return;
            }
        }
        pushMenuHistory(PAGE_TITLE);
        menu.page = PAGE_CARD;
        return;
    }
    if (D_80077B54 == 1) {
        applyMusicOption(1);
        D_80077B54 = 2;
    }
    drawTitleMenuChoices();
    if (menu.slide == 0) {
        if (D_80086368 & BUTTON_UP) {
            if (menu.titleChoice != 0) {
                menu.titleChoice--;
                menu.slide = 18;
            } else {
                menu.titleChoice = count - 1;
            }
            playMenuSound(1, D_80077B3C);
        }
        if (D_80086368 & BUTTON_DOWN) {
            if (++menu.titleChoice == count) {
                menu.titleChoice = 0;
            } else {
                menu.slide = -18;
            }
            playMenuSound(1, D_80077B3C);
        }
    }
    if (menu.slide < 0) {
        menu.slide += 2;
    } else if (menu.slide > 0) {
        menu.slide -= 2;
    } else if (buttons != 0) {
        s32 page = D_8007856C[menu.titleChoice].page;
        menu.testLine = 0;
        menu.page = page;
        menu.unk26 = page;
        switch (page) {
        case PAGE_TITLE: /* (a new game) */
            menu.leave = 1;
            break;
        case PAGE_SAVES:
            pushMenuHistory(PAGE_TITLE);
            initLoadGameList(1, 0);
            break;
        case PAGE_OPTIONS:
            pushMenuHistory(PAGE_TITLE);
            break;
        }
        playMenuSound(2, D_80077B3C);
    }
    if (menu.leave == 0 && D_80077B8C != 0 && (D_80086408 & BUTTON_SELECT) && (D_80086368 & BUTTON_TRIANGLE) &&
        (D_80086408 & BUTTON_L1)) {
        menu.unk26 = PAGE_TEST;
        menu.page = PAGE_TEST;
        menu.testLine = 0;
        menu.state = 0;
    }
    drawTitleCopyright();
    manageTitleBackdrop(1);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawHorizontalMenuBorder);
#else
/* A box's edge is made of pieces of 6 x 6 pixels, four kinds for each side in turn: */
extern u16 D_80077C88[2][2]; /* the corners: left, right: upper, lower; */
extern u16 D_80077C90[2][4]; /* the upper edge, the lower one, */
extern u16 D_80077CA0[2][4]; /* the left one, the right one */
extern s32 D_800B3BBC, D_800B3BC4; /* the next one's kind, up and down, across, */
extern s32 D_800B3BC0;             /* and the one's after it: so much further */
/* the upper edge, or the lower one (inside of y) */
void drawHorizontalMenuBorder(s32 x, u32 y, u32 width, s32 lower, s32 color) {
    s32 side = 0;
    u32 at;
    if (lower) {
        side = 1;
        if (y >= 6) {
            y -= 6;
        }
    }
    for (at = 6; at < width - 6; at += 6) {
        drawTintedGlyph(D_80077C90[side][D_800B3BC4], x + at, y, color, 0, 0);
        D_800B3BC4 = (D_800B3BC4 + D_800B3BC0) & 3;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawVerticalMenuBorder);
#else
/* the left one, or the right one (inside of x), with its corners */
void drawVerticalMenuBorder(u32 x, s32 y, u32 height, s32 right, s32 color) {
    s32 side = 0;
    u32 at, next;
    if (right) {
        side = 1;
        if (x >= 6) {
            x -= 6;
        }
    }
    for (at = 0; at < height; at = next) {
        s32 piece = D_80077CA0[side][D_800B3BBC];
        next = at + 6;
        if (at == 0) {
            piece = D_80077C88[side][0];
        }
        if (next >= height) {
            piece = D_80077C88[side][1];
        }
        drawTintedGlyph(piece, x, y + at, color, 0, 0);
        D_800B3BBC = (D_800B3BBC + D_800B3BC0) & 3;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawMenuBoxOutline);
#else
void drawMenuBoxOutline(s32 unused, s32 x, s32 y, s32 width, s32 height, s32 color) {
    D_800B3BC0 = 19;
    D_800B3BC4 = 0;
    D_800B3BBC = 0;
    drawHorizontalMenuBorder(x, y, width, 0, color);
    drawHorizontalMenuBorder(x, y + height, width, 1, color);
    drawVerticalMenuBorder(x, y, height, 0, color);
    drawVerticalMenuBorder(x + width, y, height, 1, color);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawDialogChoiceHighlight);
#else
/* what lies over the answer chosen, brighter and darker */
void drawDialogChoiceHighlight(s32 x, s32 y, s32 width, s32 height) {
    menu.blend = 2;
    drawGlyphRegion(2, x, y, width, height, (menu.frames >> 2 & 7) + 31, 0, 0);
    menu.blend = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawYesNoDialog);
#else
/* the pictures the box of a question is made of */
typedef struct {
    u16 glyph, x, y;
    u16 width; /* 0: the picture's */
} BoxPiece;
extern BoxPiece D_80077CB0[9];
/* a question of one or two lines, yes or no */
void drawYesNoDialog(s32 x, s32 y, s32 font, s32 no, u8* text, u8* second) {
    s32 line = second != NULL ? y + 22 : y + 28;
    s32 yesColor, noColor, at;
    u32 i;
    if (!no) {
        yesColor = 17;
        noColor = 20;
        at = 105;
    } else {
        yesColor = 20;
        noColor = 17;
        at = 170;
    }
    drawTextLines(font, x + 18, line, text, 20);
    drawTextLines(font, x + 18, line + 12, second, 20);
    drawTextLines(font, x + 115, y + 60, D_80078018[TEXT_YES], yesColor);
    drawTextLines(font, x + 186, y + 60, D_80078018[TEXT_NO], noColor);
    drawDialogChoiceHighlight(x + at - 2, y + 44, 48, 23);
    for (i = 0; i < 9; i++) {
        BoxPiece* p = &D_80077CB0[i];
        drawGlyphRegion(p->glyph, x + p->x, y + p->y, p->width, 0, 2, p->width != 0 ? 4 : 0, 0);
    }
    menu.blend = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", getCenteredMenuTextX);
#else
/* where a text starts, to be centered around x */
s32 getCenteredMenuTextX(s32 x, s32 font, u8* text) {
    return x - ((u32)measureTextLine(font, text) >> 1);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", resetPauseMenuSelectionAndMuteAudio);
#else
void saveAndMuteEffectVolumes(void); /* (silence) */
void resetPauseMenuSelectionAndMuteAudio(void) {
    saveAndMuteEffectVolumes();
    menu.choice = 0;
    menu.panel = -1;
    menu.held = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawBoxedVolumeBar);
#else
void drawGradientVolumeBar(s32 x, s32 y, s32 percent); /* | 0x8000: off */
/* a volume (0..256) as a bar in a box */
void drawBoxedVolumeBar(s32 x, s32 y, u32 volume, s32 on) {
    drawGradientVolumeBar(x, y - 12, volume * 99 >> 8 | (on ? 0 : 0x8000));
    drawMenuBoxOutline(1, x - 4, y - 16, 107, 18, 20);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawOptionOnOffLabel);
#else
void drawOptionOnOffLabel(s32 x, s32 y, s32 on) {
    drawTextLines(60, x, y, D_80078018[on ? TEXT_ON : TEXT_OFF], on ? 20 : 25);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawOptionsPage);
#else
extern u8 D_80078560[]; /* their lines, */
extern u8 D_80078568;   /* and how many */
/* the page of options, in a level's menu or in the title's */
void drawOptionsPage(s32 title) {
    s32 left, top;
    u32 i;
    switch (title) {
    case 0:
        left = 100;
        top = 60;
        break;
    case 1:
        left = 60;
        top = 56;
        break;
    }
    for (i = 0; i < D_80078568; i++) {
        s32 option = D_80078560[i];
        TextLine* line = &D_800783F8[option];
        s32 y = top + i * 18;
        s32 color = line->color;
        s32 value = left + 60;
        if (menu.panel == LINE_OPTIONS && i == menu.first && menu.slide == 0) {
            color = 17;
        }
        drawTextLines(line->font, left, y, D_80078018[line->text], color);
        if (menu.panel == LINE_OPTIONS && i == menu.first) {
            menu.blend = 2;
            drawGlyphRegion(7, left - 4, y + (menu.slide - 16), 61, 18, 11, 0, 0);
            menu.blend = 0;
        }
        switch (option) {
        case LINE_SOUND:
            drawBoxedVolumeBar(left + 96, y, D_80077B34.sound, D_80077B34.soundOn);
            drawOptionOnOffLabel(value, y, D_80077B34.soundOn);
            break;
        case LINE_MUSIC:
            drawBoxedVolumeBar(left + 96, y, D_80077B34.music, D_80077B34.musicOn);
            drawOptionOnOffLabel(value, y, D_80077B34.musicOn);
            break;
        case LINE_SPEECH:
            drawBoxedVolumeBar(left + 96, y, D_80077B34.speech, D_80077B34.speechOn);
            drawOptionOnOffLabel(value, y, D_80077B34.speechOn);
            break;
        case LINE_SUBTITLES:
            drawOptionOnOffLabel(value, y, D_80077B34.subtitles);
            break;
        case LINE_VIBRATION:
            drawOptionOnOffLabel(value, y, D_80077B34.vibration);
            break;
        case LINE_STEREO:
            drawTextLines(60, value, y, D_80078018[TEXT_STEREO + D_80077B34.mono], 20);
            break;
        }
    }
    switch (title) {
    case 0:
        drawNineSliceMenuFrame(90, 14, 216, 222, 0x4000, 13);
        break;
    case 1:
        drawTriangleButtonPrompt(TEXT_EXIT, 24, 216);
        drawCrossButtonPrompt(TEXT_SELECT, 276, 216);
        drawNineSliceMenuFrame(16, 16, 288, 208, 0x4000, 13);
        drawGameTitleLogo(56, 8);
        break;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", resetSavedGameList);
#else
/* a list of saved games from its start */
void resetSavedGameList(void) {
    menu.cardDone = 0;
    menu.cursor = 0;
    menu.slide = 0;
    menu.first = 0;
    menu.box = BOX_NONE;
    menu.no = 0;
    menu.timeIsNew = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", initLoadGameList);
#else
/* to load one */
void initLoadGameList(s32 unused, s32 seek) {
    resetSavedGameList();
    menu.first = 1;
    menu.panel = LINE_LOAD;
    menu.seek = seek ? SEEK_WAITS | SEEK_LEVEL : 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", queueCurrentGameSave);
#else
void formatSaveTitleAndFilename(char* name); /* the level and its time as the card shows it, and into the file's name, */
void chooseUniqueSaveFilenameLetter(void);       /* one that no other file has */
void encodeSaveTitleShiftJis(char* text, u16* to, u32 size); /* to Shift-JIS */
void queueCardFileSave(char* file, u16* title);
/* the game is saved */
void queueCurrentGameSave(void) {
    char name[64];
    u16 title[32];
    fillMemoryBytes(name, 0, sizeof(name));
    fillMemoryBytes(title, 0, sizeof(title));
    formatSaveTitleAndFilename(name);
    chooseUniqueSaveFilenameLetter();
    encodeSaveTitleShiftJis(name, title, 32);
    DrawSync(0);
    D_80077B34.pieceAfter = D_800A2E94;
    D_80077B34.piece = D_8009AE88;
    queueCardFileSave((char*)D_80078018[TEXT_SAVE_NAME], title);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", prepareCardForSave);
#else
void deleteMemoryCardFile(char* name); /* deletes a file */
s32 formatMemoryCard(s32 chan);    /* formats */
/* saving starts; what: 0: a new file, 1: that one goes, 2: the card is formatted first */
void prepareCardForSave(s32 what, s32 file) {
    menu.wait = 3;
    D_800B3F74.state |= CARD_SAVES;
    switch (what) {
    case 1:
        deleteMemoryCardFile(D_800B3F74.files[file].name);
        menu.box = BOX_SAVES;
        break;
    case 2:
        if (formatMemoryCard(0) != 0) {
            menu.box = BOX_FORMAT_ERROR;
        } else {
            menu.box = BOX_FORMATTED;
        }
        break;
    default:
        menu.box = BOX_SAVES;
        break;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", chooseUniqueSaveTime);
#else
void updateMenuLevelTime(void); /* the level's time -> hours, minutes */
/* the level's time, a minute more as long as there is a saved game of the level with the same one */
void chooseUniqueSaveTime(void) {
    u32 i;
    s32 again;
    if (menu.timeIsNew) {
        return;
    }
    updateMenuLevelTime();
    do {
        again = 0;
        for (i = 1; i < D_800B3F74.count; i++) {
            if (D_800B3F74.level[i] == menu.level && D_800B3F74.hours[i] == menu.hours &&
                D_800B3F74.minutes[i] == menu.minutes) {
                if (++menu.minutes >= 100) {
                    menu.hours++;
                    menu.minutes = 0;
                }
                again = 1;
            }
        }
    } while (again);
    menu.timeIsNew = 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", updateSaveGamePanel);
#else
#define LIST_LINES 9 /* so many are shown */
/* the page to save the game: the list of saved games, 0: a new one */
void updateSaveGamePanel(void) {
    s32 top = 0; /* the list's first line: 1: there is no room for a new one */
    s32 sound = SOUND_NONE;
    s32 chosen, file, buttons;
    if (D_800B3F74.free == 0 && D_800B3F74.state == CARD_OK) {
        top = 1;
        if (menu.first == 0) {
            menu.first = 1;
        }
    }
    if ((D_800B3F74.state & CARD_NOT_FORMATTED) && menu.box != BOX_FORMAT && menu.box != BOX_FORMAT_ERROR &&
        menu.box != BOX_SAVE_ERROR) {
        menu.box = BOX_FORMAT;
        menu.no = 1;
    }
    chosen = menu.first + menu.cursor;
    file = D_800B3F74.index[chosen];
    buttons = D_80086368;
    switch (menu.box) {
    case BOX_FORMAT_ERROR:
    case BOX_SAVE_ERROR:
        if (buttons & (BUTTON_TRIANGLE | BUTTON_CROSS)) {
            sound = 0;
            menu.box = BOX_NONE;
            menu.panel = -1;
        }
        break;
    case BOX_FORMATTED:
        if (D_800B3F74.state == CARD_OK) {
            queueCurrentGameSave();
            menu.box = BOX_WAITS;
        }
        if (D_800B3F74.state == CARD_NONE || (D_800B3F74.state & CARD_BAD)) {
            menu.box = BOX_SAVE_ERROR;
        }
        break;
    case BOX_WAITS:
        if (D_800B3F74.state & CARD_SAVED) {
            menu.box = BOX_NONE;
            menu.panel = -1;
        } else if (D_800B3F74.state == CARD_NONE || (D_800B3F74.state & CARD_BAD)) {
            menu.box = BOX_SAVE_ERROR;
        }
        break;
    case BOX_SAVES:
        if (menu.wait == 0 && (D_800B3F74.state & CARD_SAVES)) {
            queueCurrentGameSave();
            menu.box = BOX_WAITS;
        }
        if (D_800B3F74.state == CARD_NONE || (D_800B3F74.state & CARD_BAD)) {
            menu.box = BOX_NONE;
        }
        break;
    case BOX_FORMAT:
    case BOX_ASKS:
        if (buttons & (BUTTON_LEFT | BUTTON_RIGHT)) {
            menu.no ^= 1;
            sound = 1;
        }
        if ((buttons & BUTTON_TRIANGLE) || ((buttons & BUTTON_CROSS) && menu.no == 1)) {
            sound = 0;
            menu.box = BOX_NONE;
            menu.panel = -1;
        } else if (buttons & BUTTON_CROSS) {
            if (menu.box == BOX_FORMAT) {
                prepareCardForSave(2, 0);
            } else {
                sound = 2;
                prepareCardForSave(1, file);
            }
        }
        if (D_800B3F74.state == CARD_NONE || (D_800B3F74.state & CARD_BAD)) {
            menu.box = BOX_NONE;
        }
        break;
    case BOX_NONE:
        if (D_800B3F74.state != CARD_OK) {
            buttons &= ~(BUTTON_DOWN | BUTTON_UP | BUTTON_CROSS);
            menu.timeIsNew = 0;
        } else {
            chooseUniqueSaveTime();
        }
        if (menu.scrolls != 0) {
            menu.scrolls--;
        } else if (menu.slide < 0) {
            menu.slide++;
        } else if (menu.slide > 0) {
            menu.slide--;
        } else {
            if (buttons & BUTTON_CROSS) {
                if (chosen == 0) {
                    prepareCardForSave(0, 0);
                } else {
                    sound = 2;
                    menu.box = BOX_ASKS;
                    menu.no = 1;
                }
            }
            if (buttons & BUTTON_UP) {
                if (menu.cursor != 0) {
                    sound = 1;
                    menu.cursor--;
                    menu.slide = 10;
                } else if (menu.first > top) {
                    sound = 1;
                    menu.first--;
                    menu.scrolls = 10;
                }
            } else if ((buttons & BUTTON_DOWN) && menu.cursor + menu.first + 1 < D_800B3F74.count) {
                sound = 1;
                if (menu.cursor < LIST_LINES - 1) {
                    menu.cursor++;
                    menu.slide = -10;
                } else {
                    menu.first++;
                    menu.scrolls = 10;
                }
            }
        }
        if (buttons & BUTTON_TRIANGLE) {
            menu.cardDone = 1;
        }
        break;
    }
    if (sound != SOUND_NONE) {
        playMenuSound(sound, D_80077B3C);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", backUpOptionsAndStopMusicForLoad);
#else
extern Options D_800B2F18; /* the options, until it is known whether the file is good */
/* before a saved game is loaded: the music ends, what it was is kept, */
void backUpOptionsAndStopMusicForLoad(void) {
    D_80077B34.piece = D_8009AE88;
    D_80077B34.pieceAfter = D_800A2E94;
    D_800B2F18 = D_80077B34;
    stopAndResetAudioStreams();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", restoreMusicCuesFromOptions);
#else
/* and it goes on, or the saved game's does */
void restoreMusicCuesFromOptions(void) {
    D_800A2E94 = D_80077B34.pieceAfter;
    D_8009AE88 = D_80077B34.piece;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", moveLoadGameCursor);
#else
/* The list of saved games to load, a step (0: nothing has moved). seek: down, as long as the one there is of an earlier
 * level, or of this one, at an earlier time and not the last of it */
s32 moveLoadGameCursor(s32 buttons, s32* sound, s32 seek) {
    Card* const card = &D_800B3F74;
    s32 at = menu.cursor + menu.first;
    s32 next = at + 1;
    s32 level, moved;
    if (next >= card->count) {
        next = at;
    }
    level = D_800B6AD4 & 15;
    if (seek) {
        buttons = 0;
        if (card->level[at] < level ||
            (card->level[at] == level && card->level[next] == level &&
             (card->hours[at] < menu.hours || (card->hours[at] == menu.hours && card->minutes[at] < menu.minutes)))) {
            buttons = BUTTON_DOWN;
        }
        menu.scrolls = 0;
        menu.slide = 0;
    }
    if (menu.scrolls != 0) {
        menu.scrolls--;
    } else if (menu.slide < 0) {
        menu.slide++;
    } else if (menu.slide > 0) {
        menu.slide--;
    } else {
        if ((buttons & BUTTON_CROSS) && card->count >= 2) {
            menu.box = BOX_ASKS;
            menu.no = 1;
            *sound = 1;
        }
        if (buttons & BUTTON_UP) {
            if (menu.cursor != 0) {
                menu.cursor--;
                menu.slide = 10;
                *sound = 1;
            } else if (menu.first >= 2) {
                menu.first--;
                menu.scrolls = 10;
                *sound = 1;
            }
        } else if ((buttons & BUTTON_DOWN) && menu.cursor + menu.first + 1 < card->count) {
            if (menu.cursor < LIST_LINES - 1) {
                menu.cursor++;
                menu.slide = -10;
            } else {
                menu.first++;
                menu.scrolls = 10;
            }
            *sound = 1;
        }
    }
    moved = at != menu.cursor + menu.first;
    if (seek) {
        *sound = SOUND_NONE;
    }
    return moved;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", updateLoadGamePanel);
#else
void queueCardFileLoad(s32 file); /* loads it */
/* the page to load a saved game; sure: nobody is asked */
void updateLoadGamePanel(s32 sure) {
    s32 buttons = D_80086368;
    s32 sound = SOUND_NONE;
    s32 loads = 0;
    s32 file;
    if (menu.first == 0) {
        menu.first = 1;
    }
    switch (menu.box) {
    case BOX_NONE:
        if (D_800B3F74.state != CARD_OK) {
            buttons &= ~(BUTTON_DOWN | BUTTON_UP | BUTTON_CROSS);
        } else if (menu.seek & SEEK_LEVEL) {
            while (moveLoadGameCursor(BUTTON_DOWN, &sound, 1)) {
            }
            menu.seek &= ~SEEK_LEVEL;
        }
        moveLoadGameCursor(buttons, &sound, 0);
        if (buttons & BUTTON_TRIANGLE) {
            menu.cardDone = 1;
        }
        break;
    case BOX_ASKS:
        if (sure) {
            loads = 1;
            buttons = 0;
        }
        if (buttons & (BUTTON_LEFT | BUTTON_RIGHT)) {
            sound = 1;
            menu.no ^= 1;
        }
        if ((buttons & BUTTON_TRIANGLE) || ((buttons & BUTTON_CROSS) && menu.no == 1)) {
            menu.box = BOX_NONE;
            sound = 0;
        } else if (buttons & BUTTON_CROSS) {
            loads = 1;
        }
        if (loads) {
            file = D_800B3F74.index[menu.first + menu.cursor];
            DrawSync(0);
            backUpOptionsAndStopMusicForLoad();
            queueCardFileLoad(file);
            menu.box = BOX_WAITS;
            sound = 2;
        }
        break;
    case BOX_WAITS:
        if (D_800B3F74.state & CARD_LOADED) {
            file = D_800B3F74.index[menu.first + menu.cursor];
            menu.cardDone = 2;
            menu.level = D_800B3F74.files[file].name[15] - 'A';
            D_800B6AD4 = menu.level;
            restoreMusicCuesFromOptions();
        } else if (D_800B3F74.state & CARD_WRONG_FILE) {
            menu.box = BOX_FORMAT;
        } else if (D_800B3F74.state & (CARD_NONE | CARD_BAD | CARD_NOT_FORMATTED)) {
            menu.box = BOX_NONE;
        }
        break;
    case BOX_FORMAT:
        if (buttons & (BUTTON_TRIANGLE | BUTTON_CROSS)) {
            menu.box = BOX_NONE;
            D_80077B34 = D_800B2F18;
            D_800B3F74.state &= ~CARD_WRONG_FILE;
            restoreMusicCuesFromOptions();
        }
        break;
    }
    if (sound != SOUND_NONE) {
        playMenuSound(sound, D_80077B3C);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawSavedGameRows);
#else
s32 sprintf(char* to, const char* format, ...);
extern char D_8007E350[]; /* "%02d:%02d" */
extern char D_8007E35C[]; /* "%d:%02d" */
/* The lines of a list of saved games, from `first` to its end or as many as fit. The bar is `cursor` lines down (-1:
 * there is none). */
void drawSavedGameRows(u8* levels, u8* hours, u8* minutes, u32 first, s32 cursor, u32 end, s32 x, s32 y) {
    char time[8];
    s32 line = y + 79;
    u32 i;
    if (end - first > LIST_LINES) {
        end = first + LIST_LINES;
    }
    if (D_800B3F74.state != CARD_OK) {
        return;
    }
    for (i = first; i < end; i++) {
        s32 text = levels[i];
        if (text == 255) {
            text = TEXT_NEW_FILE;
        } else {
            s32 indent;
            text += TEXT_LEVELS;
            if (hours[i] >= 10) {
                indent = 0;
                sprintf(time, D_8007E350, hours[i], minutes[i]);
            } else {
                indent = 6;
                sprintf(time, D_8007E35C, hours[i], minutes[i]);
            }
            drawTextLines(243, x + 169 + indent, line, (u8*)time, 20);
        }
        drawTextLines(243, x + 27, line, D_80078018[text], 20);
        line += 10;
    }
    if (cursor != -1 && (D_800B3F74.count >= 2 || menu.panel == LINE_SAVE)) {
        menu.blend = 2;
        drawGlyphRegion(8, x + 23, y + 69 + cursor * 10 + menu.slide, 143, 12, 7, 0, 0);
        menu.blend = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawSaveListScrollArrows);
#else
/* the arrows: there is more */
void drawSaveListScrollArrows(s32 x, s32 unused, s32 above, s32 below) {
    menu.blend = 1;
    if (above) {
        drawTintedGlyph(13, x + 8, 71, 5, 0, 0);
    }
    if (below) {
        drawTintedGlyph(10, x + 8, 145, 5, 0, 0);
    }
    menu.blend = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawSaveListFrame);
#else
/* the list's frame */
void drawSaveListFrame(s32 x, s32 y) {
    menu.blend = 1;
    drawGlyphRegion(398, x + 22, 69, 2, 92, 7, 4, 4);
    drawGlyphRegion(398, x + 165, 69, 2, 92, 7, 4, 4);
    menu.blend = 0;
    drawNineSliceMenuFrame(x, y + 64, 210, 102, 0x4000, 14);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawLoadGamePage);
#else
void drawLoadFailureDialog(s32 quiet, s32 x); /* "Load Game failed" (0: and "Continue") */
void drawSaveListHeading(s32 text, s32 x, s32 y);
void drawCardStatusOrLevelTime(s32 x, s32 y);
/* the page to load a saved game, in a level's menu or in the title's */
void drawLoadGamePage(s32 title) {
    s32 x, first, cursor;
    switch (title) {
    case 0:
        x = 94;
        break;
    case 1:
        x = 55;
        break;
    }
    switch (menu.box) {
    case BOX_ASKS:
        if (title == 0) {
            drawYesNoDialog(46, 100, 243, menu.no, D_80078018[TEXT_SURE], NULL);
        }
        break;
    case BOX_FORMAT:
        drawLoadFailureDialog(1, x + 105);
        break;
    }
    first = menu.first;
    cursor = menu.cursor;
    if (menu.panel != LINE_LOAD) {
        if (title == 0 || D_800B3F74.state != CARD_OK) {
            first = 1;
            cursor = -1;
        }
    } else if (D_800B3F74.state == CARD_OK) {
        s32 above = first >= 2;
        s32 below = D_800B3F74.count > LIST_LINES && first + LIST_LINES < D_800B3F74.count;
        drawSaveListScrollArrows(x, 0, above, below);
    }
    drawSavedGameRows(D_800B3F74.level, D_800B3F74.hours, D_800B3F74.minutes, first, cursor, D_800B3F74.count, x, 0);
    drawSaveListFrame(x, 0);
    drawSaveListHeading(TEXT_LOAD_GAME, x, 0);
    drawCardStatusOrLevelTime(x, 0);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawSaveListHeading);
#else
/* a list's title, in its frame */
void drawSaveListHeading(s32 text, s32 x, s32 y) {
    drawOutlinedText(60, getCenteredMenuTextX(x + 105, 60, D_80078018[text]), y + 44, D_80078018[text], 20, 0);
    drawNineSliceMenuFrame(x, y + 14, 210, 48, 0x4000, 13);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/menu1", drawCardStatusOrLevelTime);
#else
extern u8 D_80078578[];   /* the lines of a level's menu */
extern char D_8007E364[]; /* "%s %02d:%02d" */
extern char D_8007E374[]; /* "%s %d:%02d" */
/* what is the matter with the card, under the list (which is left, if it is of no use), or else the level's time */
void drawCardStatusOrLevelTime(s32 x, s32 y) {
    char line[64];
    s32 state = D_800B3F74.state;
    s32 useless = 0; /* 1: to load, 2: to save too */
    s32 text = 0;
    if (state & CARD_BAD) {
        text = TEXT_ERROR;
        useless = 1;
    } else if (state & CARD_NONE) {
        text = TEXT_NO_CARD;
        useless = 1;
    } else if (state & CARD_NOT_FORMATTED) {
        text = TEXT_UNFORMATTED;
        useless = 1;
    } else if (!(state & CARD_OK)) {
        text = TEXT_CHECKING;
    } else if (state & CARD_LOADS) {
        text = TEXT_LOADS;
    } else if (state & CARD_LOADED) {
        text = TEXT_LOADED;
    } else if (state & CARD_WRONG_FILE) {
        text = TEXT_LOAD_ERROR;
    } else if (state & CARD_SAVES) {
        text = TEXT_SAVES;
    } else if (state & CARD_SAVED) {
        text = TEXT_SAVED;
    } else if (state == CARD_OK && D_800B3F74.count == 1) { /* (none of the game's) */
        if (D_80078578[menu.choice] != LINE_SAVE) {
            text = TEXT_NO_GAMES;
            if (menu.panel == LINE_LOAD) {
                useless = 1;
            }
        } else if (D_800B3F74.free == 0) {
            text = TEXT_NO_BLOCKS;
            if (menu.panel == LINE_SAVE) {
                useless = 2;
            }
        }
    }
    if (useless) {
        menu.first = 0;
        menu.cursor = 0;
        if (menu.panel == LINE_LOAD || useless == 2) {
            menu.panel = -1;
            menu.box = BOX_NONE;
        }
    }
    if (text != 0) {
        drawOutlinedText(60, getCenteredMenuTextX(x + 105, 60, D_80078018[text]), y + 194, D_80078018[text], 28, 0);
    } else if (menu.panel == LINE_SAVE && menu.box != BOX_FORMAT_ERROR && menu.box != BOX_SAVE_ERROR) {
        drawTextLines(243, x + 27, 185, D_80078018[TEXT_CURRENT_LEVEL], 28);
        sprintf(line, menu.hours >= 10 ? D_8007E364 : D_8007E374, D_80078018[TEXT_LEVELS + (D_800B6AD4 & 15)],
                menu.hours, menu.minutes);
        drawTextLines(243, x + 27, 195, (u8*)line, 28);
    }
    drawNineSliceMenuFrame(x, y + 168, 210, 56, 0x4000, 15);
}
#endif
