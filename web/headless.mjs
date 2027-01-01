import assert from "node:assert/strict";
import {readFileSync, readdirSync, lstatSync} from "node:fs";
import {resolve, join} from "node:path";
import vm from "node:vm";
import {crc32} from "node:zlib";
import {pathToFileURL} from "node:url";
import {sha,fingerprint,levels,levelBytes,SAVE_VERSION} from "./story_checks.mjs";
import story from "./story.json" with {type:"json"};

let shared;
export const shippedWasm="053d068dcfd45776d457d22c85838d12d5b3c31890cd423ac06bb36e4389a670";
export const referenceWasm="d2bf382f2d96f580c8e71f07d0f700ca34cb63c2fdeced09f84a051d54fff4b9";
// Diagnostic exports before viewer.c reported normal returns itself.
const legacyBuilds=new Map([
    [shippedWasm,2],[referenceWasm,2],
    ["89141ff296e5b524cb14e7e2dd03360361ad0417816d7f0266923005effe00cf",2], // 00df6fd
    ["e88324832bde3a54e9b7ec571ca97cec924e5f7a04d41c498cca30604ae1851f",2], // 7354e72
    ["d7526961951a6ea1d76f18d3566e346a049b655318cef7b062fc5f2d1ec68855",3], // 4b578e4
    ["ccc1e102b6b8fc0b4bd8b72e93b7f07e55bf2e017c506f91489a9c8b15b80e6d",3], // 3ac09bf
    ["2249e782f4adda9b62e9a8418cf6e892babd1749469c13d4a4a82950f6ffcbc6",3], // 47cd629
    ["35115f153ce79fe61c263a4d850a77b3bc3031756d5b9ff4b247a7e3e01d0c26",3] // 275c796
]);
export function loadGame(pages,build) {
    if(shared?.pages===pages && !build) return shared.game;
    const hashes={};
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
    const cache=new Map(files.map(file=>[file,verified(file)]));
    console.log(`Verified ${files.length} export files`);
    const dirs = readdirSync(pages).filter(name => /^game-[a-f0-9]+$/.test(name));
    assert.equal(dirs.length,1);
    const [dir]=dirs;
    function asset(name) {
        const path = join(dir, name);
        assert(Object.hasOwn(receipt.sha256,path),`Unlisted asset: ${path}`);
        return cache.get(path);
    }
    function program(name) {
        const bytes = build && name!=="worker.js" ? readFileSync(join(build,name)) : asset(name);
        hashes[name]=sha(bytes);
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
    const legacy=legacyBuilds.get(hashes["game.wasm"]);
    const version=legacy?0x504d0000+legacy:hashes["game.wasm"]===story.program["game.wasm"]
        ?0x504d0000+story.recordedSaveVersion:SAVE_VERSION;
    const legacyExit=!!legacy;
    return {play:play.bind(null,{pages,dir,asset,loader,worker,manifest,wasm,world,version,legacyExit}),
        expect:assert,version,hashes,world,asset,manifest};
}
// Only the combined command shares its immutable snapshot across families.
export function shareExport(pages,game=loadGame(pages)) {
    shared={pages,game};
}
const testSlot="/native/build/menu-test.sav";
export {testSlot as slot};
const suffixes = ["",".rating"];
const custom=["","BATTLE","CANYON","RELAY","","BATTLE512","BATTLE1024","BATTLE2048"];
function recording([b,r],name,n,world,blocked,version) {
    const id=custom.indexOf(name),campaign=levels.indexOf(name);
    assert(id>0 || campaign>=0,name);
    assert.deepEqual([0,4,8,12,16].map(i=>b.readUInt32LE(i)),[version,id>0?3:campaign,+(id<0),Math.max(0,id),n]);
    assert.equal(b.length,1616+n*8);
    const sum=(fingerprint(b.subarray(0,1612))^fingerprint(b.subarray(1612,-4)))>>>0;
    assert.equal(b.readUInt32LE(b.length-4),sum);
    if(id>0) return assert.equal(r,null);
    assert.equal(b.readUInt32LE(20),fingerprint(levelBytes(world,name)));
    if(blocked) return;
    assert.equal(r.length,124);
    assert(b[1619]);
    assert.equal(r.readUInt16LE(16),campaign);
    assert(r.readUInt16LE(18)<=(version===0x504d0002?0:7));
    assert.deepEqual([0,4,8,120].map(i=>r.readUInt32LE(i)),
        [0x52540001,b[1619],sum,fingerprint(r.subarray(0,120))]);
}

// Supply the same environment variable as check_story.py through WASI.
// The worker loader doesn't export Emscripten's private ENV object.
function instantiate(wasm,trace,legacyExit,done) {
    return (imports, receive) => {
        let instance;
        if (trace) {
            const variables=[trace].flat().map(s=>Buffer.from(s+"\0"));
            const memory = () => Buffer.from(instance.exports.memory.buffer);
            const wasi = imports.wasi_snapshot_preview1;
            wasi.environ_sizes_get = (count,size) => {
                memory().writeUInt32LE(variables.length,count);
                memory().writeUInt32LE(variables.reduce((n,b)=>n+b.length,0),size);
                return 0;
            };
            wasi.environ_get = (ptr,data) => {
                for(const bytes of variables) {
                    memory().writeUInt32LE(data,ptr);
                    bytes.copy(memory(),data);
                    ptr+=4; data+=bytes.length;
                }
                return 0;
            };
        }
        instance = new WebAssembly.Instance(wasm,imports);
        // viewer.c reports normal returns. route.h's explicit exit(1)
        // still throws ExitStatus outside callMain on an Asyncify rewind.
        // Only older comparison builds also need normal return detection.
        const raw=instance.exports;
        const exports={...raw,__main_argc_argv(...args) {
            try {
                const code=raw.__main_argc_argv(...args);
                if(legacyExit&&!raw.asyncify_get_state()) done(code);
                return code;
            } catch(error) {
                if(error.name!=="ExitStatus") throw error;
                done(error.status);
                return error.status;
            }
        }};
        receive({exports},wasm);
        return exports;
    };
}

export function clockChannel(schedule) {
    return class {
        constructor() {
            let closed=false;
            const port=peer=>({
                close(){closed=true;},
                postMessage:data=>{
                    if(!closed) schedule(()=>{if(!closed) this[peer].onmessage?.({data});},0);
                }
            });
            this.port1=port("port2");
            this.port2=port("port1");
        }
    };
}

async function play(host,args, state={}, depth=0) {
    const slot=args.includes("--load")?"/PhantomMenaceNative/game.sav":testSlot;
    const {pages,dir,asset,loader,worker,manifest,wasm}=host;
    state.lines??=[];
    const first=state.lines.length,previous=state.save;
    assert(depth <= 4);
    let now=1000,child,exit,ready=false;
    const tasks=[];
    const noop = () => {};
    const context = vm.createContext({
        console, URL, TextDecoder, TextEncoder, WebAssembly, atob, btoa, AbortController,
        location:pathToFileURL(join(pages,dir,"worker.js")),
        performance:{now:state.clock??(()=>now)},
        setTimeout(fn,ms) {
            tasks.push({at:now+Math.max(1,state.frameMs?.(context,ms)??ms),fn});
            tasks.sort((a,b)=>a.at-b.at);
        },
        importScripts:noop, addEventListener:noop,
        drawTPMText:({cell})=>({advance:Array(256).fill(10),pixels:new Uint8Array((cell||0)**2*1024)}),
        tpmGPU:{upload:noop,remove:noop,submit:noop,present() {
            const frame=context.gameFrame;
            if (state.failure && !depth && frame?.outcome===12) state.lossTicks.push(frame.tick);
            state.input?.(context,frame);
        }},
        tpmReadFile:(parts,start) => asset(parts[start/1048576]),
        postMessage(msg) {
            if (msg.type==="launch") {
                if(state.launch) state.launch([...msg.args]);
                else child=msg.args;
            }
            if (msg.type==="restored") ready=true;
            if (msg.type==="movie") context.movieResult=state.movie?.(msg)??1;
            if (msg.type==="audio" && msg.op==="write")
                game.waveDevices.get(msg.id).finish(msg.ticket);
        },
        MessageChannel:clockChannel((fn,ms)=>context.setTimeout(fn,ms))
    });
    context.self=context;
    // One read-only IndexedDB row. Let the shipped editor validate it.
    if(state.edit) {
        const {key,data,mission,lvlHash,misHash,missing}=state.edit,Bytes=vm.runInContext("Uint8Array",context);
        context.indexedDB={open(database) {
            assert.equal(database,"tpm-map-editor");
            const req={result:{close:noop,transaction(table,mode) {
                assert.deepEqual([table,mode],["levels","readonly"]);
                const tx={objectStore:()=>({get(id) {
                    assert(id===key||id===state.edit.staleKey,`Unexpected editor lookup ${id}`);
                    const read={result:missing&&id===key?undefined:{revision:1,lvl:new Bytes(data),mis:new Bytes(mission),
                        lvlHash,misHash}};
                    queueMicrotask(()=>{read.onsuccess();tx.oncomplete();});
                    return read;
                }})};
                return tx;
            }}};
            queueMicrotask(()=>req.onsuccess());
            return req;
        }};
    }
    loader.runInContext(context);
    worker.runInContext(context);
    if(state.ask)context.ask=state.ask;
    const print = line => state.lines.push(line);
    const trace=state.trace ?? (state.name==="SWAMP" && !state.failure ? "TPM_MOVER_TRACE=8000:9500" : "");
    const game = await context.createTPM({
        noInitialRun:true, print, printErr:print,
        instantiateWasm:instantiate(wasm,trace,host.legacyExit,code=>{exit??=code;}),
        onExit:code=>{exit??=code;}
    });
    const fs = game.FS;
    context.mount(fs,Object.fromEntries(Object.entries(manifest).filter(([name])=>!Object.hasOwn(state.files??{},name))));
    const sources=state.edit?Object.keys(manifest).filter(k=>k==="refs/world.tpr"||k.endsWith(".MIS")).map(path=>{
        const node=fs.lookupPath(path).node;
        return {path,node,size:node.usedBytes,contents:node.contents,mode:node.mode};
    }):[];
    for (const [path,data] of Object.entries(state.files??{})) {
        fs.mkdirTree(path.slice(0,path.lastIndexOf("/")));
        if (data!=null) fs.writeFile(path,data);
    }
    function sync() {
        state.save?.forEach((bytes,i)=>{if(bytes) fs.writeFile(slot+suffixes[i],bytes);});
    }
    sync();
    function unchanged() {
        if (state.failure || state.readOnly) assert.deepEqual(readSave(),state.save,"Slot changed");
    }
    function readSave() {
        const pair=suffixes.map(s=>fs.analyzePath(slot+s).exists?Buffer.from(fs.readFile(slot+s)):null);
        return pair.some(Boolean)?pair:undefined;
    }
    if (!depth && state.route) fs.writeFile(args[args.indexOf("--route")+1],state.route);
    state.setup?.(fs);
    game.callMain([...args]);
    for (let steps=0; exit===undefined; steps++) {
        if (!tasks.length) await new Promise(setImmediate);
        if (exit!==undefined) break;
        assert(steps<5000 && tasks.length, `Stalled: ${args.slice(0,2)}`);
        if (child) {
            unchanged();
            const result=await play(host,child,state,depth+1);
            child=null;
            if (!state.failure && !state.readOnly) sync();
            context.child.ready=result.ready;
            context.child.exit=result.exit;
        }
        const task=tasks.shift();
        now=task.at;
        task.fn();
        // MessageChannel resolves the frame wait through a Promise. Finish
        // the microtask turn before choosing the next simulated deadline.
        await Promise.resolve();
    }
    // Ordinary menu launches can exit immediately without waiting for a child.
    if(child && state.followTitle) {
        assert.deepEqual([...child],["--original","--title"]);
        await play(host,child,state,depth+1);
    }
    unchanged();
    for(const {path,node,size,contents,mode} of sources) {
        assert(fs.lookupPath(path).node===node&&node.usedBytes===size&&node.contents===contents&&
            node.mode===mode&&!(mode&0o222),`Edited play changed mounted source ${path}`);
    }
    function checkSlots(dir) {
        for(const file of fs.readdir(dir||"/")) {
            if(file==="."||file==="..") continue;
            const path=dir+"/"+file;
            if(path==="/proc/self/fd") continue;
            const mode=fs.lstat(path).mode;
            if(fs.isDir(mode)) checkSlots(path);
            else if(/\.sav(?:\.|$)/i.test(file)) assert(suffixes.some(s=>path===slot+s),`Unexpected save ${path}`);
        }
    }
    checkSlots("");
    // Exceptions thrown inside print can be swallowed by the Wasm stdio layer.
    for(const line of state.lines.slice(first)) {
        if(/^Mission \d+: Catapults firing\. Fall back under the shields$/.test(line)) continue;
        if(/holding player health|back to the checkpoint|Naboo fighter:|Mechanics test:|health override|fall(?:ing)? back|fallback/i.test(line))
            assert.fail(`Unexpected gameplay diagnostic: ${line}`);
    }
    const menu=args.includes("--test-menu"),resume=args.includes("--test-resume"),record=args.includes("--test-route-save");
    if(!(menu||resume||record||args.includes("--test-transition"))) assert.deepEqual(readSave(),previous,"Unexpected save");
    state.inspect?.(fs);
    if (!depth) assert.equal(exit,state.code??0,`${args.slice(0,2)} exit ${exit}: ${state.lines.slice(-6).join("\n")}`);
    else if (exit && !state.allowChildFailure) assert.fail(`${args[0]} child exit ${exit}: ${state.lines.slice(-4)}`);
    if (!depth || args.includes("--test-menu")) state.save=readSave();
    if(!exit) {
        const log=state.lines.slice(first).join("\n");
        assert.doesNotMatch(log,/Failed line |Mechanics test:/);
        if(state.files?.["refs/speech.tpa"]!==null) assert.doesNotMatch(log,/audio disabled/);
        if(args.includes("--route-frame")) {
            const tick=args[args.indexOf("--route-frame")+1];
            assert(log.split("\n").some(s=>record?s===`Saved route at tick ${tick}`:s.startsWith(`Frame ${tick} `)),`Incomplete frame ${tick}`);
        }
        const name=resume?custom[previous[0][12]]||levels[previous[0][4]]:args[0].split("/").at(-1);
        if(levels.includes(name)) {
            const loading=args.includes("--play-edited")?`Playing edited Base ${name}`:`Loading modding/extracted/${name}.LVL`;
            assert(log.includes(loading),name);
            assert.doesNotMatch(log,/^Mission /m);
        }
        if([state.trace].flat().includes("TPM_SPIDER_TRACE=1"))
            assert.match(log,/non-silent blocks [1-9]\d*\/[1-9]\d*\/[1-9]\d*/);
        if(menu || resume || args.includes("--test-route-save")) {
            const n=menu?100:resume?previous[0].readUInt32LE(16)+100:+args[args.indexOf("--route-frame")+1];
            recording(state.save,name,n,host.world,log.includes("Campaign rating not saved"),host.version);
        }
    }
    return {exit,ready,save:state.save,log:state.lines.join("\n")};
}

export function carry([save,rating]) {
    return ["--carry="+save.subarray(52,1612).toString("hex"),
            "--rating="+rating.subarray(12,120).toString("hex")];
}

export const routeText=name=>readFileSync(new URL(`../native/routes/${name}.txt`,import.meta.url),"utf8");
// Rename one member without changing directory order or invalidating its CRC.
export function withoutMember(world,key) {
    const copy=Buffer.from(world),end=24+64*copy.readUInt32LE(12);
    const offset=copy.indexOf(key+"\0");
    assert(offset>=24 && offset<end && (offset-24)%64===0);
    copy[offset+key.length-1]++;
    copy.writeUInt32LE(crc32(copy.subarray(24,end+12*copy.readUInt32LE(16))),20);
    return {"refs/world.tpr":copy};
}
export const rows=(log,re)=>log.split("\n").filter(s=>re.test(s));
export const column=(b,i)=>b.subarray(1612,-4).filter((_,j)=>j%8===i);
export function editedSave([bytes,rating],edit,legacy=false) {
    const head=Buffer.from(bytes.subarray(0,legacy?52:1612)),inputs=Buffer.from(bytes.subarray(1612,-4));
    if(legacy) head[0]=1;
    edit(inputs,head);
    const sum=Buffer.alloc(4);
    sum.writeUInt32LE((fingerprint(head)^fingerprint(inputs))>>>0);
    return [Buffer.concat([head,inputs,sum]),rating];
}
export function scenarios(pages) {
    const game=loadGame(pages);
    function edited(name,edit) {
        const base=levels.includes(name),art=name.startsWith("BATTLE")?"BATTLE":name;
        const b=levelBytes(game.world,name,base?"extracted":"built");
        const script=base?Buffer.alloc(0):Buffer.concat(game.manifest[`modding/built/${art}.MIS`][0].map(game.asset));
        const key=`${base?"base":"expanded"}/${name}/${fingerprint(b)}/${fingerprint(script)}`;
        const {data=b,mission=script}=edit(b,script)??{};
        return {key,data,mission,lvlHash:fingerprint(data),misHash:fingerprint(mission)};
    }
    async function run(args,options={}) {
        const r=await game.play(args.map(String),options);
        return r;
    }
    const route=(name,tick,{input=routeText(name),args=[],record=false,...opts}={})=>
        run([name,"--route","input",...(tick?["--route-frame",tick]:[]),...args,...(record?["--test-route-save"]:[])],
            {route:input,...opts});
    async function replay(save,trace,resume=false) {
        const n=save[0].readUInt32LE(16);
        assert.equal(save[0].length,(save[0][0]===1?56:1616)+8*n);
        const r=await run([resume?"--test-resume":"--test-load"],{save,trace,readOnly:!resume});
        const [prefix,after]=r.log.split(`Restored ${n} ticks:`);
        assert(after && (!resume||after.includes(`Resaved ${n+100} ticks`)),`Replay at ${n}`);
        return {...r,prefix,after};
    }
    return {...game,run,route,replay,edited};
}
export async function cases(checks) {
    if(shared?.game.collect) return shared.game.collect(checks);
    for(const name of process.argv.length>3?process.argv.slice(3):Object.keys(checks)) {
        console.time(name);
        await checks[name]();
        console.timeEnd(name);
    }
}
