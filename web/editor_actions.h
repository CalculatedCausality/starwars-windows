#ifndef WEB_EDITOR_ACTIONS_H
#define WEB_EDITOR_ACTIONS_H

#include "../native/editor/dialogue.h"
#include "../native/editor/script_rows.h"
#include "../native/editor/mechanisms.h"
#include "../native/editor/item_rules.h"
#include "../native/editor/motion_rules.h"
#include "../native/editor/pieces.h"
#include "../native/editor/rules.h"

/* Never send pointers, byte offsets or editable ranges back as authority.
   A selection, reload (including serial zero), undo or save expires the form. */
static int actionActor(const EdDoc *d){
    EdRef s=d->now.selected;
    return s.type==ED_ACTOR || s.type==ED_WAY?s.id:-1;
}

static void editorActionsState(EdDoc *d,unsigned generation){
    EM_ASM({
        const e=self.tpmMap;
        e.actions=({token:$2,actor:$0,home:$1,gun:$3,tools:[$4,$4,1,1,$3,$3,$3]});
    },actionActor(d),edScriptHome(&d->now,actionActor(d)),generation,!!*d->now.mis,actionActor(d)>=0);
}

/* Latin-1 in both the line table and the mission source. TextDecoder's
   'latin1' alias maps some bytes to Windows-1252 instead. */
EM_JS(void,actionText,(int id,int speech,const char *src,int len),{
    const p=self.tpmMap.panel;
    let text="";
    for(let i=0;i<len;i+=4096)
        text+=String.fromCharCode.apply(null,HEAPU8.subarray(src+i,src+Math.min(i+4096,len)));
    if(id<0)p.mission=text;
    else p.lines[id]={speech,text};
});

/* Only IDs already in the draft need special handling. All other library
   lines are ordinary replacements. Recheck the choice when it arrives. */
static void actionDraftRows(const EdTalk *t,const int *values){
    EM_ASM({self.tpmMap.rows=({ids:[],choices:[],changed:[]});});
    for(int i=0;i<=t->count;i++){
        EM_ASM({
            const r=self.tpmMap.rows;
            r.ids.push($0);r.changed.push($1);r.choices.push({});
        },values[i],values[i]!=edTalkValue(t,i));
        for(int j=0;j<=t->count;j++)
            EM_ASM({self.tpmMap.rows.choices[$0][$1]=$2;},i,values[j],edTalkChoice(t,values,i,values[j]));
    }
}

static void actionScriptScope(const EdVersion *v,int script,int home){
    EdScriptUsers users=edScriptUsers(v,script);
    char scope[256],label[64];
    strcpy(scope,users.count?"Starting actors: ":"No starting actors");
    for(int i=0;i<users.count && i<12;i++){
        size_t n=strlen(scope);
        snprintf(scope+n,sizeof scope-n,"%s%d",i?", ":"",users.ids[i]);
    }
    size_t n=strlen(scope);
    snprintf(scope+n,sizeof scope-n,"%s. Changes affect every actor using script %d.",users.count>12?"…":"",script);
    snprintf(label,sizeof label,"Script %d%s",script,script==home?" (selected actor)":"");
    EM_ASM({
        self.tpmMap.panel.scripts[$0]=({scope:UTF8ToString($1),label:UTF8ToString($2),steps:[]});
    },script,scope,label);
}

