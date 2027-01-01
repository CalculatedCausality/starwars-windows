// Host test: compile the shipped slot reader and the current reader/writer
// with local file adapters. No player, browser or real save directory.
import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {mkdtempSync,readFileSync,readdirSync,rmdirSync,unlinkSync,writeFileSync} from "node:fs";
import {tmpdir} from "node:os";
import {fileURLToPath} from "node:url";
import vm from "node:vm";
import {SAVE_VERSION} from "./story_checks.mjs";

const root=fileURLToPath(new URL("../",import.meta.url));
const tmp=mkdtempSync(tmpdir()+"/slot-test-");
const read=(file,old=false)=>old?execFileSync("git",["show","b0647d5:"+file],{cwd:root,encoding:"utf8"}):
    readFileSync(root+file,"utf8");
function section(text,a,b){
    const start=text.indexOf(a),end=text.indexOf(b,start);
    assert(start>=0 && end>start,a);
    return text.slice(start,end);
}
function compile(old){
    const src=name=>read("native/"+name,old);
    const save=src("save.h"),front=src("frontend.h"),rating=src("rating.h");
    const viewer=src("viewer.c");
    assert.match(viewer,/if\(!readSave\(1\)\)\{[^}]*"The save is missing or damaged\."/);
    assert.match(viewer,/recording=!playEdited &&/);
    assert.match(front,/if\(page==ROOT_MENU && !playEdited\)hasSave=readSave\(0\)/);
    assert.match(front,/hasSave=readSave\(0\) && !missingSaveFiles/);
    const code=String.raw`
#include <stdio.h>
#include <wchar.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>
#include <math.h>
#include <errno.h>
#include <assert.h>
#include <stdlib.h>
#define min(a,b) ((a)<(b)?(a):(b))
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16;
typedef wchar_t WCHAR;
typedef struct {short x,y,z,w;} SVec;
typedef struct {int health,force,weapon,firstWeapon,rest[15];} NativeStatus;
enum {campaignCount=11,customSlots=8,MAX_PATH=260,ROOT_MENU=1,LOSS_MENU=2};
static int restoring,menuPage,hasSave,playEdited,drillStarted,menuDirty,titleScreen;
static char *menuNotice,*missingPack;
#define customLevelReady(i) 1
#define menuLoad() assert(0)
${section(front,"enum { titleLevelsRow","static const char *const titleOptions")}
${section(front,"static int loadRow(","static int listPage(")}
#define _wfopen(p,m) fopen(wcscmp(p,savePath)?"slot.rating":"slot","rb")
#define _wfsopen(p,m,s) fopen(wcscmp(p,tempPath)?"slot.rating.tmp":"slot.tmp","wb")
#define MoveFileExW(a,b,f) (!rename(wcscmp(b,savePath)?"slot.rating.tmp":"slot.tmp",wcscmp(b,savePath)?"slot.rating":"slot"))
${section(src("carry.h"),"typedef struct","enum { itemOffset")}
${section(src("carry.h"),"static int validCarry","static CampaignCarry captureCarry")}
static int D_800B6AD4,levelHash=123,D_800B6AD8,campaignMap=1,ticks;
static struct {int kills,deaths;} combatStats;
#define CHECK assert
${src("progression.h").match(/static int levelFailed[^\n]+/)[0]}
${rating}
${section(save,"#include <stddef.h>","static void saveLocation")}
${section(save,"static unsigned extendFingerprint",'#include "rating_save.h"')}
${src("rating_save.h")}
${section(save,"static int readSaveChecked","// Only offer")}
${section(front,"static int menuDisabled","static void menuShow")}
${section(front,"static void chooseLoad","static void chooseRestart")}
static float yaw,pitch;
static struct {SVec at;} hero,*D_8007A7A8=&hero;
static NativeStatus status={100},*D_800B2F10=&status;
static struct {int count;} actors={20};
${section(save,"static int writeSave","static int saveGame")}
int main(int argc,char **argv){
    assert(sizeof(SaveHeader)==1612 && sizeof(RatingFile)==124);
    wcscpy(savePath,L"slot");wcscpy(tempPath,L"slot.tmp");
    if(argc==4){
        InputFrame frames[2]={{0},{.block=atoi(argv[2]),.pad=atoi(argv[3])}};
        inputs=frames;rating=startRating(0,1);rating.loads=8;
        D_800B6AD8=12;
        for(int n=atoi(argv[1]);n>0;n--)rating=resultRating(0);
        D_800B6AD8=0;
        assert(writeSave(2,1,0));return 0;
    }
    int accept=atoi(argv[1]);
    menuPage=ROOT_MENU;hasSave=readSave(0);
    titleScreen=1;assert(menuDisabled(titleLoadRow)==!accept);
    titleScreen=0;assert(menuDisabled(pauseLoadRow)==!accept);
    menuPage=LOSS_MENU;hasSave=readSave(0) && !missingSaveFiles;
    assert(menuDisabled(0)==!accept);
    if(!accept){
        chooseLoad();assert(menuDirty && !strcmp(menuNotice,"No readable save"));
        assert(!readSave(1) && !restoring && !inputs && !missingSaveFiles);return 0;
    }
    assert(readSave(1) && restoring && inputs && saved.count==2);
    assert(rating.loads==(saved.version==0x504d0001?0:8));
    if(argc==3 && atoi(argv[2])){
        int n=atoi(argv[2]);
        assert(rating.skill==4-(n>=3) && !rating.deaths);
        restoring=0;D_800B6AD8=12;
        rating=resultRating(0);
        assert(rating.skill==4-(n>=2)-(n>=6) && !rating.deaths);
        return 0;
    }
    if(argc==3){restoring=0;assert(writeSave(2,1,0));}
    free(inputs);
}`;
    const exe=tmp+(old?"/prior":"/current");
    execFileSync("cc",["-std=gnu11","-I"+root+"native/include","-x","c","-","-o",exe],
        {input:code,cwd:tmp,stdio:["pipe","inherit","inherit"]});
    return (...args)=>execFileSync(exe,args.map(String),{cwd:tmp,stdio:"inherit"});
}

