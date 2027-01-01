import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {createHash} from "node:crypto";
import {readFileSync} from "node:fs";
import {join} from "node:path";
import {crc32} from "node:zlib";

export const sha = bytes => createHash("sha256").update(bytes).digest("hex");
// Before the named constant the writer put the version directly in its initializer.
export const SAVE_VERSION = Number(readFileSync(new URL("../native/save.h",import.meta.url),"utf8")
    .match(/\b(?:SAVE_VERSION=|SaveHeader h=\{)(0x[\da-f]+)/)[1]);
export const levels = "FEDSHIP SWAMP GUNGA GARDEN QUEEN ESPA RACE MAUL BIGCITY ASSAULT FINAL".split(" ");
export const defeats = {
    FEDSHIP:[29,14,1,15], ESPA:[73,62,16,200], RACE:[32,34,8,180], FINAL:[132,86,42,300]
};

export function checkReason(name,reason,used) {
    assert(reason?.startsWith(`${name}:`) && reason.slice(name.length+1).trim(),
        `${name}: start the review reason with ${name}: and explain the change`);
    assert(!used.has(reason.trim()),`${name}: state a new reason for this change`);
    used.add(reason.trim());
}

// Original SLES_020.34 label 28, read as in check_failure.py.
export function checkFailureReason(lines) {
    const failures=lines.filter(s=>s.startsWith("Failure menu:"));
    assert.equal(failures.length,1,"SWAMP: expected one failure");
    const match=failures[0].match(/^Failure menu: outcome 12 tick 31 reason((?: 00[0-9a-f]{2})+)$/);
    assert(match,`SWAMP: unexpected failure: ${failures[0]}`);
    const bytes=Buffer.from(match[1].trim().split(" ").map(code=>parseInt(code,16)));
    assert.equal(sha(bytes),"6786d085b57095be2b8e3412d0282cb9217437a9d61b75798d46119a9cade8b9",
        `SWAMP: failure reason differs from disc label 28: ${failures[0]}`);
}

// Review the working copy against the last recorded expectations. When
// committed, compare with their predecessor. Reasons never waive a comparison.
export function expectations(root) {
    const file = "web/story.json";
    const bytes = readFileSync(join(root,file));
    const result = JSON.parse(bytes);
    assert.deepEqual(Object.keys(result.levels), levels);
    const git = (...args) => execFileSync("git",args,{cwd:root,maxBuffer:4*1024*1024});
    const history = git("log","--format=%H","--",file).toString().trim().split("\n").filter(Boolean);
    const used = new Set();
    let previous;
    for (const [i,id] of history.entries()) {
        const prior = git("show",`${id}:${file}`);
        if (!i && prior.equals(bytes)) continue;
        const snapshot = JSON.parse(prior);
        previous ??= snapshot;
        for (const record of Object.values(snapshot.levels)) used.add(record.reason.trim());
    }
    if (!previous) {
        assert.equal(sha(bytes),"5698fca01b53f846544ee08d1a03dd1fafd03df0ce3602a64550dfdf7a52f30f",
            "Initial Windows comparison changed or review history unavailable");
    } else {
        const old = previous;
        const {levels:oldLevels,...beforeProgram} = old;
        const {levels:newLevels,...afterProgram} = result;
        assert(result.programReason?.trim(),"Missing program review reason");
        if (JSON.stringify(beforeProgram)!==JSON.stringify(afterProgram))
            assert.notEqual(result.programReason.trim(),old.programReason.trim(),"State a reason for the program change");
        for (const name of levels) {
            const before = oldLevels[name], after = newLevels[name];
            if (JSON.stringify(before)!==JSON.stringify(after))
                checkReason(name,after.reason,used);
        }
    }
    return result;
}

// TPRW v1 (web/world_data.py). LVL sections occur in file order.
export function levelBytes(world,name,folder="extracted") {
    return member(world,`modding/${folder}/${name}.LVL`);
}
export function member(world,name) {
    assert.equal(world.toString("ascii",0,4),"TPRW");
    const count = world.readUInt32LE(12), base = 24+64*count;
    for (let p=24; p<base; p+=64) {
        if (world.toString("ascii",p,p+48).replace(/\0+$/,"")!==name) continue;
        const first = world.readUInt32LE(p+56), n = world.readUInt32LE(p+60);
        const parts = [];
        for (let i=first; i<first+n; i++) {
            const ref = base+12*i, start = world.readUInt32LE(ref+4);
            parts.push(world.subarray(start,start+world.readUInt32LE(ref+8)));
        }
        const data = Buffer.concat(parts);
        assert.equal(data.length,world.readUInt32LE(p+48),`${name} length`);
        assert.equal(crc32(data),world.readUInt32LE(p+52),`${name} CRC`);
        return data;
    }
    assert.fail(`Missing ${name}`);
}

// Same connected route as check_story.py: the medpack changes escort timing.
export function carriedAssault(bytes) {
    const lines = bytes.toString("ascii").trimEnd().split(/\r?\n/);
    function at(text,start=0) {
        const index = lines.indexOf(text,start);
        assert(index>=0,`ASSAULT: missing ${text}`);
        return index;
    }
    const first = at("164 395 300 2400 C");
    lines.splice(first-1,2,"0 0 0 55 B","164 415 300 2400 C");
    lines[at("0 0 0 155 -",first)] = "0 0 0 322 -";
    const turn = at("-13300 4664 125 180 RK");
    lines.splice(turn,at("0 0 0 1 D",turn)-turn,"-12961 4664 125 180 RK","0 0 0 55 -");
    lines.splice(at("167 395 200 2800 C")-3,3,"0 0 0 450 -","-10112 -11802 95 1000 RKA","0 0 0 30 B");
    return Buffer.from(lines.join("\n")+"\n");
}

export function fingerprint(bytes) {
    let h = 2166136261;
    for (const b of bytes) h = Math.imul(h^b,16777619);
    return h>>>0;
}

export function verifySave([save,rating],data,times,version=SAVE_VERSION) {
    const index = times.length;
    const words = b => Array.from({length:b.length/4},(_,i)=>b.readUInt32LE(i*4));
    assert.equal(save.length,2416,"100-frame save length");
    assert.deepEqual(words(save.subarray(0,24)),[version,index,1,0,100,fingerprint(data)]);
    assert.equal(save.readUInt32LE(52),index,"carry destination");
    assert.equal(save[52+4+4*76+(970>>3)]&12,0,"rifle firing turn carried over");
    const checksum = (fingerprint(save.subarray(0,1612))^fingerprint(save.subarray(1612,-4)))>>>0;
    assert.equal(save.readUInt32LE(2412),checksum,"save checksum");
    assert.equal(rating.length,124,"rating length");
    assert(save[1619],"missing rating tag");
    const empty = Array(levels.length-index).fill(0);
    const skills = times.map((_,i)=>Math.min(9,4+i));
    assert.deepEqual(words(rating),[0x52540001,save[1619],checksum,0,index,Math.min(9,4+index),0,0,
        ...times,...empty,...skills,...empty,fingerprint(rating.subarray(0,120))]);
}

function verifyVine(lines) {
    const frames = lines.filter(s=>s.startsWith("Grip ")).map(s=>s.split(" ").slice(1).map(Number));
    const start = frames.findIndex(([,x,y,,,hang,anim])=>hang && anim===51 && x===-10783 && y>=8448 && y<8704);
    assert(start>=0,"missed east edge of vine");
    for (let i=start+1; i<frames.length; i++) {
        const [tick,x,y,z,angle,hang,anim,stick] = frames[i];
        const [previous,,lastY] = frames[i-1];
        assert.equal(tick,previous+1,"vine tick");
        if (!hang) {
            assert.deepEqual([anim,lastY,y],[53,9854,9854]);
            return;
        }
        assert.deepEqual([x,z,angle,anim,stick],[-10783,-26611,1024,52,-4096]);
        assert(y>=lastY && y<=lastY+5,`vine displacement at tick ${tick}`);
    }
    assert.fail("vine climb unfinished");
}

export function verifyWin(name,lines,times) {
    const index = times.length;
    const win = lines.findIndex(s=>s.startsWith("Route won "));
    const match = lines[win]?.match(new RegExp(`^Route won ${name} at tick ([1-9]\\d*) health ([1-9]\\d*)$`));
    assert(match,`missing victory: ${lines[win]}`);
    const tick = Number(match[1]), health = Number(match[2]);
    const before = lines.slice(0,win), after = lines.slice(win+1);
    assert(before.includes(`Loading modding/extracted/${name}.LVL`));
    if (index) assert(before.some(s=>s.startsWith(`Campaign entry ${index} `)));
    for (const line of lines)
        assert(!/Loading modding\/built\/|^Mission \w+:|Mechanics test:|back to the checkpoint|audio disabled|Failed line /.test(line),line);
    if (defeats[name]) {
        const [actor,script,label,hp] = defeats[name];
        const prefix = `Defeated actor ${actor} script ${script} label ${label}: health ${hp} at tick `;
        const death = before.find(s=>s.startsWith(prefix))?.slice(prefix.length).match(/^(\d+) to (-?\d+) at tick (\d+)$/);
        assert(death && +death[2]<=0 && +death[1]>0 && +death[1]<+death[3] && +death[3]<=tick,prefix);
    }
    if (name==="SWAMP") verifyVine(before);
    times.push(Math.floor(tick/30));
    if (name==="FINAL") {
        assert(after.includes(`Campaign rating 9 seconds ${times.reduce((a,b)=>a+b)}`),"final rating");
        assert(after.includes("Credits returned to a fresh FEDSHIP title"));
        assert(after.includes("Campaign ending returned to title"));
    } else {
        for (const message of [`Campaign entry ${index+1} `,"Restored 100 ticks:",
            "Restart matched saved campaign entry","Campaign transition, save and replay passed"])
            assert(after.some(s=>s.startsWith(message)),message);
    }
    return {tick,health,win};
}
