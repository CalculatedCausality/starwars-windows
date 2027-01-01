import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {fileURLToPath} from "node:url";
import {cases,scenarios,rows} from "./headless.mjs";
import {sha,member,levelBytes,levels} from "./story_checks.mjs";
const {world,run,edited,route}=scenarios(process.argv[2]);
const battles=["BATTLE","BATTLE512","BATTLE1024","BATTLE2048"];
async function play(name,edit,steps=[[1,"-"]],failure,base=levels.includes(name),trace) {
    const input=steps.map(([t,k])=>`0 0 0 ${t} ${k}\n`).join("");
    const args=["--play-edited",...base?["--original"]:[]];
    const {log}=await route(name,steps.reduce((n,[t])=>n+t,0),{args,input,edit,trace,readOnly:true,code:failure?1:0});
    if(failure) {
        assert(log.includes(failure),log);
        assert.doesNotMatch(log,/Playing edited|^Start /m);
    } else {
        assert(log.includes(`Playing edited ${base?"Base":"Bonus"} ${name}`));
        assert.equal(/^Mission .+: \d+ pieces,/m.test(log),!base);
    }
    return log;
}
async function editor() {
    for(const name of ["FEDSHIP","BIGCITY","CANYON","RELAY",...battles]) {
        const edit=edited(name,b=>b.writeInt16LE(b.readInt16LE(44)+2,44));
        const log=await play(name,edit);
        assert(log.includes(` at ${[44,46,48].map(i=>edit.data.readInt16LE(i)).join(" ")} angle `));
        for(const ext of ["VRJ","VRM"]) assert(log.includes(`Loading modding/${levels.includes(name)?"extracted":"built"}/${battles.includes(name)?"BATTLE":name}.${ext}`));
        if(["FEDSHIP","CANYON"].includes(name)) await play(name,{...edit,missing:true},undefined,"Save a copy before playing.");
        if(name==="CANYON") {
            for(const [arg,base] of [["modding/built/CANYON",false],[name,true]])
                await play(arg,edit,undefined,"original==!customLevelId(name)",base);
            edit.lvlHash++;
        } else if(name==="RELAY") edit.mission=edited("CANYON",()=>{}).mission;
        else continue;
        await play(name,edit,undefined,"The saved map or mission is damaged.");
    }
}
async function population() {
    for(const [i,name] of battles.entries()) {
        const {log}=await run([name,"--benchmark",300],{clock:()=>performance.now(),readOnly:true,
            files:{"refs/speech.tpa":null,"modding/built/BATTLE.MIS":null}});
        const r=JSON.parse(log.match(/^BENCHMARK (.*)$/m)[1]);
        assert(r.ticks===300&&!r.reverb&&!r.classic_squads&&r.combatants[0]>=[271,512,1024,2048][i]*.85&&r.combatants[2]>0);
    }
}
async function motion() {
    const deck="piece deck -3520 -2624 -224 224 -24576 -24541 36 32 0 0 0\n";
    const lift="piece switch1 -2976 -2848 -64 64 -24541 -24381 36 32 0 0 0\nbutton switch1\nshuttle deck 0 0 360 45 15 0\n";
    const walk=[[30,""],[65,"W"],[20,""]],wait=[[30,""],[21,"W"],[50,""],[27,"W"],[45,""]];
    const traces=[];
    for(const [rule,steps] of [["press switch1",[...walk,[140,""]]],["press switch1",[...walk,[30,"E"],[110,""]]],
        ["stand deck",wait],... [wait,[[30,""],[48,"W"],[45,""]]].map(a=>["enter -3840 -2304 -544 544",a])]) {
        const up=rule.startsWith("press");
        const edit=edited("CANYON",(_,s)=>({mission:Buffer.from(s.toString().trimEnd().replace(/^when/m,deck+(up?lift:"")+"when")+
            `\nwhen\nif ${rule}\ndo 0 ${up?"run deck":"fall deck 30"}\n`)}));
        traces.push(...rows(await play("CANYON",edit,steps.map(([t,k])=>[t,k+"I"])),/^View /));
    }
    assert.equal(sha(traces.join("\n")),"34598fba7509d0e155740ef6bd3be1f4097364896ed3dda95e42db84736d3c90","deck motion");
}
async function tripod() {
    const fixture=fileURLToPath(new URL("../modding/tools/tripod_fixture.py",import.meta.url));
    // b0647d5 traces checked with the original motion and tripod validators.
    for(const [name,shift,digest] of [["ASSAULT",0,"ae95e4ab0cbde52da9522aaf4de1ce7b"],
        ["ASSAULT",-128,"1d2c13d9bb94ef7026ef188090dc3cde"],["CANYON",0,"8e68f02fed13e374a88531440e245d59"],
        ["RELAY",0,"9d462db939aac5ff6d6eef0fc526fa91"],["BATTLE",0,"603e48e0eb68dfe4f84613969008cec0"]]) {
        const base=name==="ASSAULT",donor=levelBytes(world,"ASSAULT");
        const edit=edited(name,b=>{
            const chunks=base?[b]:[b,donor,...["VRM","TPD","TRIPOD.VRM"].map(ext=>member(world,`modding/built/${name}.${ext}`))];
            const input=Buffer.concat(chunks.flatMap(data=>{const size=Buffer.alloc(4);size.writeUInt32LE(data.length);return [size,data];}));
            const data=execFileSync("python3",["-IB",fixture,name,String(shift)],{input,maxBuffer:16<<20});
            return {data};
        });
        const keys=["","O","","L","W","",base&&!shift?"A":"m","","O","","S"];
        const steps=[30,1,59,10,10,10,1,29,1,9,30].map((n,i)=>[n,"TIP"+keys[i]]);
        const log=await play(name,edit,steps,null,base,"TPM_MOVER_TRACE=1:190");
        const events=rows(log,/^(Loading|Route|View|Trace|Actor|Shot|Control|Mounted|Barrel) /);
        assert.equal(sha(events.join("\n")).slice(0,32),digest,`${name} tripod ${shift}`);
    }
}
await cases({editor,motion,tripod,population});
