#include "platform.h"
#include "../native/levels.h"
#include "../native/editor/api.h"
#include "../native/editor/records.h"
#include "../native/editor/steps.h"
#include "../native/editor/raster.h"
#include "../native/editor/spatial.h"
#include "editor_view.h"
#include "editor_session.h"

/* The worker owns the only editable document. The game worker reopens the
   last committed pair, checking the source and copy before relocation. */
typedef struct {
    EdDoc doc;
    EdAtlas atlas;
    EdFiles files;
    WebScene scene;
    int original,index,revision;
    uint32_t source,mission;
} WebMap;

static void disposeMap(WebMap *m){
    edMeshFree(&m->scene.mesh);
    if(m->scene.kinds)editorModelsFree();
    edAtlasFree(&m->atlas);
    edDocumentFree(&m->doc);
}

static const char *mapNameAt(int i){
    return i<0?NULL:i<campaignCount?campaignLevels[i]:customLevelName(customIdAt(i-campaignCount));
}

static uint8_t *readAsset(const char *dir,const char *name,const char *ext,
                          size_t limit,size_t *size,char error[160]){
    char path[MAX_PATH];
    snprintf(path,sizeof path,"%s/%s.%s",dir,name,ext);
    if(*dir && strcmp(ext,"MIS"))return edReadSource(path,limit,size,error);
    FILE *f=fopen(path,"rb");
    long n=-1;
    uint8_t *p=NULL;
    if(f && !fseek(f,0,SEEK_END))n=ftell(f);
    if(n<0 || (size_t)n>limit || fseek(f,0,SEEK_SET) || !(p=malloc(n+1)) ||
       fread(p,1,n,f)!=(size_t)n || ferror(f)){
        free(p);p=NULL;
        edFail(error,"Could not read %s.",path);
    }else{
        p[n]=0;*size=n;
    }
    if(f)fclose(f);
    return p;
}

/* Single transaction for both files, with optimistic concurrency between
   tabs. Only the worker's private MEMFS scratch files ever receive a write. */
EM_ASYNC_JS(int, mapStore,(const char *name,int original,unsigned source,unsigned mission,
                          int revision,const uint8_t *lvl,int bytes,const char *mis,int length,
                          unsigned lvlHash,unsigned misHash,uint32_t *checks),{
    const key=(original?"base/":"expanded/")+UTF8ToString(name)+"/"+(source>>>0)+"/"+(mission>>>0);
    let db;
    try {
        db=await new Promise((resolve,reject)=>{
            const req=indexedDB.open("tpm-map-editor",1);
            req.onupgradeneeded=()=>req.result.createObjectStore("levels");
            req.onerror=req.onblocked=()=>reject();
            req.onsuccess=()=>resolve(req.result);
        });
        const row=await new Promise((resolve,reject)=>{
            const tx=db.transaction("levels",lvl?"readwrite":"readonly");
            const store=tx.objectStore("levels");
            const req=store.get(key);
            let result;
            req.onsuccess=()=>{
                result=req.result;
                if(!lvl)return;
                if((result?result.revision:0)!==revision){result=-2;return;}
                store.put({revision:revision+1,lvl:HEAPU8.slice(lvl,lvl+bytes),
                    mis:HEAPU8.slice(mis,mis+length),lvlHash,misHash},key);
                result=revision+1;
            };
            tx.oncomplete=()=>resolve(result);
            tx.onabort=()=>reject(tx.error);
        });
        if(lvl)return row;
        if(row===undefined)return 0;
        if(!(row.lvl instanceof Uint8Array) || !(row.mis instanceof Uint8Array) ||
           row.lvl.length>16777216 || row.mis.length>524288 ||
           !Number.isInteger(row.revision) || row.revision<=0)return -3;
        FS.writeFile("/tpm-copy.LVL",row.lvl);
        FS.writeFile("/tpm-copy.MIS",row.mis);
        HEAPU32[checks>>2]=row.lvlHash;
        HEAPU32[(checks>>2)+1]=row.misHash;
        return row.revision;
    } catch(e){return -1;}
    finally {if(db)db.close();}
});