static void actionScriptRow(const EdVersion *v,int script,int home,const EdStep *s,int i,int dialogue){
    char text[ED_SCRIPT_TEXT];
    size_t detail;
    edScriptDescribe(v,script,s,i,1,text,sizeof text,&detail);
    unsigned mask=edScriptMask(s,script,home);
    const char *reason=script!=home?"Select an actor using this script to edit it.":
                       mask?"":"This step is read-only.";
    char question[80];
    snprintf(question,sizeof question,"Change step %d in script %d?\n",i,script);
    EM_ASM({
        self.tpmMap.panel.scripts[$0].steps.push({text:UTF8ToString($1),
            detail:UTF8ToString($1,$2),reason:UTF8ToString($3),fields:[],
            confirmation:$4?UTF8ToString($5)+self.tpmMap.panel.scripts[$0].scope:""});
    },script,text,detail,reason,mask,question);
    if(dialogue)return;
    int arg=edScriptItemArg(s);
    for(int j=0;j<s->count;j++){
        const char *name=j==arg?(arg?"Message only":"Inventory item"):s->fields[j];
        EM_ASM({
            self.tpmMap.panel.scripts[$0].steps[$1].fields.push({
                name:UTF8ToString($2),value:$3,edit:$4,low:$5,high:$6,options:[]});
        },script,i,name,s->args[j],mask&(1u<<j),s->low[j],s->high[j]);
        if(j!=arg && !(arg==0 && s->op==60 && j==1))continue;
        for(int k=s->low[j];k<=s->high[j];k++){
            char label[128];
            const char *option=j==arg?edScriptOption(arg,k):k?"Give":"Take";
            if(!option)continue;
            if(j==arg)snprintf(label,sizeof label,"%s (%d)",option,k);
            EM_ASM({
                self.tpmMap.panel.scripts[$0].steps[$1].fields[$2].options.push([$3,UTF8ToString($4)]);
            },script,i,j,k,j==arg?label:option);
        }
    }
}

static int actionScripts(EdDoc *d,int dialogue,char error[160]){
    EdVersion *v=&d->now;
    int first=0;
    int home=edScriptHome(v,actionActor(d));
    if(dialogue)for(int i=0;i<edCount(v,8);i++){
        char line[1024];
        int speech;
        if(edLine(v,i,&speech,line,sizeof line))actionText(i,speech,line,strlen(line));
    }
    for(int script=0;script<edCount(v,32);script++){
        EdTalk *talks=NULL;
        int count=dialogue?edTalks(v,script,&talks,error):0;
        if(count<0)return 0;
        if(dialogue && !count)continue;
        EdStep *steps;
        int n=edStepsRead(v->lvl,v->size,script,&steps);
        if(!n){free(talks);return edFail(error,"Cannot read script %d.",script);}
        actionScriptScope(v,script,home);
        for(int i=0;i<n;i++)actionScriptRow(v,script,home,steps+i,i,dialogue);
        for(int i=0;i<count;i++){
            EdTalk *t=talks+i;
            int values[10];
            for(int j=0;j<=t->count;j++)values[j]=edTalkValue(t,j);
            actionDraftRows(t,values);
            EM_ASM({
                self.tpmMap.panel.talks.push({script:$0,step:$1,...self.tpmMap.rows,paths:[]});
            },script,t->step);
            for(int j=0;j<=t->count;j++){
                int dest=j?t->replies[j-1].then:t->fallback;
                int next=j?edTalkNext(steps,n,talks,count,t,dest):-1;
                EM_ASM({
                    const list=self.tpmMap.panel.talks;
                    list[list.length-1].paths.push({dest:$0,end:$1,next:$2});
                },dest,edTalkPathEnd(steps,n,dest),next<0?-1:first+next);
            }
        }
        first+=count;
        free(talks);free(steps);
    }
    return 1;
}

/* Search is read-only. Keep the generation and the browser's input focus
   intact as the user types. A query longer than a row cannot match. */
EM_JS(int,actionQuery,(char *out,int capacity),{
    const s=self.tpmMap.action.source;
    if(typeof s!=="string" || s.includes(String.fromCharCode(0)) || lengthBytesUTF8(s)>=capacity)return 0;
    stringToUTF8(s,out,capacity);
    return 1;
});
static void actionSearch(const EdDoc *d,int script,int request){
    const EdVersion *v=&d->now;
    EdStep *steps=NULL;
    char query[ED_SCRIPT_TEXT],text[ED_SCRIPT_TEXT];
    int n=edStepsRead(v->lvl,v->size,script,&steps);
    EM_ASM({self.tpmMap.matches=[];});
    if(actionQuery(query,sizeof query))for(int i=0;i<n;i++){
        size_t detail;
        edScriptDescribe(v,script,steps+i,i,1,text,sizeof text,&detail);
        if(edScriptMatch(text,query))EM_ASM({self.tpmMap.matches.push($0);},i);
    }
    free(steps);
    EM_ASM({
        const e=self.tpmMap;
        e.send({event:"actions",command:"search",request:$0,token:e.action.token,matches:e.matches});
        e.matches=null;
    },request);
}

