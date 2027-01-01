// node web/check_bonus.mjs PAGES [exits|formations|standalone]
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {crc32} from "node:zlib";
import {loadGame} from "./headless.mjs";
import {fingerprint,levelBytes,levels,sha} from "./story_checks.mjs";

const {play,world,manifest,asset}=loadGame(process.argv[2]);
const path=name=>`modding/built/${name}`;
const canyon=path("CANYON.MIS"),battle=path("BATTLE.MIS");
const script=key=>Buffer.concat(manifest[key][0].map(asset)).toString();
const overlay=script(battle),idle="0 0 0 20 -\n";
const words=(...values)=>Buffer.from(new Uint32Array(values).buffer);
const number={BATTLE:1,CANYON:2,RELAY:3,BATTLE512:5,BATTLE1024:6,BATTLE2048:7};
function header([b,r],name,hash) {
    const fields=[0x504d0002,3,0,number[name],100];
    if(hash!==undefined) fields.push(hash);
    assert.deepEqual(b.subarray(0,fields.length*4),words(...fields));
    assert.equal(b.length,2416);
    assert(b.subarray(52,1612).equals(Buffer.alloc(1560)) && !r);
}
// Rename a single directory entry in a private TPRW copy. Its neighbours
// remain sorted and the directory checksum must still pass the real reader.
function without(file) {
    const copy=Buffer.from(world),count=copy.readUInt32LE(12),end=24+64*count;
    const offset=copy.indexOf(path(file)+"\0");
    assert(offset>=24 && offset<end && (offset-24)%64===0);
    copy[offset+path(file).length-1]++;
    copy.writeUInt32LE(crc32(copy.subarray(24,end+12*copy.readUInt32LE(16))),20);
    return {"refs/world.tpr":copy};
}
async function replay(save,files={},code=0,allowChildFailure=false) {
    const {log}=await play(["--test-load"],{files,save,code,allowChildFailure,readOnly:true});
    assert.doesNotMatch(log,/Custom offer:/);
    return log;
}

async function exits() {
    async function win(level,action,{child,decline,skip,reject,files={}}={}) {
        const args=[level,"--route","input"];
        if(!skip) args.push("--test-transition");
        if(decline) args.push("--decline-exit");
        const key=level.startsWith("BATTLE")?battle:path(level+".MIS");
        files[key]=action?`when\nif start\n${action}\n`:script(canyon)
            .replace("if stand exit","if hold exit 45").replace("do 0 win","do 0 exit BATTLE1024");
        const route=action?idle:readFileSync(new URL("../native/routes/CANYON.txt",import.meta.url));
        const {log,save}=await play(args,{files,route,code:reject?1:0});
        assert.doesNotMatch(log,/Mechanics test:/);
        if(reject) assert(log.includes("Failed line ") && log.includes(reject),log.slice(-250));
        else assert(log.includes(`Route won ${level} `));
        if(child) {
            assert(log.includes(`Custom child passed: ${child} --test-menu`));
            header(save,child);
            assert.match(await replay(save,files),/Restored 100 ticks:/);
        } else {
            assert(!save);
            assert.doesNotMatch(log,/child passed:/);
        }
        return {log,save};
    }
    const {log}=await win("CANYON",null,{child:"BATTLE1024"});
    const start=Number(log.match(/Plate exit started at (\d+) for 45 ticks/)?.[1]);
    for(const message of [`Plate exit completed at ${start+44}`,`Route won CANYON at tick ${start+45} `,
        "Cross to the south gate switch","Reach the lit exit pad","Pass secured",
        "Canyon assault complete. Play Gungan battle: Massive (1,024)?"]) assert(log.includes(message),message);
    const relay=async (a,opts)=>(await win("RELAY",a,opts)).log;
    assert((await relay("do 0 exit BATTLE2048",{child:"BATTLE2048"})).includes("Play Gungan battle: Maximum (2,048)?"));
    const actions="do 8 win\ndo 2 exit BATTLE512\ndo 2 win\ndo 2 exit CANYON";
    assert.doesNotMatch(await relay(actions,{skip:true}),/Custom offer:/);
    assert.match(await relay(actions,{decline:true}),/Custom offer declined/);
    const legacy=await win("RELAY",actions,{child:"BATTLE512",files:{[battle]:null}});
    assert.match(legacy.log,/at tick 3 /);
    const files={[battle]:"when\nif start\ndo 31 exit CANYON\n"};
    assert.match(await replay(legacy.save,files,1),/Could not reproduce the saved game/);
    const failed=await play(["BATTLE512","--test-failure","5"],{files,readOnly:true});
    assert.match(failed.log,/Failure menu: outcome 5/);
    assert.doesNotMatch(failed.log,/Custom offer:/);
    assert.match(await relay("do 0 win\ndo 0 exit CANYON"),/Custom level complete/);
    assert.match((await win("CANYON","do 0 win\ndo 0 exit BATTLE",{child:"RELAY"})).log,/Canyon assault complete. Play Relay defence\?/);
    assert.match((await win("BATTLE1024","do 0 exit RELAY",{decline:true})).log,/Play Relay defence\?/);
    assert.match(await relay("do 0 exit CANYON",{files:without("CANYON.VRJ")}),/Canyon assault files are missing/);
    for(const name of ["RELAY","FEDSHIP","UNKNOWN","canyon",'"CANYON"',"CANYON extra","../CANYON"])
        await relay("do 0 exit "+name,{reject:"customLevelName"});
    for(const [bad,reject] of [["0 exit","*rest"],["-1 exit CANYON","strspn"],["-0 exit CANYON","strspn"],
        ["0 exit CANYON"+" ".repeat(511)+"extra","ch &&"],["0exit CANYON","strspn"],
        ["999999999999 exit CANYON","errno"],["0 exit CANYON\0 extra","ch &&"]]) await relay("do "+bad,{reject});
    await win("BATTLE512","do 0 exit BATTLE1024",{reject:"customMapId"});
    await win("BATTLE2048","do 0 exit BATTLE",{reject:"customMapId"});
    const garden=await play(["GARDEN","--original","--route","input","--route-frame","10"],{route:idle,files,readOnly:true});
    assert.match(garden.log,/Loading modding\/extracted\/GARDEN.LVL/);
    assert.match(garden.log,/Frame 10 scripted /);
    assert.doesNotMatch(garden.log,/Mission GARDEN:|Custom offer:/);
}