static int loadMap(WebMap *m,int index,int original,FILE **script,char error[160]){
    EdDoc *d=&m->doc;
    EdVersion *v=&d->now;
    const char *name=mapNameAt(index);
    /* Reject retired campaign copies before reading any assets or browser storage. */
    if(!name || original!=(index<campaignCount))return edFail(error,"Choose a Base or Bonus map.");
    int custom=customLevelId(name);
    const char *art=custom?customLevelName(customMapId(custom)):name;
    const char *dir=original?"modding/extracted":"modding/built";
    m->files=(EdFiles){.name=name,.source=dir,.art=art,.original=original};
    m->index=index;m->original=original;
    d->name=name;d->city=!strcmp(name,"BIGCITY");
    v->lvl=readAsset(dir,name,"LVL",ED_MAX_LEVEL,&v->size,error);
    if(!v->lvl)return 0;
    size_t len=0;
    v->mis=original?calloc(1,1):(char *)readAsset("modding/built",art,"MIS",ED_MAX_MIS,&len,error);
    if(!v->mis || memchr(v->mis,0,len))return edFail(error,"Cannot read the mission for %s.",name);
    m->source=edCheck(v->lvl,v->size);m->mission=edCheck(v->mis,len);
    uint32_t checks[2]={0};
    m->revision=mapStore(name,original,m->source,m->mission,0,NULL,0,NULL,0,0,0,checks);
    if(m->revision<0)return edFail(error,"Cannot open this browser's map storage. Check site data permissions.");
    if(m->revision){
        EdVersion source=*v;
        *v=(EdVersion){0};
        v->lvl=readAsset("","tpm-copy","LVL",ED_MAX_LEVEL,&v->size,error);
        v->mis=(char *)readAsset("","tpm-copy","MIS",ED_MAX_MIS,&len,error);
        int valid=v->lvl && v->mis && !memchr(v->mis,0,len) &&
            edCheck(v->lvl,v->size)==checks[0] && edCheck(v->mis,len)==checks[1] &&
            edRecordsValid(&source,error) && edRecordsValid(v,error) &&
            edModelChange(&m->files,&source,v,error);
        edVersionFree(&source);
        if(!valid)return *error?0:edFail(error,"The saved map or mission is damaged.");
    }else if(script)return edFail(error,"Save a copy before playing.");
    if(!edMissionMode(v->mis,original,error) || !edViewVersion(d,v,error))return 0;
    for(int i=0;i<edCount(v,32);i++){
        EdStep step;
        if(!edStepRead(v->lvl,v->size,i,0,&step))return edFail(error,"Invalid script %d in %s.",i,name);
    }
    if(script){
        if(!original && !(*script=fopen("/tpm-copy.MIS","rb")))return edFail(error,"Cannot open the saved mission.");
        return 1;
    }
    uint8_t *vrj=readAsset(dir,art,"VRJ",ED_MAX_LEVEL,&len,error);
    if(!vrj)return 0;
    int ok=edAtlasRead(&m->atlas,v->lvl,v->size,&d->terrain,vrj,len,d->city,error);
    free(vrj);
    return ok;
}

int editorPlayData(const char *base,int original,unsigned char **data,unsigned *size,
                   FILE **script,EdTextures *extra,char error[160]){
    WebMap m={0};
    *script=NULL;*extra=(EdTextures){0};
    int i=0;
    while(mapNameAt(i) && _stricmp(base,mapNameAt(i)))i++;
    int ok=loadMap(&m,i,original,script,error);
    if(ok && !edGunTextures(&m.files,&m.doc.now,extra,error)){
        if(*script){fclose(*script);*script=NULL;}
        ok=0;
    }
    if(ok){
        *data=m.doc.now.lvl;*size=m.doc.now.size;
        m.doc.now.lvl=NULL;
    }
    disposeMap(&m);
    return ok;
}

static int saveMap(WebMap *m,char error[160]){
    EdVersion *v=&m->doc.now;
    if(!edGunTextures(&m->files,v,NULL,error))return 0;
    size_t len=strlen(v->mis);
    int rev=mapStore(m->doc.name,m->original,m->source,m->mission,m->revision,
                     v->lvl,v->size,v->mis,len,edCheck(v->lvl,v->size),edCheck(v->mis,len),NULL);
    if(rev==-2)return edFail(error,"Another tab saved this map. Reopen it to load that copy.");
    if(rev<1)return edFail(error,"Save failed. Check this browser's storage space and site permissions.");
    m->revision=rev;m->doc.saved=v->serial;
    return 1;
}

