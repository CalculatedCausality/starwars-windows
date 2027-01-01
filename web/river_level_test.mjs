// Private build only. Arguments: headless.mjs, verified export, private TPRW.
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";

const [runner, pages, archive] = process.argv.slice(2);
const {loadGame} = await import(pathToFileURL(resolve(runner)));
const game = loadGame(pages, "native/build/web");
const script = "modding/built/RIVERBANK.MIS";
const files = {"refs/world.tpr": readFileSync(archive), [script]: readFileSync(script)};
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
0 0 0 310 -
0 -70 40 90 -
`;
for (const first of [false,true]) {
    const pillar = first ? "" : `-896 2820 415 120 -
0 0 0 20 AP
0 0 0 85 TGP
`;
    const attack = `0 0 0 140 -
${pillar}0 2350 65 160 -
${first ? -72 : 0} 2970 70 120 -
` + "0 0 0 15 A\n0 0 0 30 -\n".repeat(10) + "0 0 0 180 -\n";
    const route = (first ? captain + back : "") + troops + captain + attack;
    const lines = [];
    try {
        await game.play(["RIVERBANK","--route","river.txt"], {lines,files,route,readOnly:true});
    } finally {
        console.log(lines.filter(s=>/^(Route won|Speech |Waypoint |Route exhausted|Failed line)/.test(s)));
    }
    const speech = lines.flatMap(line=>/^Speech (\d+):/.exec(line)?.slice(1).map(Number) ?? []);
    assert.deepEqual(speech.filter(id=>id<2000),first ?
        [1490,19,1532,1523,16,1491,17,1492,1531,21,1529,1497] :
        [1490,16,1491,18,1493,19,1528,20,1529,1497]);
    assert(lines.some(s=>s.startsWith("Route won RIVERBANK")));
    if(!first){
        const blocked = lines.filter(line=>line.startsWith("Shot ")).map(s=>s.split(" ").slice(2,4).map(Number));
        assert(blocked.length>=2);
        const [x,y]=blocked.at(-1);
        assert(x>=-1024 && x<=-768 && y>=2640 && y<2688,`Missed the pillar: ${x},${y}`);
        assert(lines.some(s=>s.startsWith("Weapon 4 ammo 1 0 0 4 ")));
        assert(lines.some(s=>/^Actor 8 .* health 15 /.test(s)));
    }
}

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
