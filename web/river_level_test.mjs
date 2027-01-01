// Private build only. Arguments: headless.mjs, verified export, private TPRW.
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";
import {shockFiles} from "./lost_shock_fixture.mjs";

const [runner, pages, archive] = process.argv.slice(2);
const {loadGame} = await import(pathToFileURL(resolve(runner)));
const game = loadGame(pages, "native/build/web");
const script = "modding/built/RIVERBANK.MIS";
const files = {"refs/world.tpr": readFileSync(archive), [script]: readFileSync(script)};
const {log:shock}=await game.play(["RIVERBANK","--route","input","--route-frame","270"],{
    files:shockFiles(game,files),readOnly:true,trace:"TPM_SHOCK_TRACE=1",
    route:"0 0 0 10 -\n0 0 0 1 X\n0 0 0 35 T\n0 0 0 83 WT\n0 0 0 200 ATG\n"
});
assert.match(shock,/Shock \d+ slot \d+ pulse actor [4-7] hp [1-9]\d* state 15/);
console.log("River: live rifleman malfunctioned after energy ball contact");
const captain = `-1664 0 36 180 -
-1664 2350 45 200 -
-1170 2290 45 100 -
0 0 0 10 E
`;
const back = `-1664 2290 40 90 -
-1664 0 45 200 -
0 0 40 180 -
`;
const troops = `0 440 65 90 -
0 0 0 310 TG
0 -70 40 90 -
`;
for (const first of [false,true]) {
    const pillar = first ? "" : `-896 2820 415 120 -
0 0 0 20 AP
0 0 0 85 TGP
`;
    const attack = `0 0 0 140 -
${pillar}0 2350 65 160 -
${first ? -72 : -56} 2970 70 120 -
` + "0 0 0 15 A\n0 0 0 30 -\n".repeat(10) + "0 0 0 180 -\n";
    const route = (first ? captain + back : "") + troops + captain + attack;
    const lines = [];
    try {
        await game.play(["RIVERBANK","--route","river.txt"], {lines,files,route,readOnly:true,trace:"TPM_TANK_TRACE=1"});
    } finally {
        console.log(lines.filter(s=>/^(Route won|Speech |Waypoint |Route exhausted|Failed line)/.test(s)));
    }
    const speech = lines.flatMap(line=>/^Speech (\d+):/.exec(line)?.slice(1).map(Number) ?? []);
    assert.deepEqual(speech.filter(id=>id<2000),first ?
        [1490,19,1532,1523,16,1491,17,1492,1531,21,1529,1497] :
        [1490,16,1491,18,1493,19,1528,20,1529,1497]);
    assert(lines.some(s=>s.startsWith("Route won RIVERBANK")));
    const shots=lines.filter(s=>s.startsWith("tank 8 tick "));
    assert(shots.length && shots.every(s=>s.includes(" hull 0,5888 ")), "No stationary far-bank cannon fire");
    if(!first){
        const briefing=lines.slice(0,lines.findIndex(s=>s.startsWith("Route 3 ")));
        const waiting=[[-976,2048],[-512,2560],[1280,2432],[640,2816],[0,5888]];
        for(const [i,[x,y]] of waiting.entries()){
            const records=briefing.filter(s=>s.startsWith(`Actor ${i+4} `));
            assert(records.length>=10 && records.every(s=>s.startsWith(
                `Actor ${i+4} ${x} ${y} -24576 health ${i===4?15:7} state 3 `)));
        }
        assert(!briefing.some(s=>s.startsWith("tank 8 tick ")));
        assert(lines.some(s=>s.startsWith("Route 3 ") && s.includes(" hp 100 ")));
        const blocked = lines.filter(line=>line.startsWith("Shot ")).map(s=>s.split(" ").slice(2,4).map(Number));
        assert(blocked.length>=2);
        const [x,y]=blocked.at(-1);
        assert(x>=-1024 && x<=-768 && y>=2640 && y<2688,`Missed the pillar: ${x},${y}`);
        assert(lines.some(s=>s.startsWith("Weapon 4 ammo 1 0 0 4 ")));
        assert(lines.some(s=>/^Actor 8 .* health 15 /.test(s)));
    }
}

// Fire south, well outside the pickup radius, then return and reselect it.
const retry = troops + captain + `0 0 0 140 -
-1664 2280 70 100 -
-1664 1930 45 100 -
0 0 0 340 ATG
0 0 0 45 TG
-1170 2290 45 100 -
0 0 0 10 E
0 0 0 45 TG
0 0 0 1 X
0 2350 65 160 -
-56 2970 70 120 -
0 0 0 340 ATG
`;
const {log:retryLog}=await game.play(["RIVERBANK","--route","river.txt"],
    {files,route:retry,readOnly:true});
assert.match(retryLog,/Weapon 4 ammo 1 0 0 0 .*[\s\S]*Actor 8 .* health 15 [\s\S]*Weapon 1 ammo 1 0 0 5 [\s\S]*Weapon 4 ammo 1 0 0 4 [\s\S]*Route won RIVERBANK/);
console.log("Five misses, captain refill:",retryLog.match(/Route won .*/)[0]);

const revisit = `0 440 65 90 -
0 0 0 440 -
0 0 0 1 O
0 0 0 100 -
0 -70 40 90 -
` + captain + `0 0 0 240 -
` + back + `0 440 65 90 -
0 0 0 1 O
0 0 0 500 -
`;
const {log} = await game.play(["RIVERBANK","--route","river.txt","--route-frame","1760"],
    {files,route:revisit,readOnly:true});
assert.match(log,/Speech 1495:[\s\S]*Speech 1496:/);
console.log("Both soldier reminders played");

for(const name of ["CANYON","RELAY","BATTLE","BATTLE512","BATTLE1024","BATTLE2048","RIVERBANK"]){
    const {log}=await game.play([name,"--test-failure","5"],{
        files,readOnly:true,lines:[],setup(fs){fs.mkdirTree("/native/build");}
    });
    assert.match(log,/Live failure: neutral frames, rating and entrance preserved/);
    assert.match(log,/Failure menu: outcome 5 /);
    if(name==="RIVERBANK")assert.match(log,/Restart point: Across the river\n/);
    console.log(name,log.match(/Restart point: .*/)[0]);
}