EM_JS(void, mapInit,(int index,int count),{
    const e=self.tpmMap={commands:[],levels:[],send:msg=>self.postMessage({type:"editor",...msg})};
    e.stop3D=()=>{
        if(e.stopped)return;
        e.stopped=true;
        if(e.endFrame)e.endFrame();
        e.send({event:"deviceLost"});
    };
    e.commands.push=function(data){
        const n=Array.prototype.push.call(this,data);
        if(e.wake)e.wake();
        return n;
    };
    self.addEventListener("message",({data})=>{
        if(!data || data.type!=="editor")return;
        if(data.op==="surface"){e.canvas=data.canvas;return;}
        if(!Array.isArray(data.args))data.args=null;
        data.path=null;
        if(data.op==="view"){e.view=data;if(e.wake)e.wake();return;}
        const last=e.commands[e.commands.length-1],a=data.args;
        if(data.op==="nav" && last && last.op==="nav" && last.token===data.token &&
           a && last.args && ((a[0]===4 && a.length===16) || (a[0]===10 && a.length===10)) &&
           last.args.length===a.length && a.every((v,i)=>Number.isFinite(v) &&
             ((a[0]===4?(i===10 || i===11):i===9) || v===last.args[i]))){
            // Keep excursions for C's gesture threshold, even on a return to origin.
            if(a[0]===4){
                data.path=last.path||[];
                data.path.push(last.args);
            }
            e.commands.pop();
        }
        e.commands.push(data);
    });
    e.start=()=>e.send({event:"start",index,count,levels:e.levels});
});

EM_ASYNC_JS(void,editorWait,(int rendered),{
    const e=self.tpmMap;
    if(rendered){
        // Limit work in flight even when software rendering spans many refreshes.
        const gpu=self.tpmGPU;
        try{
            const done=Promise.all([new Promise(resolve=>requestAnimationFrame(resolve)),
                                    gpu.submitted?gpu.submitted():null]);
            await Promise.race([done,new Promise(resolve=>{e.endFrame=resolve;})]);
        }catch(error){e.stop3D();}
        finally{e.endFrame=null;}
    }
    if(!e.commands.length && !e.view)await new Promise(resolve=>{e.wake=resolve;});
    e.wake=null;
});

EM_JS(int, mapCommand,(double *raw),{
    const e=self.tpmMap;
    const data=e.commands.shift() || e.view;
    if(!data)return 0;
    if(data===e.view)e.view=null;
    const ops=["","view","open","select","apply","move","undo","redo","save","play",
               "clone","point","block","paste","clear","exit","actions","scene","gun","draft","dismiss","search","place",
               "filter","choose","copy","nav","eventDraft"];
    if(data.op==="eventDraft")e.eventFields=data.source;
    e.path=data.path;
    if(data.op==="actions" || data.op==="search" || data.op==="filter" || data.op==="nav")e.action=data;
    const p=raw>>3, n=Array.isArray(data.args)?data.args.length:-1;
    HEAPF64[p]=typeof data.token==="number"?data.token:NaN;
    HEAPF64[p+1]=n;
    for(let i=0;i<n && i<16;i++)HEAPF64[p+2+i]=typeof data.args[i]==="number"?data.args[i]:NaN;
    return ops.indexOf(data.op)||-1;
});

static int renderMap(WebMap *m,int a[],char error[160]){
    int w=a[0],h=a[1];
    if(w<1 || h<1 || w>4096 || h>4096 || w*h>5000000 || a[4]<=0)return 0;
    uint32_t *p=malloc(w*h*4);
    if(!edRaster(&m->doc.terrain,&m->atlas,p,w,h,a[2],a[3],a[4]/1000000.,a[5])){
        free(p);return edFail(error,"Could not draw the map.");
    }
    for(int i=0;i<w*h;i++){
        unsigned c=p[i];
        p[i]=0xff000000u|(c&0xff00)|(c>>16)|((c&255)<<16);
    }
    EM_ASM({
        const pixels=HEAPU8.slice($0,$0+$1);
        self.postMessage({type:"editor",event:"image",pixels,id:$2},[pixels.buffer]);
    },p,w*h*4,a[6]);
    free(p);
    return 1;
}

