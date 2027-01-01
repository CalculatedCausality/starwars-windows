/* Host-only, in-memory command checks. Run from the repository root with
   cc web/editor_actions.test.c -lm -o /tmp/editor-actions && /tmp/editor-actions
   after extracting and building the game assets. No game process or saves. */
#include <assert.h>
#include "../native/editor/records.h"
#include "../native/editor/spatial.h"
#include "editor_session.h"
#define EM_ASM(...) ((void)0)
#define EM_JS(type,name,args,...) static type name args;
typedef struct { EdCamera camera; } EdViewport;
typedef struct {
    struct {struct {int texture;} draw;} mesh;
    unsigned serial;
    EdViewport view;
} WebScene;
typedef struct { EdDoc doc;WebScene scene; } WebMap;
#define ED_SNAPPED 1
#define edViewFloor(...) 0
static int editorRecordingStop(void){return 1;}
static int editorRecordingDone(void){return 1;}
static int preview=-1;
static const char *editorRecordingPlay(int speech,int offline){preview=speech;return NULL;}
#include "editor_actions.h"
static const char *source;
static int actionMissionBytes(char *dest,int limit){
    assert(strlen(source)<=limit);
    if(dest)strcpy(dest,source);
    return strlen(source);
}
static void actionText(int id,int speech,const char *src,int len){}
static int actionRead(int *values,int *length){return -1;}

