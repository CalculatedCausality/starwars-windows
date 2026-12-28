#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"
#include "actor.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", initializeTaskSystemOnce);
#else
#include "task.h"
/* 0: the first call, 1: there are tasks already */
s32 initializeTaskSystemOnce(void) {
    s32 again = 1;
    if (D_8007A13C == 0) {
        D_8007A13C = 1;
        again = 0;
    }
    return again;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", createTask);
#else
char* strncpy(char* to, const char* from, u32 n);
s32 strncmp(const char* a, const char* b, u32 n);
/* a new task, behind the others */
Task* createTask(TaskFunc func, char* name) {
    Task* t = allocateGameMemory(sizeof(Task));
    Task* id = NULL;
    if (t != NULL) {
        t->id = t;
        t->func = func;
        t->flags &= ~(2 | 4 | 8);
        strncpy(t->name, name, sizeof(t->name));
        t->next = NULL;
        t->prev = D_8007A138;
        if (D_8007A138 != NULL) {
            D_8007A138->next = t;
        }
        D_8007A138 = t;
        if (D_8007A134 == NULL) {
            D_8007A134 = t;
        }
        switch ((*t->func)(MSG_INIT, 0, 0)) {
        case TASK_FAILED:
            t->flags &= ~1;
            break;
        case TASK_DONE:
        case TASK_IGNORES:
            t->flags |= 1;
            break;
        }
        id = t->id;
    }
    return id;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", dispatchTaskSave);
#else
/* a task (NULL: each) saves what it has to */
s32 dispatchTaskSave(Task* id) {
    s32 r = TASK_DONE;
    if (id != NULL) {
        Task* t = findTaskById(id);
        if (t != NULL) {
            r = (*t->func)(MSG_SAVE, (s32)id, 0);
        }
    } else {
        Task* t;
        for (t = D_8007A134; t != NULL; t = t->next) {
            (*t->func)(MSG_SAVE, (s32)t->id, 0);
        }
    }
    return r;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", dispatchTaskLoad);
#else
/* and gets it back */
s32 dispatchTaskLoad(Task* id, s32 what) {
    s32 r = TASK_DONE;
    if (id != NULL) {
        Task* t = findTaskById(id);
        if (t != NULL) {
            r = (*t->func)(MSG_LOAD, what, 0);
        }
    }
    return r;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", sendTaskMessage);
#else
/* a message to a task, or (NULL) to all, the last one first */
s32 sendTaskMessage(Task* id, s32 message) {
    s32 r = TASK_FAILED;
    if (id != NULL) {
        Task* t = findTaskById(id);
        if (t != NULL) {
            r = (*t->func)(message, 0, 0);
        }
    } else {
        Task* t;
        for (t = D_8007A138; t != NULL; t = t->prev) {
            (*t->func)(message, 0, 0);
        }
        r = TASK_DONE;
    }
    return r;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", sendTaskMessageWithValue);
#else
/* the same with a number */
s32 sendTaskMessageWithValue(Task* id, s32 message, s32 b) {
    s32 r = TASK_FAILED;
    if (id != NULL) {
        Task* t = findTaskById(id);
        if (t != NULL) {
            r = (*t->func)(message, 0, b);
        }
    } else {
        Task* t;
        for (t = D_8007A138; t != NULL; t = t->prev) {
            (*t->func)(message, 0, b);
        }
        r = TASK_DONE;
    }
    return r;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", findTaskById);
#else
Task* findTaskById(Task* id) {
    Task* t;
    for (t = D_8007A134; t != NULL; t = t->next) {
        if (t->id == id) {
            return t;
        }
    }
    return NULL;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", copyTaskName);
#else
/* a task's name; 1: there is no such task */
s32 copyTaskName(Task* id, char* to, s32 size) {
    Task* t = findTaskById(id);
    if (t == NULL) {
        return 1;
    }
    strncpy(to, t->name, size);
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", findTaskIdByNamePrefix);
#else
/* the task whose name starts like that */
Task* findTaskIdByNamePrefix(char* name, s32 n) {
    Task* t;
    for (t = D_8007A134; t != NULL; t = t->next) {
        if (strncmp(name, t->name, n) == 0) {
            return t->id;
        }
    }
    return NULL;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", applyMusicOption);
#else
#define MENU_MUSIC 145
extern s32 D_8009AE88; /* the piece of music that is to play (music.h) */
extern u8 D_80077B35;  /* music on (options) */
void fadeOutCurrentMusic(void);
void resumeMusicPlayback(void);
s32 setPriorityMusicTrack(s32 id);
/* the music as the options want it: the menus' own (menu), or what there was */
void applyMusicOption(s32 menu) {
    if (menu) {
        if (D_8009AE88 != MENU_MUSIC) {
            setPriorityMusicTrack(MENU_MUSIC);
        }
        if (D_80077B35 != 0) {
            return;
        }
    }
    if (D_80077B35 == 0) {
        fadeOutCurrentMusic();
    } else {
        resumeMusicPlayback();
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", runTitleMenu);
#else
extern s32 D_800B6AD8;  /* what becomes of the level (main.c); 4: a saved game was loaded */
extern s32 D_8008640C;
s32 runMenuSession(s32 page);
s32 runLevelFailureMenu(void);
/* the menus (menu3.c), each until it is over: the title, with the level it is to start with */
void runTitleMenu(void) {
    D_800B6AD4 = runMenuSession(0);
    if (D_800B6AD4 & 0x10) {
        D_800B6AD4 &= ~0x10;
        D_800B6AD8 = 4;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", runDeathMenu);
#else
s32 runDeathMenu(void) {
    D_8008640C = 0xFFFF;
    return runLevelFailureMenu();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", showLoadGameFailure);
#else
void showLoadGameFailure(void) {
    runMenuSession(12);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", runLoadGameMenu);
#else
s32 runLoadGameMenu(void) {
    return runMenuSession(10);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", runPauseMenu);
#else
/* the menu in a level */
s32 runPauseMenu(void) {
    return runMenuSession(5);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", showEndCredits);
#else
void showEndCredits(void) {
    runMenuSession(9);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", handleTaskManagerMessage);
#else
extern s32 D_800B779C;
/* the task "Taskman": the processes */
s32 handleTaskManagerMessage(s32 message, s32 a, s32 b) {
    if (message == MSG_INIT) {
        D_800B7798 = 0;
        D_800B779C = -1;
        D_800B7794 = 0;
        D_800B7790 = NULL;
        fillMemoryBytes(D_800B77A0, 0, sizeof(D_800B77A0));
        return TASK_DONE;
    }
    return TASK_IGNORES;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", registerProcess);
#else
/* a new process; -1: no room */
Process* registerProcess(void (*func)(void)) {
    u32 i;
    for (i = 0; i < PROCESSES; i++) {
        if (D_800B77A0[i].func == NULL) {
            break;
        }
    }
    if (i < PROCESSES) {
        Process* p = &D_800B77A0[i];
        fillMemoryBytes(p, 0, sizeof(Process));
        p->func = func;
        D_800B7798++;
        return p;
    }
    return (Process*)-1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", runProcessesAndDispatchFrame);
#else
extern s32 D_800B773C; /* frames */
void runProcessesAndDispatchFrame(void) {
    if (D_800B7798 != 0) {
        for (D_800B7794 = 0; D_800B7794 < PROCESSES; D_800B7794++) {
            Process* p = &D_800B77A0[D_800B7794];
            if (p->func != NULL) {
                D_800B7790 = p;
                (*p->func)();
            }
        }
        sendTaskMessageWithValue(NULL, MSG_FRAME, D_800B7780);
        D_800B773C++;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", runTaskFrame);
#else
void runTaskFrame(void) {
    runProcessesAndDispatchFrame();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", handleEnemyTaskMessage);
#else
#define ACTORS 40
struct List;
extern struct List* D_8007A144; /* those that are there */
extern s32 D_8007A148;          /* what their process returns */
extern Process* D_800B77F8;     /* it */
extern s32 D_800B7804;          /* they stand still */
extern s32 D_800B7818, D_800B820C;
/* four numbers that can be something else for a while (setTemporaryActorVariable): what they are, until when, what they were */
extern s32 D_800B81F8[4], D_800B8214[4], D_800B8224[4];
s32 initializeEnemyTask(void);
s32 shutDownEnemyTask(void);
s32 removeLevelActors(void);
s32 saveActorState(s32 task);
s32 loadActorState(s32 what);
s32 syncHaltedActorBodies(void);
void updateActors(void);
void clearGameFlags(void);
s32 snapshotLevelStartFlags(void);
s32 restoreLevelStartFlags(void);
void despawnActor(Actor* actor, s32 why);
struct List* createObjectList(s32 size, s32 most);
void releaseObjectList(struct List* list);
void* firstListItem(struct List* list);
void* nextListItem(struct List* list);
/* the task "Enemy" */
s32 handleEnemyTaskMessage(s32 message, s32 a, s32 b) {
    s32 r = TASK_IGNORES;
    switch (message) {
    case MSG_BOOT:
        r = initializeEnemyTask();
        break;
    case MSG_QUIT:
        r = shutDownEnemyTask();
        break;
    case MSG_NEW_GAME:
        clearGameFlags();
        break;
    case MSG_LEVEL_END:
        r = removeLevelActors();
        break;
    case MSG_LEVEL:
        D_800B7804 = 0;
        D_800B7818 = 0;
        D_800B820C = 0;
        r = snapshotLevelStartFlags();
        break;
    case MSG_AGAIN:
        r = restoreLevelStartFlags();
        break;
    case MSG_PAUSE:
        D_800B7804 = 1;
        break;
    case MSG_GO_ON:
        D_800B7804 = 0;
        break;
    case MSG_SAVE:
        r = saveActorState(a);
        break;
    case MSG_LOAD:
        r = loadActorState(a);
        break;
    case MSG_LOADED:
        r = syncHaltedActorBodies();
        break;
    }
    return r;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", bufferActivatePress);
#else
extern s32 D_8007A1C0; /* so many frames yet Activate counts for who stands there (evaluateActorScriptCondition): nothing else took it */
extern s32 D_8007A1C4; /* (evaluateActorScriptCondition as well) */
void bufferActivatePress(void) {
    D_8007A1C0 = 3;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", setDialogueSkippedFlag);
#else
void setDialogueSkippedFlag(s32 a) {
    D_8007A1C4 = a;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", suspendActor);
#else
void suspendActor(Actor* actor) {
    actor->stateBefore = actor->state;
    actor->state = 3;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", restorePreviousActorState);
#else
/* and as it was before */
void restorePreviousActorState(Actor* actor) {
    actor->state = actor->stateBefore;
    actor->stateBefore = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", markActorDead);
#else
void markActorDead(Actor* actor) {
    actor->state = 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", getActorBySpawnIndex);
#else
/* who has come from the level's nth spawn */
Actor* getActorBySpawnIndex(s32 n) {
    if (n < 0 || n >= D_8009A9A0->spawnCount) {
        return NULL;
    }
    return D_8009A9A0->spawns[n]->actor;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", initializeEnemyTask);
#else
s32 initializeEnemyTask(void) {
    D_800B77F8 = registerProcess(FN(updateActors));
    D_8007A144 = createObjectList(sizeof(Actor), ACTORS);
    D_8007A148 = 0;
    fillMemoryBytes(D_800B81F8, 0, sizeof(D_800B81F8));
    fillMemoryBytes(D_800B8214, 0, sizeof(D_800B8214));
    fillMemoryBytes(D_800B8224, 0, sizeof(D_800B8224));
    clearGameFlags();
    return TASK_DONE;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", shutDownEnemyTask);
#else
s32 shutDownEnemyTask(void) {
    if (D_8007A144 != NULL) {
        releaseObjectList(D_8007A144);
    }
    D_8007A144 = NULL;
    D_8007A148 = -1;
    return TASK_DONE;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/task", removeLevelActors);
#else
/* all of them go */
s32 removeLevelActors(void) {
    Actor* actor;
    if (D_8007A144 == NULL) {
        return TASK_FAILED;
    }
    firstListItem(D_8007A144);
    while ((actor = nextListItem(D_8007A144)) != NULL) {
        despawnActor(actor, 4);
    }
    fillMemoryBytes(D_800B81F8, 0, sizeof(D_800B81F8));
    fillMemoryBytes(D_800B8214, 0, sizeof(D_800B8214));
    fillMemoryBytes(D_800B8224, 0, sizeof(D_800B8224));
    return TASK_DONE;
}
#endif