async function formations() {
    // Generated from the 271-spawn map and checked by bonus_test.py.
    const maps={271:"2d12b2bd5322a0b8a405eba7657a11c4c7a1dcec465cef3e7d249a4ffcc0f8f5",
        512:"cfbeeeb6d1b605b8732724d8ec6c35c3a7c3a9e096161be990fb34df6f74abc9",
        1024:"bd6886f4b7ca2e339b5db09cdc8a5ac52c4c54ecd2ff6633bf393b958d0620c2",
        2048:"34132f6680e73490f5f404506f1dbee4a85740f0359bc3fb58509320f42cbbc6"};
    assert.match(overlay,/^overlay\r?\n/);
    for(const [name,count] of Object.entries({BATTLE:271,BATTLE512:512,BATTLE1024:1024,BATTLE2048:2048})) {
        const data=levelBytes(world,name,"built");
        assert.equal(sha(data),maps[count],name);
        assert.equal(data.readUInt32LE(83*4),count);
        // Web GetFullPathNameA keeps the literal archive key.
        const launch=count===512 || count===1024?path(name):name;
        const restart=`Campaign child passed: ${name} --capture`;
        let save;
        for(const legacy of [true,false]) {
            const menu=await play([launch,"--test-menu"],{files:legacy?{[battle]:null}:{}});
            if(count===2048) assert(menu.log.includes("Maximum (2,048) menu launch: BATTLE2048 deployment 7; Escape and Back passed"));
            assert.equal(menu.log.includes("Mission BATTLE:"),!legacy);
            save=menu.save;
            header(save,name,fingerprint(legacy?data:Buffer.concat([data,Buffer.from(overlay)])));
            if(legacy) {
                const bad=await replay(save,{[battle]:overlay+"\ninvalid_command\n"},1,true);
                assert.match(bad,/Restored 100 ticks:[\s\S]*GetExitCodeProcess/);
                assert(!bad.includes(restart) && !bad.split("Restored ")[0].includes("Mission BATTLE:"));
            }
            const [before,after]=(await replay(save)).split("Restored 100 ticks:");
            assert(after?.includes(restart));
            assert.equal(before.includes("Mission BATTLE:"),!legacy);
        }
        for(const files of [{[battle]:overlay+"\n"},{[battle]:null},without(name+".LVL"),without("BATTLE.VRM")]) {
            const log=await replay(save,files,1);
            assert.doesNotMatch(log,/Restored /);
            if(battle in files) assert.match(log,/mission script has changed/);
        }
        assert.match((await play([name,"--original","--capture"],{code:1})).log,/original/i);
    }
    for(const name of ["BATTLE512","BATTLE2048"]) {
        const files={[battle]:"floor -30000\n",[path(name+".MIS")]:"floor -30000\nfloor -30000\n"};
        for(const launch of [name,path(name)]) {
            const {log}=await play([launch,"--route","input","--route-frame","10"],{route:idle,files});
            assert(log.includes(`Loading ${path(name)}.LVL`));
            assert.match(log,/Mission BATTLE: 0 pieces, 0 switches, 0 rules/);
        }
    }
}