static int actionSwitches(EdDoc *d,int filter,char error[160]){
    EdMechWorld world;
    if(!edMechWorld(d,&world))return edFail(error,"Check the terrain and signal tables.");
    EdMechanism *rows;
    int n=edMechanisms(d,&rows,error);
    if(n<0)return 0;
    EM_ASM({self.tpmMap.panel.targets=[];});
    for(int id=1;id<=d->terrain.movers;id++){
        EdMover move;
        if(!edMechTarget(d,&world,id,&move))continue;
        char label[96];
        if(move.id)snprintf(label,sizeof label,"Mover %d   %d frames   %s",move.id,move.frames,
                             move.mutableDelay?"Timed return":"Linked motion");
        else snprintf(label,sizeof label,"Signal %d",id);
        EM_ASM({self.tpmMap.panel.targets.push([$0,UTF8ToString($1)]);},id,label);
    }
    int selected=-1,shown=0;
    for(int i=0;i<n;i++){
        EdMechanism *m=rows+i;
        char why[160]={0};
        int editable=m->count && edMechExclusive(d,&world,m,why);
        for(int j=0;j<m->count;j++){
            if(!edMechMatch(m,j,filter,d->now.selected))continue;
            if(selected<0 && edMechMatch(m,j,ED_MECH_SELECTED,d->now.selected))selected=shown;
            EdRef block,mover={0};
            edMechFollow(m,j,0,&block);
            int located=edMechFollow(m,j,1,&mover);
            char label[160],detail[288];
            snprintf(label,sizeof label,"%s on block %d, material %d, output %d → %d",
                     m->use?"Button":m->floor?"Floor plate":"Signal",m->slot,m->kind,j+1,m->target[j]);
            snprintf(detail,sizeof detail,"Position: %d, %d, %d. Current target: %d. %s",
                     m->x,m->y,m->z,m->target[j],m->shared?
                     "Several blocks share this material. You can inspect this link only.":why);
            EM_ASM({
                self.tpmMap.panel.switches.push({row:$0,index:$1,label:UTF8ToString($2),
                    detail:UTF8ToString($3),target:$4,editable:$5,block:[$6,$7],mover:$8?[$9,$10]:null});
            },i,j,label,detail,m->target[j],editable,block.type,block.id,located,mover.type,mover.id);
            shown++;
        }
    }
    EM_ASM({self.tpmMap.panel.selected=$0;},selected);
    free(rows);
    return 1;
}

static int actionLinkLabel(const EdDoc *d,int actor,int kind,int id,char label[192],EdRef *ref){
    EdItem item;
    int type=edLinkTarget(d,actor,kind,id,ref,&item);
    if(type==ED_LINK_UNUSED)strcpy(label,"Unused");
    else if(kind==ED_DEATH && id==-1)strcpy(label,"No link");
    else if(kind==ED_PART_LINK && (unsigned)id<(unsigned)d->terrain.movers){
        if(type==ED_LINK_OBJECT)snprintf(label,192,"State %d: %s",id,item.title);
        else snprintf(label,192,"State %d: Signal %d",id,id+1);
    }else if(type==ED_LINK_OBJECT)snprintf(label,192,"%s",item.title);
    else snprintf(label,192,"Unknown target %d",id);
    return type==ED_LINK_OBJECT && item.location;
}

