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
int D_8007AAD0,D_8007774C;
static int referenceActions,referenceButtons;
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

MOUSE = r"""
#include "reply_mouse.h"
typedef int HWND,UINT,WPARAM,LPARAM;
typedef struct {int x,y;} POINT;
typedef struct {int left,top,right,bottom;} RECT;
enum { WM_MOUSEMOVE,WM_LBUTTONDOWN,WM_LBUTTONUP,WM_CAPTURECHANGED,WM_KILLFOCUS,WM_CANCELMODE };
static int following=1,route,cinematicBars,captured;
static RECT client={0,0,320,240};
#ifndef __EMSCRIPTEN__
static POINT replyScreen;
#endif
static int arrow;
#define SetCursor(c) (arrow=1)
#define LOWORD(l) ((l)&65535)
#define HIWORD(l) ((l)>>16)
#define ClientToScreen(hwnd,p) 1
#define GetClientRect(hwnd,p) (*(p)=client,1)
#define SetCapture(hwnd) (captured=1)
"""

TESTS = r"""
#include "dialogue_tick.h"
MOUSE_SOURCE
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
static void checkState(State expected){
    // Talk is zero-initialised, including its host pointer alignment padding.
    CHECK(!memcmp(&expected.talk,&T,sizeof T));
    CHECK(expected.priority==D_8007AAD0 && expected.owner==D_8007774C);
    CHECK(expected.skip==skipped && expected.audio==stream);
}
#define COMPARE_CALL(reference,actual) do { \
    State beforeCall=state(); reference; State afterCall=state(); \
    restore(beforeCall); actual; checkState(afterCall); \
} while(0)
static void addAnswer(int text){
    COMPARE_CALL(hud_addDialogAnswer(text),addDialogAnswer(text));
}
static int chosen(int text){
    int result=wasDialogAnswerChosen(text);
    CHECK(result==hud_wasDialogAnswerChosen(text));
    return result;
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
    for(int i=1;i<=count;i++)addAnswer(i);
}
static void compare(int actions,int buttons,int delta){
    frame++;
    level.time+=delta;
    State before=state();
    int legacy=restoring && !(inputs[ticks].combo&COMBO_DIALOG);
    referenceActions=legacy?0:(actions&~previousActions)&ACTION_USE;
    referenceButtons=buttons&~previousButtons;
    if(!T.asks)referenceButtons&=BUTTON_CROSS;
    previousActions=actions; previousButtons=buttons;
    drawn=0;
    if(legacy && T.on){
        // Old saves performed the expiry and wait checks before selection.
        if(T.asks){
            claimDialogInput(1);
            if(hud_areDialogAnswersReady())T.answersNow=1;
        }
        if(T.asks?T.end<level.time:!isDialogLineActive())endDialog(0);
        else if(T.wait>0)T.wait--;
        else hud_updateDialogSelection(delta);
    }else{
        hud_updateDialogSelection(delta);
        hud_drawDialogOverlay();
    }
    State expected=state();
    restore(before);
    referenceActions=referenceButtons=0;
    CHECK(dialogueTick(actions,buttons,delta)==(before.talk.on && before.talk.asks));
    checkState(expected);
    CHECK(areDialogAnswersReady()==hud_areDialogAnswersReady());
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
    CHECK(!chosen(2));
    compare(0,BUTTON_DOWN,1);
    CHECK(chosen(2) && !chosen(1) && T.at==1);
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
    start("priority blocks skip",0,1);
    claimDialogInput(5);
    compare(0,BUTTON_CROSS|BUTTON_UP,136);
    CHECK(!skipped && T.on && !T.at);
    compare(0,0,137);
    releaseDialogInput(5);
    compare(0,BUTTON_CROSS,136);
    CHECK(skipped && !T.on);
    start("extended timeout without subtitles",2,0);
    D_80077B34.subtitles=0;
    level.time=300;
    COMPARE_CALL(hud_extendDialogTimeout(),extendDialogTimeout());
    CHECK(T.end==4396);
    compare(0,0,4096);
    CHECK(T.on && T.lines==2);
    compare(0,0,1);
    CHECK(!T.on);
    addAnswer(3);
    CHECK(!T.count && !T.asks);
    T.count=1; T.answers[0].taken=1;
    CHECK(!chosen(1));
}
static void timing(void){
    start("silent answer and next prompt",2,0);
    compare(0,0,T.answersAt-1);
    CHECK(!T.answersNow);
    compare(0,BUTTON_CROSS,1);
    CHECK(T.chosen==0 && isPlayerDialogAnswerActive());
    compare(0,0,2046);
    CHECK(isPlayerDialogAnswerActive() && chosen(1));
    compare(0,0,1);
    CHECK(!isPlayerDialogAnswerActive());
    compare(0,0,819);
    CHECK(T.time==2867 && !T.wait && drawn==3);
    compare(0,0,1);
    CHECK(T.wait==2 && !drawn);
    compare(0,0,136);
    CHECK(T.wait==2 && !drawn);
    COMPARE_CALL(hud_markDialogAnswerHandled(&T),markDialogAnswerHandled(&T));
    CHECK(!T.answerHandled);
    COMPARE_CALL(hud_markDialogAnswerHandled(&level),markDialogAnswerHandled(&level));
    CHECK(T.answerHandled);
    CHECK(beginOrRefreshDialogLine(&level,-1,3,0));
    addAnswer(4);
    addAnswer(4);
    CHECK(T.wait==2 && T.chosen==-1 && !chosen(4));
    compare(ACTION_USE,0,136);
    CHECK(T.wait==1 && !T.answersNow && !drawn);
    compare(0,BUTTON_DOWN,137);
    CHECK(!T.wait && !T.at && !drawn);
    compare(0,0,136);
    CHECK(drawn==1);
    compare(0,BUTTON_UP,T.answersAt-level.time);
    CHECK(T.at==1 && T.answersNow && drawn==3);
    compare(ACTION_USE,0,1025);
    CHECK(T.chosen==1 && chosen(4));
}

static void recorded(unsigned i,int actions,int buttons,int delta){
    ticks=i; frame=i;
    Player p={1};
    int block=0;
    recordInput(i,&actions,&buttons,&block,&p);
    CHECK(T.on && T.asks);
    compare(actions,buttons,delta);
}
static void pointer(void){
    start("reply rows",4,1);
    strings[2][0]=2;
    CHECK(replyAt(&T,10,149,320,240,0)==-1);
    T.answersNow=1;
    CHECK(replyAt(&T,8,148,320,240,0)==-1);
    CHECK(replyAt(&T,7,149,320,240,0)==-1);
    CHECK(replyAt(&T,8,149,320,240,0)==0);
    CHECK(replyAt(&T,311,160,320,240,0)==0);
    CHECK(replyAt(&T,312,160,320,240,0)==-1);
    CHECK(replyAt(&T,8,161,320,240,0)==1);
    CHECK(replyAt(&T,8,184,320,240,0)==1);
    CHECK(replyAt(&T,8,185,320,240,0)==2);
    CHECK(replyAt(&T,8,208,320,240,0)==3);
    CHECK(replyAt(&T,8,209,320,240,0)==-1);
    CHECK(replyAt(&T,8,209,0,0,0)==-1);
    CHECK(replyAt(&T,300,482,1280,720,0)==0);
    CHECK(replyAt(&T,300,483,1280,720,0)==1);
    CHECK(replyAt(&T,600,966,2560,1440,0)==1);
    CHECK(replyAt(&T,320,338,844,390,0)==3);
    CHECK(replyAt(&T,320,345,844,390,0)==-1);
    CHECK(replyAt(&T,20,716,1920,720,1)==-1);
    CHECK(replyAt(&T,352,715,1920,720,1)==3);
    CHECK(replyAt(&T,352,716,1920,720,1)==-1);
    CHECK(replyAt(&T,10,209,320,241,1)==3);
    CHECK(replyAt(&T,10,210,320,241,1)==-1);
    T.wait=1;CHECK(replyAt(&T,8,149,320,240,0)==-1);T.wait=0;
    // A held combat press and motion with the button down cannot select.
    T.asks=0;
    CHECK(!replyEvent(1,WM_LBUTTONDOWN,1,10+(180<<16)));
    mouse.clicks=mouse.left=mouse.aiming=1;
    T.asks=1;
    resetCombatMouse();
    CHECK(!mouse.clicks && !mouse.left && arrow && mouse.centre);
#ifndef __EMSCRIPTEN__
    replyScreen=(POINT){10,180};
#endif
    CHECK(replyEvent(1,WM_LBUTTONDOWN,1,10+(180<<16)));
    replyEvent(1,WM_MOUSEMOVE,0x10001,10+(190<<16));
    int a=0,b=0;
    replyButtons(1,&a,&b);CHECK(!b);
    replyEvent(1,WM_LBUTTONUP,0,0);
    replyEvent(1,WM_MOUSEMOVE,0x10002,10+(192<<16));
    replyButtons(1,&a,&b);CHECK(!b);
    CHECK(replyEvent(1,WM_LBUTTONDOWN,1,10+(148<<16)) && captured);
    replyEvent(1,WM_LBUTTONUP,0,0);
    replyButtons(1,&a,&b);CHECK(!b);
    // Only the final real motion matters. A repeated position after a key
    // or a resize cannot drag focus back to the pointer.
    replyEvent(1,WM_MOUSEMOVE,0x10000,10+(170<<16));
    replyEvent(1,WM_MOUSEMOVE,0x10000,10+(200<<16));
    replyButtons(1,&a,&b);CHECK(b==BUTTON_UP);compare(0,b,136);
    CHECK(T.at==3 && T.chosen==-1);
    compare(0,BUTTON_DOWN,136);CHECK(T.at==0);
    client=(RECT){0,0,640,480};
    replyEvent(1,WM_MOUSEMOVE,0,10+(200<<16));
    b=0;replyButtons(1,&a,&b);CHECK(!b);compare(0,b,136);
    replyEvent(1,WM_MOUSEMOVE,0x10000,40+(390<<16));
    b=BUTTON_DOWN;replyButtons(1,&a,&b);compare(0,b,136);
    CHECK(T.at==1 && !replyMouse.count);
    replyEvent(1,WM_MOUSEMOVE,0x10000,40+(401<<16));
    b=0;replyButtons(0,&a,&b);CHECK(!b && !replyMouse.count);
    // An actual click without prior motion, even across multiple rows.
    // The resulting frames replay through recordInput and the recovered HUD.
    for(int n=1;n<=4;n++)for(int index=0;index<n;index++){
        State end={0};
        for(int pass=0;pass<2;pass++){
            start("mouse recording and restore",n,1);
            T.answersNow=1;
            recording=!pass;restoring=pass;
            if(!pass){
                int y=208-12*(n-1-index+(index==0 && n>=2));
                CHECK(replyEvent(1,WM_LBUTTONDOWN,1,30+((2*y)<<16)));
                replyEvent(1,WM_LBUTTONUP,0,0);
                replyEvent(1,WM_MOUSEMOVE,0x10000,35+(415<<16));
            }
            for(int i=0;i<12;i++){
                // Enter on the intermediate row must not commit it.
                int distant=!pass && n==4 && index==2;
                b=distant && i==1 ? BUTTON_CROSS : 0;
                a=distant && i==2 ? ACTION_USE : 0;
                if(a)b=BUTTON_UP;
                replyButtons(!pass,&a,&b);
                if(distant && i==1)CHECK(T.at==1 && !b && T.chosen==-1);
                CHECK(!a);
                CHECK(!(b&~(BUTTON_UP|BUTTON_DOWN|BUTTON_CROSS)));
                recorded(i,a,b,136);
                if(!pass)CHECK(inputs[i].buttons==b && !inputs[i].actions);
            }
            CHECK(T.chosen==index && T.at==index && chosen(index+1));
            CHECK(stream==texts[index+1].speech && !replyMouse.count);
            if(!pass)end=state();else checkState(end);
        }
    }
    free(inputs);inputs=NULL;inputCapacity=0;
    strings[2][0]=1;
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
        CHECK(T.answersNow && T.chosen==-1 && T.down);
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
    CHECK(T.chosen==-1 && !T.down && !stream);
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
    pointer();
    replay();
    puts("Dialogue tick: recovered HUD, mouse replies, timing and mixed replay passed");
}
"""


