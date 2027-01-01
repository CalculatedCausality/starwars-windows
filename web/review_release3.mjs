// Read-only diagnostic for check_all. Never replace a failed observation.
// The normal runner and the worker/receipt assertions always remain strict.
import assert from "node:assert/strict";
import {inspect} from "node:util";
import {loadGame,shareExport,rows,referenceWasm} from "./headless.mjs";
import {SAVE_VERSION,levels,levelBytes,sha,fingerprint} from "./story_checks.mjs";
import story from "./story.json" with {type:"json"};

function cause(level,line) {
    if(/Plate|Salvo|Signal|sling|catapult/i.test(line)) return "sling timing/targeting (provisional)";
    if(/destroyr|destroyer|shield/i.test(line)) return "destroyer contact damage";
    if(/tank|mtt|cannon/i.test(line)||level.startsWith("BATTLE")) return "tank scatter/reload, destroyer damage or sling order";
    if(/skill|deaths|Rating/.test(line)) return "campaign skill; reductions at failures 3 and 7";
    if(levels.includes(level)) return "campaign difficulty or destroyer damage; verify first changed input";
    return "no known rule change; investigate";
}
function levelOf(args,slot) {
    if(args[0].startsWith("--test-")&&slot) {
        const custom=["","BATTLE","CANYON","RELAY","","BATTLE512","BATTLE1024","BATTLE2048"];
        return custom[slot[12]]||levels[slot[4]]||"unknown";
    }
    return args[0].split("/").at(-1).replace(/^--battle$/,"BATTLE").replace(/^--/,"");
}
// Anchor secondary lines (Actor, Weapon, etc.) to the preceding tick. A
// missing line must not shift the comparison of all later ticks.
function samples(log) {
    const data=new Map();
    let tick=0;
    for(const line of log) {
        const match=line.match(/\btick (\d+)|^(?:View|Trace|Ground|Control|Deck|Mover|Passage|Mounted|Barrel|Shot|Spider(?: bolt)?|Shock|Break|Wreck|Fighter|Inventory|Dialogue|Mission|Signal|Salvo|Frame|Restored|Resaved) (\d+)|^Plate \S+ \S+ at (\d+)/);
        if(match) tick=Number(match[1]??match[2]??match[3]);
        if(!/^(?:tick|Trace|Actor|Weapon|View|Ground|Control|Deck|Mover|Passage|Mounted|Barrel|Shot|Spider|Shock|Break|Wreck|Fighter|Inventory|Dialogue|Mission|Signal|Salvo|Plate|Route|Battle position|Defeated actor|Speech|Rating|Restored|Resaved|Failure|Frame|Saved|Waterfall|Podrace|Space) /.test(line)) continue;
        const kind=line.split(" ",1)[0],key=`${tick}:${kind}`;
        if(!data.has(key)) data.set(key,[]);
        data.get(key).push(line);
    }
    return data;
}
function compareRuns(before,after,emit) {
    for(const key of new Set([...before.keys(),...after.keys()])) {
        const a=before.get(key),b=after.get(key),{level,tick}=a??b;
        if(!a||!b) {
            emit(level,tick,key,a?"ran":"absent",b?"ran":"not reached");
            continue;
        }
        if(a.save||b.save) {
            // Leave version and checksum changes to the strict codec checks.
            // Show the actual input bytes, including skill and rule flags.
            for(const [part,start,limit] of [[0,4,1612],[1,12,120],[0,1612,null]]) {
                const x=a.save?.[part],y=b.save?.[part];
                const size=limit?4:8,end=limit??Math.max(x?.length??0,y?.length??0)-4;
                for(let p=start;p<end;p+=size) {
                    const value=s=>!s||p+size>s.length-4?"<absent>":limit?s.readUInt32LE(p):s.subarray(p,p+size).toString("hex");
                    const left=value(x),right=value(y);
                    if(left!==right) emit(level,limit?tick:(p-start)/8,
                        `${key} ${part?"rating":limit?"header":"input"} byte ${p}`,left,right);
                }
            }
        }
        const old=samples(a.lines),now=samples(b.lines);
        for(const id of new Set([...old.keys(),...now.keys()])) {
            const x=old.get(id)??[],y=now.get(id)??[];
            for(let i=0;i<Math.max(x.length,y.length);i++)
                if(x[i]!==y[i]) emit(level,+id.split(":")[0],key,x[i]??"<absent>",y[i]??"<absent>");
        }
    }
}

