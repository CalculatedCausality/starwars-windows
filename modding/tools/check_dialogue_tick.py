"""Compare the Windows dialogue tick with the recovered HUD, without game data."""
from pathlib import Path
import re
import subprocess
import tempfile


NATIVE = Path(__file__).resolve().parents[2] / "native"


def functions(source, names):
    text = (NATIVE / source).read_text()
    for name in names.split():
        match = re.search(rf"^(?:static (?:inline )?)?(?:void|int|s32|ScriptStep\*) "
                          rf"{name}\([^;\n]*\) *\{{.*?^\}}", text, re.M | re.S)
        if not match:
            raise ValueError(f"Cannot extract {source}: {name}")
        yield match[0]


def constants(source, names):
    text = (NATIVE / source).read_text()
    for name in names.split():
        yield re.search(rf"^#define {name}\s+.*$", text, re.M)[0]


PRELUDE = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define COMMON_H
#define GAME_H
#define AT(...)
#define SIZE(...)
typedef int s32;
typedef short s16;
typedef signed char s8;
typedef unsigned char u8;
typedef unsigned short u16;
#include "include/talk.h"
typedef struct { int time; TalkText *dialogueIndex; u8 *dialogueText; } Level;
static TalkText texts[12];
static u8 strings[12][8];
static Level level={0,texts,&strings[0][0]}, *D_8009A9A0=&level;
#define OR_RAM(p) (p)
Talk D_800B84F4;
int D_8007AAD0,D_8007774C,D_80086364,D_8008635C;
static struct { int subtitles,speechOn; } D_80077B34;
static int skipped,stream,drawn;
static void setDialogueSkippedFlag(int n){ skipped=n; }
static void beginPlayerSpeech(int n){}
static void startSpeechStream(int id,int *over){ stream=id; *over=0; }
static void clearLevelCameraOverride(void){}
static void overrideLevelCamera(int camera){}
static int drawDialogLine(int line,int how,int id,int unused,int remaining){
    drawn++;
    return *TALK_TEXT(id);
}
static void drawDialogBackground(int x,int y,int w,int h,int green){}
typedef struct { int attackIdle; } Player;
static unsigned ticks,inputCapacity;
static int restoring,recording,stickX,stickY;
"""

TESTS = r"""
#include "dialogue_tick.h"
#define T D_800B84F4
static const char *scenario;
static int frame;
#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"%s frame %d line %d: %s (at=%d chosen=%d time=%d wait=%d ready=%d)\n", \
        scenario,frame,__LINE__,#expr,T.at,T.chosen,T.time,T.wait,T.answersNow); \
    exit(1); } } while(0)