def main():
    save = (NATIVE / "save.h").read_text()
    viewer = (NATIVE / "viewer.c").read_text()
    projection = (NATIVE / "projection.h").read_text()
    mouse = '\n'.join([projection[projection.index('typedef struct'):projection.index('static WorldFrame worldProjection')],
                       MOUSE, re.search(r'^static struct .* mouse;$',viewer,re.M)[0],
                       *functions('viewer.c','resetCombatMouse replyEvent')])
    hud = ("addDialogAnswer wasDialogAnswerChosen markDialogAnswerHandled "
           "extendDialogTimeout areDialogAnswersReady updateDialogSelection drawDialogOverlay")
    # Keep all calls within hud.c on the reference path, including readiness.
    aliases = {name: "hud_" + name for name in hud.split()}
    aliases.update(D_80086364="referenceActions", D_8008635C="referenceButtons")
    source = "\n".join([
        PRELUDE,
        *constants("include/menu.h", "BUTTON_UP BUTTON_DOWN BUTTON_CROSS"),
        *constants("include/player.h", "ACTION_USE"),
        *constants("src/hud.c", "ACTION_4"),
        save[save.index("typedef struct {s8 x,y;"):save.index("typedef struct {\n    unsigned version")],
        "static InputFrame *inputs;",
        *functions("save.h", "recordInput replayEffect"),
        *functions("clones/player_actions.c", """
            claimDialogInput releaseDialogInput hasDialogInputPriority resetDialogState
            isDialogLineActive isPlayerDialogAnswerActive playDialogSpeechIfChanged
            beginOrRefreshDialogLine endDialog
        """),
        *(f"#define {name} {alias}" for name, alias in aliases.items()),
        *functions("src/hud.c", hud),
        *(f"#undef {name}" for name in aliases),
        TESTS.replace('MOUSE_SOURCE',mouse),
    ])
    with tempfile.TemporaryDirectory(prefix="dialogue-tick-") as tmp:
        exe = Path(tmp) / "check"
        for flags in ([], ["-D__EMSCRIPTEN__"]):
            subprocess.run(["cc", "-std=c11", "-Wall", "-Werror", "-I", str(NATIVE),
                            *flags, "-x", "c", "-", "-o", str(exe)], input=source, text=True, check=True)
            subprocess.run([exe], check=True)


if __name__ == "__main__":
    main()