EM_JS(int,readEventFields,(char *out,int count),{
    const values=self.tpmMap.eventFields;
    if(!Array.isArray(values) || values.length!==count)return 0;
    for(let i=0;i<count;i++){
        const v=values[i];
        if(typeof v!=="string" || v.length>=128)return 0;
        for(let j=0;j<v.length;j++){
            const c=v.charCodeAt(j);
            if(!c || c>255)return 0;
            HEAPU8[out+128*i+j]=c;
        }
        HEAPU8[out+128*i+v.length]=0;
    }
    return 1;
});
static void sendInspector(EdDoc *d,EdRef ref,int donor){
    EdItem r;
    if(!edItem(d,ref,&r))return;
    EM_ASM({self.tpmMap.selected=({type:$0,id:$1,point:$2,title:UTF8ToString($3)});},ref.type,ref.id,ref.point,r.title);
    EditorEventForm event;
    int mission=ref.type==ED_EVENT;
    if(mission)r.count=editorEventForm(d,&event);
    else editorFields(ref,&r);
    EM_ASM({
        self.tpmMap.inspector=({route:$0,actor:$1,block:$2,paste:$3,focus:$4,edits:$5,mission:$6});
    },ref.type==ED_ACTOR,ref.type==ED_ACTOR || ref.type==ED_WAY,ref.type==ED_BLOCK,donor>=0,r.location,r.count,mission);
    for(int i=0;i<r.count;i++){
        if(mission){
            EditorEventField *p=event.fields+i;
            EM_ASM({
                const value=String.fromCharCode(...HEAPU8.subarray($1,$1+$2));
                self.tpmMap.fields.push([UTF8ToString($0),value,$3,$4,UTF8ToString($5),[]]);
            },p->name,event.original.values[i],strlen(event.original.values[i]),p->low,p->high,p->type);
            if(!strcmp(p->type,"select"))for(int flag=p->low;flag<=p->high;flag++)
                EM_ASM({self.tpmMap.fields[$0][5].push([$1,UTF8ToString($2)]);},i,flag,itemName(flag));
            continue;
        }
        EdField f=r.field[i];
        EM_ASM({self.tpmMap.fields.push([UTF8ToString($0),$1,$2,$3]);},f.label,f.value,f.low,f.high);
    }
}

#include "editor_actions.h"
#include "editor_navigation.h"
static void sendObjects(EditorSession *session,const int *a){
    EditorList *list=&session->list;
    char query[128];
    const char *text=actionQuery(query,sizeof query)?query:NULL;
    editorFilter(list,session->doc->now.selected,a[0],a[1],a[2],text);
    list->request=a[3];
    EM_ASM({self.tpmMap.rows=[];});
    if(a[0]==ED_BLOCK){
        editorBlocks(list,session->doc,text);
        for(int i=0;i<list->matches && i<200;i++){
            EdItem item;
            if(edItem(session->doc,(EdRef){ED_BLOCK,list->blocks[i]},&item))
                EM_ASM({self.tpmMap.rows.push([$0,UTF8ToString($1)]);},i,item.title);
        }
    }
    for(int i=0;i<list->count;i++){
        EditorObject *o=list->rows+i;
        if(!o->shown)continue;
        char label[104];
        snprintf(label,sizeof label,"%s%s",o->ref.type==ED_ACTOR?"Actor ":"",o->title);
        EM_ASM({self.tpmMap.rows.push([$0,UTF8ToString($1)]);},i,label);
    }
    EM_ASM({
        const e=self.tpmMap;
        e.send({event:"objects",token:$0,request:$1,rows:e.rows,index:$2,help:UTF8ToString($3),hint:UTF8ToString($4)});
        e.rows=null;
    },session->generation,list->request,list->index,a[0]==ED_BLOCK?
      "Select a block, choose Copy block, then select the destination and choose Paste block. Undo reverses one change.":
      a[0]==ED_EVENT?"Choose a mission line and edit its fields. Apply updates Mission rules. Reset restores the current line.":
      a[1]?list->hint:"Select an object in the list or on the map. Drag its marker to move it. Apply saves field changes to the map.",list->hint);
}
static void sendState(WebMap *m,EditorSession *session,int op){
    EdDoc *d=&m->doc;
    EdVersion *v=&d->now;
    int changed=op==OPEN || !session->generation || session->publishedSerial!=v->serial;
    EdRef old=session->publishedSelection;
    int selection=old.type!=v->selected.type || old.id!=v->selected.id || old.point!=v->selected.point;
    int inspect=changed || selection || session->pending;
    if(op==OPEN){session->list.donor=-1;session->camera.scale=.22;}
    int oldRoute=old.type==ED_ACTOR || old.type==ED_WAY?old.id:-1;
    int newRoute=v->selected.type==ED_ACTOR || v->selected.type==ED_WAY?v->selected.id:-1;
    if(changed || oldRoute!=newRoute){
        if(!editorCollect(&session->list,d))EM_ASM({self.tpmMap.send({event:"error",message:"Not enough memory for the object list."});});
        session->publishedSerial=v->serial;
    }
    session->publishedSelection=v->selected;
    if(inspect){
        EM_ASM({self.tpmMap.fields=[];});
        sendInspector(d,v->selected,session->list.donor);
    }
    sessionPublish(session);
    editorActionsState(d,session->generation);
    EM_ASM({self.tpmMap.forms=[];});
    for(int i=0;i<2;i++){
        EditorForm f=editorForm(d,m->revision,i);
        EM_ASM({self.tpmMap.forms.push({status:UTF8ToString($0),discard:UTF8ToString($1),
            leave:UTF8ToString($2),blocked:UTF8ToString($3),dismiss:UTF8ToString($4)});},
            f.status,f.discard,f.leave,f.blocked,f.dismiss);
    }
    EM_ASM({
        const e=self.tpmMap;
        e.send({event:"state",forms:e.forms,fields:e.fields,selected:e.selected,inspector:e.inspector,index:$0,original:$1,
                actions:e.actions,undo:$2,redo:$3,dirty:$4,revision:$5,opened:$6,saved:$7,
                inspect:$8,redraw:$9});
    },m->index,m->original,d->cursor,d->total-d->cursor,d->saved!=v->serial,m->revision,
      op==OPEN,op==SAVE,inspect,changed || selection);
}

