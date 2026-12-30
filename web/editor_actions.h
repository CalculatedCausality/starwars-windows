#ifndef WEB_EDITOR_ACTIONS_H
#define WEB_EDITOR_ACTIONS_H

#include "../native/editor/dialogue.h"
#include "../native/editor/mechanisms.h"
#include "../native/editor/item_rules.h"
#include "../native/editor/motion_rules.h"
#include "../native/editor/pieces.h"

/* Never send pointers, byte offsets or editable ranges back as authority.
   A selection, reload (including serial zero), undo or save expires the form. */
static int actionActor(const EdDoc *d){
    EdRef s=d->now.selected;
    return s.type==ED_ACTOR || s.type==ED_WAY?s.id:-1;
}

static void editorActionsState(EdDoc *d){
    const uint8_t *actor=edSpawn(&d->now,actionActor(d));
    EM_ASM({
        const e=self.tpmMap;
        e.actions=({token:(e.actions?e.actions.token:0)+1,actor:$0,home:$1,movers:$2});
    },actionActor(d),actor?actor[64]:-1,d->terrain.movers);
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

static int actionScripts(EdDoc *d,int dialogue,char error[160]){
    EdVersion *v=&d->now;
    for(int i=0;i<edCount(v,8);i++){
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
        EM_ASM({self.tpmMap.panel.scripts[$0]=[];},script);
        for(int i=0;i<n;i++){
            EdStep *s=steps+i;
            EM_ASM({
                self.tpmMap.panel.scripts[$0].push({op:$1,name:UTF8ToString($2),target:$3,
                    question:$4,fields:[]});
            },script,s->op,s->name,s->target,s->question);
            for(int j=0;j<s->count;j++){
                EM_ASM({
                    self.tpmMap.panel.scripts[$0][$1].fields.push({
                        name:UTF8ToString($2),value:$3,edit:$4,low:$5,high:$6});
                },script,i,s->fields[j],s->args[j],s->editable&(1u<<j),s->low[j],s->high[j]);
            }
        }
        for(int i=0;i<count;i++){
            EdTalk *t=talks+i;
            EM_ASM({
                self.tpmMap.panel.talks.push({script:$0,step:$1,ids:[$2],dest:[$3]});
            },script,t->step,t->text,t->fallback);
            for(int j=0;j<t->count;j++){
                EM_ASM({
                    const list=self.tpmMap.panel.talks;
                    const t=list[list.length-1];
                    t.ids.push($0);t.dest.push($1);
                },t->replies[j].text,t->replies[j].then);
            }
        }
        free(talks);free(steps);
    }
    for(int i=0;i<edCount(v,0x14c);i++)
        EM_ASM({self.tpmMap.panel.actors.push($0);},edSpawn(v,i)[64]);
    return 1;
}

static int actionSwitches(EdDoc *d,char error[160]){
    EdMechanism *rows;
    int n=edMechanisms(d,&rows,error);
    if(n<0)return 0;
    for(int i=0;i<n;i++){
        EdMechanism *m=rows+i;
        for(int j=0;j<m->count;j++){
            EM_ASM({
                self.tpmMap.panel.switches.push({row:$0,index:$1,block:$2,kind:$3,
                    use:$4,floor:$5,target:$6,mover:$7,shared:$8,selected:$9,xyz:[$10,$11,$12]});
            },i,j,m->slot,m->kind,m->use,m->floor,m->target[j],m->mover[j].id,m->shared,
              edMechMatch(m,j,ED_MECH_SELECTED,d->now.selected),m->x,m->y,m->z);
        }
    }
    free(rows);
    return 1;
}

enum { PANEL_LINKS,PANEL_SCRIPT,PANEL_DIALOGUE,PANEL_SWITCHES,PANEL_RULES,PANEL_ITEMS,PANEL_MOTION };
static int actionPanel(EdDoc *d,int panel,char error[160]){
    EdVersion *v=&d->now;
    EM_ASM({
        self.tpmMap.panel=({links:[],scripts:[],actors:[],lines:[],talks:[],switches:[],
            items:[],messages:[],buttons:[],platforms:[]});
    });
    if(panel==PANEL_ITEMS || panel==PANEL_SCRIPT){
        for(int i=ITEM_FIRST_FLAG;i<=ITEM_LAST_FLAG;i++)
            EM_ASM({self.tpmMap.panel.items.push([$0,UTF8ToString($1),$2]);},i,itemName(i),edItemPlaced(d,i));
    }
    switch(panel){
    case PANEL_LINKS:{
        const uint8_t *s=edSpawn(v,actionActor(d));
        if(!s)return edFail(error,"Select an actor first.");
        for(int i=0;i<ED_LINKS;i++){
            EM_ASM({self.tpmMap.panel.links.push({name:UTF8ToString($0),slots:[]});},edLinkNames[i]);
            for(int j=0;j<edLinkCount(i);j++){
                if(i==ED_DEATH && j>edShort(s+96))break;
                EM_ASM({self.tpmMap.panel.links[$0].slots.push($1);},i,edGetLink(s,i,j));
            }
        }
        break;
    }
    case PANEL_SCRIPT:
        for(int i=28;i<=182;i++)if(itemMessageName(i))
            EM_ASM({self.tpmMap.panel.messages.push([$0,UTF8ToString($1)]);},i,itemMessageName(i));
        return actionScripts(d,0,error);
    case PANEL_DIALOGUE:return actionScripts(d,1,error);
    case PANEL_SWITCHES:return actionSwitches(d,error);
    case PANEL_RULES:
        actionText(-1,0,v->mis,strlen(v->mis));
        if(v->selected.type==ED_EVENT && (unsigned)v->selected.id<(unsigned)d->eventCount)
            EM_ASM({self.tpmMap.panel.line=$0;},d->events[v->selected.id].line);
        break;
    case PANEL_ITEMS:
        for(int i=0;i<d->eventCount;i++)if(edItemUnlocked(d,i))
            EM_ASM({self.tpmMap.panel.buttons.push([$0,UTF8ToString($1)]);},i,d->events[i].values[0]);
        break;
    case PANEL_MOTION:
        for(int button=0;button<=1;button++){
            int ids[192],n=edMotionChoices(d,button,ids);
            for(int i=0;i<n;i++){
                EM_ASM({
                    const p=self.tpmMap.panel;
                    ($0?p.buttons:p.platforms).push([$1,UTF8ToString($2)]);
                },button,ids[i],d->events[ids[i]].values[0]);
            }
        }
        break;
    default:return edFail(error,"Choose an editor tool.");
    }
    return 1;
}

static int actionTalk(EdDoc *d,const int *a,int len,char error[160]){
    EdTalk *list;
    int count=edTalks(&d->now,a[0],&list,error);
    if(count<0)return 0;
    int i=0;
    while(i<count && list[i].step!=a[1])i++;
    int ok=i<count && len==3+list[i].count?edTalkSet(d,list+i,a[2],a+3,error):
        edFail(error,"Select this conversation again.");
    free(list);
    return ok;
}

static int actionStep(EdDoc *d,const int *a,int len,char error[160]){
    const uint8_t *s=edSpawn(&d->now,actionActor(d));
    EdStep step;
    if(!s || s[64]!=a[0] || !edStepRead(d->now.lvl,d->now.size,a[0],a[1],&step) ||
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

static int actionItem(EdDoc *d,const int *a,char error[160]){
    EdItemChoice item={d->now.serial,a[0],a[1]};
    if(!a[2])return edItemApply(d,item,0,0,0,0,error);
    if(a[2]==2){
        /* Use the same camera, distance limit and piece mesh as gun placement. */
        _Static_assert(offsetof(WebMap,doc)==0,"Map document must be first");
        WebScene *scene=&((WebMap *)d)->scene;
        EdViewport *v=&scene->view;
        EdVec p;
        if(!scene->mesh.draw.texture || scene->serial!=d->now.serial ||
           a[3]<0 || a[4]<0 ||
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

EM_JS(int,actionMissionBytes,(char *dest,int limit),{
    const s=self.tpmMap.action.source;
    if(typeof s!=="string" || !s.length || s.length>limit)return 0;
    for(let i=0;i<s.length;i++)if(!s.charCodeAt(i) || s.charCodeAt(i)>255)return 0;
    if(dest){
        for(let i=0;i<s.length;i++)HEAPU8[dest+i]=s.charCodeAt(i);
        HEAPU8[dest+s.length]=0;
    }
    return s.length;
});

static int actionRules(EdDoc *d,char error[160]){
    int len=actionMissionBytes(NULL,ED_MAX_MIS);
    if(!len || !*d->now.mis)return edFail(error,"Use a nonblank Expanded mission of up to 512 KB with single-byte characters.");
    char *mis=malloc(len+1);
    if(!mis)return edFail(error,"Not enough memory for the mission.");
    actionMissionBytes(mis,len);
    return edChangeMis(d,mis,error);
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
    return ["inspect","link","step","talk","switch","rules","item","motion","play","stop"].indexOf(c.command);
});

static int actionRun(EdDoc *d,int command,const int *a,int n,char error[160]){
    static const int arity[]={1,3,-1,-1,3,0,6,13,1,0};
    if((unsigned)command>=sizeof arity/sizeof *arity || (arity[command]>=0 && n!=arity[command]))
        return edFail(error,"Check the values or reopen the tool for the current selection.");
    if(command!=8)editorRecordingStop();
    switch(command){
    case 0:return actionPanel(d,a[0],error);
    case 1:return edSetLink(d,actionActor(d),a[0],a[1],a[2],error);
    case 2:return actionStep(d,a,n,error);
    case 3:return actionTalk(d,a,n,error);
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
    case 6:return actionItem(d,a,error);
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

static int editorActionsChange(EdDoc *d,char error[160]){
    int a[16]={0},n=0;
    int command=actionRead(a,&n);
    int ok=actionRun(d,command,a,n,error);
    EM_ASM({
        const e=self.tpmMap;
        e.send({event:"actions",command:e.action && e.action.command,error:UTF8ToString($0),
                panel:$1 && !$2?e.panel:null});
        e.panel=null;
    },error,ok,command);
    return ok;
}
#endif
