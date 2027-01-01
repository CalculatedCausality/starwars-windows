// node web/check_play.mjs PAGES [failure|menu|rating|scene|gate]
import {readFileSync} from "node:fs";
import {loadGame,slot,cases,shippedWasm,referenceWasm} from "./headless.mjs";
import {sha,fingerprint,levelBytes,verifySave} from "./story_checks.mjs";

const {play,world,hashes,version,expect:assert}=loadGame(process.argv[2]);
const route=name=>readFileSync(new URL(`../native/routes/${name}.txt`,import.meta.url));
const trace="TPM_DIALOG_TRACE=1", load=["--test-load"];
const words=(...values)=>Buffer.from(new Uint32Array(values).buffer);
function replay(bytes,edit) {
    const b=Buffer.from(bytes);
    edit(b);
    b.writeUInt32LE((fingerprint(b.subarray(0,1612))^fingerprint(b.subarray(1612,-4)))>>>0,b.length-4);
    return b;
}
const damaged=([b,r])=>[replay(b,x=>x[24]^=1),r];
function entrance(hp,force) {
    const data=Buffer.alloc(1560);
    data[0]=1;
    for(let i=0;i<4;i++) words(hp+(force===50?i:0),force,0,1).copy(data,4+i*76);
    if(force===50) data[1557]=0x52;
    return "--carry="+data.toString("hex");
}
async function read(args,save,options={}) {
    return (await play(args,{save,readOnly:true,...options})).log;
}