static int actionLinks(EdDoc *d,char error[160]){
    int actor=actionActor(d);
    const uint8_t *s=edSpawn(&d->now,actor);
    if(!s)return edFail(error,"Select an actor first.");
    for(int k=0;k<ED_LINKS;k++){
        EM_ASM({self.tpmMap.panel.links.push({name:UTF8ToString($0),slots:[],targets:[]});},edLinkNames[k]);
        /* The web list shows all actors and states. edSetLink checks the
           selected slot's compatibility and byte range before writing. */
        int end=k==ED_PART_LINK?edLinkSize(d,actor,k):edLinkLimit(d,actor,k);
        if(k==ED_SOUND_LINK && !end)end=1;
        EdRef ref;
        char label[192];
        for(int id=-(k==ED_DEATH);id<end;id++){
            if(!edLinkCandidate(actor,k,id))continue;
            actionLinkLabel(d,actor,k,id,label,&ref);
            EM_ASM({self.tpmMap.panel.links[$0].targets.push([$1,UTF8ToString($2)]);},k,id,label);
        }
        for(int j=0;j<edLinkCount(k);j++){
            if(k==ED_DEATH && j>edShort(s+96))break;
            int id=edGetLink(s,k,j),located=actionLinkLabel(d,actor,k,id,label,&ref);
            char slot[40],current[256];
            if(id==-1)snprintf(slot,sizeof slot,"%d: Free",j);
            else snprintf(slot,sizeof slot,"%d: %d",j,id);
            snprintf(current,sizeof current,"Current: %s%s",label,
                     k==ED_OTHER?". Choose the same model and starting state.":"");
            EM_ASM({
                self.tpmMap.panel.links[$0].slots.push({id:$1,label:UTF8ToString($2),
                    current:UTF8ToString($3),follow:$4?[$5,$6,$7]:null});
            },k,id,slot,current,located,ref.type,ref.id,ref.point);
        }
    }
    return 1;
}

/* Textarea offsets count CRLF as a single character. */
typedef struct {int line,start,end;} ActionSelection;
static ActionSelection actionSelection(const char *src,int line){
    ActionSelection s={line};
    int i=1;
    while(*src){
        if(*src=='\r' && src[1]=='\n'){src++;continue;}
        if(*src++=='\n'){
            if(i++==line)break;
            s.start=++s.end;
        }else s.end++;
    }
    return s;
}
enum { PANEL_LINKS,PANEL_SCRIPT,PANEL_DIALOGUE,PANEL_SWITCHES,PANEL_RULES,PANEL_ITEMS,PANEL_MOTION };
static EdMotion actionDefaults(const EdDoc *d,int items){
    EdRef ref=d->now.selected;
    EdItem s={0};
    edItem(d,ref,&s);
    int z=items?(!s.location || s.z>32767-128?32767:s.z+128):s.z;
    return (EdMotion){d->now.serial,ED_MOTION_SHUTTLE,ref.type==ED_EVENT?ref.id:-1,
                      -1,s.x,s.y,z,0,0,256,90,0,15,64};
}
static int actionPanel(EdDoc *d,int panel,char error[160]){
    EdVersion *v=&d->now;
    EM_ASM({
        self.tpmMap.panel=({links:[],scripts:[],lines:[],talks:[],switches:[],
            items:[],buttons:[],platforms:[]});
    });
    if(panel==PANEL_ITEMS || panel==PANEL_MOTION){
        EdMotion m=actionDefaults(d,panel==PANEL_ITEMS);
        EM_ASM({
            const p=self.tpmMap.panel;
            p.coords=([$0,$1,$2]);p.platform=$3;p.travel=([$4,$5,$6]);
            p.times=([$7,$8,$9,$10]);p.kinds=[];
        },m.x,m.y,m.z,m.platform,m.dx,m.dy,m.dz,m.period,m.pause,m.delay,m.margin);
    }
    switch(panel){
    case PANEL_LINKS:return actionLinks(d,error);
    case PANEL_SCRIPT:return actionScripts(d,0,error);
    case PANEL_DIALOGUE:return actionScripts(d,1,error);
    case PANEL_SWITCHES:return actionSwitches(d,ED_MECH_ALL,error);
    case PANEL_RULES:{
        actionText(-1,0,v->mis,strlen(v->mis));
        int line=edRulesLine(d,v->selected.type==ED_EVENT?v->selected.id:-1);
        ActionSelection s=actionSelection(v->mis,line?line:1);
        EM_ASM({self.tpmMap.panel.selection=([$0,$1,$2]);},s.line,s.start,s.end);
        break;
    }
    case PANEL_ITEMS:
        for(int i=ITEM_FIRST_FLAG;i<=ITEM_LAST_FLAG;i++){
            char label[128];
            int placed=edItemPlaced(d,i);
            snprintf(label,sizeof label,"%s (%d)",itemName(i),i);
            const char *hint=placed?"Already placed. Move the item from the object list.":
                "Place at the highest floor below the maximum Z, or lock a button without placing another item.";
            EM_ASM({self.tpmMap.panel.items.push([$0,UTF8ToString($1),$2,UTF8ToString($3)]);},i,label,placed,hint);
        }
        EM_ASM({self.tpmMap.panel.buttons.push([-1,"No lock",0]);});
        for(int i=0;i<d->eventCount;i++)if(edItemUnlocked(d,i))
            EM_ASM({self.tpmMap.panel.buttons.push([$0,UTF8ToString($1),1]);},i,d->events[i].values[0]);
        break;
    case PANEL_MOTION:{
        static const char *names[]={"Shuttle","Move once","Fall on approach","Fall when stepped on"};
        for(int k=0;k<=ED_MOTION_STAND;k++)
            EM_ASM({self.tpmMap.panel.kinds.push([$0,UTF8ToString($1),$2,$3]);},
                   k,names[k],edMotionTravel(k),edMotionApproach(k));
        for(int button=0;button<=1;button++){
            int ids[192],n=edMotionChoices(d,button,ids);
            for(int i=0;i<n;i++){
                EM_ASM({
                    const p=self.tpmMap.panel;
                    ($0?p.buttons:p.platforms).push([$1,UTF8ToString($2)]);
                },button,ids[i],d->events[ids[i]].values[0]);
            }
        }
        EM_ASM({self.tpmMap.panel.buttons.push([-1,"New button",1]);});
        break;
    }
    default:return edFail(error,"Choose an editor tool.");
    }
    return 1;
}

