import {readFileSync,mkdtempSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {execFileSync} from "node:child_process";
import assert from "node:assert/strict";
import test from "node:test";
const read=name=>readFileSync(new URL(name,import.meta.url),"utf8");
const part=(name,a,b)=>{const s=read(name);return s.slice(s.indexOf(a),s.indexOf(b,s.indexOf(a)))};
function run(body){
    const dir=mkdtempSync(join(tmpdir(),"editor-render-")),out=join(dir,"check");
    try{
        execFileSync("cc",["-std=gnu11","-x","c","-","-o",out,"-lm"],
            {input:"#include <math.h>\n#include <stdlib.h>\n#include <stdint.h>\n#include <string.h>\n"+body});
        execFileSync(out);
    }finally{rmSync(dir,{recursive:true,force:true})}
}
test("a quick save still requests the sharp image with the new token",()=>{
    const jobs=new Set(),events=[];
    const later=fn=>{jobs.add(fn);return fn};
    const js=read("editor.js").replace("return {receive,close};",`
        root={};state={actions:{token:3}};bitmap={};w=h=100;
        actions={update(){}};
        for(const id of ["tools","nav","inspector","dirty","status","type","through","grid","whole","cut","level","list"])
            nodes.set(id,{value:1});
        return {receive,paint};`);
    const create=Function("setTimeout","clearTimeout","requestAnimationFrame","cancelAnimationFrame",
        js+"\nreturn createTPMEditor")(later,id=>jobs.delete(id),()=>1,()=>{});
    const page=create(null,{postMessage:e=>events.push(e)});
    const frame={token:3,view:[100,100,10,20,1000000,100000],rect:[]};
    page.paint(frame);
    page.receive({type:"editor",event:"state",saved:true,actions:{token:4},forms:[{status:"Saved"}]});
    if(events.some(e=>e.op==="nav" && e.args[0]===0))page.paint({...frame,token:4});
    for(const job of jobs)job();
    assert.deepEqual(events.filter(e=>e.op==="view").map(e=>e.token),[4]);
});
test("opaque map batches are cacheable before and after a cut",()=>{
    run(`
    static int enabled;
    static float value;
    #define glIsEnabled(x) enabled
    #define webTerrainCut(x) (value=(x))
    static float seen;
    static void edMeshOpaque(int a,int b){seen=value;}
    ${part("editor_view.h","static float terrainZ","static void webModelDraw")}
    ${part("editor_view.h","#define glClipPlane","#include \"../native/editor/guides.h\"")}
    int main(){
        edMeshOpaque(0,0);if(!isinf(seen))return 1;
        enabled=1;double plane[]={0,0,-1,42};glClipPlane(0,plane);
        edMeshOpaque(0,0);if(seen!=42)return 2;
        enabled=0;edMeshOpaque(0,0);return !isinf(seen);
    }`);
});
test("deleted display list ranges are reused without taking reserved names",()=>{
    run(`
    typedef unsigned GLuint;
    typedef struct {int unused;} Command;
    ${part("draw.c","typedef struct {Command *data","static void record(")}
    static void *resize(void *data,size_t n,size_t size){return realloc(data,n*size);}
    ${part("draw.c","GLuint glGenLists(","GLboolean glIsList(")}
    int main(){
        GLuint a=glGenLists(2),b=glGenLists(1);
        if(!a || b!=a+2)return 1;
        lists[b-1].valid=1;
        for(int i=0;i<10000;i++){
            glDeleteLists(a,2);
            if(glGenLists(2)!=a || listCount!=3 || !lists[b-1].valid)return 2;
        }
        glDeleteLists(a,1);
        if(glGenLists(2)<=b || glGenLists(1)!=a)return 3;
        free(lists);
    }`);
});
test("markers honour the native visibility predicate",()=>{
    run(`
    typedef struct {int cut;} EditorCamera;
    typedef struct {int shown,located,z;} EditorObject;
    typedef struct {int location,z;} EdItem;
    static int edBelowCut(const EdItem *item,int ceiling){return 0;}
    ${part("editor_camera.h","static int cameraMarker","static int cameraHit")}
    int main(){return cameraMarker(&(EditorCamera){20},&(EditorObject){1,1,10});}`);
});
