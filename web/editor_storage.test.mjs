// node web/editor_storage.test.mjs [root containing modding/{built,extracted}]
// Exercise both halves of the production storage boundary without a browser.
import assert from "node:assert/strict";
import {readFileSync,unlinkSync} from "node:fs";
import {fileURLToPath} from "node:url";
import {execFileSync} from "node:child_process";
import {tmpdir} from "node:os";
const dir=fileURLToPath(new URL(".",import.meta.url));
const src=readFileSync(dir+"editor.c","utf8");
function section(start,end){
    const i=src.indexOf(start),j=src.indexOf(end,i);
    assert(i>=0 && j>i,start);
    return src.slice(i,j);
}
const heap=new Uint8Array(1024),checks=new Uint32Array(heap.buffer);
const files=new Map(),rows=new Map();
let denied=false,full=false;
const db={
    close(){},
    createObjectStore(name){assert.equal(name,"levels");},
    transaction(name,mode){
        assert.equal(name,"levels");
        const tx={objectStore:()=>({
            get(key){
                const req={result:structuredClone(rows.get(key))};
                queueMicrotask(()=>{
                    req.onsuccess();
                    if(full && mode==="readwrite")tx.onabort();
                    else tx.oncomplete();
                });
                return req;
            },
            put(row,key){
                assert.equal(mode,"readwrite");
                if(!full)rows.set(key,structuredClone(row));
            }
        })};
        return tx;
    }
};
const indexedDB={open(name,version){
    assert.deepEqual([name,version],["tpm-map-editor",1]);
    const req={result:db};
    queueMicrotask(()=>{
        if(denied)return req.onerror();
        if(!rows.size)req.onupgradeneeded();
        req.onsuccess();
    });
    return req;
}};
const body=section("uint32_t *checks),{","\n});").split("),{")[1];
const store=Function("indexedDB","FS","HEAPU8","HEAPU32","UTF8ToString",
    `return async (name,original,source,mission,revision,lvl,bytes,mis,length,lvlHash,misHash,checks)=>{${body}}`)(
        indexedDB,{writeFile:(k,v)=>files.set(k,v)},heap,checks,x=>x);
for(const base of [true,false]){
    const key=(base?"base":"expanded")+"/TEST/4294967295/42";
    const call=(revision=null,source=-1)=>store("TEST",base,source,42,revision,revision===null?0:64,
        3,80,base?0:2,123,456,16);
    heap.set([7,8,9],64);heap.set([10,11],80);
    assert.equal(await call(),0);
    assert.equal(await call(0),1);
    heap.fill(0);
    const saved={revision:1,lvl:Uint8Array.of(7,8,9),mis:base?new Uint8Array():Uint8Array.of(10,11),
        lvlHash:123,misHash:456};
    assert.deepEqual(rows.get(key),saved);
    assert.equal(await call(),1);
    assert.deepEqual(files.get("/tpm-copy.LVL"),saved.lvl);
    assert.deepEqual(files.get("/tpm-copy.MIS"),saved.mis);
    assert.deepEqual([...checks.slice(4,6)],[123,456]);
    assert.equal(await call(0),-2);
    denied=true;
    assert.equal(await call(),-1);
    assert.equal(await call(1),-1);
    denied=false;full=true;
    assert.equal(await call(1),-1);
    full=false;
    assert.equal(await call(null,7),0);
    assert.equal(await call(0,7),1);
    assert.deepEqual(rows.get(key),saved);
    for(const bad of [{lvl:[]},{mis:null},{revision:0},{revision:1.5},
                      {mis:new Uint8Array(524289)},{lvl:new Uint8Array(16777217)}]){
        rows.set(key,{...saved,...bad});
        assert.equal(await call(),-3);
    }
    rows.set(key,saved);
    assert.equal(await call(1),2);
}
console.log("IndexedDB v1 storage fixtures passed");
const host=readFileSync(dir+"editor_storage.test.c","utf8").replace("/* production */",
    section("typedef struct {","static void disposeMap")+
    section("static const char *mapNameAt","/* Single transaction")+
    section("static int loadMap","int editorPlayData")+
    section("static int saveMap","EM_JS(void, mapInit"));
const exe=`${tmpdir()}/editor-storage-${process.pid}`;
execFileSync("cc",["-I",dir,"-x","c","-","-lm","-o",exe],{input:host,stdio:["pipe","inherit","inherit"]});
try{execFileSync(exe,[],{cwd:process.argv[2]||".",stdio:"inherit"});}
finally{unlinkSync(exe);}