enum { TALK_APPLY=3,TALK_ASSIGN=10,TALK_RESET=11 };
static int actionTalk(EditorSession *session,int command,const int *a,char error[160]){
    EdDoc *d=session->doc;
    EditorTalkDraft *draft=&session->talk;
    if(!draft->active)return edFail(error,"Select this conversation again.");
    EdTalk *list;
    int count=edTalks(&d->now,a[0],&list,error);
    if(count<0)return 0;
    int i=0;
    while(i<count && list[i].step!=a[1])i++;
    int ok=0;
    if(i==count || (draft->dirty && (draft->script!=a[0] || draft->step!=a[1])))goto done;
    EdTalk *t=list+i;
    if(command==TALK_APPLY){
        if(draft->dirty && edTalkSet(d,t,draft->values[0],draft->values+1,error)){
            *draft=(EditorTalkDraft){0};
            ok=1;
        }
        goto done;
    }
    if(!draft->dirty || command==TALK_RESET){
        draft->script=t->script;draft->step=t->step;
        for(int j=0;j<=t->count;j++)draft->values[j]=edTalkValue(t,j);
    }
    if(command==TALK_ASSIGN){
        char text[2];
        if(!edLine(&d->now,a[3],NULL,text,sizeof text) || !*text ||
           !edTalkAssign(t,draft->values,a[2],a[3]))goto done;
    }
    draft->dirty=edTalkChanged(t,draft->values);
    actionDraftRows(t,draft->values);
    EM_ASM({self.tpmMap.panel=({...self.tpmMap.rows,dirty:$0,slot:$1});},
           draft->dirty,command==TALK_RESET?0:a[2]);
    ok=1;
done:
    if(!ok && !*error)edFail(error,"Select this conversation again.");
    free(list);
    return ok;
}

static int actionStep(EdDoc *d,const int *a,int len,char error[160]){
    int home=edScriptHome(&d->now,actionActor(d));
    EdStep step;
    if(home<0 || home!=a[0] || !edStepRead(d->now.lvl,d->now.size,a[0],a[1],&step) ||
       len!=2+step.count)return edFail(error,"Select an actor using this script first.");
    EdVersion next;
    if(!edDraft(d,&next,error))return 0;
    if(!edStepSet(next.lvl,next.size,a[0],a[1],a+2,error)){
        edVersionFree(&next);
        return 0;
    }
    return edCommit(d,&next,error);
}