// Save all observable HUD side effects before running the second path.
typedef struct { Talk talk; int priority,owner,skip,audio; } State;
static State state(void){ return (State){T,D_8007AAD0,D_8007774C,skipped,stream}; }
static void restore(State s){
    T=s.talk; D_8007AAD0=s.priority; D_8007774C=s.owner; skipped=s.skip; stream=s.audio;
}
static int previousActions,previousButtons;
static void start(const char *name,int count,int speech){
    scenario=name; frame=0;
    recording=restoring=previousActions=previousButtons=0;
    restore((State){0});
    CHECK(!dialogueTick(0,0,136)); // released controls between scenarios
    level.time=0;
    D_80077B34.subtitles=1; D_80077B34.speechOn=speech;
    resetDialogState(1);
    CHECK(beginOrRefreshDialogLine(&level,-1,0,0));
    for(int i=1;i<=count;i++)addDialogAnswer(i);
}
static void compare(int actions,int buttons,int delta){
    frame++;
    level.time+=delta;
    State before=state();
    D_80086364=(actions&~previousActions)&ACTION_USE;
    D_8008635C=buttons&~previousButtons;
    previousActions=actions; previousButtons=buttons;
    drawn=0;
    updateDialogSelection(delta);
    drawDialogOverlay();
    State expected=state();
    restore(before);
    D_80086364=D_8008635C=0;
    CHECK(dialogueTick(actions,buttons,delta)==(before.talk.on && before.talk.asks));
    // Talk is zero-initialised, including its host pointer alignment padding.
    CHECK(!memcmp(&expected.talk,&T,sizeof T));
    CHECK(expected.priority==D_8007AAD0 && expected.owner==D_8007774C);
    CHECK(expected.skip==skipped && expected.audio==stream);
}
static void controls(void){
    start("hidden wrap and independent confirm",10,1);
    CHECK(ANSWERS==9 && T.count==9 && T.answers[8].text==9);
    compare(0,BUTTON_UP,136);
    CHECK(T.at==8 && !T.answersNow && drawn==1);
    compare(0,BUTTON_UP,137);
    CHECK(T.at==8);
    compare(0,BUTTON_DOWN,136);
    CHECK(T.at==0);
    compare(ACTION_USE,BUTTON_DOWN,137);
    CHECK(T.answersNow && T.chosen==-1 && drawn==10);
    compare(ACTION_USE,0,136);
    compare(ACTION_USE,BUTTON_DOWN,137);
    CHECK(T.at==1 && T.chosen==-1);
    compare(ACTION_USE,BUTTON_CROSS,136);
    CHECK(T.chosen==1 && stream==texts[2].speech && isPlayerDialogAnswerActive());
    compare(0,BUTTON_UP,137);
    CHECK(T.at==1 && T.chosen==1 && !T.answers[1].taken);
    compare(0,0,1024-T.time);
    CHECK(!wasDialogAnswerChosen(2));
    compare(0,BUTTON_DOWN,1);
    CHECK(wasDialogAnswerChosen(2) && !wasDialogAnswerChosen(1) && T.at==1);
    T.answerSpeech=-1;
    CHECK(!isPlayerDialogAnswerActive());

    start("speech and reading time both gate answers",2,1);
    compare(0,0,T.answersAt);
    CHECK(!T.answersNow && drawn==1);
    T.speech=-1;
    compare(0,0,136);
    CHECK(T.answersNow && drawn==3);
    start("expiry after selection",2,1);
    T.answersNow=1; T.end=136;
    compare(0,0,136);
    CHECK(T.on);
    compare(ACTION_USE,0,137);
    CHECK(!T.on && stream==texts[1].speech && !D_8007AAD0);
    start("non-question skip",0,1);
    compare(ACTION_USE,0,136);
    CHECK(skipped && !T.on);
}
static void timing(void){
    start("silent answer and next prompt",2,0);
    compare(0,0,T.answersAt-1);
    CHECK(!T.answersNow);
    compare(0,BUTTON_CROSS,1);
    CHECK(T.chosen==0 && isPlayerDialogAnswerActive());
    compare(0,0,2046);
    CHECK(isPlayerDialogAnswerActive() && wasDialogAnswerChosen(1));
    compare(0,0,1);
    CHECK(!isPlayerDialogAnswerActive());
    compare(0,0,819);
    CHECK(T.time==2867 && !T.wait && drawn==3);
    compare(0,0,1);
    CHECK(T.wait==2 && !drawn);
    compare(0,0,136);
    CHECK(T.wait==2 && !drawn);
    markDialogAnswerHandled(&level);
    CHECK(beginOrRefreshDialogLine(&level,-1,3,0));
    addDialogAnswer(4);
    addDialogAnswer(4);
    CHECK(T.wait==2 && T.chosen==-1 && !wasDialogAnswerChosen(4));
    compare(ACTION_USE,0,136);
    CHECK(T.wait==1 && !T.answersNow && !drawn);
    compare(0,BUTTON_DOWN,137);
    CHECK(!T.wait && !T.at && !drawn);
    compare(0,0,136);
    CHECK(drawn==1);
    compare(0,BUTTON_UP,T.answersAt-level.time);
    CHECK(T.at==1 && T.answersNow && drawn==3);
    compare(ACTION_USE,0,1025);
    CHECK(T.chosen==1 && wasDialogAnswerChosen(4));
}

