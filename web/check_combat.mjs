import {inflateRawSync} from "node:zlib";
import {scenarios,cases,editedSave,routeText,rows,column} from "./headless.mjs";
import {sha} from "./story_checks.mjs";

const {route,run,replay,version,reviewTrace,expect:assert}=scenarios(process.argv[2]);
const troop=["BATTLE","BATTLE512","BATTLE1024","BATTLE2048"];
const targets=[[17,5,5],[259,15,3],[260,15,3]];
const witness=items=>items.flatMap(a=>["--require-defeat",...a]);
const breaks="TPM_BREAK_TRACE=1",fly="TPM_FIGHTER_TRACE=1",shock="TPM_SHOCK_TRACE=1";
const events=/^(Break|Wreck|Plate|Signal|Salvo|Fighter|Defeated actor|Route won|Battle position|Restored|Resaved|Mission \d+: Both tanks|Route exhausted) /;
// First 128 bits of SHA-256 over ordered Windows de9ce4a event lines (LF).
// Includes all sling impacts, wreck poses and ground checks, and every flight sample.
// Fresh v3 traces require independent review. A missing entry fails closed.
const reviewed={
    "8789f7daf16ecff202fc45b8baad5bf1":{
        digest:"375e705e34769f429420ce3a23780c2e",
        reason:"Cannon and lightning change the clear landing patch at 297. Historical rules recover all 66 flight samples."
    },
    dbdcc2bb7a755e8940a83ce972075902:{
        digest:"d4bfb7d079f46bb7a710a08bb8927e8b",
        reason:"With cannon and lightning active, tank 259 moves out of the old burst at 40 HP. Correct aim for three ticks; all three defeats confirmed."
    },
    "852613ef3a2d67d40b4df83b2b3f0c9c":{
        digest:"e7b516e496eb0d931e0bedee6575da07",
        reason:"Sling lightning and cannon fire change the restored battlefield population; the complete resumed flight trace replays identically."
    },
    "93132ee5777c5e9fa215e3e865f03279":{
        digest:"7783aa3dda4f9f3b4a74ca6fce4998bf",
        reason:"Droid malfunction and sling shock delay the first breakup from 167 to 207; cannon and destroyer contacts alter later poses."
    },
    "9d331b9a0fdc8d73bee9a4e113f14f9b":{
        digest:"16eded2998023726124616738121dec3",
        reason:"Restored 900-frame lightning, cannon and destroyer replay: all 485 events match live; legacy rules restore 561."
    },
    "5c7f817c0324b6276d8687867cc01eb3":{
        digest:"089eb1008cfa3b8c90b378ed068d01d4",
        reason:"2048: cannon and lightning change the crowd on the forward approach. Walk onto the plate; carrier signalled at 531."
    },
    "9001884ab183b05aa48c48769f34cab8":{
        digest:"28eaf5e0f866edc50b4864d68ae84a17",
        reason:"1024: cannon and lightning change clearance at the forward plate. Carrier signalled at 590, first impact 650."
    },
    "624a109e79fc9bf48fc60de56edf1d82":{
        digest:"a7905364f724c91ef040dcf88ef9fcf8",
        reason:"512: repeated interruptions during the forward hold after cannon and shock contacts; carrier signalled at 675."
    },
    "33ac3e8247092e7799456de7dee50caf":{
        digest:"cc58bab1934b602fe261395a2e2a9057",
        reason:"Cannon and shock contacts change tank defeat order and wreck timing; last defeat at 1114."
    },
    fd658725f1fb71ee5614d1cda06519bb:{
        digest:"18de73e0d60342de381499618e22f130",
        reason:"Reversed marks under cannon and lightning rules: 259, 17, 260 defeated; final wreck grounded at 1339."
    },
    "36d03f2d506123f92b63561e860ece63":{
        digest:"4df9ce9118273fd1f1e584d578a5d1b9",
        reason:"Idle lightning malfunctions change the breakup sequence; still exhausted on the start tile at 1200."
    },
    f02b475e8cf5a510c05afcedf986d791:{
        digest:"96dcf2283e5d6f6fd4cb6b561aca7476",
        reason:"Single tank order with lightning and cannon damage still exhausts without the carrier order."
    },
    c1b0a491a6752406a1aeb9167d4df327:{
        digest:"32a33ee9d88ba57bfa65a5f109b1c681",
        reason:"BATTLE512: cannon reload/scatter (8efc96b) and sling lightning (1588c53) shift flight at tick 166. Clearing both flags recovers all 26 reference samples; neither alone does."
    }
};
function compare(log,expected) {
    const lines=rows(log,events);
    const actual=sha(lines.join("\n")).slice(0,32);
    if(version>0x504d0002&&(actual!==expected||reviewed[expected])) {
        const entry=reviewed[expected];
        if(reviewTrace) return reviewTrace(expected,actual,entry);
        assert(entry?.reason?.trim(),`Unreviewed release 3 trace ${expected}`);
        expected=entry.digest;
    }
    assert.equal(actual,expected,`${lines.length} events: ${lines.at(-1)}`);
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
    for(const [index,frames,digest] of [[3,[852],"5c7f817c0324b6276d8687867cc01eb3"],
        [2,[478],"9001884ab183b05aa48c48769f34cab8"],[1,[392,794,839],"624a109e79fc9bf48fc60de56edf1d82"],
        [0,[51],"33ac3e8247092e7799456de7dee50caf"]]) {
        const name=troop[index],current=version>0x504d0002;
        let approach=index===3?routeText(name):input;
        // The plate still needs 60 consecutive ticks. Stop inside its
        // footprint instead of trying to run through the front rank.
        if(current&&index) approach=approach.replace("110 300 "+(index===3?"RJ":"R"),`${index===2?150:190} 650 R`);
        const opts={input:approach,trace:breaks};
        const {log}=await route(name,0,{...opts,args:win});
        compare(log,digest);
        assert.match(log,/Custom level complete/);
        assert.doesNotMatch(log,/Custom offer:/);
        const history=s=>rows(s,/^(Break|Wreck|Plate|Signal|Salvo) /);
        if(current) {
            assert.equal(rows(log,/^Wreck .* grounded (8\/8|18\/18) hull 1 /).length,3);
            assert.equal(rows(log,/^Signal .*catapults targeting /).length,3);
        }
        // Capture the carrier salvo between aim and impact, and the
        // interrupted and completed forward holds in the 512 deployment.
        for(const tick of current?[[51],[535,690,839],[630],[585]][index]:frames) {
            const live=await route(name,tick,{...opts,record:true});
            const prefix=history(log).filter(s=>+s.match(/\d+/)[0]<tick);
            if(index>=2) {
                assert(prefix.some(s=>s.endsWith("aimed at 17"))&&!prefix.some(s=>s.includes(" hit 17 ")));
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
        ["BATTLE",["--route-frame",279,...witness([[260,15,4]])],"No confirmed defeat for actor 260 script 15 label 4 by tick 279"]]) {
        const r=await route(name,0,{input,args,code:1});
        assert(!r.save && r.log.includes(marker),marker);
        assert.doesNotMatch(r.log,/Defeated actor /);
    }
    // b0647d5: exact exhaustion waypoint, time, position and all order events.
    const trials=[["0 0 0 1200 -"],lines.slice(2,7),...["24 RW","18 J"].map(s=>[lines[0],"0 0 0 8 -","0 0 0 "+s])];
    for(const [i,trial] of trials.entries()) {
        const {log}=await route("BATTLE",0,{input:trial.join("\n")+"\n",trace:breaks,code:1});
        compare(log,["36d03f2d506123f92b63561e860ece63","f02b475e8cf5a510c05afcedf986d791",
            "8cc4156e97ce835929da63c9ae3e7b96","3a98052b89c4b53cd6eb93105e279151"][i]);
    }
    // The front line blocks the straight approach after reversing the orders.
    const reversed=[...lines.slice(2,4),...lines.slice(0,2),"0 0 0 50 B",...lines.slice(4)];
    const {log}=await route("BATTLE",0,{input:reversed.join("\n")+"\n",trace:breaks,args:win});
    // Checked with the Windows victory validator, including flight and grounding.
    compare(log,"fd658725f1fb71ee5614d1cda06519bb");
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
    const aim=version>0x504d0002?siege.replace("124 SA","57 SA\n0 0 0 3 SHA\n0 0 0 64 SA")
        .replace("7 SL","10 SL"):siege;
    const win=await route("BATTLE",0,{input:aim,trace:fly,args:witness(targets)});
    assert.match(win.log,/shots 4 hits 0/);
    compare(win.log,"dbdcc2bb7a755e8940a83ce972075902");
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
    // Historical 100-frame prefix, including the original block bytes and checksum.
    const old=inflateRawSync(Buffer.from("Y2LwDWBmgABGBgaGFAYGhoTHvke73jHcYFgA4bMzQuSfnJ524GHVlH0Mo2AUjIJRMApGATJgHKWHJD0K6AK269u8AwA=","base64"));
    if(version===0x504d0002) assert.deepEqual(editedSave(fresh.save,b=>{for(let i=6;i<b.length;i+=8)b[i]&=1;})[0],old);
    for(const seed of [fresh,{save:[old,null],log:""}]) {
        if(seed!==fresh) assert.equal(sha(seed.save[0]),"922f32bc0ed6a50575daaabc9bfbf5d2c771f9167a4de469b5088a7f3b597574");
        const [both]=await resume(seed,shock,/^Shock /);
        const starts=rows(both.log,/^Shock .* start /).map(s=>+s.split(" ")[1]);
        assert.deepEqual(new Set(indices(both.save[0],6,128)),new Set(starts));
        assert.deepEqual(indices(both.save[0],6,4),seed===fresh?[0]:[]);
        assert(column(both.save[0],6).every(f=>!(f&26)));
        assert.equal(indices(both.save[0],6,32).some(t=>t<100),seed===fresh);
        assert(starts.some(t=>t>=100));
        if(seed===fresh) {
            assert(Math.min(...starts)>0&&new Set(starts.filter(t=>t<100)).size>16);
            assert(both.after.includes(`Shock ${starts[0]+60} slot 0 pulse `));
            for(let t=starts[0];t<=starts[0]+60;t+=15) assert(both.log.includes(`Shock ${t} slot 0 pulse `));
        } else assert(starts.every(t=>t>=100));
    }
    const rifles=await route("BATTLE",800,{input:"0 0 0 901 -\n",trace:breaks,record:true});
    const [both,restored]=await resume(rifles,breaks,/^Break /);
    assert.equal(both.save[0][1619],0);
    compare(both.log,"93132ee5777c5e9fa215e3e865f03279");
    compare(restored.log,"9d331b9a0fdc8d73bee9a4e113f14f9b");
    assert.deepEqual(new Set(indices(both.save[0],7,2)),new Set(rows(both.log,/^Break .* actor \d+ baron(com)?\.baf /).map(s=>+s.split(" ")[1])));
    const final=await route("FINAL",3240,{trace:shock,record:true});
    const samples=Object.fromEntries(final.log.split("\nTrace ").slice(1).map(s=>[parseInt(s),s]));
    for(const [actor,ys] of [[152,[3670,3820,3970,4120]],[153,[3798,3948]]]) {
        ys.forEach((y,i)=>assert.match(samples[30*(i+1)],new RegExp(`^Actor ${actor} \\d+ ${y} -23040 health 1 state 1 .* anim 2 `,"m")));
        assert.doesNotMatch(samples[30*(ys.length+1)],new RegExp(`^Actor ${actor} `,"m"));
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
await cases({orders,battle,fighter,shocks,weapons,guard});