// The IndexedDB revision is independent of the replay format. Run the
// worker's real transaction with an in-memory store and two open tabs.
let stored;
function tab(old){
    const db={transaction(){
        const req={result:stored};
        const tx={objectStore:()=>({get:()=>req,put:data=>{stored=data;}}),abort(){tx.onabort();}};
        queueMicrotask(()=>{req.onsuccess();tx.oncomplete();});
        return tx;
    }};
    const indexedDB={open(){const r={result:db};queueMicrotask(()=>r.onsuccess());return r;}};
    const self={},files=new Map();
    const fs={readFile:k=>files.get(k),writeFile:(k,v)=>files.set(k,v),
        analyzePath:k=>({exists:files.has(k)}),unlink:k=>files.delete(k)};
    vm.runInNewContext(section(read("web/worker.js",old),"const slot =","self.ask =")+
        "self.read=readSlot;self.slot=slot;",{self,indexedDB});
    return {open:()=>self.read(fs),save:()=>self.storeSlot(fs),
        get:()=>[files.get(self.slot),files.get(self.slot+".rating")],
        put:([s,r])=>{files.set(self.slot,s);files.set(self.slot+".rating",r);}};
}
const pair=()=>["slot","slot.rating"].map(p=>readFileSync(tmp+"/"+p));
function hash(bytes){
    let h=2166136261;
    for(const b of bytes)h=Math.imul(h^b,16777619);
    return h>>>0;
}
try{
    const prior=compile(true),current=compile(false);
    for(const n of [2,6]){
        current(n,0,0);prior(0);current(1,n);
    }
    const stale=tab(true),writer=tab(false);
    await stale.open();await writer.open();
    for(const [rule,block,pad] of [["skill",0x60,0],["destroyer",4,0],["tank",8,0],["sling",0,32]]){
        current("write",block,pad);
        const bytes=pair();
        assert.equal(bytes[0].readUInt32LE(),SAVE_VERSION);
        assert.equal(bytes[0][1623],block);assert.equal(bytes[0][1627],pad);
        current(1);prior(0);assert.deepEqual(pair(),bytes);
        writer.put(bytes);assert.equal(await writer.save(),1);
        const reader=tab(true);await reader.open();assert.deepEqual(reader.get(),bytes);
        stale.put([Buffer.alloc(1),null]);assert.equal(await stale.save(),0);
        assert.deepEqual([stored.replay,stored.rating],bytes);
        console.log(rule+": current accepted; b0647d5 refused, both files intact; stale write refused");
    }
    for(const version of [1,2]){
        current("write",2,0);
        const [s,r]=pair(),header=s.subarray(0,version===1?52:1612),frames=s.subarray(1612,-4);
        header.writeUInt32LE(0x504d0000+version);
        const check=(hash(header)^hash(frames))>>>0;
        const tail=Buffer.alloc(4);tail.writeUInt32LE(check);
        r.writeUInt32LE(check,8);r.writeUInt32LE(hash(r.subarray(0,120)),120);
        writeFileSync(tmp+"/slot",Buffer.concat([header,frames,tail]));writeFileSync(tmp+"/slot.rating",r);
        const before=pair();prior(1);current(1);assert.deepEqual(pair(),before);
        current(1,"resave");
        const [after]=pair();assert.equal(after.readUInt32LE(),SAVE_VERSION);
        assert.deepEqual(after.subarray(1620,-4),frames.subarray(8));
        prior(0);
        console.log("v"+version+" accepted, unchanged until save, resaved as v3");
    }
}finally{
    for(const name of readdirSync(tmp))unlinkSync(tmp+"/"+name);
    rmdirSync(tmp);
}
