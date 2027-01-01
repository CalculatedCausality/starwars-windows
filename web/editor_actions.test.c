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
static int actionMissionBytes(uint16_t *dest,int limit){
    if(strlen(source)>limit)return 0;
    if(dest)for(int i=0;i<=strlen(source);i++)dest[i]=(unsigned char)source[i];
    return strlen(source);
}
static void actionText(int id,int speech,const char *src,int len){}
static int actionQuery(char *out,int capacity){return 0;}
static int actionRead(int *values,int *length){return -1;}
static int frames;
#undef EM_ASM
#define EM_ASM(code,...) ((void)(strstr(#code,"send(self.tpmMap.frame)") && ++frames))
#define editorView(...) 0
#include "editor_navigation.h"
#undef editorView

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
/* Replay the page's event records in order. A release without a live
   pointer must never produce a selection, placement or move. */
static void checkGestures(void){
    typedef struct {int op,n;double args[7];int effect;double first;const char *key;} Record;
    static const Record events[]={
        {NAV_DOWN,7,{11,20,20,0,1,0,3},INPUT_IDLE},
        {NAV_MOVE,7,{11,23,20,-1,1,0,3},INPUT_IDLE},
        {NAV_MOVE,7,{11,24,20,-1,1,0,3},INPUT_SCENE,6},
        {NAV_CANCEL,7,{12,24,20,0,1},INPUT_IDLE},
        {NAV_CANCEL,7,{11,24,20,0,1},INPUT_DRAW},
        {NAV_UP,7,{11,24,20,0,1},INPUT_IDLE},
        {NAV_DOWN,7,{12,10,20,0,1},INPUT_IDLE},
        {NAV_DOWN,7,{13,30,20,0,1},INPUT_DRAW},
        {NAV_MOVE,7,{13,50,20,-1,1},INPUT_ZOOM,2},
        {NAV_UP,7,{12,10,20,0,1},INPUT_IDLE},
        {NAV_MOVE,7,{13,60,20,-1,1},INPUT_IDLE},
        {NAV_UP,7,{13,60,20,0,1},INPUT_IDLE},
        {NAV_DOWN,7,{1,50,50,2},INPUT_IDLE},
        {NAV_MOVE,7,{1,80,75,-1},INPUT_SCENE,2},
        {NAV_BLUR,0,{0},INPUT_DRAW},
        {NAV_UP,7,{1,80,75,0},INPUT_IDLE},
        {NAV_DOWN,7,{1,50,50,1},INPUT_IDLE},
        {NAV_MOVE,7,{1,54,50,-1},INPUT_SCENE,3},
        {NAV_LOCK,1,{1},INPUT_DRAW},
        {NAV_DOWN,7,{1,50,50,0},INPUT_IDLE},
        {NAV_UP,7,{1,50,50,0},INPUT_IDLE},
        {NAV_KEY,5,{1,0,0,0,100},INPUT_IDLE,0,"KeyW\nw"},
        {NAV_LOCK,1,{0},INPUT_IDLE},
        {NAV_TICK,1,{110},INPUT_IDLE},
        {NAV_DOWN,7,{1,50,50,0,0,1},INPUT_IDLE},
        {NAV_UP,7,{1,51,51,0},INPUT_SCENE,8},
        {NAV_DOWN,7,{1,50,50,0,0,0,2},INPUT_IDLE},
        {NAV_MOVE,7,{1,58,50,-1},INPUT_SCENE,5},
        {NAV_UP,7,{1,58,50,0},INPUT_IDLE},
        {NAV_KEY,5,{1,0,0,0,120},INPUT_IDLE,0,"KeyW\nw"},
        {NAV_TICK,1,{140},INPUT_FLIGHT,20},
        {NAV_BLUR,0,{0},INPUT_IDLE},
        {NAV_TICK,1,{160},INPUT_IDLE},
        {NAV_KEY,5,{1,1,1,0,180},INPUT_BUTTON,0,"KeyZ\nZ"},
    };
    EditorSession s={.doc=&map};
    EditorCommand cmd;
    for(size_t i=0;i<sizeof events/sizeof *events;i++){
        const Record *r=events+i;
        double raw[16]={r->op,800,600,1,-1,0,1,1,100000};
        memcpy(raw+9,r->args,r->n*sizeof *raw);
        assert(sessionRead(&s,&cmd,NAVIGATE,0,raw,9+r->n));
        EditorEffect e=editorInput(&s.input,&s.camera,s.placing,r->op,raw+9,r->key);
        assert(e.kind==r->effect && e.a[0]==r->first);
        if(e.kind==INPUT_ZOOM)assert(e.a[1]==20 && e.a[2]==20);
        if(e.kind==INPUT_FLIGHT)assert(e.a[3]==1);
        if(e.kind==INPUT_BUTTON)assert(!strcmp(e.button,"redo"));
    }
    double down[]={NAV_DOWN,800,600,1,-1,0,1,1,100000,1,400,300,0,0,0,3};
    assert(!sessionRead(&s,&cmd,NAVIGATE,0,down,15));
    assert(!sessionRead(&s,&cmd,NAVIGATE,1,down,16));
    down[15]=5;
    assert(!sessionRead(&s,&cmd,NAVIGATE,0,down,16));
    down[15]=3;
    EditorEffect pick=editorInput(&s.input,&s.camera,PLACE_ITEM,NAV_DOWN,down+9,NULL);
    assert(pick.kind==INPUT_PICK && pick.a[0]==32768 && pick.a[1]==32768);
    assert(editorInput(&s.input,&s.camera,PLACE_ITEM,NAV_DOWN,down+9,NULL).kind==INPUT_IDLE);
    assert(editorInput(&s.input,&s.camera,PLACE_GUN,NAV_DOWN,down+9,NULL).kind==INPUT_IDLE);
    assert(editorInput(&s.input,&s.camera,PLACE_GUN,NAV_UP,down+9,NULL).a[0]==9);
    s.camera.scene=0;
    assert(editorInput(&s.input,&s.camera,0,NAV_DOWN,down+9,NULL).kind==INPUT_START);
    down[10]+=7;
    assert(editorInput(&s.input,&s.camera,0,NAV_MOVE,down+9,NULL).a[0]==7);
    assert(editorInput(&s.input,&s.camera,0,NAV_BLUR,NULL,NULL).kind==INPUT_DRAW);
    assert(editorInput(&s.input,&s.camera,0,NAV_UP,down+9,NULL).kind==INPUT_IDLE);
}
#include "gpu.h"
#include "editor_clip.h"
static void checkCamera(void){
    EdCamera camera={.w=800,.h=600};
    assert(edSphereVisible(camera,(EdVec){0,10,0},1));
    assert(edSphereVisible(camera,(EdVec){84,100,0},2));
    assert(!edSphereVisible(camera,(EdVec){100,100,0},2));
    assert(!edSphereVisible(camera,(EdVec){0,-10,0},2));
    WebVertex tri[3]={{{0,0,2},{1,1,1},{200}},{{2,0,0}},{{0,2,0}}},poly[4];
    assert(editorClip(tri,poly,-1)==0 && editorClip(tri,poly,2)==3);
    assert(editorClip(tri,poly,1)==4 && poly[0].position[2]==1 &&
           poly[0].uvq[0]==.5 && poly[0].color[0]==100);
    tri[1].position[2]=2;
    assert(editorClip(tri,poly,1)==3);
    checkGestures();
    EditorSession s={.doc=&map,.camera.scale=.22};
    EditorCommand cmd;
    double setup[]={0,800,600,0,-1,0,1,1,100000};
    assert(!sessionRead(&s,&cmd,NAVIGATE,1,setup,9));
    assert(!sessionRead(&s,&cmd,NAVIGATE,0,setup,8));
    assert(sessionRead(&s,&cmd,NAVIGATE,0,setup,9));
    EdRef saved=map.now.selected;
    map.now.selected=(EdRef){ED_EVENT,map.eventCount};
    navigate(NULL,&s,setup);
    assert(frames==1);
    assert(editorCollect(&s.list,&map) && map.now.selected.type==ED_PLAYER);
    free(s.list.rows);
    map.now.selected=saved;
    EditorCamera *c=&s.camera;
    double x=cameraX(c,100),y=cameraY(c,-40);
    cameraZoom(c,1.4,x,y);
    assert(fabs(cameraX(c,100)-x)<1e-8 && fabs(cameraY(c,-40)-y)<1e-8);
    EditorObject rows[]={{.x=100,.y=-40,.z=20,.located=1,.shown=1}};
    EditorList list={.rows=rows,.count=1};
    assert(cameraHit(c,&list,x,y)==0 && cameraHit(c,&list,x+14,y)==-1);
    c->cut=19;
    assert(cameraHit(c,&list,x,y)==-1);
    c->cut=20;rows[0].shown=0;
    assert(cameraHit(c,&list,x,y)==-1);
    cameraZoom(c,1000,x,y);assert(c->scale==3);
    cameraZoom(c,.0001,x,y);assert(c->scale==.008);
    int a[6];double rect[4];
    c->w=6000;c->h=4000;cameraRaster(c,a,rect);
    assert(a[0]*a[1]<=5000000 && a[0]<=4096 && a[5]==20);
    double angle;
    assert(edFlightStep(100,1,&angle)==336 && angle==20.8 && cameraRound(-1.5)==-1);
}
static void checkSession(void){
    checkCamera();
    EditorSession s={.doc=&map};
    EditorCommand cmd;
    sessionPublish(&s);
    assert(editorCollect(&s.list,&map));
    editorFilter(&s.list,map.now.selected,ED_ACTOR,0,0,"");
    assert(s.list.index==0 && s.list.shown==edCount(&map.now,0x14c));
    s.list.request=3;
    double row[]={1,3};
    assert(sessionRead(&s,&cmd,CHOOSE_OBJECT,1,row,2) && cmd.op==SELECT && cmd.args[0]==ED_ACTOR);
    assert(!sessionRead(&s,&cmd,CHOOSE_OBJECT,0,row,2));
    assert(!sessionRead(&s,&cmd,CHOOSE_OBJECT,1,row,1));
    editorFilter(&s.list,map.now.selected,ED_ACTOR,0,0,"no such actor");
    assert(!s.list.shown && !sessionRead(&s,&cmd,CHOOSE_OBJECT,1,row,2));
    free(s.list.rows);
    EdItem fields={.count=1,.field={{"Health",0,1,100}}};
    editorFields(map.now.selected,&fields);
    assert(fields.field[0].low==0);
    double values[16]={1,2,3,4},whole=1;
    int n=propertyCount(&map);
    assert(n>0 && sessionRead(&s,&cmd,PROPERTY_DRAFT,1,values,n));
    assert(sessionRead(&s,&cmd,APPLY,1,&whole,1) && s.draft.args[2]==3);
    assert(!sessionRead(&s,&cmd,PROPERTY_DRAFT,0,values,17) && s.draft.count==n);
    assert(!sessionRead(&s,&cmd,PROPERTY_DRAFT,1,values,17));
    assert(s.pending && !sessionRead(&s,&cmd,SAVE,1,NULL,0));
    assert(!sessionRead(&s,&cmd,PLAY,1,NULL,0));
    assert(!sessionRead(&s,&cmd,ACTIONS,1,NULL,0));
    assert(*editorForm(&map,0,1).leave && !*editorForm(&map,0,0).leave);
    assert(sessionRead(&s,&cmd,PROPERTY_DRAFT,1,NULL,0) && !s.pending);
    assert(!sessionRead(&s,&cmd,APPLY,1,&whole,1));
    assert(sessionRead(&s,&cmd,PROPERTY_DRAFT,1,values,n));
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
static void checkScripts(void){
    const EdVersion *v=&map.now;
    int home=edScriptHome(v,0);
    EdScriptUsers users=edScriptUsers(v,home);
    assert(home==33 && users.first==0 && users.count && !users.ids[0]);
    assert(edScriptHome(v,-1)==-1);
    EdStep step={.op=60,.args={51,1},.count=2,.name="DONE_SET",.target=-1,
                 .fields={"Game flag","Enabled"}};
    edStepRanges(&step);
    assert(edScriptMask(&step,home,home)==3 && !edScriptMask(&step,home+1,home));
    char row[ED_SCRIPT_TEXT];size_t detail;
    edScriptDescribe(v,home,&step,4,1,row,sizeof row,&detail);
    assert(!strcmp(row,"4: DONE_SET 51 1 Inventory Give: Naboo Fusion Coil"));
    assert(detail==strlen("4: DONE_SET 51 1") && edScriptMatch(row,"INVENTORY give"));
    assert(edScriptMatch("ÀÉ","àé") && !edScriptMatch(row,"Take"));
    edScriptDescribe(v,home,&step,4,0,row,sizeof row,NULL);
    assert(strstr(row,"Inventory: Give Naboo Fusion Coil") && strstr(row,"Game flag: 51"));
    step.args[1]=0;
    assert(!strcmp(edScriptItemVerb(&step,0),"Take"));
    step.op=61;
    assert(!strcmp(edScriptItemVerb(&step,0),"Check"));
    step=(EdStep){.op=54,.args={18,28,0},.count=3,.name="SPECIAL",.target=-1,.question=1};
    edStepRanges(&step);
    assert(edScriptItemArg(&step)==1 && step.low[1]==28 && step.high[1]==35);
    edScriptDescribe(v,home,&step,8,1,row,sizeof row,&detail);
    assert(!strcmp(row,"8: SPECIAL 18 28 0 (else stop) Message only: White Key"));
    step.args[1]=154;edStepRanges(&step);
    assert(step.low[1]==150 && step.high[1]==182 && !strcmp(edScriptItemVerb(&step,1),"Pickup message"));
    int invalid[]={home+1,1};
    assert(!actionRun(&session,2,invalid,2,error) && !map.cursor);
    assert(!actionRun(&session,2,invalid,1,error) && !map.cursor);
    assert(!actionRun(&session,1,invalid,2,error) && !map.cursor);
    double query[]={home,1};EditorCommand cmd;
    assert(sessionRead(&session,&cmd,SCRIPT_SEARCH,0,query,2));
    query[0]=-1;
    assert(!sessionRead(&session,&cmd,SCRIPT_SEARCH,0,query,2));
}
int main(void){
    load("ESPA","modding/extracted/ESPA.LVL",NULL);
    checkSession();
    checkLinks();
    checkScripts();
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
    int badPanel=-1,badLink[]={ED_DEATH,0,0},badStep[]={34,1};
    assert(!actionRun(&session,0,&badPanel,1,error) && session.talk.dirty);
    int otherPanel=PANEL_SCRIPT;
    assert(!actionRun(&session,0,&otherPanel,1,error) && session.talk.dirty);
    int repeat=PANEL_DIALOGUE;
    assert(!actionRun(&session,0,&repeat,1,error) && session.talk.dirty);
    assert(!actionRun(&session,1,badLink,3,error) && session.talk.dirty);
    assert(!actionRun(&session,2,badStep,2,error) && session.talk.dirty);
    int otherLink[]={ED_DEATH,0,1};
    assert(!actionRun(&session,1,otherLink,3,error) && !map.cursor);
    EditorCommand unrelated;
    double select[]={ED_PLAYER,0,0};
    assert(!sessionRead(&session,&unrelated,SELECT,0,select,3));
    assert(sessionRead(&session,&unrelated,DISMISS_DIALOGUE,0,NULL,0));
    assert(session.talk.active && session.talk.dirty && session.talk.values[2]==t.replies[0].text);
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
    EditorEventForm form;
    EdRef originalSelection=map.now.selected;
    for(int j=0;j<map.eventCount;j++){
        map.now.selected=(EdRef){ED_EVENT,j,0};
        int count=editorEventForm(&map,&form);
        assert(count<=EVENT_FIELDS);
        if(count)assert(editorEventApply(&map,&form.original,count,error) && !map.cursor);
    }
    map.now.selected=(EdRef){ED_EVENT,1,0};
    assert(editorEventForm(&map,&form)==15 && !strcmp(form.fields[12].type,"checkbox"));
    strcpy(map.events[1].values[9],"01");
    assert(editorEventForm(&map,&form)==15 && !strcmp(form.fields[12].type,"number") &&
           !strcmp(form.original.values[12],"01"));
    strcpy(map.events[1].values[9],"0");
    strcpy(form.original.values[5],"99999");
    assert(!editorEventApply(&map,&form.original,15,error) && !map.cursor);
    strcpy(form.original.values[5],"-950");
    assert(editorEventApply(&map,&form.original,15,error) && map.events[1].x2==-950);
    undo();
    EditorSession draftSession={.doc=&map};
    EditorCommand eventCommand;
    double countFields=15;
    assert(sessionRead(&draftSession,&eventCommand,EVENT_DRAFT,0,&countFields,1));
    draftSession.draft=eventCommand;
    assert(!sessionRead(&draftSession,&eventCommand,EVENT_DRAFT,1,NULL,0) && draftSession.draft.count);
    assert(!sessionRead(&draftSession,&eventCommand,EVENT_DRAFT,0,NULL,0) && !draftSession.draft.count);
    map.now.selected=originalSelection;
    uint16_t edit[]={'a','\n','x','\n','b','\n','c',0};
    char *encoded=edRulesEncode("a\r\nb\nc",edit,1,error);
    assert(encoded && !strcmp(encoded,"a\r\nx\nb\nc"));
    ActionSelection sel=actionSelection(encoded,3);
    assert(sel.start==4 && sel.end==5 && edRulesErrorLine("Line 3: error")==3);
    free(encoded);
    assert(edChangedRecord("when x\ndo 0 say a","when x\ndo 0 say b")==2);
    assert(!actionRun(&session,5,a,1,error));
    char *large=malloc(ED_MAX_MIS+2);
    memset(large,'x',ED_MAX_MIS+1);large[ED_MAX_MIS+1]=0;source=large;
    assert(!actionRun(&session,5,a,0,error) && !map.cursor);
    free(large);
    source="not a mission";
    assert(!actionRun(&session,5,a,0,error) && !map.cursor);
    char *mis=malloc(strlen(map.now.mis)+2);
    sprintf(mis,"\n%s",map.now.mis);source=mis;
    assert(actionRun(&session,5,a,0,error));
    free(mis);
    undo();
    for(i=0;i<map.eventCount && strcmp(map.events[i].values[0],"exit");i++);
    assert(i<map.eventCount);
    EdRef before=map.now.selected;
    map.now.selected=(EdRef){ED_EVENT,i,0};
    EdMotion defaults=actionDefaults(&map,0);
    assert(defaults.platform==i && defaults.dz==256 && defaults.period==90 &&
           !defaults.pause && defaults.delay==15 && defaults.margin==64);
    assert(actionDefaults(&map,1).z==(defaults.z>32639?32767:defaults.z+128));
    assert(edMotionTravel(ED_MOTION_MOVE) && !edMotionTravel(ED_MOTION_STAND) &&
           edMotionApproach(ED_MOTION_ENTER) && !edMotionApproach(ED_MOTION_STAND));
    EditorCommand cmd;
    double position[]={INT32_MAX,0,0,0};
    assert(!sessionRead(&session,&cmd,PROPERTY_DRAFT,0,position,3));
    assert(!sessionRead(&session,&cmd,MOVE,0,position,4));
    position[0]=-32768;position[1]=32767;position[2]=0;
    assert(sessionRead(&session,&cmd,MOVE,0,position,4));
    assert(!edMove(&map,map.now.selected,INT32_MAX,INT32_MIN,INT32_MAX,0,error) && !map.cursor);
    map.now.selected=before;
    int motion[]={ED_MOTION_STAND,i,-1,0,0,0,0,0,0,0,0,19,0};
    assert(!actionRun(&session,7,motion,12,error));
    motion[11]=32768;
    assert(!actionRun(&session,7,motion,13,error) && !map.cursor);
    motion[11]=19;
    assert(actionRun(&session,7,motion,13,error) && strstr(map.now.mis,"do 0 fall exit 19"));
    undo();
    int item[]={79,-1,1,3584,0,-24564};
    double place[]={PLACE_ITEM,79,-1},gun[]={PLACE_GUN,0,0},hit[]={10,20,100000};
    assert(!sessionRead(&session,&cmd,GUN,0,hit,3));
    assert(sessionRead(&session,&cmd,PLACEMENT,0,gun,3));
    assert(sessionRead(&session,&cmd,GUN,0,hit,3));
    double cancel[]={PLACE_NONE,0,0};
    assert(sessionRead(&session,&cmd,PLACEMENT,0,cancel,3));
    assert(!sessionRead(&session,&cmd,GUN,0,hit,3));
    assert(sessionRead(&session,&cmd,PLACEMENT,0,gun,3));
    hit[0]=32768;
    assert(!sessionRead(&session,&cmd,GUN,0,hit,3) && session.placing==PLACE_GUN);
    assert(sessionRead(&session,&cmd,PLACEMENT,0,place,3));
    assert(!sessionRead(&session,&cmd,PLACEMENT,1,gun,3));
    assert(!sessionRead(&session,&cmd,PLACEMENT,0,gun,2));
    int badPick[]={79,-1,2,65536,1,0};
    assert(!actionRun(&session,6,badPick,6,error));
    assert(session.placing==PLACE_ITEM && session.item.flag==79 && !map.cursor);
    WebMap missed={.doc=map};
    EditorSession click=session;
    click.doc=&missed.doc;
    int pick[]={79,-1,2,30000,30000,0};
    assert(!actionRun(&click,6,pick,6,error) && strstr(error,"No floor"));
    assert(click.placing==PLACE_NONE);
    assert(!actionRun(&click,6,pick,6,error) && strstr(error,"again"));
    assert(sessionRead(&click,&cmd,PLACEMENT,0,place,3));
    assert(!actionRun(&click,6,pick,6,error) && strstr(error,"No floor"));
    sessionPublish(&session);
    assert(!session.placing && !sessionRead(&session,&cmd,ACTIONS,0,NULL,0));
    assert(!actionRun(&session,6,item,5,error));
    item[2]=3;
    assert(!actionRun(&session,6,item,6,error));
    item[2]=1;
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
    EdMechWorld world;EdMover move;
    assert(edMechWorld(&map,&world) && edMechTarget(&map,&world,20,&move));
    assert(!edMechTarget(&map,&world,0,&move) && !edMechTarget(&map,&world,256,&move));
    EdMechanism copy=rows[i];
    assert(edMechMatch(&copy,1,ED_MECH_SELECTED,(EdRef){ED_BLOCK,9545}));
    assert(!edMechMatch(&copy,4,ED_MECH_ALL,before));
    copy.shared=1;
    assert(!edMechExclusive(&map,&world,&copy,error));
    copy.serial++;
    assert(!edRetargetMechanism(&map,&copy,1,20,error));
    assert(!actionRun(&session,4,change,2,error) && !map.cursor);
    assert(!sessionRead(&session,&cmd,ACTIONS,0,NULL,0));
    assert(actionRun(&session,4,change,3,error) && map.now.lvl[rows[i].offset+1]==20);
    free(rows);
    undo();
    edDocumentFree(&map);
    puts("Editor action commands and undo passed.");
}