static char error[160];
static EdDoc map;
static EditorSession session={.doc=&map};
static void *readBytes(const char *path,size_t *len){
    FILE *f=fopen(path,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    *len=ftell(f);
    rewind(f);
    char *data=malloc(*len+1);
    assert(data && fread(data,1,*len,f)==*len);
    data[*len]=0;
    fclose(f);
    return data;
}
static void load(const char *name,const char *lvl,const char *mis){
    size_t len;
    map=(EdDoc){.name=name};
    map.now.lvl=readBytes(lvl,&map.now.size);
    map.now.mis=mis?readBytes(mis,&len):calloc(1,1);
    assert(map.now.mis && edMissionMode(map.now.mis,!mis,error));
    map.now.selected=(EdRef){ED_ACTOR,0,0};
    assert(edViewVersion(&map,&map.now,error));
    for(int i=PANEL_LINKS;i<=(mis?PANEL_MOTION:PANEL_RULES-1);i++)assert(actionPanel(&map,i,error));
}
static void undo(void){
    assert(map.cursor==1 && edHistory(&map,1,error) && map.now.serial==0);
}
static void checkSession(void){
    EditorSession s={.doc=&map};
    EditorCommand cmd;
    sessionPublish(&s);
    double values[16]={1,2,3,4},whole=1;
    int n=propertyCount(&map);
    assert(n>0 && sessionRead(&s,&cmd,PROPERTY_DRAFT,1,values,n));
    assert(sessionRead(&s,&cmd,APPLY,1,&whole,1) && s.draft.args[2]==3);
    values[1]=0.5;
    assert(!sessionRead(&s,&cmd,PROPERTY_DRAFT,1,values,n));
    assert(!sessionRead(&s,&cmd,APPLY,1,&whole,1));
    values[1]=2147483648.;
    assert(!sessionRead(&s,&cmd,SELECT,1,values,3));
    values[1]=0;
    assert(!sessionRead(&s,&cmd,SELECT,1,values,2));
    assert(!sessionRead(&s,&cmd,SELECT,1,values,3));
    assert(!sessionRead(&s,&cmd,SCENE,1,values,17));
    assert(sessionRead(&s,&cmd,PROPERTY_DRAFT,1,values,n));
    sessionPublish(&s);
    assert(!s.draft.count && !sessionRead(&s,&cmd,UNDO,1,NULL,0) && *s.error);
    assert(sessionRead(&s,&cmd,SAVE,2,NULL,0) && !*s.error && !map.cursor);
}
static void checkLinks(void){
    EdRef ref;
    char text[192];
    assert(!actionLinkLabel(&map,0,ED_TRIGGER_LINK,0,text,&ref) && !strcmp(text,"Unused"));
    assert(!actionLinkLabel(&map,0,ED_SOUND_LINK,0,text,&ref) && !strcmp(text,"Unused"));
    assert(!actionLinkLabel(&map,0,ED_DEATH,-1,text,&ref) && !strcmp(text,"No link"));
    assert(!edLinkCandidate(0,ED_DEATH,0) && edLinkCandidate(0,ED_OTHER,0));
    int n=edShort(edSpawn(&map.now,0)+98);
    assert(actionLinkLabel(&map,0,ED_POINT_LINK,n,text,&ref) && ref.type==ED_WAY && !ref.point);
    assert(edLinkCompatible(&map.now,0,0) && !edLinkCompatible(&map.now,-1,0));
    assert(edLinkLimit(&map,0,ED_DEATH)==edCount(&map.now,0x14c));
    assert(edLinkLimit(&map,0,ED_OTHER)<=256);
    if(edCount(&map.now,0x158)){
        actionLinkLabel(&map,0,ED_TRIGGER_LINK,1,text,&ref);
        assert(ref.type==ED_TRIGGER && !ref.id);
    }
    if(map.terrain.movers){
        actionLinkLabel(&map,0,ED_PART_LINK,0,text,&ref);
        assert(!strncmp(text,"State 0: ",9) && ref.type==ED_MOVER && !ref.id);
    }
}
int main(void){
    load("ESPA","modding/extracted/ESPA.LVL",NULL);
    checkSession();
    checkLinks();
    int a[16]={0};
    EdTalk *talks;
    int n=edTalks(&map.now,33,&talks,error),i=0;
    while(i<n && talks[i].text!=227)i++;
    assert(i<n && talks[i].count>=2);
    EdTalk t=talks[i];
    free(talks);
    a[0]=33;a[1]=t.step;a[2]=227;
    for(int j=0;j<t.count;j++)a[3+j]=t.replies[j].text;
    assert(!actionRun(&session,TALK_APPLY,a,t.count+3,error) && !map.cursor);
    int changeLine[]={33,t.step,1,t.replies[1].text};
    assert(!actionRun(&session,TALK_ASSIGN,changeLine,4,error));
    int panel=PANEL_DIALOGUE;
    assert(actionRun(&session,0,&panel,1,error));
    assert(actionRun(&session,TALK_ASSIGN,changeLine,4,error));
    assert(session.talk.dirty && session.talk.values[2]==t.replies[0].text && !map.cursor);
    changeLine[3]=227;
    assert(!actionRun(&session,TALK_ASSIGN,changeLine,4,error));
    changeLine[2]=0;changeLine[3]=t.replies[0].text;
    assert(!actionRun(&session,TALK_ASSIGN,changeLine,4,error));
    changeLine[2]=10;
    assert(!actionRun(&session,TALK_ASSIGN,changeLine,4,error));
    assert(actionRun(&session,TALK_RESET,a,2,error) && !session.talk.dirty && !map.cursor);
    changeLine[2]=1;changeLine[3]=t.replies[1].text;
    assert(actionRun(&session,TALK_ASSIGN,changeLine,4,error));
    assert(actionRun(&session,8,a+2,1,error) && preview>=0 && session.talk.dirty && !map.cursor);
    assert(actionRun(&session,TALK_APPLY,a,2,error));
    assert(!actionRun(&session,TALK_APPLY,a,2,error));
    assert(edTalkLinesIntact(&map.history[0],&map.now));
    undo();
    assert(actionRun(&session,8,a+2,1,error) && preview>=0 && !map.cursor);
    EdStep *steps;
    n=edStepsRead(map.now.lvl,map.now.size,33,&steps);
    int count=edTalks(&map.now,33,&talks,error),followed=0;
    for(int j=0;j<count;j++)for(int k=0;k<talks[j].count;k++){
        int dest=talks[j].replies[k].then;
        int next=edTalkNext(steps,n,talks,count,talks+j,dest);
        assert(next<count);
        if(next>=0)followed++;
    }
    assert(followed && edTalkNext(steps,n,talks,count,&t,-1)==-1);
    free(talks);
    for(i=1;i<n && !steps[i].editable;i++);
    assert(i<n);
    a[1]=i;
    for(int j=0;j<steps[i].count;j++){
        a[j+2]=steps[i].args[j];
        if(steps[i].editable&(1u<<j))a[j+2]+=a[j+2]<steps[i].high[j]?1:-1;
    }
    assert(actionRun(&session,2,a,steps[i].count+2,error));
    free(steps);
    undo();
    int link[]={ED_DEATH,0,1};
    assert(actionRun(&session,1,link,3,error));
    undo();
    edDocumentFree(&map);
    load("CANYON","modding/built/CANYON.LVL","modding/built/CANYON.MIS");
    source="not a mission";
    assert(!actionRun(&session,5,a,0,error) && !map.cursor);
    char *mis=malloc(strlen(map.now.mis)+2);
    sprintf(mis,"%s\n",map.now.mis);source=mis;
    assert(actionRun(&session,5,a,0,error));
    free(mis);
    undo();
    for(i=0;i<map.eventCount && strcmp(map.events[i].values[0],"exit");i++);
    assert(i<map.eventCount);
    int motion[]={ED_MOTION_STAND,i,-1,0,0,0,0,0,0,0,0,19,0};
    assert(actionRun(&session,7,motion,13,error) && strstr(map.now.mis,"do 0 fall exit 19"));
    undo();
    int item[]={79,-1,1,3584,0,-24564};
    assert(actionRun(&session,6,item,6,error) && edItemPlaced(&map,79));
    assert(!actionRun(&session,6,item,6,error));
    undo();
    edDocumentFree(&map);
    load("FEDSHIP","modding/extracted/FEDSHIP.LVL",NULL);
    checkLinks();
    EdMechanism *rows;
    n=edMechanisms(&map,&rows,error);
    for(i=0;i<n && (rows[i].slot!=9545 || rows[i].kind!=975);i++);
    assert(i<n && rows[i].target[1]==41);
    int change[]={i,1,20};
    assert(actionRun(&session,4,change,3,error) && map.now.lvl[rows[i].offset+1]==20);
    free(rows);
    undo();
    edDocumentFree(&map);
    puts("Editor action commands and undo passed.");
}