/* The floor below the entered point can be a mission piece or static terrain. */
typedef struct {EdRay ray;int ceiling,found;EdVec hit;} ActionFloor;
static int actionFloorPiece(void *ctx,const EdTriangle *tri,int event){
    (void)event;
    ActionFloor *f=ctx;
    EdTriangle face=*tri;
    EdTerrain t={.tri=&face,.triangles=1};
    EdVec hit;
    if(edTrace(&t,f->ray,f->ceiling,1,NULL,&hit) && (!f->found || hit.z>f->hit.z)){
        f->found=1;f->hit=hit;
    }
    return 1;
}

static int actionItem(EditorSession *session,const int *a,char error[160]){
    EdDoc *d=session->doc;
    EdItemChoice item={d->now.serial,a[0],a[1]};
    if((unsigned)a[2]>2 || (a[2]==1 && !edEventPosition(a[3],a[4],a[5])))
        return edFail(error,"Keep the item inside the map.");
    if(!a[2])return edItemApply(d,item,0,0,0,0,error);
    if(a[2]==2){
        if(session->placing!=PLACE_ITEM || session->item.serial!=item.serial ||
           session->item.flag!=item.flag || session->item.button!=item.button ||
           (unsigned)a[3]>65535 || (unsigned)a[4]>65535 || a[5])
            return edFail(error,"Choose the item again in the current Bonus map.");
        session->placing=PLACE_NONE; /* The page returns to the form even on a miss. */
        /* Use the same camera, distance limit and piece mesh as gun placement. */
        _Static_assert(offsetof(WebMap,doc)==0,"Map document must be first");
        WebScene *scene=&((WebMap *)d)->scene;
        EdViewport *v=&scene->view;
        EdVec p;
        if(!scene->mesh.draw.texture || scene->serial!=d->now.serial ||
           edViewFloor(v,d,&scene->mesh,a[3]*v->camera.w/65536,a[4]*v->camera.h/65536,&p)!=ED_SNAPPED)
            return edFail(error,"No floor here. Choose another surface.");
        return edItemApply(d,item,1,round(p.x),round(p.y),round(p.z),error);
    }
    ActionFloor f={.ray={{a[3],a[4],100000},{0,0,-1}},.ceiling=a[5]};
    f.found=edTrace(&d->terrain,f.ray,f.ceiling,1,NULL,&f.hit);
    if(!edPieces(d,actionFloorPiece,&f,error))return 0;
    if(!f.found)return edFail(error,"No floor here. Check X, Y and the maximum height.");
    return edItemApply(d,item,1,a[3],a[4],(int)lround(f.hit.z),error);
}

EM_JS(int,actionMissionBytes,(uint16_t *dest,int limit),{
    const s=self.tpmMap.action.source;
    if(typeof s!=="string" || !s.length || s.length>limit)return 0;
    for(let i=0;i<s.length;i++)if(!s.charCodeAt(i) || s.charCodeAt(i)>255)return 0;
    if(dest){
        for(let i=0;i<s.length;i++)HEAPU16[(dest>>1)+i]=s.charCodeAt(i);
        HEAPU16[(dest>>1)+s.length]=0;
    }
    return s.length;
});

static int actionRules(EdDoc *d,char error[160]){
    int len=actionMissionBytes(NULL,ED_MAX_MIS);
    if(!len || !*d->now.mis)return edFail(error,"Enter a bonus mission of up to 512 KB using single-byte characters.");
    uint16_t *text=malloc((len+1)*sizeof *text);
    if(!text)return edFail(error,"Not enough memory for the mission.");
    char *mis=actionMissionBytes(text,len)==len?edRulesEncode(d->now.mis,text,1,error):NULL;
    if(!mis){free(text);return 0;}
    int line=edChangedRecord(d->now.mis,mis);
    if(line){
        free(mis);
        edFail(error,"Keep protected mission lines unchanged in their original rules.");
    }else{
        if(edChangeMis(d,mis,error)){free(text);return 1;}
        line=edRulesErrorLine(error);
    }
    if(line){
        char *src=(char *)text;
        for(int i=0;i<=len;i++)src[i]=(char)text[i];
        ActionSelection s=actionSelection(src,line);
        EM_ASM({self.tpmMap.action.selection=([$0,$1,$2]);},s.line,s.start,s.end);
    }
    free(text);
    return 0;
}

