// Node 22.15+: node web/check_story.mjs PAGES [WINDOWS_STORY|-] [THROUGH] [BUILD]
// Only run trusted local exports. BUILD supplies fresh game.js/wasm.
// The optional private Windows archive verifies provenance; story.json is
// the reviewed comparison. Keep each changed reason with its level there.
import assert from "node:assert/strict";
import {readFileSync, readdirSync, lstatSync} from "node:fs";
import {resolve, join} from "node:path";
import {fileURLToPath, pathToFileURL} from "node:url";
import vm from "node:vm";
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
const json = path => JSON.parse(readFileSync(path));
const receipt = json(resolve(pages)+".json");
const files = readdirSync(pages,{recursive:true}).filter(path=>{
    const stat=lstatSync(join(pages,path));
    assert(stat.isFile() || stat.isDirectory(),`Unexpected link or special file: ${path}`);
    return stat.isFile();
});
assert.deepEqual(files.sort(),Object.keys(receipt.sha256).sort());
function verified(path) {
    const bytes=readFileSync(join(pages,path));
    const digest=sha(bytes);
    assert.equal(digest,receipt.sha256[path],`${path}: expected ${receipt.sha256[path]}, got ${digest}`);
    return bytes;
}
for (const file of files) verified(file);
console.log(`Verified ${files.length} export files`);
const dirs = readdirSync(pages).filter(name => /^game-[a-f0-9]+$/.test(name));
assert.equal(dirs.length,1);
const [dir]=dirs;
function asset(name) {
    const path = join(dir, name);
    assert(Object.hasOwn(receipt.sha256,path),`Unlisted asset: ${path}`);
    return verified(path);
}
function program(name) {
    const bytes = build && name!=="worker.js" ? readFileSync(join(build,name)) : asset(name);
    compare(`Program ${name}`,sha(bytes),expected.program[name]);
    return bytes;
}
const binary = program("game.wasm");
const wasm = new WebAssembly.Module(binary);
const loader = new vm.Script(program("game.js").toString(), {filename:"game.js"});
const worker = new vm.Script(program("worker.js").toString(), {filename:"worker.js"});
const manifest = JSON.parse(asset("assets"));
const [parts,size]=manifest["refs/world.tpr"];
const world=Buffer.concat(parts.map(asset));
assert.equal(world.length,size);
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
const slot = "/native/build/menu-test.sav";
const suffixes = ["",".rating"];

// Supply the same environment variable as check_story.py through WASI.
// The worker loader doesn't export Emscripten's private ENV object.
function instantiate(trace,done) {
    return (imports, receive) => {
        let instance;
        if (trace) {
            const env = Buffer.from("TPM_MOVER_TRACE=8000:9500\0");
            const memory = () => Buffer.from(instance.exports.memory.buffer);
            const wasi = imports.wasi_snapshot_preview1;
            wasi.environ_sizes_get = (count,size) => {
                memory().writeUInt32LE(1,count);
                memory().writeUInt32LE(env.length,size);
                return 0;
            };
            wasi.environ_get = (ptr,data) => {
                memory().writeUInt32LE(data,ptr);
                env.copy(memory(),data);
                return 0;
            };
        }
        instance = new WebAssembly.Instance(wasm,imports);
        // Asyncify may finish on a Promise (font atlas), outside the timer
        // callback that normally calls onExit. Observe the actual C return.
        const raw=instance.exports;
        const exports={...raw, __main_argc_argv(...argv) {
            let code;
            try { code=raw.__main_argc_argv(...argv); }
            catch (error) {
                // exit() during an Asyncify rewind escapes callMain's catch.
                if (error.name!=="ExitStatus") throw error;
                code=error.status;
            }
            if (!raw.asyncify_get_state()) done(code);
            return code;
        }};
        receive({exports},wasm);
        return exports;
    };
}

async function play(args, state, depth=0) {
    assert(depth <= 4);
    let now=1000, timer, child, exit;
    const noop = () => {};
    const context = vm.createContext({
        console, URL, TextDecoder, TextEncoder, WebAssembly, atob, btoa, AbortController,
        location:pathToFileURL(join(pages,dir,"worker.js")),
        performance:{now:()=>now},
        setTimeout(fn,ms) {
            assert(!timer);
            timer = () => { now+=Math.max(1,ms); fn(); };
        },
        importScripts:noop, addEventListener:noop,
        drawTPMText:({cell})=>({advance:Array(256).fill(10),pixels:new Uint8Array((cell||0)**2*1024)}),
        tpmGPU:{upload:noop,remove:noop,submit:noop,present() {
            const frame=context.gameFrame;
            if (state.failure && !depth && frame?.outcome===12) state.lossTicks.push(frame.tick);
        }},
        tpmReadFile:(parts,start) => asset(parts[start/1048576]),
        postMessage(msg) {
            if (msg.type==="launch") child=msg.args;
            if (msg.type==="movie") context.movieResult=1;
            if (msg.type==="audio" && msg.op==="write")
                game.waveDevices.get(msg.id).finish(msg.ticket);
        },
        // Use the replay clock for the worker's frame yield, like other tasks.
        MessageChannel:class {
            port1={close:noop};
            port2={postMessage:data=>context.setTimeout(()=>this.port1.onmessage?.({data}),0)};
        }
    });
    context.self=context;
    loader.runInContext(context);
    worker.runInContext(context);
    const print = line => state.lines.push(line);
    const game = await context.createTPM({
        noInitialRun:true, print, printErr:print,
        instantiateWasm:instantiate(state.name==="SWAMP" && !state.failure,code=>{exit=code;}),
        onExit:code=>{if (code) exit=code;}
    });
    const fs = game.FS;
    context.mount(fs,manifest);
    function sync() {
        state.save?.forEach((bytes,i)=>fs.writeFile(slot+suffixes[i],bytes));
    }
    sync();
    function unchanged() {
        if (state.failure) state.save.forEach((bytes,i)=>
            assert(bytes.equals(fs.readFile(slot+suffixes[i])),`Failure changed ${slot+suffixes[i]}`));
    }
    if (!depth && state.route) fs.writeFile(args[2],state.route);
    game.callMain([...args]);
    for (let steps=0; exit===undefined; steps++) {
        if (!timer) await new Promise(setImmediate);
        if (exit!==undefined) break;
        assert(steps<5000 && timer, `Stalled: ${args.slice(0,2)}`);
        if (child) {
            unchanged();
            await play(child,state,depth+1);
            child=null;
            if (!state.failure) sync();
            context.child.exit=0;
        }
        const resume=timer;
        timer=null;
        resume();
    }
    assert.equal(exit,0);
    unchanged();
    if (args.includes("--test-menu"))
        state.save=suffixes.map(s=>Buffer.from(fs.readFile(slot+s)));
}

function carry([save,rating]) {
    return ["--carry="+save.subarray(52,1612).toString("hex"),
            "--rating="+rating.subarray(12,120).toString("hex")];
}

async function failure(save) {
    const state={name:"SWAMP",save,lines:[],failure:true,lossTicks:[]};
    await play(["SWAMP","--test-failure","12",...carry(save)],state);
    checkFailureReason(state.lines);
    assert(state.lines.includes("Restart matched saved campaign entry"),"SWAMP: failure restart");
    // Only the exact pre-change binary may omit the nine live loss ticks.
    if (sha(binary)==="da36962b8ef9f583a00f60074bf7b510790427d580e5a03f690880568226960a")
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
            verifySave(save,maps[next],times);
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
