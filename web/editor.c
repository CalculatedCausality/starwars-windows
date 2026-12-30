#include "platform.h"
#include "../native/levels.h"
#include "../native/editor/api.h"
#include "../native/editor/records.h"
#include "../native/editor/steps.h"
#include "../native/editor/raster.h"
#include "../native/editor/spatial.h"
#include "editor_view.h"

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

static uint8_t *edReadFile(const char *path,size_t limit,size_t *size,FILE **keep,char error[160]){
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
    if(p && keep){rewind(f);*keep=f;}
    else if(f)fclose(f);
    return p;
}

static uint8_t *readAsset(const char *dir,const char *name,const char *ext,
                          size_t limit,size_t *size,char error[160]){
    char path[MAX_PATH];
    snprintf(path,sizeof path,"%s/%s.%s",dir,name,ext);
    return edReadFile(path,limit,size,NULL,error);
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
    if(!name || (original && index>=campaignCount))return edFail(error,"Choose a map for this edition.");
    int custom=customLevelId(name);
    const char *art=custom?customLevelName(customMapId(custom)):name;
    const char *dir=!original && (custom || packedCampaignLevel(name))?"modding/built":"modding/extracted";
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
    if(!vrj && !original && !custom && packedCampaignLevel(name))
        vrj=readAsset("modding/extracted",art,"VRJ",ED_MAX_LEVEL,&len,error);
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

EM_JS(void, mapInit,(int index,int original,int count),{
    const e=self.tpmMap={commands:[],levels:[],send:msg=>self.postMessage({type:"editor",...msg})};
    self.addEventListener("message",({data})=>{
        if(!data || data.type!=="editor")return;
        if(data.op==="surface"){e.canvas=data.canvas;return;}
        if(!Array.isArray(data.args))data.args=[];
        if(data.op==="view"){e.view=data;return;}
        const last=e.commands[e.commands.length-1];
        if(data.op==="scene" && last && last.op==="scene" && data.args[0]===last.args[0]){
            const op=data.args[0];
            if(op>=2 && op<=5){
                for(let i=7;i<data.args.length;i++)last.args[i]+=data.args[i];
                return;
            }
            if(op===0 || op===6)e.commands.pop();
        }
        e.commands.push(data);
    });
    e.start=()=>e.send({event:"start",index,original,count,levels:e.levels});
});

enum {NONE,VIEW,OPEN,SELECT,APPLY,MOVE,UNDO,REDO,SAVE,PLAY,CLONE,ADD_POINT,BLOCK,PASTE,CLEAR,EXIT_EDITOR,ACTIONS,SCENE,GUN};
EM_JS(int, mapCommand,(int *args),{
    const e=self.tpmMap;
    const data=e.commands.shift() || e.view;
    if(!data)return 0;
    if(data===e.view)e.view=null;
    const ops=["","view","open","select","apply","move","undo","redo","save","play",
               "clone","point","block","paste","clear","exit","actions","scene","gun"];
    if(data.op==="actions")e.action=data;
    for(let i=0;i<16;i++)HEAP32[(args>>2)+i]=data.args[i]|0;
    return ops.indexOf(data.op);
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

EM_JS(void, pushItem,(int type,int id,int point,const char *label,int x,int y,int z,
                      int located,int movable,int radius,int selected),{
    const item={type,id,point,title:UTF8ToString(label),x,y,z,located,movable,radius};
    if(selected)self.tpmMap.selected=item;
    else self.tpmMap.items.push(item);
});

static void sendItem(EdDoc *d,EdRef ref,int selected){
    EdItem r;
    if(!edItem(d,ref,&r))return;
    pushItem(ref.type,ref.id,ref.point,r.title,r.x,r.y,r.z,r.location,r.movable,r.radius,selected);
    if(selected)for(int i=0;i<r.count;i++){
        EdField f=r.field[i];
        EM_ASM({self.tpmMap.fields.push([UTF8ToString($0),$1,$2,$3]);},f.label,f.value,f.low,f.high);
    }
}

#include "editor_actions.h"
static void sendState(WebMap *m,int op){
    EdDoc *d=&m->doc;
    EdVersion *v=&d->now;
    EdRef s=v->selected;
    EM_ASM({self.tpmMap.items=[];self.tpmMap.fields=[];});
    int counts[]={1,edCount(v,0x14c),0,edCount(v,0x158),17,edCount(v,0x1b0),
                  d->terrain.movers,0,d->eventCount};
    if(s.type==ED_ACTOR || s.type==ED_WAY)counts[ED_WAY]=edShort(edSpawn(v,s.id)+98);
    for(int t=0;t<ED_TYPES;t++)for(int i=0;i<counts[t];i++)
        sendItem(d,t==ED_WAY?(EdRef){t,s.id,i}:(EdRef){t,i,0},0);
    sendItem(d,s,1);
    editorActionsState(d);
    EM_ASM({
        const e=self.tpmMap;
        e.send({event:"state",items:e.items,fields:e.fields,selected:e.selected,index:$0,original:$1,
                actions:e.actions,undo:$2,redo:$3,dirty:$4,revision:$5,opened:$6,saved:$7});
    },m->index,m->original,d->cursor,d->total-d->cursor,d->saved!=v->serial,m->revision,
      op==OPEN,op==SAVE);
}

static int changeMap(WebMap *m,int op,int a[],char error[160]){
    EdDoc *d=&m->doc;
    EdRef s=d->now.selected;
    switch(op){
    case ACTIONS:return editorActionsChange(d,error);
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
    case APPLY:return edApply(d,s,a+1,a[0],error);
    case MOVE:return edMove(d,s,a[0],a[1],a[2],a[3],error);
    case UNDO:case REDO:return edHistory(d,op==UNDO,error);
    case SAVE:case PLAY:return saveMap(m,error);
    default:return edFail(error,"Unknown editor command.");
    }
}

int nativeEditor(HWND game,const char *base,int original,int test){
    (void)game;(void)test;
    WebMap m={0};
    int a[16]={0,original};
    for(int i=0;mapNameAt(i);i++)if(!_stricmp(base,mapNameAt(i)))a[0]=i;
    mapInit(a[0],original,campaignCount);
    for(int i=0;mapNameAt(i);i++){
        const char *label=i<campaignCount+podRow?levelNames[i]:mapNameAt(i);
        EM_ASM({self.tpmMap.levels.push(UTF8ToString($0));},label);
    }
    EM_ASM({self.tpmMap.start();});
    int op=OPEN;
    for(;;){
        char error[160]={0};
        if(op==EXIT_EDITOR)break;
        if(op==OPEN){
            WebMap next={0};
            if(loadMap(&next,a[0],!!a[1],NULL,error)){
                disposeMap(&m);m=next;
            }else disposeMap(&next);
        }else if(!m.doc.name)edFail(error,"Open a map first.");
        else if(op==VIEW)renderMap(&m,a,error);
        else if(op==SCENE){
            int result=editorView(&m.scene,&m.doc,&m.files,a,error);
            if(result==0)op=VIEW;
        }
        else if(!changeMap(&m,op,a,error) && !*error)edFail(error,"Select a matching record first.");
        if(!*error && op==PLAY){
            HANDLE process=NULL;
            if(!editorPlayStart(m.doc.name,m.original,&process)){
                WaitForSingleObject(process,INFINITE);
                CloseHandle(process);
                op=SAVE;
            }else{
                sendState(&m,SAVE);
                edFail(error,"Saved the copy, but the playtest could not start.");
            }
        }
        if(*error)EM_ASM({self.tpmMap.send({event:"error",message:UTF8ToString($0),view:$1});},error,op==VIEW);
        else if(op!=VIEW)sendState(&m,op);
        while(!(op=mapCommand(a)))emscripten_sleep(16);
    }
    disposeMap(&m);
    return 0;
}