async function standalone() {
    const {save:originalSlot,log}=await play(["GUNGA","--test-menu"]);
    const [plain]=originalSlot;
    assert.doesNotMatch(log,/Mission /);
    assert.equal(plain.readUInt32LE(20),fingerprint(levelBytes(world,"GUNGA")));
    const files={};
    for(const name of levels) {
        for(const ext of ["MIS","LVL","VRJ","VRM"]) files[path(`${name}.${ext}`)]="invalid";
        const launch=await play([name,"--capture"],{files});
        assert.doesNotMatch(launch.log,/Mission /);
        for(const ext of ["LVL","VRJ","VRM"]) assert(launch.log.includes(`Loading modding/extracted/${name}.${ext}`));
    }
    delete files[path("GUNGA.LVL")];
    for(const arg of ["GUNGA","modding/extracted/GUNGA","modding/built/FINAL"]) {
        const out=await play([arg,"--capture"],{files});
        assert.doesNotMatch(out.log,/Mission /);
        assert(out.log.includes(`Loading modding/extracted/${arg.split("/").at(-1)}.LVL`));
    }
    for(const flag of ["--expanded","--plains","--control-ship","--return-ship"])
        assert((await play([flag],{code:2})).log.includes(`Unexpected argument: ${flag}`));
    const frames=plain.subarray(1612,-4);
    for(const size of [1612,52]) {
        const h=Buffer.from(plain.subarray(0,size));
        if(size===52) h[0]=1;
        const slot=()=>[Buffer.concat([h,frames,words(fingerprint(h)^fingerprint(frames))]),null];
        const restored=await replay(size===1612?originalSlot:slot(),files);
        // Windows de9ce4a isolated-20 and -22, -28, -29 and -31.
        assert(restored.includes("Restored 100 ticks: -14720,-5760,-20096 health 100 actors 23"));
        assert.doesNotMatch(restored,/Mission /);
        h[8]=0;
        const retired=await replay(slot(),files,1);
        assert.match(retired,/This version cannot load Expanded saves/);
        assert.doesNotMatch(retired,/Restored/);
    }
    const original=readFileSync(new URL("lift.MIS",import.meta.url),"utf8").replace(/\r?\n/g,"\r\n");
    const ride=(ticks,target="-3648 0 80 100 -")=>play(["CANYON","--route","input","--route-frame",String(ticks),
        ...(ticks===60?["--test-route-save"]:[])],{route:target+"\n0 0 0 180 -\n",files});
    files[canyon]=original;
    assert.match((await ride(130)).log,/Battle position -?\d+ -?\d+ -24464 ground/);
    files[canyon]=original.replace("stand solid1","hold solid1 60");
    const interrupted=await ride(100,"-2600 0 80 160 R");
    assert.match(interrupted.log,/Plate solid1 started[\s\S]*Plate solid1 released/);
    assert.doesNotMatch(interrupted.log,/Plate solid1 completed/);
    const partial=await ride(60),start=Number(partial.log.match(/Plate solid1 started at (\d+) for 60 ticks/)?.[1]);
    assert(start>0 && start<60 && !/completed|released/.test(partial.log));
    const complete=await ride(160);
    const pos=complete.log.match(/Battle position (-?\d+) (-?\d+) (-24464) ground/).slice(1).join(",");
    const resumed=await play(["--test-resume"],{save:partial.save,files});
    assert(resumed.log.includes("Restored 60 ticks: -3710,0,-24560 health 100 actors 27"));
    const restored=await replay(resumed.save,files);
    for(const text of [complete.log,resumed.log,restored]) assert(text.includes(`Plate solid1 completed at ${start+59}`));
    assert.match(resumed.log,/Resaved 160 ticks/);
    assert(restored.includes(`Restored 160 ticks: ${pos} `));
    assert(restored.includes("Restored 160 ticks: -3726,-5,-24464 health 90 actors 27"));
    files[canyon]=original;
    const {save}=await play(["CANYON","--test-menu"],{files});
    header(save,"CANYON",fingerprint(Buffer.concat([levelBytes(world,"CANYON","built"),Buffer.from(original)])));
    assert.match(await replay(save,files),/Mission CANYON:[\s\S]*Restored 100 ticks: -3208,-3,-24576 health 95 actors 27/);
    for(const change of ["",original+"\n"]) {
        files[canyon]=change;
        const bad=await replay(save,files,1);
        assert.match(bad,/mission script has changed/);
        assert.doesNotMatch(bad,/Restored/);
    }
    const failed=await play(["CANYON","--test-menu-load"],{files,save,readOnly:true,allowChildFailure:true});
    assert.match(failed.log,/Failed load: paused game resumed/);
}

const checks={exits,formations,standalone};
for(const name of process.argv.length>3?process.argv.slice(3):Object.keys(checks)) {
    console.time(name);
    await checks[name]();
    console.timeEnd(name);
}