export async function prepare(reference,pages) {
    const old=loadGame(reference),next=loadGame(pages);
    assert.equal(old.hashes["game.wasm"],referenceWasm,"use the verified 15140d4 reference");
    assert.equal(old.version,0x504d0002);
    assert.equal(SAVE_VERSION,0x504d0003,"merge release 3 before review");
    assert.equal(next.version,SAVE_VERSION);
    console.log("Review only:",next.hashes["game.wasm"]);
    let name,current,changed;
    function emit(level,tick,field,previous,actual) {
        changed=true;
        process.exitCode=1;
        console.log(JSON.stringify({case:name,level,tick,field,old:previous,new:actual,
            possibleRule:cause(level,`${field} ${previous} ${actual}`)}));
    }
    function failure(e) {
        const {level,tick}=current;
        const show=x=>inspect(x,{compact:true,breakLength:Infinity,maxStringLength:240,maxArrayLength:16});
        const location=e.stack?.split("\n").find(s=>s.includes("/check_"))?.trim()??e.name;
        emit(level,tick,location+": "+e.message.split("\n")[0].slice(0,180),
            e.expected===undefined?"successful check":show(e.expected),
            e.actual===undefined?e.message.slice(0,360):show(e.actual));
    }
    // Continue independent expectations, but never invent missing data when
    // an execution/parse fails. Leave the rest of that case explicitly open.
    const record=fn=>(...args)=>{
        try {return fn(...args);}
        catch(e) {if(e.code!=="ERR_ASSERTION") throw e;failure(e);}
    };
    const expect=new Proxy(record(assert),{get:(_,k)=>record(assert[k])});
    async function register(file,game,candidate) {
        const runs=new Map(),checks={};
        shareExport(pages,{...game,collect:list=>Object.assign(checks,list),
            expect:candidate?expect:assert,
            reviewTrace:(oldDigest,digest,entry)=>{
                if(!candidate) return assert.equal(digest,oldDigest);
                if(!entry?.reason||entry.digest!==digest)
                    emit(current.level,current.tick,"requires rule review: "+oldDigest,entry?.digest??oldDigest,digest);
            },
            async play(args,state={}) {
                const slot=state.save?.[0],level=levelOf(args,slot);
                const id=[level,...args.filter(s=>s.startsWith("--")).map(s=>s.split("=")[0])].join(" ");
                let n=1;
                while(runs.has(`${id} #${n}`)) n++;
                const run=current={level,tick:0,lines:state.lines??=[],slot,trace:state.trace,args};
                runs.set(`${id} #${n}`,run);
                try {return await game.play(args,state);}
                finally {
                    const last=run.lines.findLast(s=>/\btick \d+|^(?:Frame|Restored|Trace) \d+/.test(s));
                    run.tick=Number(last?.match(/(?:tick|Frame|Restored|Trace) (\d+)/)?.[1]??0);
                    if(state.save?.[0]&&state.save[0]!==slot) run.save=state.save;
                }
            }});
        await import(`./check_${file}.mjs?${candidate?"candidate":"reference"}-${process.argv.slice(3).join(",")}`);
        return {runs,checks};
    }
    return async (file,selected)=>{
        name=file;
        current={level:file,tick:0};
        if(file==="lost") {
            shareExport(pages,{...next,play(args,state){
                current={level:levelOf(args),tick:0};
                const input=state.input;
                return next.play(args,{...state,input(c,f){current.tick=f?.tick??0;input?.(c,f);}});
            }});
            try {await import("./check_lost.mjs");} catch(e) {failure(e);}
            return;
        }
        const baseline=await register(file,old,false),candidate=await register(file,next,true);
        for(name of selected.length?selected:Object.keys(candidate.checks)) {
            current={level:name,tick:0};
            changed=false;
            candidate.runs.clear();
            baseline.runs.clear();
            try {await candidate.checks[name]();}
            catch(e) {failure(e);console.error(`${name}: incomplete; dependent steps not reached`);}
            const compatibility=file==="combat"&&["orders","fighter","shocks"].includes(name);
            if(!changed&&!compatibility) {console.log(name,"passed");continue;}
            try {await baseline.checks[name]();}
            catch(e) {failure(e);console.error(`${name}: reference incomplete`);}
            if(changed) compareRuns(baseline.runs,candidate.runs,emit);
            // Only old, unmodified recordings get the Windows replay comparison.
            // Never give new inputs an old version number or compare a resumed
            // live suffix with the old simulation.
            if(compatibility) for(const [key,r] of baseline.runs) {
                if(r.args[0]!=="--test-load"||r.slot?.[0]!==2||!r.trace) continue;
                current=r;
                try {
                    if(r.level==="FINAL") {
                        // Release 2 added the two reflection lines and changed
                        // the camera. The game must refuse the earlier LVL.
                        const map=levelBytes(next.world,r.level);
                        assert.equal(sha(map),story.levels.FINAL.level);
                        assert.equal(r.slot.readUInt32LE(20),fingerprint(levelBytes(old.world,r.level)));
                        assert.notEqual(r.slot.readUInt32LE(20),fingerprint(map));
                        const {log}=await next.play(r.args,{save:[r.slot,null],readOnly:true,code:1});
                        assert.match(log,/This level has new content.*Your save will stay unchanged/);
                        assert.doesNotMatch(log,/Restored /);
                        continue;
                    }
                    const {log}=await next.play(r.args,{save:[r.slot,null],trace:r.trace,readOnly:true});
                    const prefix=s=>rows(s.split("\nRestored ")[0],/^(Break|Wreck|Fighter|Shock|Plate|Salvo|Signal) /);
                    const label="legacy replay "+key;
                    compareRuns(new Map([[label,{...r,lines:prefix(r.lines.join("\n"))}]]),
                        new Map([[label,{...r,lines:prefix(log)}]]),emit);
                } catch(e) {failure(e);}
            }
        }
    };
}
