import {cases,scenarios,rows,withoutMember} from "./headless.mjs";
const {world,run,route,expect:assert}=scenarios(process.argv[2]);

async function missing(mode,names,reason) {
    for(const name of names.split(" ")) {
        const files=withoutMember(world,"modding/extracted/"+name);
        const {log}=await run(["--test-"+mode],{files,code:1,readOnly:true});
        assert(log.includes(`Missing original ${reason} files`),name);
        assert.doesNotMatch(log,/Loading |Podrace:|Space battle:|Canvas capture|Failed line/);
    }
}
async function pod() {
    await missing("podrace","RACE.LVL RACE.VRM RACE.VRJ FRONT.VRM","arena");
    const {log}=await run(["--test-podrace"],{readOnly:true});
    assert.match(log,/Podrace: 7 pods, 3 laps,/);
    assert.deepEqual(rows(log,/^Podrace lap /).map(s=>s.split(" ")[2]),["1","2","3"]);
    assert.match(log,/Podrace keys: [1-9]\d* boost, [1-9]\d* hot, [1-9]\d* behind, 6 rivals, place 1$/m);
    for(const line of ["Podrace controls, pause, restart, finish and exit passed","Fresh FEDSHIP title and first tick passed",
        "Campaign child passed:  --title --test-cinema"]) assert.equal(log.split(line).length,2,line);
    assert.doesNotMatch(log,/Campaign entry 7 /);
    let direct;
    for(const flags of [[],["--original"]]) {
        const {log,save:[b,r]}=await route("RACE",0,{args:["--test-transition",...flags]});
        assert.doesNotMatch(log,/Podrace|Fresh FEDSHIP title|pod-.*bmp/);
        const [win,tick]=log.match(/^Route won RACE at tick ([1-9]\d*) health [1-9]\d*$/m);
        const after=log.split(win)[1];
        for(const marker of ["Loading modding/extracted/MAUL.LVL","Campaign child passed: MAUL --test-menu",
            "Campaign entry 7 ","Restored 100 ticks:","Restart matched saved campaign entry","Campaign transition, save and replay passed"])
            assert(after.includes(marker),marker);
        assert.match(rows(log,/^Audio starts /).at(-1),/fx \d+\/[1-9]\d*\/\d+, non-silent blocks \d+\/[1-9]\d*\//);
        assert.deepEqual([12,16,56].map(i=>r.readUInt32LE(i)),[6,7,Math.floor(tick/30)]);
        const result=[win,b.subarray(52,1612),r.subarray(12,120)];
        if(direct) assert.deepEqual(result,direct);
        direct=result;
    }
}
async function space() {
    await missing("space","QUEEN.LVL QUEEN.VRM FEDSHIP.LVL FEDSHIP.VRM FEDSHIP.VRJ FRONT.VRM","space battle");
    // The Windows spaceChecks function isn't compiled into Wasm. Drive the
    // public setup and flight instead. Only the results page starts 88/102/147.
    for(const team of [0,1]) for(const raid of [0,1]) {
        const args=["--space",...team?["--federation","--debris"]:[],...raid?["--assault"]:[]];
        const modes=[];
        let frame=0,finish,title=false,first;
        // bc13446 moved the flight loop from a fixed 10 ms sleep to a
        // budgeted wait. Keep the same simulated time per displayed frame.
        const {log}=await run(args,{readOnly:true,followTitle:true,frameMs:(_,ms)=>!title&&ms>0?250:ms,input(c,f) {
            const mode=c.controls?.mode;
            if(title) {
                if(f?.tick) {first=[f.level,f.tick,f.hp,f.battle];c.inputs.push([16,0,0]);}
                return;
            }
            if(c.controls?.title) {title=true;c.inputs.push([256,13,0],[257,13,0]);return;}
            if(mode&&mode!==modes.at(-1)) modes.push(mode);
            const key=k=>c.inputs.push([256,k,0]);
            if(frame===1) for(const k of [13,87,17,70]) key(k); // launch, accelerate, lasers, missiles
            if(frame===8||frame===10) key(27);
            if(frame===12) for(const k of [87,17,70]) key(k);
            if(frame>15&&mode==="choices") {
                finish??=frame;
                if(frame===finish+24||frame===finish+26) key(27);
            }
            assert(++frame<2000,"space results timeout");
        }});
        assert(log.includes(`Space battle: 24 fighters, ${raid?120:60} reinforcements per side`));
        assert.deepEqual(modes.slice(0,4),["choices","flight","choices","flight"]);
        assert(title,"space did not return to title");
        assert.deepEqual(first,[0,1,100,0],"fresh FEDSHIP first tick");
        assert.equal(finish,[[271,478],[279,456]][team][raid]);
        assert.match(log,new RegExp(`Music 145:[\\s\\S]*Music 89:[\\s\\S]*Music ${team===raid?147:102}:`));
        assert.match(log,/Audio starts music\/speech\/fx \d+\/0\/[1-9]\d*,/);
    }
}
await cases({pod,space});
