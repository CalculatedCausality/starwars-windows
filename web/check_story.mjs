// Node 22.15+: node web/check_story.mjs PAGES [WINDOWS_STORY|-] [THROUGH] [BUILD]
// Only run trusted local exports. BUILD supplies fresh game.js/wasm.
// The optional private Windows archive verifies provenance; story.json is
// the reviewed comparison. Keep each changed reason with its level there.
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {join} from "node:path";
import {fileURLToPath} from "node:url";
import {loadGame,carry} from "./headless.mjs";
import {createHash} from "node:crypto";
import {sha,levels,defeats,expectations,levelBytes,carriedAssault,verifyWin,verifySave,checkFailureReason} from "./story_checks.mjs";

const [pages, story, through="FINAL", build] = process.argv.slice(2);
const root = fileURLToPath(new URL("../", import.meta.url));
const expected = expectations(root);
assert(levels.includes(through));
function compare(label,actual,wanted) {
    if (actual===wanted) return;
    console.error(`${label}: expected ${JSON.stringify(wanted)}, got ${JSON.stringify(actual)}`);
    process.exitCode=1;
}
function compareLog(name,lines,wanted) {
    for (let i=0; i<Math.max(lines.length,wanted.length); i++) {
        if (lines[i]===wanted[i]) continue;
        compare(`${name} line ${i+1} (${wanted.length} expected lines, ${lines.length} actual)`,lines[i],wanted[i]);
        break;
    }
}
const {play,hashes,world,version}=loadGame(pages,build);
for (const [name,digest] of Object.entries(hashes)) compare(`Program ${name}`,digest,expected.program[name]);
const maps={}, routes={};
for (const name of levels) {
    const record=expected.levels[name];
    maps[name]=levelBytes(world,name);
    compare(`${name} LVL`,sha(maps[name]),record.level);
    const path=`native/routes/${name}.txt`;
    const source=readFileSync(join(root,path));
    compare(`${name} ${path}`,sha(source),record.route);
    routes[name]=name==="ASSAULT"?carriedAssault(source):source;
    if (name==="ASSAULT") compare("ASSAULT adjusted route",sha(routes[name]),record.adjusted);
}
if (story && story!=="-") {
    const baseline=createHash("sha256");
    const archived=["entries/ASSAULT.txt"];
    for (const [i,name] of levels.entries()) {
        archived.push(`entries/${name}.log`);
        if (i) archived.push(`entries/${name}.sav`,`entries/${name}.sav.rating`);
    }
    for (const file of ["checks.json",...archived.sort(),...levels.map(n=>`native/routes/${n}.txt`)])
        baseline.update(file).update(readFileSync(join(story,file)));
    assert.equal(baseline.digest("hex"),"a6c208c26988a31d05f9a8967653ecb275837eba369c2f7c7271c6c0551aad8f",
        "Private de9ce4a archive differs from the original Windows evidence");
}
async function failure(save) {
    const state={name:"SWAMP",save,lines:[],failure:true,lossTicks:[]};
    await play(["SWAMP","--test-failure","12",...carry(save)],state);
    checkFailureReason(state.lines);
    assert(state.lines.includes("Restart matched saved campaign entry"),"SWAMP: failure restart");
    // Only the exact pre-change binary may omit the nine live loss ticks.
    if (hashes["game.wasm"]==="da36962b8ef9f583a00f60074bf7b510790427d580e5a03f690880568226960a")
        console.log("SWAMP failure 12 at 31: save unchanged. SKIP advancing loss: de9ce4a predates live failure.");
    else {
        assert(state.lossTicks.some(tick=>tick>31),`SWAMP: no advancing loss frame, saw ${state.lossTicks}`);
        assert(state.lines.includes("Live failure: neutral frames, rating and entrance preserved"),
            "SWAMP: missing nine simulated ticks behind failure menu");
        console.log("SWAMP failure 12: ticks 31 to 40, save and rating unchanged");
    }
}

const times=[];
let save, totalMusic=0, totalSpeech=0;
for (const [index,name] of levels.entries()) {
    const start=performance.now(), record=expected.levels[name];
    const args=[name,"--route",name==="ASSAULT"?"ASSAULT.txt":`native/routes/${name}.txt`];
    if (index) args.push(...carry(save));
    if (defeats[name]) args.push("--require-defeat",...defeats[name].slice(0,3).map(String));
    args.push("--test-transition");
    const state={name,route:routes[name],lines:[]};
    const next=levels[index+1];
    try {
        await play(args,state);
        const lines=state.lines.filter(s=>!/^(1\.1 TPM TPM Browser$|Canvas capture )/.test(s));
        const {tick,health,win}=verifyWin(name,lines,times);
        compare(`${name} finish tick`,tick,record.tick);
        compare(`${name} health`,health,record.health);
        const music=lines.filter(s=>s.startsWith("Music ")).length;
        const speech=lines.filter(s=>s.startsWith("Speech ")).length;
        if (next) {
            // The child runs the destination map. Keep its trace and save
            // with that map so a changed level cannot mask its predecessor.
            const incoming=lines.splice(win+1,lines.length-win-2);
            compareLog(`${next} from ${name}`,incoming,expected.levels[next].incoming);
            save=state.save;
            verifySave(save,maps[next],times,version);
            compare(`${next} save`,sha(save[0]),expected.levels[next].save);
            compare(`${next} rating`,sha(save[1]),expected.levels[next].rating);
        }
        compareLog(`${name} mission`,lines,record.log);
        totalMusic+=music;
        totalSpeech+=speech;
        console.log(lines[win], {music,speech}, ((performance.now()-start)/1000).toFixed(2)+"s");
    } catch (e) {
        console.error(`${name} -> ${next||"credits"}:`,state.lines.slice(-14).join("\n"));
        throw e;
    }
    if (!index) await failure(save);
    if (name===through) break;
}
console.log({through,totalMusic,totalSpeech});
