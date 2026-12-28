#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"
#include "shot.h"
#include "task.h"


/* not yet named */
void ResetCallback(void);
void initMemoryCardLibrary(void);
void initControllers(void);
void EnterCriticalSection(void);
void ExitCriticalSection(void);
void ResetGraph(int);
void SetGraphDebug(int);
void InitGeom(void);
void SpuInit(void);
void DsInit(void);
void initSpuSoundEffects(void);
void initFrameTiming(void);
void initGameHeap(void);
void initAudioStreaming(void);
void registerGameTasks(void);
void runCampaignLoop(void);
extern u8* D_80088A1C[3];
extern u8 D_800BBCE4[];
void initFrameBuffers(int, int, int, int);

void heldShotTimerHook(void) {
}

void shotOwnerLinkHook(void) {
}

void heldShotAimHook(void) {
}

void bodyRemovalHook(void) {
}

void playerTeleportHook(void) {
}

void actorHitHook(void) {
}

void bladeShapeUpdateHook(void) {
}

void bladeShapeInitHook(void) {
}

void bladeTrailResetHook(void) {
}

void meleeTrailStartHook(void) {
}

void cameraSmoothingHook(void) {
}

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", main);
#else
/* NON_MATCHING: one instruction: the original loads the 4th argument of
 * initFrameBuffers as a fresh constant (li $a3, 1) where GCC 2.8.1 copies $a2. */