static int changeMap(WebMap *m,EditorSession *session,int op,int a[],char error[160]){
    EdDoc *d=&m->doc;
    EdRef s=d->now.selected;
    switch(op){
    case ACTIONS:return editorActionsChange(session,error);
    case GUN:{
        EdRay ray={{a[0],a[1],100000},{0,0,-1}};
        EdVec p;
        if(!edTrace(&d->terrain,ray,a[2],1,NULL,&p))
            return edFail(error,"Choose a floor for the mounted gun.");
        return edInsertGun(&m->files,d,round(p.x),round(p.y),round(p.z),error);
    }
    case SELECT:{
        EdRef ref={a[0],a[1],a[2]};
        EdItem item;
        if(!edItem(d,ref,&item))return edFail(error,"Choose an object on this map.");
        d->now.selected=ref;
        return 1;
    }
    case BLOCK:{
        EdRay ray={{a[0],a[1],100000},{0,0,-1}};
        int tri;
        if(!edTrace(&d->terrain,ray,a[2],1,&tri,NULL))return edFail(error,"No floor block here.");
        d->now.selected=(EdRef){ED_BLOCK,d->terrain.tri[tri].slot,0};
        return 1;
    }
    case PASTE:case CLEAR:
        return s.type==ED_BLOCK && edBlockChange(d,s.id,op==CLEAR?-1:a[0],error);
    case CLONE:case ADD_POINT:
        return (s.type==ED_ACTOR || s.type==ED_WAY) && edAppend(d,s.id,op==ADD_POINT,error);
    case APPLY:{
        if(session->draft.op==EVENT_DRAFT)
            return editorEventApply(d,&session->event,session->draft.args[0],error);
        int *values=session->draft.args;
        if(s.type==ED_EVENT)return edMove(d,s,values[0],values[1],values[2],0,error);
        return edApply(d,s,values,a[0],error);
    }
    case MOVE:return edMove(d,s,a[0],a[1],a[2],a[3],error);
    case UNDO:case REDO:return edHistory(d,op==UNDO,error);
    case SAVE:case PLAY:return saveMap(m,error);
    default:return edFail(error,"Unknown editor command.");
    }
}

