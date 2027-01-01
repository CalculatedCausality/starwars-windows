// Import only reviewed release 2 scenes. Never derive new expectations
// from a failing run or replace the program and save format metadata.
import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {readFileSync,writeFileSync} from "node:fs";
import {loadGame,routeText} from "./headless.mjs";
import {checkReason,levelBytes,sha} from "./story_checks.mjs";

const file=new URL("./story.json",import.meta.url);
const current=JSON.parse(readFileSync(file));
const reviewed=JSON.parse(execFileSync("git",["show","integration/release-3:web/story.json"],
    {cwd:new URL("../",import.meta.url),maxBuffer:4*1024*1024}));
assert.equal(reviewed.recordedSaveVersion,2);
assert.equal(current.recordedSaveVersion,2);
assert.deepEqual(current.program,reviewed.program);
const {world}=loadGame(process.argv[2]);
const used=new Set(Object.values(current.levels).map(r=>r.reason.trim()));
let changed=false;
for(const name of ["RACE","BIGCITY","FINAL"]) {
    const record=reviewed.levels[name],map=levelBytes(world,name);
    assert.equal(sha(map),record.level,name);
    assert.equal(sha(routeText(name)),record.route,name);
    if(JSON.stringify(current.levels[name])!==JSON.stringify(record)) {
        checkReason(name,record.reason,used);
        current.levels[name]=record;
        changed=true;
    }
    console.log(map.readUInt32LE(332),"spawns;",record.reason);
}
if(changed) writeFileSync(file,JSON.stringify(current,null,2)+"\n");