// SHA-256 of the eight EU labels at SLES_020.34 table 0x68844, indices 22..29.
const labels=[
    "28b756eee3712cd7343bd82aa5045c527803ff48168b6176d04cc0ef98b1da75",
    "a2e0f9a81fd3cafd2a6955a3ea2678ad21d3b5fb794d2cc49d82f027b745cdcc",
    "94f2639af105ed3307d6ba67a5232b1b2b4fff9607311ce71def6a722924be03",
    "2721da6faaf0c0bf54bc0156a49d01f1f24e2034f079069e5d50e432920716e8",
    "89418111c91a5ec06959bfeb3a3b0af6c47312816c5b86c9bde332de9a00ac13",
    "766db2a822acd8efbf6a38438eb6aa8305cbb26e7ad3fd73e732102f0b3207a1",
    "6786d085b57095be2b8e3412d0282cb9217437a9d61b75798d46119a9cade8b9",
    "62e6e273f5c8723986626c808b0fd6eaf2cec615024c4da2dde7300893b675d5"
];
async function lose(level,why,save,extra=[],allowChildFailure=false) {
    const log=await read([level,"--test-failure",String(why),...extra],save,{allowChildFailure});
    const row=log.match(/^Failure menu: outcome (\d+) tick (\d+) reason((?: 00[\da-f]{2})*)$/m);
    assert.equal(Number(row?.[1]),why);
    // viewer.c drives forward for the first 55 save-test ticks. GARDEN
    // takes input on tick 4; the opening walk reaches its mark one tick
    // sooner than an idle start, including on b0647d5.
    const minimum={FEDSHIP:895,GARDEN:622}[level];
    const start=minimum?Number(log.match(/^Opening released: (\d+)$/m)?.[1]):31;
    if(minimum) assert(start>=minimum && start<1500,`${level} opening still owns input`);
    if(level==="GARDEN") assert.equal(start,622);
    if(why===5) assert(+row[2]>start && !row[3]);
    else {
        assert.equal(+row[2],start);
        assert.equal(sha(Buffer.from(row[3].trim().split(" ").map(s=>parseInt(s,16)))),labels[why-6]);
    }
    if(!level.startsWith("BATTLE")) assert.match(log,/Live failure: neutral frames, rating and entrance preserved/);
    return log;
}
async function failure() {
    for(const [level,label] of [["BATTLE1024","Massive (1,024)"],["BATTLE2048","Maximum (2,048)"]]) {
        const log=await lose(level,5);
        assert(log.includes(`Restart point: Gungan battle: ${label}`) && log.includes(`Campaign child passed: ${level} --capture`));
    }
    const old=[shippedWasm,referenceWasm].includes(hashes["game.wasm"]);
    if(old) console.warn("Reference predates delayed failure hook. Checking SWAMP and cross-level load from GUNGA.");
    const death=old?"SWAMP":"GARDEN",source=old?"GUNGA":"FEDSHIP";
    assert((await lose(death,5)).includes(`Campaign child passed: ${death} --capture`));
    for(let why=6;why<=13;why++) assert.match(await lose(old?"SWAMP":source,why),/Fresh FEDSHIP title and first tick passed/);
    const carry=entrance(73,50);
    const {save}=await play(["SWAMP","--test-menu",carry]);
    assert.equal(save[0].subarray(52,1612).toString("hex"),carry.slice(8));
    assert.match(await lose("SWAMP",12,save,[carry]),/Restart matched saved campaign entry/);
    assert.match(await lose(source,12,save),/Menu received replay confirmation/);
    assert.match(await lose(source,12,damaged(save),[],true),/Failed load: failure menu still available/);
}
async function menu() {
    const {save}=await play(["CANYON","--test-menu"]);
    assert.equal(save[0].length,2416);
    assert.deepEqual(save[0].subarray(0,20),words(version,3,0,2,100));
    const args=["CANYON","--test-menu-load"],bad=damaged(save);
    assert.match(await read(args,save),/Menu received replay confirmation/);
    assert.match(await read(load,bad,{code:1}),/Could not reproduce/);
    assert.match(await read(args,bad,{allowChildFailure:true}),/Failed load: paused game resumed/);
}
async function rating() {
    const one=["FEDSHIP","--route","idle","--route-frame","1","--test-route-save"],idle="0 0 0 10 -\n";
    const {save}=await play(one,{route:idle});
    const [first,score]=save;
    assert.equal(first.length,1624);
    assert.deepEqual(score.subarray(12,120),words(0,0,4,...Array(24).fill(0)));
    assert.match(await read(load,save),/Rating entry 0: skill 4 deaths 0 loads 1/);
    assert.match(await read(one,save,{route:idle,code:1,setup:fs=>fs.mkdir(slot+".tmp")}),/Failed line .*saveGame/);
    const recovered=await play(["FEDSHIP","--test-menu"],{save,setup(fs){
        for(const ext of [".tmp",".rating.tmp"]) fs.writeFile(slot+ext,"partial");
    },inspect(fs){for(const ext of [".tmp",".rating.tmp"]) assert(!fs.analyzePath(slot+ext).exists);}});
    assert.match(recovered.log,/Competing save refused before writing/);
    assert.match(await read(load,recovered.save),/Restored 100 ticks:/);
    const blocked=await play(one,{save,route:idle,setup:fs=>fs.mkdir(slot+".rating.tmp")});
    assert.match(blocked.log,/Campaign rating not saved/);
    assert.deepEqual(blocked.save[1],score);
    assert.notEqual(blocked.save[0][1619],first[1619]);
    const fallback=async pair=>{
        const log=await read(load,pair);
        assert.match(log,/Restored 1 ticks:/);
        assert.match(log,/Rating entry 0: skill 10 deaths 0 loads 1/);
    };
    await fallback(blocked.save);
    const broken=Buffer.from(score);
    broken[40]^=1;
    for(const bad of [null,broken,score.subarray(1),Buffer.concat([score,Buffer.of(0)])]) await fallback([first,bad]);
    for(const [offset,value] of [[8,0],[16,1],[20,9],[32,100]]) {
        const b=Buffer.from(score);
        b.writeUInt32LE(value,offset);
        b.writeUInt32LE(fingerprint(b.subarray(0,120)),120);
        await fallback([first,b]);
    }
    const untagged=replay(first,b=>b[1619]=0);
    await fallback([untagged,score]);
    const header=Buffer.from(first.subarray(0,52)),frames=untagged.subarray(1612,-4);
    header[0]=1;
    await fallback([Buffer.concat([header,frames,words(fingerprint(header)^fingerprint(frames))]),score]);

    const zeros=Array(10).fill(0);
    const history=words(0,1,5,0,6,298,...zeros,4,...zeros);
    const option="--rating="+history.toString("hex"),extra=[entrance(81,100),option];
    const start=["SWAMP","--test-menu",...extra],pair=(await play(start)).save;
    assert.deepEqual(pair[1].subarray(12,120),history);
    const loaded=await read(load,pair);
    assert.match(loaded,/Restart matched saved campaign entry/);
    assert.equal(loaded.match(/Rating entry 1: skill 5 deaths 0 loads 7/g)?.length,2);
    assert.match(await lose("SWAMP",5,pair,extra),/Rating entry 1: skill 5 deaths 1 loads 6/);
    assert.equal((await lose("SWAMP",12,pair,extra)).match(/Rating entry 1: skill 5 deaths 0 loads 6/g)?.length,2);
    assert.deepEqual((await play(["SWAMP","--test-menu"])).save[1].subarray(12,120),words(1,1,10,...Array(24).fill(0)));
    for(const [args,reason] of [[["FEDSHIP","--test-menu"],"rating.next"],[["SWAMP","--test-load"],"!history"],
        [["BATTLE","--test-menu"],"campaignMap"],[["--title","--test-cinema"],"!history"],
        [["SWAMP","--test-menu"],"initialCarry.level"],[start,"!history"]])
        assert((await read([...args,option],pair,{code:1})).split("Failed line ")[1]?.includes(reason),reason);
    const end=["--credits","--test-cinema"];
    for(const [loads,rank,skill=9,first=0,deaths=0] of [[5,9],[6,8],[15,8],[16,7],[40,7],[41,6],[80,6],[81,5],
        [100,5],[101,4],[0,-1,10,9],[1,-1,10],[101,0,4,0,1]]) {
        const times=[299,439,565,73,802,660,541,89,932,672,934].fill(0,0,first);
        const ranks=times.map((_,i)=>skill===10?0:Math.min(4+i,skill));
        const data=words(first,11,skill,deaths,loads,...times,...ranks);
        const log=await read([...end,"--rating="+data.toString("hex")]);
        assert(log.includes(`Campaign rating ${rank} seconds ${times.reduce((a,b)=>a+b)}`));
        assert.match(log,/Credits returned to a fresh FEDSHIP title/);
    }
    const partial=history.toString("hex");
    for(const value of ["",partial,partial.slice(2),partial+"00","z".repeat(216),"ff".repeat(108),
        ...[[0,11,11],[11,11,10]].map(a=>words(...a,...Array(24).fill(0)).toString("hex"))])
        assert.match(await read([...end,"--rating="+value],undefined,{code:1}),/Failed line .*?(decodeState|validRating)/);
}