int nativeEditor(HWND game,const char *base,int original,int test){
    (void)game;(void)test;
    WebMap m={0};
    EditorSession session={.doc=&m.doc};
    EditorCommand cmd={.op=OPEN,.args={-1,original}};
    double raw[18];
    int *a=cmd.args;
    for(int i=0;mapNameAt(i);i++)if(!_stricmp(base,mapNameAt(i)))a[0]=i;
    mapInit(a[0],campaignCount);
    for(int i=0;mapNameAt(i);i++){
        const char *label=i<campaignCount+podRow?levelNames[i]:mapNameAt(i);
        EM_ASM({self.tpmMap.levels.push(UTF8ToString($0));},label);
    }
    EM_ASM({self.tpmMap.start();});
    for(;;){
        int op=cmd.op;
        char *error=session.error;
        if(op==EVENT_DRAFT){
            if(!*error && readEventFields(&session.event.values[0][0],a[0])){
                session.eventInvalid=0;
                session.draft=cmd;
            }
            goto receive;
        }
        if(op==NAVIGATE){
            if(!*error && raw[2]==NAV_MOVE && session.input.active && !session.input.moved &&
               session.input.start.id==raw[11] && session.camera.scene){
                double point[2];
                for(int i=0;EM_ASM_INT({
                    const path=self.tpmMap.path;
                    const v=path && path[$0];
                    if(!v)return 0;
                    HEAPF64[$1>>3]=v[10];HEAPF64[($1>>3)+1]=v[11];return 1;
                },i,point);i++){
                    if(editorCrossed(&session.input,point[0],point[1])){session.input.moved=1;break;}
                }
            }
            if(!*error)navigate(&m,&session,raw+2);
            goto receive;
        }
        if(op==FILTER_OBJECTS){
            if(!*error)sendObjects(&session,a);
            goto receive;
        }
        if(op==SCRIPT_SEARCH){
            if(!*error)actionSearch(&m.doc,a[0],a[1]);
            goto receive;
        }
        if(*error){
            if(op==ACTIONS)EM_ASM({self.tpmMap.send({event:"actions",command:self.tpmMap.action.command,
                error:UTF8ToString($0)});},error);
            if(op==VIEW || op==PROPERTY_DRAFT)goto receive;
            goto report;
        }
        if(op==PROPERTY_DRAFT || op==PLACEMENT)goto receive;
        if(op==COPY_BLOCK){
            session.list.donor=m.doc.now.selected.id;
            EM_ASM({self.tpmMap.send({event:"copy",token:$0,id:$1});},session.generation,session.list.donor);
            goto receive;
        }
        if(op==DISMISS_DIALOGUE){
            session.talk=(EditorTalkDraft){0};
            goto receive;
        }
        if(op==EXIT_EDITOR)break;
        if(op==OPEN){
            WebMap next={0};
            if(loadMap(&next,a[0],a[1],NULL,error)){
                disposeMap(&m);m=next;
            }else disposeMap(&next);
        }else if(!m.doc.name)edFail(error,"Open a map first.");
        else if(op==VIEW)renderMap(&m,a,error);
        else if(op==SCENE){
            int result=editorView(&m.scene,&m.doc,&m.files,a,session.camera.cut,error);
            if(result==0)op=VIEW;
        }
        else if(!changeMap(&m,&session,op,a,error) && !*error)edFail(error,"Select a matching record first.");
        if(!*error && op==PLAY){
            HANDLE process=NULL;
            if(!editorPlayStart(m.doc.name,m.original,&process)){
                WaitForSingleObject(process,INFINITE);
                CloseHandle(process);
                op=SAVE;
            }else{
                sendState(&m,&session,SAVE);
                edFail(error,"Saved the copy, but the playtest could not start.");
            }
        }
report:
        if(*error)EM_ASM({self.tpmMap.send({event:"error",message:UTF8ToString($0),view:$1});},error,op==VIEW);
        else if(op!=VIEW){
            if(op!=ACTIONS)session.talk=(EditorTalkDraft){0};
            sendState(&m,&session,op);
        }
receive:
        while(!(op=mapCommand(raw))){
            int draw=m.scene.redraw && !EM_ASM_INT({return +!!self.tpmMap.stopped;});
            m.scene.redraw=0;
            if(draw){
                webPreviewPass(1);
                edViewDraw(&m.scene.view,&m.doc,&m.scene.mesh,m.scene.whole);
                webPreviewPass(0);
                webPresent();
            }
            editorWait(draw);
        }
        sessionRead(&session,&cmd,op,raw[0],raw+2,(int)raw[1]);
    }
    free(session.list.rows);
    disposeMap(&m);
    // Return via Emscripten's main-loop callback so EXIT_RUNTIME fires
    // even when the last wake-up came directly from a worker message.
    emscripten_sleep(0);
    return 0;
}