/* args stays empty for the map dispatcher. Reject fractional, missing and
   oversized operands before converting them to the native command types. */
EM_JS(int,actionRead,(int *values,int *length),{
    const e=self.tpmMap;
    const c=e.action;
    if(!c || !e.actions || c.token!==e.actions.token)return -1;
    const a=c.values;
    if(!Array.isArray(a) || a.length>16)return -1;
    for(let i=0;i<a.length;i++){
        if(!Number.isInteger(a[i]) || a[i]<-32768 || a[i]>65535)return -1;
        HEAP32[(values>>2)+i]=a[i];
    }
    HEAP32[length>>2]=a.length;
    return ["inspect","link","step","talk","switch","rules","item","motion","play","stop","assign","reset"].indexOf(c.command);
});

static int actionRun(EditorSession *session,int command,const int *a,int n,char error[160]){
    EdDoc *d=session->doc;
    static const int arity[]={1,3,-1,2,3,0,6,13,1,0,4,2};
    if((unsigned)command>=sizeof arity/sizeof *arity || n<0 || n>16 || (n && !a) ||
       (arity[command]>=0?n!=arity[command]:n<2))
        return edFail(error,"Check the values or reopen the tool for the current selection.");
    if(session->talk.dirty && command!=8 && command!=9 && command!=TALK_APPLY &&
       command!=TALK_ASSIGN && command!=TALK_RESET)
        return edFail(error,"Check the values or reopen the tool for the current selection.");
    if(command==0){
        if(!actionPanel(d,a[0],error))return 0;
        editorRecordingStop();
        session->talk=(EditorTalkDraft){.active=a[0]==PANEL_DIALOGUE};
        return 1;
    }
    if(command!=8 && command!=TALK_ASSIGN && command!=TALK_RESET)editorRecordingStop();
    switch(command){
    case 1:return edSetLink(d,actionActor(d),a[0],a[1],a[2],error);
    case 2:return actionStep(d,a,n,error);
    case TALK_APPLY:case TALK_ASSIGN:case TALK_RESET:return actionTalk(session,command,a,error);
    case 4:{
        EdMechanism *rows;
        int count=edMechanisms(d,&rows,error);
        if(count<0)return 0;
        int ok=a[0]>=0 && a[0]<count?edRetargetMechanism(d,rows+a[0],a[1],a[2],error):
            edFail(error,"Select a switch first.");
        free(rows);
        return ok;
    }
    case 5:return actionRules(d,error);
    case 6:return actionItem(session,a,error);
    case 7:{
        EdMotion motion={d->now.serial,a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],
                         a[9],a[10],a[11],a[12]};
        return edMotionApply(d,&motion,error);
    }
    case 8:{
        static int last=-1;
        char text[2];
        int speech;
        if(!edLine(&d->now,a[0],&speech,text,sizeof text))return edFail(error,"Choose a recorded line.");
        if(last==speech && !editorRecordingDone())return editorRecordingStop();
        last=speech;
        const char *why=editorRecordingPlay(speech,0);
        return !why || edFail(error,"%s",why);
    }
    default:return 1;
    }
}

static int editorActionsChange(EditorSession *session,char error[160]){
    int a[16]={0},n=0;
    int command=actionRead(a,&n);
    int ok=actionRun(session,command,a,n,error);
    EM_ASM({
        const e=self.tpmMap;
        e.send({event:"actions",command:e.action && e.action.command,error:UTF8ToString($0),
                selection:e.action.selection,panel:$1?e.panel:null});
        e.panel=null;
    },error,ok);
    return ok;
}
#endif
