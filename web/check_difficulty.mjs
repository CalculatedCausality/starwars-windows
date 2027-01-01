// node web/check_difficulty.mjs PAGES recorded|rising ARCHIVE [START]
// Continue from a verified historical entrance after a broken route. Never
// count a campaign with an archive restart as a connected win.
import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {readFileSync} from "node:fs";
import {join} from "node:path";
import {loadGame,carry,routeText,column,editedSave} from "./headless.mjs";
import {levels,defeats,levelBytes,sha,carriedAssault} from "./story_checks.mjs";
import story from "./story.json" with {type:"json"};

const [pages,mode,archive,start=levels[0]]=process.argv.slice(2);
assert(levels.includes(start)&&["recorded","rising"].includes(mode));
const fixed=mode==="recorded";
const {play,world,version,manifest,asset}=loadGame(pages);
assert.equal(version,0x504d0003);
const edits={
    // Shorten the exposed pause before the jump to the health pickup.
    GARDEN:{10:"0 0 0 10 -"},
    // Guard before the courtyard, engage destroyer 54 from closer in,
    // then keep attacking through the hangar while the Queen catches up.
    QUEEN:{1:"0 0 0 1908 E",49:"0 0 0 105 B",81:"0 0 0 35 E",136:"54 1000 15 480 RC",
        139:"0 0 0 5 B",193:"0 0 0 90 B",225:"0 0 0 50 B",234:"128 310 0 330 RKCF",
        236:"10 310 0 340 RKCF",264:"0 0 0 280 EB",287:"0 0 0 30 KA",
        288:"-15660 -14000 125 180 RKA",289:"-14208 -14000 115 190 RKA",290:"28 72 0 475 VKA"},
    // Switch between advancing, retreating and jumping during the arena
    // fight. C waypoints release at the stated remaining enemy health.
    ESPA:{1:"0 0 0 2314 E",34:"0 0 0 12 -",41:"0 0 0 28 B",
        43:[[182,150,"RKC"],[182,140,"RCKS"],[182,120,"C"],[260,110,"RCKS"],
            [182,100,"RKC"],[182,95,"C"],[182,80,"RKC"],[182,65,"RKC"],
            [260,50,"RCKS"],[260,35,"RCA"],[155,20,"RKC"],[182,0,"RKC"]]
            .map(([range,hp,keys])=>`73 ${range} ${hp} 1400 ${keys}`).join("\n"),
        46:"0 0 0 1 -",100:"0 0 0 1 WRJ\n10000 -3700 150 240 RK"},
    MAUL:{1:"3417 10253 70 2400 RKFE\n100 11050 1068 500 RE"},
    BIGCITY:{11:"0 0 0 375 -",30:"0 0 0 60 -",
        31:"158 2800 0 240 RC\n156 2800 0 240 RC\n157 2800 0 240 RC\n-1536 -6016 140 270 R",
        179:"0 0 0 1 X\n0 0 0 20 -\n102 450 0 1200 RC"},
    // Fight the reinforcements before returning to cover. Stop firing
    // across Panaka's path near the last pickup: stun can kill him.
    ASSAULT:{13:"0 0 0 193 KAE",14:"0 0 0 1 KAE",30:"0 0 0 60 E",
        32:["-19584 2650 120 320 RKA","-20096 1920 110 180 R","-19584 2650 120 180 RKA",
            "0 0 0 81 -",...[148,155,156].map(id=>`${id} 2400 0 320 RC`),
            "-14600 2470 180 430 RKA","-14600 -150 150 230 RK"].join("\n"),
        ...Object.fromEntries(Array.from({length:9},(_,i)=>[33+i,"0 0 0 1 -"])),
        43:"0 0 0 286 KA",44:"-14700 2400 120 280 RK\n-17400 2470 110 250 RKA",
        49:"0 0 0 200 E",60:"0 0 0 180 KA",71:"0 0 0 1 KA",72:"0 0 0 1 KA",73:"0 0 0 1 KA",
        75:"0 0 0 1 -",76:"-11984 4620 150 245 RK",77:"-11600 3910 100 175 RK",
        78:"47 28 0 1800 VK",83:"0 0 0 16 E",85:"-10000 5680 130 220 RK\n-6963 5890 160 440 RKA",
        116:"RK",117:"RK",118:"RK",119:20,120:"0 0 0 1 -"},
    FINAL:{1:610,15:"17 1450 0 320 RC\n0 0 0 24 -",40:"28 1200 0 640 RKC",41:"27 600 0 360 RKC",
        86:"RKAF",87:"B",88:"RCB",102:"RKFB",103:1227,116:"RKFB",117:"RKFB",
        121:75,127:"B",128:"RKB",129:"RKBF",131:"RKBF",133:"RKBF",136:5,183:142}
};
const recorded={QUEEN:{139:125,269:110},ASSAULT:{43:307},FINAL:{115:53,202:636,238:740,295:1542}};
const lift={...edits.FINAL,221:"RFB",222:5,223:"RFB",224:"RB",225:"RB",226:1,227:"RB",
    230:"RJFB",232:1,234:1439,238:764,239:"RKB",295:1680};