void main(void) {
    ResetCallback();
    initMemoryCardLibrary();
    initControllers();
    EnterCriticalSection();
    ResetGraph(0);
    SetGraphDebug(0);
    InitGeom();
    SpuInit();
    DsInit();
    ExitCriticalSection();
    File_Init();
    initSpuSoundEffects();
    initFrameTiming();
    initFrameBuffers(320, 240, 1, 1);
    initGameHeap();
    initAudioStreaming();
    D_80088A1C[0] = D_800BBCE4;
    D_80088A1C[1] = D_80088A1C[0] + 0x1B800;
    D_80088A1C[2] = D_80088A1C[1] + 0x1B800;
    registerGameTasks();
    runCampaignLoop();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", runCampaignLoop);
#else
#define LEVELS 11
extern struct {
    char *file, *name;
} D_800792A4[LEVELS];
extern s32 D_800B6ADC, D_800B6AD8; /* the game is over (to the title), and how the level is: */
#define OVER_NO 0
#define OVER_PLAYS 2
#define OVER_WON 3
#define OVER_LOADED 4 /* a saved game is to be played */
#define OVER_RESET 5
extern s32 D_800B6AE8;                              /* so many frames without buttons */
extern s32 D_80077918;                              /* when the last frame was shown */
extern s16 D_8008897C;                              /* the picture gets brighter (1) or darker (-1) */
extern s16 D_80088A10, D_80088A0C;                  /* the frames since a fade was over (to 3); 0: black, 32: as it is */
extern s32 D_800792A0;                              /* (nothing reads it) */
extern s32 D_800B88C0;                              /* how often a level was started again */
void loadMenuGraphicsFile(char* name);           /* loads a menu's pictures */
void runTitleMenu(void);                 /* the title's menu -> the level, or a saved game */
s32 runDeathMenu(void);                  /* one is dead: 0: a saved game is loaded, 1: again, 2: to the title */
void showLoadGameFailure(void);                 /* "Load Game failed" */
void showEndCredits(void);                 /* the credits */
void runMoviePlayerOverlay(s32 movie);
void playLevelIntroMovie(s32 level);            /* the movie before it */
void clearFrameCounters(void);
void setCinematicLetterbox(s32 bars);
void endDialog(s32 a);
s32 restoreSavedLevelStateAndTime(void);                  /* what the saved game has of the level; 0: well done */
s32 DrawSync(s32 how);               /* DrawSync */
s32 VSync(s32 mode);
void stopAndResetAudioStreams(void);                 /* the music ends */
void runLevelFrame(void);
void loadLevelWithProgress(char* name);
extern char D_8007FB78[]; /* "FRONT" */
static void darken(void) {
    D_8008897C = -1;
    D_80088A10 = 0;
    D_80088A0C = 32;
    do {
        runLevelFrame();
    } while (D_8008897C != 0);
}
/* the game: the title, then level after level */
void runCampaignLoop(void) {
    D_800B6AD8 = OVER_NO;
    for (;;) {
        D_800B6ADC = 0;
        loadMenuGraphicsFile(D_8007FB78);
        D_800B6AD4 = 0;
        runTitleMenu();
        sendTaskMessage(NULL, MSG_NEW_GAME);
        do {
            if (D_800B6AD8 != OVER_LOADED) {
                playLevelIntroMovie(D_800B6AD4);
            }
            clearFrameCounters();
            loadLevelWithProgress(D_800792A4[D_800B6AD4].file);
            sendTaskMessage(NULL, MSG_LEVEL);
            D_80077918 = 0;
            initFrameBuffers(320, 240, 1, 1);
            D_800B6AE8 = 3;
            if (D_800B6AD8 == OVER_LOADED) {
                if (restoreSavedLevelStateAndTime() != 0) {
                    sendTaskMessage(NULL, MSG_LEVEL_END);
                    showLoadGameFailure();
                    D_800B6AD8 = OVER_NO;
                    break;
                }
                sendTaskMessage(NULL, MSG_LOADED);
            }
            D_8008897C = 1;
            D_80088A10 = 0;
            D_80088A0C = 0;
            D_800B6AD8 = OVER_PLAYS;
            VSync(0);
            while (D_800B6AD8 == OVER_PLAYS) {
                runLevelFrame();
                if (D_800B6AE8 != 0) {
                    D_800B6AE8--;
                }
            }
            DrawSync(0);
            setCinematicLetterbox(0);
            endDialog(0);
            if (D_800B6AD8 == OVER_WON) {
                darken();
                sendTaskMessage(NULL, MSG_LEVEL_END);
                D_800B6AD4++;
            } else if (D_800B6AD8 == OVER_LOADED) {
                sendTaskMessage(NULL, MSG_LEVEL_END);
            } else {
                s32 darkens = 1;
                s32 answer = 2;
                if (D_800B6ADC == 0) {
                    answer = runDeathMenu();
                    if (answer == 0) {
                        darkens = 0;
                    }
                } else if (D_800B6ADC == 2) { /* (from a level's menu) */
                    darkens = 0;
                }
                if (darkens) {
                    darken();
                }
                switch (answer) {
                case 0:
                    stopAndResetAudioStreams();
                    sendTaskMessage(NULL, MSG_LEVEL_END);
                    D_800B6AD8 = OVER_LOADED;
                    break;
                case 1:
                    stopAndResetAudioStreams();
                    sendTaskMessage(NULL, MSG_LEVEL_END);
                    sendTaskMessage(NULL, MSG_AGAIN);
                    D_800792A0 = 1;
                    D_800B88C0++;
                    break;
                case 2:
                    sendTaskMessage(NULL, MSG_LEVEL_END);
                    D_800792A0 = 1;
                    D_800B6ADC = 1;
                    stopAndResetAudioStreams();
                    break;
                }
            }
            if (D_800B6ADC == 0 && D_800B6AD4 >= LEVELS) {
                runMoviePlayerOverlay(10);
                showEndCredits();
                break;
            }
        } while (D_800B6ADC == 0);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", runLevelFrame);
#else
extern s32 D_80086818; /* the buttons that are down */
extern s32 D_8008640C; /* those that do not count until they are let go */
#define BUTTON_SELECT 0x100
#define BUTTON_START 0x800
extern void *D_800B6F8C, *D_800B6F84;
s32 runPauseMenu(void); /* a level's menu: 0: to the title, 1: a saved game is loaded, 2: go on */
void presentFrameAndSwapBuffers(void);
void pollControllerInput(void);
void postInputFrameHook(void);
void updateAudioStreams(void);
void updateFrameDeltaAndGameTime(void);
void updateCameraTracking(void);
void updateCameraTransform(void);
void drawWorldFrame(void);
void runTaskFrame(void);
void restoreWorldCellColors(void* a, void* b);
void updateAndDrawLightsaberTrails(void);
void updateDisplayEnableDelay(void);
/* a frame of a level; START: its menu */
void runLevelFrame(void) {
    if (D_800B6AE8 == 0 && D_800B6AD8 == OVER_PLAYS && (D_80086818 & (BUTTON_START | BUTTON_SELECT)) == BUTTON_START) {
        s32 answer;
        D_8008640C = 0xFFFF;
        answer = runPauseMenu();
        if (answer == 1) {
            D_800B6AD8 = OVER_LOADED;
            return;
        }
        if (answer == 0) {
            D_800B6ADC = 2;
            D_800B6AD8 = OVER_RESET;
            return;
        }
        D_8008640C = 0xFFFF;
    }
    presentFrameAndSwapBuffers();
    pollControllerInput();
    postInputFrameHook();
    updateAudioStreams();
    updateFrameDeltaAndGameTime();
    if (D_800B6AE8 == 0) {
        updateCameraTracking();
    }
    updateCameraTransform();
    drawWorldFrame();
    runTaskFrame();
    restoreWorldCellColors(D_800B6F8C, D_800B6F84);
    sendTaskMessageWithValue(NULL, MSG_DRAW, D_800B7780);
    updateAndDrawLightsaberTrails();
    updateDisplayEnableDelay();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", loadLevelWithProgress);
#else
void showLevelLoadingScreen(void);
void loadLevelAssets(char* name);
void restoreDisplayAfterLevelLoad(void);
/* a level is loaded, with a bar that shows how far it is */
void loadLevelWithProgress(char* name) {
    showLevelLoadingScreen();
    loadLevelAssets(name);
    restoreDisplayAfterLevelLoad();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", registerGameTasks);
#else
typedef s32 PartFunction(s32 what, s32 a, s32 b);
PartFunction handleTaskManagerMessage, handleSoundSystemEvent, handlePlayerTaskMessage, handleEnemyTaskMessage, handleSkillsMessage, handleEffectsMessage, handleShotTaskMessage;
PartFunction handleBodyTaskMessage, handleDialogMessage, handlePlayerStatusMessage, handleCratesMessage, handleWorldTaskMessage, handleCameraTaskMessage;
void initializeTaskSystemOnce(void);
extern char D_8007FB80[]; /* "Taskman" */
extern char D_8007FB88[]; /* "Bapsound" */
extern char D_8007FB94[]; /* "Player" */
extern char D_8007FB9C[]; /* "Enemy" */
extern char D_8007FBA4[]; /* "Skills" */
extern char D_8007FBAC[]; /* "Emitter" */
extern char D_8007FBB4[]; /* "Shot" */
extern char D_8007FBBC[]; /* "Bapobj" */
extern char D_8007FBC4[]; /* "Dialog" */
extern char D_8007FBCC[]; /* "Player Status" */
extern char D_8007FBDC[]; /* "Bappush" */
extern char D_8007FBE4[]; /* "Bapworld" */
extern char D_8007FBF0[]; /* "Bapview" */
/* The game's parts: a function each, that is told what happens (MSG_). */
void registerGameTasks(void) {
    initializeTaskSystemOnce();
    createTask(FN(handleTaskManagerMessage), D_8007FB80);
    createTask(FN(handleSoundSystemEvent), D_8007FB88);
    createTask(FN(handlePlayerTaskMessage), D_8007FB94);
    createTask(FN(handleEnemyTaskMessage), D_8007FB9C);
    createTask(FN(handleSkillsMessage), D_8007FBA4);
    createTask(FN(handleEffectsMessage), D_8007FBAC);
    createTask(FN(handleShotTaskMessage), D_8007FBB4);
    createTask(FN(handleBodyTaskMessage), D_8007FBBC);
    createTask(FN(handleDialogMessage), D_8007FBC4);
    createTask(FN(handlePlayerStatusMessage), D_8007FBCC);
    createTask(FN(handleCratesMessage), D_8007FBDC);
    createTask(FN(handleWorldTaskMessage), D_8007FBE4);
    createTask(FN(handleCameraTaskMessage), D_8007FBF0);
    sendTaskMessage(NULL, MSG_BOOT);
}
#endif

void postInputFrameHook(void) {
}

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", bounceShotOffSurface);
#else
s32 normalizeVectorAndGetLength(s32 x, s32 y, s32 z, void* to); /* the same direction, 4096 long; how long it was */
void buildDirectionMatrixRows(SVec* direction, Matrix* to);
/* it bounces at a place of the level, where that is turned to `normal` */
s32 bounceShotOffSurface(SVec* normal, Shot* s, SVec* at) {
    SVec d;
    s32 speed = normalizeVectorAndGetLength(s->speed.x, s->speed.y, s->speed.z, &d);
    s32 dot;
    d.x = at->x - s->at.x;
    d.y = at->y - s->at.y;
    d.z = at->z - s->at.z;
    normalizeVectorAndGetLength(d.x, d.y, d.z, &d);
    dot = (d.x * normal->x + d.y * normal->y + d.z * normal->z) >> 11; /* (twice) */
    d.x -= normal->x * dot >> 12;
    d.y -= normal->y * dot >> 12;
    d.z -= normal->z * dot >> 12;
    buildDirectionMatrixRows(&d, &s->matrix);
    s->speed.x = d.x * speed >> 12;
    s->speed.y = d.y * speed >> 12;
    s->speed.z = d.z * speed >> 12;
    s->at.x = at->x;
    s->at.y = at->y;
    s->at.z = at->z;
    s->from.x = at->x;
    s->from.y = at->y;
    s->from.z = at->z;
    s->bounces++;
    s->time = D_800B6B94;
    if (D_80079354[s->kind].act == NULL) {
        return 0;
    }
    return D_80079354[s->kind].act(s, ACT_BOUNCE);
}
#define ACT_TIME 1
#define ACT_BOUNCE 4
#define ACT_END 7
#define ACT_FRAME 9
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", handleShotTaskMessage);
#else
extern void* D_800B6AF0; /* what they are to registerProcess */
extern s32 D_800BBCC0;   /* (fireShot) */
s32 saveActiveShots(s32 a); /* packs them for a saved game, */
s32 loadActiveShots(s32 a); /* and takes them from there */
void updateAndDrawBodyShocks(s32 time);
s32 updateShotFlight(void);
s32 dispatchShotFrameEvents(void);
/* the part "Shot" */
s32 handleShotTaskMessage(s32 what, s32 a, s32 time) {
    D_800B6B94 = time;
    switch (what) {
    case 1:
        D_800B6AF0 = registerProcess(FN(updateShotFlight));
        return 0;
    case MSG_DRAW:
        dispatchShotFrameEvents();
        updateAndDrawBodyShocks(time);
        return 0;
    case MSG_SAVE:
        return saveActiveShots(a);
    case MSG_LOAD:
        return loadActiveShots(a);
    case MSG_LEVEL:
    case MSG_LEVEL_END:
        while (D_800B6DDC != NULL) {
            destroyShot(D_800B6DDC);
        }
        D_800BBCC0 = 0;
        return 0;
    }
    return 2;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", computeShotAcceleration);
#else
/* how much faster it gets in a second */
void computeShotAcceleration(Shot* s, SVec* v) {
    if (s->flags & SHOT_FALLS) {
        v->x = 0;
        v->y = 0;
        v->z = -1088;
    } else if (s->kind == SHOT_MISSILE || s->kind == SHOT_MISSILE_2) {
        if (s->flags & SHOT_ACTS) {
            v->x = -s->speed.x * 2;
            v->y = -s->speed.y * 2;
            v->z = -s->speed.z * 2;
        } else {
            v->x = s->speed.x * 2;
            v->y = s->speed.y * 2;
            v->z = s->speed.z * 2;
        }
    } else {
        v->z = 0;
        v->y = 0;
        v->x = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", updateShotFlight);
#else
extern SVec D_800B6B8C;    /* where a shot gets to, */
extern SVec D_800B6B7C;    /* and what it hits there: where that is turned to, */
extern SVec D_800B6B84;    /* and the place */
s32 findSphereSweepHitFace(SVec* from, SVec* to, s32 c, s32 d, s32 e, s32 f, s32 g); /* does it hit the level? */
s32 resolveShotImpact(Shot* s, s32 what, void* whom); /* it has hit somebody (1), the level (2); 1: it is over */
void spawnShotLight(s32 color, SVec* at); /* light */
s32 handleShotTouch(void);
#define IN_RANGE(V) ((V) >= -0x8000 && (V) <= 0x7FFF)
/* they fly */
s32 updateShotFlight(void) {
    Shot *s, *next;
    SVec more;
    if (!D_800B7790->started) {
        D_800B7790->touched = FN(handleShotTouch);
        D_800B7790->started = 1;
    }
    for (s = D_800B6DDC; s != NULL; s = next) {
        s32 again;
        next = s->next;
        if (!(s->flags & SHOT_GONE)) {
            if ((s->flags & (SHOT_STAYS | SHOT_4)) == (SHOT_STAYS | SHOT_4)) {
                s->time += D_800B6B94 >> 2;
                s->age += D_800B6B94 >> 2;
                s->own.size = s->own.size >= 9 ? s->own.size - 0x100 : 8;
            } else {
                s->time += D_800B6B94;
                s->age += D_800B6B94;
            }
        }
        if ((s->flags & SHOT_GONE) || (!(s->flags & SHOT_HELD) && s->age >= s->lives)) {
            destroyShot(s);
            continue;
        }
        computeShotAcceleration(s, &more);
        do {
            s32 t = s->time;
            s32 tt = t * t >> 12;
            s32 moves;
            again = 0;
            if (s->speed.x != 0 || s->speed.y != 0 || s->speed.z != 0) {
                s32 x = s->from.x + (s->speed.x * t >> 12) + (more.x * tt >> 13);
                s32 y = s->from.y + (s->speed.y * t >> 12) + (more.y * tt >> 13);
                s32 z = s->from.z + (s->speed.z * t >> 12) + (more.z * tt >> 13);
                if (!IN_RANGE(x) || !IN_RANGE(y) || !IN_RANGE(z)) {
                    destroyShot(s); /* (and it is still used below) */
                    break;
                }
                D_800B6B8C.x = x;
                D_800B6B8C.y = y;
                D_800B6B8C.z = z;
            } else {
                D_800B6B8C.x = s->at.x;
                D_800B6B8C.y = s->at.y;
                D_800B6B8C.z = s->at.z;
            }
            moves = D_800B6B8C.x != s->at.x || D_800B6B8C.y != s->at.y || D_800B6B8C.z != s->at.z;
            if (!(s->flags & SHOT_NO_WALLS) && moves) {
                s32 r;
                again = findSphereSweepHitFace(&s->at, &D_800B6B8C, 0, 0, 0, 3, 1);
                if (!again) {
                    break;
                }
                s->flags |= SHOT_4;
                D_800B6B7C.x = ((SVec*)SCRATCH(0x130))->x;
                D_800B6B7C.y = ((SVec*)SCRATCH(0x130))->y;
                D_800B6B7C.z = ((SVec*)SCRATCH(0x130))->z;
                D_800B6B84.x = ((SVec*)SCRATCH(0x138))->x;
                D_800B6B84.y = ((SVec*)SCRATCH(0x138))->y;
                D_800B6B84.z = ((SVec*)SCRATCH(0x138))->z;
                r = resolveShotImpact(s, 2, NULL);
                if (r == 1) {
                    if (!(s->flags & SHOT_STAYS)) {
                        destroyShot(s);
                        s = NULL;
                        again = 0;
                    }
                } else {
                    D_800B6B8C.x = D_800B6B84.x;
                    D_800B6B8C.y = D_800B6B84.y;
                    D_800B6B8C.z = D_800B6B84.z;
                    s->at.x = D_800B6B8C.x;
                    s->at.y = D_800B6B8C.y;
                    s->at.z = D_800B6B8C.z;
                    if (r != 0) {
                        again = 0;
                    }
                }
            }
        } while (again);
        if (s == NULL) {
            continue;
        }
        s->at.x = D_800B6B8C.x;
        s->at.y = D_800B6B8C.y;
        s->at.z = D_800B6B8C.z;
        s->body->lastX = s->body->x;
        s->body->lastY = s->body->y;
        s->body->lastZ = s->body->z;
        s->body->x = s->at.x;
        s->body->y = s->at.y;
        s->body->z = s->at.z;
        if (s->flags & SHOT_GLOWS) {
            spawnShotLight(4, &s->at);
        } else if (s->flags & SHOT_GLOWS_2) {
            spawnShotLight(7, &s->at);
        }
        if (s->flags & SHOT_ACTS) {
            ShotKind* kind = &D_80079354[s->kind];
            if (s->time >= kind->actsAfter && kind->act != NULL) {
                kind->act(s, ACT_TIME);
            }
        }
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", dispatchShotFrameEvents);
#else
/* what they do each frame besides (not when the game stands still) */
s32 dispatchShotFrameEvents(void) {
    Shot* s;
    for (s = D_800B6DDC; s != NULL; s = s->next) {
        if (D_80079354[s->kind].act != NULL) {
            D_80079354[s->kind].act(s, ACT_FRAME);
        }
        s->flags &= ~SHOT_HELD;
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", allocateShot);
#else
/* a new one, all zeros */
Shot* allocateShot(s32 kind) {
    s32 size = 0x54;
    Shot* s;
    switch (kind) {
    case SHOT_SPIN:
        size = 0x98;
        break;
    case SHOT_MISSILE:
    case SHOT_TANK:
    case SHOT_MISSILE_2:
        size = 0x5C;
        break;
    case SHOT_FORCE:
    case SHOT_BALL:
    case SHOT_EVIL_FORCE:
        size = 0x58;
        break;
    }
    s = allocateZeroedGameMemory(size);
    if (s != NULL) {
        s->next = D_800B6DDC;
        D_800B6DDC = s;
    }
    return s;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", destroyShot);
#else
extern void* D_8007A094;
void removeListItem(void* list, Body* body); /* a body goes */
/* one goes */
void destroyShot(Shot* s) {
    Shot *p, *last;
    if (D_80079354[s->kind].act != NULL) {
        D_80079354[s->kind].act(s, ACT_END);
    }
    last = NULL;
    for (p = D_800B6DDC; p != NULL; p = p->next) {
        if (p == s) {
            if (last != NULL) {
                last->next = p->next;
            } else {
                D_800B6DDC = p->next;
            }
            if (s->body != NULL) {
                removeListItem(D_8007A094, s->body);
            }
            freeGameMemory(s);
            break;
        }
        last = p;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/main", handleShotTouch);
#else
extern s32 D_800B6B74; /* it was the player */
void* getTargetablePlayerBody(void); /* the player */
void setBodyTarget(Body* body, void* by);
void spawnImpactEffectAtCoords(s32 unused, s32 x, s32 y, s32 z, s32 what); /* sparks */
s32 spawnFlyer(s32 kind, SVec* at, u32 to, u32 from, s32 size, s32 sizeEnd, s32 angle, s32 angleEnd, SVec* v,
                  SVec* a, SVec* b);
s32 SquareRoot0(s32 n);
#define PART_SABER 28
/* a shot was hit: by somebody it has reached, by a lightsaber, by the Force */
s32 handleShotTouch(void) {
    Body* by;
    Shot* s;
    SVec d;
    if (D_800B77C4.who == NULL) {
        return 1;
    }
    by = D_800B77C4.by;
    D_800B6B74 = by == getTargetablePlayerBody();
    s = SHOT_OF(D_800B77C4.who);
    if (s == NULL) {
        return 1;
    }
    if (D_800B77C4.byPart && D_800B77C4.what == PART_SABER) {
        if (s->flags & SHOT_STAYS) {
            return 1;
        }
        if (s->kind == SHOT_MISSILE || s->kind == SHOT_MISSILE_2) {
            s->flags |= SHOT_GONE;
            return 1;
        }
        if (s->kind == SHOT_TANK) {
            return 1;
        }
        /* back, more or less where it came from, and now against the other side */
        s->speed.x = -s->speed.x;
        s->speed.y = -s->speed.y;
        s->speed.z = -s->speed.z;
        s->speed.x += ((rand() & 255) - 127) * 2;
        s->speed.y += ((rand() & 255) - 127) * 2;
        normalizeVectorAndGetLength(s->speed.x, s->speed.y, s->speed.z, &d);
        buildDirectionMatrixRows(&d, &s->matrix);
        s->speed.x = d.x * D_80079354[s->kind].speed >> 12;
        s->speed.y = d.y * D_80079354[s->kind].speed >> 12;
        s->speed.z = d.z * D_80079354[s->kind].speed >> 12;
        s->body->side = s->body->side == 1 ? 2 : 1;
        setBodyTarget(s->body, NULL);
        s->from.x = s->at.x;
        s->from.y = s->at.y;
        s->from.z = s->at.z;
        s->time = 0;
        spawnImpactEffectAtCoords(0, s->at.x, s->at.y, s->at.z, 1);
        spawnFlyer(5, &s->at, 0x1F1F1F, 0x9F9F9F, 16, 4, 0, 0x800, NULL, NULL, NULL);
        return 1;
    }
    if (D_800B77C4.what == BODY_FORCE) {
        s32 speed;
        if (s->kind != SHOT_THERMAL || (s->flags & SHOT_PUSHED)) {
            return 1;
        }
        d = by->push;
        speed = SquareRoot0(s->speed.x * s->speed.x + s->speed.y * s->speed.y + s->speed.z * s->speed.z);
        s->speed.x = d.x * speed >> 12;
        s->speed.y = d.y * speed >> 12;
        s->speed.z = d.z * speed >> 12;
        s->from.x = s->at.x;
        s->from.y = s->at.y;
        s->from.z = s->at.z;
        s->time = 0;
        s->flags |= SHOT_PUSHED;
        return 1;
    }
    if (D_800B77C4.what == BODY_EXPLOSION) {
        if (s->flags < 0) {
            return 1;
        }
        s->flags |= SHOT_HIT_35;
    }
    if (!(s->flags & SHOT_STAYS) && resolveShotImpact(s, 1, by) != 0) {
        s->flags |= SHOT_GONE;
    }
    return 1;
}
#endif
