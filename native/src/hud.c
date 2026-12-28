#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"
#include "actor.h"
#include "menu.h"
#include "task.h"
#include "talk.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", clearDialogOverlay);
#else
void resetDialogState(s32 all); /* nothing is said */
s32 clearDialogOverlay(void) {
    D_800B84F4.on = 0;
    resetDialogState(1);
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", drawDialogLine);
#else
void drawOverlayText(s32 font, u8* text, s32 x, s32 y, s32 color);
/* one of them is written, so many lines from below; how many it has */
s32 drawDialogLine(s32 line, s32 how, s32 i, s32 unused, s32 unused2) {
    u8* text = TALK_TEXT(i);
    s32 lines, color;
    if (text == NULL) {
        return 0;
    }
    lines = *text++;
    switch (how) {
    case ANSWER_1:
        color = 1;
        break;
    case ANSWER_2:
        color = 5;
        break;
    case ANSWER_NONE:
        color = 20;
        break;
    default:
        color = 17;
        if (text != NULL && *text == '@') {
            color = 19;
        }
        break;
    }
    if (text != NULL && *text == '@') {
        text++;
    }
    drawOverlayText(FONT_SMALL, text, 10, 218 - line * 12, color);
    return lines;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", updateDialogSelection);
#else
extern s32 D_80086364, D_8008635C; /* a choice's actions and buttons, new (pad.c) */
#define ACTION_4 4
void setDialogueSkippedFlag(s32 a);
s32 hasDialogInputPriority(s32 a);
s32 areDialogAnswersReady(void);
void playDialogSpeechIfChanged(s32 text, s32 answer); /* it is heard */
/* the buttons choose an answer, and which color each has */
void updateDialogSelection(s32 time) {
    Talk* t = &D_800B84F4;
    s32 lines, i;
    if (!t->on || t->wait != 0) {
        return;
    }
    if (t->chosen < 0) {
        if (D_8008635C & BUTTON_UP) {
            if (--t->at < 0) {
                t->at = t->count - 1;
            }
            t->color = ANSWER_1;
        }
        if (D_8008635C & BUTTON_DOWN) {
            if (++t->at >= t->count) {
                t->at = 0;
            }
            t->color = ANSWER_1;
        }
    }
    setDialogueSkippedFlag(0);
    if ((D_80086364 & ACTION_4) | (D_8008635C & BUTTON_CROSS)) {
        if (t->chosen >= 0) {
            t->down = 0;
        } else if (!t->down) {
            t->down = 1;
            if (!t->asks) {
                if (!hasDialogInputPriority(5)) {
                    t->speech = -1;
                    setDialogueSkippedFlag(1);
                }
            } else if (!areDialogAnswersReady()) {
                t->answersNow = 1;
            } else {
                t->time = 0;
                t->color = ANSWER_2;
                t->chosen = t->at;
                playDialogSpeechIfChanged(t->answers[t->at].text, 1);
            }
        }
    } else {
        t->down = 0;
    }
    lines = 0;
    for (i = t->count - 1; i >= 0; i--) {
        Answer* a = &t->answers[i];
        a->color = ANSWER_PLAIN;
        t->blink += time;
        if (i == t->chosen) {
            t->time += time;
            if (t->time > 1024) {
                t->answers[t->at].taken = 1;
            }
            if (t->blink > 614) {
                t->blink = 0;
                t->color ^= ANSWER_2;
            }
            a->color = t->color;
        } else if (i == t->at) {
            if (t->blink >= 820) {
                t->blink = 0;
            }
            a->color = t->color;
        }
        a->lines = *TALK_TEXT(a->text);
        lines += a->lines;
    }
    if (D_80077B34.subtitles) {
        lines += *TALK_TEXT(t->text);
    }
    t->lines = lines;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", drawDialogOverlay);
#else
void claimDialogInput(s32 a);
s32 isDialogLineActive(void);      /* is there still something to be heard? */
void endDialog(s32 a);    /* the talk is over */
void drawDialogBackground(s32 x, s32 y, s32 width, s32 height, s32 green);
/* the texts at the screen's foot, each on its box */
s32 drawDialogOverlay(void) {
    Talk* t = &D_800B84F4;
    s32 answers, line, top, i;
    if (!t->on) {
        return 0;
    }
    if (t->asks) {
        claimDialogInput(1);
    }
    if (t->asks ? t->end < D_8009A9A0->time : !isDialogLineActive()) {
        endDialog(0);
        return 0;
    }
    if (t->chosen >= 0 && t->time >= 2868) {
        t->wait = 2;
        return 0;
    }
    if (t->wait > 0) {
        t->wait--;
        return 0;
    }
    answers = areDialogAnswersReady();
    if (answers) {
        t->answersNow = 1;
    }
    line = t->lines;
    if (D_80077B34.subtitles) {
        s32 lines = drawDialogLine(line, ANSWER_NONE, t->text, 1, t->count);
        drawDialogBackground(8, 209 - line * 12, 304, lines * 12, 0);
        line -= lines;
    }
    top = line;
    for (i = 0; i < t->count && answers; i++) {
        line -= drawDialogLine(line, t->answers[i].color, t->answers[i].text, answers, t->count - i - 1);
    }
    if (i != 0) {
        drawDialogBackground(8, 209 - top * 12, 304, (top - line) * 12, 1);
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", areDialogAnswersReady);
#else
/* are the answers there already? (when it has been said, or by the time that takes; or sooner by the button) */
s32 areDialogAnswersReady(void) {
    if (D_8009A9A0->time >= D_800B84F4.answersAt && (!D_80077B34.speechOn || !isDialogLineActive())) {
        return 1;
    }
    return D_800B84F4.answersNow;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", addDialogAnswer);
#else
extern s32 D_8007774C; /* who has the input: */
#define INPUT_TALK 4
/* one more answer */
void addDialogAnswer(s32 text) {
    if (D_800B84F4.on) {
        D_800B84F4.asks = 1;
        if (D_800B84F4.count < ANSWERS) {
            D_800B84F4.answers[D_800B84F4.count++].text = text;
        }
        D_8007774C = INPUT_TALK;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", extendDialogTimeout);
#else
/* it lasts another second */
void extendDialogTimeout(void) {
    D_800B84F4.end = D_8009A9A0->time + 4096;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", wasDialogAnswerChosen);
#else
/* was that the answer? */
s32 wasDialogAnswerChosen(s32 text) {
    s32 taken = 0;
    s32 i;
    if (D_800B84F4.on) {
        for (i = 0; i < D_800B84F4.count; i++) {
            if (D_800B84F4.answers[i].text == text && D_800B84F4.answers[i].taken) {
                taken = 1;
            }
        }
    }
    return taken;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", markDialogAnswerHandled);
#else
void markDialogAnswerHandled(void* with) {
    if (D_800B84F4.with == with) {
        D_800B84F4.unk3C = 1;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", saveDialogAudioState);
#else
s32 writeTaskSaveRecord(s32 task, void* data, s32 size, s32 what); /* to a saved game, 0: no room; */
s32 readTaskSaveData(void* data, s32 size);                     /* and from there: how much there was */
extern s32 D_8007AAD0;             /* how important the talk is */
extern s32 D_8007A0D4, D_8007A0D8; /* the last piece of music: its track, its number */
extern s32 D_8007A0DC, D_8007A0E0; /* and of speech */
typedef struct {
    /* 0x0 */ s16 important;
    /* 0x2 */ s16 musicTrack, music, speechTrack, speech;
    /* 0xA */ s16 unkA;
} TalkSave; /* size = 0xC */
#define SAVED_TALK 4
s32 saveDialogAudioState(s32 task) {
    TalkSave s;
    s.important = D_8007AAD0;
    s.musicTrack = D_8007A0D4;
    s.music = D_8007A0D8;
    s.speechTrack = D_8007A0DC;
    s.speech = D_8007A0E0;
    s.unkA = 0;
    return writeTaskSaveRecord(task, &s, sizeof(s), SAVED_TALK) != 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", loadDialogAudioState);
#else
extern s32 D_800A2E94, D_8009AE88; /* what is to play (music.h) */
void applyMusicStreamVolume(s32 stream);
void resumeMusicPlayback(void);
void fadeOutCurrentMusic(void);
s32 loadDialogAudioState(s32 what) {
    TalkSave s;
    s.important = D_8007AAD0;
    s.musicTrack = -1;
    s.music = -1;
    s.speechTrack = -1;
    s.speech = -1;
    if (what != SAVED_TALK || readTaskSaveData(&s, sizeof(s)) == 0) {
        return 1;
    }
    D_8007AAD0 = s.important;
    if (s.important != 0) {
        D_8007774C = INPUT_TALK;
    } else {
        D_8007774C = 0;
    }
    D_8007A0D4 = s.musicTrack;
    D_8007A0D8 = s.music;
    D_8007A0DC = s.speechTrack;
    D_8007A0E0 = s.speech;
    D_800A2E94 = s.speech;
    D_8009AE88 = s.music;
    if (D_80077B34.musicOn) {
        resumeMusicPlayback();
    } else {
        fadeOutCurrentMusic();
    }
    applyMusicStreamVolume(0);
    applyMusicStreamVolume(1);
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", drawDialogBackground);
#else
typedef struct {
    u32 tag;
    u8 r, g, b, code;
    s16 x0, y0, x1, y1, x2, y2, x3, y3;
} PolyF4; /* size = 0x18 */
void SetDrawTPage(void* p, s32 drawShown, s32 dither, s32 tpage);
/* a dark box one can see through, blue or green */
void drawDialogBackground(s32 x, s32 y, s32 width, s32 height, s32 green) {
    PolyF4* p = (PolyF4*)D_80088A08;
    void* mode;
    if ((u32)(D_80088A2C - D_80088A08) < sizeof(PolyF4) + 8) {
        return;
    }
    D_80088A08 += sizeof(PolyF4);
    ((u8*)&p->tag)[3] = 5;
    p->code = 0x28;
    x -= 160;
    y -= 120;
    if (green) {
        p->r = 0;
        p->g = 32;
        p->b = 0;
    } else {
        p->r = 0;
        p->g = 0;
        p->b = 32;
    }
    p->x0 = x;
    p->y0 = y;
    p->x1 = x + width;
    p->y1 = y;
    p->x2 = x;
    p->y2 = y + height;
    p->x3 = x + width;
    p->y3 = y + height;
    p->code |= 2;
    AddPrim(D_80088A14, p);
    mode = D_80088A08;
    D_80088A08 += 8;
    SetDrawTPage(mode, 0, 1, 0);
    AddPrim(D_80088A14, mode);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", applyLevelScriptEffect);
#else
extern s32 D_800B6AD8; /* the game is over, and why: */
#define OVER_PLAYS 2
#define OVER_WON 3
s32 createBodyHalo(Body* b, void* owner); /* a halo; -1: there are too many */
void setHaloColorRgb(s32 halo, s32 r, s32 g, s32 b, s32 unused);
void removeBodyHalo(s32 halo);
void setHaloMode(s32 halo, s32 a);
void setHaloSize(s32 halo, s32 size);
Body* getTargetablePlayerBody(void); /* who is played */
void extinguishScriptedPlayerSaber(void);  /* his sword is off, */
void igniteScriptedPlayerSaber(void);  /* and on */
s32 findBodyBoneByKind(Body* b, s32 kind); /* the bone of that kind */
s32 disableChildBones(Body* b, u32 bone); /* what hangs on a bone is not drawn, */
s32 enableBodyBone(Body* b, u32 bone); /* a bone is */
s32 getBoneBoundingSphere(Body* b, s32 bone, SVec* at);
void setEnemyHealthBar(s32 percent);
void showItemHudMessage(s32 item, s32 unused); /* a message (menu3.c) */
void playPlayerSaberImpactEffects(SVec* at, s32 a);      /* sparks */
#define HALO_NONE (-1)
/* something the level's script asks for */
s32 applyLevelScriptEffect(Actor* actor, u32 what, s32 a, s32 b) {
    Body* body = actor->body;
    SVec at;
    switch (what) {
    case 1:
        D_800B6AD8 = OVER_WON;
        break;
    case 2:
        if (body->halo < 0) {
            body->halo = createBodyHalo(body, actor);
            switch (a) {
            case 1:
                setHaloColorRgb(body->halo, 255, 0, 0, 255);
                break;
            case 2:
                setHaloColorRgb(body->halo, 0, 0, 255, 255);
                break;
            case 3:
                setHaloColorRgb(body->halo, 96, 0, 96, 255);
                break;
            case 4:
                setHaloColorRgb(body->halo, 255, 255, 0, 255);
                break;
            case 5:
                setHaloColorRgb(body->halo, 0, 255, 255, 255);
                break;
            }
        }
        break;
    case 3:
        if (body->halo != HALO_NONE) {
            removeBodyHalo(body->halo);
        }
        body->halo = HALO_NONE;
        break;
    case 4:
        setHaloMode(body->halo, a);
        break;
    case 5:
        setHaloSize(body->halo, b);
        break;
    case 8:
        if (getTargetablePlayerBody() == actor->body) {
            extinguishScriptedPlayerSaber();
        } else {
            disableChildBones(actor->body, findBodyBoneByKind(actor->body, 7));
        }
        break;
    case 9:
        if (getTargetablePlayerBody() == actor->body) {
            igniteScriptedPlayerSaber();
        } else {
            enableBodyBone(actor->body, findBodyBoneByKind(actor->body, 8));
        }
        break;
    case 14:
        if (D_800B6AD8 == OVER_PLAYS) {
            D_800B6AD8 = a + 5;
        }
        break;
    case 15:
        setEnemyHealthBar(actor->health * 100 / actor->spawn->unk6);
        break;
    case 17:
        stopSoundChannel(actor->sound);
        break;
    case 18:
        showItemHudMessage(a, 0x4000);
        break;
    case 19:
        getBoneBoundingSphere(actor->body, findBodyBoneByKind(actor->body, a == 0 ? 9 : a == 1 ? 11 : 12), &at);
        playPlayerSaberImpactEffects(&at, b);
        break;
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", handlePlayerStatusMessage);
#else
/* The player's bars: how bright each is, until when it gets (or stays) bright, and what it shows, which follows the
 * truth by one in each frame. They come when something changes and go a while later. */
#define PLAYERS 4
#define WEAPONS 13
typedef struct {
    u8 bits[6];
} Items;
typedef struct {
    /* 0x00 */ s32 health; /* 0..100 */
    /* 0x04 */ s32 force;  /* the same */
    /* 0x08 */ s32 weapon;
    /* 0x0C */ s32 firstWeapon;
    /* 0x10 */ s32 ammo[WEAPONS];
    /* 0x44 */ Items items;
} Status; /* size = 0x4C */
SIZE(Status, 0x4C);
typedef struct {
    Status of[PLAYERS];
} AllStatus;
extern AllStatus D_800B8630;
extern AllStatus D_800B8764; /* as the level began */
extern s32 D_800B8894;       /* who is played, */
extern Status* D_800B2F10;   /* his */
extern s32 D_800B8760;       /* an enemy's health (0: none is shown) */
extern s32 D_800B85FC, D_800B8604, D_800B8600, D_800B8608; /* how bright: health, Force, weapon, the enemy's health; */
extern s32 D_800B860C, D_800B8614, D_800B8610, D_800B8618; /* and how bright they are to be */
extern s32 D_800B8620, D_800B8624, D_800B8628; /* what is shown */
extern s32 D_800B861C;       /* (for the blinking) */
extern s32 D_80077B20, D_80077B24; /* a level's name, a message (menu3.c) */
extern u8 D_8007AB1C[][4];   /* the bars' color, by who is played */
extern s16 D_8007AB04[];     /* the weapons' pictures (0: none) */
#define BAR_BRIGHT 0x3000    /* (more than all: so it stays for a while) */
#define BRIGHT 0x1000
#define PIECE_FRAME 58
#define PIECE_BAR 59
#define PIECE_DIGIT 243
#define BAR_WIDTH 52
void drawOverlaySprite(s32 x, s32 y, s32 wider, s32 piece, u8* color);
void startLevelNameOverlay(void);
void drawFadingLevelName(void);
void drawFadingHudMessage(void);
s32 resetPlayerHealthAndBars(void);
s32 savePlayerStatus(s32 task);
s32 loadPlayerStatus(s32 what);
/* 1: it is as bright as it is to be */
static inline s32 brighten(s32* bright, s32 until, s32 time) {
    if (until >= *bright) {
        *bright += time * 0x4000 >> 12;
        if (*bright >= until) {
            *bright = until;
            return 1;
        }
    } else {
        *bright -= time * 819 >> 12;
        if (*bright < 0) {
            *bright = 0;
        }
    }
    return 0;
}
static inline s32 follow(s32 shown, s32 real) {
    return shown < real ? shown + 1 : real < shown ? shown - 1 : shown;
}
static inline void draw_bar(s32 x, s32 y, s32 part, u8* color) {
    s32 width = part * BAR_WIDTH >> 12;
    if (width < 3) {
        width = 3;
    }
    if (part != 0) {
        drawOverlaySprite(x, y, width - 51, PIECE_BAR, color);
    }
}
/* the task "Player Status" */
s32 handlePlayerStatusMessage(s32 message, s32 a, s32 time) {
    s32 answer = TASK_IGNORES;
    s32 bright;
    u8 color[4];
    switch (message) {
    case MSG_BOOT:
    case MSG_NEW_GAME:
        fillMemoryBytes(&D_800B8630, 0, sizeof(D_800B8630));
        D_800B2F10 = NULL;
        D_800B8894 = -1;
        answer = TASK_DONE;
        break;
    case MSG_QUIT:
    case 19:
        answer = TASK_DONE;
        break;
    case MSG_SAVE:
        answer = savePlayerStatus(a);
        break;
    case MSG_LOAD:
        answer = loadPlayerStatus(a);
        D_80077B20 = 0;
        break;
    case MSG_LEVEL:
        startLevelNameOverlay();
        answer = resetPlayerHealthAndBars();
        D_800B8764 = D_800B8630;
        break;
    case MSG_LEVEL_END:
        resetPlayerHealthAndBars();
        break;
    case MSG_AGAIN:
        D_800B8630 = D_800B8764;
        break;
    case MSG_FRAME:
        D_800B8620 = follow(D_800B8620, D_800B2F10->health);
        D_800B8624 = follow(D_800B8624, D_800B2F10->force);
        D_800B8628 = follow(D_800B8628, D_800B8760);
        D_800B861C += time;
        break;
    case MSG_DRAW:
        answer = TASK_DONE;
        if (D_80077B20 != 0) {
            drawFadingLevelName();
        }
        if (D_80077B24 != 0) {
            drawFadingHudMessage();
        }
        if (D_800B2F10 == NULL) {
            break;
        }
        if (brighten(&D_800B85FC, D_800B860C, time) && D_800B2F10->health >= 16 && D_800B2F10->weapon == 0) {
            D_800B860C = 0;
        }
        if (brighten(&D_800B8604, D_800B8614, time)) {
            D_800B8614 = 0;
        }
        if (brighten(&D_800B8600, D_800B8610, time)) {
            D_800B8610 = 0;
        }
        if (brighten(&D_800B8608, D_800B8618, time) && D_800B8760 == 0) {
            D_800B8618 = 0;
        }
        bright = D_800B85FC;
        if (bright != 0) {
            u8* c = D_8007AB1C[D_800B8894];
            s32 part, red, green;
            if (bright > BRIGHT) {
                bright = BRIGHT;
            }
            if (D_800B2F10->health < 16) {
                /* it blinks */
                s32 sine = lookupFixedSine(D_800B861C & 0xFFF);
                color[0] = (((ABS(sine) - 1) >> 5) + 20) * bright >> 12;
                color[1] = c[1] * bright >> 11;
                color[2] = c[2] * bright >> 11;
            } else {
                color[0] = c[0] * bright >> 12;
                color[1] = c[1] * bright >> 12;
                color[2] = c[2] * bright >> 12;
            }
            drawOverlaySprite(20, 208, 0, PIECE_FRAME, color);
            /* green when all is well, then yellow, then red */
            part = (D_800B8620 << 12) / 100;
            if (part >= 2048) {
                red = (4096 - (part - 2048) * 2) >> 4;
                red = red > 255 ? 255 : red < 0 ? 0 : red;
                green = 127;
            } else {
                green = part * 2 >> 4;
                green = green > 255 ? 255 : green < 0 ? 0 : green;
                red = 127;
            }
            color[0] = red * bright >> 12;
            color[1] = green * bright >> 12;
            color[2] = 0;
            draw_bar(25, 210, part, color);
        }
        if (D_800B8604 != 0 && (u32)D_800B8894 < 2) {
            u8* c = D_8007AB1C[D_800B8894];
            bright = D_800B8604 > BRIGHT ? BRIGHT : D_800B8604;
            color[0] = c[0] * bright >> 12;
            color[1] = c[1] * bright >> 12;
            color[2] = c[2] * bright >> 12;
            drawOverlaySprite(20, 194, 0, PIECE_FRAME, color);
            color[0] = 0;
            color[1] = 0;
            color[2] = bright * 255 >> 12;
            draw_bar(25, 196, (D_800B8624 << 12) / 100, color);
        }
        if (D_800B8600 != 0 && D_800B2F10->weapon > 0) {
            s32 picture;
            bright = D_800B8600 > BRIGHT ? BRIGHT : D_800B8600;
            color[0] = color[1] = color[2] = bright * 200 >> 12;
            picture = D_8007AB04[D_800B2F10->weapon];
            if (picture != 0) {
                drawOverlaySprite(260, 208, 0, picture, color);
            }
            if (D_800B2F10->weapon != 1 && D_800B2F10->weapon != 9) {
                s32 ammo = D_800B2F10->ammo[D_800B2F10->weapon];
                if (ammo > 0) {
                    s32 x = 251;
                    color[0] = bright * 20 >> 12;
                    color[1] = bright * 150 >> 12;
                    color[2] = bright * 20 >> 12;
                    do {
                        drawOverlaySprite(x, 212, 0, PIECE_DIGIT + ammo % 10, color);
                        x -= 8;
                        ammo /= 10;
                    } while (ammo != 0);
                }
            }
        }
        if (D_800B8608 != 0) {
            bright = D_800B8608 >= BRIGHT ? BRIGHT - 1 : D_800B8608;
            color[0] = color[1] = color[2] = bright >> 4;
            drawOverlaySprite(140, 20, 0, PIECE_FRAME, color);
            color[0] = bright * 255 >> 12;
            color[1] = 0;
            color[2] = 0;
            draw_bar(145, 22, (D_800B8628 << 12) / 100, color);
        }
        break;
    }
    return answer;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", resetPlayerHealthAndBars);
#else
/* all are well */
s32 resetPlayerHealthAndBars(void) {
    D_800B8630.of[0].health = 100;
    D_800B8630.of[1].health = 100;
    D_800B8630.of[2].health = 100;
    D_800B8630.of[3].health = 100;
    D_800B8620 = 100;
    D_800B860C = 0;
    D_800B85FC = 0;
    D_800B8614 = 0;
    D_800B8604 = 0;
    D_800B8618 = 0;
    D_800B8608 = 0;
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", setStatusBarsVisible);
#else
extern s32 D_800B85E8, D_800B85EC, D_800B85F0, D_800B85F4; /* D_800B860C and so on, meanwhile */
/* the bars go for a while (while there are black bars above and below the picture), and come back */
void setStatusBarsVisible(s32 on) {
    if (on) {
        D_800B860C = D_800B85E8;
        D_800B8614 = D_800B85EC;
        D_800B8618 = D_800B85F0;
        D_800B8610 = D_800B85F4;
    } else {
        D_800B85E8 = D_800B860C;
        D_800B85EC = D_800B8614;
        D_800B85F0 = D_800B8618;
        D_800B85F4 = D_800B8610;
        D_800B860C = 0;
        D_800B85FC = 0;
        D_800B8604 = 0;
        D_800B8614 = 0;
        D_800B8608 = 0;
        D_800B8600 = 0;
        D_800B8618 = 0;
        D_800B8610 = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", switchPlayerInventory);
#else
extern Items D_800B7D12; /* what the one who is played has, in the game's flags */
/* somebody else is played */
void switchPlayerInventory(s32 who) {
    D_800B8894 = who;
    if (D_800B2F10 != NULL) {
        D_800B2F10->items = D_800B7D12;
    }
    D_800B2F10 = &D_800B8630.of[who];
    D_800B7D12 = D_800B2F10->items;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", savePlayerStatus);
#else
#define SAVED_STATUS 1
s32 savePlayerStatus(s32 task) {
    return writeTaskSaveRecord(task, &D_800B8630, sizeof(D_800B8630), SAVED_STATUS) != 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", loadPlayerStatus);
#else
s32 loadPlayerStatus(s32 what) {
    if (what != SAVED_STATUS) {
        return 1;
    }
    return readTaskSaveData(&D_800B8630, sizeof(D_800B8630)) == 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", tryCollectHealth);
#else
#define ITEM_HEALTH 13     /* 25, */
#define ITEM_ALL_HEALTH 14 /* 100 */
s32 isLastHudMessageItem(s32 item); /* was that the last message? */
void setPlayerHealth(s32 health);
void restorePlayerHealth(s32 more);
/* is it picked up? Not if he is well. */
s32 tryCollectHealth(s32 item) {
    if (D_800B2F10->health >= 100) {
        if (!isLastHudMessageItem(13)) {
            showItemHudMessage(13, 0x4000);
        }
        return 0;
    }
    switch (item) {
    case ITEM_HEALTH:
        showItemHudMessage(10, 0x4000);
        restorePlayerHealth(25);
        break;
    case ITEM_ALL_HEALTH:
        showItemHudMessage(11, 0x4000);
        setPlayerHealth(100);
        break;
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", collectWeaponAmmo);
#else
#define ITEM_WEAPONS 17 /* the first; weapon 2 */
extern s32 D_8007AB2C[]; /* what is in them */
void addWeaponAmmo(s32 weapon, s32 more);
s32 collectWeaponAmmo(s32 item) {
    addWeaponAmmo(item - 15, D_8007AB2C[item - ITEM_WEAPONS]);
    showItemHudMessage(item - 3, 0x4000);
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", setPlayerHealth);
#else
void setPlayerHealth(s32 health) {
    D_800B860C = BAR_BRIGHT;
    D_800B2F10->health = health;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", setPlayerHealthAndDisplay);
#else
void setPlayerHealthAndDisplay(s32 health) {
    D_800B8620 = health;
    D_800B860C = BAR_BRIGHT;
    D_800B2F10->health = health;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", decreasePlayerHealth);
#else
void decreasePlayerHealth(s32 less) {
    D_800B2F10->health -= less;
    if (D_800B2F10->health < 0) {
        D_800B2F10->health = 0;
    }
    D_800B860C = BAR_BRIGHT;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", restorePlayerHealth);
#else
void restorePlayerHealth(s32 more) {
    D_800B2F10->health += more;
    if (D_800B2F10->health > 100) {
        D_800B2F10->health = 100;
    }
    D_800B860C = BAR_BRIGHT;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", setStatusWeapon);
#else
void setStatusWeapon(s32 weapon) {
    if (D_800B2F10->weapon != weapon) {
        D_800B8610 = BAR_BRIGHT;
    }
    D_800B2F10->weapon = weapon;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", addWeaponAmmo);
#else
void addWeaponAmmo(s32 weapon, s32 more) {
    D_800B8610 = BAR_BRIGHT;
    D_800B2F10->ammo[weapon] += more;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", spendWeaponAmmo);
#else
void spendWeaponAmmo(s32 weapon, s32 less) {
    D_800B8610 = BAR_BRIGHT;
    D_800B2F10->ammo[weapon] -= less;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", setPlayerForceMeter);
#else
void setPlayerForceMeter(s32 force) {
    D_800B8624 = force;
    D_800B8614 = BAR_BRIGHT;
    D_800B2F10->force = force;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", setEnemyHealthBar);
#else
/* an enemy's health is shown (0: not any more) */
void setEnemyHealthBar(s32 percent) {
    if (percent < 0) {
        percent = 0;
    } else if (percent > 100) {
        percent = 100;
    }
    D_800B8760 = percent;
    if (percent != 0) {
        D_800B8618 = BAR_BRIGHT;
    } else {
        if (D_800B8608 > BRIGHT) {
            D_800B8608 = BRIGHT;
        }
        D_800B8618 = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", createObjectList);
#else
#define FREE_NODE ((ListNode*)-1)
#define NODE_AFTER(N, SIZE) ((ListNode*)((u8*)(N) + (SIZE) + sizeof(ListNode)))
/* a new list, with room for so many things of that size */
List* createObjectList(s32 size, s32 count) {
    List* list = allocateGameMemory((size + sizeof(ListNode)) * count + sizeof(List));
    ListNode* n = (ListNode*)(list + 1);
    s32 i;
    list->self = (s32)list;
    list->first = NULL;
    list->at = NULL;
    list->unk14 = 0;
    list->size = size;
    list->count = count;
    for (i = 0; i < count; i++) {
        n->next = FREE_NODE;
        n = NODE_AFTER(n, size);
    }
    return list;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", releaseObjectList);
#else
/* A list goes. A copy's `self` is less than 0, and it stays, as it is no block of the heap's. (But so is an address on the
 * PlayStation: none ever goes. The port's have bit 30 instead of the top one, and a copy's has not.) */
#ifdef TPM_PORT
#define LESS_THAN_0(SELF) ((SELF) < 0 || ((SELF) & 0x40000000))
#else
#define LESS_THAN_0(SELF) ((SELF) < 0)
#endif
void releaseObjectList(List* list) {
    if (!LESS_THAN_0(list->self)) {
        list->self = 0;
        freeGameMemory(list);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", copyListCursor);
#else
/* to go through a list from where it is while others do, too */
List* copyListCursor(List* list, List* copy) {
    list = ADDR24(list);
    *copy = *list;
    copy->self = -(s32)list;
    return copy;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", prependListItem);
#else
/* a new thing in a list, the first one now; NULL: there is no room */
void* prependListItem(List* list) {
    ListNode* n = (ListNode*)(list + 1);
    s32 i = 0;
    while (n->next != FREE_NODE) {
        n = NODE_AFTER(n, list->size);
        if (++i >= list->count) {
            return NULL;
        }
    }
    n->next = list->first;
    list->first = n;
    return n + 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", firstListItem);
#else
/* from the first one on (its result only makes sense if there is one) */
void* firstListItem(List* list) {
    list->at = list->first;
    return list->at + 1;
}
#endif

/* the next one of a list (what follows its link), NULL at the end; then it starts again */
void* nextListItem(List* list) {
    ListNode* n = list->at;
    if (n != NULL) {
        list->at = n->next;
        return n + 1;
    }
    list->at = list->first;
    return NULL;
}

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/hud", removeListItem);
#else
/* one goes */
void removeListItem(List* list, void* one) {
    ListNode* n = (ListNode*)one - 1;
    if (list == NULL || one == NULL) {
        return;
    }
    if (list->first == n) {
        list->first = n->next;
    } else {
        ListNode* before = list->first;
        while (before->next != n) {
            before = before->next;
        }
        before->next = n->next;
    }
    if (list->at == n) {
        list->at = n->next;
    }
    n->next = FREE_NODE;
}
#endif
