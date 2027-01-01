import assert from "node:assert/strict";
import {cases,scenarios,rows,routeText,column,editedSave} from "./headless.mjs";
import {levelBytes,sha} from "./story_checks.mjs";
import story from "./story.json" with {type:"json"};

const {world,route,replay,edited}=scenarios(process.argv[2]);
const lines=name=>routeText(name).trim().split(/\r?\n/);
const text=a=>a.join("\n")+"\n";
const speech=log=>rows(log,/^Speech \d+: [1-9]\d* frames/).map(s=>parseInt(s.slice(7)));
async function dialogue() {
    const l=lines("ESPA"),intro=l.slice(0,l.indexOf("5243 -4256 100 190 RE")+4);
    const trace="TPM_DIALOG_TRACE=1",spoken=/^(Dialogue|Speech) /;
    const lvl=levelBytes(world,"ESPA"),clip=i=>lvl.readUInt16LE(lvl.readUInt32LE(12)+4*i);
    const label=i=>`${i}:${clip(i)}`;
    const swap=edited("ESPA",b=>{
        const first=b.readUInt32LE(b.readUInt32LE(36)+4*33)+12;
        for(const [step,old,next] of [[259,28,30],[262,30,28]]) {
            const at=first+4*step;
            assert.deepEqual([b[at],b[at+1]&127,b.readUInt16LE(at+2)],[3,57,old]);
            b.writeUInt16LE(next,at+2);
        }
    });
    async function play(input,n,edit,check=false) {
        const r=await route("ESPA",n,{input:text([...input,"0 0 0 18000 -"]),trace,record:!edit,
            edit,args:edit?["--original","--play-edited"]:[]});
        if(check) {
            const restored=await replay(r.save,trace);
            assert.doesNotMatch(restored.log,/^Route \d+ tick /m);
            assert.deepEqual(rows(restored.prefix,spoken),rows(r.log,spoken));
        }
        return r.log;
    }
    // The first branch doubles as the approach probe. Keep both observed
    // ticks pinned so a shifted greeting cannot silently move the inputs.
    let prefix=intro,tick=15129,log;
    for(const [q,options,results,edit] of [[227,[28,30,29],[229,231,245]],[231,[32,33,34],[233,230,232]],
        [227,[30,28,29],[229,231],swap]]) {
        const ready=i=>`prompt ${label(q)} ready 1 at ${i} chosen -1 taken 0 replies ${options.map(label).join(" ")}`;
        const when=q===227?15601:Math.max(tick,+log.match(new RegExp(`Dialogue (\\d+) ${ready(0)}`))[1])+5;
        const confirm=when+6;
        let coil;
        for(const [i,result] of results.entries()) {
            const a=[...edit?intro:prefix,`0 0 0 ${when-(edit?15129:tick)} -`,`0 0 0 3 ${"-DU"[i]}`,"0 0 0 3 -"];
            if(q===231&&i===1) assert(rows(await play(a,confirm,null,true),spoken).at(-1).includes(ready(i)));
            a.push(`0 0 0 1 ${i===2?"N":"O"}`);
            const s=await play(a,confirm+600,edit,q===231);
            if(q===227) assert(s.includes(`Route ${intro.length+1} tick 15129 `)&&s.includes(`Dialogue 15596 ${ready(0)}`));
            assert(s.includes(ready(i)),ready(i));
            assert.match(s,new RegExp(`Dialogue ${confirm+1} prompt ${label(q)} ready \\d at ${i} chosen ${i} taken [01] replies `));
            assert((" "+speech(s).join(" ")+" ").includes(" "+[q,options[i],result].map(clip).join(" ")+" "));
            if([229,230,231].includes(result)) assert(s.includes(`prompt ${label(result)} `));
            else assert.match(s.split(`Dialogue ${confirm+1} `).at(-1),/^Dialogue \d+ ended$/m);
            if(result===231) coil=[a,confirm+1,s];
        }
        if(q===227&&!edit) [prefix,tick,log]=coil;
    }
}
async function dispenser() {
    // The original straight approach now stalls in the opening conversation.
    const input=text([...lines("FEDSHIP").slice(0,2),...lines("FEDSHIP-health").slice(2)]);
    const {log}=await route("FEDSHIP",1800,{input});
    const views=rows(log,/^View /).map(s=>s.split(" ").map(Number)).filter(v=>v[2]>=11);
    assert.equal(views[0][2],11);
    assert.equal(views.at(-1)[1],1800);
    const cameras=[];
    let press,heal,prev;
    for(const v of views) {
        const [,t,,x,y,z,h,button,on,hp,cam,ex,ey,ez,yaw,pitch]=v;
        if(cameras.at(-1)!==cam) cameras.push(cam);
        if(cam===4&&button===5&&on) press??=t;
        if(cam===4&&t>press&&prev[9]>0&&prev[9]<hp&&hp===100) heal=t;
        assert(Math.cos(yaw+h*Math.PI/2048)>Math.cos(Math.PI/12));
        if(prev) assert(t===prev[1]+1&&Math.cos(yaw-prev[14])>=Math.cos(Math.PI/18)&&
            Math.abs(pitch-prev[15])<=Math.PI/18,"camera discontinuity");
        const forward=(x-ex)*Math.sin(yaw)+(y-ey)*Math.cos(yaw);
        const right=(x-ex)*Math.cos(yaw)-(y-ey)*Math.sin(yaw);
        for(const height of [0,125,200]) {
            const dz=z+height-ez,depth=forward*Math.cos(pitch)+dz*Math.sin(pitch);
            assert(depth>4&&depth<60000&&1.2*Math.abs(right)<depth&&1.6*Math.abs(dz*Math.cos(pitch)-forward*Math.sin(pitch))<depth);
        }
        prev=v;
    }
    assert.deepEqual(cameras,[0,4,0]);
    assert(heal>press);
}
async function items() {
    const l=lines("BIGCITY"),i=l.indexOf("10000 -14080 100 190 R");
    assert.equal(l[i-1],"0 0 0 130 E");
    const way=["9450 -14100 115 230 RT","9450 -12500 135 230 RT"];
    l.splice(i,0,...way,"9062 -12019 130 180 RT","0 0 0 1 T",...way.reverse());
    for(let j=i-2,end=l.indexOf("0 0 0 440 E",i);j<=end;j++) for(const k of "TG") if(!l[j].includes(k)) l[j]+=k;
    const input=text(l).replace("0 0 0 280 -","0 0 0 284 -").replace("9165 -20864 250","9165 -20864 350");
    const trace="TPM_ITEM_TRACE=1",inventory=/^Inventory /;
    const {log}=await route("BIGCITY",0,{input,trace});
    assert.doesNotMatch(log,/back to the checkpoint|modding\/built\//);
    const win=+log.match(/^Route won BIGCITY at tick (\d+) health [1-9]/m)[1];
    const events=rows(log,inventory),timeline=events.map(s=>{
        const [,t,flags]=s.match(/^Inventory (\d+) player \d+ flags((?: \d+)*)$/);
        return {t:+t,held:new Set(flags.trim().split(" ").map(Number))};
    });
    assert(timeline[0].t<=1&&timeline.every(({t},i)=>!i||t>=timeline[i-1].t));
    const [ticket,used,white,opened,red,lift]=[57,80,84].flatMap(id=>{
        const changes=timeline.filter(({held},i)=>held.has(id)!==!!timeline[i-1]?.held.has(id));
        assert(changes.length===2&&changes[0].t>timeline[0].t,`pickup and removal ${id}`);
        return changes.map(e=>e.t);
    });
    let denied,granted;
    for(const block of log.split("\nTrace ").slice(1)) {
        const header=block.split("\n",1)[0],t=parseInt(header),doors=[5,68].filter(n=>header.includes(` ${n}:`));
        if(/^Actor 87 .* label 1 /m.test(block)) {assert(t<white&&!doors.length);denied??=t;}
        if(denied&&doors.length) {assert(t>=opened);if(doors.length===2) granted??=t;}
    }
    assert(ticket<used&&used<denied&&denied<white&&white<=15600&&15600<opened&&opened<=granted&&granted<red&&red<lift&&lift<win,JSON.stringify({ticket,used,white,opened,red,lift,denied,granted,win}));
    const saved=await route("BIGCITY",15600,{input,trace,record:true});
    const expected=events.filter((s,i)=>timeline[i].t<=15600);
    for(const s of [saved.log,(await replay(saved.save,trace)).prefix]) assert.deepEqual(rows(s,inventory),expected);
}
function sequence(values,...steps) {
    let i=0;
    for(const v of values) if(v===steps[i]) i++;
    assert.equal(i,steps.length,`animation order ${steps}`);
}
async function spiders() {
    const trace=["TPM_SPIDER_TRACE=1","TPM_BREAK_TRACE=1"],events=/^(Spider|Speech|Break) /;
    for(const [name,id,script,turn,weapon,first,last] of [["FEDSHIP",131,56,4,2,7701,8060],["GARDEN",193,70,5,0,681,1040]]) {
        const l=lines(name),ship=id===131;
        // Protect the entire original launch and wreck scripts, including
        // linked actors that are outside the player's patrol route.
        assert.equal(sha(levelBytes(world,name)),story.levels[name].level);
        const data=levelBytes(world,name),ptr=(table,i)=>data.readUInt32LE(data.readUInt32LE(table*4)+4*i);
        const links=[];
        for(let i=0;i<data.readUInt32LE(332);i++) {
            const at=ptr(84,i),model=ptr(7,data[at+65]);
            if(data.toString("ascii",model,model+7)==="drdfitr") links.push([i,data[at+64]]);
        }
        assert.deepEqual(links,ship?[[32,25],[33,26],[34,27],...[64,65,81,82,101,102].map(i=>[i,31])]:[[151,55]]);
        if(!ship) assert.deepEqual([32,33,36].map(i=>data[ptr(84,151)+i]).concat(data[ptr(84,152)+64]),[15,16,152,56]);
        if(ship) {
            l[63]="0 0 0 12 E";l.splice(66,2,"0 0 0 1 A","0 0 0 10 S");
            l[73]="2044 7296 91 110 RE";l[75]="2176 6528 90 160 RKA";
            for(let i=70;i<78;i++) l[i]+="TG";
            l.splice(96,0,"131 1010 0 300 RCT","0 0 0 45 -");
        } else l.splice(7,0,"-8640 -6910 120 200 RK","193 307 0 360 RCT","0 0 0 42 -");
        const input=text(l),args=["--original","--require-defeat",id,script,3];
        const {log}=await route(name,0,{input,trace,args});
        assert.deepEqual(speech(log),ship?[27,540,28,541,29,542,543,1429,1425,2276,516,2276,2275,2273,2271,226,2271,533,533,534]:[545,546,1261,547,1260]);
        assert.deepEqual(rows(log,/^Spider post /),[`Spider post ${id} script ${script} model drdfitr.baf`]);
        if(ship) for(const actor of [32,33,34]) {
            const a=rows(log,new RegExp(`^Actor ${actor} `)).map(s=>s.split(" ").map(Number));
            assert(a[0][3]>5000&&a.at(-1)[3]<0&&a.every(r=>r[6]===100));
            sequence(a.map(r=>r[14]),0,1,3,6,7);
        }
        const poses=rows(log,/^Spider \d+ /).map(s=>s.match(/-?\d+/g).map(Number));
        const a=poses[0],b=poses.at(-1),wake=a[0],kill=poses.find(r=>r[7]===3)[0];
        assert(poses.every((r,i)=>r[0]===wake+i&&r[1]===id)&&poses.some(r=>r[6]>0&&r[6]<12));
        assert(a[6]===12&&b[6]<=0&&b[3]>a[3]&&a[5]!==b[5]&&b[12]>0&&b[12]<a[12]);
        assert(a[8]===1&&b[7]===3);
        sequence(poses.map(r=>r[8]),1,3,turn,8,2);
        const bolts=rows(log,/^Spider bolt /);
        assert(+bolts[0].split(" ")[2]>=poses.find(r=>r[8]===8)[0]+8);
        assert(bolts.every(s=>s.includes("kind 13 side 2")&&+s.split(" ")[2]>wake&&+s.split(" ")[2]<kill));
        assert([...log.matchAll(new RegExp(`^Trace (\\d+) .*\\nWeapon ${weapon} ammo `,"gm"))].some(m=>+m[1]>wake&&+m[1]<kill));
        assert(log.includes(`Defeated actor ${id} script ${script} label 3: health 12 at tick ${wake} to ${b[6]} at tick ${kill}`));
        assert.equal(rows(log,new RegExp(`^Break \\d+ actor ${id} `)).length,1);
        assert(log.includes(`Break ${b[0]} actor ${id} drdfitr.baf parts 17 `)&&
            log.includes(` from ${b[0]} flat 0/17 moving 1 `)&&log.includes(` from ${b[0]} flat 17/17 moving 0 `));
        assert(first<wake&&kill<b[0]&&b[0]<last&&last<+log.match(new RegExp(`Route won ${name} at tick (\\d+) health [1-9]`))[1]);
        const tick=wake+56,live=await route(name,tick,{input,trace,record:true});
        const activation=([b])=>[...column(b,6)].flatMap((f,i)=>f&2?[i+1]:[]);
        assert.deepEqual(activation(live.save),[wake]);
        const old=editedSave(live.save,(f,h)=>{f[8*wake-2]&=~2;h.writeInt32LE(h.readInt32LE(36)-1,36);});
        for(const slot of [live.save,old]) {
            const more=await replay(slot,trace,true),at=slot===old?tick+1:wake;
            if(slot!==old) assert.deepEqual(rows(more.prefix,events),rows(live.log,events));
            assert.deepEqual(activation(more.save),[at]);
            assert.equal(+more.log.match(/^Spider (\d+) /m)[1],at);
            assert(more.save[0].subarray(52,1619).equals(slot[0].subarray(52,1619)));
            assert(more.save[0].subarray(1620,slot[0].length-4).equals(slot[0].subarray(1620,-4)));
            assert.deepEqual(rows((await replay(more.save,trace)).prefix,events),rows(more.log,events));
        }
        const other=await route(name,ship?1600:860,{input,trace,args:["--original","--play-edited"],edit:edited(name,()=>{}),save:live.save,readOnly:true});
        assert.doesNotMatch(other.log,/^Spider /m);
    }
}
await cases({dialogue,dispenser,items,spiders});