static void recorded(unsigned i,int actions,int buttons,int delta){
    ticks=i; frame=i;
    Player p={1};
    int block=0;
    recordInput(i,&actions,&buttons,&block,&p);
    level.time+=delta;
    CHECK(dialogueTick(actions,buttons,delta));
}
static void replay(void){
    InputFrame old[]={
        {.actions=ACTION_USE,.buttons=BUTTON_CROSS,.combo=COMBO_ATTACK,.pad=1},
        {.actions=ACTION_USE,.buttons=BUTTON_CROSS,.combo=COMBO_SHOCK},
        {.actions=ACTION_USE,.buttons=BUTTON_CROSS,.combo=COMBO_WIDE_DISTANCE},
        {0}
    };
    inputCapacity=4;
    inputs=malloc(sizeof old);
    CHECK(inputs);
    memcpy(inputs,old,sizeof old);
    State saved={0};
    for(int pass=0;pass<2;pass++){
        start(pass?"restored mixed save":"append to legacy save",2,0);
        restoring=1;
        recorded(0,0,0,136);
        CHECK(T.answersNow && T.chosen==-1 && !D_80086364);
        recorded(1,0,0,137);
        recorded(2,0,0,136);
        CHECK(T.chosen==-1);
        recorded(3,0,0,137);
        restoring=pass; recording=!pass;
        recorded(4,pass?0:ACTION_USE,pass?0:BUTTON_DOWN,136);
        CHECK(T.chosen==1 && T.at==1);
        recorded(5,pass?0:ACTION_USE,0,2868-136);
        CHECK(T.wait==2);
        CHECK(!memcmp(old,inputs,sizeof old));
        CHECK(inputs[4].combo==(COMBO_ATTACK|COMBO_DIALOG));
        CHECK(inputs[5].combo==(COMBO_ATTACK|COMBO_DIALOG));
        if(!pass)saved=state();
        else CHECK(!memcmp(&saved.talk,&T,sizeof T));
    }
    start("legacy chosen timeout remains unchanged",1,0);
    restoring=1;
    T.answersNow=1;
    recorded(0,0,0,2868);
    CHECK(T.chosen==0 && T.time==2868 && !T.wait);
    CHECK(!memcmp(old,inputs,sizeof old));
    start("legacy Use without Cross cannot confirm",1,0);
    restoring=1;
    inputs[0].buttons=0;
    T.answersNow=1;
    recorded(0,0,0,136);
    CHECK(T.chosen==-1 && !D_80086364);
    free(inputs);
}
int main(void){
    for(int i=0;i<12;i++){
        texts[i]=(TalkText){100+i,i*8};
        strings[i][0]=1;
        strcpy((char *)strings[i]+1,i==2?"@test":"test");
    }
    controls();
    timing();
    replay();
    puts("Dialogue tick: recovered HUD ordering, input, timing and mixed replay passed");
}
"""


def main():
    save = (NATIVE / "save.h").read_text()
    source = "\n".join([
        PRELUDE,
        *constants("include/menu.h", "BUTTON_UP BUTTON_DOWN BUTTON_CROSS"),
        *constants("include/player.h", "ACTION_USE"),
        *constants("src/hud.c", "ACTION_4"),
        save[save.index("typedef struct {s8 x,y;"):save.index("typedef struct {\n    unsigned version")],
        "static InputFrame *inputs;",
        *functions("save.h", "recordInput replayEffect"),
        *functions("src/actor6.c", """
            claimDialogInput releaseDialogInput hasDialogInputPriority resetDialogState
            isDialogLineActive isPlayerDialogAnswerActive playDialogSpeechIfChanged
            beginOrRefreshDialogLine endDialog
        """),
        *functions("src/hud.c", """
            addDialogAnswer wasDialogAnswerChosen markDialogAnswerHandled
            areDialogAnswersReady updateDialogSelection drawDialogOverlay
        """),
        TESTS,
    ])
    with tempfile.TemporaryDirectory(prefix="dialogue-tick-") as tmp:
        exe = Path(tmp) / "check"
        subprocess.run(["cc", "-std=c11", "-Wall", "-Werror", "-I", str(NATIVE),
                        "-x", "c", "-", "-o", str(exe)], input=source, text=True, check=True)
        subprocess.run([exe], check=True)


if __name__ == "__main__":
    main()
