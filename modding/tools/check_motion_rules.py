"""Exercise editor transactions on custom level bytes, without saving levels."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TEST = r'''
#include <assert.h>
#include "motion_rules.h"

static EdDoc d;
static char error[160];
static void *load(const char *path,size_t *size){
    FILE *f=fopen(path,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);
    assert(n>0 && !fseek(f,0,SEEK_SET));
    char *s=malloc(n+1);
    assert(s && fread(s,1,n,f)==(size_t)n && !fclose(f));
    s[n]=0;
    if(size)*size=n;
    return s;
}
static void openDoc(const char *src){
    d.name="CANYON";
    d.now.lvl=load("modding/built/CANYON.LVL",&d.now.size);
    if(src){
        d.now.mis=malloc(strlen(src)+1);
        assert(d.now.mis);
        strcpy(d.now.mis,src);
    }else d.now.mis=load("modding/built/CANYON.MIS",NULL);
    assert(edViewVersion(&d,&d.now,error));
}
static int piece(const char *name){
    for(int i=0;i<d.eventCount;i++)
        if(d.events[i].shape==4 && !strcmp(name,d.events[i].values[0]))return i;
    return -1;
}
static void reject(EdMotion m){
    EdDoc before;
    memcpy(&before,&d,sizeof d);
    assert(!edMotionApply(&d,&m,error) && *error);
    assert(!memcmp(&d,&before,sizeof d));
}
static void apply(EdMotion m,const char *rule){
    EdVersion old=d.now;
    int cursor=d.cursor;
    assert(edMotionApply(&d,&m,error));
    assert(d.cursor==cursor+1 && d.total==d.cursor && d.now.serial!=old.serial);
    assert(d.now.selected.type==ED_EVENT && d.now.selected.id==m.platform);
    assert(d.now.size==old.size && !memcmp(d.now.lvl,old.lvl,old.size));
    assert(edEventsPreserved(old.mis,d.now.mis));
    assert(strstr(d.now.mis,rule));
    char *result=d.now.mis;
    reject(m);
    assert(edHistory(&d,1,error) && d.now.mis==old.mis && d.now.serial==old.serial);
    assert(edHistory(&d,0,error) && d.now.mis==result && strstr(result,rule));
}
int main(void){
    int ids[192];
    openDoc(NULL);
    assert(edMotionChoices(&d,1,ids)==2 && ids[0]==piece("north") && ids[1]==piece("south"));
    assert(edMotionChoices(&d,0,ids)==5 && ids[0]==piece("northleft"));
    EdMotion m={.kind=ED_MOTION_SHUTTLE,.platform=ids[0],.button=piece("north"),
                .dx=120,.dy=-12,.dz=500,.period=60,.pause=30};
    #define bad(field,value) do {EdMotion b=m;b.field=(value);reject(b);} while(0)
    bad(kind,-1);bad(platform,-1);bad(platform,piece("northgate"));bad(platform,m.button);
    bad(button,-2);bad(button,INT_MAX);bad(button,piece("exit"));
    bad(period,0);bad(period,32768);bad(pause,-1);bad(pause,32768);
    bad(dz,INT_MIN);bad(dx,-32768);bad(dy,32767);
    apply(m,"when\nif press north\ndo 0 run northleft\n");
    assert(strstr(d.now.mis,"shuttle northleft 120 -12 500 60 30 0\nwhen\nif start"));
    m.serial=d.now.serial;
    reject(m);
    m.kind=ED_MOTION_MOVE;m.platform=piece("southright");m.button=-1;
    m.x=100;m.y=-200;m.z=-24576;
    bad(x,INT_MIN);bad(y,32704);bad(z,32608);bad(dx,INT_MAX);
    apply(m,"when\nif press switch1\ndo 30 move southright 120 -12 500 60\n");
    assert(strstr(d.now.mis,"piece switch1 36 164 -264 -136 -24576 -24416 36 32 0 0 0\nbutton switch1\nwhen"));
    assert(edMotionChoices(&d,1,ids)==3 && ids[2]==piece("switch1"));
    m.serial=d.now.serial;m.platform=piece("northright");m.kind=ED_MOTION_ENTER;
    m.margin=90;m.delay=17;
    bad(margin,-1);bad(margin,INT_MAX);bad(margin,32767);bad(delay,-1);bad(delay,32768);
    apply(m,"when\nif enter -474 -38 -3162 -422\ndo 0 fall northright 17\n");
    m.serial=d.now.serial;m.kind=ED_MOTION_STAND;
    reject(m);
    m.platform=piece("southleft");m.delay=0;
    apply(m,"when\nif stand southleft\ndo 0 fall southleft 0\n");
    assert(edHistory(&d,1,error));
    bad(platform,piece("switch1"));
    assert(edHistory(&d,0,error));
    edDocumentFree(&d);

    openDoc("overlay\r\npiece switch1 0 10 0 10 0 10 16 12 0 0 0\r\n"
            "piece idle 0 20 0 20 0 20 16 12 0 0 0\r\nshuttle idle 0 0 12 1 0 0\r\n"
            "piece hidden 0 20 0 20 0 20 16 12 1 0 0\r\n"
            "\twhen \r\nif start\r\ndo 0 say   Keep  this\ttext");
    assert(edMotionChoices(&d,0,ids)==1);
    m=(EdMotion){.kind=ED_MOTION_MOVE,.platform=ids[0],.button=-1,.period=1};
    reject(m);
    m.dz=1;
    bad(platform,piece("idle"));bad(platform,piece("hidden"));
    apply(m,"button switch2\r\n\twhen \r\nif start\r\ndo 0 say   Keep  this\ttext\r\n"
            "when\r\nif press switch2\r\ndo 0 move switch1 0 0 1 1");
    assert(d.now.mis[strlen(d.now.mis)-1]=='1');
    edDocumentFree(&d);
    openDoc("piece deck 0 10 0 10 0 10 16 12 0 0 0");
    m.platform=0;m.kind=ED_MOTION_SHUTTLE;
    apply(m,"0 0 0\npiece switch1 -64 64 -64 64 0 160 16 12 0 0 0\nbutton switch1\n"
            "shuttle deck 0 0 1 1 0 0\nwhen\nif press switch1\ndo 0 run deck");
    edDocumentFree(&d);
    char full[8192]="piece deck 0 10 0 10 0 10 16 12 0 0 0\n";
    for(int i=0;i<24;i++){
        char row[128];
        snprintf(row,sizeof row,"piece b%d 0 10 0 10 0 10 16 12 0 0 0\nbutton b%d\n",i,i);
        strcat(full,row);
    }
    openDoc(full);
    reject(m);
    assert(strstr(error,"switch slots"));
    edDocumentFree(&d);
    for(int i=0;i<128;i++)strcat(full,"when\nif start\ndo 0 shake 1\n");
    openDoc(full);
    m.button=piece("b0");
    reject(m);
    assert(strstr(error,"128 rules"));
    edDocumentFree(&d);
    openDoc("");
    assert(!edMotionChoices(&d,0,ids));
    reject(m);
    edDocumentFree(&d);
    puts("CANYON: press, shuttle, move, enter, stand, preservation, rejection and history passed");
}
'''


def main():
    scratch = Path("/tmp/opencode")
    with tempfile.TemporaryDirectory(dir=scratch if scratch.is_dir() else None) as tmp:
        exe = Path(tmp) / "motion"
        env = dict(os.environ, TMPDIR=tmp)
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-O1", "-Wall", "-Wextra",
                        "-Werror", "-Wno-unused-function", "-fsanitize=address,undefined",
                        "-fno-sanitize-recover=all", "-no-pie", "-Inative/editor",
                        "-x", "c", "-", "-lm", "-o", exe],
                       input=TEST.encode(), cwd=ROOT, env=env, check=True)
        subprocess.run([exe], cwd=ROOT, env=env, check=True)


if __name__ == "__main__":
    main()
