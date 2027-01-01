import assert from "node:assert/strict";
import {scenarios,cases,editedSave,routeText,rows,column} from "./headless.mjs";
import {sha} from "./story_checks.mjs";

const {route,run,replay}=scenarios(process.argv[2]);
const troop=["BATTLE","BATTLE512","BATTLE1024","BATTLE2048"];
const targets=[[17,5,5],[259,15,3],[260,15,3]];
const witness=items=>items.flatMap(a=>["--require-defeat",...a]);
const breaks="TPM_BREAK_TRACE=1",fly="TPM_FIGHTER_TRACE=1",shock="TPM_SHOCK_TRACE=1";
const events=/^(Break|Wreck|Plate|Signal|Salvo|Fighter|Defeated actor|Route won|Battle position|Restored|Resaved) /;
// First 128 bits of SHA-256 over ordered Windows de9ce4a event lines (LF).
// Includes all sling impacts, wreck poses and ground checks, and every flight sample.
function compare(log,expected) {
    const lines=rows(log,events);
    assert.equal(sha(lines.join("\n")).slice(0,32),expected,`${lines.length} events: ${lines.at(-1)}`);
}
const indices=(b,i,mask)=>[...column(b,i)].flatMap((v,t)=>v&mask?[t]:[]);
async function battle() {
    await run(["--battle","--capture"]);
    for(const [x,y,tick,axis,limit] of [[-15000,-10240,38],[-15000,-10240,510,0,-11264],
        [-5400,0,510,1,-4096],[9100,-6480,950,0,5120],[-5400,-21000,510,1,-16384]]) {
        const input=(tick===950?"-5400 -6480 180 600 R\n":"")+`${x} ${y} 80 1200 R\n`;
        const {log}=await route("--battle",tick,{input});
        const pos=log.match(/Battle position (-?\d+) (-?\d+) (-?\d+) ground (-?\d+)/).slice(1).map(Number);
        if(limit) assert(Math.abs(pos[axis]-limit)<=120 && Math.abs(pos[3])<=16,`Boundary ${limit}: ${pos}`);
    }
}
async function orders() {
    const input=routeText("BATTLE"),lines=input.trim().split("\n");
    const win=[...witness(targets),"--test-transition"];
    // Both runs verify the entire Maximum victory. The combined pass saves
    // during the first tank shot; standalone orders uses the carrier shot.
    const maximum=process.argv[3]==="earlyOrders"?104:852;
    for(const [index,frames,digest] of [[3,[maximum],"93dfb7130d4c435409bb3c42a1c91022"],
        [2,[478],"e93003ad8e990c41abd26933c7511158"],[1,[392,794,839],"9bcb2fe6041645cf5a3d3253bb701431"],
        [0,[51],"1957e6b815533c5d7bb6135fd7c59261"]]) {
        const name=troop[index],opts={input:index===3?routeText(name):input,trace:breaks};
        const {log}=await route(name,0,{...opts,args:win});
        compare(log,digest);
        assert.match(log,/Custom level complete/);
        assert.doesNotMatch(log,/Custom offer:/);
        const history=s=>rows(s,/^(Break|Wreck|Plate|Signal|Salvo) /);
        for(const tick of frames) {
            const live=await route(name,tick,{...opts,record:true});
            const prefix=history(log).filter(s=>+s.match(/\d+/)[0]<tick);
            if(index>=2) {
                const target=tick===104?260:17;
                assert(prefix.some(s=>s.endsWith(`aimed at ${target}`))&&!prefix.some(s=>s.includes(` hit ${target} `)));
            }
            assert.equal(live.save[0].readUInt32LE(12),[1,5,6,7][index]);
            assert.deepEqual(history(live.log),prefix);
            const loaded=await replay(live.save,breaks);
            assert.deepEqual(history(loaded.prefix),prefix);
            assert(loaded.after.includes(`Campaign child passed: ${name} --capture`));
        }
        console.log(log.match(/^Route won .*/m)[0]);
    }
    for(const [name,args,marker] of [["modding/built/BATTLE",["--route-frame",1,"--test-route-save"],"base==name"],
        ["battle512",["--route-frame",1,"--test-route-save"],"customLevelName"],
        ["BATTLE",["--route-frame","1x","--test-route-save"],"strspn"],
        ["BATTLE",["--route-frame",1,"--route-frame",2,"--test-route-save"],"!routeFrame"],
        ["BATTLE",["--battle","--route-frame",1,"--test-route-save"],"!name"],
        ["BATTLE",witness([targets[0],[17,5,4]]),"defeats[i].id!=d->id"],
        ["BATTLE",witness([...targets,[261,15,3]]),"defeatCount<maxDefeats"],
        ["BATTLE",["--route-frame",279,...witness([[260,15,4]])],"No confirmed defeat for actor 260"]]) {
        const r=await route(name,0,{input,args,code:1});
        assert(!r.save && r.log.includes(marker),marker);
    }
    for(const trial of [["0 0 0 1200 -"],lines.slice(2,7),...[ "24 RW","18 J"].map(s=>[lines[0],"0 0 0 8 -","0 0 0 "+s])]) {
        const {log}=await route("BATTLE",0,{input:trial.join("\n")+"\n",code:1});
        assert.match(log,/without a win/);
        if(trial.length===1) assert.doesNotMatch(log,/Plate |Signal |Salvo /);
        else if(trial.length===5) {
            assert.match(log,/Plate south completed[\s\S]*targeting southTank/);
            assert.doesNotMatch(log,/Plate forward/);
        } else {
            assert.match(log,/Plate north started[\s\S]*Plate north released/);
            assert.doesNotMatch(log,/completed at |Signal /);
        }
    }
    // The front line blocks the straight approach after reversing the orders.
    const reversed=[...lines.slice(2,4),...lines.slice(0,2),"0 0 0 50 B",...lines.slice(4)];
    const {log}=await route("BATTLE",0,{input:reversed.join("\n")+"\n",trace:breaks,args:win});
    assert.deepEqual(rows(log,/^Signal /).map(s=>s.split(" ").at(-1)),["southTank","northTank","carrier"]);
    assert.equal(rows(log,/^Wreck /).length,3);
    assert.match(log,/Route won BATTLE/);
}
async function resume(live,trace,pattern) {
    const both=await replay(live.save,trace,true);
    assert.deepEqual(rows(both.prefix,pattern),rows(live.log,pattern));
    const a=live.save[0],b=both.save[0];
    if(!a[8]) assert.equal(a[1619],b[1619]);
    assert(a.subarray(1612,1619).equals(b.subarray(1612,1619)) && a.subarray(1620,-4).equals(b.subarray(1620,a.length-4)));
    const restored=await replay(both.save,trace);
    assert.deepEqual(rows(restored.prefix,pattern),rows(both.log,pattern));
    return [both,restored];
}
async function fighter() {
    const input=routeText("FIGHTER"),siege=routeText("FIGHTER-siege");
    for(const [i,hash] of ["8789f7daf16ecff202fc45b8baad5bf1","c1b0a491a6752406a1aeb9167d4df327",
        "32a33ee9d88ba57bfa65a5f109b1c681","b1af1a5d281ed0330fad25148362cb94"].entries())
        compare((await route(troop[i],i?238:750,{input,trace:fly})).log,hash);
    const cradle="-5510 -10900 40 160 R\n-5170 -10900 235 75 -\n0 0 0 25 -\n0 0 0 1 O\n0 0 0 9 -\n0 0 0 1 O\n0 0 0 8 -\n";
    const sling=await route("BATTLE",118,{input:cradle,trace:fly});
    assert.deepEqual(rows(sling.log,/^Manual sling /),["Manual sling 0 at tick 102"]);
    compare(sling.log,"dda5f0e2d27d9692de95d5a605f9cbba");
    compare((await route("BATTLE",0,{input:siege,trace:fly,args:witness(targets)})).log,"3dc5c6692a1a1fffc550b46a77d4c151");
    const live=await route("BATTLE",129,{input,trace:fly,record:true});
    assert.deepEqual(indices(live.save[0],5,1),[7]);
    assert.equal(live.save[0].readUInt16LE(1612+113*8),0x649c);
    const [both,restored]=await resume(live,fly,/^Fighter /);
    compare(both.log,"2974dac19caea33c0b3295e87abdd16a");
    compare(restored.log,"852613ef3a2d67d40b4df83b2b3f0c9c");
    const legacy=await route("BATTLE",8,{input:siege,record:true});
    const old=await replay(editedSave(legacy.save,b=>b[b.length-6]|=4),fly);
    assert.doesNotMatch(old.prefix,/^Fighter /m);
}
async function shocks() {
    const controls=await run(["FEDSHIP","--test-shields"]);
    assert.match(controls.log,/ten pulses, overlapping hits and cleanup passed/);
    assert.match(controls.log,/visibility, pose, bounce, random stream and reassignment passed/);
    const fresh=await run(["BATTLE","--test-menu"],{trace:shock});
    for(const seed of [fresh,{save:editedSave(fresh.save,b=>{for(let i=6;i<b.length;i+=8)b[i]&=1;}),log:""}]) {
        const [both]=await resume(seed,shock,/^Shock /);
        const starts=rows(both.log,/^Shock .* start /).map(s=>+s.split(" ")[1]);
        assert.deepEqual(new Set(indices(both.save[0],6,128)),new Set(starts));
        assert.deepEqual(indices(both.save[0],6,4),seed===fresh?[0]:[]);
        assert(column(both.save[0],6).every(f=>!(f&26)));
        assert.equal(indices(both.save[0],6,32).some(t=>t<100),seed===fresh);
        assert(starts.some(t=>t>=100));
        if(seed===fresh) {
            assert(new Set(starts.filter(t=>t<100)).size>16);
            for(let t=starts[0];t<=starts[0]+60;t+=15) assert(both.log.includes(`Shock ${t} slot 0 pulse `));
        } else assert(starts.every(t=>t>=100));
    }
    const rifles=await route("BATTLE",800,{input:"0 0 0 901 -\n",trace:breaks,record:true});
    const [both,restored]=await resume(rifles,breaks,/^Break /);
    compare(both.log,"93132ee5777c5e9fa215e3e865f03279");
    compare(restored.log,"9d331b9a0fdc8d73bee9a4e113f14f9b");
    assert.deepEqual(new Set(indices(both.save[0],7,2)),new Set(rows(both.log,/^Break .* actor \d+ baron(com)?\.baf /).map(s=>+s.split(" ")[1])));
    const final=await route("FINAL",3240,{trace:shock,record:true});
    const samples=final.log.split("\nTrace ").slice(1);
    for(const [actor,ys] of [[152,[3670,3820,3970,4120]],[153,[3798,3948]]]) {
        ys.forEach((y,i)=>assert.match(samples[i+1],new RegExp(`^Actor ${actor} \\d+ ${y} -23040 health 1 state 1 .* anim 2 `,"m")));
        assert.doesNotMatch(samples[ys.length+1],new RegExp(`^Actor ${actor} `,"m"));
    }
    assert(indices(final.save[0],6,128).length);
    assert.match(final.log,/Shock .* pulse actor 28 hp [1-9]\d* state 15/);
    assert.deepEqual(rows((await replay(final.save,shock)).prefix,/^Shock /),rows(final.log,/^Shock /));
    const cross=await route("ASSAULT",2074,{input:routeText("ASSAULT-crossfire"),trace:breaks,record:true});
    const full=await route("ASSAULT",2174,{input:routeText("ASSAULT-crossfire"),trace:breaks});
    assert.match(full.log,/^Actor 48 .* health -2 state 1 label 7 /m);
    assert.doesNotMatch(full.log,/^Break .* actor 48 /m);
    assert.deepEqual([24,26,28].map(i=>cross.save[0].readInt16LE(i)),[-17792,-7678,-22016]);
    assert.deepEqual([32,36,40].map(i=>cross.save[0].readInt32LE(i)),[85,13,0]);
    const [end]=await resume(cross,breaks,/^Break /);
    assert.deepEqual(rows(end.log,/^Break /),rows(full.log,/^Break /));
    for(const [actor,start,land] of [[92,2039,2123],[88,2065,2154]]) {
        assert.match(full.log,new RegExp(`^Actor ${actor} .* health [1-9]\\d* state `,"m"));
        assert(end.log.includes(`Break ${start+8} from ${start} flat 0/19 moving 1 `));
        assert(end.log.includes(`Break ${start+30} from ${start} flat 19/19 moving 1 `));
        assert.equal(new Set(rows(end.log,new RegExp(`^Break .* from ${start} `)).map(s=>s.split(" ").at(-1))).size,3);
        assert(end.log.includes(`Break ${start} actor ${actor} baron.baf parts 19 sound 8116`));
        assert(end.log.includes(`Break ${land} from ${start} flat 19/19 moving 0`));
    }
}
async function weapons() {
    for(let i=2;i<=11;i++) {
        const r=await run(["--test-weapons",i],{readOnly:true});
        assert(r.log.split("\n").includes(`Weapon ${i} passed`));
    }
    for(const [name,args] of [["CANYON",[]],["GARDEN",[]],["GARDEN",["--original"]]]) {
        const bonus=name==="CANYON",keys=bonus?"8mX8Z":"8";
        const input="0 0 0 5 -\n"+Array.from(keys,k=>`0 0 0 1 ${k}\n0 0 0 29 T\n`).join("");
        const {save,log}=await route(name,bonus?155:35,{input,args,record:true});
        const trace=rows(log,/^Weapon /);
        assert.deepEqual(trace.map(s=>[1,10].map(i=>+s.split(" ")[i])),bonus?[[8,12],[8,11],[0,11],[8,11],[1,11],[1,11]]:[[0,0],[0,0]]);
        assert.deepEqual(indices(save[0],4,2),bonus?[5,95]:[5]);
        assert.deepEqual(indices(save[0],6,4),bonus?[0]:[]);
        if(bonus) {
            assert.deepEqual(indices(save[0],2,255),[35,65,125]);
            assert.deepEqual([...column(save[0],2)].filter(Boolean),[1,128,64]);
            assert((await replay(save)).log.includes(trace.at(-1)));
        }
    }
}
async function guard() {
    assert.match((await run(["GARDEN","--original","--test-guard"])).log,/Melee guard after shot: reach 64/);
    await run(["FEDSHIP","--original","--test-mouse"]);
    const {save}=await route("FEDSHIP",72,{input:"0 0 0 12 A\n0 0 0 60 B\n",record:true});
    assert.deepEqual(column(save[0],3),Buffer.alloc(72).fill(2,12));
    await replay(save);
    for(const legacy of [true,false]) await replay(editedSave(save,b=>{for(let i=99;i<b.length;i+=8)b[i]=1;},legacy));
}
const checks={orders,battle,fighter,shocks,weapons,guard};
if(process.argv[3]==="earlyOrders") checks.earlyOrders=orders;
await cases(checks);
