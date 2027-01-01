// node web/drill_host.test.mjs /path/to/modding
import {readFileSync,unlinkSync} from "node:fs";
import {execFileSync} from "node:child_process";
import {tmpdir} from "node:os";
import {join} from "node:path";
import assert from "node:assert/strict";

const path=process.argv[2];
const files=["ASSAULT.LVL","ASSAULT.VRM","FEDSHIP.LVL","FEDSHIP.VRM"].map(f=>join(path,"extracted",f));
const source=readFileSync("native/drill_models.h","utf8");
const models=readFileSync("native/models.h","utf8");
const decoder=models.slice(models.indexOf("static void freeMaterialData"),models.indexOf("static int readMaterialData"));
const drillDecode=source.slice(source.indexOf("static int drillDecode"),source.indexOf("static int drillLoadBank"))
    +source.slice(source.indexOf("static void drillModelsFree"));
const filter=source.slice(source.indexOf("static const char *const drillNames"),source.indexOf("static const struct"));
const fixture=readFileSync("web/drill_host.test.c","utf8")
    .replace('#include "drill_decode.h"',()=>drillDecode)
    .replace('#include "material_decoder.h"',()=>decoder)
    .replace('#include "drill_material_filter.h"',"#define __EMSCRIPTEN__\n"+filter);
const exe=join(tmpdir(),`drill-test-${process.pid}`);
function measure(sites){
    execFileSync("cc",["-O1","-g","-no-pie","-fsanitize=address,undefined","-fno-sanitize-recover=all",
        "-fno-omit-frame-pointer","-std=c11","-Wall","-Werror","-Wno-unused-function","-xc","-","-lm","-o",exe],
        {input:fixture.replace('#include "drill_sites.h"',()=>sites)});
    try {
        return execFileSync(exe,[...files,join(path,"built/BATTLE.LVL")],{encoding:"utf8",stdio:["ignore","pipe","inherit"]});
    } finally {unlinkSync(exe);}
}
const before=measure(execFileSync("git",["show","b0647d5b36a48b9baf7608c2220522cb3ca13d1f:native/drill_sites.h"],{encoding:"utf8"}));
const after=measure(readFileSync("native/drill_sites.h","utf8"));
assert.equal(after,before);
// Independently walk every model part in the packed files, including
// continuations, to check exactly which texture indices must be uploaded.
for(const [id,names] of [["baron.baf","destroyr.baf"],["drdfitr.baf"]].entries()){
    const data=readFileSync(files[id*2]),refs=new Set();
    const u=i=>data.readUInt32LE(i);
    for(let i=0;i<u(24);i++){
        const kind=u(u(28)+4*i);
        if(!names.includes(data.toString("ascii",kind,kind+36).split("\0")[0]))continue;
        for(let p=0;p<u(kind+64);p++){
            const part=u(kind+68)+24*p,shiny=data.readUInt16LE(part+14);
            if(shiny){refs.add(shiny>>>3);continue;}
            let at=u(4)+4*data.readUInt16LE(part+4);
            for(let f=0;f<data[part+6];f++){
                const flags=u(at);
                refs.add(flags>>>16&1023);
                at+=flags>>>31?flags&0x20000000?20:16:12;
            }
        }
    }
    assert.deepEqual(after.split("\n")[id].trim().split(" ").map(Number),[...refs].sort((a,b)=>a-b));
    console.log(names.join(", "),refs.size,"of",readFileSync(files[2*id+1]).readUInt32LE()/8,"textures");
}