function samples(log,key,n) {
    const rows=log.split("\n").filter(s=>s.startsWith(key+" ")).map(s=>s.split(" ").map(Number));
    assert.equal(rows.length,n,key);
    rows.forEach((row,i)=>assert.equal(row[1],i+1,key));
    return rows;
}
function ownership(log,legacy=false) {
    assert.match(log,/Speech 543:/);
    return samples(log,"TalkInput",930).map(row=>{
        const [,t,,owner,,priority,,on,asks,text,,,,mode,,camera,,taken]=row;
        const active=t>=2 && t<896;
        assert.deepEqual([owner,priority,taken],[active?4:0,active?5:0,+(active&&!legacy)],`ownership ${t}`);
        if(t>=640 && active) assert.deepEqual([mode,asks,camera],[1,0,t<698?9:10]);
        if(t>=896) assert.equal(camera,-1);
        const wanted={700:[1,49],830:legacy?[1,71]:[0,49],837:[1,71],895:legacy?[1,67]:[0,71]}[t];
        if(wanted) assert.deepEqual([on,text],wanted);
        return row;
    });
}
async function scene() {
    // b0647d5: all camera, ownership and speech samples, and the entire
    // save except the version word and its dependent checksum.
    for(const [walk,last,view,payload] of [
        [false,623,"5f8088e5142a5970bfe9ad55b64626e941e49380f88dd3b8ce77206eb7b2316a","da530b73f9707a1270d659b1913cf734e56a6a1fc6ca284a02d09e5b84b22036"],
        [true,622,"66309d85c77f934601b0c0f7688ab395151d85555eed25f57b200b1f08bc3229","169b945a44d8cf06f4d3803d5b59083a767d980921f9f60f1e013918863a948f"]
    ]) {
        const route=(walk?"0 0 0 55 WI\n":"")+"0 0 0 701 I\n";
        const {log,save}=await play(["GARDEN","--route","input","--route-frame","700","--test-route-save"],{route,trace});
        const input=samples(log,"TalkInput",700);
        assert.equal(input.findLast(row=>row[3]===4)[1],last);
        assert.equal(sha(log.split("\n").filter(s=>/^(View|TalkInput|Speech) /.test(s)).join("\n")),view);
        assert.equal(sha(save[0].subarray(4,-4)),payload);
    }
    const args=["FEDSHIP","--route","input","--route-frame","930","--original"];
    const idle=await read(args,undefined,{trace,route:"0 0 0 931 I\n"});
    const {log,save}=await play([...args,"--test-route-save"],{trace,route:"0 0 0 2 I\n0 0 0 929 WRI\n"});
    ownership(idle);
    const a=samples(idle,"View",930),b=samples(log,"View",930);
    for(let i=0;i<895;i++) {
        assert.deepEqual(a[i].slice(3),b[i].slice(3));
        if(i>=639) assert.deepEqual(b[i].slice(3,6),[-1215,6226,-22016]);
    }
    assert.deepEqual(a[895].slice(3,6),[-1215,6226,-22016]);
    assert.deepEqual(b[895].slice(3,6),[-1215,6231,-22016]);
    assert.deepEqual(b.slice(-4).map(row=>row.slice(3,6)),[7054,7083,7112,7141].map(y=>[-1241,y,-22016]));
    assert.doesNotMatch(log,/PLAYER_ACT arrived/);
    const old=replay(save[0],buf=>{
        [-1241,8244,-22016].forEach((v,i)=>buf.writeInt16LE(v,24+2*i));
        buf.writeInt32LE(12,36);
        for(let t=1,p=1612;t<=930;t++,p+=8) {
            assert.equal(buf.readUIntLE(p,3),t<=2?0:0x100100);
            assert.equal(buf[p+6]&28,t>=2&&t<896?16:0);
            buf[p+6]&=~16;
            if(t>=825) buf[p+6]=(buf[p+6]&~32)|(t<855||t>=890?32:0);
        }
    });
    const restored=await read(load,save,{trace}),legacy=await read(load,[old,save[1]],{trace});
    assert.deepEqual(ownership(restored),ownership(log));
    ownership(legacy,true);
    assert.match(restored,/Restored 930 ticks: -1241,7141,-22016 health 100 actors 5/);
    assert.match(legacy,/Restored 930 ticks: -1241,8244,-22016 health 100 actors 12/);
    assert.equal(legacy.match(/^Weapon .*/m)[0].split(" ")[10],"0");
}
async function gate() {
    for(const last of [825,860]) {
        const {log,save}=await play(["ASSAULT","--route","input","--route-frame",String(last),"--test-route-save"],
            {trace,route:route("ASSAULT")});
        const verify=(text,arrival=842)=>{
            assert.match(text,/Speech 315:/);
            const talk=samples(text,"TalkInput",last),fade=samples(text,"Fade",last);
            assert.equal(talk[822][13],4);
            assert.equal(text.match(/PLAYER_ACT arrived/g)?.length??0,+(last>=arrival));
            for(const row of fade) {
                const [,t,,mode,,dir,,light,,hold,,x,y,z]=row;
                if(t<last) assert.equal(talk[t][13],mode);
                if(t===arrival) assert.deepEqual([mode,x,y,z],[1,-17280,-11648,-22272]);
                if(t<823 || arrival===823) assert.deepEqual([dir,light,hold],[0,32,0]);
                else {
                    const out=t<arrival,i=t-(out?823:arrival);
                    const shade=[30,28,26,24,22,20,18,16,14,12,10,8,6,4,2,0,0,0,0][i];
                    if(out) assert.deepEqual([x,y,z],[-13835,-15357,-22272]);
                    assert.deepEqual([mode,dir,light,hold],[out?3:1,i===18?0:out?-1:1,out?shade:32-shade,Math.max(0,i-15)]);
                }
            }
            return [talk,fade];
        };
        const old=replay(save[0],b=>{
            for(let t=1;t<=last;t++) assert.equal(b[1610+t*8]&8,t===823?8:0);
            b[1610+823*8]&=~8;
        });
        assert.deepEqual(verify(await read(load,save,{trace})),verify(log));
        if(last===860) verify(await read(load,[old,save[1]],{trace}),823);
    }
    const args=["FEDSHIP","--route","input"],input=route("FEDSHIP");
    const {log,save}=await play([...args,"--test-transition"],{route:input});
    assert.match(log,/Speech 543:/);
    assert.match(log,/Campaign transition, save and replay passed/);
    verifySave(save,levelBytes(world,"SWAMP"),[294],version);
    for(const flags of [[],["--original"]]) {
        const silent=await read([...args,...flags],undefined,{route:input,files:{"refs/speech.tpa":null}});
        assert.match(silent,/audio disabled/);
        assert.match(silent,/Route won FEDSHIP/);
    }
}
await cases({failure,menu,rating,scene,gate});