const idle="0 0 0 1 -";
function changes(name,skill) {
    if(fixed) return recorded[name];
    if(name==="FINAL") {
        // Seven objective losses lead to skill 8 here. Change weapons
        // before the hangar and time the last platform from that fight.
        if(skill===8) return {...lift,136:8,164:"0 0 0 1 Z\n13500 512 120 320 RA",295:1685};
        // Break off earlier to heal, then re-engage before crossing back.
        return {...lift,349:"132 300 180 720 RC",355:"132 300 145 720 RC",356:idle,357:idle,
            360:"132 400 0 1400 RC"};
    }
    if(name==="ASSAULT") {
        const base=edits.ASSAULT;
        if(skill===9) return {...base,128:14,129:"167 355 200 2800 C"};
        if(skill===8) return {...base,13:71,17:idle,18:idle,19:1,30:56,43:20,119:1,128:20};
        return {...Object.fromEntries(Object.entries(base).filter(([i])=>+i>=71)),43:307,60:450,128:1};
    }
    return edits[name];
}
// One-based indices refer to the supplied route before insertions.
function replace(line,value) {
    if(value===undefined) return line;
    if(typeof value==="number") return line.replace(/\d+ (\S+)$/,value+" $1");
    return value.includes(" ")?value:line.replace(/\S+$/,value);
}
// End each probe just after the first differing waypoint, before the
// route fails. Hold all player input constant; isolate one replay rule.
async function probe(name,entry,route) {
    const tick={QUEEN:9524,ASSAULT:7103,FINAL:13355}[name];
    if(!tick) return;
    const {save}=await play([name,"--route","input","--route-frame",String(tick),
        ...entry,"--test-route-save"],{route});
    const flags=column(save[0],3);
    assert(flags.every(f=>!(f&0xf8)),"unexpected difficulty or tank rule");
    const hits=Array.from(flags.keys()).filter(i=>flags[i]&4);
    assert.deepEqual(hits,{QUEEN:[9467,9487],ASSAULT:[6278,6290],
        FINAL:[12588,12612,12624,12636,12719]}[name]);
    console.log(name,"destroyer contacts (frame indices)",hits);
    let baseline;
    for(const legacy of [false,true]) {
        const [slot]=legacy?editedSave(save,b=>{
            for(const i of hits) b[8*i+3]&=~4;
        }):save;
        // The rating is irrelevant to replay. Omit it on both sides so
        // changing a replay checksum cannot change the rating path.
        const lines=[];
        try {
            await play(["--test-load"],{save:[slot,null],trace:"TPM_BREAK_TRACE=1",readOnly:true,lines});
        } catch(e) {
            if(!legacy||!lines.includes("Could not reproduce the saved game.")) throw e;
        }
        const outcome=lines.filter(s=>/^(Break |Restored )/.test(s));
        if(legacy) assert.notDeepEqual(outcome,baseline,"no effect from destroyer rule");
        else baseline=outcome;
        console.log(legacy?"half":"full",outcome.findLast(s=>/^Break /.test(s)),
            outcome.find(s=>/^Restored /.test(s))??"different final state");
    }
}
let historical;
function entrance(name) {
    // Archive hashes predate the three release 2 scene edits.
    historical??=JSON.parse(execFileSync("git",["show","15140d4:web/story.json"],
        {cwd:new URL("../",import.meta.url),maxBuffer:4*1024*1024}));
    const record=historical.levels[name];
    const pair=["",".rating"].map(ext=>readFileSync(join(archive,"entries",name+".sav"+ext)));
    assert.equal(sha(pair[0]),record.save);
    assert.equal(sha(pair[1]),record.rating);
    const args=carry(pair);
    if(fixed) {
        // UNKNOWN_SKILL selects the original constant skill 4. The game
        // requires empty skill history for unrated runs. Keep all times.
        const history=Buffer.from(pair[1].subarray(12,120));
        history.writeUInt32LE(10,8);
        history.fill(0,64);
        args[1]="--rating="+history.toString("hex");
    }
    return args;
}
const cues=lines=>lines.filter(s=>/^(Music|Speech) /.test(s));
function garden(views,skill,original) {
    const map=levelBytes(world,"GARDEN"),count=map.readUInt32LE(332);
    const thresholds=Array.from({length:count},(_,i)=>map[map.readUInt32LE(map.readUInt32LE(336)+4*i)+25]);
    const data=Buffer.concat(manifest["refs/game.tpr"][0].map(asset));
    let offset=12;
    while(offset<data.length&&data.toString("ascii",offset,offset+4)!=="PHIT")
        offset+=8+data.readUInt32LE(offset+4);
    assert.equal(data.readUInt32LE(offset+4),21*48);
    const hit=(i,s)=>data.readInt32LE(offset+8+48*i+4*s);
    if(original) console.log("Ally PHIT 41–61 (4:9)",Array.from({length:21},(_,i)=>`${hit(i,4)}:${hit(i,9)}`).join(" "));
    const damage=Array.from({length:21},(_,i)=>hit(i,skill));
    const losses=[];
    for(let i=1;i<views.length;i++) {
        const loss=views[i-1][9]-views[i][9];
        if(loss>0) {
            // A lethal hit is clipped to remaining health.
            assert(damage.some(d=>Math.min(d,+views[i-1][9])===loss),`Unexplained loss ${loss}`);
            losses.push([+views[i][1],loss]);
        }
    }
    console.log("GARDEN",count,"spawns; newly eligible at 5–7:",
        thresholds.filter(t=>t>4&&t<=7).length,"losses",JSON.stringify(losses));
    if(original&&skill===7) {
        // At most one hit between each of these recorded waypoints. Use
        // both columns of the same profile, not two independent lookups.
        const prior=story.levels.GARDEN.log.filter(s=>/^Route \d/.test(s));
        const hp=row=>Number(row.split(" hp ")[1].split(" ")[0]);
        for(const [tick,loss] of losses) {
            const i=prior.findLastIndex(s=>Number(s.split(" ")[3])<tick);
            const old=hp(prior[i])-hp(prior[i+1]);
            const remaining=Number(views.find(v=>+v[1]===tick-1)[9]);
            assert(damage.some((d,j)=>hit(j,4)===old&&Math.min(d,remaining)===loss),
                `GARDEN ${tick}: no profile for ${old} -> ${loss}`);
        }
    }
}
async function mission(name,entry,loads=0) {
    const record=story.levels[name],index=levels.indexOf(name);
    // Objective losses leave player deaths at zero, so a win raises skill again.
    const skill=fixed?4:loads?(loads===7?7:8)+Number(name==="FINAL"):Math.min(9,4+index);
    if(!entry) {
        console.log("Archive restart",name);
        entry=entrance(name);
    }
    const text=routeText(name);
    assert.equal(sha(text),record.route);
    const digest=sha(levelBytes(world,name));
    assert.equal(digest,record.level,`${name} map differs from the reviewed campaign`);
    const route=name==="ASSAULT"?carriedAssault(Buffer.from(text)).toString():text;
    if(name==="ASSAULT") assert.equal(sha(route),record.adjusted);
    const args=[name,"--route","input",...entry,"--test-transition"];
    // Only the paired comparison uses the archived carry. The adjusted
    // ASSAULT leaves different health for the connected FINAL.
    if(fixed&&recorded[name]) await probe(name,entrance(name),route);
    if(defeats[name]) args.push("--require-defeat",...defeats[name].slice(0,3).map(String));
    const edit=changes(name,skill);
    for(const patch of edit?[{},edit]:[{}]) {
        const lines=[],input=route.trim().split(/\r?\n/).map((s,i)=>replace(s,patch[i+1]));
        const state={name,lines,route:input.join("\n").split("\n").map((s,i)=>
            s+(!fixed&&name==="ASSAULT"?"TGI":"I")).join("\n")+"\n"};
        let failure;
        try {await play(args,state);} catch(e) {failure=e;}
        const win=lines.findIndex(s=>s.startsWith("Route won "));
        const views=lines.filter(s=>s.startsWith("View ")).map(s=>s.split(" "));
        const end=views.find(v=>v[9]==="0")??views.at(-1);
        if(name==="GARDEN") garden(views,skill,!Object.keys(patch).length);
        const rating=lines.find(s=>s.startsWith("Rating entry "));
        assert.equal(rating,`Rating entry ${index}: skill ${fixed?10:skill} deaths 0 loads ${loads}`);
        console.log(name,skill,rating,Object.keys(patch).length?"adjusted":"original");
        if(failure||win<0) {
            if(failure&&!/exit 1:/.test(failure.message)) throw failure;
            console.log("Failed",end?.slice(0,10).join(" "),lines.at(-1),failure?.message.slice(0,100));
            console.log("HP",views.filter((v,i)=>!i||v[9]!==views[i-1][9]).slice(-6).map(v=>v[1]+":"+v[9]));
            console.log("Last escort sample",lines.findLast(s=>s.startsWith("Escort ")));
            if(!fixed&&name==="ASSAULT")
                console.log("Panaka",lines.filter(s=>s.startsWith("Actor 47 ")).slice(-5));
            const old=cues(record.log),now=cues(lines);
            console.log("Cues",now.length,"of",old.length);
            if(fixed) for(const [i,s] of now.entries()) if(s!==old[i]) console.log(i,old[i],"->",s);
            const points=record.log.filter(s=>/^Route \d/.test(s));
            const actual=lines.filter(s=>/^Route \d/.test(s)).map(s=>s.replace(
                !fixed&&name==="ASSAULT"?/(?:TG)?I$/:/I$/,""));
            const change=actual.findIndex((s,i)=>s!==points[i]);
            if(change>=0) console.log("First changed waypoint",points[change],"->",actual[change]);
            continue;
        }
        assert(lines.includes(index===levels.length-1?"Campaign ending returned to title":
            "Campaign transition, save and replay passed"));
        if(index<levels.length-1) assert.equal(state.save[0].readUInt32LE(0),version);
        const before=cues(record.log),after=cues(lines.slice(0,win));
        const differences=[];
        for(let i=0;i<Math.max(before.length,after.length);i++)
            if(before[i]!==after[i]) differences.push([i,before[i],after[i]]);
        console.log(lines[win],after.length,"cues",differences.length,differences.slice(0,2));
        if(fixed) {
            const [tick,hp]={QUEEN:[19127,5],ASSAULT:[18034,69],FINAL:[28677,10]}[name]??[record.tick,record.health];
            assert.equal(lines[win],`Route won ${name} at tick ${tick} health ${hp}`);
            if(!edit) assert.deepEqual(differences,[]);
        }
        if(!fixed&&name==="ASSAULT") {
            const panaka=lines.findLast(s=>s.startsWith("Actor 47 "));
            console.log("Last Panaka sample",panaka);
            assert(+panaka.split(" ")[6]>0);
        }
        if(index===levels.length-1) {
            if(!fixed) assert(lines.some(s=>s.startsWith(`Campaign rating ${Math.min(9,skill+1)-Number(loads>5)} seconds `)));
            return [];
        }
        return carry(state.save);
    }
    process.exitCode=1;
    return null;
}
async function losePanaka(entry,attempt) {
    // Resume before the objective fails. The route runner itself exits on
    // failure, so use live play for the loss menu and its Restart command.
    const input=carriedAssault(Buffer.from(routeText("ASSAULT"))).toString().split("\n");
    if(attempt>3) input[12]="0 0 0 3000 B";
    const tick=attempt<=3?4080:2800;
    const {save}=await play(["ASSAULT","--route","input",...entry,"--route-frame",String(tick),
        "--test-route-save"],{route:input.join("\n")});
    let down=false,confirmed=false,next;
    const {log}=await play(["--load"],{save,readOnly:true,launch:args=>{next=args;},input(c,f) {
        const menu=c.controls;
        if(menu?.mode!=="choices"||confirmed) return;
        assert.equal(f.outcome,10,"Panaka lost");
        if(!down) {
            assert.equal(menu.row,0);
            c.inputs.push([256,40,0],[257,40,0]);
            down=true;
        } else if(menu.row===1) {
            assert.equal(menu.rows[1].label,"Restart Level");
            c.inputs.push([256,13,0],[257,13,0]);
            confirmed=true;
        }
    }});
    assert(confirmed&&log.includes(`Restored ${tick} ticks:`));
    assert.deepEqual(next.slice(0,3),["ASSAULT","--original",entry[0]]);
    assert.match(next[3],/^--rating=[0-9a-f]{216}$/i);
    const history=Buffer.from(next[3].slice(9),"hex");
    assert.equal(history.readUInt16LE(6),attempt);
    assert.equal(history.readUInt32LE(12),0);
    assert.equal(history.readUInt32LE(16),attempt);
    const skill=history.readUInt32LE(8);
    assert.equal(skill,attempt<3?9:attempt<7?8:7);
    console.log("Panaka lost",attempt,"restart skill",skill);
    return next.slice(2);
}
let entry=fixed?["--rating="+Buffer.alloc(108).fill(10,8,9).toString("hex")]:[];
if(start!==levels[0]) {entry=null;process.exitCode=1;}
for(const name of levels.slice(levels.indexOf(start))) {
    if(!fixed&&entry&&name==="ASSAULT") {
        let retry=entry;
        for(let attempt=1;attempt<=7;attempt++) {
            retry=await losePanaka(retry,attempt);
            if(attempt!==3&&attempt!==7) continue;
            const next=await mission(name,retry,attempt);
            if(next) await mission("FINAL",next,attempt);
        }
    }
    entry=await mission(name,entry);
}
